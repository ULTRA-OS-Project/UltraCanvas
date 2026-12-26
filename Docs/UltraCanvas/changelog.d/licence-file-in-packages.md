- **The application packages carry the third-party licence file.**
  `THIRD_PARTY_LICENSES.md`, with the copyright lines of the bundled code, fonts
  and libraries, was in the SDK alone. It is now at the top of the Linux and
  Windows packages (the archive, the ZIP, the installer and the MSIX), in every
  macOS app's `Contents/Resources/` and in the suite's folder, and in what is cut
  out of those: UltraCanvasStart, the UltraStore packages and their runtime. A
  packager that does not find the file stops.
