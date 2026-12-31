// include/UltraCanvasScrollbarPainter.h
// The one scrollbar: its style (ScrollbarStyle), and where it lies, how it
// is drawn and what a point on it means (ScrollbarPainter). Every element
// that scrolls uses it - UltraCanvasScrollbar, the bar that is an element of
// its own, and the elements that paint their whole view themselves (the file
// view, album, text area, rich text edit, spreadsheet, Markdown view,
// calendar, video timeline) - so that a bar looks and answers the same
// wherever it is, and the person's choice of its width reaches all of them.
//
// The shape - how wide, how far from the edge, round or square, always shown
// or only while pointed at - is the theme's (UltraCanvasTheme::shape), read
// each time a bar is laid out: a changed setting reaches bars that exist
// already. A style says otherwise only by stating a number of its own.
//
// An element that paints its own view keeps a PaintedScrollbar per axis:
//
//   // the element's members
//   PaintedScrollbar bar_;
//   // the room its layout leaves free, while the view scrolls
//   const int room = style.scrollbarStyle.Gutter();
//   // drawing, after the content
//   bar_.Layout(style.scrollbarStyle, ScrollbarPainter::Strip(area, style.scrollbarStyle, false),
//               false, viewHeight, contentHeight, offset);
//   bar_.Draw(ctx, style.scrollbarStyle, *this);
//   // a press
//   switch (bar_.Press(event.pointer)) {
//       case ScrollbarPart::Thumb:       CaptureMouse(this); return true;
//       case ScrollbarPart::TrackBefore: ScrollBy(-bar_.Page()); return true;
//       case ScrollbarPart::TrackAfter:  ScrollBy(bar_.Page()); return true;
//       case ScrollbarPart::Outside:     break;
//   }
//   // a move, the release, the pointer leaving
//   if (bar_.IsHeld()) { SetOffset(bar_.OffsetAt(event.pointer)); return true; }
//   if (bar_.PointAt(event.pointer)) RequestRedraw();
//   if (bar_.Release()) { ReleaseMouse(); return true; }
//   if (bar_.PointerLeft()) RequestRedraw();
//
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTimer.h"

#include <optional>
#include <string>

namespace UltraCanvas {

    class UltraCanvasUIElement;

// ===== THE STYLE =====
    struct ScrollbarStyle {
        // ---- the shape ----
        // The theme's while nothing is stated. A bar with a trackSize of its
        // own is that wide with a thumb as wide as its track, whatever the
        // theme says; layouts ask Gutter() for the room, never this number.
        int trackSize = 0;             // 0: the theme's thumb and its distance to the edge
        int thumbMinSize = 0;          // 0: the theme's shortest thumb
        int thumbCornerRadius = -1;    // -1: the theme's ends (round or square)
        int trackCornerRadius = -1;    // -1: as the thumb's
        int arrowButtonSize = 0;       // 0: no arrow buttons

        // ---- the colours ----
        // Those of the theme in force when the style is made (the constructor)
        Color trackColor;
        Color trackHoverColor;
        Color trackBorderColor;
        Color thumbColor;
        Color thumbHoverColor;         // the pointer is on the bar
        Color thumbPressedColor;       // the thumb is held
        Color thumbBorderColor;
        Color arrowColor;
        Color arrowHoverColor;
        Color arrowPressedColor;
        Color arrowBackgroundColor;
        Color arrowBackgroundHoverColor;
        bool showTrackBorder = false;
        bool showThumbBorder = false;

        // Custom handle (thumb) image. When thumbImagePath is non-empty the thumb is
        // drawn from this image (PNG or SVG) instead of the solid rounded rectangle.
        // The image is never stretched: it is scaled preserving its aspect ratio to
        // fit the thumb rect and centered within it, so the grip keeps its shape on
        // bars of any width and thumbs of any length. Leave empty for the default
        // solid thumb. SVG handles scale crisply.
        std::string thumbImagePath;
        // Optional orientation-specific handle image used for horizontal scrollbars.
        // When set it overrides thumbImagePath for horizontal bars, so a single style
        // can carry a vertical grip (thumbImagePath) and a matching horizontal grip
        // here. If left empty, horizontal bars fall back to thumbImagePath.
        std::string thumbImagePathHorizontal;

