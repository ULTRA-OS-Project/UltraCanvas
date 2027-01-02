- **The six server packages name their licence in the form setuptools keeps
  supporting.** FontMirror, OAuthCallback, ChatCubeRelay, UltraAIModelServer,
  UltraAIPool and UltraStorePortal said `license = { text = "MIT" }` in their
  `pyproject.toml`. Setuptools has deprecated that form and supports it until
  18 February 2027; a release after that may refuse it, and a fresh install
  of any of them, on a server or in CI, would then fail. They say
  `license = "MIT"` and ask for setuptools 77.0.3 or later, which `pip`
  fetches itself. What is installed is the same but for the name of that
  field (`License-Expression`).
