# Events and callbacks

An application reacts to the user in two ways:

1. **Callbacks** - named `std::function` members on each element
   (`onClick`, `onTextChanged`, `onSelectionChanged`, `onWindowClosing` ...).
   This is what almost all application code uses. Every element's callbacks
   are listed on its page under **Callbacks**; all of them together are in
   the [Callback index](Callback-Index.md).
2. **Events** - the raw `UCEvent` stream (mouse, keyboard, touch, drag and
   drop, window events), handled by overriding `OnEvent` in a custom element,
   by an element's generic `eventCallback`, or by a window's event filter.

## Callbacks

A callback is a public member you assign a lambda to:

```cpp
auto save = std::make_shared<UltraCanvasButton>("Save", Tr("Save"));
save->onClick = [this]() { SaveDocument(); };

auto zoom = std::make_shared<UltraCanvasSlider>("Zoom");
zoom->SetRange(10, 400);
zoom->onValueChanging = [this](float v) { PreviewZoom(v); };   // while dragging
zoom->onValueChanged  = [this](float v) { ApplyZoom(v); };     // when settled

auto name = std::make_shared<UltraCanvasTextInput>("Name");
name->onTextChanged  = [this](const std::string& text) { Validate(text); };
name->onEnterPressed = [this](const std::string& text) { Submit(text); return true; };
```

<!-- doc-check: void SaveDocument(); void PreviewZoom(float); void ApplyZoom(float); void Validate(const std::string&); void Submit(const std::string&); -->

Conventions, true across the framework:

- Names start with `on` and say what happened: `onItemClicked`,
  `onSelectionChanged`, `onValueChanging` (continuous) versus
  `onValueChanged` (final).
- A callback that returns **`bool`** lets you decide: `true` means *handled*
  or *allow* - `onEnterPressed` returning `true` consumes the key,
  `onWindowClosing` returning `false` keeps the window open,
  `onPopupAboutToClose` returning `false` keeps a popup open.
- An unset callback is simply not called; assigning `nullptr` removes one.
- Some elements also have a setter (`SetOnClick(...)`), a builder method
  (`ButtonBuilder::OnClick(...)`), or a *provider* callback that the element
  calls to ask for data rather than to report an event - `tooltipProvider`,
  `tickLabelFormatter`, `hoverText`. These are listed with the callbacks.
- Callbacks are always called on the UI thread.

### Callbacks every element has

Inherited from [`UltraCanvasUIElement`](Elements/UltraCanvasUIElement.md):

| Callback | Signature | Use |
|---|---|---|
| `eventCallback` / `SetEventCallback` | `bool(const UCEvent&)` | Sees every event the element receives before its default handling; return `true` to consume it |
| `onPopupOpened` | `void()` | The element was opened as a popup (`OpenPopup`) |
| `onPopupAboutToClose` | `bool(ClosePopupReason)` | The popup is about to close (click outside, Escape, manual ...); `false` keeps it |
| `onPopupClosed` | `void(ClosePopupReason)` | The popup has closed |

