- **The camera's switch in UltraDesktop's bar works without the administrator's
  password.** A udev rule in `ultraos-session` gives the switch of every USB
  camera to the group `video`, which the installer puts the first user into.
  Cameras connected while the package is installed have it at once. An account
  outside that group is still asked for the password.
