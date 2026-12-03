// OS/MacOS/UltraCanvasMacOSAccessibility.mm
// The NSAccessibility bridge. A window's content view (UltraCanvasView) asks
// this file for its children, for the element under a point and for the
// focused element; every UltraCanvas element is answered by one
// UCAccessibilityElement (an NSAccessibilityElement subclass), kept for the
// element's lifetime so VoiceOver keeps its place.
//
// The pieces an element draws itself (IAccessibleParts) - a spreadsheet's
// rows and cells, a slide editor's slide strip, slides and shapes - are
// objects of their own too (UCAccessiblePart), the element's children after
// its child elements, each kept while its element lives. An element that is
// a grid (IAccessibleTable) answers as a table whose rows are its parts and
// a row's cells theirs. The part the keys act on (the active cell) is the
// focused element, and a move of it is announced as a move of the focus, so
// VoiceOver reads the cell the user moved to rather than the whole grid.
//
// What an element says comes from UltraCanvasAccessibility.h (role, name,
// description, toggle state, range value, value text, default action, the
// IAccessibleText and the parts); the tree, ids and parts from
// UltraCanvasAccessibilityBridge.h, shared with the AT-SPI and UI Automation
// bridges. Text ranges are NSString (UTF-16) ranges here and code points in
// UltraCanvas; the helpers below convert. Element objects only hold an id,
// part objects their element's id and their path: one whose element (or
// part) is gone answers as an empty, ignored element.
// Version: 1.3.0 - parts (IAccessibleParts) as objects of their own: rows and cells of a grid, a slide
//                  editor's slides and shapes; the focused part follows the active cell
// Version: 1.2.0 - the attributed string marks misspelled words
// Version: 1.1.0 - the roles TableRow, TableCell and Canvas
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasMacOSAccessibility.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasAccessibilityBridge.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasMacOSWindow.h"

#import <Cocoa/Cocoa.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#if __has_feature(objc_arc)
#define UC_AUTORELEASE(x) (x)
#define UC_RELEASE(x)
#else
#define UC_AUTORELEASE(x) [(x) autorelease]
#define UC_RELEASE(x) [(x) release]
#endif

using UltraCanvas::AccessiblePart;
using UltraCanvas::AccessibleRange;
using UltraCanvas::AccessibleRole;
using UltraCanvas::AccessibleTextAttributes;
using UltraCanvas::AccessibleTextBoundary;
using UltraCanvas::AccessibleToggleState;
using UltraCanvas::IAccessibleParts;
using UltraCanvas::IAccessibleTable;
using UltraCanvas::IAccessibleText;
using UltraCanvas::Point2Df;
using UltraCanvas::Rect2Df;
using UltraCanvas::UltraCanvasMacOSWindow;
using UltraCanvas::UltraCanvasUIElement;
using UltraCanvas::UltraCanvasWindowBase;
namespace AB = UltraCanvas::AccessibilityBridge;

