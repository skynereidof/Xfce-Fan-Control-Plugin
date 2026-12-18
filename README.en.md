# XFCE Fan Control

An XFCE Panel plugin for reading and controlling fan PWM channels exposed by Linux `hwmon`.

**Note:** fan control depends on the hardware and kernel driver. PWM is a raw control signal and does not guarantee a particular RPM. AMDGPU is read-only.

## Features

- Manual PWM control with live slider updates.
- Three software profiles: Quiet, Normal, and Cooling.
- Reversed PWM scale.
- Live PWM and RPM readouts when the driver exposes `fanN_input`.
- Persistent mode, profile, inversion, and manual values.
- A restricted Polkit helper for writes that require administrator authorization.
- Read-only PWM/RPM monitoring for AMDGPU.

## Requirements

- Linux with `hwmon` and a driver exposing `pwmN` and `pwmN_enable`.
- XFCE Panel 4.16 or later.
- GTK 3, Meson, Ninja, a C compiler, and `libxfce4panel-2.0` development files.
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

PWM channel numbers do not necessarily map one-to-one to physical fans. RPM is shown only when the matching `fanN_input` attribute is available.

## Security and limitations

- The plugin does not run as root or change sysfs permissions.
- The Polkit helper accepts only `pwmN` and `pwmN_enable` attributes under `hwmon`, validates PWM ranges, and refuses writes to AMDGPU.
- PWM changes can slow or stop a fan. Monitor hardware temperatures while tuning.
- Some laptops and fans do not expose controls through the standard `hwmon` interface.
- Profiles use the highest available temperature as a shared input and should be checked on the target machine.
- See [SECURITY.md](SECURITY.md) for reporting security issues.

## License

GPL-3.0-only. See [LICENSE](LICENSE) for the full text.

Polish version: [README.md](README.md).
