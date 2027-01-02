- **The dock takes half the height it did, or none.** In the layout *Top strip
  and dock* windows ended 88 px above the screen's foot: the dock and the gaps
  around it were all kept free. The dock has a window of its own above the
  programs' windows now, and they leave it its own height alone - 44 px, as it
  comes. It floats while nothing is near; a window that comes down to it has it
  lie down on the screen's edge, without a gap.
- **Small icons that grow under the pointer.** The dock's icons are 24 px and
  grow to twice that as the pointer comes to them, the ones beside it less, with
  the program's name over the one pointed at; a program without an icon has its
  letter grow. They grow over the windows, which lose nothing for it.
- **The dock can be chosen**: small, medium or large icons; growing to 150 % or
  200 %, or not at all; with or without names; always visible, out of the way
  when a window needs the space, or hidden until the pointer is at the screen's
  edge. In the right-click menu of the dock and of the wallpaper under *Dock*,
  and in UOS-Settings on *Desktop > Dock*. One setting for every screen with a
  dock (`dock` in the settings file).
- **A dock with many programs shows them all.** Where they would not fit, the
  icons stand closer together and then get smaller, down to 16 px, and grow
  under the pointer to the size they always grow to. Only a dock that is full
  with 16 px icons scrolls.
- **The taskbar can hide too**, on any edge: out of the way when a window needs
  the space, or until the pointer is at its edge of the screen. The windows have
  the whole screen then, but for the toolbar. In the right-click menu of the bars
  and of the wallpaper under *Taskbar*, which held the edge alone, and in
  UOS-Settings on *Desktop > Taskbar* (`taskbarShow` in the settings file).
- The dock has soft edges over whatever is behind it, on Windows too. Only on
  X11 without a compositing manager it is cut to its outline, and a hidden dock
  or taskbar leaves a thin line there to be called by.
