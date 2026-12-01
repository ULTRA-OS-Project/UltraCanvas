- **The MobilePC emulator test checks what each application read.** UltraPaint
  opens a JPEG, UltraFiler a folder and ArtCreator an SVG from the APK's own
  media, and `scripts/android-mobilepc-smoke.sh` fails unless each reports
  the picture's size, the folder's entries and the drawing's shapes - so
  libvips decoding a JPEG and a folder listing on Android are checked on every
  run, not only that the applications start.
