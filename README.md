# fprint-gui

A small Qt 6 application to enroll, test and delete fingerprints through
[fprintd](https://fprint.freedesktop.org/). Because enrollment goes through
fprintd, the fingerprints work everywhere `pam_fprintd` is used: the GDM login
screen, the GNOME lock screen, sudo, polkit and so on.

## Features

- Lists the fingerprint readers that fprintd provides.
- Pick a finger on the hand pictures. Enrolled fingers are shown in green.
- Guided enrollment with progress, live feedback and placement hints. This
  helps with small area sensors, which need many touches on different parts of
  the fingertip.
- A test mode that matches exactly like login and unlock do.
- Delete a single fingerprint or all of them.
- Recovers cleanly if fprintd restarts in the middle of an operation.

Enrolling and deleting need fprintd's `net.reactivated.fprint.device.enroll`
polkit permission. Your desktop asks for your password when needed.

## Build

Requirements: CMake ≥ 3.16, Qt 6 (Widgets, DBus), and fprintd at runtime.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

Run `fprint-gui`, or start "Fprint GUI" from the application menu.

For development, `FPRINT_GUI_SCREENSHOT_DIR=/some/dir QT_QPA_PLATFORM=offscreen
./build/fprint-gui` renders every tab to a PNG file and exits.

## Origin and credits

fprint-gui started from [Fingerprint GUI](https://github.com/RogueScholar/fingerprint-gui)
by Wolfgang Ullrich (2008–2016) and Peter J. Mello (2019–2021), which has not
been updated since 2021. It is a rewrite, not a continuation:

- **Kept:** the Device → Finger → Enroll → Test workflow, and the original
  artwork (hand pictures, finger buttons, status icons, scan animation and app
  icon).
- **Replaced:** the libfprint 0.x backend, with a client for fprintd's D-Bus
  API.
- **Removed:** the custom PAM module, the polkit agent, UPEK/libbsapi support,
  password export and the translations. fprintd and libfprint 2 now cover
  those jobs.

The artwork in `res/` is © 2008–2016 Wolfgang Ullrich and © 2019–2021 Peter J.
Mello, used under the original project's license (see `res/COPYRIGHT`).

## License

GPL-3.0-or-later OR MPL-2.0, like the original project. See `LICENSE.md` and
`LICENSES/`.
