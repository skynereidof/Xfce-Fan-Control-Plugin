#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include "config.h"
#include <glib/gi18n.h>
#include <libintl.h>
#include <locale.h>

#define HWMON_DIR "/sys/class/hwmon"

typedef struct {
  XfcePanelPlugin *plugin;
  GtkWidget *button;
  GtkWidget *dialog;
  GHashTable *initial_modes;
  GPtrArray *dialog_channels;
  gint profile_timer;
  gint dialog_refresh_timer;
  guint manual_apply_timer;
  gpointer pending_channel;
  gpointer pending_scale;
  gint active_profile;
  gboolean invert_pwm;
  gboolean manual_mode;
  char *config_path;
  GHashTable *manual_values;
} FanPlugin;

typedef struct {
  char *pwm_path;
  char *enable_path;
  char *fan_path;
  char *label;
  char *id;
  int minimum;
  int maximum;
  int pwm_index;
  GtkWidget *status_label;
  GtkWidget *scale;
} FanChannel;

static void initialize_i18n(void) {
  static gboolean initialized = FALSE;
  if (initialized) return;
  const char *locale = setlocale(LC_MESSAGES, "");
  gboolean is_polish = locale &&
      (strcmp(locale, "pl") == 0 || strncmp(locale, "pl_", 3) == 0 ||
       strncmp(locale, "pl.", 3) == 0 || strncmp(locale, "pl@", 3) == 0 ||
       strncmp(locale, "pl-", 3) == 0);
  /* The source strings are Polish; use the English catalog for every other
   * locale so untranslated languages do not fall back to Polish text. */
  if (!is_polish && locale &&
      (strcmp(locale, "C") == 0 || strncmp(locale, "C.", 2) == 0 ||
       strcmp(locale, "POSIX") == 0)) {
    /* GNU gettext ignores LANGUAGE for the C/POSIX locales. Switch to a
     * conventional English locale when the system has no language locale. */
    if (!setlocale(LC_MESSAGES, "en_US.UTF-8") &&
        !setlocale(LC_MESSAGES, "en_US.utf8"))
      setlocale(LC_MESSAGES, "en_US");
  }
  g_setenv("LANGUAGE", is_polish ? "pl" : "en", TRUE);
  bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
  bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
  initialized = TRUE;
}

static gboolean read_int(const char *path, int *value) {
  char buf[64]; FILE *f = fopen(path, "r");
  if (!f) return FALSE;
  gboolean ok = fgets(buf, sizeof buf, f) != NULL; fclose(f);
  if (!ok) return FALSE;
  char *end = NULL; long n = strtol(buf, &end, 10);
  if (end == buf) return FALSE;
  *value = (int)n; return TRUE;
}

static void ensure_control_border_style(void) {
  static gboolean installed = FALSE;
  if (installed) return;
  static const char css[] =
      "button.fan-control-bordered { border: 1px solid #000000; }\n"
      "scale.fan-control-bordered trough { border: 1px solid #000000; }\n"
      "scale.fan-control-bordered slider { border: 1px solid #000000; }\n";
  GtkCssProvider *provider = gtk_css_provider_new();
  if (gtk_css_provider_load_from_data(provider, css, -1, NULL)) {
    GdkScreen *screen = gdk_screen_get_default();
    if (screen) {
      gtk_style_context_add_provider_for_screen(screen,
          GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
      installed = TRUE;
    }
  }
  g_object_unref(provider);
}

static void style_control_tree(GtkWidget *widget) {
  GtkStyleContext *context = gtk_widget_get_style_context(widget);
  if (GTK_IS_BUTTON(widget) || GTK_IS_SCALE(widget))
    gtk_style_context_add_class(context, "fan-control-bordered");
  if (!GTK_IS_CONTAINER(widget)) return;
  GList *children = gtk_container_get_children(GTK_CONTAINER(widget));
  for (GList *item = children; item; item = item->next)
    style_control_tree(GTK_WIDGET(item->data));
  g_list_free(children);
}

static gboolean write_int(const char *path, int value, GError **error) {
  char buf[32]; g_snprintf(buf, sizeof buf, "%d\n", value);
  FILE *f = fopen(path, "w");
  if (!f) {
    int saved_errno = errno;
    if (saved_errno == EACCES || saved_errno == EPERM) {
      char value_text[32]; g_snprintf(value_text, sizeof value_text, "%d", value);
      char *argv[] = { "pkexec", HELPER_PATH, (char *)path, value_text, NULL };
      char *stderr_text = NULL; gint status = 0; GError *spawn_error = NULL;
      gboolean spawned = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
          NULL, NULL, NULL, &stderr_text, &status, &spawn_error);
      if (spawned && g_spawn_check_wait_status(status, NULL)) {
        g_free(stderr_text); return TRUE;
      }
      const char *reason = spawn_error ? spawn_error->message :
          (stderr_text && *stderr_text ? stderr_text : _("Autoryzacja anulowana lub zapis odrzucony."));
      g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_ACCES,
          _("Brak uprawnień do %s. %s"), path, reason);
      g_clear_error(&spawn_error); g_free(stderr_text); return FALSE;
    }
    g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(saved_errno),
                _("Nie można zapisać %s: %s"), path, g_strerror(saved_errno)); return FALSE;
  }
  gboolean ok = fputs(buf, f) >= 0 && fflush(f) == 0;
  if (!ok) g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                       _("Błąd zapisu %s: %s"), path, g_strerror(errno));
  fclose(f); return ok;
}