Containers add `SetScrollChangedCallback`, `SetChildAddedCallback` and
`SetChildRemovedCallback` ([Container](Elements/UltraCanvasContainer.md#callbacks));
windows add `onWindowClosing`, `onWindowClosed`, `onWindowResize`,
`onWindowMove`, `onWindowFocus`, `onWindowBlur`, `onWindowMinimize`,
`onWindowMaximize`, `onWindowRestore`, `onWindowShow`, `onWindowHide`,
`onFrameRendered` ([WindowBase](Elements/UltraCanvasWindowBase.md#callbacks)).

## Ownership

**A callback must never capture a `shared_ptr` to the element it is installed
on, or to any container above it.** The tree owns its elements; a lambda that
owns one of them back closes a cycle, and the whole window is never freed.
Capture raw:

```cpp
class EditorWindow {
public:
    void Build() {
        auto status = std::make_shared<UltraCanvasLabel>("Status", "");
        auto clear  = std::make_shared<UltraCanvasButton>("Clear", Tr("Clear"));

        UltraCanvasLabel* statusRaw = status.get();      // raw: the window owns it
        clear->onClick = [this, statusRaw]() {           // `this` is the window class: fine
            statusRaw->SetText(Tr("Cleared"));
            ClearDocument();
        };
        // WRONG: clear->onClick = [status]() { ... };    a shared_ptr in the lambda
    }
    void ClearDocument();
};
```

`scripts/check_callback_cycles.py` finds the wrong form; CI runs it on every
pull request.

When a callback can outlive the element it touches (the answer of a dialog,
work posted from a thread, a timer, a network reply), capture a
`std::weak_ptr` and ask it first, or cancel the work when the element goes
away:

```cpp
UltraCanvasFileLoader::OpenFileDialog(options,
    [this, here = weak_from_this()](DialogResult result, const std::string& path) {
        if (here.expired()) return;      // closed with the dialog still open
        if (result == DialogResult::OK) Load(path);
    });
```

`scripts/check_callback_lifetime.py` finds the ones that do not ask; CI runs
it on every pull request.

## Events

### How an event travels

1. The platform layer turns native input into a `UCEvent` and queues it.
2. `UltraCanvasApplicationBase::DispatchEvent` runs the application-wide
   handlers, finds the target window, and blocks input to other windows while
   a modal dialog is open.
3. The window's **event filters** (`InstallEventFilter(id, filter, types)`)
   see the event; a filter returning `true` consumes it.
4. Mouse events go to the element that **captured** the pointer (a drag in
   progress) or otherwise to the element under the pointer; keyboard and text
   events go to the **focused** element.
5. The element's `OnEvent` runs - by default it calls `eventCallback`. If it
   returns `false`, the event **bubbles** up to the parent container, and so
   on up to the window.

### `UCEvent`

| Field | Meaning |
|---|---|
| `type` | the `UCEventType` (below) |
| `pointer`, `pointerWindow`, `pointerGlobal` | position in element, window and screen coordinates |
| `button` | `UCMouseButton::Left`, `Middle`, `Right` ... |
| `wheelDelta` | wheel or zoom delta, in whole steps: never 0 on a wheel event |
| `wheelNotches` | how far the wheel or the touchpad really moved, in notches and fractions of one, where the platform measures it (Windows, macOS, Wayland, the web); 0 elsewhere. `OnEvent` never sees a fraction: the application hands it whole steps in `wheelDelta`, each time the travel adds up to one. An element that moves by an amount - a scroll view, a zoom - takes the travel through `OnWheelTravel`, where `WheelTravel()` is the notches the event stands for ([A touchpad is not a wheel](../UltraCanvas/UltraCanvasSmoothScroll.md#a-touchpad-is-not-a-wheel)) |
| `wheelTouchpad` | the travel came from fingers on a touch surface, where the platform says so (Wayland): scrolling takes its notches as they are, a zoom a third of them |
| `virtualKey`, `nativeKeyCode`, `character`, `text` | the key: cross-platform `UCKeys`, the platform code, the character, the typed / IME text |
| `ctrl`, `shift`, `alt`, `meta` | modifier keys |
| `compositionCursor` | IME pre-edit caret (with `TextComposition`) |
| `pressure`, `pointerId`, `touchPointCount`, `scale`, `rotation` | touch and gestures |
| `fromTouch` | a mouse event a touch backend (iOS, Android) made from a finger |
| `dragData`, `dragMimeType`, `droppedFiles` | drag and drop payload |
| `width`, `height` | new size (window resize) |
| `timestamp`, `targetElement`, `targetWindow` | when and where |

Helpers: `IsMouseEvent()`, `IsMouseClickEvent()`, `IsKeyboardEvent()`,
`IsWindowEvent()`, `IsTouchEvent()`, `IsDragEvent()`.

### Event types (`UCEventType`)

| Family | Types |
|---|---|
| Mouse | `MouseDown`, `MouseUp`, `MouseMove`, `MouseEnter`, `MouseLeave`, `MouseWheel`, `MouseWheelHorizontal`, `MouseDoubleClick` |
| Keyboard | `KeyDown`, `KeyUp`, `TextInput`, `TextComposition` |
| Window | `WindowCloseRequest`, `WindowResize`, `WindowMove`, `WindowMinimize`, `WindowRestore`, `WindowFocus`, `WindowBlur`, `WindowRepaint` |
| Touch | `TouchStart`, `TouchMove`, `TouchEnd`, `Tap`, `PinchZoom` |
| Focus | `FocusGained`, `FocusLost` |
| Drag and drop | `DragStart`, `DragEnter`, `DragLeave`, `DragOver`, `Drop` |
| Other | `Clipboard`, `Selection`, `Timer`, `Custom`, `Redraw` |
| Commands | `ButtonClick`, `DropdownSelect`, `MenuClick` (between `CommandEventsStart` and `CommandEventsEnd`) |

### Handling raw events

On any element, without subclassing:

```cpp
canvas->SetEventCallback([](const UCEvent& e) {
    if (e.type == UCEventType::KeyDown && e.virtualKey == UCKeys::Escape) {
        // ...
        return true;                   // consumed
    }
    return false;                      // default handling, then bubbling
});
```

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> canvas; -->

In a custom element, override `OnEvent` (and call the base class for what
you do not handle). See [Rendering](Rendering.md#a-custom-element).

For a whole window - keyboard shortcuts, for example:

```cpp
window->InstallEventFilter("Shortcuts", [](const UCEvent& e) {
    return e.type == UCEventType::KeyDown && e.ctrl && e.virtualKey == UCKeys::S;   // Ctrl+S
}, {UCEventType::KeyDown});
```

<!-- doc-check: std::shared_ptr<UltraCanvasWindow> window; -->

Most applications define commands once in `UltraCanvasCommandRegistry` and
bind them to menus, toolbars and keys rather than filtering keys by hand.

### A finger's drag scrolls

On a touchscreen the first finger also arrives as mouse events, marked
`fromTouch`, so every widget written for the mouse works under a finger. A
finger that presses and then drags more than 10 pixels over a scroll view
scrolls it instead. `DispatchEvent` looks from the element under the finger
out through its parents for the first that can move that way: a scrollable
container (`CreateScrollableContainer`), a list view, a tree view or a text
area. It ends the press with a release far outside, so a button under the
finger does not click, and moves the content with the finger from then on. A
quick release flings it on, slowing down. A press during the fling stops it
and does nothing else. A mouse's or a trackpad's drag is never a scroll.

An element that uses a finger's drag itself says so with `ClaimsTouchDrag`,
and the search stops there. The element then gets the drag as mouse events, as
before. The core's own are: a slider along its axis, a scrollbar, and the
canvases that paint, draw or pan (paint surface, vector canvas, curve and
gradient editors, map, slide editor, video timeline, zoom-pan image, file drag
icon). A scroll view of your own answers `CanScrollByTouch(dx, dy)` (can the
content still follow a finger that moved by `dx`, `dy`; `dy < 0` is upwards)
and `ScrollByTouch(dx, dy)` (move it, and say whether anything moved).

```cpp
class Knob : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    // The finger turns the knob whichever way it moves; it never scrolls the page.
    bool ClaimsTouchDrag(const Point2Di&, int, int) const override { return true; }
};
```

### A finger that rests is a right-click

A finger that rests on one spot for half a second sends the element it pressed
a right press (`MouseDown` with `UCMouseButton::Right`, marked `fromTouch`), so
a context menu written for the mouse opens under a finger too. When an element
takes it, lifting the finger clicks nothing. The press goes to the element that
was pressed even when it has moved since, as a field does when the keyboard
comes up.

A text field answers with Cut, Copy, Paste and Select All
([`UltraCanvasEditMenu.h`](../../UltraCanvas/include/UltraCanvasEditMenu.h)).
A text element of your own that has an `IAccessibleText` gets the same menu,
and Apple's on iOS, from its right press:

```cpp
class NoteText : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    bool OnEvent(const UCEvent& event) override {
        if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Right) {
            return ShowEditMenu(*this, event, menu);   // its entries arrive as Ctrl+X, C, V and A
        }
        return UltraCanvasUIElement::OnEvent(event);
    }
private:
    std::shared_ptr<UltraCanvasMenu> menu;   // outlives the press that opened it
};
```

## Focus and the keyboard

`element->SetFocus(true)` (or `window->SetFocusedElement(element)`) moves the
keyboard focus; `onFocusGained` / `onFocusLost` (on inputs) and the
`FocusGained` / `FocusLost` events report it. Tab and Shift+Tab move between
elements that accept focus. Dialog keyboard conventions (Enter, Escape,
mnemonics) are described in
[`UltraCanvasDialogKeyboard.md`](../UltraCanvas/UltraCanvasDialogKeyboard.md).

## Timers and the main thread

```cpp
auto* app = UltraCanvasApplicationBase::GetCurrent();
TimerId tick = app->StartTimer(1000, true, [](TimerId) { /* every second */ });
app->StopTimer(tick);
app->PostToUIThread([]() { /* runs on the UI thread at the next turn of the loop */ });
```

Timers fire on the UI thread. `PostToUIThread` is the one call a worker thread
may make to reach the UI.

## Drag and drop

Elements receive `DragEnter` / `DragOver` / `DragLeave` / `Drop` with the
payload in `dragData` / `droppedFiles`. Dragging files *out* of the
application is `window->StartNativeFileDrag(paths, onFinished)`.

Files dragged in from another program arrive on every desktop platform:
XDND on X11, the data device on Wayland, OLE on Windows, and the content
view's `NSDraggingDestination` on macOS (files from the Finder or any
program that drags file URLs). `Drop` carries their UTF-8 paths in
`droppedFiles` and the pointer in window coordinates; it goes to the element
under the pointer and up through its parents, and a window's
`InstallEventFilter(id, fn, {UCEventType::Drop})` sees it before any of them.

On macOS a program may drag a file it only *promises* - a picture out of
Safari or Photos, an attachment out of Mail. Such files are written into a
folder of the drop's own in the user's temporary folder first, and `Drop`
follows when they are there (at the latest 30 seconds after the drop, with
those that arrived), so a handler sees paths like any other; the system
empties that folder in its own time, so a handler that wants to keep a file
copies it.

`StartNativeFileDrag` is implemented on X11, Wayland, Windows and macOS;
`onFinished(accepted, moved)` says whether a target took the files and
whether it moved them. `StartNativeSaveDrag` (a file still to be saved) has
no macOS implementation.

Next: [Styling and themes](Styling-And-Themes.md)
