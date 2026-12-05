- **The Apps window can show its groups as group boxes.** A switch at the
  window's top left - *Cards* / *Group boxes* - changes the display, and the
  window remembers it (`appsDisplay` in the desktop's settings; UOS-Settings
  > Desktop > *Apps window* sets it too). As group boxes each group is a
  titled box with its tiles inside:
  - *Pinned apps* - the taskbar's pins, in its order - beside *Recently used
    apps*. Pinned shows only when there are pins; either box alone takes the
    whole row. Pinning or unpinning from a tile's menu updates it at once.
  - the *ULTRA OS app suite* across the window;
  - then the categories two side by side, the two of a row as high as each
    other, the last of an odd number across its row.
  Dragging a tile onto a category's box moves the application, as on the
  cards.
- **An ULTRA OS app suite group.** UltraFiler, UltraOffice, UltraPaint,
  ArtCreator, UltraVideo, UltraClipboard, UltraToDo, UltraSnip, UltraStore
  and UltraAI - those that are installed, in that order - are a group of
  their own after Recent, in both displays. An application is recognised by
  its name or its program (`ultrastore`, `UltraAIApp.exe`), not by one of
  its actions; it stays in its own category too. Like Recent, the suite is
  no target for *Move to* or a drag.
- Tested by `Tests/UltraDesktopAppCategoriesTest.cpp` (the two groups, the
  setting across a save) and `Tests/UltraDesktopAppStarterTest.cpp` (the
  boxes, their rows, the switch).
