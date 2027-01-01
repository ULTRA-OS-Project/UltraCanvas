# UltraCanvas/include/UltraCanvasCommandRegistry.h

- **2.1.0** FindByShortcut: the command a key press names
- **2.0.0** renamed from UltraCanvasMenuRegistry (the old name is an alias); one registry per window is the rule for a program with several windows, Default() for one with a single window
- **1.1.0** toolbars too: iconName + SetIconResolver / ResolveIcon, tooltip, live state (isEnabled, isChecked, dynamicLabel), makeToolbarWidget, FindShortcutConflicts; Materialize reads the live state
- **1.0.1** the commented-out Input callback slot is gone (MenuItemType::Input is reserved, unimplemented)
