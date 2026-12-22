# XFCE Fan Control

An XFCE Panel plugin for reading and controlling fan PWM channels exposed by Linux `hwmon`.

**Note:** fan control depends on the hardware and kernel driver. PWM is a raw control signal and does not guarantee a particular RPM.

## Features

- Manual PWM control with live slider updates.
- A dedicated fan icon in the XFCE Panel.
- Black borders on buttons, slider tracks, and slider handles.
- Six software profiles: Ultra Quiet, Quiet, Normal, Cooling, Medium, and Super Performance.
- Reversed PWM scale.
- Live PWM and RPM readouts when the driver exposes `fanN_input`.
- Persistent mode, profile, inversion, and manual values.
- A restricted Polkit helper for writes that require administrator authorization.

## Requirements

- Linux with `hwmon` and a driver exposing `pwmN` and `pwmN_enable`.
- XFCE Panel 4.16 or later.
- GTK 3, Meson, Ninja, gettext, a C compiler, and `libxfce4panel-2.0` development files.
- Polkit and `pkexec` for writes requiring administrator authorization.

## Build and install

Install the GTK 3 and XFCE Panel development packages for your distribution, then run from the repository root:

```sh
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
xfce4-panel -r
```

Add **Fan Control** from the panel's **Items** dialog. Polkit requests administrator authentication when a protected write is first needed.

To build without installing, run only the first two commands. Building does not require administrator privileges.

## License

GPL-3.0-only. See [LICENSE](LICENSE) for the full text.

## Language

The interface follows the system message locale (`LC_MESSAGES`). Polish is used for Polish locales; English is selected for every other locale.

Polish version: [README.md](README.md).
