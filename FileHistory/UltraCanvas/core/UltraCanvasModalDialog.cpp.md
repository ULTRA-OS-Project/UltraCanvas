# UltraCanvas/core/UltraCanvasModalDialog.cpp

- **3.14.2** (2027-01-01) the corners are the theme's
- **3.14.1** (2026-12-27) the file dialog's folders: names are in the order of the interface's language, accents with their letter
- **3.14.0** the file dialog's path has UltraCanvas' right-click menu: Open folder, Copy path
- **3.13.0** the file dialog hands the picture's pixels (FileDialogConfig::picturePixels) to the save settings it opens, for their preview
- **3.12.1** ShowModal finds the window it opens over with FindActiveWindow (the same lookup)
- **3.12.0** the file dialog's tree opens with UltraFiler's pinned folders (its tree's "Pinned" section, UltraCanvasFilerPins.h) above the places and drives
- **3.11.4** the file dialog in the dark look: Home, Computer, Up, Settings and the view glyphs drawn in the text colour (they were black on the dark panel), the path breadcrumb in the theme's colours, the view tooltip through Tr
- **3.11.3** the width the footer row needs sticks: laid out at it, kept by the height step
- **3.11.2** the file dialog's captions, its Home folder, messages and tooltips go through Tr
- **3.11.1** the Save dialog's "Drag to Folder" caption wraps onto two lines instead of being cut
- **3.11.0** an input dialog's iconAboveInput: a picture centred above its field, in the message colour (the Unlock dialog's lock)
- **3.10.0** a SetStyle that changes only the type sizes keeps the dialog following the theme (the Filer's and the Save settings' dialogs stopped following when they set their fonts), and a theme change keeps the sizes set: the message and details sizes by hand, the buttons' buttonFontSize over ButtonStyle::FromTheme's; the message stays on the dialog's panel through a theme change (it took the theme's well, a box behind the text)
- **3.9.4** a destructive answer beside the default one (Delete permanently) is the theme's button outlined in the theme's danger colour: it was a fixed light pink fill with dark red text in a dark dialog too
- **3.9.3** the Save dialog opens a type's Settings at its own type size
- **3.9.2** nor by a popup's own window
- **3.9.1** a dialog without a parent is not placed by the tooltip's window
- **3.9.0** ModalDialogStyle::FromTheme, ApplyTheme
- **3.8.0**
