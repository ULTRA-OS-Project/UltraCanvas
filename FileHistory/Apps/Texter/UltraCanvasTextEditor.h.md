# Apps/Texter/UltraCanvasTextEditor.h

- **2.12.0** (2026-12-26) TextEditorConfig::spellAutoCorrect: misspelled words corrected while typing; Spelling Suggestions (F7)
- **2.11.0** TextEditorConfig::tabListOrder, SetTabListOrder, BuildTabListOrderMenuItems (View > Tab List Order: the order of the tab bar's drop-down list); onSharedSettingsChanged and ApplySharedSettings, so the tab list order and the dark document background reach every open window at once
- **2.10.0** LineCountOf: how many lines the tab holding a file has (a host that handed Texter a file asks it - MobilePC's emulator test)
- **2.9.3** ScreenPointFromEvent and ContentContainsScreenPoint: where a dragged-out tab was let go, in the screen's own units, and whether that is over this window
- **2.9.2** ToggleTheme sets the application's own look, not Appearance.conf
- **2.9.1** Go to Line is the library's UltraCanvasGoToLineDialog (Texter's dialogs file is gone)
- **2.9.0** the navigator beside a word-processing document (View > Navigator, F5): TextEditorConfig::documentNavigator, DocumentTab::navigator, ApplyNavigator
- **2.8.0** OpenDocumentFromPath asks for a protected document's password; DocumentTab::password
- **2.7.0** darkDocumentBackground, SetDarkDocumentBackground, ApplyDocumentLook
- **2.6.0** the status bar's spelling indicator: UpdateSpellLanguageIndicator, ShowSpellLanguageMenu
- **2.5.0** the look is the framework theme's (the desktop's, Appearance.conf over it): ApplyDarkTheme / ApplyLightTheme, TextEditorConfig::darkTheme, onThemeChanged and CreateDarkTextEditor retired; ToggleTheme writes Appearance.conf
- **2.4.0** HasOpenFile: whether a file is open in one of this window's tabs, so a file handed over by a second start is not opened twice across windows
- **2.3.0** DialogFileFilters: the Word Processing filter is FileLoader's text document types
- **2.2.0**