static void save_settings(FanPlugin *self) {
  if (!self->config_path) return;
  GKeyFile *kf = g_key_file_new();
  g_key_file_set_boolean(kf, "Settings", "invert-pwm", self->invert_pwm);
  g_key_file_set_string(kf, "Settings", "mode", self->active_profile >= 0 ? "profile" : (self->manual_mode ? "manual" : "driver"));
  g_key_file_set_integer(kf, "Settings", "profile", self->active_profile >= 0 ? self->active_profile : 1);
  GHashTableIter iter; gpointer key, value;
  g_hash_table_iter_init(&iter, self->manual_values);
  while (g_hash_table_iter_next(&iter, &key, &value))
    g_key_file_set_integer(kf, "Manual", key, GPOINTER_TO_INT(value) - 1);
  gsize length = 0; char *data = g_key_file_to_data(kf, &length, NULL);
  GError *error = NULL;
  if (!g_file_set_contents(self->config_path, data, length, &error)) {
    g_warning(_("Nie można zapisać ustawień wentylatorów: %s"), error->message);
    g_clear_error(&error);
  }
  g_free(data); g_key_file_unref(kf);
}

static void load_settings(FanPlugin *self) {
  if (!self->config_path) return;
  GKeyFile *kf = g_key_file_new(); GError *error = NULL;
  if (g_key_file_load_from_file(kf, self->config_path, G_KEY_FILE_NONE, &error)) {
    self->invert_pwm = g_key_file_get_boolean(kf, "Settings", "invert-pwm", NULL);
    char *mode = g_key_file_get_string(kf, "Settings", "mode", NULL);
    self->manual_mode = g_strcmp0(mode, "manual") == 0;
    if (g_strcmp0(mode, "profile") == 0) {
      int profile = g_key_file_get_integer(kf, "Settings", "profile", NULL);
      self->active_profile = CLAMP(profile, 0, 5);
    }
    g_free(mode);
    gsize count = 0; char **keys = g_key_file_get_keys(kf, "Manual", &count, NULL);
    for (gsize i = 0; keys && i < count; i++) {
      int percent = g_key_file_get_integer(kf, "Manual", keys[i], NULL);
      g_hash_table_insert(self->manual_values, g_strdup(keys[i]), GINT_TO_POINTER(CLAMP(percent, 0, 100) + 1));
    }
    g_strfreev(keys);
  }
  g_clear_error(&error); g_key_file_unref(kf);
}

static char *read_text(const char *path) {
  char buf[128]; FILE *f = fopen(path, "r");
  if (!f) return g_strdup("hwmon");
  if (!fgets(buf, sizeof buf, f)) { fclose(f); return g_strdup("hwmon"); }
  fclose(f); g_strchomp(buf); return g_strdup(buf);
}

static void channel_free(gpointer p) {
  FanChannel *c = p; g_free(c->pwm_path); g_free(c->enable_path);
  g_free(c->fan_path); g_free(c->label); g_free(c->id); g_free(c);
}

