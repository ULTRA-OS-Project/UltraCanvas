- **A window destroyed with its elements inside has them forget it first.**
  The elements go last, from the base classes' destructors, once the window's
  own has finished; until now they kept naming it, so a destructor that
  reached for the window called into a half-destroyed object, and removing a
  child (a Filer's rename box or compress fields still open at exit) read the
  dying window's focused element. `~UltraCanvasWindowBase` now calls
  `ForgetDestroyedWindow` (new, `UltraCanvasUIElement`) on every element it
  holds, so `GetWindow()` is null from then on - also for an element the
  program keeps alive after the window is gone, which used to keep a dangling
  pointer for good. The elements whose `SetWindow` hands the window to parts
  outside their children pass it on to the same parts: Container and
  ListView (their scrollbars), TreeView (its scrollbar), Dropdown and
  AutoComplete (the popup list), DatePicker (the calendar), TimePicker (the
  popup) and FontPicker (its two lists). The destructors that take an
  overlay, event filter or popup off their window (FileDragIcon, ColorPicker,
  ToolGroupButton, ToolPanelStack, MediaViewer, the Filer) already skip a
  null window. **WindowShutdownTest** checks it: an element destroyed with
  its window finds no window, one kept alive names none, and neither does a
  kept date picker's calendar.
- **The Filer's "Run or open" question is translated.** Its question, note
  and buttons went to the screen in English in every language; the two new
  texts are in all 31 catalogues.
