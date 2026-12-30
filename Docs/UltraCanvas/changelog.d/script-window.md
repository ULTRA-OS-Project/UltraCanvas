- **`UltraCanvasScriptWindow`: the Script Editor for every application with
  scripts.** ArtCreator's moved into the library, with the list of script
  permissions (`UltraCanvasScriptPermissionsWindow`) and the translations of
  both. An application hands it what its scripts find and how one is run.
  - New: a script may go on after `onRun` has returned - its lines show as
    they come, and *Run* is *Stop* until it ends (`onStop`); `OpenFile`,
    `ReadScript`, and a folder that *Open* and *Save As* begin in.
  - Doc: `Docs/UltraCanvas/UltraCanvasScriptWindow.md`; tested by
    `Tests/ScriptWindowTest.cpp`.
- **`UltraCanvasFilerWidget::SelectPaths`** makes several entries the
  selection, as `SelectPath` does for one.
