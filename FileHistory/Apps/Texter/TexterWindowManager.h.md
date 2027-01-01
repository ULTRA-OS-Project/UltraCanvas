# Apps/Texter/TexterWindowManager.h

- **1.2.0** (2026-12-18) the tab list order and the dark document background changed in one window reach the others at once (onSharedSettingsChanged)
- **1.1.0** LineCountOf: the lines of a file open in any of the windows
- **1.0.3** the drop point's conversion and the test for a window's content are the editor's (ScreenPointFromEvent, ContentContainsScreenPoint): the editor asks them of itself too, so that a tab let go over its own window stays
- **1.0.2** a dragged-out tab's drop point is turned into the windows' own screen units before it is compared with them (at a display scale above 1 the drop missed the window under it on X11 and Windows), and the window made for a tab dropped on no window opens at the drop point
- **1.0.1** FindEditorAtScreenPoint measures from the window's content, not its frame
- **1.0.0** out of main.cpp, unchanged
