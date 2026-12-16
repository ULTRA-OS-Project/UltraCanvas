// include/CSSLayout/CSSLayout.h
// CSS-compliant layout engine: type model and Element base class.
// Version: 4.16.0 - LayoutComputed keeps the padding and border it was computed
//                   with (TakeBox / BoxMatches): a change of either is a cache miss
// Version: 4.15.0 - Element::measureCache: the last measurements under other
//                   constraints (ForgetMeasurements clears them with `measured`)
// Version: 4.14.0 - Element::widthSetByParent: an Exact width from a parent that
//                   decides the width (a table, for its cells) is the used width
// Version: 4.13.0 - nothing stretches unless the layout asks for it: flex
//                   align-items and grid justify-items / align-items start at
//                   Start, grid items at Auto (their container decides); a
//                   container's stretch keeps a child's set width or height,
//                   a child's own stretch does not (Layout::SetGridJustifyItems)
// Version: 4.12.0 - merged with main's 4.10.0 (LayoutItem::floatSide)
// Version: 4.11.0 - Element::percentHeightBase: a block parent's set height for
//                   percentage min-height / max-height
// Version: 4.10.0 - Dimension::offsetPx: a length plus pixels (calc(50% - 20px))
// Version: 4.10.0 (main) - LayoutItem::floatSide (float: left / right in block layout)
// Version: 4.9.0 - DisplayType::Table (HTML automatic table layout)
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasConfig.h"
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <optional>
#include <variant>

namespace UltraCanvas {
    namespace CSSLayout {

        // ---- Length values (CSS <length> / <percentage> / <flex>) ----

        enum class DimensionUnit { Auto, Pixels, Percent, Fr, MinContent, MaxContent, FitContent,
                                   ViewportWidth, ViewportHeight, Em, Rem };

        struct Dimension {
            DimensionUnit unit = DimensionUnit::Auto;
            float value = 0.f;
            // Pixels added once the value is resolved (CSS calc(50% - 20px)):
            // for px, %, vw / vh, em / rem. A percentage that cannot resolve
            // (no definite parent size) stays unresolved, offset and all.
            float offsetPx = 0.f;

            static Dimension Auto();
            static Dimension Px(float v);
            static Dimension Pct(float v);
            static Dimension Fr(float v);
            static Dimension Vw(float v);   // % of viewport width
            static Dimension Vh(float v);   // % of viewport height
            static Dimension Em(float v);   // multiple of current font size
            static Dimension Rem(float v);  // multiple of root font size
            // A percentage plus (or, negative, minus) pixels.
            static Dimension PctPlus(float pct, float px);

            bool isAuto() const { return unit == DimensionUnit::Auto; }
        };

        struct BoxSize {
            Dimension width;
            Dimension height;
        };

        struct BoxConstraints {
            Dimension minWidth;
            Dimension minHeight;
            Dimension maxWidth;
            Dimension maxHeight;
        };

        struct EdgeSizes {
            Dimension top;
            Dimension right;
            Dimension bottom;
            Dimension left;
        };

        // Resolved-pixel insets (output of resolving EdgeSizes against a parent).
        struct InsetsPx {
            float top = 0, right = 0, bottom = 0, left = 0;
            float horizontal() const { return left + right; }
            float vertical()   const { return top + bottom; }
        };

        struct Gap {
            Dimension row;
            Dimension column;
        };

        // ---- Layout context: viewport, font sizes, DPI, direction ----
        // TODO: real writing-mode (horizontal-tb / vertical-rl / sideways) — only LTR now.
        enum class TextDirection { Ltr, Rtl };

        struct LayoutContext {
            float viewportWidth  = 0.f;   // for vw
            float viewportHeight = 0.f;   // for vh
            float rootFontSizePx = 16.f;  // for rem
            float fontSizePx     = 16.f;  // for em (per-element; refined as we descend)
            float devicePixelRatio = 1.f;
            TextDirection direction = TextDirection::Ltr;