static GPtrArray *scan_channels(FanPlugin *self) {
  GPtrArray *channels = g_ptr_array_new_with_free_func(channel_free);
  DIR *d = opendir(HWMON_DIR); if (!d) return channels;
  struct dirent *entry;
  while ((entry = readdir(d))) {
    if (strncmp(entry->d_name, "hwmon", 5) != 0) continue;
    char *base = g_build_filename(HWMON_DIR, entry->d_name, NULL);
    char *namepath = g_build_filename(base, "name", NULL);
    char *chip = read_text(namepath); g_free(namepath);
    /* Skip channels whose driver is excluded from manual control. */
    if (g_strcmp0(chip, "amdgpu") == 0) { g_free(chip); g_free(base); continue; }
    for (int i = 1; i <= 32; i++) {
      char *pwmfile = g_strdup_printf("pwm%d", i);
      char *enfile = g_strdup_printf("pwm%d_enable", i);
      char *pwm = g_build_filename(base, pwmfile, NULL);
      char *enable = g_build_filename(base, enfile, NULL);
      int value, mode;
      if (g_file_test(pwm, G_FILE_TEST_EXISTS) && g_file_test(enable, G_FILE_TEST_EXISTS)
          && read_int(pwm, &value) && read_int(enable, &mode)) {
        int min = 0, max = 255;
        char *minfile = g_strdup_printf("pwm%d_min", i), *maxfile = g_strdup_printf("pwm%d_max", i);
        char *minpath = g_build_filename(base, minfile, NULL);
        char *maxpath = g_build_filename(base, maxfile, NULL);
        g_free(minfile); g_free(maxfile);
        read_int(minpath, &min); read_int(maxpath, &max); g_free(minpath); g_free(maxpath);
        if (max <= min) { min = 0; max = 255; }
        char *key = g_strdup(pwm);
        if (!g_hash_table_contains(self->initial_modes, key))
          g_hash_table_insert(self->initial_modes, key, GINT_TO_POINTER(mode + 1));
        else
          g_free(key);
        FanChannel *c = g_new0(FanChannel, 1);
        c->pwm_path = pwm; c->enable_path = enable; c->minimum = min; c->maximum = max;
        char *fanfile = g_strdup_printf("fan%d_input", i);
        c->fan_path = g_build_filename(base, fanfile, NULL); g_free(fanfile);
        c->pwm_index = i;
        c->label = g_strdup_printf("%s — PWM %d", chip, i);
        c->id = g_strdup_printf("%s_pwm%d", chip, i);
        g_ptr_array_add(channels, c);
      } else { g_free(pwm); g_free(enable); }
      g_free(pwmfile); g_free(enfile);
    }
    g_free(chip); g_free(base);
  }
  closedir(d); return channels;
}

static void restore_initial_modes(FanPlugin *self) {
  GPtrArray *channels = scan_channels(self);
  for (guint i = 0; i < channels->len; i++) {
    FanChannel *c = g_ptr_array_index(channels, i);
    gpointer mode = g_hash_table_lookup(self->initial_modes, c->pwm_path);
    if (mode) write_int(c->enable_path, GPOINTER_TO_INT(mode) - 1, NULL);
  }
  g_ptr_array_free(channels, TRUE);
}

