- **UltraRTC's module docs are compiled in CI.** The README's first example
  called the reader's own `Signal`, `Decode` and `Show` without declaring
  them, and the probe example of `ApiStatus.md` the test tool's macros; both
  declare them now, and `Docs/Modules/UltraRTC` is on
  `check_doc_examples.py`'s list of checked module docs
  (`CHECKED_MODULE_DOCS`, `doc-examples.yml`).