            bool operator==(const LayoutContext& o) const {
                return viewportWidth    == o.viewportWidth
                    && viewportHeight   == o.viewportHeight
                    && rootFontSizePx   == o.rootFontSizePx
                    && fontSizePx       == o.fontSizePx
                    && devicePixelRatio == o.devicePixelRatio
                    && direction        == o.direction;
            }
            bool operator!=(const LayoutContext& o) const { return !(*this == o); }
        };

        // ---- Measure constraints (Flutter-style box constraints) ----

        enum class ConstraintMode {
            Exact,        // must be exactly this (tight)
            AtMost,       // <= available (loose / max-content clamp)
            Unbounded     // intrinsic / infinite available space
        };

        struct AxisConstraint {
            ConstraintMode mode = ConstraintMode::AtMost;
            float available = INFINITY;   // ignored when Unbounded

            bool operator==(const AxisConstraint& o) const {
                if (mode != o.mode) return false;
                if (mode == ConstraintMode::Unbounded) return true;
                return available == o.available;
            }
        };

        struct MeasureConstraints {
            AxisConstraint horizontal;
            AxisConstraint vertical;
            bool operator==(const MeasureConstraints& o) const {
                return horizontal == o.horizontal && vertical == o.vertical;
            }
        };

        // ---- Box / display ----

        // Table: HTML's automatic table layout (CSS 2.1 §17.5.2.2). Cells are the
        // container's children, placed with SetGridRowColSimplified (row/column
        // + spans); columns share one width across every row, sized from the
        // cells' min-/max-content and their explicit px / % widths. Spacing
        // (border-spacing) comes from SetTableSpacing.
        enum class DisplayType    { Block, Flex, Grid, Inline, InlineBlock, NoDisplay, Table };
        enum class BoxSizing      { ContentBox, BorderBox };
        // AbsoluteUI: positioned exactly like Absolute (against the padding-box),
        // but ALSO contributes to the container's measured size during Measure
        // (the container grows to cover left+width / top+height). Opt-in; plain
        // Absolute keeps the standard CSS behavior of not affecting parent size.
        enum class PositionType   { Static, Relative, Absolute, Fixed, AbsoluteUI };
        enum class Overflow       { Visible, Hidden, Scroll, Auto };
        enum class Visibility     { Visible, Hidden };  // Hidden reserves space (unlike NoDisplay)
        // float, honoured by block layout: the child sits at the left / right
        // edge and the blocks after it are narrowed beside it. Not `None`:
        // X11 defines that as a macro.
        enum class FloatSide      { NoFloat, Left, Right };

        // ---- Flex ----

        enum class FlexDirection { Row, RowReverse, Column, ColumnReverse };
        enum class FlexWrap      { NoWrap, Wrap, WrapReverse };

        // ---- Alignment (CSS Box Alignment, shared across flex & grid) ----

        enum class JustifyContent {
            Start, End, Center, SpaceBetween, SpaceAround, SpaceEvenly, Stretch,
            FlexStart, FlexEnd
        };
        enum class AlignContent {
            Start, End, Center, SpaceBetween, SpaceAround, SpaceEvenly, Stretch
        };
        enum class AlignItems {
            Start, End, Center, Stretch, Baseline, FirstBaseline, LastBaseline
        };
        enum class AlignSelf {
            Auto, Start, End, Center, Stretch, Baseline
        };
        enum class JustifyItems { Start, End, Center, Stretch };
        enum class JustifySelf  { Auto, Start, End, Center, Stretch };

        // ---- Grid ----

        enum class GridAutoFlow { Row, Column, RowDense, ColumnDense };

        enum class GridTrackSizeKind { Fixed, Percent, Fr, Auto, MinContent, MaxContent, FitContent, MinMax };
        struct GridTrackSize {
            GridTrackSizeKind kind = GridTrackSizeKind::Auto;
            Dimension value;                // for Fixed/Percent/Fr/FitContent
            Dimension minValue, maxValue;   // for MinMax
        };

