- **A cloud call's failure says why in the user's language.**
  `UltraCloud::Result` carries the message twice: `message` in English, for a
  log, a bug report and a test, and `localMessage`; `ShownMessage()` is the
  one for a window. What a server said is in both, word for word.
  - `TrBoth` / `LocalisedText` (UltraLocalisation) build such a pair;
    `extract_ui_strings.py` collects its texts.
  - `UltraNet_ResultText` (`UltraNetResultText.h`), `VirtualFSResultText`
    (`UltraCanvasVirtualFSText.h`) and `UltraVault::UnlockStatusText`
    (`UltraVaultText.h`) put a network, a file system and a vault result into
    words; all three are header-only, so the modules still link no
    translations.
  - The messages of phones and cameras (`UltraCanvasPortableDevices`) are
    translated.
- **`UltraCanvasFilerWidget`: file types read as people write them, in every
  language.** A type that is no format's own name has a whole description:
  "Text File" instead of "Text Text", "Java Archive" instead of "Java Archive
  Archive", "TrueType Font" instead of "TrueType Font Font", "Dynamic Link
  Library", "Installer", "C++ Source".
