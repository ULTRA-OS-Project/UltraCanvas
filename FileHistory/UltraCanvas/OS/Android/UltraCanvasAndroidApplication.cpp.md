# UltraCanvas/OS/Android/UltraCanvasAndroidApplication.cpp

- **1.6.0** (2026-12-31) WindowDecoratedBy: a modal window's title bar in desktop mode takes presses
- **1.9.0** OpenAppSettingsAndroid; the files another app hands over (nativeOnOpenFiles)
- **1.8.0** the phone's dark mode and text size (DetectHostAppearanceNative), read again when they change
- **1.7.1** a tap on the field that has the caret asks for the soft keyboard again: one put away with the back button stayed away (ShowKeyboardForTapOnCaret)
- **1.7.0** OpenURLAndroid: an address opened by UltraCanvasActivity.openUrl (ACTION_VIEW)
- **1.6.1** a pending keyboard hide waits while a finger is down: a tap on Next that focused the next field closed the keyboard all the same
- **1.6.0** the soft keyboard's height, reported by the activity: the phone's windows are laid out above it (ApplyKeyboardHeight)
- **1.5.0** the phone's windows are a stack (UltraCanvasScreenWindowStack): the top one presents and takes the finger, the keys and the back button; a gesture stays with the window it began in
- **1.4.0** a finger's mouse events are marked fromTouch, so its drag over a scroll view scrolls it
- **1.3.0** desktop mode: input, the keyboard's window and the composite (UltraCanvasAndroidDesktop)
- **1.2.0** the first tap is logged with the element it landed on
- **1.1.0** RegisterPlatformBundledFonts: the bundled fonts' registration, shared with a tool
- **1.0.1** InitializeNative marks the application initialized, so Run() runs
- **1.0.0**