namespace {

// ===== STATE =====

AB::IdMap gIds;
AB::PartIdMap gPartIds;
NSMutableDictionary* gObjects = nil;   // NSNumber(element id) -> UCAccessibilityElement
// NSNumber(element id) -> NSMutableDictionary of NSNumber(part id) ->
// UCAccessiblePart: grouped by element, so its parts go with it at once.
NSMutableDictionary* gParts = nil;
int gListener = 0;

// A whole column of a sheet selected is a million cells: the first ones say
// what it is (the spreadsheet's own GetSelectedParts stops there too).
constexpr NSUInteger kMostSelected = 4096;

UltraCanvasUIElement* Lookup(uint32_t id) {
    UltraCanvasUIElement* element = gIds.ElementOf(id);
    return element && AB::IsLive(element) ? element : nullptr;
}

UltraCanvasMacOSWindow* MacWindowOf(UltraCanvasUIElement* element) {
    return dynamic_cast<UltraCanvasMacOSWindow*>(AB::WindowOf(element));
}

NSView* ViewOf(UltraCanvasUIElement* element) {
    UltraCanvasMacOSWindow* window = MacWindowOf(element);
    return window ? window->GetContentView() : nil;
}

// An element worth announcing: one that described itself, or holds others.
bool IsReported(UltraCanvasUIElement* element) {
    return element && (element->GetAccessibleRole() != AccessibleRole::Unknown || !AB::Children(element).empty());
}

// ===== UTF-16 <-> CODE POINTS =====

int Utf8Length(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    return 4;
}

// The UTF-16 index of code point `offset` in `utf8`.
NSUInteger Utf16Index(const std::string& utf8, int offset) {
    NSUInteger units = 0;
    int points = 0;
    for (size_t i = 0; i < utf8.size() && points < offset; points++) {
        const int length = Utf8Length(static_cast<unsigned char>(utf8[i]));
        units += length == 4 ? 2 : 1;
        i += length;
    }
    return units;
}

// The code point holding UTF-16 index `index` in `utf8`.
int CodePointIndex(const std::string& utf8, NSUInteger index) {
    NSUInteger units = 0;
    int points = 0;
    for (size_t i = 0; i < utf8.size(); points++) {
        const int length = Utf8Length(static_cast<unsigned char>(utf8[i]));
        const NSUInteger width = length == 4 ? 2 : 1;
        if (units + width > index) return points;
        units += width;
        i += length;
    }
    return points;
}

NSString* ToNSString(const std::string& utf8) {
    NSString* s = [[NSString alloc] initWithBytes:utf8.data() length:utf8.size() encoding:NSUTF8StringEncoding];
    return s ? UC_AUTORELEASE(s) : @"";
}

// A code-point range [start, end) as an NSRange over `utf8`.
NSRange ToNSRange(const std::string& utf8, int start, int end) {
    const NSUInteger from = Utf16Index(utf8, start);
    const NSUInteger to = Utf16Index(utf8, std::max(start, end));
    return NSMakeRange(from, to - from);
}

// ===== GEOMETRY =====

// A rectangle in the element's window (logical points, top-left origin) on
// the screen, in AppKit screen coordinates.
NSRect ScreenRect(UltraCanvasUIElement* element, const Rect2Df& rect) {
    NSView* view = ViewOf(element);
    if (!view || !view.window) return NSZeroRect;
    // The view is flipped: window coordinates are its own.
    const NSRect inView = NSMakeRect(rect.x, rect.y, rect.width, rect.height);
    return [view.window convertRectToScreen:[view convertRect:inView toView:nil]];
}

// A screen point in a window's logical coordinates.
Point2Df WindowPoint(NSView* view, NSPoint screen) {
    if (!view || !view.window) return Point2Df(-1, -1);
    const NSRect inWindow = [view.window convertRectFromScreen:NSMakeRect(screen.x, screen.y, 0, 0)];
    const NSPoint inView = [view convertPoint:inWindow.origin fromView:nil];
    return Point2Df(static_cast<float>(inView.x), static_cast<float>(inView.y));
}

// The deepest visible element under a window point, among `root`'s
// descendants (null when none contains it).
UltraCanvasUIElement* HitTestIn(UltraCanvasUIElement* root, const Point2Df& point) {
    const auto children = AB::Children(root);
    for (auto it = children.rbegin(); it != children.rend(); ++it) {
        UltraCanvasUIElement* child = *it;
        if (!child->IsVisible() || !child->GetBoundsInWindow().Contains(point)) continue;
        if (UltraCanvasUIElement* deeper = HitTestIn(child, point)) return deeper;
        return child;
    }
    return nullptr;
}

// ===== TEXT LINES =====

// The line number holding code point `offset`.
NSInteger LineOf(IAccessibleText* text, int offset) {
    const int count = text->GetCharacterCount();
    NSInteger line = 0;
    int position = 0;
    while (position < count && line < 100000) {
        int start = 0, end = 0;
        text->GetTextAtOffset(position, AccessibleTextBoundary::Line, start, end);
        if (end <= position) end = position + 1;
        if (offset < end) return line;
        position = end;
        line++;
    }
    return std::max<NSInteger>(0, line - (offset >= count && count > 0 ? 1 : 0));
}

// The code-point extent of line `line`; false past the last.
bool LineExtent(IAccessibleText* text, NSInteger line, int& start, int& end) {
    const int count = text->GetCharacterCount();
    int position = 0;
    for (NSInteger current = 0; position < count && current < 100000; current++) {
        text->GetTextAtOffset(position, AccessibleTextBoundary::Line, start, end);
        if (end <= position) end = position + 1;
        if (current == line) return true;
        position = end;
    }
    start = end = count;
    return line == 0;
}

void EnsureListening();

} // namespace

// ===== ELEMENT OBJECTS =====

@interface UCAccessibilityElement : NSAccessibilityElement
@property (nonatomic, assign) uint32_t elementId;
@end

// A part an element draws itself (IAccessibleParts). It names a place - its
// element and its path, {row, column} for a cell - not what is there, so the
// object holds while the cell's content changes.
@interface UCAccessiblePart : NSAccessibilityElement
@property (nonatomic, assign) uint32_t ownerId;   // the element's id (gIds)
- (instancetype)initWithOwner:(uint32_t)owner path:(const std::vector<int>&)path;
@end

