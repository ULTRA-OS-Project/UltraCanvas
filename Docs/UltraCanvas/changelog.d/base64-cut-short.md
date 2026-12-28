- **A Base64 text cut short could end the application.** `Base64Decode` threw
  for two or three characters ending in `=` - `i==` as the picture of an
  OpenDocument drawing (found by the fuzzer in CI), as an encoded word in an
  e-mail's subject, or in a messenger's data. It now answers what is there.
