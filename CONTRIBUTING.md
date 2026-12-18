# Contributing

1. Build the project with Meson using the instructions in [README.md](README.md).
2. Keep changes focused and explain hardware-specific assumptions.
3. Do not broaden the Polkit helper's allowed paths or accepted attributes without a security review.
4. For fan-control changes, document what happens when sensors or writes are unavailable.
5. Include the kernel, XFCE, GTK, and relevant `hwmon` driver details when reporting a hardware issue. Remove personal data from logs before sharing.