namespace {

UCAccessibilityElement* ObjectFor(UltraCanvasUIElement* element) {
    if (!element) return nil;
    if (!gObjects) gObjects = [[NSMutableDictionary alloc] init];
    const uint32_t id = gIds.IdOf(element);
    NSNumber* key = [NSNumber numberWithUnsignedInt:id];
    UCAccessibilityElement* object = [gObjects objectForKey:key];
    if (!object) {
        object = [[UCAccessibilityElement alloc] init];
        object.elementId = id;
        [gObjects setObject:object forKey:key];
        UC_RELEASE(object);   // the dictionary holds it
    }
    return object;
}

// The object for the part of `element` at `path` (not empty), the same one
// each time while the element lives.
UCAccessiblePart* PartObjectFor(UltraCanvasUIElement* element, const std::vector<int>& path) {
    if (!element || path.empty()) return nil;
    if (!gParts) gParts = [[NSMutableDictionary alloc] init];
    const uint32_t ownerId = gIds.IdOf(element);
    NSNumber* ownerKey = [NSNumber numberWithUnsignedInt:ownerId];
    NSMutableDictionary* parts = [gParts objectForKey:ownerKey];
    if (!parts) {
        parts = [[NSMutableDictionary alloc] init];
        [gParts setObject:parts forKey:ownerKey];
        UC_RELEASE(parts);   // gParts holds it
    }
    NSNumber* key = [NSNumber numberWithUnsignedInt:gPartIds.IdOf(element, path)];
    UCAccessiblePart* object = [parts objectForKey:key];
    if (!object) {
        object = [[UCAccessiblePart alloc] initWithOwner:ownerId path:path];
        [parts setObject:object forKey:key];
        UC_RELEASE(object);   // the dictionary holds it
    }
    return object;
}

// The parts `parent` holds ({}: the element's own), in order.
void AppendParts(UltraCanvasUIElement* element, const std::vector<int>& parent, NSMutableArray* out) {
    const int count = AB::PartCount(element, parent);
    std::vector<int> path = parent;
    path.push_back(0);
    for (int i = 0; i < count; i++) {
        path.back() = i;
        [out addObject:PartObjectFor(element, path)];
    }
}

// What has the focus inside a focused element: the part the keys act on when
// it draws its own (a spreadsheet's active cell), else the element itself.
id FocusObjectOf(UltraCanvasUIElement* element) {
    if (IAccessibleParts* parts = AB::PartsInterface(element)) {
        const std::vector<int> path = parts->GetFocusedPart();
        if (!path.empty() && AB::Part(element, path).role != AccessibleRole::Unknown) {
            return PartObjectFor(element, path);
        }
    }
    return ObjectFor(element);
}

// A part's role. A part has no element of its own to fall back on, so what
// it says it is, or unknown. A list item is a group, as for an element.
NSAccessibilityRole PartRole(AccessibleRole role) {
    switch (role) {
        case AccessibleRole::TableCell: return NSAccessibilityCellRole;
        case AccessibleRole::TableRow:  return NSAccessibilityRowRole;
        case AccessibleRole::Table:     return NSAccessibilityTableRole;
        case AccessibleRole::List:      return NSAccessibilityListRole;
        case AccessibleRole::ListItem:  return NSAccessibilityGroupRole;
        case AccessibleRole::Image:     return NSAccessibilityImageRole;
        case AccessibleRole::Label:     return NSAccessibilityStaticTextRole;
        case AccessibleRole::Button:    return NSAccessibilityButtonRole;
        case AccessibleRole::Link:      return NSAccessibilityLinkRole;
        case AccessibleRole::MenuItem:  return NSAccessibilityMenuItemRole;
        case AccessibleRole::Canvas:
        case AccessibleRole::Group:     return NSAccessibilityGroupRole;
        default:                        return NSAccessibilityUnknownRole;
    }
}

// The parent VoiceOver walks up to: the element's parent object, or the
// window's content view for a top-level element.
id ParentObjectOf(UltraCanvasUIElement* element) {
    UltraCanvasUIElement* parent = AB::Parent(element);
    if (!parent || AB::AsWindow(parent)) return ViewOf(element);
    // Skip layout-only containers that are not reported.
    while (parent && !AB::AsWindow(parent) && !IsReported(parent)) parent = AB::Parent(parent);
    if (!parent || AB::AsWindow(parent)) return ViewOf(element);
    return ObjectFor(parent);
}

// The children VoiceOver sees: reported elements, with the children of
// unreported layout containers lifted into their place.
void CollectChildren(UltraCanvasUIElement* element, NSMutableArray* out) {
    for (UltraCanvasUIElement* child : AB::Children(element)) {
        if (!child->IsVisible()) continue;
        if (child->GetAccessibleRole() != AccessibleRole::Unknown) {
            [out addObject:ObjectFor(child)];
        } else {
            CollectChildren(child, out);
        }
    }
}

} // namespace

@implementation UCAccessibilityElement

@synthesize elementId;

- (UltraCanvasUIElement*)ucElement {
    return Lookup(self.elementId);
}

// ----- identity -----

- (BOOL)isAccessibilityElement {
    UltraCanvasUIElement* element = [self ucElement];
    return element && element->GetAccessibleRole() != AccessibleRole::Unknown;
}

- (NSAccessibilityRole)accessibilityRole {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element) return NSAccessibilityUnknownRole;
    switch (element->GetAccessibleRole()) {
        case AccessibleRole::Button:      return NSAccessibilityButtonRole;
        case AccessibleRole::CheckBox:    return NSAccessibilityCheckBoxRole;
        case AccessibleRole::RadioButton: return NSAccessibilityRadioButtonRole;
        case AccessibleRole::Switch:      return NSAccessibilityCheckBoxRole;   // subrole AXSwitch
        case AccessibleRole::Label:       return NSAccessibilityStaticTextRole;
        case AccessibleRole::TextField:   return NSAccessibilityTextFieldRole;
        case AccessibleRole::TextArea:
        case AccessibleRole::Document:    return NSAccessibilityTextAreaRole;
        case AccessibleRole::List:        return NSAccessibilityListRole;
        case AccessibleRole::ListItem:    return NSAccessibilityGroupRole;
        case AccessibleRole::Table:       return NSAccessibilityTableRole;
        case AccessibleRole::Image:       return NSAccessibilityImageRole;
        case AccessibleRole::Link:        return NSAccessibilityLinkRole;
        case AccessibleRole::Menu:        return NSAccessibilityMenuRole;
        case AccessibleRole::MenuItem:    return NSAccessibilityMenuItemRole;
        case AccessibleRole::ComboBox:    return NSAccessibilityPopUpButtonRole;
        case AccessibleRole::Slider:      return NSAccessibilitySliderRole;
        case AccessibleRole::SpinButton:  return NSAccessibilityIncrementorRole;
        case AccessibleRole::ProgressBar: {
            AccessibleRange range;
            return element->GetAccessibleRange(range) ? NSAccessibilityProgressIndicatorRole
                                                      : NSAccessibilityBusyIndicatorRole;
        }
        case AccessibleRole::Toolbar:     return NSAccessibilityToolbarRole;
        case AccessibleRole::TabList:     return NSAccessibilityTabGroupRole;
        case AccessibleRole::Tree:        return NSAccessibilityOutlineRole;
        case AccessibleRole::TableRow:    return NSAccessibilityRowRole;
        case AccessibleRole::TableCell:   return NSAccessibilityCellRole;
        case AccessibleRole::Window:
        case AccessibleRole::Canvas:
        case AccessibleRole::Group:       return NSAccessibilityGroupRole;
        case AccessibleRole::Unknown:     break;
    }
    return AB::Children(element).empty() ? NSAccessibilityUnknownRole : NSAccessibilityGroupRole;
}

