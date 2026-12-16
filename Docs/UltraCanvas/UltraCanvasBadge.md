# UltraCanvas Badge Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Quick Start](#quick-start)
- [Factory Functions](#factory-functions)
- [Key API](#key-api)
- [Shape: pill or rounded box](#shape-pill-or-rounded-box)
- [Following the theme](#following-the-theme)
- [Notes](#notes)

## Overview

**UltraCanvasBadge** is a small count / status indicator. It works two ways:

- **Standalone** — a coloured pill with a number or short label, or a minimal
  status dot.
- **Overlay** — anchored to a corner of another element (the classic
  notification count on a bell / inbox icon); it straddles the corner and
  follows the anchor.

**File Location**: `include/UltraCanvasBadge.h`
**Version**: 1.1.0 - `BadgeStyle::FromTheme`, `ApplyTheme`: the badge follows the theme
**Author**: UltraCanvas Framework

## Features

- ✅ **Count** mode with a max cap (e.g. `150` → `"99+"`) and show-zero suppression
- ✅ **Text / status** mode (short label)
- ✅ **Dot** mode (minimal status indicator, no text)
- ✅ **Shape**: pill by default, or a rounded box via `BadgeStyle::cornerRadius`
- ✅ Colour **variants**: Neutral · Primary · Successful · Warning · Danger · Info
  (or a fully custom colour)
- ✅ **Overlay anchoring** to any corner of a sibling element, with a white
  separator ring
- ✅ Auto-sizes to content; optional `onClick`

> The green variant is spelled **`Successful`** (not `Success`) because `Success`
> is an X11 macro (`#define Success 0`) — the same rename the framework uses for
> `DialogType::Successful` and `AlertSeverity::Successful`.

## Quick Start

```cpp
#include "UltraCanvasBadge.h"
using namespace UltraCanvas;

// Status pill
auto s = CreateBadge("s1", 20, 20, "Active", BadgeVariant::Successful);

// Count badge (danger red, caps at 99+)
auto c = CreateCountBadge("c1", 20, 60, 12);
c->SetMaxCount(99);      // 100 -> "99+"
c->SetShowZero(false);   // count 0 renders nothing (default)

// Status dot
auto d = CreateDotBadge("d1", 20, 100, BadgeVariant::Warning);

// Overlay badge on an icon tile (both are children of the same container)
auto badge = CreateCountBadge("bell-badge", 0, 0, 3);
badge->AnchorTo(bellIcon, BadgeCorner::TopRight, /*dx*/ -4, /*dy*/ 4);
badge->SetCount(unreadCount);   // updates live; 0 hides it
```

## Factory Functions

| Function | Result |
|----------|--------|
| `CreateBadge(id, x, y, text, variant)` | Text/status pill |
| `CreateCountBadge(id, x, y, count, variant = Danger)` | Number badge (99+ cap) |
| `CreateDotBadge(id, x, y, variant = Successful)` | Status dot |

## Key API

```cpp
// Content
void SetText(const std::string&);      // status/text mode
void SetCount(int);                    // count mode
void SetMaxCount(int);                 // cap, e.g. 99 -> "99+"
void SetShowZero(bool);                // show a 0 count instead of hiding
void SetDot(bool);                     // dot mode (no text)
bool IsBadgeVisible() const;           // false when a 0 count / empty text hides it

// Appearance
void SetVariant(BadgeVariant);         // Neutral|Primary|Successful|Warning|Danger|Info
void SetColor(const Color&);           // custom colour override
BadgeStyle& GetStyle();
void SetStyle(const BadgeStyle&);      // re-measures (InvalidateLayout) and redraws

// Overlay
void AnchorTo(const std::shared_ptr<UltraCanvasUIElement>& anchor,
              BadgeCorner corner = BadgeCorner::TopRight,
              float offsetX = 0.0f, float offsetY = 0.0f);
void SetOverlayRing(bool);             // white separator ring (default on when anchored)
void SetGrowInward(bool);              // a wide pill grows away from its corner (default off)

std::function<void()> onClick;
```

## Shape: pill or rounded box

`BadgeStyle::cornerRadius` decides the body's shape. The default `-1` keeps the
classic pill (radius = half the height); any value `>= 0` draws a **rounded box**
with that radius (`0` = square corners), clamped so it can never exceed half the
shorter side. Use it when the counter should echo the corners of the tile or card
it sits in rather than read as a pill:

```cpp
auto counter = CreateCountBadge("c", 0, 0, 12);
counter->SetColor(Color(0, 160, 255, 255));
BadgeStyle style;
style.height       = 34.0f;
style.minWidth     = 34.0f;   // a single digit stays a square
style.paddingH     = 10.0f;
style.cornerRadius = 8.0f;    // rounded box instead of a pill
style.fontSize     = 15.0f;
counter->SetStyle(style);
```

The badge still auto-sizes to its text, so `SetCount(9999)` widens the box while
`minWidth` keeps short counts square. Put a row of them in a flex container with
`JustifyContent::Center` and leave the surrounding tile's width **auto** so the
frame grows with them — see `Docs/CSSLayout.md` and `Apps/UltraMail/ui/UltraMailAccountBar.cpp`
for a worked example.

## Following the theme

`BadgeStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's shape: the accent for the
`Primary` variant's fill (`BadgeStyle::primaryColor`), the panel for the ring
behind an overlay badge, the interface font at the caption size. The text
stays white (dark on amber) and the other variants' fills keep their
meaning. Under the theme policy a new badge follows the theme by itself
(`ApplyTheme`); a `SetStyle` by hand stops that, `SetFollowTheme(true)` after
it keeps both.

```cpp
auto count = std::make_shared<UltraCanvasBadge>("count", 24, 18);
BadgeStyle boxed = count->GetStyle();
boxed.cornerRadius = 4;
count->SetStyle(BadgeStyle::FromTheme(UltraCanvasTheme::Current(), boxed));
count->SetFollowTheme(true);
```

## Notes

- **One character** - "+", "!", a check mark - is centred in the badge by
  its drawn shape, not by the font's line: a "+" sat 1.5 px low that way.

- **Anchoring** requires the badge and its anchor to be siblings in the same
  container (so their bounds share a coordinate space). `AnchorTo()` takes the
  badge **out of flow** (`PositionType::AbsoluteUI`) so the parent's layout
  neither stacks it as a regular child nor lets it displace siblings, and sets a
  high z-index so it draws above the anchor. It sizes itself to its content and
  re-positions to the chosen corner each frame — so it tracks a moving or
  resizing anchor.
- **Grow inward.** An anchored badge is centred on its corner, so a long
  text sticks out past the anchor's edge by half its extra width. With
  `SetGrowInward(true)` a pill wider than it is tall keeps the outer edge a
  round badge would have and grows towards the anchor's middle - what a
  badge on a bar at the edge of the screen needs, where "100" would
  otherwise be cut off:

  ```cpp
  auto pill = toolbar->SetItemBadge("battery", "100", Colors::Green);
  if (pill) pill->SetGrowInward(true);
  ```

  A toolbar sets it for all of its item badges at once -
  `toolbar->SetItemBadgeGrowInward(true)` - the ones it has and the ones
  set later, so a count that reaches "99+" stays inside the bar as well.
- The badge publishes its content size to the CSS layout engine
  (`MeasureOwnContent` / `ComputeIntrinsicSizes`), so it also works as an
  auto-sized child of flex/grid containers; see `Docs/CSSLayout.md`.
- A count of `0` with show-zero off renders nothing (`IsBadgeVisible()` returns
  false); the element stays in place so it reappears when the count returns.
- The Warning variant uses dark text on amber for contrast; all other variants
  use white text.
- For an *interactive* pill with a remove button or selection, use
  `UltraCanvasChip` instead — a Badge is a passive indicator.
