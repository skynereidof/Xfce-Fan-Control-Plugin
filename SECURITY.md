# Security policy

## Supported versions

Only the latest source on the default branch is currently maintained. No stable release has been published yet.

## Reporting a vulnerability

Please do not publish exploitable details in a public issue. Use GitHub's private vulnerability reporting for this repository if it is enabled. Include the affected commit, the impact, and steps to reproduce. If private reporting is unavailable, open a minimal issue asking for a private contact channel without posting exploit details.

The privileged helper is intentionally limited to PWM attributes under Linux `hwmon`; reports about escaping that boundary or bypassing Polkit are especially important.