- (NSAccessibilitySubrole)accessibilitySubrole {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element) return nil;
    if (element->IsAccessiblePassword()) return NSAccessibilitySecureTextFieldSubrole;
    if (element->GetAccessibleRole() == AccessibleRole::Switch) return @"AXSwitch";
    if (element->GetAccessibleRole() == AccessibleRole::Button &&
        element->GetAccessibleToggleState() != AccessibleToggleState::NotToggleable) {
        return NSAccessibilityToggleSubrole;
    }
    return nil;
}

- (NSString*)accessibilityLabel {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? ToNSString(AB::Name(element)) : @"";
}

- (NSString*)accessibilityHelp {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element) return nil;
    const std::string help = element->GetAccessibleDescription();
    return help.empty() ? nil : ToNSString(help);
}

- (NSString*)accessibilityIdentifier {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? ToNSString(element->GetIdentifier()) : @"";
}

// ----- tree and place -----

- (id)accessibilityParent {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? ParentObjectOf(element) : nil;
}

// Its child elements, then the parts it draws itself.
- (NSArray*)accessibilityChildren {
    UltraCanvasUIElement* element = [self ucElement];
    NSMutableArray* children = [NSMutableArray array];
    if (element) {
        CollectChildren(element, children);
        AppendParts(element, {}, children);
    }
    return children;
}

- (id)accessibilityWindow {
    UltraCanvasUIElement* element = [self ucElement];
    NSView* view = element ? ViewOf(element) : nil;
    return view ? view.window : nil;
}

- (id)accessibilityTopLevelUIElement {
    return [self accessibilityWindow];
}

- (NSRect)accessibilityFrame {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? ScreenRect(element, element->GetBoundsInWindow()) : NSZeroRect;
}

- (id)accessibilityHitTest:(NSPoint)point {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element) return nil;
    const Point2Df at = WindowPoint(ViewOf(element), point);
    UltraCanvasUIElement* hit = HitTestIn(element, at);
    while (hit && hit != element && !IsReported(hit)) hit = AB::Parent(hit);
    if (hit && hit != element) return ObjectFor(hit);
    // On the element itself: the deepest part it draws there (a cell).
    const std::vector<int> path = AB::PartAt(element, at);
    if (!path.empty()) return PartObjectFor(element, path);
    return self;
}

// ----- state -----

- (BOOL)isAccessibilityEnabled {
    UltraCanvasUIElement* element = [self ucElement];
    return element && !element->IsDisabled();
}

- (BOOL)isAccessibilityFocused {
    UltraCanvasUIElement* element = [self ucElement];
    return element && element->IsFocused();
}

- (void)setAccessibilityFocused:(BOOL)focused {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element || !focused || !element->CanReceiveFocus()) return;
    if (UltraCanvasWindowBase* window = element->GetWindow()) window->SetFocusedElement(element);
}

// ----- value -----

- (id)accessibilityValue {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element || element->IsAccessiblePassword()) return nil;
    switch (element->GetAccessibleToggleState()) {
        case AccessibleToggleState::On:    return [NSNumber numberWithInt:1];
        case AccessibleToggleState::Off:   return [NSNumber numberWithInt:0];
        case AccessibleToggleState::Mixed: return [NSNumber numberWithInt:2];
        case AccessibleToggleState::NotToggleable: break;
    }
    AccessibleRange range;
    if (element->GetAccessibleRange(range)) return [NSNumber numberWithDouble:range.value];
    if (IAccessibleText* text = AB::TextInterface(element)) return ToNSString(text->GetAccessibleText());
    const std::string value = element->GetAccessibleValueText();
    return value.empty() ? nil : ToNSString(value);
}

- (void)setAccessibilityValue:(id)value {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element) return;
    if ([value isKindOfClass:[NSNumber class]]) {
        element->SetAccessibleValue([(NSNumber*)value doubleValue]);
    } else if ([value isKindOfClass:[NSString class]]) {
        const char* utf8 = [(NSString*)value UTF8String];
        element->SetAccessibleValueText(utf8 ? utf8 : "");
    }
}

- (id)accessibilityMinValue {
    UltraCanvasUIElement* element = [self ucElement];
    AccessibleRange range;
    return element && element->GetAccessibleRange(range) ? [NSNumber numberWithDouble:range.minimum] : nil;
}

- (id)accessibilityMaxValue {
    UltraCanvasUIElement* element = [self ucElement];
    AccessibleRange range;
    return element && element->GetAccessibleRange(range) ? [NSNumber numberWithDouble:range.maximum] : nil;
}

// ----- actions -----

- (BOOL)accessibilityPerformPress {
    UltraCanvasUIElement* element = [self ucElement];
    return element && !element->GetAccessibleActionName().empty() && element->DoAccessibleAction();
}

- (BOOL)stepBy:(double)direction {
    UltraCanvasUIElement* element = [self ucElement];
    AccessibleRange range;
    if (!element || !element->GetAccessibleRange(range) || range.readOnly) return NO;
    const double step = range.step > 0 ? range.step : (range.maximum - range.minimum) / 20.0;
    const double next = std::clamp(range.value + direction * step, range.minimum, range.maximum);
    return element->SetAccessibleValue(next);
}

- (BOOL)accessibilityPerformIncrement { return [self stepBy:1.0]; }
- (BOOL)accessibilityPerformDecrement { return [self stepBy:-1.0]; }

