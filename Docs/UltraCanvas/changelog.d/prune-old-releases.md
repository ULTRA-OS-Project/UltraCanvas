- **GitHub keeps the releases of the newest versions only.** Every version of
  `main` is a release of about 1 GB, and none was ever removed: 365 of them,
  342 GB. Every six hours `.github/workflows/release-prune.yml`
  (`scripts/prune_releases.py`) now deletes all but the newest five versions
  and the newest two that begin a series (`x.y.0`). The tags stay, and so do
  the releases that are not versions, whose files applications download
  (`translation-models-r1`, `whisper-server-v1.9.0-r1`). A link to an older
  version's release page or archive on GitHub no longer works; the SDK
  website is not touched.