        enum class GridLineKind { Auto, Line, Span, Named };
        struct GridLine {
            GridLineKind type = GridLineKind::Auto;
            int index = 0;           // line number or span count
            std::string name;        // for Named  // TODO: named lines lookup not implemented yet
        };

        struct GridTrackList {
            std::vector<GridTrackSize> tracks;
            // TODO: repeat(auto-fill/auto-fit) — caller must pre-expand for now.
        };

        // Auto: the container's justify-items / align-items decide.
        struct GridItem {
            GridLine columnStart, columnEnd;
            GridLine rowStart, rowEnd;
            JustifySelf justifySelf = JustifySelf::Auto;
            AlignSelf   alignSelf   = AlignSelf::Auto;
        };

        // ---- Flex item ----
        struct FlexItem {
            float grow = 0.0f;
            float shrink = 1.0f;
            Dimension basis;        // Auto means use main-axis size
            AlignSelf alignSelf = AlignSelf::Auto;
            int order = 0;
        };

        // ---- Positioning (orthogonal to display) ----
        // For position: relative -> top/left/right/bottom act as a post-layout offset.
        // For position: absolute/fixed -> insets define the box against its containing block.
        struct Position {
            Dimension top;
            Dimension right;
            Dimension bottom;
            Dimension left;
        };

        // ---- Measure result (extrinsic; cached per constraints + layout context) ----
        struct MeasureResult {
            MeasureConstraints key;
            LayoutContext ctxKey;   // measurement also depends on viewport/font/DPI (vw/vh/em/rem)
            bool valid = false;
            float measuredWidth = 0;
            float measuredHeight = 0;
            float baseline = 0;       // first-baseline, for align Baseline
        };

        // ---- Intrinsic sizes (constraint-independent; cached once) ----
        struct IntrinsicSizes {
            bool valid = false;
            float minContentWidth = 0, maxContentWidth = 0;
            float minContentHeight = 0, maxContentHeight = 0;
        };

        struct BoxModel {
            EdgeSizes margin;
            EdgeSizes padding;
            EdgeSizes border;

            BoxSizing boxSizing = BoxSizing::ContentBox;

            Overflow overflowX = Overflow::Visible;
            Overflow overflowY = Overflow::Visible;
        };

        // Stretching is a decision of the layout, never a default, and the
        // most specific statement wins: a child's own align-self /
        // justify-self: stretch stretches it; a container's align-items /
        // justify-items: stretch stretches each child whose size on that axis
        // is automatic, and leaves a child with a set width or height as it
        // is (CSS Flexbox 9.4 step 11, CSS Box Alignment 6.1); otherwise
        // nothing is stretched. Unlike CSS the child's own stretch wins over
        // its own size, because a size here often comes from a constructor
        // that requires one. The CSS initial value of align-items is stretch,
        // so a reader mapping a stylesheet sets it explicitly wherever the
        // sheet leaves it unset (and leaves out an align-self: stretch that
        // CSS would ignore for a sized box).
        struct FlexLayout {
            FlexDirection direction = FlexDirection::Row;
            FlexWrap wrap = FlexWrap::NoWrap;

            JustifyContent justifyContent = JustifyContent::Start;
            AlignItems alignItems = AlignItems::Start;
            AlignContent alignContent = AlignContent::Stretch;

            Gap gap;
        };

        struct GridLayout {
            GridTrackList columns;
            GridTrackList rows;

            Dimension columnGap = Dimension::Px(0.0f);
            Dimension rowGap    = Dimension::Px(0.0f);

            GridAutoFlow autoFlow = GridAutoFlow::Row;

            JustifyItems justifyItems = JustifyItems::Start;   // see FlexLayout
            AlignItems   alignItems   = AlignItems::Start;

            // TODO: grid-template-areas string syntax.
            // TODO: subgrid.
            // TODO: masonry.
        };

