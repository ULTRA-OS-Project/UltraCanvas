- **CI: the macOS disk image upload is retried once**. If the first upload
  fails, a second step uploads the image again and overwrites what the
  failed attempt left. A network timeout to the artifact service no longer
  fails a macOS row that took up to five hours to build. A second failure
  still fails the row.
