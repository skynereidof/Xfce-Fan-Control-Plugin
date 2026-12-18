#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int parse_int(const char *text, int *out) {
  char *end = NULL; errno = 0; long value = strtol(text, &end, 10);
  if (errno || end == text || *end != '\0' || value < INT_MIN || value > INT_MAX) return 0;
  *out = (int)value; return 1;
}

static int read_value(const char *path, int *out) {
  FILE *f = fopen(path, "r"); if (!f) return 0;
  char buf[64]; int ok = fgets(buf, sizeof buf, f) != NULL; fclose(f);
  if (!ok) return 0;
  buf[strcspn(buf, "\r\n")] = '\0'; return parse_int(buf, out);
}

static int is_amdgpu_control(const char *resolved) {
  const char *slash = strrchr(resolved, '/'); if (!slash) return -1;
  char parent[PATH_MAX]; size_t len = (size_t)(slash - resolved);
  if (len >= sizeof parent) return -1;
  memcpy(parent, resolved, len); parent[len] = '\0';
  char *namepath = NULL;
  if (asprintf(&namepath, "%s/name", parent) < 0) return -1;
  FILE *f = fopen(namepath, "r"); free(namepath);
  if (!f) return -1;
  char name[128]; int ok = fgets(name, sizeof name, f) != NULL; fclose(f);
  if (!ok) return -1;
  name[strcspn(name, "\r\n")] = '\0';
  return strcmp(name, "amdgpu") == 0 ? 1 : 0;
}

static int safe_pwm_path(const char *input, char *resolved, size_t size, int *is_enable, int *index) {
  if (strncmp(input, "/sys/class/hwmon/", 17) != 0) return 0;
  if (!realpath(input, resolved) || strncmp(resolved, "/sys/devices/", 13) != 0) return 0;
  char *last = strrchr(resolved, '/'); if (!last) return 0;
  const char *name = last + 1;
  if (strncmp(name, "pwm", 3) != 0) return 0;
  char *end = NULL; long n = strtol(name + 3, &end, 10);
  if (end == name + 3 || n < 1 || n > 32) return 0;
  *is_enable = 0;
  if (strcmp(end, "_enable") == 0) *is_enable = 1;
  else if (*end != '\0') return 0;
  *index = (int)n;
  /* The resolved file must live in an hwmonN directory. */
  char *p = strstr(resolved, "/hwmon/hwmon");
  if (!p) return 0;
  p += strlen("/hwmon/hwmon");
  if (*p < '0' || *p > '9') return 0;
  while (*p >= '0' && *p <= '9') p++;
  if (*p != '/') return 0;
  return strlen(resolved) < size;
}

static int write_value(const char *path, int value) {
  char resolved[PATH_MAX]; int enable = 0, index = 0;
  if (!safe_pwm_path(path, resolved, sizeof resolved, &enable, &index)) {
    fprintf(stderr, "Rejected non-hwmon PWM path.\n"); return 2;
  }
  int amd_control = is_amdgpu_control(resolved);
  if (amd_control != 0) {
    fprintf(stderr, amd_control > 0
        ? "AMDGPU fan control is disabled; this channel is read-only.\n"
        : "Cannot verify hwmon device name; refusing PWM write.\n");
    return 2;
  }
  if (enable) {
    if (value < 0 || value > 5) { fprintf(stderr, "Invalid pwm_enable mode.\n"); return 2; }
  } else {
    char *slash = strrchr(resolved, '/'); if (!slash) return 2;
    size_t parent_len = (size_t)(slash - resolved);
    char *parent = strndup(resolved, parent_len), *minpath = NULL, *maxpath = NULL;
    int minimum = 0, maximum = 255;
    if (!parent || asprintf(&minpath, "%s/pwm%d_min", parent, index) < 0 ||
        asprintf(&maxpath, "%s/pwm%d_max", parent, index) < 0) {
      free(parent); free(minpath); free(maxpath); return 2;
    }
    read_value(minpath, &minimum); read_value(maxpath, &maximum);
    free(parent); free(minpath); free(maxpath);
    if (maximum <= minimum || value < minimum || value > maximum) {
      fprintf(stderr, "PWM value is outside the channel range.\n"); return 2;
    }
  }
  FILE *f = fopen(resolved, "w");
  if (!f) { fprintf(stderr, "Cannot open PWM control: %s\n", strerror(errno)); return 1; }
  int ok = fprintf(f, "%d\n", value) > 0 && fflush(f) == 0;
  int saved_errno = errno; fclose(f);
  if (!ok) { fprintf(stderr, "Cannot write PWM control: %s\n", strerror(saved_errno)); return 1; }
  return 0;
}

int main(int argc, char **argv) {
  if (argc != 3) { fprintf(stderr, "Usage: xfce-fan-control-helper SYSFS_PWM_PATH INTEGER\n"); return 2; }
  int value;
  if (!parse_int(argv[2], &value)) { fprintf(stderr, "Invalid integer value.\n"); return 2; }
  return write_value(argv[1], value);
}