        using LayoutItemData = std::variant<
                std::monostate,
                FlexItem,
                GridItem>;

        using LayoutData = std::variant<
                std::monostate,
                FlexLayout,
                GridLayout>;

        struct Layout {
            DisplayType display = DisplayType::Block;
            LayoutData  data;

            // need for Show/Hide to restore correct display
            DisplayType prevDisplay = DisplayType::Block;

            // ---- Flex configuration (initializes data to FlexLayout on first call) ----
            Layout& SetFlex(FlexDirection d = FlexDirection::Row,
                            FlexWrap w = FlexWrap::NoWrap);
            Layout& SetFlexDirection(FlexDirection d);
            Layout& SetFlexRow()    { return SetFlexDirection(FlexDirection::Row); }
            Layout& SetFlexColumn() { return SetFlexDirection(FlexDirection::Column); }
            Layout& SetFlexWrap(FlexWrap w);
            Layout& SetFlexGap(float gap);                       // both axes
            Layout& SetFlexGap(float row, float column);
            Layout& SetFlexJustifyContent(JustifyContent jc);
            Layout& SetFlexAlignItems(AlignItems ai);
            Layout& SetGridAlignItems(AlignItems ai);
            Layout& SetGridJustifyItems(JustifyItems ji);
            Layout& SetFlexAlignContent(AlignContent ac);

            // ---- Grid configuration (initializes data to GridLayout on first call) ----
            Layout& SetGrid();
            Layout& SetGridColumns(std::vector<GridTrackSize> tracks);
            Layout& SetGridRows   (std::vector<GridTrackSize> tracks);
            Layout& SetGridGap(float gap);
            Layout& SetGridGap(float row, float column);
            Layout& SetGridAutoFlow(GridAutoFlow f);

            // ---- Table configuration (display: table; data is a GridLayout
            // whose gaps are the border-spacing, applied between cells AND
            // around the outer ones, as in CSS) ----
            Layout& SetTable();
            Layout& SetTableSpacing(float horizontal, float vertical);
            Layout& SetDisplay(DisplayType dt);
            Layout& Show();
            Layout& Hide();
        };

        struct LayoutItem {
            PositionType positionType = PositionType::Static;
            LayoutItemData data;
            // Populated when position == Relative/Absolute/Fixed.
            // For Relative: left/top/right/bottom act as a post-layout offset.
            // For Absolute/Fixed: insets define the box against the containing block.
            std::optional<Position> position;
            // float: left / right - only a Block parent honours it.
            FloatSide floatSide = FloatSide::NoFloat;

            // ---- Positioning kind / insets ----
            LayoutItem& SetPositionType(PositionType p) { positionType = p; return *this; }
            LayoutItem& SetPositionInsets(const Position& insets) { position = insets; return *this; }
            LayoutItem& SetFloat(FloatSide f) { floatSide = f; return *this; }

            // ---- Flex item properties (initializes data to FlexItem on first call) ----
            LayoutItem& SetFlexGrow(float g);
            LayoutItem& SetFlexShrink(float s);
            LayoutItem& SetFlexBasis(const Dimension& b);
            LayoutItem& SetFlex(float g, float s, const Dimension& b);
            LayoutItem& SetAlignSelf(AlignSelf a);
            LayoutItem& SetFlexOrder(int o);

            // ---- Grid item properties (initializes data to GridItem on first call) ----
            LayoutItem& SetGridColumn(GridLine start, GridLine end);
            LayoutItem& SetGridRow   (GridLine start, GridLine end);
            LayoutItem& SetGridRowColSimplified(int row, int col, int rowSpan = 1, int colSpan = 1);
            LayoutItem& SetJustifySelf(JustifySelf j);
            LayoutItem& SetGridAlignSelf(AlignSelf a);
        };

