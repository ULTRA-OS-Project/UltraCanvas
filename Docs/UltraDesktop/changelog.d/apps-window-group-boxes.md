- **The Apps window has three displays: group boxes, cards and the tree.**
  A switch at the window's top left - *Group boxes*, *Cards*, *Tree* -
  changes the display, and the window remembers it (`appsDisplay` in the
  desktop's settings, the group boxes unless chosen otherwise; UOS-Settings > Desktop > *Apps
  window* sets it too). The tree beside a list, removed in 0.4.32, is back
  as it was: the group chosen, the rows opened and the scroll position kept
  while the filter is typed in, an application dragged from the list onto
  a category's row; a settings file whose old `appsView` was the tree opens
  on it. As group boxes each group is a titled box with its tiles inside:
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
- **A long name breaks where a person would break it.** A tile's name that
  does not fit on one line goes on two after a space, a `-`, a `.` or a
  `_`, or where a small letter meets a capital - *Ultra / Clipboard*,
  *SmartHome / Center*, *UltraNet / Monitor* - instead of in the middle of a
  word (*UltraClipboa-rd*).
- **The tiles follow the window's width.** A resize that changes how many
  tiles a line holds lays them out again at once: the suite's box takes a
  second line when its applications no longer fit on one, and gives it
  back when the window is wide again. Before, the lines were those of the
  width the window opened at, and a narrower window cut the tiles off.
- **A magnifier in the filter box** of the Apps window, before *Find an
  application…*, in the placeholder's colour - the same magnifier, at the
  same size, as UltraNotifications' *Search messages* field.
- Tested by `Tests/UltraDesktopAppCategoriesTest.cpp` (the two groups, the
  setting across a save) and `Tests/UltraDesktopAppStarterTest.cpp` (the
  boxes, their rows, the tree kept across a rebuild, the switch).