// ----- table (a grid of cells: an IAccessibleTable) -----
// Its rows are its parts {row}, a row's cells the parts {row, column}.

- (IAccessibleTable*)ucTable {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? element->GetAccessibleTableInterface() : nullptr;
}

// The table attributes only for a grid, so a list or a group does not read
// as a table of no rows. Everything else as NSAccessibilityElement decides.
- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    if (selector == @selector(accessibilityRows) || selector == @selector(accessibilityVisibleRows) ||
        selector == @selector(accessibilitySelectedRows) || selector == @selector(accessibilitySelectedCells) ||
        selector == @selector(accessibilityRowCount) || selector == @selector(accessibilityColumnCount) ||
        selector == @selector(accessibilityCellForColumn:row:)) {
        return [self ucTable] != nullptr;
    }
    return [super isAccessibilitySelectorAllowed:selector];
}

- (NSArray*)accessibilityRows {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element || !element->GetAccessibleTableInterface()) return nil;
    NSMutableArray* rows = [NSMutableArray array];
    AppendParts(element, {}, rows);
    return rows;
}

- (NSInteger)accessibilityRowCount {
    IAccessibleTable* table = [self ucTable];
    return table ? table->GetRowCount() : 0;
}

- (NSInteger)accessibilityColumnCount {
    IAccessibleTable* table = [self ucTable];
    return table ? table->GetColumnCount() : 0;
}

// The rows on screen. A grid's rows are stacked, so those are one run, and
// the grid keeps its active cell in view: the run is looked for outward from
// the active cell's row. Placing a row far from the view costs its distance
// to it, so a sheet of many thousand rows is not measured row by row.
- (NSArray*)accessibilityVisibleRows {
    UltraCanvasUIElement* element = [self ucElement];
    IAccessibleTable* table = element ? element->GetAccessibleTableInterface() : nullptr;
    if (!table) return nil;
    const int count = AB::PartCount(element, {});
    const auto shown = [element](int row) {
        const Rect2Df bounds = AB::Part(element, {row}).bounds;
        return bounds.width > 0 && bounds.height > 0;
    };
    NSMutableArray* rows = [NSMutableArray array];
    int focusedRow = -1, focusedColumn = -1;
    if (table->GetFocusedCell(focusedRow, focusedColumn) && focusedRow >= 0 && focusedRow < count &&
        shown(focusedRow)) {
        int first = focusedRow, last = focusedRow;
        while (first > 0 && shown(first - 1)) first--;
        while (last + 1 < count && shown(last + 1)) last++;
        for (int row = first; row <= last; row++) [rows addObject:PartObjectFor(element, {row})];
        return rows;
    }
    // Without the active cell in view, each row is looked at.
    for (int row = 0; row < count; row++) {
        if (shown(row)) [rows addObject:PartObjectFor(element, {row})];
    }
    return rows;
}

// The selected block's cells.
- (NSArray*)accessibilitySelectedCells {
    UltraCanvasUIElement* element = [self ucElement];
    IAccessibleTable* table = element ? element->GetAccessibleTableInterface() : nullptr;
    if (!table) return nil;
    NSMutableArray* cells = [NSMutableArray array];
    int firstRow = 0, firstColumn = 0, lastRow = -1, lastColumn = -1;
    if (!table->GetSelectedCells(firstRow, firstColumn, lastRow, lastColumn)) return cells;
    const int rows = std::min(lastRow, AB::PartCount(element, {}) - 1);
    for (int row = std::max(0, firstRow); row <= rows && cells.count < kMostSelected; row++) {
        const int columns = std::min(lastColumn, AB::PartCount(element, {row}) - 1);
        for (int column = std::max(0, firstColumn); column <= columns && cells.count < kMostSelected; column++) {
            [cells addObject:PartObjectFor(element, {row, column})];
        }
    }
    return cells;
}

// The rows the selected block spans from end to end (a whole row selected),
// as the AT-SPI bridge reports them: a block inside a row is selected cells.
- (NSArray*)accessibilitySelectedRows {
    UltraCanvasUIElement* element = [self ucElement];
    IAccessibleTable* table = element ? element->GetAccessibleTableInterface() : nullptr;
    if (!table) return nil;
    NSMutableArray* rows = [NSMutableArray array];
    int firstRow = 0, firstColumn = 0, lastRow = -1, lastColumn = -1;
    if (!table->GetSelectedCells(firstRow, firstColumn, lastRow, lastColumn) || firstColumn > 0 ||
        lastColumn < table->GetColumnCount() - 1) {
        return rows;
    }
    const int last = std::min(lastRow, AB::PartCount(element, {}) - 1);
    for (int row = std::max(0, firstRow); row <= last && rows.count < kMostSelected; row++) {
        [rows addObject:PartObjectFor(element, {row})];
    }
    return rows;
}

- (id)accessibilityCellForColumn:(NSInteger)column row:(NSInteger)row {
    UltraCanvasUIElement* element = [self ucElement];
    if (!element || !element->GetAccessibleTableInterface() || row < 0 || column < 0) return nil;
    if (row >= AB::PartCount(element, {})) return nil;
    const int r = static_cast<int>(row);
    if (column >= AB::PartCount(element, {r})) return nil;
    return PartObjectFor(element, {r, static_cast<int>(column)});
}

// ----- text (elements with an IAccessibleText, and text fields) -----

- (IAccessibleText*)ucText {
    UltraCanvasUIElement* element = [self ucElement];
    return element ? AB::TextInterface(element) : nullptr;
}

