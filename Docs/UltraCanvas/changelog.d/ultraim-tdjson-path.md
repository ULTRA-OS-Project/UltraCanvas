- **`ULTRAIM_TDJSON_PATH` is used instead of the bundled TDLib.** The
  Telegram provider tried the library it names only after the one in
  `Plugins/UltraIM/tdlib/`, so with a bundled TDLib the variable did nothing,
  and ChatCube pointed at the test build's `libfaketdjson` talked to
  Telegram's servers. The library it names is now the only one tried; if it
  does not load, the sign-in says so and names the path.
