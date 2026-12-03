// include/UltraCanvasAccessibilityBridge.h
// What the platform accessibility bridges (AT-SPI on Linux, UI Automation on
// Windows) share: the element tree as a screen reader walks it, stable ids for
// its nodes, screen geometry, and the difference between two versions of a
// text, and the parts an element draws itself as objects of their own.
// Applications do not use this header; elements describe themselves through
// UltraCanvasAccessibility.h.
// Version: 1.2.0 - parts (IAccessibleParts) as objects: PartIdMap, Part, PartCount, PartAt, PartScreenBounds
// Version: 1.1.0
// Last Modified: 2026-10-08
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAccessibility.h"

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

class UltraCanvasUIElement;
class UltraCanvasWindowBase;

namespace AccessibilityBridge {

// ===== TREE =====
// The application's windows, in registration order. Windows not created yet
// are left out.
std::vector<UltraCanvasWindowBase*> Windows();

// An element's children (a container's children; none otherwise).
std::vector<UltraCanvasUIElement*> Children(UltraCanvasUIElement* element);

// An element's parent in the tree: its container, else its window; null for
// a window (whose parent is the application).
UltraCanvasUIElement* Parent(UltraCanvasUIElement* element);

// The element as a window, or null.
UltraCanvasWindowBase* AsWindow(UltraCanvasUIElement* element);

// The window an element is shown in (the element itself for a window).
UltraCanvasWindowBase* WindowOf(UltraCanvasUIElement* element);

// Position among its parent's children (among the windows for a window), or -1.
int IndexInParent(UltraCanvasUIElement* element);

// The name to announce: the element's accessible name, a window's title.
std::string Name(UltraCanvasUIElement* element);

// True when the element is in a live window's tree. Used to refuse a stale
// id that outlived its element by a moment.
bool IsLive(UltraCanvasUIElement* element);

// ===== GEOMETRY =====
// Screen rectangles are in the platform's native screen pixels.
struct ScreenRect {
    int x = 0, y = 0, width = 0, height = 0;
    bool Contains(int px, int py) const { return px >= x && py >= y && px < x + width && py < y + height; }
};

// The element's rectangle on the screen.
ScreenRect ScreenBounds(UltraCanvasUIElement* element);

// A rectangle in a window's logical coordinates, on the screen.
ScreenRect WindowRectToScreen(UltraCanvasWindowBase* window, const Rect2Df& rect);

// A screen point in a window's logical coordinates.
Point2Df ScreenToWindow(UltraCanvasWindowBase* window, int x, int y);

// The deepest visible element under a screen point, starting at `root`
// (itself when no child is under the point), or null when the point is
// outside it.
UltraCanvasUIElement* HitTest(UltraCanvasUIElement* root, int x, int y);

// ===== IDS =====
// Small integer ids for elements, stable while the element lives. Ids are
// never reused, so a screen reader holding an old one gets "gone", not a
// different element.
class IdMap {
public:
    uint32_t IdOf(UltraCanvasUIElement* element);
    // The element with this id, or null when it is gone.
    UltraCanvasUIElement* ElementOf(uint32_t id) const;
    void Forget(UltraCanvasUIElement* element);
    void Clear();

private:
    std::unordered_map<UltraCanvasUIElement*, uint32_t> ids;
    std::unordered_map<uint32_t, UltraCanvasUIElement*> elements;
    uint32_t next = 1;
};

// ===== PARTS =====
// The parts an element draws itself (IAccessibleParts) - a spreadsheet's rows
// and cells, a slide editor's slides and shapes - which a bridge publishes as
// objects of their own, children of the element after its child elements.
// A part is named by its element and its path ({2} the third part, {2, 5} the
// sixth part of that). A grid's (IAccessibleTable) parts are its rows and a
// row's parts its cells, so cell (row, column) is the part {row, column}.

// The element's parts interface, or null.
IAccessibleParts* PartsInterface(UltraCanvasUIElement* element);

// How many parts `parent` holds ({}: the element's own); 0 without parts.
int PartCount(UltraCanvasUIElement* element, const std::vector<int>& parent);

// The part at `path`; role Unknown when there is none ({} is no part).
AccessiblePart Part(UltraCanvasUIElement* element, const std::vector<int>& path);

// The parts of `parent` under a point in window coordinates: the path of the
// deepest one, or `parent` itself when none of its parts is under the point.
std::vector<int> PartAt(UltraCanvasUIElement* element, const Point2Df& windowPoint,
                        const std::vector<int>& parent = {});

// A part's rectangle on the screen (empty when it is not shown).
ScreenRect PartScreenBounds(UltraCanvasUIElement* element, const std::vector<int>& path);

// Small integer ids for parts, as IdMap's for elements: stable while the
// element lives, never reused. An id names a place ({row, column}), not what
// is there, so it holds while cells change.
class PartIdMap {
public:
    uint32_t IdOf(UltraCanvasUIElement* element, const std::vector<int>& path);
    // The part with this id; false when it is unknown or its element is gone
    // (Forget). Whether the element still has such a part is Part()'s answer.
    bool PartOf(uint32_t id, UltraCanvasUIElement*& element, std::vector<int>& path) const;
    void Forget(UltraCanvasUIElement* element);
    void Clear();

private:
    std::map<std::pair<UltraCanvasUIElement*, std::vector<int>>, uint32_t> ids;
    std::unordered_map<uint32_t, std::pair<UltraCanvasUIElement*, std::vector<int>>> parts;
    uint32_t next = 1;
};

// ===== TEXT =====
// The text a screen reader reads from an element: its own IAccessibleText,
// else - for a text field or combo box that only reports a value text - a
// read-only view of that value (caret at its end). Null for a password field
// and for elements without text. The view is shared: valid until the next
// call, which is all a bridge's single request needs.
IAccessibleText* TextInterface(UltraCanvasUIElement* element);

// The text in [start, end) (characters; end < 0 = to the end).
std::string Substring(const std::string& utf8, int start, int end);

// The Unicode code point of the character at `offset`, or 0.
uint32_t CodePointAt(const std::string& utf8, int offset);

// What turned `before` into `after`: at character `start`, `removed` was
// replaced by `inserted`. False when they are equal.
bool Difference(const std::string& before, const std::string& after,
                int& start, std::string& removed, std::string& inserted);

// The character under a point in window coordinates, or -1. Elements report
// the nearest caret position, which over the right half of a character is
// the gap after it; a screen reader asks for the character itself.
int CharacterAtPoint(const IAccessibleText* text, const Point2Df& windowPoint);

// The rectangle covering characters [start, end) of a text, in window
// coordinates (empty when none of them is laid out). Looks at no more than
// `limit` characters.
Rect2Df RangeBounds(const IAccessibleText* text, int start, int end, int limit = 4096);

} // namespace AccessibilityBridge
} // namespace UltraCanvas