static void show_error(GtkWindow *parent, const char *message) {
  GtkWidget *m = gtk_message_dialog_new(parent, GTK_DIALOG_MODAL,
      GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", message);
  gtk_dialog_run(GTK_DIALOG(m)); gtk_widget_destroy(m);
}

static void update_channel_readout(FanChannel *c) {
  if (!c->status_label) return;
  int pwm = 0, mode = 0, rpm = 0;
  gboolean have_pwm = read_int(c->pwm_path, &pwm);
  read_int(c->enable_path, &mode);
  gboolean have_rpm = read_int(c->fan_path, &rpm);
  int percent = have_pwm ? CLAMP((pwm - c->minimum) * 100 / (c->maximum - c->minimum), 0, 100) : 0;
  char *text;
  if (have_pwm && have_rpm)
    text = g_strdup_printf(_("PWM: %d/%d (%d%%) · RPM (fan%d_input): %d · %s"),
        pwm, c->maximum, percent, c->pwm_index, rpm, mode == 1 ? _("ręczny") : _("sterownik automatyczny"));
  else if (have_pwm)
    text = g_strdup_printf(_("PWM: %d/%d (%d%%) · RPM: brak odczytu · %s"),
        pwm, c->maximum, percent, mode == 1 ? _("ręczny") : _("sterownik automatyczny"));
  else
    text = g_strdup(_("PWM: brak odczytu"));
  gtk_label_set_text(GTK_LABEL(c->status_label), text); g_free(text);
}

static void refresh_dialog_readouts(FanPlugin *self) {
  if (!self->dialog_channels) return;
  for (guint i = 0; i < self->dialog_channels->len; i++)
    update_channel_readout(g_ptr_array_index(self->dialog_channels, i));
}

static gboolean dialog_refresh_tick(gpointer data) {
  FanPlugin *self = data;
  if (!self->dialog || !self->dialog_channels) {
    self->dialog_refresh_timer = 0; return G_SOURCE_REMOVE;
  }
  refresh_dialog_readouts(self); return G_SOURCE_CONTINUE;
}

static gboolean apply_manual_slider(gpointer data) {
  FanPlugin *self = data; self->manual_apply_timer = 0;
  FanChannel *c = self->pending_channel; GtkRange *scale = self->pending_scale;
  self->pending_channel = NULL; self->pending_scale = NULL;
  if (!self->manual_mode || !c || !scale) return G_SOURCE_REMOVE;
  int percent = (int)gtk_range_get_value(scale);
  g_hash_table_replace(self->manual_values, g_strdup(c->id),
                       GINT_TO_POINTER(CLAMP(percent, 0, 100) + 1));
  int pwm_percent = self->invert_pwm ? 100 - percent : percent;
  int raw = c->minimum + (c->maximum - c->minimum) * pwm_percent / 100;
  GError *error = NULL;
  if (!write_int(c->pwm_path, raw, &error)) {
    GtkWindow *parent = self->dialog ? GTK_WINDOW(self->dialog) : NULL;
    show_error(parent, error->message); g_clear_error(&error);
    return G_SOURCE_REMOVE;
  }
  save_settings(self); update_channel_readout(c);
  return G_SOURCE_REMOVE;
}

static void on_manual_scale_changed(GtkRange *scale, gpointer data) {
  FanPlugin *self = data;
  if (!self->manual_mode) return;
  FanChannel *c = g_object_get_data(G_OBJECT(scale), "channel");
  if (!c) return;
  self->pending_channel = c; self->pending_scale = scale;
  if (self->manual_apply_timer) g_source_remove(self->manual_apply_timer);
  self->manual_apply_timer = g_timeout_add(65, apply_manual_slider, self);
}

static gboolean profile_tick(gpointer data);
static void refresh_dialog_readouts(FanPlugin *self);

static gboolean peak_temperature(int *temperature) {
  DIR *d = opendir(HWMON_DIR); if (!d) return FALSE;
  gboolean found = FALSE; int peak = -1; struct dirent *entry;
  while ((entry = readdir(d))) {
    if (strncmp(entry->d_name, "hwmon", 5) != 0) continue;
    char *base = g_build_filename(HWMON_DIR, entry->d_name, NULL);
    for (int i = 1; i <= 32; i++) {
      char *file = g_strdup_printf("temp%d_input", i);
      char *path = g_build_filename(base, file, NULL); int value;
      if (read_int(path, &value) && value >= 0 && value <= 110000) {
        if (value > peak) peak = value;
        found = TRUE;
      }
      g_free(path); g_free(file);
    }
    g_free(base);
  }
  closedir(d); if (found) *temperature = peak; return found;
}

static int profile_percent(int profile, int temp_mc) {
  typedef struct { int temperature; int percent; } CurvePoint;
  static const CurvePoint curves[6][5] = {
    {{35, 25}, {80, 100}}, /* cichy */
    {{32, 30}, {70, 100}}, /* normalny */
    {{28, 40}, {60, 100}}, /* wydajne chłodzenie */
    {{30, 20}, {50, 25}, {70, 35}, {85, 60}, {95, 100}}, /* ultra cichy */
    {{29, 33}, {54, 41}, {78, 51}, {91, 68}, {99, 100}}, /* średni */
    {{25, 40}, {35, 60}, {45, 80}, {55, 100}} /* super wydajność */
  };
  static const int point_counts[6] = {2, 2, 2, 5, 5, 4};
  profile = CLAMP(profile, 0, 5);
  const CurvePoint *curve = curves[profile];
  int count = point_counts[profile];
  int temperature = temp_mc / 1000;
  if (temperature <= curve[0].temperature) return curve[0].percent;
  for (int i = 1; i < count; i++) {
    if (temperature <= curve[i].temperature) {
      const CurvePoint *left = &curve[i - 1], *right = &curve[i];
      return left->percent + (right->percent - left->percent) *
          (temperature - left->temperature) / (right->temperature - left->temperature);
    }
  }
  return curve[count - 1].percent;
}

static gboolean apply_profile(FanPlugin *self, gboolean report_error, GtkWindow *parent) {
  int temp;
  if (!peak_temperature(&temp)) {
    if (report_error) show_error(parent, _("Nie znaleziono dostępnego czujnika temperatury; profil automatyczny nie został uruchomiony."));
    return FALSE;
  }
  GPtrArray *channels = scan_channels(self); GError *error = NULL;
  int percent = profile_percent(self->active_profile, temp);
  if (self->invert_pwm) percent = 100 - percent;
  gboolean ok = TRUE;
  for (guint i = 0; i < channels->len; i++) {
    FanChannel *c = g_ptr_array_index(channels, i);
    int raw = c->minimum + (c->maximum - c->minimum) * percent / 100;
    if (!write_int(c->enable_path, 1, &error) || !write_int(c->pwm_path, raw, &error)) { ok = FALSE; break; }
  }
  if (!ok) {
    for (guint i = 0; i < channels->len; i++) {
      FanChannel *c = g_ptr_array_index(channels, i);
      gpointer old = g_hash_table_lookup(self->initial_modes, c->pwm_path);
      if (old) write_int(c->enable_path, GPOINTER_TO_INT(old) - 1, NULL);
    }
  }
  if (report_error && !ok) show_error(parent, error->message);
  g_clear_error(&error); g_ptr_array_free(channels, TRUE);
  if (ok) refresh_dialog_readouts(self);
  return ok;
}

static void restore_persisted_settings(FanPlugin *self) {
  if (self->active_profile >= 0) {
    if (apply_profile(self, FALSE, NULL))
      self->profile_timer = g_timeout_add_seconds(3, profile_tick, self);
    else {
      self->active_profile = -1;
      restore_initial_modes(self);
      save_settings(self);
    }
    return;
  }
  if (!self->manual_mode) return;
  GPtrArray *channels = scan_channels(self); GError *error = NULL;
  for (guint i = 0; i < channels->len; i++) {
    FanChannel *c = g_ptr_array_index(channels, i); gpointer saved = g_hash_table_lookup(self->manual_values, c->id);
    int percent, raw;
    if (saved) percent = GPOINTER_TO_INT(saved) - 1;
    else {
      if (!read_int(c->pwm_path, &raw)) continue;
      percent = (raw - c->minimum) * 100 / (c->maximum - c->minimum);
      if (self->invert_pwm) percent = 100 - percent;
      g_hash_table_insert(self->manual_values, g_strdup(c->id), GINT_TO_POINTER(percent + 1));
    }
    if (self->invert_pwm) percent = 100 - percent;
    raw = c->minimum + (c->maximum - c->minimum) * percent / 100;
    if (!write_int(c->enable_path, 1, &error) || !write_int(c->pwm_path, raw, &error)) break;
  }
  if (error) {
    g_warning(_("Nie udało się odtworzyć ręcznych ustawień wentylatorów: %s"), error->message);
    restore_initial_modes(self);
    self->manual_mode = FALSE;
    g_clear_error(&error);
  } else save_settings(self);
  g_ptr_array_free(channels, TRUE);
}

static gboolean profile_tick(gpointer data) {
  FanPlugin *self = data;
  if (self->active_profile < 0) { self->profile_timer = 0; return G_SOURCE_REMOVE; }
  if (!apply_profile(self, FALSE, NULL)) {
    restore_initial_modes(self);
    self->active_profile = -1;
    self->profile_timer = 0;
    save_settings(self);
    return G_SOURCE_REMOVE;
  }
  return G_SOURCE_CONTINUE;
}

static void on_profile_clicked(GtkButton *button, gpointer data) {
  FanPlugin *self = data;
  GtkComboBox *combo = g_object_get_data(G_OBJECT(button), "profile-combo");
  int previous_profile = self->active_profile;
  self->active_profile = gtk_combo_box_get_active(combo);
  if (self->active_profile < 0) self->active_profile = 1;
  if (!apply_profile(self, TRUE, GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))))) {
    self->active_profile = previous_profile; return;
  }
  self->manual_mode = FALSE; save_settings(self);
  if (!self->profile_timer) self->profile_timer = g_timeout_add_seconds(3, profile_tick, self);
}