        // Per-element cache for an algorithm's intermediate state (flex line
        // groupings + flex distribution; grid placements + track sizing).
        // Owned by Element; the concrete type lives in the algorithm's .cpp
        // file. Invalidated by Element::InvalidateLayout / InvalidateSubtree.
        class LayoutComputed {
        public:
            virtual ~LayoutComputed() = default;
            MeasureConstraints key;
            bool valid = false;
            int  recomputeCount = 0;   // bumps every cache miss; useful for tests/profiling

            // The padding and border the state was computed with. They decide
            // the content box as much as the constraints do, so they belong
            // to the key: a container that takes a strip off its own padding
            // between two Arrange calls at the same rectangle (a scrolling
            // container making room for its scrollbar) otherwise got the
            // lines and heights of the wider content back, and laid them out
            // in the narrower one - a wrapping row three lines long in the
            // height of two.
            EdgeSizes paddingKey;
            EdgeSizes borderKey;
            void TakeBox(const BoxModel& box) { paddingKey = box.padding; borderKey = box.border; }
            bool BoxMatches(const BoxModel& box) const {
                return SameEdges(paddingKey, box.padding) && SameEdges(borderKey, box.border);
            }

        private:
            static bool SameLength(const Dimension& a, const Dimension& b) {
                return a.unit == b.unit && a.value == b.value && a.offsetPx == b.offsetPx;
            }
            static bool SameEdges(const EdgeSizes& a, const EdgeSizes& b) {
                return SameLength(a.top, b.top) && SameLength(a.right, b.right) &&
                       SameLength(a.bottom, b.bottom) && SameLength(a.left, b.left);
            }
        };

        class Element {
        public:
            // identity
            std::string id;

            // box model
            BoxModel box;

            // sizing
            BoxSize size;
            std::optional<BoxConstraints> boxConstraints;

            float aspectRatio = 0.0f;
            // TODO: replaced-element intrinsic size (images/video) — supply via subclass.

            // visibility / stacking
            Visibility visibility = Visibility::Visible;
            int zIndex = 0;   // applies when position != Static

            // layout
            Layout layout;
            LayoutItem layoutItem;

            // The content height a percentage min-height / max-height resolves
            // against when no definite height comes down as a constraint: set
            // by a block parent whose own height is given (CSS: such a
            // percentage needs the containing block's height to be specified;
            // otherwise it limits nothing). Empty for children of other
            // layouts, which pass definite heights as constraints.
            std::optional<float> percentHeightBase;

            // Set by a parent that decides this element's width itself - a
            // table, for its cells (the column width). An Exact width
            // constraint from it is then the used width, as an Exact on both
            // axes always is, not a fill hint the element's own width could
            // override: a cell with width="50%" otherwise measured its content
            // at half its column, so the row was too short for a picture
            // sized width:100% inside it and the picture hung out below.
            bool widthSetByParent = false;

            // caches
            MeasureResult  measured;    // extrinsic, keyed by MeasureConstraints
            IntrinsicSizes intrinsic;   // constraint-independent
            // The last few measurements under other constraints, as a ring. A
            // flex or grid parent measures a child several ways (at its
            // max-content, at its line's size, stretched) and again each time
            // it is measured itself; with `measured` alone, nested flex boxes
            // re-measured their whole subtree at every level and layout time
            // doubled with each level of nesting (an HTML page 20 flex boxes
            // deep took a minute). Cleared with `measured` (ForgetMeasurements).
            static constexpr int kMeasureCacheSize = 8;
            std::array<MeasureResult, kMeasureCacheSize> measureCache{};
            int measureCacheNext = 0;
            // Drops `measured` and every cached measurement: the next Measure
            // computes, whatever the constraints.
            void ForgetMeasurements() {
                measured.valid = false;
                for (auto& m : measureCache) m.valid = false;
            }

            // True once Arrange() has run and finalBounds (plus any subclass
            // post-layout setup performed in Arranged()) reflect the current
            // tree. Cleared by InvalidateLayout / InvalidateSubtree
            // The window render loop uses IsLayoutValid() to decide whether
            // a geometry pass is needed.
            bool arrangeValid = false;

