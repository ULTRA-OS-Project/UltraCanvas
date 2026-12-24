- **Scripts: ArtCreator can be automated with UltraScript**
  (`Docs/ArtCreator/Scripting.md`). The new *Script* menu has a *Script
  Editor* - a script to type, run (F5), open and save, what it writes and an
  error's line below it, and a reference of everything it can say - and *Run
  Script...* for one from a file.
  - A script draws shapes, texts and paths, finds shapes by name, changes
    their place, size, angle, colours, line and text, works with layers,
    groups, pages and the selection, and runs the menus' commands
    (`app.run("align.left")`).
  - It is one undo step. One that fails changes nothing.
  - It reaches the drawing shown, not files, other programs or the network,
    and is stopped after 30 seconds or 200,000 new shapes.
