# XFCE Fan Control

An XFCE Panel plugin for reading and controlling fan PWM channels exposed by Linux `hwmon`.

**Note:** fan control depends on the hardware and kernel driver. PWM is a raw control signal and does not guarantee a particular RPM.

## Features

- Manual PWM control with live slider updates.
- A dedicated fan icon in the XFCE Panel.
- Black borders on buttons, slider tracks, and slider handles.
- Six software profiles: Quiet, Normal, Cooling, Ultra Quiet, Medium, and Super Performance.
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

## Automatic profiles

Profiles run in user space. Every three seconds, the plugin reads the highest available temperature and calculates one PWM value for all controllable channels. A profile runs while the plugin is running; it does not program the BIOS/UEFI fan curve.

**Ultra Quiet** uses 20% at 30°C, 25% at 50°C, 35% at 70°C, 60% at 85°C, and 100% at 95°C. **Medium** follows the supplied graph: 33% at 29°C, 41% at 54°C, 51% at 78°C, 68% at 91°C, and 100% at 99°C. **Super Performance** uses 40% at 25°C, 60% at 35°C, 80% at 45°C, and 100% at 55°C. Values between points are linearly interpolated; outside the range, the nearest endpoint is held. New manual sliders default to 30%, while previously saved values are kept. Monitor temperatures under load, especially with Ultra Quiet and Super Performance.

PWM channel numbers do not necessarily map one-to-one to physical fans. RPM is shown only when the matching `fanN_input` attribute is available.

## Security and limitations

- The plugin does not run as root or change sysfs permissions.
- The Polkit helper accepts only `pwmN` and `pwmN_enable` attributes under `hwmon` and validates PWM ranges.
- PWM changes can slow or stop a fan. Monitor hardware temperatures while tuning, especially with Ultra Quiet.
- Some laptops and fans do not expose controls through the standard `hwmon` interface.
- Profiles use the highest available temperature as a shared input and should be checked on the target machine.
- See [SECURITY.md](SECURITY.md) for reporting security issues.

## Language

The plugin follows the system message locale (`LC_MESSAGES`). Polish and English translations are included; English is selected automatically when the system locale is English. Building requires gettext tools, including `msgfmt`.

## License

GPL-3.0-only. See [LICENSE](LICENSE) for the full text.

Polish version: [README.md](README.md).
