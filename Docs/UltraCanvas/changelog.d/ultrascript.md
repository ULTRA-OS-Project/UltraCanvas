- **UltraScript, the scripting language, runs inside an application**
  (`UltraCanvas/include/UltraScript/`, `Docs/Modules/UltraScript/README.md`):
  the specification's Modern syntax, its executor with limits on time, depth,
  text and output, a standard library, and the classes an application
  describes its objects with, which are also the reference and the
  dictionary. A script can do what the application offers and nothing else.
  ArtCreator is the first application with it. The recorder, the other two
  syntaxes and scripts across applications are still to come.
- **`VectorHistory` makes one undo step of many edits**: `BeginGroup(label)`,
  `EndGroup()`, `CancelGroup()` to take them all back, and
  `MarkGroupEdited()` for changes made without `BeginEdit`.