static void on_invert_toggled(GtkToggleButton *button, gpointer data) {
  FanPlugin *self = data;
  self->invert_pwm = gtk_toggle_button_get_active(button);
  GError *error = NULL;
  if (self->active_profile >= 0) {
    apply_profile(self, TRUE, GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))));
    save_settings(self);
    return;
  }
  GPtrArray *channels = scan_channels(self);
  for (guint i = 0; i < channels->len; i++) {
    FanChannel *c = g_ptr_array_index(channels, i); int raw, mode;
    if (!read_int(c->enable_path, &mode) || mode != 1 || !read_int(c->pwm_path, &raw)) continue;
    int percent = (raw - c->minimum) * 100 / (c->maximum - c->minimum);
    int reversed = c->minimum + (c->maximum - c->minimum) * (100 - percent) / 100;
    if (!write_int(c->pwm_path, reversed, &error)) break;
  }
  g_ptr_array_free(channels, TRUE);
  if (error) { show_error(GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))), error->message); g_clear_error(&error); }
  refresh_dialog_readouts(self);
  save_settings(self);
}

static void on_apply(GtkButton *button, gpointer data) {
  FanPlugin *self = data;
  if (self->profile_timer) { g_source_remove(self->profile_timer); self->profile_timer = 0; }
  self->active_profile = -1;
  FanChannel *c = g_object_get_data(G_OBJECT(button), "channel");
  GtkRange *scale = g_object_get_data(G_OBJECT(button), "scale");
  int requested_percent = (int)gtk_range_get_value(scale);
  GPtrArray *all_channels = scan_channels(self);
  for (guint i = 0; i < all_channels->len; i++) {
    FanChannel *channel = g_ptr_array_index(all_channels, i); int current;
    if (read_int(channel->pwm_path, &current)) {
      int current_percent = (current - channel->minimum) * 100 / (channel->maximum - channel->minimum);
      if (self->invert_pwm) current_percent = 100 - current_percent;
      g_hash_table_insert(self->manual_values, g_strdup(channel->id), GINT_TO_POINTER(CLAMP(current_percent, 0, 100) + 1));
    }
  }
  g_hash_table_replace(self->manual_values, g_strdup(c->id), GINT_TO_POINTER(requested_percent + 1));
  int percent = self->invert_pwm ? 100 - requested_percent : requested_percent;
  int raw = c->minimum + (c->maximum - c->minimum) * percent / 100;
  GError *error = NULL;
  for (guint i = 0; i < all_channels->len; i++) {
    FanChannel *channel = g_ptr_array_index(all_channels, i);
    if (!write_int(channel->enable_path, 1, &error)) break;
  }
  g_ptr_array_free(all_channels, TRUE);
  if (error) { restore_initial_modes(self); show_error(GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))), error->message); g_clear_error(&error); return; }
  if (!write_int(c->pwm_path, raw, &error)) {
    restore_initial_modes(self);
    show_error(GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))), error->message); g_clear_error(&error); return;
  }
  self->manual_mode = TRUE; save_settings(self); update_channel_readout(c);
}

