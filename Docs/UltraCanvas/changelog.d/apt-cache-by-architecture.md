- **The Linux build restores the packages of its own architecture.** The
  package cache of the x86_64 row was looked up by a name the arm64 row's
  begins with as well; the row then had arm64 packages, downloaded every
  package again, and on a slow mirror ran out of its 45 minutes. The cache is
  named by runner and architecture now, and `scripts/check_cache_keys.py`
  reports a name that stops at the runner.
