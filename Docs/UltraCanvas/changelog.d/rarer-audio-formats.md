- **Audio: the rarer formats the system's GStreamer decodes (Linux).** `.ac3`,
  `.eac3`, `.dts`, `.amr`, `.awb`, `.spx`, `.wv`, `.ape`, `.mpc`, `.tta`, `.ra`,
  `.au` / `.snd`, `.mod`, `.xm`, `.s3m` and `.it` are in the codec registry, each
  as decodable where its plugins are installed. `.dts` and `.mod` are told from
  the text files of that name by their content.
  - `UltraCanvasAudioPlayer::GetMissingFormat()` and `GetMissingPackage()` name
    the format a file needs a decoder for and the package that brings it;
    `GetLastError()` says it in a sentence.
  - `UltraCanvasAudioPlayerElement` shows that sentence in place of the controls
    after a failed load, with an Install button that opens UltraDrivers where that
    is installed (`OffersInstall()`). A small bar says it in a few words, with the
    sentence in the tooltip (`GetFailureText()`).
  - A decoder installed while a program runs is found at the next file.
- **Musepack files no longer hold a program up for ten seconds.** The reader in
  GStreamer's libav plugin asks for more behind the end of a `.mpc` for good; the
  sound and video players end it.
- **WavPack files of WavPack 5 open** with GStreamer 1.24, which does not
  recognise them by itself.
