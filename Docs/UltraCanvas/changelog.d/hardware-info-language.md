- **UltraCanvasHardwareInfo's report is in the interface's language**, in all 29
  translations: the names of the rows, the titles, the notes on what cannot be
  read, the words the system answers with, and the numbers. `BuildReport`,
  `ToText` and `UltraCanvasHardwareInfoPanel` were English in every language.
  `ToJSON` stays English.
  - **`HardwareProperty::id`** is new, the same in every language: find a row by
    it, not by `name`.
  - **`HardwareSnapshot::warnings` holds `HardwareWarning`** - a `HardwareNote`
    and the technical `detail` - where it held strings. The report shows one
    sentence for each note; the JSON has the details as before.
  - A kind of processor core and a USB controller are groups with rows of their
    own. Two caches of one name (a hybrid processor's), and two memory modules
    the firmware names alike, are told apart in the panel.
  - `CPUInfo::emulation` is what the program was built for and what it runs on:
    "x64 → ARM64".
