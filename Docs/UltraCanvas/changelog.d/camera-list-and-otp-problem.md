- **The camera list of `UltraCanvasVideoRecorderElement` in the person's
  language.** "Default camera", "(default)" and "No camera found" were always
  English. The selector is wider on a wide bar, so a longer camera name is
  shown whole. `GetCameraLabel` returns the text by value.
- **`Otp::Result::problem`** says what is wrong with a setup code or key
  (`NotOtpAuth`, `MigrationUri`, `SecretNotBase32`, `SecretTooShort`), so that
  an application can tell the person in their language; `message` stays the
  English text for a log.