- (NSInteger)accessibilityNumberOfCharacters {
    IAccessibleText* text = [self ucText];
    return text ? static_cast<NSInteger>(Utf16Index(text->GetAccessibleText(), text->GetCharacterCount())) : 0;
}

- (NSRange)accessibilitySelectedTextRange {
    IAccessibleText* text = [self ucText];
    if (!text) return NSMakeRange(0, 0);
    int start = 0, end = 0;
    if (!text->GetSelection(start, end)) start = end = text->GetCaretOffset();
    if (start > end) std::swap(start, end);
    return ToNSRange(text->GetAccessibleText(), start, end);
}

- (void)setAccessibilitySelectedTextRange:(NSRange)range {
    IAccessibleText* text = [self ucText];
    if (!text) return;
    const std::string all = text->GetAccessibleText();
    const int start = CodePointIndex(all, range.location);
    const int end = CodePointIndex(all, range.location + range.length);
    if (start == end) text->SetCaretOffset(start);
    else text->SetSelection(start, end);
}

- (NSString*)accessibilitySelectedText {
    IAccessibleText* text = [self ucText];
    if (!text) return nil;
    int start = 0, end = 0;
    if (!text->GetSelection(start, end) || start == end) return @"";
    return ToNSString(AB::Substring(text->GetAccessibleText(), std::min(start, end), std::max(start, end)));
}

- (NSRange)accessibilityVisibleCharacterRange {
    IAccessibleText* text = [self ucText];
    if (!text) return NSMakeRange(0, 0);
    return NSMakeRange(0, static_cast<NSUInteger>([self accessibilityNumberOfCharacters]));
}

- (NSInteger)accessibilityInsertionPointLineNumber {
    IAccessibleText* text = [self ucText];
    return text ? LineOf(text, text->GetCaretOffset()) : 0;
}

- (NSString*)accessibilityStringForRange:(NSRange)range {
    IAccessibleText* text = [self ucText];
    if (!text) return nil;
    NSString* all = ToNSString(text->GetAccessibleText());
    if (range.location > all.length) return @"";
    range.length = std::min(range.length, all.length - range.location);
    return [all substringWithRange:range];
}

- (NSAttributedString*)accessibilityAttributedStringForRange:(NSRange)range {
    NSString* plain = [self accessibilityStringForRange:range];
    if (!plain) return nil;
    NSMutableAttributedString* attributed = [[NSMutableAttributedString alloc] initWithString:plain];
    // The range's runs of formatting (GetAttributesAt): a word the spell
    // checker flagged is marked, and VoiceOver says it is misspelled.
    IAccessibleText* text = [self ucText];
    if (text && plain.length > 0) {
        const std::string all = text->GetAccessibleText();
        const int first = CodePointIndex(all, range.location);
        const int last = CodePointIndex(all, range.location + plain.length);
        for (int at = first; at < last;) {
            int start = at, end = at + 1;
            const AccessibleTextAttributes attributes = text->GetAttributesAt(at, start, end);
            end = std::min(std::max(end, at + 1), last);
            // In the string's own indices, inside it (a range may start or
            // end inside a character's surrogate pair).
            const NSUInteger from = std::max(Utf16Index(all, at), range.location) - range.location;
            const NSUInteger to = std::min(Utf16Index(all, end), range.location + plain.length) - range.location;
            if (attributes.misspelled && to > from) {
                [attributed addAttribute:NSAccessibilityMarkedMisspelledTextAttribute
                                   value:@YES
                                   range:NSMakeRange(from, to - from)];
            }
            at = end;
        }
    }
    return UC_AUTORELEASE(attributed);
}

- (NSInteger)accessibilityLineForIndex:(NSInteger)index {
    IAccessibleText* text = [self ucText];
    if (!text || index < 0) return 0;
    return LineOf(text, CodePointIndex(text->GetAccessibleText(), static_cast<NSUInteger>(index)));
}

- (NSRange)accessibilityRangeForLine:(NSInteger)line {
    IAccessibleText* text = [self ucText];
    if (!text || line < 0) return NSMakeRange(0, 0);
    int start = 0, end = 0;
    if (!LineExtent(text, line, start, end)) return NSMakeRange(NSNotFound, 0);
    return ToNSRange(text->GetAccessibleText(), start, end);
}

- (NSRange)accessibilityRangeForIndex:(NSInteger)index {
    IAccessibleText* text = [self ucText];
    if (!text || index < 0) return NSMakeRange(0, 0);
    const std::string all = text->GetAccessibleText();
    const int point = CodePointIndex(all, static_cast<NSUInteger>(index));
    return ToNSRange(all, point, std::min(point + 1, text->GetCharacterCount()));
}

- (NSRange)accessibilityStyleRangeForIndex:(NSInteger)index {
    IAccessibleText* text = [self ucText];
    if (!text || index < 0) return NSMakeRange(0, 0);
    const std::string all = text->GetAccessibleText();
    int start = 0, end = 0;
    text->GetAttributesAt(CodePointIndex(all, static_cast<NSUInteger>(index)), start, end);
    return ToNSRange(all, start, end);
}

- (NSRect)accessibilityFrameForRange:(NSRange)range {
    UltraCanvasUIElement* element = [self ucElement];
    IAccessibleText* text = [self ucText];
    if (!element || !text) return NSZeroRect;
    const std::string all = text->GetAccessibleText();
    const int start = CodePointIndex(all, range.location);
    const int end = std::max(start + 1, CodePointIndex(all, range.location + range.length));
    const Rect2Df box = AB::RangeBounds(text, start, end);
    if (box.width <= 0 && box.height <= 0) return NSZeroRect;
    return ScreenRect(element, box);
}