        // ---- the behaviour ----
        bool autoHide = false;      // no bar at all while there is nothing to scroll
        int scrollSpeed = 20;       // Pixels per scroll step (one "line")
        int wheelScrollLines = 3;   // Line steps per wheel notch (Windows-like default)
        int pageScrollRatio = 90;   // Percentage of viewport for page scroll
        // Smooth scrolling: wheel, arrow-button and track-page scrolls animate
        // towards their target instead of jumping. Thumb dragging and
        // programmatic SetScrollPosition() stay immediate. Both follow the
        // app-wide defaults (UltraCanvasSmoothScroll.h) so one switch governs
        // the scrollbar-backed elements and the self-rendered views alike; a
        // style can still override either for a single bar.
        bool smoothScrolling = IsSmoothScrollingEnabled();
        int smoothScrollDuration = GetSmoothScrollDuration();  // milliseconds

        ScrollbarStyle();

        // The shape this bar has now: the theme's, with what the style states.
        ThemeScrollbar Shape() const;
        // The room a bar takes beside the content: what a layout leaves free.
        int Gutter() const;
        // This style with a shape stated in full, whatever the theme in force
        // says - for a preview of a setting that is not in force yet.
        ScrollbarStyle WithShape(const ThemeScrollbar& stated) const;

        // The theme's colours over a base's own shape and behaviour: the ink
        // at 12 % for the track, the muted ink at 78 % for the thumb, the ink
        // at 67 % and 86 % while it is pointed at and held - so a dark thumb
        // on a light page and a light one on a dark page, 3:1 and more on the
        // track in every look; "scrollbar.track" and "scrollbar.thumb" where
        // a theme names them. The arrows of a Classic bar in the inks.
        static ScrollbarStyle FromTheme(const UltraCanvasTheme& theme, const ScrollbarStyle& base);
        static ScrollbarStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ScrollbarStyle()); }
        static ScrollbarStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // ---- the presets ----
        // One bar, the theme's, under the four names the code already uses;
        // they differ only in what a bar with nothing to scroll does.
        static ScrollbarStyle Default() { return ScrollbarStyle(); }
        static ScrollbarStyle Modern() { ScrollbarStyle s; s.autoHide = true; return s; }
        static ScrollbarStyle Minimal() { ScrollbarStyle s; s.autoHide = true; return s; }
        static ScrollbarStyle DropDown() { return ScrollbarStyle(); }
        // The bar with arrow buttons: 16 px, square, outlined - a shape of its
        // own that no setting changes.
        static ScrollbarStyle Classic();

    private:
        std::optional<ThemeScrollbar> ownShape;   // WithShape
    };

// ===== APPLICATION-WIDE DEFAULT SCROLLBAR STYLE =====
// An application may set a single default scrollbar style that every element
// owning a scrollbar (containers, tree/list views, menus, dropdowns, ...) adopts
// for a consistent app-wide look. Element style structs initialise their
// scrollbarStyle from GetDefaultScrollbarStyleOr(<their own default>), so the
// default is only applied to elements and never to standalone UltraCanvasScrollbar
// instances created with an explicit style (e.g. the scrollbar showcase page).
// Every bar has the theme's shape without one, so an application needs this
// only for a bar that is meant to differ from every other application's.
    void SetDefaultScrollbarStyle(const ScrollbarStyle& style);
    void ClearDefaultScrollbarStyle();
    bool HasDefaultScrollbarStyle();
    // Returns the app-wide default style if one has been set, otherwise fallback.
    ScrollbarStyle GetDefaultScrollbarStyleOr(const ScrollbarStyle& fallback);