static void on_auto(GtkButton *button, gpointer data) {
  (void)data;
  FanChannel *c = g_object_get_data(G_OBJECT(button), "channel");
  FanPlugin *self = g_object_get_data(G_OBJECT(button), "plugin");
  gpointer mode = g_hash_table_lookup(self->initial_modes, c->pwm_path);
  if (!mode) return;
  if (self->profile_timer) { g_source_remove(self->profile_timer); self->profile_timer = 0; }
  self->active_profile = -1; self->manual_mode = FALSE;
  GError *error = NULL;
  if (!write_int(c->enable_path, GPOINTER_TO_INT(mode) - 1, &error)) {
    show_error(GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(button))), error->message); g_clear_error(&error);
  }
  update_channel_readout(c);
  save_settings(self);
}

static void rebuild_dialog(FanPlugin *self) {
  if (self->dialog) { gtk_widget_destroy(self->dialog); self->dialog = NULL; }
  if (self->dialog_channels) { g_ptr_array_free(self->dialog_channels, TRUE); self->dialog_channels = NULL; }
  GPtrArray *channels = scan_channels(self); self->dialog_channels = channels;
  self->dialog = gtk_dialog_new_with_buttons(_("Sterowanie wentylatorami"), NULL,
      GTK_DIALOG_DESTROY_WITH_PARENT, _("Zamknij"), GTK_RESPONSE_CLOSE, NULL);
  gtk_window_set_default_size(GTK_WINDOW(self->dialog), 440, -1);
  GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(self->dialog));
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(box), 14); gtk_container_add(GTK_CONTAINER(area), box);
  GtkWidget *profile_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  GtkWidget *profile_combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Cichy"));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Normalny"));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Wydajne chłodzenie"));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Ultra cichy"));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Średni"));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(profile_combo), _("Super wydajność"));
  gtk_combo_box_set_active(GTK_COMBO_BOX(profile_combo), self->active_profile >= 0 ? self->active_profile : 1);
  GtkWidget *profile_button = gtk_button_new_with_label(_("Uruchom automat"));
  g_object_set_data(G_OBJECT(profile_button), "profile-combo", profile_combo);
  g_signal_connect(profile_button, "clicked", G_CALLBACK(on_profile_clicked), self);
  gtk_box_pack_start(GTK_BOX(profile_row), profile_combo, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(profile_row), profile_button, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(box), profile_row, FALSE, FALSE, 0);
  GtkWidget *invert = gtk_check_button_new_with_label(_("Odwróć sterowanie PWM (100% → 0, 0 → 100%)"));
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(invert), self->invert_pwm);
  g_signal_connect(invert, "toggled", G_CALLBACK(on_invert_toggled), self);
  gtk_box_pack_start(GTK_BOX(box), invert, FALSE, FALSE, 0);
  GtkWidget *profile_note = gtk_label_new(_("Profil programowy reaguje na najwyższą temperaturę wykrytą w systemie."));
  gtk_label_set_line_wrap(GTK_LABEL(profile_note), TRUE); gtk_widget_set_halign(profile_note, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(box), profile_note, FALSE, FALSE, 0);
  if (channels->len == 0) {
    GtkWidget *label = gtk_label_new(_("Nie znaleziono kanałów PWM obsługiwanych przez hwmon."));
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE); gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
  }
  for (guint i = 0; i < channels->len; i++) {
    FanChannel *c = g_ptr_array_index(channels, i);
    int raw = 0, mode = 0; read_int(c->pwm_path, &raw); read_int(c->enable_path, &mode);
    GtkWidget *frame = gtk_frame_new(c->label); GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(row), 8); gtk_container_add(GTK_CONTAINER(frame), row);
    (void)raw; (void)mode;
    GtkWidget *label = gtk_label_new(""); c->status_label = label;
    gtk_widget_set_halign(label, GTK_ALIGN_START); update_channel_readout(c);
    gtk_box_pack_start(GTK_BOX(row), label, FALSE, FALSE, 0);
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gpointer saved_percent = g_hash_table_lookup(self->manual_values, c->id);
    double slider_percent = saved_percent ? GPOINTER_TO_INT(saved_percent) - 1 : 30.0;
    gtk_range_set_value(GTK_RANGE(scale), slider_percent);
    c->scale = scale; g_object_set_data(G_OBJECT(scale), "channel", c);
    g_signal_connect(scale, "value-changed", G_CALLBACK(on_manual_scale_changed), self);
    gtk_scale_set_digits(GTK_SCALE(scale), 0); gtk_scale_set_draw_value(GTK_SCALE(scale), TRUE);
    gtk_box_pack_start(GTK_BOX(row), scale, FALSE, FALSE, 0);
    GtkWidget *actions = gtk_button_box_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_button_box_set_layout(GTK_BUTTON_BOX(actions), GTK_BUTTONBOX_END);
    GtkWidget *auto_button = gtk_button_new_with_label(_("Przywróć tryb początkowy"));
    GtkWidget *apply = gtk_button_new_with_label(_("Włącz tryb ręczny"));
    g_object_set_data(G_OBJECT(auto_button), "channel", c); g_object_set_data(G_OBJECT(auto_button), "plugin", self);
    g_object_set_data(G_OBJECT(apply), "channel", c); g_object_set_data(G_OBJECT(apply), "plugin", self);
    g_object_set_data(G_OBJECT(apply), "scale", scale);
    g_signal_connect(auto_button, "clicked", G_CALLBACK(on_auto), self);
    g_signal_connect(apply, "clicked", G_CALLBACK(on_apply), self);
    gtk_container_add(GTK_CONTAINER(actions), auto_button); gtk_container_add(GTK_CONTAINER(actions), apply);
    gtk_box_pack_start(GTK_BOX(row), actions, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(box), frame, FALSE, FALSE, 0);
  }
  ensure_control_border_style();
  style_control_tree(self->dialog);
  gtk_widget_show_all(self->dialog);
  if (!self->dialog_refresh_timer)
    self->dialog_refresh_timer = g_timeout_add_seconds(1, dialog_refresh_tick, self);
}