- (NSRange)accessibilityRangeForPosition:(NSPoint)point {
    UltraCanvasUIElement* element = [self ucElement];
    IAccessibleText* text = [self ucText];
    if (!element || !text) return NSMakeRange(0, 0);
    const int offset = AB::CharacterAtPoint(text, WindowPoint(ViewOf(element), point));
    if (offset < 0) return NSMakeRange(NSNotFound, 0);
    const std::string all = text->GetAccessibleText();
    return ToNSRange(all, offset, std::min(offset + 1, text->GetCharacterCount()));
}

@end

// ===== PART OBJECTS =====
// A part says what its element says of it (AB::Part): role, name,
// description, bounds, selected and focused. It is placed by its element, so
// it cannot be moved, pressed or given the focus from here.

@implementation UCAccessiblePart {
    std::vector<int> partPath;
}

@synthesize ownerId;

- (instancetype)initWithOwner:(uint32_t)owner path:(const std::vector<int>&)path {
    self = [super init];
    if (self) {
        ownerId = owner;
        partPath = path;
    }
    return self;
}

// The part's element, and in `part` what it says of the part now; null when
// the element is gone or no longer has the part (a row past the end of a
// sheet that shrank), and the object answers as an empty, ignored element.
- (UltraCanvasUIElement*)ucOwner:(AccessiblePart*)part {
    UltraCanvasUIElement* element = Lookup(self.ownerId);
    if (!element) return nullptr;
    const AccessiblePart current = AB::Part(element, partPath);
    if (current.role == AccessibleRole::Unknown) return nullptr;
    if (part) *part = current;
    return element;
}

// The row of a grid this part is, or -1.
- (int)ucGridRow {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    return element && partPath.size() == 1 && element->GetAccessibleTableInterface() ? partPath[0] : -1;
}

// The cell of a grid this part is; NO for any other part.
- (BOOL)ucCellRow:(int*)row column:(int*)column {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    if (!element || partPath.size() != 2 || !element->GetAccessibleTableInterface()) return NO;
    *row = partPath[0];
    *column = partPath[1];
    return YES;
}

// ----- identity -----

- (BOOL)isAccessibilityElement {
    return [self ucOwner:nullptr] != nullptr;
}

- (NSAccessibilityRole)accessibilityRole {
    AccessiblePart part;
    return [self ucOwner:&part] ? PartRole(part.role) : NSAccessibilityUnknownRole;
}

// The name ("B3 42"); the description (a cell's formula) after it.
- (NSString*)accessibilityLabel {
    AccessiblePart part;
    return [self ucOwner:&part] ? ToNSString(part.name) : @"";
}

- (NSString*)accessibilityHelp {
    AccessiblePart part;
    if (![self ucOwner:&part] || part.description.empty()) return nil;
    return ToNSString(part.description);
}

// ----- tree and place -----

// The part holding it, or the element for a top-level part.
- (id)accessibilityParent {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    if (!element) return nil;
    if (partPath.size() == 1) return ObjectFor(element);
    return PartObjectFor(element, std::vector<int>(partPath.begin(), partPath.end() - 1));
}

- (NSArray*)accessibilityChildren {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    NSMutableArray* children = [NSMutableArray array];
    if (element) AppendParts(element, partPath, children);
    return children;
}

- (id)accessibilityWindow {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    NSView* view = element ? ViewOf(element) : nil;
    return view ? view.window : nil;
}

- (id)accessibilityTopLevelUIElement {
    return [self accessibilityWindow];
}

// Empty when it is not shown (a cell scrolled out of view).
- (NSRect)accessibilityFrame {
    AccessiblePart part;
    UltraCanvasUIElement* element = [self ucOwner:&part];
    if (!element || part.bounds.width <= 0 || part.bounds.height <= 0) return NSZeroRect;
    return ScreenRect(element, part.bounds);
}

- (id)accessibilityHitTest:(NSPoint)point {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    if (!element) return nil;
    const std::vector<int> path = AB::PartAt(element, WindowPoint(ViewOf(element), point), partPath);
    if (path.size() > partPath.size()) return PartObjectFor(element, path);
    return self;
}

// ----- state -----

- (BOOL)isAccessibilityEnabled {
    UltraCanvasUIElement* element = [self ucOwner:nullptr];
    return element && !element->IsDisabled();
}

- (BOOL)isAccessibilitySelected {
    AccessiblePart part;
    return [self ucOwner:&part] && part.selected;
}

- (BOOL)isAccessibilityFocused {
    AccessiblePart part;
    return [self ucOwner:&part] && part.focused;
}

// ----- a grid's row or cell -----

// The place in the table only for a grid's rows and cells; everything else
// as NSAccessibilityElement decides.
- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    if (selector == @selector(accessibilityRowIndexRange) || selector == @selector(accessibilityColumnIndexRange)) {
        int row = 0, column = 0;
        return [self ucCellRow:&row column:&column];
    }
    if (selector == @selector(accessibilityIndex)) return [self ucGridRow] >= 0;
    return [super isAccessibilitySelectorAllowed:selector];
}

- (NSInteger)accessibilityIndex {
    const int row = [self ucGridRow];
    return row >= 0 ? row : 0;
}

- (NSRange)accessibilityRowIndexRange {
    int row = 0, column = 0;
    if (![self ucCellRow:&row column:&column]) return NSMakeRange(0, 0);
    return NSMakeRange(static_cast<NSUInteger>(row), 1);
}