// ===== THE PAINTER =====

    // What a point on a bar's strip means: the thumb is taken hold of, the
    // track before or after it turns a page.
    enum class ScrollbarPart { Outside, Thumb, TrackBefore, TrackAfter };

    // How strong the thumb is.
    enum class ScrollbarLook { Rest, PointedAt, Held };

    // Where a bar lies: the strip its element leaves free for it, the track
    // and the thumb in it, and what is needed to turn a place on it into an
    // offset. In the element's own coordinates.
    struct ScrollbarGeometry {
        bool active = false;          // there is something to scroll
        bool horizontal = false;
        Rect2Dd strip;                // the whole width: where the pointer counts
        Rect2Dd track;
        Rect2Dd thumb;
        double travel = 0.0;          // how far the thumb can move
        double offset = 0.0;          // where the view is
        double maxOffset = 0.0;       // the offset at the thumb's end
        double page = 0.0;            // what a click on the track scrolls
    };

    struct ScrollbarPainter {
        // The strip of one bar along `area`'s right (or bottom) edge, as wide
        // as the style's gutter; it stops short of the other bar's strip when
        // the view has both, and the corner between them stays empty.
        static Rect2Dd Strip(const Rect2Dd& area, const ScrollbarStyle& style, bool horizontal, bool bothBars = false);

        // The bar of a view showing `view` of `content`, scrolled by `offset`
        // (pixels, rows, seconds: any unit). Not active when all of it shows.
        static ScrollbarGeometry Layout(const ScrollbarStyle& style, const Rect2Dd& strip, bool horizontal,
                                        double view, double content, double offset);

        // Draws the track and the thumb, on whole device pixels across the
        // bar, so its long edges are sharp at 125 % and 175 % too.
        static void Draw(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style, ScrollbarLook look);
        static void DrawTrack(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style, ScrollbarLook look);
        static void DrawThumb(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style, ScrollbarLook look);

        static ScrollbarPart PartAt(const ScrollbarGeometry& bar, const Point2Dd& point);
        // The offset that puts the thumb's start at `lead` along the bar.
        static double OffsetForThumb(const ScrollbarGeometry& bar, double lead);
    };

    // Whether a bar is to be seen, for the setting that shows bars only while
    // they are needed (ThemeScrollbar::alwaysShown false): while the pointer
    // is over the view, while the thumb is held, and for a second after the
    // view moved. Ask it once per drawing; it asks for a drawing of its own
    // when the second is over.
    class ScrollbarPresence {
    public:
        ScrollbarPresence() = default;
        ~ScrollbarPresence();
        ScrollbarPresence(const ScrollbarPresence&) = delete;
        ScrollbarPresence& operator=(const ScrollbarPresence&) = delete;

        // `view` is what the pointer has to be over; `redraw` what is drawn
        // again when the bar is to go (the bar itself where it is an element).
        bool Shown(const ScrollbarStyle& style, const UltraCanvasUIElement& view, UltraCanvasUIElement& redraw,
                   double offset, bool held);

    private:
        double lastOffset = 0.0;
        bool offsetKnown = false;
        bool moved = false;           // the second after a move is running
        TimerId timer = InvalidTimerId;
    };

    // One bar of an element that paints its whole view itself: the geometry
    // it was last laid out with, and what the pointer is doing with it. The
    // element keeps the offset and the scrolling.
    class PaintedScrollbar {
    public:
        // Before drawing, and before asking anything about a pointer when the
        // view may have changed since.
        const ScrollbarGeometry& Layout(const ScrollbarStyle& style, const Rect2Dd& strip, bool horizontal,
                                        double view, double content, double offset);
        void Hide();                                 // nothing to scroll this way
        const ScrollbarGeometry& Geometry() const { return bar; }
        bool IsActive() const { return bar.active; }

        // Nothing while the setting hides it (ScrollbarPresence).
        void Draw(IRenderContext* ctx, const ScrollbarStyle& style, UltraCanvasUIElement& view);
        // Whether the last Draw drew it: marks an element puts on the track
        // (the text area's search results) show with it.
        bool IsDrawn() const { return drawn; }

        // Thumb: held from now on, the element captures the mouse. Track: the
        // element scrolls by Page(), back or on. Outside: not the bar's.
        ScrollbarPart Press(const Point2Dd& point);
        bool IsHeld() const { return held; }
        double Page() const { return bar.page; }
        double OffsetAt(const Point2Dd& point) const;  // while held
        bool Contains(const Point2Dd& point) const { return ScrollbarPainter::PartAt(bar, point) != ScrollbarPart::Outside; }

        // Each true when the bar looks different now, or was held.
        bool PointAt(const Point2Dd& point);
        bool PointerLeft();
        bool Release();

    private:
        double Along(const Point2Dd& point) const { return bar.horizontal ? point.x : point.y; }

        ScrollbarGeometry bar;
        ScrollbarPresence presence;
        bool held = false;
        bool pointedAt = false;
        bool drawn = false;
        double grab = 0.0;            // from the thumb's start to the pointer that holds it
    };

} // namespace UltraCanvas
