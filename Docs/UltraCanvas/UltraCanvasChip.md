# UltraCanvas Chip & Tag Input Documentation

## Contents

- [Overview](#overview)
- [UltraCanvasChip](#ultracanvaschip)
  - [Features](#features)
  - [Quick Start](#quick-start)
  - [Key API](#key-api)
- [UltraCanvasTagInput](#ultracanvastaginput)
  - [Features](#features-1)
  - [Quick Start](#quick-start-1)
  - [Key API](#key-api-1)
  - [Keyboard](#keyboard)
- [Following the theme](#following-the-theme)
- [Notes](#notes)

## Overview

`UltraCanvasChip.h` provides two related controls:

- **UltraCanvasChip** — a single compact "chip": a pill with a label, an optional
  leading icon (vector/image), an optional remove (×) button, and an optional
  selectable state (filter / choice chips). Filled or outlined.
- **UltraCanvasTagInput** — a token field: type text and press **Enter** (or a
  comma) to add a removable chip; click **×** or press **Backspace** on an empty
  field to remove one. Chips **wrap across rows** and the field grows to fit.

Both are self-rendered (no child widgets) and follow the standard element
conventions.

**File Location**: `include/UltraCanvasChip.h`
**Version**: 1.1.0 - `ChipStyle::FromTheme`, `TagInputStyle::FromTheme`, `ApplyTheme`: both follow the theme
**Author**: UltraCanvas Framework

---

## UltraCanvasChip

### Features
- ✅ Filled or outlined variant
- ✅ Optional leading **icon** (SVG/image via `UCImage::Get`)
- ✅ Optional **remove (×)** button (`onClose`)
- ✅ Optional **selectable** state for filter/choice chips (`onSelectedChanged`)
- ✅ Hover / pressed / selected / disabled states
- ✅ **Auto-sizes its width** to the content (icon + label + close)

### Quick Start
```cpp
#include "UltraCanvasChip.h"
using namespace UltraCanvas;

// Basic + closable chip
auto c = CreateChip("c1", 20, 20, "Removable", /*closable*/ true);
c->onClose = [c]{ /* remove it from your model / view */ };

// Outlined
c->SetVariant(ChipVariant::Outlined);

// Leading icon
c->SetIcon("media/icons/tag.svg");

// Filter chip (toggle selection)
auto f = CreateFilterChip("f1", 20, 60, "Engineering");
f->onSelectedChanged = [](bool on){ applyFilter(on); };
```

### Key API
```cpp
void SetLabel(const std::string&);
void SetIcon(const std::string& path);
void SetClosable(bool);
void SetSelectable(bool);
void SetSelected(bool);
void SetVariant(ChipVariant);          // Filled | Outlined
float GetPreferredWidth(IRenderContext*) const;

std::function<void()> onClick;
std::function<void()> onClose;
std::function<void(bool)> onSelectedChanged;
```

The chip sizes its own width to its content by default (`SetAutoWidth(false)` to
size it yourself).

---

## UltraCanvasTagInput

### Features
- ✅ Add tags by typing + **Enter** or **comma**
- ✅ Remove via each chip's **×**, or **Backspace** on the empty field
- ✅ Chips **wrap across multiple rows**; the field **auto-grows** its height,
  in a flex layout too (the growth sets its `size.height` and re-runs the
  layout, so the `CreateTagInput` height is only where it starts)
- ✅ Made **without a height** (`CreateTagInput(id, x, y, w)`), the field starts
  as tall as one row of chips (`OneRowHeight()`: chip height plus the padding
  above and below, 40 px by default), so it does not jump on its first frame
- ✅ **Max-tag** limit and optional **no-duplicates**
- ✅ Custom **validator** to accept/reject candidate tags
- ✅ Placeholder text; `onTagsChanged` / `onTagAdded` / `onTagRemoved`

### Quick Start
```cpp
auto tags = CreateTagInput("tags", 20, 20, 620, 40);
tags->SetTags({"c++", "ultracanvas", "ui"});
tags->SetPlaceholder("Add a tag…");
tags->SetMaxTags(10);
tags->SetAllowDuplicates(false);
tags->validator = [](const std::string& t){ return t.size() <= 20; };
tags->onTagsChanged = [](const std::vector<std::string>& t){ save(t); };
```

### Key API
```cpp
bool AddTag(const std::string& tag, bool runCallback = true);
void RemoveTag(int index, bool runCallback = true);
bool RemoveTag(const std::string& tag, bool runCallback = true);
void ClearTags(bool runCallback = true);
void SetTags(const std::vector<std::string>&);
const std::vector<std::string>& GetTags() const;
bool HasTag(const std::string&) const;

void SetPlaceholder(const std::string&);
void SetAllowDuplicates(bool);
void SetMaxTags(int);                   // 0 = unlimited
void SetAutoHeight(bool);               // grow to fit rows, in a layout too (default true)
float OneRowHeight() const;             // the height with one row of chips (the default)
const std::string& GetInputText() const;

std::function<void(const std::vector<std::string>&)> onTagsChanged;
std::function<void(const std::string&)> onTagAdded;
std::function<void(const std::string&)> onTagRemoved;
std::function<bool(const std::string&)> validator;   // return false to reject
```

### Keyboard
| Key | Action |
|-----|--------|
| printable | Type into the inline editor |
| `Enter` / `,` | Commit the typed text as a tag |
| a key with Super, Ctrl or Alt held | A shortcut: types nothing (Option on a Mac may, it makes characters) |
| `Backspace` (text present) | Delete a character |
| `Backspace` (empty field) | Remove the last tag |

## Following the theme

`ChipStyle::FromTheme` and `TagInputStyle::FromTheme` put the framework
theme's roles (`UltraCanvasTheme.md`) over a base style's shape: the panel
for a chip's fill with the control border, the hover and pressed fills, ink,
the accent with text on it selected, the panel and faint ink disabled, the
close mark in muted ink and danger when hovered; the well with the control
border and the focus ring for the tag input's field, ink and the caret in
ink, faint ink for the hint, its chips from the chip reader; the interface
font at the body size. Under the theme policy a new chip or tag input
follows the theme by itself (`ApplyTheme`); a `SetStyle` by hand stops
that, `SetFollowTheme(true)` after it keeps both.

A chip is as tall as its text needs: `ChipStyle::height` is the least, and
`ChipStyle::RowHeight()` - a line of the chip's font and 3 px over and under
it - is what a chip and a row of a tag input are drawn at. At the default
font that is `height`; under a larger desktop font or text scale, which the
theme puts into the font, the chip grows with its label, and a pill stays a
pill (`CornerRadiusFor`).

```cpp
auto tags = std::make_shared<UltraCanvasTagInput>("tags", 300, 32);
TagInputStyle roomy = tags->GetStyle();
roomy.chipSpacing = 8;
tags->SetStyle(TagInputStyle::FromTheme(UltraCanvasTheme::Current(), roomy));
tags->SetFollowTheme(true);
ChipStyle chip = ChipStyle::FromTheme();                 // the current theme over the default shape
```

## Notes

- `AddTag` trims surrounding whitespace and returns `false` if the tag is empty,
  a duplicate (when duplicates are disallowed), over the `maxTags` limit, or
  rejected by the `validator`. A rejected commit keeps the typed text so the user
  can correct it.
- The layout (chip rects, close-button hit areas, input rect) is computed in
  `Render` with real text measurement and reused for hit-testing.
- For transient, non-editable label pills, use `UltraCanvasChip` directly; for
  free-form multi-value entry, use `UltraCanvasTagInput`.
