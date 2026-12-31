- **The SDK server names the newest version of each platform.**
  `scripts/upload-sdk-website.sh` (0.6.0) writes `LATEST-<OS>-<arch>`
  (`LATEST-MacOS-arm64`) beside `LATEST` for every archive it uploads, also
  with `--keep-latest`, never back to an older version. `--latest <version>`
  sets them with `LATEST`, and removes one that names a newer version when
  `<version>` has no archive for that platform. The script has tests
  (`scripts/tests/test_upload_sdk_website.py`), against a stand-in for `sftp`.
