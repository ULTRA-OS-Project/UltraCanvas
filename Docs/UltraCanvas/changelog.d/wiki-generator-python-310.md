- **The wiki generator runs on the runner's Python 3.10.** The first
  `llms-regenerate.yml` run of `scripts/generate_wiki.py` (0.9.642) stopped
  at once, and with it the regeneration of `llms.txt`, so the wiki pages did
  not come up to date then: a backslash inside an f-string's expression,
  which Python 3.12 accepts and the runner's 3.10 refuses. The line is
  rewritten, and `scripts/tests/test_scripts_compile.py` compiles every
  script under `scripts/` in the source checks, which run on the same
  Python.
