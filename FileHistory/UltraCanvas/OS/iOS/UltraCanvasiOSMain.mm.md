# UltraCanvas/OS/iOS/UltraCanvasiOSMain.mm

- **1.9.0** (2026-12-27) files another app opens with this one ("Open in", the share sheet's row of apps): copied into the sandbox and handed to the application (DeliverOpenFiles)
- **1.8.0** Apple's edit menu (UIEditMenuInteraction) and the standard edit actions; Command with X, C, V or A goes to the text system while a field is edited
- **1.7.0** resizable on iPad (no UIRequiresFullScreen): the scene's smallest size is the smallest iPhone's
- **1.6.1** a size change reaches every window, not only the one on screen
- **1.6.0** autocorrection: the focused text before the caret is the keyboard's document; field kinds pick the keyboard
- **1.5.0** the safe area and the keyboard: the frame inside them, the status bar and home indicator shown
- **1.4.0** an iPad's trackpad or mouse (indirect-pointer touches, hover, scrolling) and the pointer's shape
- **1.3.0** UITextInput: composition (marked text) and the hardware keyboard through the text system while editing
- **1.2.0** the UIScene lifecycle: a scene delegate owns the window and the foreground events
- **1.1.0** the view takes the software keyboard (UIKeyInput) and hardware keys
- **1.0.0**