- (NSRange)accessibilityColumnIndexRange {
    int row = 0, column = 0;
    if (![self ucCellRow:&row column:&column]) return NSMakeRange(0, 0);
    return NSMakeRange(static_cast<NSUInteger>(column), 1);
}

@end

// ===== EVENTS =====

namespace {

void Post(UltraCanvasUIElement* element, NSString* notification) {
    if (!element) return;
    NSAccessibilityPostNotification(ObjectFor(element), notification);
}

// The part of `element` the keys act on now (a spreadsheet's active cell, a
// slide editor's slide or shape): the selection around it changed and, while
// the element has the focus, the focus moved to it - VoiceOver reads the
// focused element on that, so it says the new cell.
void OnPartFocus(UltraCanvasUIElement* element, const std::vector<int>& path) {
    if (!element || path.empty() || AB::Part(element, path).role == AccessibleRole::Unknown) return;
    if (element->GetAccessibleTableInterface()) {
        NSAccessibilityPostNotification(ObjectFor(element), NSAccessibilitySelectedCellsChangedNotification);
    } else {
        id parent = ObjectFor(element);
        if (path.size() > 1) parent = PartObjectFor(element, std::vector<int>(path.begin(), path.end() - 1));
        NSAccessibilityPostNotification(parent, NSAccessibilitySelectedChildrenChangedNotification);
    }
    if (element->IsFocused()) {
        NSAccessibilityPostNotification(PartObjectFor(element, path), NSAccessibilityFocusedUIElementChangedNotification);
    }
}

void OnAccessibilityEvent(const UltraCanvas::AccessibilityEvent& event) {
    using UltraCanvas::AccessibilityEventType;
    UltraCanvasUIElement* element = event.element;
    switch (event.type) {
        case AccessibilityEventType::ElementDestroyed: {
            NSNumber* key = [NSNumber numberWithUnsignedInt:gIds.IdOf(element)];
            // Its parts go with it. They are told after the ids are dropped,
            // so one asked about itself meanwhile answers as gone.
            NSArray* parts = [[gParts objectForKey:key] allValues];
            [gParts removeObjectForKey:key];
            gPartIds.Forget(element);
            if (UCAccessibilityElement* object = [gObjects objectForKey:key]) {
                NSAccessibilityPostNotification(object, NSAccessibilityUIElementDestroyedNotification);
                [gObjects removeObjectForKey:key];
            }
            gIds.Forget(element);
            for (id part in parts) NSAccessibilityPostNotification(part, NSAccessibilityUIElementDestroyedNotification);
            break;
        }
        case AccessibilityEventType::FocusChanged:
            // What the focus query answers: its focused part, if it has one.
            if (element) {
                NSAccessibilityPostNotification(FocusObjectOf(element), NSAccessibilityFocusedUIElementChangedNotification);
            }
            break;
        case AccessibilityEventType::TextChanged:
        case AccessibilityEventType::ValueChanged:
        case AccessibilityEventType::StateChanged:
            Post(element, NSAccessibilityValueChangedNotification);
            break;
        case AccessibilityEventType::CaretMoved:
            Post(element, NSAccessibilitySelectedTextChangedNotification);
            break;
        case AccessibilityEventType::SelectionChanged:
            // A selection among the parts (the active cell moved): the part
            // takes the focus; a text selection only when there is text.
            if (!event.part.empty()) {
                OnPartFocus(element, event.part);
                if (!element || !AB::TextInterface(element)) break;
            }
            Post(element, NSAccessibilitySelectedTextChangedNotification);
            break;
        case AccessibilityEventType::NameChanged:
            Post(element, NSAccessibilityTitleChangedNotification);
            break;
    }
}

void EnsureListening() {
    // Only once VoiceOver (or another client) has asked: until then elements
    // need not build events at all.
    if (!gListener) gListener = UltraCanvas::UltraCanvasAccessibility::AddListener(OnAccessibilityEvent);
}

} // namespace

// ===== ENTRY POINTS =====

namespace UltraCanvas {
namespace MacOSAccessibility {

NSArray* WindowChildren(UltraCanvasMacOSWindow* window) {
    if (!window) return nil;
    EnsureListening();
    NSMutableArray* children = [NSMutableArray array];
    CollectChildren(window, children);
    return children;
}

id HitTest(UltraCanvasMacOSWindow* window, NSPoint screenPoint) {
    if (!window) return nil;
    EnsureListening();
    const Point2Df point = WindowPoint(window->GetContentView(), screenPoint);
    UltraCanvasUIElement* hit = HitTestIn(window, point);
    while (hit && !AB::AsWindow(hit) && !IsReported(hit)) hit = AB::Parent(hit);
    if (!hit || AB::AsWindow(hit)) return nil;
    // The deepest part the element draws there (a cell), else the element.
    const std::vector<int> path = AB::PartAt(hit, point);
    if (!path.empty()) return PartObjectFor(hit, path);
    return ObjectFor(hit);
}

// The focused element, or the part of it the keys act on (a spreadsheet's
// active cell), so VoiceOver reads the cell rather than the grid.
id FocusedElement(UltraCanvasMacOSWindow* window) {
    if (!window) return nil;
    EnsureListening();
    UltraCanvasUIElement* focused = window->GetFocusedElement();
    return focused && focused != window ? FocusObjectOf(focused) : nil;
}

void Shutdown() {
    if (gListener) UltraCanvasAccessibility::RemoveListener(gListener);
    gListener = 0;
    [gParts removeAllObjects];
    gPartIds.Clear();
    [gObjects removeAllObjects];
    gIds.Clear();
}

} // namespace MacOSAccessibility
} // namespace UltraCanvas