static void on_dialog_response(GtkDialog *dialog, gint response, gpointer data) {
  (void)response;
  FanPlugin *self = data;
  if (self->manual_apply_timer) {
    g_source_remove(self->manual_apply_timer); self->manual_apply_timer = 0;
    apply_manual_slider(self);
  }
  if (self->dialog_refresh_timer) { g_source_remove(self->dialog_refresh_timer); self->dialog_refresh_timer = 0; }
  gtk_widget_destroy(GTK_WIDGET(dialog)); self->dialog = NULL;
  if (self->dialog_channels) { g_ptr_array_free(self->dialog_channels, TRUE); self->dialog_channels = NULL; }
}

static void on_clicked(GtkButton *button, gpointer data) {
  (void)button;
  FanPlugin *self = data; rebuild_dialog(self);
  g_signal_connect(self->dialog, "response", G_CALLBACK(on_dialog_response), self);
  gtk_window_set_transient_for(GTK_WINDOW(self->dialog), GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(self->button))));
  gtk_dialog_run(GTK_DIALOG(self->dialog));
}

static void on_plugin_free(gpointer data) {
  FanPlugin *self = data;
  save_settings(self);
  if (self->profile_timer) g_source_remove(self->profile_timer);
  if (self->dialog_refresh_timer) g_source_remove(self->dialog_refresh_timer);
  if (self->manual_apply_timer) g_source_remove(self->manual_apply_timer);
  if (self->active_profile >= 0 || self->manual_mode) restore_initial_modes(self);
  if (self->dialog) {
    g_signal_handlers_disconnect_by_data(self->dialog, self);
    gtk_widget_destroy(self->dialog);
    self->dialog = NULL;
  }
  if (self->dialog_channels) g_ptr_array_free(self->dialog_channels, TRUE);
  g_hash_table_unref(self->initial_modes);
  g_hash_table_unref(self->manual_values);
  g_free(self->config_path);
  g_free(self);
}

