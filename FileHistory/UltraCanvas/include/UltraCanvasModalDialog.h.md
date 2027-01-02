# UltraCanvas/include/UltraCanvasModalDialog.h

- **3.17.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **3.17.0** (2026-12-22) FileDialogConfig::picturePixels: the Settings of a picture type show what the file will look like
- **3.16.2** AutoSizeToContent: the widened width sticks and maxWidth caps it.
- **3.16.1** The file dialog has a minimize button too.
- **3.16.0** The file dialog: Home and Computer buttons before Up (ShowDrivesMenu), the home folder when nothing is given or remembered, resizable and maximizable.
- **3.15.0** The redesigned alert: a round badge tinted in the type colour with a drawn glyph (media/icons/dialog/), an optional heading above the message (DialogConfig::heading, SetHeading), the buttons at the trailing edge with the default answer last and in the accent, the footer on a band of its own under a hairline; type colours for light and dark (GetTypeColor, "dialog.*" roles)
- **3.14.0** InputDialogConfig::iconAboveInput: a picture centred above the input field (the Unlock dialog's lock), in the dialog's text colour; ShowInputDialog(config, ...)
- **3.13.0** SetStyle: a change of type sizes only keeps the dialog following the theme, and ApplyTheme keeps the sizes set; OnThemeChanged keeps the message on the panel
- **3.12.0** DestructiveOutlineStyle: a destructive answer beside the default one follows the theme (its button surface, the danger colour)
- **3.11.0** SetMessageVisible: a dialog whose elements say what its message says keeps the message and details as text it answers with, without showing them a second time
- **3.10.2** An input dialog wraps its prompt and grows to fit it (it was one line with an ellipsis in a window of fixed height); the prompt is shown once
- **3.10.1** DialogConfig is no longer alwaysOnTop: a dialog stayed above every other application's windows on X11, macOS and Windows; it is kept above its parent (WM_TRANSIENT_FOR, the owner window, a child window on macOS)
- **3.10.0** FromTheme sets the message and details sizes; the SetStyle rule; a dialog that follows by default takes the theme once built (a file dialog again after its browser)
- **3.9.1** The dialog enums and FileFilter moved to UltraCanvasDialogTypes.h (included here), so UltraCanvasFilerWidget.h no longer includes this header
- **3.9.0** ModalDialogStyle::FromTheme; ApplyTheme colours the dialog's surface, message and footer buttons (by role) from the theme, so a dialog can follow it
- **3.8.0**
