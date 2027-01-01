# UltraCanvas/OS/iOS/UltraCanvasiOSApplication.mm

- **1.10.0** (2026-12-27) OpenAppSettingsiOS: the app's page in the Settings app
- **1.9.0** Apple's edit menu for a text field: ShowEditMenuNative, and the commands it runs on the focused element (RunEditCommand); the keyboard stays while text is selected in a field
- **1.8.0** the windows are a stack (UltraCanvasScreenWindowStack): the top one presents and takes the fingers, the pointer and the keys; a press stays with the window it began in; the view's size and the background reach every window; the destructor destroys the windows
- **1.7.0** the text input and text area have an IAccessibleText now: the 1.5.0 stand-ins for the keyboard's context are gone, and their caret rect is the caret's own
- **1.6.0** a finger's mouse events are marked fromTouch, so its drag over a scroll view scrolls it
- **1.5.0** the keyboard's context from a text input or text area too (neither has an IAccessibleText)
- **1.4.0** autocorrection: the focused text before the caret as the keyboard's document; field kinds
- **1.3.0** an iPad's trackpad or mouse: buttons, hover, scrolling, the pointer's shape
- **1.2.0** composition: marked text as TextComposition, the caret rect for the IME
- **1.1.0** the software and hardware keyboards, host appearance
- **1.0.0**