static void fan_construct(XfcePanelPlugin *plugin) {
  initialize_i18n();
  FanPlugin *self = g_new0(FanPlugin, 1); self->plugin = plugin;
  self->active_profile = -1;
  self->initial_modes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  self->manual_values = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  self->config_path = xfce_panel_plugin_save_location(plugin, TRUE);
  load_settings(self);
  GtkWidget *button = gtk_button_new(); self->button = button;
  GtkWidget *button_icon = gtk_image_new_from_icon_name("xfce4-fan-control", GTK_ICON_SIZE_BUTTON);
  gtk_button_set_image(GTK_BUTTON(button), button_icon);
  gtk_button_set_always_show_image(GTK_BUTTON(button), TRUE);
  gtk_widget_set_tooltip_text(button, _("Sterowanie wentylatorami"));
  ensure_control_border_style();
  style_control_tree(button);
  gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
  xfce_panel_plugin_add_action_widget(plugin, button);
  gtk_container_add(GTK_CONTAINER(plugin), button);
  g_signal_connect(button, "clicked", G_CALLBACK(on_clicked), self);
  g_signal_connect_swapped(plugin, "free-data", G_CALLBACK(on_plugin_free), self);
  gtk_widget_show(button);
  restore_persisted_settings(self);
}

XFCE_PANEL_PLUGIN_REGISTER(fan_construct)
