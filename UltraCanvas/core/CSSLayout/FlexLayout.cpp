// core/CSSLayout/FlexLayout.cpp
// CSS Flexbox layout: https://www.w3.org/TR/css-flexbox-1/#layout-algorithm
// Implemented: row/column/reverse, wrap, grow, shrink, basis, gap,
// justify-content, align-items, align-self, align-content (no Baseline).
// Version: 1.7.0 - a line's free space is shared out from the items' flex base
//                 sizes (CSS Flexbox 9.7), not from their hypothetical sizes: two
//                 buttons with flex: 1 1 0 are half the line each, and one whose
//                 minimum is more keeps it; a round freezes only the items held
//                 by the kind of limit the line came out wrong for
// Version: 1.6.5 - the cached lines and sizes belong to the padding and border they
//                 were computed with: a scrolling container that keeps a strip
//                 free for its scrollbar arranges at the same rectangle with a
//                 wider padding, and a wrapping row in it was laid out in three
//                 lines at the height of the two the wider content had
// Version: 1.6.4 - an item's cross margins come off the cross extent it is measured at:
//                 a wrapping label with side margins in a column was measured at the
//                 column's full width, reported one line, and was then arranged
//                 its margins narrower, where it needed two (the Group Box page in
//                 German)
// Version: 1.6.3 - a row narrower than an AtMost main extent grows toward it by
//                 the content of the items that grow from a set basis (flex: 1 1 0),
//                 so a wrapping text among them is not measured zero wide
// Version: 1.6.2 - a line wider than an AtMost main extent is shrunk to it when
//                 measured, as it is when arranged (a row of a column came out
//                 a wrapped line too short) - no item below its min-content
//                 width, so a row of counters still overflows whole
// Version: 1.6.1 - a wrapping row breaks its lines at an AtMost main extent
//                 too, so a column measuring it gets every line's height.
// Version: 1.6.0 - widthSetByParent: an Exact width is the container's used width
//                 (a table cell measured for its row's height)
// Version: 1.5.0 - an item stretches only when the container or the item asks
//                 for it (align-items now starts at Start); the container's
//                 stretch leaves a set width in a column, or height in a row,
//                 as it is (CSS Flexbox 9.4 step 11), the item's own
//                 align-self: stretch does not
// Version: 1.4.0 - merged with main's 1.3.7 (a stretched item is clamped by its min /
//                 max cross size)
// Version: 1.3.9 - a flex container's own min / max-height percentages use
//                 percentHeightBase too
// Version: 1.3.8 - a percentage height resolves against a block parent's set height
//                 (percentHeightBase) when no definite height comes down
// Version: 1.3.7 - an item's own main size (width / height) is its content box when
//                 it is box-sizing: content-box: the flex base size adds its
//                 padding and border, as the block path already did.
// Version: 1.3.7 (main) - a stretched item is clamped by its min / max cross size
//                 (a max-width block in a wider stretch column keeps its width)
// Version: 1.3.6 - align-items / align-self are SAFE: an item that does not fit
//                 its line aligns to the line's start instead of being placed at
//                 a negative offset, so the leading part of oversized content
//                 (which a clipping/scrolling container can never reach) stays
//                 visible and the overflow falls where the scrollbar reaches it.
// Version: 1.3.5 - position:fixed children go through ArrangeFixedChild so their
//                 finalBounds stay parent-relative (no double ancestor offset).
// Version: 1.3.4 - NoWrap lines are clamped to the container's definite cross
//                 extent in ArrangeFlex, so a child whose max-content cross
//                 exceeds the container (e.g. a long unwrapped label in a
//                 stretch column) overflows/wraps inside the item instead of
//                 stretching the item — and its container — past the available
//                 cross size.
// Version: 1.3.3 - A fully-constrained (both-axes Exact) container now derives
//                 its content extent from the constraint rather than its own
//                 explicit size, so a grown/stretched flex container lays out
//                 its children against its USED size, not its flex-basis.
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "CSSLayout/CSSLayout.h"
#include "CSSLayout/LayoutUtils.h"
#include "LayoutAlgorithms.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace UltraCanvas {
    namespace CSSLayout {

        namespace {

            // ---- Axis abstraction ----------------------------------------------

            struct Axis {
                bool isRow;            // main axis is horizontal
                bool mainReverse;
                bool wrapReverse;

                float mainOf  (float w, float h) const { return isRow ? w : h; }
                float crossOf (float w, float h) const { return isRow ? h : w; }

                MeasureConstraints constraints(ConstraintMode mainMode, float mainAvail,
                                               ConstraintMode crossMode, float crossAvail) const {
                    AxisConstraint m{mainMode,  mainAvail};
                    AxisConstraint x{crossMode, crossAvail};
                    return isRow ? MeasureConstraints{m, x}
                                 : MeasureConstraints{x, m};
                }
            };

            Axis axisOf(const FlexLayout& fl) {
                Axis a{};
                a.isRow       = (fl.direction == FlexDirection::Row ||
                                 fl.direction == FlexDirection::RowReverse);
                a.mainReverse = (fl.direction == FlexDirection::RowReverse ||
                                 fl.direction == FlexDirection::ColumnReverse);
                a.wrapReverse = (fl.wrap == FlexWrap::WrapReverse);
                return a;
            }

            // ---- Per-item bookkeeping ------------------------------------------

            struct Item {
                Element* el = nullptr;
                FlexItem fi;
                float baseSize = 0;     // flex base size in main axis (border-box)
                float hypoMain = 0;     // base clamped by min/max
                float minMain  = 0;
                float maxMain  = INFINITY;
                float mainSize = 0;     // resolved main extent (border-box)
                float crossSize = 0;    // resolved cross extent (border-box)
                float mainPos = 0;
                float crossPos = 0;
                float marginMainStart = 0, marginMainEnd = 0;
                float marginCrossStart = 0, marginCrossEnd = 0;
                bool  frozen = false;
            };

            FlexItem itemPropsOf(const Element& e) {
                if (std::holds_alternative<FlexItem>(e.layoutItem.data))
                    return std::get<FlexItem>(e.layoutItem.data);
                return FlexItem{};
            }

            // Resolve the four-edge margin of an item, in main/cross terms.
            void resolveItemMargins(Item& it, const Axis& axis,
                                    float containerInline,
                                    const LayoutContext& ctx) {
                auto m = resolveEdgeSizes(it.el->box.margin, containerInline, ctx);
                if (axis.isRow) {
                    it.marginMainStart  = m.left;
                    it.marginMainEnd    = m.right;
                    it.marginCrossStart = m.top;
                    it.marginCrossEnd   = m.bottom;
                } else {
                    it.marginMainStart  = m.top;
                    it.marginMainEnd    = m.bottom;
                    it.marginCrossStart = m.left;
                    it.marginCrossEnd   = m.right;
                }
            }

            // Compute the flex base size in the main axis (border-box).
            //   FlexItem::basis: Auto → use the item's preferred main size
            //                    Px   → that value
            //                    Pct  → % of container's main content extent
            // Returns the border-box main extent.
            float computeBaseSize(Element& el, const FlexItem& fi, const Axis& axis,
                                  std::optional<float> mainContent,
                                  std::optional<float> crossContent,
                                  const LayoutContext& ctx) {
                auto basis = resolveDimension(fi.basis, mainContent, ctx);
                if (basis.has_value()) return *basis;

                // basis: auto → use the item's own size in main axis, if definite;
                // else fall through to intrinsic / max-content measurement.
                const Dimension& mainSizeDim = axis.isRow ? el.size.width : el.size.height;
                auto own = resolveDimension(mainSizeDim, mainContent, ctx);
                if (own.has_value()) {
                    if (el.box.boxSizing == BoxSizing::BorderBox) return *own;
                    // content-box: the base size is the border box around it.
                    const float inlineRef = (axis.isRow ? mainContent : crossContent).value_or(0.f);
                    const auto pad = resolveEdgeSizes(el.box.padding, inlineRef, ctx);
                    const auto bor = resolveEdgeSizes(el.box.border, inlineRef, ctx);
                    return axis.isRow
                        ? resolveBorderBoxSize(*own, el.box.boxSizing, pad.horizontal(), bor.horizontal())
                        : resolveBorderBoxSize(*own, el.box.boxSizing, pad.vertical(), bor.vertical());
                }

                // Prefer a published intrinsic.maxContent* (border-box units).
                // Widgets like UltraCanvasLabel publish this via ComputeIntrinsicSizes;
                // for those, we skip the otherwise-redundant Measure(Unbounded) pass.
                //
                // Row only. An intrinsic max-content *height* is the height the
                // content takes with unbounded width - one line, for text - and
                // in a column that is the main axis, so taking it here gave every
                // wrapped label a one-line base height and clipped the rest of
                // its text away. A column item's main size has to be measured
                // against the cross size it will actually get, which is what the
                // Measure pass below does (the block path resolves the content
                // width first, then asks the widget for its height at that
                // width). Widgets whose height does not depend on their width
                // pay one measure for it.
                if (el.intrinsic.valid && axis.isRow &&
                    el.intrinsic.maxContentWidth > 0) {
                    return el.intrinsic.maxContentWidth;
                }

                // Fallback: Measure with Unbounded main, cross from container.
                MeasureConstraints mc = axis.constraints(
                    ConstraintMode::Unbounded, INFINITY,
                    crossContent.has_value() ? ConstraintMode::AtMost : ConstraintMode::Unbounded,
                    crossContent.value_or(INFINITY));
                el.Measure(mc, ctx);
                return axis.isRow ? el.measured.measuredWidth
                                  : el.measured.measuredHeight;
            }

            float resolveMinMax(const Dimension& d,
                                std::optional<float> ref,
                                const LayoutContext& ctx,
                                float fallback) {
                auto r = resolveDimension(d, ref, ctx);
                return r.value_or(fallback);
            }

            // ---- Step 5: resolve flexible lengths ------------------------------

            // CSS Flexbox 9.7. The line's free space is shared out from the
            // items' flex BASE sizes; an item's minimum or maximum only decides
            // where it stops. Two buttons with flex: 1 1 0 are therefore half
            // the line each, whatever their words - and one whose word needs
            // more than half keeps that (its minimum) while the other takes
            // the rest. Shared out on top of the hypothetical sizes, as it was,
            // every item got its own minimum plus an equal part: "Auto" came
            // out narrower than "Equalize".
            void resolveFlexibleLengths(std::vector<Item*>& line,
                                        float availableMain,
                                        float mainGap) {
                if (line.empty()) return;

                // Free space = inner main size − Σ(outer sizes) − Σ gaps, where
                // "outer" includes each item's main-axis margins. Margins must be
                // deducted here so grow items don't absorb the margin slack of
                // their (frozen) siblings and overflow the container.
                float marginMain = 0.f;
                for (auto* it : line) marginMain += it->marginMainStart + it->marginMainEnd;

                float used = mainGap * (float)(line.size() - 1) + marginMain;
                float sumHypo = 0.f;
                for (auto* it : line) sumHypo += it->hypoMain;

                // Step 1: grow when the hypothetical sizes leave room, shrink otherwise.
                bool growing = (sumHypo + used) < availableMain;

                // Step 2: what cannot flex takes its hypothetical size - no
                // factor, or a base size already past where flexing could
                // take it (above its maximum when growing, below its minimum
                // when shrinking). Everything else starts at its base size.
                for (auto* it : line) {
                    const float factor = growing ? it->fi.grow : it->fi.shrink;
                    it->frozen = factor <= 0.f ||
                                 (growing ? it->baseSize > it->hypoMain : it->baseSize < it->hypoMain);
                    it->mainSize = it->frozen ? it->hypoMain : it->baseSize;
                }

                // Step 4: share the free space among the unfrozen, clamp, and
                // freeze the ones the clamp caught - only those the line as a
                // whole came out wrong for: the ones held up by a minimum when
                // the line is now too long, the ones held down by a maximum
                // when it is too short. The others are sized again in the next
                // round, from their base sizes and what is then left. Every
                // round freezes at least one item.
                std::vector<int> violation(line.size(), 0);   // +1 raised to a minimum, -1 cut to a maximum
                for (size_t round = 0; round <= line.size(); ++round) {
                    float taken = 0.f;         // frozen: their size; unfrozen: their base size
                    float totalFactor = 0.f;
                    for (auto* it : line) {
                        if (it->frozen) { taken += it->mainSize; continue; }
                        taken += it->baseSize;
                        totalFactor += growing ? it->fi.grow
                                               : it->fi.shrink * std::max(1.f, it->baseSize);
                    }
                    if (totalFactor <= 0.f) break;   // nothing left to flex

                    float free = availableMain - used - taken;
                    free = growing ? std::max(0.f, free) : std::min(0.f, free);

                    float totalViolation = 0.f;
                    for (size_t i = 0; i < line.size(); ++i) {
                        Item* it = line[i];
                        violation[i] = 0;
                        if (it->frozen) continue;
                        float factor = growing
                            ? it->fi.grow
                            : it->fi.shrink * std::max(1.f, it->baseSize);
                        float target = it->baseSize + free * (factor / totalFactor);
                        // A minimum above the maximum wins, as in CSS.
                        float clamped = std::max(std::min(target, it->maxMain), it->minMain);
                        if (clamped > target + 0.0005f)      violation[i] = 1;
                        else if (clamped < target - 0.0005f) violation[i] = -1;
                        totalViolation += clamped - target;
                        it->mainSize = clamped;
                    }

                    bool anyLeft = false;
                    for (size_t i = 0; i < line.size(); ++i) {
                        Item* it = line[i];
                        if (it->frozen) continue;
                        if (std::fabs(totalViolation) < 0.001f ||
                            (totalViolation > 0.f ? violation[i] > 0 : violation[i] < 0)) {
                            it->frozen = true;
                        } else {
                            anyLeft = true;
                        }
                    }
                    if (!anyLeft) break;
                }
            }

            // ---- Cross-axis position from align-items / align-self -------------

            // Alignment is SAFE (CSS Box Alignment "safe" fallback): an item
            // that does not fit its line aligns to the START of it instead of
            // to the centre or the end. Unsafe centring would give the item a
            // negative offset, and everything placed before a container's
            // content origin is unreachable — containers clip to the content box
            // and scrolling starts there, so that part of the item can never be
            // brought into view (a tall formula centred in a scrolling pane lost
            // its top half, with the scrollbar already at the top). Overflow now
            // goes to the end of the line, where the scrollbar reaches it.
            // The main axis is already safe: ArrangeFlex clamps its free space
            // to zero before distributing it per justify-content.
            float alignCross(float lineCrossSize, float itemCrossSize,
                             AlignSelf as) {
                const float free = std::max(0.f, lineCrossSize - itemCrossSize);
                switch (as) {
                    case AlignSelf::End:    return free;
                    case AlignSelf::Center: return free * 0.5f;
                    case AlignSelf::Start:
                    case AlignSelf::Stretch:
                    case AlignSelf::Baseline:  // TODO baseline alignment
                    case AlignSelf::Auto:
                    default: return 0.f;
                }
            }

            AlignSelf effectiveAlignSelf(const FlexItem& fi, AlignItems containerAI) {
                if (fi.alignSelf != AlignSelf::Auto) return fi.alignSelf;
                switch (containerAI) {
                    case AlignItems::End:      return AlignSelf::End;
                    case AlignItems::Center:   return AlignSelf::Center;
                    case AlignItems::Baseline: return AlignSelf::Baseline;
                    case AlignItems::Stretch:  return AlignSelf::Stretch;
                    case AlignItems::Start:
                    case AlignItems::FirstBaseline:
                    case AlignItems::LastBaseline:
                    default: return AlignSelf::Start;
                }
            }

            // ---- Main-axis distribution per justify-content --------------------

            struct MainLayout {
                float leadingSpace;
                float between;
            };

            MainLayout distributeMain(JustifyContent jc, float free, int n) {
                MainLayout r{0.f, 0.f};
                if (n <= 0) return r;
                switch (jc) {
                    case JustifyContent::End:
                    case JustifyContent::FlexEnd:
                        r.leadingSpace = free;
                        break;
                    case JustifyContent::Center:
                        r.leadingSpace = free * 0.5f;
                        break;
                    case JustifyContent::SpaceBetween:
                        if (n > 1) r.between = free / (float)(n - 1);
                        else       r.leadingSpace = free * 0.5f;
                        break;
                    case JustifyContent::SpaceAround: {
                        float slot = free / (float)n;
                        r.leadingSpace = slot * 0.5f;
                        r.between = slot;
                        break;
                    }
                    case JustifyContent::SpaceEvenly: {
                        float slot = free / (float)(n + 1);
                        r.leadingSpace = slot;
                        r.between = slot;
                        break;
                    }
                    case JustifyContent::Stretch:
                    case JustifyContent::Start:
                    case JustifyContent::FlexStart:
                    default:
                        break;
                }
                return r;
            }

            // ---- Cross-axis distribution of lines per align-content ------------

            MainLayout distributeCross(AlignContent ac, float free, int n) {
                MainLayout r{0.f, 0.f};
                if (n <= 0) return r;
                switch (ac) {
                    case AlignContent::End:    r.leadingSpace = free; break;
                    case AlignContent::Center: r.leadingSpace = free * 0.5f; break;
                    case AlignContent::SpaceBetween:
                        if (n > 1) r.between = free / (float)(n - 1);
                        else       r.leadingSpace = free * 0.5f;
                        break;
                    case AlignContent::SpaceAround: {
                        float slot = free / (float)n;
                        r.leadingSpace = slot * 0.5f;
                        r.between = slot;
                        break;
                    }
                    case AlignContent::SpaceEvenly: {
                        float slot = free / (float)(n + 1);
                        r.leadingSpace = slot;
                        r.between = slot;
                        break;
                    }
                    case AlignContent::Stretch:
                    case AlignContent::Start:
                    default: break;
                }
                return r;
            }

            // ---- Shared core: build per-item state and per-line groupings ------

            struct Line {
                std::vector<Item*> items;
                float crossSize = 0;       // max item cross size (pre-stretch)
                float crossPos  = 0;       // position along cross axis
                float lineCrossSize = 0;   // final cross size assigned to the line
            };

            struct FlexState {
                FlexLayout fl;
                Axis axis;
                std::vector<Item>      items;   // owns
                std::vector<Line>      lines;
                float availableMain  = 0;      // content-area main extent
                float availableCross = 0;
                bool  mainKnown  = false;
                bool  crossKnown = false;
                float mainGap   = 0;
                float crossGap  = 0;
                float padMain = 0, padCross = 0;
                float bordMain = 0, bordCross = 0;
            };

            // Lay out (measure + group + flex + cross size). Common to MeasureFlex / ArrangeFlex.
            FlexState computeFlex(Element& e,
                                  const MeasureConstraints& c,
                                  const LayoutContext& ctx) {
                FlexState s;
                s.fl   = std::get<FlexLayout>(e.layout.data);
                s.axis = axisOf(s.fl);

                // Padding / border on the container.
                std::optional<float> parentInline =
                    (c.horizontal.mode == ConstraintMode::Unbounded)
                        ? std::nullopt
                        : std::optional<float>{c.horizontal.available};
                auto padIns  = resolveEdgeSizes(e.box.padding, parentInline.value_or(0.f), ctx);
                auto bordIns = resolveEdgeSizes(e.box.border,  parentInline.value_or(0.f), ctx);

                if (s.axis.isRow) {
                    s.padMain   = padIns.horizontal();  s.padCross  = padIns.vertical();
                    s.bordMain  = bordIns.horizontal(); s.bordCross = bordIns.vertical();
                } else {
                    s.padMain   = padIns.vertical();    s.padCross  = padIns.horizontal();
                    s.bordMain  = bordIns.vertical();   s.bordCross = bordIns.horizontal();
                }

                // Container main/cross content extents from constraints (Exact only).
                auto inlineAvail = parentInline;
                auto blockAvail  = (c.vertical.mode == ConstraintMode::Unbounded)
                                    ? std::nullopt
                                    : std::optional<float>{c.vertical.available};
                std::optional<float> mainOuter = s.axis.isRow ? inlineAvail : blockAvail;
                std::optional<float> crossOuter= s.axis.isRow ? blockAvail  : inlineAvail;

                // Honor an explicit size on the container if set (overrides AtMost).
                const Dimension& mainDim  = s.axis.isRow ? e.size.width  : e.size.height;
                const Dimension& crossDim = s.axis.isRow ? e.size.height : e.size.width;
                // A percentage height also resolves against a block parent's
                // set height (percentHeightBase) when none comes down.
                const std::optional<float> heightBase = blockAvail ? blockAvail : e.percentHeightBase;
                auto ownMain  = resolveDimension(mainDim,  s.axis.isRow ? mainOuter : heightBase, ctx);
                auto ownCross = resolveDimension(crossDim, s.axis.isRow ? heightBase : crossOuter, ctx);

                // When the parent fixes BOTH axes the constraint IS the element's
                // used size and overrides any explicit `size`: this happens at
                // every Arrange call, a flex item's stretch re-measure, a grid
                // item's final measure, and the root viewport measure. Per CSS,
                // flex-grow / stretch can make the used size exceed the specified
                // size, and descendants must lay out against the used size. A
                // single-axis Exact is only a fill hint, so there the explicit
                // size still wins (handled by the fallback branches below).
                const bool authoritative =
                    c.horizontal.mode == ConstraintMode::Exact &&
                    c.vertical.mode   == ConstraintMode::Exact;
                // The width alone is the used one when the parent decides it
                // (a table's cell: its column width) - the main extent of a
                // row, the cross extent of a column.
                const bool usedWidth = authoritative ||
                    (e.widthSetByParent && c.horizontal.mode == ConstraintMode::Exact);
                const bool usedMain  = s.axis.isRow ? usedWidth : authoritative;
                const bool usedCross = s.axis.isRow ? authoritative : usedWidth;

                // Treat the main extent as "known" when constraints are Exact OR an
                // explicit size resolves; AtMost is also acceptable as an upper bound
                // for wrapping decisions.
                if (usedMain && mainOuter.has_value()) {
                    s.availableMain = std::max(0.f, *mainOuter - s.padMain - s.bordMain);
                    s.mainKnown = true;
                } else if (ownMain.has_value()) {
                    s.availableMain = std::max(0.f, *ownMain
                        - (e.box.boxSizing == BoxSizing::BorderBox ? s.padMain + s.bordMain : 0.f));
                    s.mainKnown = true;
                } else if (c.horizontal.mode == ConstraintMode::Exact && s.axis.isRow) {
                    s.availableMain = std::max(0.f, c.horizontal.available - s.padMain - s.bordMain);
                    s.mainKnown = true;
                } else if (c.vertical.mode == ConstraintMode::Exact && !s.axis.isRow) {
                    s.availableMain = std::max(0.f, c.vertical.available - s.padMain - s.bordMain);
                    s.mainKnown = true;
                } else if (mainOuter.has_value()) {
                    s.availableMain = std::max(0.f, *mainOuter - s.padMain - s.bordMain);
                    s.mainKnown = false;  // AtMost - used as wrap budget but not for flex
                } else {
                    s.availableMain = INFINITY;
                    s.mainKnown = false;
                }

                if (usedCross && crossOuter.has_value()) {
                    s.availableCross = std::max(0.f, *crossOuter - s.padCross - s.bordCross);
                    s.crossKnown = true;
                } else if (ownCross.has_value()) {
                    s.availableCross = std::max(0.f, *ownCross
                        - (e.box.boxSizing == BoxSizing::BorderBox ? s.padCross + s.bordCross : 0.f));
                    s.crossKnown = true;
                } else if (crossOuter.has_value()) {
                    s.availableCross = std::max(0.f, *crossOuter - s.padCross - s.bordCross);
                    s.crossKnown = (s.axis.isRow ? c.vertical.mode    : c.horizontal.mode)
                                    == ConstraintMode::Exact;
                } else {
                    s.availableCross = INFINITY;
                    s.crossKnown = false;
                }

                // Resolve gaps. Per CSS: gap percentages resolve against the relevant
                // axis content extent.
                std::optional<float> mainBasis  = s.mainKnown  ? std::optional<float>{s.availableMain}  : std::nullopt;
                std::optional<float> crossBasis = s.crossKnown ? std::optional<float>{s.availableCross} : std::nullopt;
                // A finite cross bound to *measure* children against, even when it
                // arrived as AtMost (crossKnown is false then). Mirrors MeasureBlock's
                // height-for-width: a column item's height base must be measured at the
                // width it will actually get, or a wrapping label reports its unwrapped
                // one-line height and clips. availableCross is INFINITY only in the
                // truly-unbounded branch, so isfinite cleanly means "have a bound".
                // Kept separate from crossBasis so gap-% / %-basis stay unchanged.
                std::optional<float> crossMeasureBound =
                    std::isfinite(s.availableCross) ? std::optional<float>{s.availableCross}
                                                    : std::nullopt;
                std::optional<float> rowBasis   = s.axis.isRow ? crossBasis : mainBasis;
                std::optional<float> colBasis   = s.axis.isRow ? mainBasis  : crossBasis;
                float rowGap = resolveDimension(s.fl.gap.row,    rowBasis, ctx).value_or(0.f);
                float colGap = resolveDimension(s.fl.gap.column, colBasis, ctx).value_or(0.f);
                s.mainGap  = s.axis.isRow ? colGap : rowGap;
                s.crossGap = s.axis.isRow ? rowGap : colGap;

                // Gather in-flow items (skip NoDisplay, abs/fixed).
                std::vector<Element*> kids;
                for (auto& k : e.Children()) {
                    if (!k) continue;
                    if (k->layout.display == DisplayType::NoDisplay) continue;
                    auto p = k->layoutItem.positionType;
                    if (p != PositionType::Static && p != PositionType::Relative) continue;
                    kids.push_back(k.get());
                }

                // Sort by FlexItem::order (stable).
                std::vector<int> idx(kids.size());
                for (size_t i = 0; i < kids.size(); ++i) idx[i] = (int)i;
                std::stable_sort(idx.begin(), idx.end(), [&](int a, int b){
                    return itemPropsOf(*kids[a]).order < itemPropsOf(*kids[b]).order;
                });

                s.items.resize(kids.size());
                for (size_t i = 0; i < idx.size(); ++i) {
                    Item& it = s.items[i];
                    it.el = kids[idx[i]];
                    it.fi = itemPropsOf(*it.el);

                    resolveItemMargins(it, s.axis, inlineAvail.value_or(0.f), ctx);

                    // Resolve min/max main constraints (using container main as basis).
                    if (it.el->boxConstraints.has_value()) {
                        const Dimension& minD = s.axis.isRow ? it.el->boxConstraints->minWidth : it.el->boxConstraints->minHeight;
                        const Dimension& maxD = s.axis.isRow ? it.el->boxConstraints->maxWidth : it.el->boxConstraints->maxHeight;
                        it.minMain = resolveMinMax(minD, mainBasis, ctx, 0.f);
                        it.maxMain = resolveMinMax(maxD, mainBasis, ctx, INFINITY);
                    }

                    // Flex base size & hypothetical main size. The item is
                    // measured at the cross extent it will be given: the
                    // container's, less its own cross margins (a stretched
                    // item is arranged that much narrower).
                    std::optional<float> itemCrossBound;
                    if (crossMeasureBound) {
                        itemCrossBound = std::max(0.f, *crossMeasureBound - it.marginCrossStart - it.marginCrossEnd);
                    }
                    it.baseSize = computeBaseSize(*it.el, it.fi, s.axis,
                                                  mainBasis, itemCrossBound, ctx);
                    it.hypoMain = std::clamp(it.baseSize, it.minMain, it.maxMain);
                }

                // Collect into lines.
                Line current;
                float cursor = 0.f;
                for (auto& it : s.items) {
                    float itMain = it.hypoMain + it.marginMainStart + it.marginMainEnd;
                    float gap    = current.items.empty() ? 0.f : s.mainGap;
                    bool fits = (cursor + gap + itMain) <= s.availableMain + 0.001f;
                    // An AtMost main extent is a wrap budget too (as noted
                    // where it is set): a wrapping row measured by a column at
                    // "at most this wide" has to break its lines there, or it
                    // reports one line's height and the parent clips the rest.
                    bool canWrap = (s.fl.wrap != FlexWrap::NoWrap) && std::isfinite(s.availableMain);
                    if (canWrap && !fits && !current.items.empty()) {
                        s.lines.push_back(std::move(current));
                        current = {};
                        cursor = 0.f;
                        gap = 0.f;
                    }
                    cursor += gap + itMain;
                    current.items.push_back(&it);
                }
                if (!current.items.empty()) s.lines.push_back(std::move(current));

                // For each line: resolve flexible lengths (if main known), then
                // measure each item with main=Exact to determine cross size.
                for (auto& line : s.lines) {
                    if (s.mainKnown) {
                        resolveFlexibleLengths(line.items, s.availableMain, s.mainGap);
                    } else {
                        for (auto* it : line.items) it->mainSize = it->hypoMain;
                        // An AtMost main extent is a ceiling here too: a line
                        // wider than it shrinks to it (fit-content), as it
                        // will when it is arranged at that width. Measured at
                        // its unshrunk width, a wrapping text item in the line
                        // reported one line fewer than it then needed, and the
                        // row was laid out that much too short.
                        if (std::isfinite(s.availableMain)) {
                            float lineMain = s.mainGap * (float)(line.items.size() - 1);
                            for (auto* it : line.items)
                                lineMain += it->hypoMain + it->marginMainStart + it->marginMainEnd;
                            if (lineMain > s.availableMain + 0.001f) {
                                // No item below its min-content width (CSS's
                                // automatic minimum): text that wraps shrinks
                                // to its longest word, a counter or a button
                                // keeps its width and the line overflows, as
                                // before, rather than cutting its text.
                                std::vector<float> ownMin;
                                ownMin.reserve(line.items.size());
                                for (auto* it : line.items) {
                                    ownMin.push_back(it->minMain);
                                    if (s.axis.isRow && it->el->intrinsic.valid)
                                        it->minMain = std::max(it->minMain,
                                            std::min(it->hypoMain, it->el->intrinsic.minContentWidth));
                                }
                                resolveFlexibleLengths(line.items, s.availableMain, s.mainGap);
                                for (size_t i = 0; i < line.items.size(); ++i) line.items[i]->minMain = ownMin[i];
                            } else if (s.axis.isRow) {
                                // And a line narrower than it grows toward it,
                                // as far as its content asks. An item that
                                // grows from a set basis below its content -
                                // flex: 1 1 0, "take the rest of the line" -
                                // has a base size of that basis, but its
                                // max-content contribution is its content's
                                // (CSS Flexbox 9.9.1). Measured at the basis,
                                // a wrapping text was zero wide - a letter a
                                // line - and the row many times too tall
                                // (the demo's Text Rendering page).
                                float wanted = lineMain;
                                bool any = false;
                                for (auto* it : line.items) {
                                    if (it->fi.grow <= 0.f) continue;
                                    if (!resolveDimension(it->fi.basis, std::nullopt, ctx).has_value()) continue;
                                    float content = 0.f;
                                    if (it->el->intrinsic.valid && it->el->intrinsic.maxContentWidth > 0) {
                                        content = it->el->intrinsic.maxContentWidth;
                                    } else {
                                        it->el->Measure(s.axis.constraints(
                                            ConstraintMode::Unbounded, INFINITY,
                                            std::isfinite(s.availableCross) ? ConstraintMode::AtMost
                                                                            : ConstraintMode::Unbounded,
                                            s.availableCross), ctx);
                                        content = it->el->measured.measuredWidth;
                                    }
                                    content = std::clamp(content, it->minMain, it->maxMain);
                                    if (content > it->hypoMain) { wanted += content - it->hypoMain; any = true; }
                                }
                                if (any) {
                                    resolveFlexibleLengths(line.items, std::min(wanted, s.availableMain), s.mainGap);
                                }
                            }
                        }
                    }

                    float lineCross = 0.f;
                    for (auto* it : line.items) {
                        // Measure with main=Exact, cross=Unbounded (or AtMost
                        // cross-available, less the item's cross margins).
                        MeasureConstraints mc = s.axis.constraints(
                            ConstraintMode::Exact, std::max(0.f, it->mainSize),
                            std::isfinite(s.availableCross) ? ConstraintMode::AtMost
                                                            : ConstraintMode::Unbounded,
                            std::isfinite(s.availableCross)
                                ? std::max(0.f, s.availableCross - it->marginCrossStart - it->marginCrossEnd)
                                : s.availableCross);
                        it->el->Measure(mc, ctx);
                        float meas = s.axis.isRow
                            ? it->el->measured.measuredHeight
                            : it->el->measured.measuredWidth;
                        it->crossSize = meas;
                        float withMargin = meas + it->marginCrossStart + it->marginCrossEnd;
                        lineCross = std::max(lineCross, withMargin);
                    }
                    line.crossSize = lineCross;
                }

                return s;
            }

            // ---- Cache slot for FlexState on the owning Element ---------------

            struct FlexComputed : LayoutComputed {
                FlexState state;
            };

            // Look up (or rebuild) the cached FlexState for `e` under
            // constraints `c`. Cache hit returns a reference to the existing
            // state; cache miss runs computeFlex and stores the result.
            FlexState& obtainFlexState(Element& e,
                                       const MeasureConstraints& c,
                                       const LayoutContext& ctx) {
                if (auto* fc = dynamic_cast<FlexComputed*>(e.layoutComputed.get());
                    fc && fc->valid && fc->key == c && fc->BoxMatches(e.box)) {
                    return fc->state;
                }
                int prevCount = e.layoutComputed ? e.layoutComputed->recomputeCount : 0;
                auto fc = std::make_unique<FlexComputed>();
                fc->key   = c;
                fc->TakeBox(e.box);
                fc->valid = true;
                fc->recomputeCount = prevCount + 1;
                fc->state = computeFlex(e, c, ctx);
                e.layoutComputed = std::move(fc);
                return static_cast<FlexComputed&>(*e.layoutComputed).state;
            }

        } // namespace

        // ---- Public entry points ------------------------------------------------

        void MeasureFlex(Element& e,
                         const MeasureConstraints& c,
                         const LayoutContext& ctx) {
            FlexState& s = obtainFlexState(e, c, ctx);

            // Container main extent: known (Exact / explicit) or sum of lines' content.
            float mainContent = s.mainKnown
                ? s.availableMain
                : [&]() {
                    float widest = 0.f;
                    for (const auto& ln : s.lines) {
                        float w = 0.f;
                        for (auto* it : ln.items) {
                            w += it->mainSize + it->marginMainStart + it->marginMainEnd;
                        }
                        if (!ln.items.empty()) w += s.mainGap * (float)(ln.items.size() - 1);
                        widest = std::max(widest, w);
                    }
                    return widest;
                }();

            float crossContent = 0.f;
            for (size_t i = 0; i < s.lines.size(); ++i) {
                crossContent += s.lines[i].crossSize;
                if (i + 1 < s.lines.size()) crossContent += s.crossGap;
            }
            if (s.crossKnown) crossContent = std::max(crossContent, s.availableCross);

            // Map main/cross content + pad/border back to width/height.
            float contentW, contentH, padH, bordH, padV, bordV;
            bool widthKnown, heightKnown;
            if (s.axis.isRow) {
                contentW = mainContent;  padH = s.padMain;  bordH = s.bordMain;  widthKnown  = s.mainKnown;
                contentH = crossContent; padV = s.padCross; bordV = s.bordCross; heightKnown = s.crossKnown;
            } else {
                contentH = mainContent;  padV = s.padMain;  bordV = s.bordMain;  heightKnown = s.mainKnown;
                contentW = crossContent; padH = s.padCross; bordH = s.bordCross; widthKnown  = s.crossKnown;
            }

            // AbsoluteUI children grow the container's *auto* dimensions
            // (see MeasureBlock for rationale). Explicit/known sizes win.
            if (!widthKnown || !heightKnown) {
                for (auto& kid : e.Children()) {
                    if (!kid) continue;
                    if (kid->layoutItem.positionType != PositionType::AbsoluteUI) continue;
                    Rect2Df b = MeasureAbsoluteUIBox(*kid, contentW, contentH, ctx);
                    if (!widthKnown)  contentW = std::max(contentW, b.x + b.width);
                    if (!heightKnown) contentH = std::max(contentH, b.y + b.height);
                }
            }

            // min/max-width and -height apply to a flex CONTAINER's own box as
            // much as to any other box (CSS Sizing §4). Without this a
            // container that sizes to its content ignores a floor entirely -
            // which is how a toolbar told "be at least this thick" came back
            // the height of its tallest item and nothing more. The block path
            // (MeasureBlock) has always clamped here; this is the same clamp,
            // on the content box, for the same reason.
            if (e.boxConstraints.has_value()) {
                std::optional<float> parentInline =
                    (c.horizontal.mode == ConstraintMode::Unbounded)
                        ? std::nullopt
                        : std::optional<float>{c.horizontal.available};
                std::optional<float> parentBlock =
                    (c.vertical.mode == ConstraintMode::Unbounded)
                        ? e.percentHeightBase
                        : std::optional<float>{c.vertical.available};
                // The constraint is written the way an author writes it - about
                // the box - so it is compared against the border box and the
                // padding and border come back off afterwards.
                float borderBoxW = clampToConstraints(contentW + padH + bordH,
                                                      e.boxConstraints, true, parentInline, ctx);
                float borderBoxH = clampToConstraints(contentH + padV + bordV,
                                                      e.boxConstraints, false, parentBlock, ctx);
                contentW = borderBoxToContent(borderBoxW, padH, bordH);
                contentH = borderBoxToContent(borderBoxH, padV, bordV);
            }

            e.measured.measuredWidth  = contentW + padH + bordH;
            e.measured.measuredHeight = contentH + padV + bordV;
        }

        void ArrangeFlex(Element& e,
                         const Rect2Df& finalRect,
                         const LayoutContext& ctx) {
            // The finalRect is now Exact in both axes. If Measure was called
            // with the same constraints the cache hits and we skip the entire
            // computeFlex pass.
            MeasureConstraints exact{
                { ConstraintMode::Exact, finalRect.width },
                { ConstraintMode::Exact, finalRect.height }
            };
            FlexState& s = obtainFlexState(e, exact, ctx);

            // Container content-area size (border-box in finalRect; strip border+padding).
            // Positions are computed in the local content-box frame further down.
            auto padIns  = resolveEdgeSizes(e.box.padding, finalRect.width, ctx);
            auto bordIns = resolveEdgeSizes(e.box.border,  finalRect.width, ctx);
            float contentW = std::max(0.f, finalRect.width  - bordIns.horizontal() - padIns.horizontal());
            float contentH = std::max(0.f, finalRect.height - bordIns.vertical()   - padIns.vertical());
            float availMain  = s.axis.isRow ? contentW : contentH;
            float availCross = s.axis.isRow ? contentH : contentW;

            // Determine each line's final cross size. align-content: stretch
            // distributes leftover cross space equally across lines.
            float totalLineCross = 0.f;
            for (size_t i = 0; i < s.lines.size(); ++i) {
                totalLineCross += s.lines[i].crossSize;
                if (i + 1 < s.lines.size()) totalLineCross += s.crossGap;
            }
            float crossFree = std::max(0.f, availCross - totalLineCross);

            if (s.fl.alignContent == AlignContent::Stretch && !s.lines.empty()) {
                float extra = crossFree / (float)s.lines.size();
                for (auto& ln : s.lines) ln.lineCrossSize = ln.crossSize + extra;
                crossFree = 0.f;
            } else {
                for (auto& ln : s.lines) ln.lineCrossSize = ln.crossSize;
            }

            // A NoWrap line cannot exceed the container's own (definite) cross
            // extent — availCross is exact here (ArrangeFlex's finalRect is Exact
            // in both axes). Without this clamp, a child whose max-content cross is
            // larger than the container (e.g. a long unwrapped label in a stretch
            // column) would stretch its line — and every align-self:stretch sibling
            // — past the container instead of wrapping / overflowing inside it.
            if (s.fl.wrap == FlexWrap::NoWrap) {
                for (auto& ln : s.lines)
                    ln.lineCrossSize = std::min(ln.lineCrossSize, availCross);
            }

            // Distribute cross free space among lines per align-content.
            MainLayout lineDist = distributeCross(s.fl.alignContent, crossFree, (int)s.lines.size());
            float crossCursor = lineDist.leadingSpace;
            for (auto& ln : s.lines) {
                ln.crossPos = crossCursor;
                crossCursor += ln.lineCrossSize + s.crossGap + lineDist.between;
            }

            // Per-line: main-axis distribution per justify-content, cross-axis per align-self.
            for (auto& ln : s.lines) {
                float lineMain = 0.f;
                for (auto* it : ln.items) lineMain += it->mainSize + it->marginMainStart + it->marginMainEnd;
                if (!ln.items.empty()) lineMain += s.mainGap * (float)(ln.items.size() - 1);
                float free = std::max(0.f, availMain - lineMain);
                MainLayout md = distributeMain(s.fl.justifyContent, free, (int)ln.items.size());

                float mainCursor = md.leadingSpace;
                for (auto* it : ln.items) {
                    mainCursor += it->marginMainStart;
                    it->mainPos = mainCursor;
                    mainCursor += it->mainSize + it->marginMainEnd + s.mainGap + md.between;

                    AlignSelf as = effectiveAlignSelf(it->fi, s.fl.alignItems);
                    float itemCross = it->crossSize;
                    // The most specific statement wins. A container's
                    // align-items: stretch fills the line only for an item
                    // whose cross size is automatic (CSS Flexbox 9.4 step 11):
                    // a set width in a column, or height in a row, is the
                    // item's size - a 200px button in a stretch column stays
                    // 200px, at the start. The item's own align-self: stretch
                    // is a statement about that very item and stretches it
                    // over a size it carries (where CSS would keep the size):
                    // in this framework a size often comes from a constructor
                    // that requires one, the align-self never does.
                    const Dimension& crossDim = s.axis.isRow ? it->el->size.height : it->el->size.width;
                    if (as == AlignSelf::Stretch && it->fi.alignSelf != AlignSelf::Stretch && hasSetSize(crossDim)) {
                        auditKeptSize(*it->el, s.axis.isRow ? "height" : "width", it->crossSize, ln.lineCrossSize);
                        as = AlignSelf::Start;
                    }
                    if (as == AlignSelf::Stretch) {
                        float marginsCross = it->marginCrossStart + it->marginCrossEnd;
                        itemCross = std::max(0.f, ln.lineCrossSize - marginsCross);
                        // A stretched item still obeys its min / max cross
                        // size (CSS Flexbox 9.4 step 11): a max-width:280px
                        // block in a wider column stays 280px - stretched
                        // past it, the picture inside drew taller than the
                        // height it was measured at, over the text below.
                        if (it->el->boxConstraints.has_value()) {
                            const auto& bc = *it->el->boxConstraints;
                            const Dimension& minD = s.axis.isRow ? bc.minHeight : bc.minWidth;
                            const Dimension& maxD = s.axis.isRow ? bc.maxHeight : bc.maxWidth;
                            const float maxC = resolveMinMax(maxD, availCross, ctx, INFINITY);
                            const float minC = resolveMinMax(minD, availCross, ctx, 0.f);
                            itemCross = std::max(minC, std::min(itemCross, maxC));
                        }
                        // Re-measure with cross=Exact so descendants lay out correctly.
                        MeasureConstraints mc = s.axis.constraints(
                            ConstraintMode::Exact, it->mainSize,
                            ConstraintMode::Exact, itemCross);
                        it->el->Measure(mc, ctx);
                        it->crossSize = itemCross;
                    }
                    it->crossPos = ln.crossPos + it->marginCrossStart
                                 + alignCross(ln.lineCrossSize - it->marginCrossStart - it->marginCrossEnd,
                                              it->crossSize, as);
                }

                // Reverse main axis if requested.
                if (s.axis.mainReverse) {
                    // Mirror each item's mainPos within the line's extent.
                    float lineExtent = availMain;
                    for (auto* it : ln.items) {
                        it->mainPos = lineExtent - it->mainPos - it->mainSize;
                    }
                }
            }

            // Reverse line stacking if wrapReverse.
            if (s.axis.wrapReverse && !s.lines.empty()) {
                for (auto& ln : s.lines) {
                    ln.crossPos = availCross - ln.crossPos - ln.lineCrossSize;
                }
            }

            // Finally: convert main/cross to x/y and Arrange each item.
            // Child positions are expressed in this container's content-box
            // frame (origin = top-left of content area), i.e. parent-relative,
            // matching the renderer's expectation that finalBounds is offset
            // from the parent's content-box. So we use border+padding as the
            // local base, NOT finalRect.x/y (which would inherit the parent's
            // own position and produce window-absolute coords).
            // position:relative is folded into the rect before Arrange so finalBounds
            // is correct on return; relative does not shift siblings.
            float localBaseX = bordIns.left + padIns.left;
            float localBaseY = bordIns.top  + padIns.top;
            for (auto& ln : s.lines) {
                for (auto* it : ln.items) {
                    float ix, iy, iw, ih;
                    if (s.axis.isRow) {
                        ix = localBaseX + it->mainPos;
                        iy = localBaseY + it->crossPos;
                        iw = it->mainSize;
                        ih = it->crossSize;
                    } else {
                        ix = localBaseX + it->crossPos;
                        iy = localBaseY + it->mainPos;
                        iw = it->crossSize;
                        ih = it->mainSize;
                    }
                    if (it->el->layoutItem.positionType == PositionType::Relative) {
                        auto [dx, dy] = computeRelativeOffset(*it->el, contentW, contentH, ctx);
                        ix += dx;
                        iy += dy;
                    }
                    it->el->Arrange(Rect2Df{ix, iy, iw, ih}, ctx);
                }
            }

            // Out-of-flow children (absolute/fixed) handled with the same CB as block flow.
            // Padding-box expressed in THIS element's own (border-box) frame: origin = border,
            // so ArrangePositionedChild produces border-box-relative finalBounds. Must NOT
            // include finalRect.x/y (that would inherit the parent's position).
            Rect2Df paddingBox{
                bordIns.left,
                bordIns.top,
                std::max(0.f, finalRect.width  - bordIns.horizontal()),
                std::max(0.f, finalRect.height - bordIns.vertical())
            };
            for (auto& kid : e.Children()) {
                if (!kid) continue;
                auto p = kid->layoutItem.positionType;
                if (p == PositionType::Absolute || p == PositionType::AbsoluteUI) {
                    ArrangePositionedChild(*kid, paddingBox, ctx);
                } else if (p == PositionType::Fixed) {
                    ArrangeFixedChild(*kid, ctx);
                }
            }
        }

    }
}