            // Algorithm-specific cached state (e.g. flex line groupings, grid
            // track sizes). Lazily built by the relevant layout algorithm;
            // invalidated alongside `measured` / `intrinsic`. Public read access
            // for tests/profiling via ComputedLayout().
            std::unique_ptr<LayoutComputed> layoutComputed;

            // computed result
            Rect2Df finalBounds;

            virtual ~Element() = default;

            // ===== HIERARCHY =====
            // Children are owned via shared_ptr; parent link is non-owning. Always
            // mutate through these helpers — they keep parent links consistent and
            // bubble cache invalidation up the tree.
            void AddChild(std::shared_ptr<Element> kid);
            void RemoveChild(Element* kid);
            void ClearChildren();
            // Stable-sort the children vector in place by an arbitrary comparator.
            // Provided so subclasses can sort (e.g. by z-index) without exposing
            // the private vector. Does NOT invalidate layout (the resolved
            // measure/arrange doesn't depend on sibling order for any current
            // algorithm except Grid's auto-flow, which re-collects per Measure).
            using ChildComparator = std::function<bool(const std::shared_ptr<Element>&,
                                                       const std::shared_ptr<Element>&)>;
            void SortChildren(const ChildComparator& cmp);

            // Set the parent pointer WITHOUT inserting into the parent's
            // children vector. Used by hosts that own a child via their own
            // unique_ptr (e.g. a Container's scrollbars) but still want the
            // child's GetPositionInWindow / InvalidateRect walk to find them.
            // This breaks the parent ↔ children-of-parent invariant — callers
            // must NOT also AddChild() the same element.
            void SetParentNonOwning(Element* p) { parent = p; }

            const std::vector<std::shared_ptr<Element>>& Children() const { return children; }

            Element* Parent() const { return parent; }
            const LayoutComputed* ComputedLayout() const { return layoutComputed.get(); }

            // ===== TWO-PHASE LAYOUT =====
            // Cache wrapper + display-type dispatch (Flex / Grid / Block). Leaf
            // widgets do NOT override this — they override MeasureOwnContent to
            // publish their content-box size; the block path folds it in.
            void Measure(const MeasureConstraints& constraints, const LayoutContext& ctx);

            // Intrinsic content-box size of this element's OWN content (text,
            // image, internal parts). EXCLUDES padding/border and ignores child
            // Elements. `definiteContentWidth` is the resolved content width when
            // known (so wrapping content reports the right height); nullopt asks
            // for the max-content width. Default {0,0}: no own content (pure
            // container / leaf base). The block layout combines this with any
            // child-derived size, then applies size.*, the constraint, and min/max.
            virtual Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                              const LayoutContext& ctx);

            virtual void Arrange(const Rect2Df& finalRect, const LayoutContext& ctx);

            // Whether the most recent Arrange() result is still current (nothing
            // has invalidated layout since). The window render loop gates its
            // geometry pass on this.
            bool IsLayoutValid() const { return arrangeValid; }

            // Leaf elements (text, images) override this to publish constraint-independent
            // min/max-content sizes. Default: zero.
            virtual void ComputeIntrinsicSizes(const LayoutContext& ctx);

            // Drop this element's caches and bubble UP — every ancestor whose own
            // measure may have depended on this element drops its cache too. Use
            // this for the common case (this element's content/style changed).
            virtual void InvalidateLayout();

            // Drop caches across the whole subtree. Use only when something
            // affecting every descendant has changed (LayoutContext, root font
            // size, DPI, viewport).
            void InvalidateSubtree();

            // TODO: container queries hook (ContainerType + name).
            // TODO: anchor positioning hook.
        protected:
            std::vector<std::shared_ptr<Element>> children;
            Element* parent = nullptr;   // non-owning
        };

    } // namespace CSSLayout
} // namespace UltraCanvas
