# UltraCanvasButton Documentation

<!-- doc-check: void CreateFolder(); void ShowNewEntryMenu(); -->

**Version:** 1.7.0 - `SetFocusOnClick()`: a button a click does not give the keyboard to  
**Last Modified:** 2026-12-26  
**Author:** UltraCanvas Framework

## Contents

- [Overview](#overview)
- [Basic Usage](#basic-usage)
  - [Including the Header](#including-the-header)
  - [Creating a Button](#creating-a-button)
- [Class Reference](#class-reference)
  - [Constructors](#constructors)
  - [Factories](#factories)
  - [Core Methods](#core-methods)
  - [Events](#events)
  - [Event Usage Example](#event-usage-example)
- [Button States](#button-states)
- [ButtonStyle Structure](#buttonstyle-structure)
- [The theme and the button's variant](#the-theme-and-the-buttons-variant)
- [ButtonBuilder Pattern](#buttonbuilder-pattern)
  - [Builder Usage Example](#builder-usage-example)
- [Practical Examples](#practical-examples)
  - [Standard Button](#standard-button)
  - [Colored Button](#colored-button)
  - [Auto-sized Button](#auto-sized-button)
  - [A Fixed Width Is a Minimum](#a-fixed-width-is-a-minimum)
  - [Split Button (a primary action plus a menu)](#split-button-a-primary-action-plus-a-menu)
  - [A Tile: an Icon over a Wrapped Name](#a-tile-an-icon-over-a-wrapped-name)
  - [Disabled Button](#disabled-button)
- [Keyboard Support](#keyboard-support)
- [Rendering](#rendering)
- [Version History](#version-history)

## Overview

UltraCanvasButton is a customizable button control in the UltraCanvas framework that provides cross-platform button functionality with consistent behavior across Windows, Linux, macOS, and UltraOS.

## Basic Usage

### Including the Header

```cpp
#include "UltraCanvasButton.h"
```

### Creating a Button

```cpp
// Using constructor
auto button = std::make_shared<UltraCanvasButton>(
    "MyButton",    // identifier
    100, 50,       // x, y position
    120, 40,       // width, height
    "Click Me"     // button text
);

// Using factory function
auto button = CreateButton("MyButton", 100, 50, 120, 40, "Click Me");

// Size only: the position comes from the layout it is added to
auto button = std::make_shared<UltraCanvasButton>("MyButton", 120, 40, "Click Me");

// Text only: the layout sizes it as well
auto button = std::make_shared<UltraCanvasButton>("MyButton", "Click Me");

// With an icon beside the text
auto button = CreateIconButton("MyButton", 100, 50, 120, 40, "media/icons/ok.png", "Click Me");
```

There is no numeric id argument: an element is identified by its identifier
string, and a button placed by a layout needs no position at all.

## Class Reference

### Constructors

```cpp
UltraCanvasButton(const std::string& identifier,
                  float x, float y, float w, float h,
                  const std::string& buttonText = "");
UltraCanvasButton(const std::string& identifier,
                  float w, float h,
                  const std::string& buttonText = "");         // positioned by a layout
UltraCanvasButton(const std::string& identifier,
                  const std::string& buttonText);               // sized by a layout too
```

A button made without a label has none, so an icon-only button needs no
`""` argument: its icon is centred (`SetIcon` without text). The default
used to be `"Button"`, which such a button carried and laid out as icon +
text, its icon at the left padding instead of in the middle.

### Factories

```cpp
std::shared_ptr<UltraCanvasButton> CreateButton(const std::string& identifier,
                                                float x, float y, float w, float h,
                                                const std::string& text = "");
std::shared_ptr<UltraCanvasButton> CreateIconButton(const std::string& identifier,
                                                    float x, float y, float w, float h,
                                                    const std::string& iconPath,
                                                    const std::string& text = "");
```

### Core Methods

#### Text Management
```cpp
std::string GetText() const;
void SetText(const std::string& buttonText);
```

#### Mnemonic (Accelerator) Letter
```cpp
void SetMnemonicIndex(int index);   // byte index into the text, -1 = none
int  GetMnemonicIndex() const;
bool SetMnemonicChar(char letter);  // first case-insensitive match; false if absent
char GetMnemonicChar() const;       // uppercase letter, or 0
bool HasMnemonic() const;
```

The mnemonic character is drawn **underlined** so the shortcut is visible. The
button only draws the accent — matching the key and invoking the action belongs
to the owner (a dialog, a menu). `SetText()` clears the mnemonic, so set the
text first. See [`UltraCanvasDialogKeyboard.md`](UltraCanvasDialogKeyboard.md)
for how dialogs use it.

#### State Methods
```cpp
// Inherited from UltraCanvasUIElement
ElementState GetPrimaryState() const;
bool IsPressed() const;
bool IsHovered() const;
bool IsDisabled() const;
void SetDisabled(bool disabled);

// UltraCanvasButton
bool AcceptsFocus() const override;    // true unless SetAcceptsFocus(false)
void SetAcceptsFocus(bool accept);
void SetFocusOnClick(bool on);         // false: a click leaves the keyboard where it was
bool GetFocusOnClick() const;
void SetCanToggled(bool tgl);          // a press latches instead of clicking
bool CanToggle() const;
```

#### Sizing
The button does not resize itself. It reports its preferred size (text, icon
and split section, plus padding) to the layout through `MeasureOwnContent()`,
and the layout engine sets its bounds. A button created without a size is
therefore sized by the layout it is added to, and `SetText()` makes the layout
measure it again.

#### Style Configuration
```cpp
ButtonStyle& GetStyle();
void SetStyle(const ButtonStyle& newStyle);

// Color configuration
void SetColors(const Color& normal, const Color& hover,
               const Color& pressed, const Color& disabled);
void SetColors(const Color& normal, const Color& hover);
void SetColors(const Color& normal);

void SetTextColors(const Color& normal, const Color& hover,
                   const Color& pressed, const Color& disabled);
void SetTextColors(const Color& normal, const Color& hover);
void SetTextColors(const Color& normal);
// The forms with fewer colours derive the other states for the look in force
// (UltraCanvasTheme::Current()): under a light theme a pressed face is
// darkened and a disabled face or text lightened; under a dark one a hovered
// or pressed face is a little lighter and a disabled face or text sinks
// halfway into the theme's ground - a quiet disabled button, not a light
// grey block. The four-colour forms set every state as given.

void SetBorder(float width, const Color& color);

// Font configuration: a font set here is the button's own - a theme change
// keeps the size (and SetFont's family) while the colours follow
void SetFont(const std::string& family, float size,
             FontWeight weight = FontWeight::Normal);
void SetFontSize(float size);
void SetTextAlign(TextAlignment align);
void SetEllipsize(EllipsizeMode mode);   // how a text that does not fit is shortened: End (default), Middle, Start
void SetWrap(TextWrap wrap);             // WrapWord: the text on as many lines as its area holds

// Layout configuration
void SetPadding(float all);                                      // inherited from UltraCanvasUIElement
void SetPadding(float vertical, float horizontal);
void SetPadding(float top, float right, float bottom, float left);
void SetIconSpacing(int spacing);
void SetIconSize(int width, int height);   // the size the icon is drawn at
// The icon at `scale` times that size, without a new layout of what is around
// the button: for an item that grows and shrinks (a dock's). `largest` is the
// scale it goes up to - the picture is made once for it, so it stays sharp
// and is not read again at every step. Without an icon the text grows.
void SetIconScale(float scale, float largest = 1.0f);
float GetIconScale() const;
void SetCornerRadius(float radius);

// The icon's size as set with SetIconSize - what a twin of the button
// (a tool group's fold-out bar) copies
int GetIconWidth() const;
int GetIconHeight() const;

// Shadow configuration
void SetShadow(
    bool enabled,
    const Color& color = Color(0, 0, 0, 64),
    const Point2Di& offset = Point2Di(1, 1)
);
```

#### Interaction
```cpp
void SetOnClick(std::function<void()> onClick_);   // same as assigning onClick
```

### Events

The button supports the following callback events:

```cpp
std::function<void()> onClick;           // Fired when the button is clicked (left button only)
std::function<void()> onPress;           // Fired when button is pressed down
std::function<void()> onRelease;         // Fired when button is released
std::function<void(bool isPressed)> onToggle;  // Fired on a toggle button's state change
std::function<void()> onDoubleClick;     // Left double-click, instead of a second press
std::function<void()> onSecondaryClick;  // Fired when a split button's secondary section is clicked
std::function<void(int windowX, int windowY)> onContextMenu;  // Right mouse button, window coordinates
std::function<void()> onHoverEnter;      // Fired when mouse enters button (a toggle that is on too; a push button held down not)
std::function<void()> onHoverLeave;      // Fired when mouse leaves button
```

**A right-click never reaches `onClick`.** The button activates on the left
button only; the right button goes to `onContextMenu` with the click position in
window coordinates, and is ignored when no `onContextMenu` is set. Inspecting
`GetCurrentEvent().button` inside `onClick` therefore never yields
`UCMouseButton::Right` — wire the context menu to `onContextMenu` instead:

```cpp
button->onContextMenu = [menu, container](int windowX, int windowY) {
    menu->OpenMenu(Point2Di(windowX, windowY), *container->GetWindow(), PopupElementSettings());
};
```

**A double-click is a second press unless `onDoubleClick` is set.** Without
it, the second click of a double-click presses the button again (so rapid
clicks are not lost) and toggles a toggle button back. Set, `onDoubleClick`
takes the left double-click instead: the first click has already pressed or
toggled the button, and the second does what a double-click means - a list
row that selects on a click and renames on a double-click:

```cpp
auto row = CreateButton("LayerName", 0, 0, 200, 24, "Layer 2");
row->SetCanToggled(true);
row->onToggle = [](bool) { /* select the layer */ };
row->onDoubleClick = []() { /* put a text field in the row's place */ };
```

### Event Usage Example

```cpp
auto button = CreateButton("MyButton", 10, 10, 100, 30, "Click Me");

// Set click handler
button->onClick = []() {
    std::cerr << "Button clicked!" << std::endl;
};

// Set hover handlers
button->onHoverEnter = []() {
    std::cerr << "Mouse entered button" << std::endl;
};

button->onHoverLeave = []() {
    std::cerr << "Mouse left button" << std::endl;
};
```

## Button States

A button has no state enum of its own. `GetPrimaryState()`, inherited from
`UltraCanvasUIElement`, reports the state that wins, in the order Disabled,
Pressed, Selected, Hovered, Focused, Normal:

```cpp
enum class ElementState {
    Normal,
    Hovered,
    Pressed,
    Focused,
    Disabled,
    Selected
};
```

## ButtonStyle Structure

The ButtonStyle structure contains appearance settings:

```cpp
struct ButtonStyle {
    // Background colors for different states
    Color normalColor = Colors::ButtonFace;
    Color hoverColor = Colors::SelectionHover;
    Color pressedColor = Color(204, 228, 247, 255);
    Color disabledColor = Colors::ControlDisabled;
    Color focusedColor = Color(80, 80, 80, 255);

    // Text colors for different states
    Color normalTextColor = Colors::TextDefault;
    Color hoverTextColor = Colors::TextDefault;
    Color pressedTextColor = Colors::TextDefault;
    Color disabledTextColor = Colors::TextDisabled;

    Color borderColor = Colors::ButtonShadow;
    float borderWidth = 1.0f;

    // Text styling
    FontStyle fontStyle;
    std::string fontFamily;
    float fontSize = 12.0f;
    FontWeight fontWeight = FontWeight::Normal;
    TextAlignment textAlign = TextAlignment::Center;
    EllipsizeMode ellipsize = EllipsizeMode::EllipsizeEnd;   // Middle keeps a path's first and last part
    TextWrap wrap = TextWrap::WrapNone;      // WrapWord: several lines, from the top of the text area

    int iconSpacing = 4;          // space between icon and text
    float cornerRadius = ThemeRadius::Control;   // the theme's, or a number of pixels

    bool useIconAsMask = false;
    Color iconMaskColor = Colors::Transparent;   // transparent = follow the text color

    // Optional vertical background gradient drawn over the state background
    std::vector<GradientStop> backgroundGradient;

    // Shadow
    bool hasShadow = false;
    Color shadowColor = Color(0, 0, 0, 64);
    Point2Df shadowOffset = Point2Di(0, 0);

    // Split button style
    SplitButtonStyle splitStyle;
};
```

Padding is not part of the style: it is the element's box padding, set with
`SetPadding()`. Ready-made styles live in the `ButtonStyles` namespace:
`Default()`, `PrimaryStyle()`, `SecondaryStyle()`, `DangerStyle()`,
`SuccessStyle()`, `FlatStyle()`, `SplitButtonStyle()`, `BadgeButtonStyle()`
and `CounterButtonStyle()`. The three with a coloured face - primary, danger,
success - are built for the look in force: disabled under a dark theme, they
are the theme's panel with faint ink, not the light grey of a light window.

## The theme and the button's variant

`ButtonStyle::FromTheme` maps the framework theme (`UltraCanvasTheme`,
`Docs/UltraCanvas/UltraCanvasTheme.md`) onto a style, over a base whose
shape (sizes, fonts, flags) stays, by the button's **variant**:

```cpp
enum class ButtonVariant {
    Standard,   // the raised surface with the control border: a text button
    Ghost,      // no fill at rest, the hover and pressed fills: an icon button in a bar
    Primary,    // the accent fill with text on it: the one main action
    Selected    // a ghost button in its on state: the soft accent fill, the accent for its ink (the ink where the accent reads under 3:1 on that fill)
};
static ButtonStyle ButtonStyle::FromTheme(const UltraCanvasTheme& theme, const ButtonStyle& base,
                                          ButtonVariant variant = ButtonVariant::Standard);
```

A button told its variant and asked to follow the theme styles itself
from the current theme, now and on every change; an active tool switches
between `Ghost` and `Selected` with `SetThemeVariant` alone:

```cpp
auto tool = std::make_shared<UltraCanvasButton>("tool.blade", 0, 0, 28, 28, "");
ButtonStyle shape;
shape.borderWidth = 0.0f;
shape.cornerRadius = 4.0f;
shape.useIconAsMask = true;
tool->SetStyle(shape);                              // the shape once
tool->SetThemeVariant(ButtonVariant::Ghost);        // the colours from the theme
tool->SetFollowTheme(true);
tool->SetThemeVariant(ButtonVariant::Selected);     // the active tool, re-styled at once
```

A following button keeps a font size set with `SetFontSize` (and a
family set with `SetFont`) through every theme change: the colours follow,
the size the application chose does not jump to the body size.

```cpp
auto compact = std::make_shared<UltraCanvasButton>("compact", 0, 0, 90, 22, "Compact");
compact->SetFontSize(10.0f);                        // kept when the look changes
compact->SetFollowTheme(true);                      // the colours from the theme
```

A theme names the variants' colours as element roles where its design
differs from the shared roles: `button.ghost-hover`, `button.ghost-pressed`,
`button.primary`, `button.primary-hover`, `button.on-primary`,
`button.selected`, `button.on-selected`.

## ButtonBuilder Pattern

For fluent interface construction:

```cpp
class ButtonBuilder {
public:
    ButtonBuilder(const std::string& identifier = "Button");

    ButtonBuilder& SetPosition(float x, float y);
    ButtonBuilder& SetSize(float w, float h);
    ButtonBuilder& SetText(const std::string& text);
    ButtonBuilder& SetIcon(const std::string& iconPath);
    ButtonBuilder& SetIconPosition(ButtonIconPosition position);
    ButtonBuilder& SetIconSize(int width, int height);
    ButtonBuilder& SetIconSpacing(int spacing);
    ButtonBuilder& SetStyle(const ButtonStyle& style);
    ButtonBuilder& SetFont(const std::string& family, float size, FontWeight weight = FontWeight::Normal);
    ButtonBuilder& SetPadding(int padding);      // padding left/right, padding/2 top/bottom
    ButtonBuilder& SetCornerRadius(float radius);
    ButtonBuilder& SetShadow(bool enabled = true);
    ButtonBuilder& SetTooltip(const std::string& tooltip);
    ButtonBuilder& SetSplitEnabled(bool enable = true);
    ButtonBuilder& SetSplitSecondaryText(const std::string& text);
    ButtonBuilder& SetSplitSecondaryIcon(const std::string& icon);
    ButtonBuilder& SetSplitRatio(float ratio);
    ButtonBuilder& SetSplitColors(const Color& secBg, const Color& secText,
                                  const Color& secHover, const Color& secPressed);
    ButtonBuilder& SetSplitIconSize(int width, int height);
    ButtonBuilder& OnClick(std::function<void()> callback);
    ButtonBuilder& OnSecondaryClick(std::function<void()> callback);
    ButtonBuilder& OnHover(std::function<void()> enter, std::function<void()> leave = nullptr);

    std::shared_ptr<UltraCanvasButton> Build();
};
```

The builder has no color setters: pass a `ButtonStyle` (or one of the
`ButtonStyles` presets) to `SetStyle()`, or call `SetColors()` on the built
button.

### Builder Usage Example

```cpp
auto button = ButtonBuilder("MyButton")
    .SetPosition(10, 10)
    .SetSize(120, 30)
    .SetText("Click Me")
    .SetStyle(ButtonStyles::PrimaryStyle())
    .SetCornerRadius(5.0f)
    .OnClick([]() { std::cerr << "Clicked!" << std::endl; })
    .Build();
```

## Practical Examples

### Standard Button

```cpp
auto standardBtn = CreateButton("StandardButton", 20, 20, 100, 30, "Standard");
standardBtn->onClick = []() {
    std::cerr << "Standard button clicked" << std::endl;
};
```

### Colored Button

```cpp
auto primaryBtn = CreateButton("PrimaryButton", 20, 60, 100, 30, "Primary");
primaryBtn->SetColors(
    Color(0, 123, 255, 255),  // Normal
    Color(0, 100, 225, 255),  // Hover
    Color(0, 90, 215, 255),   // Pressed
    Color(100, 133, 255, 255) // Disabled
);
primaryBtn->SetTextColors(
    Colors::White, Colors::White, Colors::White, Colors::LightGray
);
```

### Auto-sized Button

```cpp
// No size given: the layout of the container sizes the button from its text
auto autoBtn = std::make_shared<UltraCanvasButton>("AutoButton", "Auto Size");
container->AddChild(autoBtn);
// A new text makes the layout measure the button again
autoBtn->SetText("This is a longer text that will auto-resize");
```

### A Fixed Width Is a Minimum

A button with text never comes out narrower than its text. A width given in
the constructor or `SetSize()` is the least the button takes: when the text
needs more - a translation, a larger font - the button grows to it, and it
returns to the given width when the text is short again. In a flex row that is
too narrow, a button is not shrunk below its text either (CSS's
`min-width: auto`). So a label can be translated without checking every
button's width by hand.

```cpp
auto button = CreateButton("Open", 10, 10, 80, 30, "Open");
button->SetText("Ouvrir le fichier");   // grows past 80 px to fit
button->SetText("OK");                  // back to 80 px

// A button that must keep its width, and may cut its text
button->SetGrowToFitText(false);
```

A button that grows keeps its position and grows to the right. In a row of
absolutely placed buttons it can then reach its neighbour; lay such rows out
with a flex container (see the Layout documentation) so the buttons after it
move along. Buttons without text (icon-only tools) are not affected.

A container sized to its content grows with its buttons. The first layout
reads a button's given width before the button has measured its text, so a
group of buttons in a header row comes out as wide as the English labels; the
button then asks for one more layout pass, and the window runs it at the next
frame (it wakes its event loop for it rather than waiting for one), so the
group, and whatever follows it in the row, take the grown widths. Nothing in
the application has to change for it.

### Split Button (a primary action plus a menu)

A split button is one button with two sections: the primary one runs the
action, the secondary one — the arrow — opens a menu through
`onSecondaryClick`. Mark the arrow with `media/icons/dropdown.svg` rather than
a `▾` character: a text renderer draws that glyph at a fraction of the
section around it, while the icon fills the size it is given.

```cpp
auto newButton = CreateButton("New", 10, 10, 138, 28, "New folder");
newButton->SetSplitEnabled(true);
newButton->SetSplitRatio(0.8f);              // 80 % action, 20 % arrow
newButton->SetSplitSecondaryText("");        // the icon is the whole content
newButton->SetSplitSecondaryIcon("media/icons/dropdown.svg");
newButton->SetSplitSecondaryIconSize(14, 14);
newButton->SetSplitSeparator(true, Color(0, 0, 0, 60), 1.0f);
newButton->onClick = [](){ CreateFolder(); };
newButton->onSecondaryClick = [](){ ShowNewEntryMenu(); };
```

**A masked button masks both icons.** `SetUseIconAsMask(true)` is button-wide:
with it set, the secondary icon is painted in the color from
`SetSplitSecondaryIconColors()`, which defaults to white — invisible on a light
button. Give it the button's text color when the primary icon is masked:

```cpp
newButton->SetUseIconAsMask(true);
newButton->SetIconMaskColor(Color(55, 55, 60, 255));
newButton->SetSplitSecondaryIconColors(Color(55, 55, 60, 255),   // normal
                                       Color(55, 55, 60, 255),   // hovered
                                       Color(55, 55, 60, 255),   // pressed
                                       Color(55, 55, 60, 128));  // disabled
```

### A Tile: an Icon over a Wrapped Name

A launcher's tile is a button with its icon on top and its name wrapped
onto as many lines as the box below the icon holds. Wrapped text starts at
the top of that box, and the last line that fits ends in "…" when more is
left.

```cpp
auto tile = std::make_shared<UltraCanvasButton>("tile", 0, 0, 116, 120,
                                                "Windows Defender Firewall mit erweiterter Sicherheit");
tile->SetIcon("media/icons/apps/office.svg");
tile->SetIconSize(48, 48);
tile->SetIconPosition(ButtonIconPosition::Top);
tile->SetWrap(TextWrap::WrapWord);
tile->SetFontSize(12);
tile->SetGrowToFitText(false);   // the tile keeps its width: the name wraps instead
```

A button that is given no height is as tall as the lines its wrapped text takes
at the width it gets - a headline in a list, shown whole:

```cpp
auto headline = std::make_shared<UltraCanvasButton>("headline", 0, 0, 312, 40,
                                                    "Night trains between the north coast and the mountains return after eleven years");
headline->SetTextAlign(TextAlignment::Left);
headline->SetWrap(TextWrap::WrapWord);
headline->SetGrowToFitText(false);
headline->size.height = CSSLayout::Dimension::Auto();
headline->layoutItem.SetFlexShrink(0);   // in a column: never squeezed to fewer lines
```

### Disabled Button

```cpp
auto disabledBtn = CreateButton("DisabledButton", 20, 140, 100, 30, "Disabled");
disabledBtn->SetDisabled(true);
```

## Keyboard Support

Buttons support keyboard interaction:
- **Space/Enter**: Activates the button when focused - not with Super, Ctrl or
  Alt held, which is a shortcut (Super+Space: the next keyboard layout)
- **Tab**: Navigate to button (if focus enabled)
- **A click takes the keyboard** unless `SetFocusOnClick(false)`: then Tab
  still reaches the button, but a click leaves the focus where it was. A
  toolbar beside a list wants this - after its Copy or Back is clicked,
  Ctrl+V and the arrow keys still go to the list:

  ```cpp
  auto back = std::make_shared<UltraCanvasButton>("back", 0, 0, 30, 28, "");
  back->SetFocusOnClick(false);
  ```
- **Mnemonic letter**: set with `SetMnemonicChar()`, drawn underlined. The
  button renders the accent; the owner matches the key — dialogs do this
  automatically, see [`UltraCanvasDialogKeyboard.md`](UltraCanvasDialogKeyboard.md).

## Rendering

The button automatically handles:
- Background color based on state
- Text rendering with proper crossAlignment
- Focus indicator when focused
- Border and corner radius
- Optional shadow effect

The icon is drawn on whole pixels: centred in a content box whose width or
height leaves an odd number of pixels around it - or drawn under a
translation of a fraction of a pixel - its corner is moved to the nearest
whole device pixel, so an icon drawn on a pixel grid keeps its sharp lines
instead of being resampled across two pixels. For a line icon to be sharp it
also has to be shown at the size of the grid it was drawn on (a 24-unit
icon at 24 px, not 22).

The label is centred by default, and a label of one character is centred on
its ink. A word is centred on its line box, which puts its capitals in the
middle and keeps a row of buttons level. A lone symbol - `"+"`, `"×"`, `"‹"`,
a check mark - has no capitals, and the font puts it anywhere in that box:
a `"+"` of 26 px sat 2.5 px low in a round 48 px button. So a one-character
label, centred (the default `textAlign`), has its drawn shape put in the
middle of the button, across and down, on whole pixels. Nothing needs to be
set for it, and an icon instead of the character is not needed either:

```cpp
#include "UltraCanvasButton.h"
using namespace UltraCanvas;

auto add = CreateButton("add", 0, 0, 48, 48, "+");
ButtonStyle round = add->GetStyle();
round.cornerRadius = 24.0f;
round.fontSize = 26.0f;
add->SetStyle(round);
```

`Tests/OneCharacterCentringTest.cpp` measures it from the drawn pixels. The
label, the badge and the segmented control centre one character the same way
(`DrawTextCentredOnInk`, `UltraCanvasTextLayoutCache.h`).

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.7.0 | 2026-12-26 | `SetFocusOnClick()`: a button a click does not give the keyboard to (Keyboard Support) |
| 1.6.0 | 2026-12-24 | A wrapped text and an automatic height: the button is as tall as its lines (A Tile: an Icon over a Wrapped Name) |
| 1.5.0 | 2026-11-17 | A one-character label is centred on its ink (Rendering) |
| 1.4.0 | 2026-11-14 | `SetColors` / `SetTextColors` with fewer colours derive the other states for the look (a dark theme's disabled button sinks toward the ground); a font size set by hand survives a theme change (Style Configuration, The theme and the button's variant) |
| 1.3.1 | 2026-11-11 | A container sized to its content grows with its buttons: one more layout pass, run at the next frame (A Fixed Width Is a Minimum) |
| 1.3.0 | 2026-11-01 | `ButtonStyle::wrap` / `SetWrap()`: the text on several lines (A Tile: an Icon over a Wrapped Name) |
| 1.2.0 | 2026-10-16 | A fixed width is a minimum: a button grows to fit its text; `SetGrowToFitText()` (A Fixed Width Is a Minimum) |
| 1.0.6 | 2026-10-12 | `GetIconWidth()` / `GetIconHeight()` (Style Configuration) |
| 1.0.5 | 2026-10-11 | `onDoubleClick` (Events) |
| 1.0.4 | 2026-10-11 | Icons are drawn on whole pixels (Rendering) |
| 1.0.3 | 2026-10-07 | Match the header: real `ButtonStyle` fields and `ButtonBuilder` methods, `ElementState`/`GetPrimaryState()` instead of a `ButtonState` enum, layout sizing instead of auto-resize, `SetDisabled()`, `SetPadding()` overloads |
| 1.0.2 | 2026-09-10 | Document the split button: the `dropdown.svg` arrow, and that `SetUseIconAsMask()` colors the secondary icon through `SetSplitSecondaryIconColors()` |
| 1.0.1 | 2026-08-31 | Document `onToggle`, `onSecondaryClick` and `onContextMenu`, and that `onClick` is left-button only |
| 1.0.0 | 2025-01-08 | Initial documentation based on actual implementation |
