// core/UltraCanvasSegmentedControl.cpp
// Implementation of segmented control component
// Version: 1.9.0 - style.minFontSize: captions too wide for the control are drawn smaller
//                 before they are shortened; a control laid out before it has a window
//                 no longer crashes in FitContent mode
// Version: 1.8.0 - a one-character caption alone in its segment is centred on its ink (DrawTextCentredOnInk)
// Version: 1.8.0 - SetSegmentBadge: a count chip after the caption; in Equal mode the
//                 control measures as wide as its widest segment times their number
// Version: 1.7.0 - SetSegmentTooltip: the tooltip follows the segment under the pointer
// Version: 1.6.1 - a caption stays on one line, shortened with an ellipsis when the segment
//                 is too narrow, instead of wrapping out of the segment
// Version: 1.6.0 - a caption is centred on its capitals (the layout gets the segment's
//                 height), not on its line box, which sat high or low with the font
// Version: 1.5.0 - style.iconAsMask tints the icon with the text colour; an icon and a
//                 centred caption are centred as one
// Version: 1.4.0 - SetSegmentTextColor: a segment's own text colour while unselected
// Version: 1.3.1 - the key switch says the keys it ignores (default; -Wswitch)
// Version: 1.3.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasWindow.h"
#include "CSSLayout/LayoutUtils.h"
#include <fmt/os.h>
#include <algorithm>
#include <cmath>

namespace UltraCanvas {

// ===== LAYOUT CALCULATION =====

    void UltraCanvasSegmentedControl::CalculateLayout(IRenderContext* ctx) {
        segmentRects.clear();
        if (segments.empty()) {
            layoutDirty = false;
            return;
        }

        // Build segment rects in element-local space
        Rect2Di bounds = GetLocalBounds();
        int availableWidth = finalBounds.width;

        // Account for overall border
        //availableWidth -= static_cast<int>(style.borderWidth * 2);

        // The captions at their full size, or - style.minFontSize - at the
        // largest one at which they fit side by side.
        ShowFontSize(style.fontSize);
        if (style.minFontSize > 0.0f && widthMode != SegmentWidthMode::Custom) {
            const int count = static_cast<int>(segments.size());
            // A pixel spared per segment: the widths are whole pixels.
            const int room = availableWidth - style.segmentSpacing * (count - 1) - count;
            auto needed = [&]() {
                int sum = 0, widest = 0;
                for (auto& segment : segments) {
                    const int content = CalculateSegmentContentWidth(ctx, segment);
                    sum += content;
                    widest = std::max(widest, content);
                }
                return widthMode == SegmentWidthMode::Equal ? widest * count : sum;
            };
            for (float size = style.fontSize; size > style.minFontSize && needed() > room;) {
                size = std::max(style.minFontSize, size - 0.5f);
                ShowFontSize(size);
            }
        }

        // Calculate segment widths
        std::vector<int> segmentWidths;

        switch (widthMode) {
            case SegmentWidthMode::Equal: {
                int spacing = style.segmentSpacing * (static_cast<int>(segments.size()) - 1);
                int segmentWidth = (availableWidth - spacing) / static_cast<int>(segments.size());
                for (size_t i = 0; i < segments.size(); i++) {
                    segmentWidths.push_back(segmentWidth);
                }
                break;
            }

            case SegmentWidthMode::FitContent: {
                // Calculate content width for each segment
                int totalContentWidth = 0;
                for (auto& segment : segments) {
                    int contentWidth = CalculateSegmentContentWidth(ctx, segment);
                    segmentWidths.push_back(contentWidth);
                    totalContentWidth += contentWidth;
                }

                // Scale if needed
                int spacing = style.segmentSpacing * (static_cast<int>(segments.size()) - 1);
                float scale = static_cast<float>(availableWidth - spacing) / totalContentWidth;
                for(auto i = 0; i < static_cast<int>(segmentWidths.size()); i++) {
                    segmentWidths[i] = segmentWidths[i] * scale;
                }
                break;
            }

            case SegmentWidthMode::Custom: {
                for (auto& segment : segments) {
                    int width = segment.customWidth > 0 ?
                                static_cast<int>(segment.customWidth) :
                                CalculateSegmentContentWidth(ctx, segment);
                    segmentWidths.push_back(width);
                }
                break;
            }
        }

        // Calculate segment rectangles in ELEMENT-LOCAL coordinates (origin 0,0):
        // the render context is translated to the element origin and hit-testing
        // (Contains / event.pointer) is element-local too.
        int currentX = 0;
        int segmentY = 0;
        int segmentHeight = finalBounds.height;

        if (style.borderWidth > 0) {
            currentX += static_cast<int>(style.borderWidth);
//            segmentY += static_cast<int>(style.borderWidth);
//            segmentHeight -= static_cast<int>(style.borderWidth * 2);
        }

        for (size_t i = 0; i < segments.size(); i++) {
            Rect2Di rect(currentX, segmentY, segmentWidths[i], segmentHeight);
            segmentRects.push_back(rect);
            currentX += segmentWidths[i] + style.segmentSpacing;
        }

        layoutDirty = false;
    }

    int UltraCanvasSegmentedControl::CalculateSegmentContentWidth(IRenderContext* ctx, SegmentData& segment) {
        int width = style.paddingHorizontal * 2;

        // The icon above its caption: as wide as the wider of the two.
        const bool stacked = style.iconAbove && segment.HasIcon() && segment.HasText();

        // Add icon width
        if (segment.HasIcon() && !stacked) {
            width += style.iconSize;
            if (segment.HasText()) {
                width += style.iconSpacing;
            }
        }

        // Add text width
        if (segment.HasText()) {
            ITextLayout* textLayout = GetOrCreateTextLayout(ctx, segment);
            // The caption's own width, not the segment's it was last drawn in
            // (which would shorten it to what fitted then).
            if (textLayout->GetExplicitWidth() >= 0) textLayout->SetExplicitWidth(-1);
            Size2Di textSize = textLayout->GetLayoutSize();
            width += stacked ? std::max(textSize.width, style.iconSize) : textSize.width;
        }

        const Size2Dd badge = BadgeSize(ctx, segment);
        if (badge.width > 0) {
            width += static_cast<int>(std::ceil(badge.width));
            if (segment.HasText() || segment.HasIcon()) width += style.iconSpacing;
        }

        return width;
    }

    Size2Dd UltraCanvasSegmentedControl::BadgeSize(IRenderContext* ctx, const SegmentData& segment) {
        if (segment.badge.empty() || !ctx) return Size2Dd(0, 0);
        ctx->PushState();
        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(std::max(8.0f, style.fontSize - 1.0f));
        const double textW = ctx->GetTextLineWidth(segment.badge);
        ctx->PopState();
        const double h = std::round(style.fontSize + 5.0);
        return Size2Dd(std::max(h, std::ceil(textW) + 12.0), h);
    }

    void UltraCanvasSegmentedControl::DrawBadge(IRenderContext* ctx, const SegmentData& segment, double x,
                                                double centreY, const Color& textColor, bool selected) {
        const Size2Dd size = BadgeSize(ctx, segment);
        if (size.width <= 0) return;
        const Rect2Dd pill(x, std::round(centreY - size.height / 2.0), size.width, size.height);
        // The text colour, faint: grey on a plain segment, a lighter wash of
        // white on an accent-filled selected one, a lighter accent on a white one.
        Color fill = textColor;
        fill.a = static_cast<uint8_t>(textColor.a * (selected ? 0.24 : 0.12));
        ctx->PushState();
        ctx->SetFillPaint(fill);
        ctx->FillRoundedRectangle(pill, size.height / 2.0);
        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(std::max(8.0f, style.fontSize - 1.0f));
        ctx->SetTextPaint(textColor);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(segment.badge, pill);
        ctx->PopState();
    }

    void UltraCanvasSegmentedControl::ShowFontSize(float size) {
        if (shownFontSize == size) return;
        shownFontSize = size;
        for (auto& segment : segments) segment.textLayout.reset();
    }

    Size2Df UltraCanvasSegmentedControl::MeasureContentSize(IRenderContext* rc) {
        // Returns the preferred BORDER-BOX size: segment content widths (each
        // already includes its horizontal padding) + inter-segment spacing +
        // the control's outer border; height = tallest segment content +
        // vertical padding + outer border.
        // At the captions' full size: that is what the control asks for.
        if (shownFontSize != style.fontSize) {
            ShowFontSize(style.fontSize);
            layoutDirty = true;
        }
        const float frame = 2.0f * (float)style.borderWidth;
        if (segments.empty()) {
            return Size2Df(frame, style.fontSize + style.paddingVertical * 2 + frame);
        }

        float totalW = 0.f;
        float widestW = 0.f;
        float maxContentH = 0.f;
        for (auto& segment : segments) {
            const float contentW = (float)CalculateSegmentContentWidth(rc, segment);
            totalW += contentW;
            widestW = std::max(widestW, contentW);

            float segH = 0.f;
            if (segment.HasIcon()) segH = std::max(segH, (float)style.iconSize);
            if (segment.HasText()) {
                if (ITextLayout* tl = GetOrCreateTextLayout(rc, segment)) {
                    const float textH = (float)tl->GetLayoutSize().height;
                    // The icon above the caption: one over the other.
                    if (style.iconAbove && segment.HasIcon()) segH = (float)(style.iconSize + style.iconSpacing) + textH;
                    else segH = std::max(segH, textH);
                }
            }
            maxContentH = std::max(maxContentH, segH);
        }
        // Equal segments share the width out evenly: each as wide as the
        // widest, or that one's caption would be shortened.
        if (widthMode == SegmentWidthMode::Equal) totalW = widestW * (float)segments.size();
        totalW += style.segmentSpacing * (float)(segments.size() - 1);

        return Size2Df(totalW + frame,
                       maxContentH + style.paddingVertical * 2 + frame);
    }

    Size2Df UltraCanvasSegmentedControl::MeasureOwnContent(std::optional<float> /*definiteContentWidth*/,
                                                           const CSSLayout::LayoutContext& /*ctx*/) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) {
            // No surface to measure text against yet — report no own content;
            // the block path resolves from size.width/height or the constraints.
            return Size2Df(0.f, 0.f);
        }
        // The control's own frame + per-segment padding are visual style, not
        // CSS box padding/border (which are zero here), so this full preferred
        // size IS the content box; the block path adds CSS pad/border (= 0).
        rc->PushState();
        Size2Df content = MeasureContentSize(rc);
        rc->PopState();
        return content;
    }

    void UltraCanvasSegmentedControl::ComputeIntrinsicSizes(const CSSLayout::LayoutContext& /*ctx*/) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) {
            intrinsic.minContentWidth = intrinsic.maxContentWidth = 0;
            intrinsic.minContentHeight = intrinsic.maxContentHeight = 0;
            return;
        }
        rc->PushState();
        Size2Df content = MeasureContentSize(rc);  // border-box
        rc->PopState();

        intrinsic.valid = true;
        intrinsic.maxContentWidth  = content.width;
        intrinsic.minContentWidth  = content.width;
        intrinsic.maxContentHeight = content.height;
        intrinsic.minContentHeight = content.height;
    }

    void UltraCanvasSegmentedControl::Arrange(const Rect2Df& finalRect,
                                              const CSSLayout::LayoutContext& ctx) {
        // The engine sizes/places us (finalBounds) from the measure pass; we then lay
        // out the per-segment rects in local coordinates against the final size.
        UltraCanvasUIElement::Arrange(finalRect, ctx);
        // Without a window there is nothing to measure the captions against
        // yet: Render lays the segments out then.
        if (IRenderContext* rc = GetRenderContext()) CalculateLayout(rc);
        else layoutDirty = true;
    }
// ===== RENDERING IMPLEMENTATION =====

    void UltraCanvasSegmentedControl::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Layout is normally computed in Arrange; recompute lazily here if a
        // setter invalidated it since (we have a valid render context now).
        if (layoutDirty || segmentRects.size() != segments.size()) {
            ctx->PushState();
            CalculateLayout(ctx);
            ctx->PopState();
        }

        // Update animation
        if (style.enableAnimation && selectionAnimationProgress < 1.0f) {
            UpdateAnimation();
        }

        // Render based on style
        RenderSegments(ctx);
    }

    void UltraCanvasSegmentedControl::RenderSegments(IRenderContext* ctx) {
        Rect2Di bounds = GetLocalBounds();

        // Draw outer border
        ctx->SetStrokePaint(style.borderColor);
        ctx->SetStrokeWidth(style.borderWidth);
        if (style.normalColor.a > 0) {
            ctx->SetFillPaint(style.normalColor);
            ctx->FillRoundedRectangle(bounds, style.cornerRadius);
        }

        // Render each segment
        for (size_t i = 0; i < segments.size(); i++) {
            RenderSegment(ctx, static_cast<int>(i));
        }

        ctx->SetStrokePaint(style.borderColor);
        ctx->SetStrokeWidth(style.borderWidth);
        ctx->DrawRoundedRectangle(bounds, style.cornerRadius);

        // Draw separators
        if (style.separatorWidth > 0) {
            ctx->SetStrokePaint(style.separatorColor);
            ctx->SetStrokeWidth(style.separatorWidth);

            for (size_t i = 1; i < segmentRects.size(); i++) {
                int x = segmentRects[i].x;  // element-local
                ctx->DrawLine(
                        {static_cast<double>(x), bounds.y + style.borderWidth},
                        {static_cast<double>(x), bounds.y + bounds.height - style.borderWidth}
                );
            }
        }
    }

    void UltraCanvasSegmentedControl::RenderSegment(IRenderContext* ctx, int index) {
        if (index < 0 || index >= static_cast<int>(segmentRects.size())) return;

        const Rect2Di& rect = segmentRects[index];
        SegmentData& segment = segments[index];

        // Determine segment state colors
        Color bgColor, textColor;
        bool isSelected = IsSegmentSelected(index);
        bool isHovered = (index == hoveredIndex) && segment.enabled;
        bool isPressed = (index == pressedIndex) && segment.enabled;

        if (!segment.enabled) {
            bgColor = style.disabledColor;
            textColor = style.disabledTextColor;
        } else if (isSelected) {
            bgColor = style.selectedColor;
            textColor = style.selectedTextColor;
        } else if (isPressed) {
            bgColor = style.hoverColor;
            textColor = style.hoverTextColor;
        } else if (isHovered) {
            bgColor = style.hoverColor;
            textColor = style.hoverTextColor;
        } else {
            bgColor = style.normalColor;
            textColor = style.normalTextColor;
        }
        const bool ownText = segment.enabled && segment.textColor.a > 0;
        if (ownText && !isSelected) textColor = segment.textColor;
        const Color normalText = ownText ? segment.textColor : style.normalTextColor;

        // Apply animation if transitioning
        if (style.enableAnimation && selectionAnimationProgress < 1.0f) {
            if (index == animationFromIndex || index == animationToIndex) {
                // Blend colors during animation
                Color fromColor = (index == animationFromIndex) ? style.selectedColor : style.normalColor;
                Color toColor = (index == animationToIndex) ? style.selectedColor : style.normalColor;

                float t = selectionAnimationProgress;
                bgColor = Color(
                        static_cast<uint8_t>(fromColor.r * (1 - t) + toColor.r * t),
                        static_cast<uint8_t>(fromColor.g * (1 - t) + toColor.g * t),
                        static_cast<uint8_t>(fromColor.b * (1 - t) + toColor.b * t),
                        static_cast<uint8_t>(fromColor.a * (1 - t) + toColor.a * t)
                );

                Color fromTextColor = (index == animationFromIndex) ? style.selectedTextColor : normalText;
                Color toTextColor = (index == animationToIndex) ? style.selectedTextColor : normalText;

                textColor = Color(
                        static_cast<uint8_t>(fromTextColor.r * (1 - t) + toTextColor.r * t),
                        static_cast<uint8_t>(fromTextColor.g * (1 - t) + toTextColor.g * t),
                        static_cast<uint8_t>(fromTextColor.b * (1 - t) + toTextColor.b * t),
                        static_cast<uint8_t>(fromTextColor.a * (1 - t) + toTextColor.a * t)
                );
            }
        }

        // Draw segment background
        if (bgColor.a > 0) {
            ctx->SetFillPaint(bgColor);

            // For bordered style, clip to rounded corners
            float radius = style.cornerRadius;
            bool isFirst = (index == 0);
            bool isLast = (index == static_cast<int>(segments.size()) - 1);

            if (isFirst || isLast) {
                // Use rounded rectangle with selective corners
                // Create clipping path
                ctx->ClearPath();

                if (isFirst && !isLast) {
                    // Round left corners only
                    ctx->MoveTo(rect.x + radius, rect.y);
                    ctx->LineTo(rect.x + rect.width, rect.y);
                    ctx->LineTo(rect.x + rect.width, rect.y + rect.height);
                    ctx->LineTo(rect.x + radius, rect.y + rect.height);
                    ctx->Arc(rect.x + radius, rect.y + rect.height - radius, radius, M_PI/2, M_PI);
                    ctx->Arc(rect.x + radius, rect.y + radius, radius, M_PI, 3*M_PI/2);
                } else if (isLast && !isFirst) {
                    // Round right corners only
                    ctx->MoveTo(rect.x + rect.width - radius, rect.y + rect.height);
                    ctx->LineTo(rect.x, rect.y + rect.height);
                    ctx->LineTo(rect.x, rect.y);
                    ctx->LineTo(rect.x + rect.width - radius, rect.y);
                    ctx->Arc(rect.x + rect.width - radius + 1, rect.y + radius, radius, -M_PI_2, 0);
                    ctx->Arc(rect.x + rect.width - radius + 1, rect.y + rect.height - radius, radius, 0, M_PI_2);
                } else {
                    // Single segment - round all corners
                    ctx->RoundedRect(rect.x, rect.y, rect.width, rect.height, radius);
                }

                ctx->ClosePath();
                ctx->Fill();
            } else {
                // Middle segments - no rounding
                ctx->FillRectangle(rect);
            }
        }

        // Calculate content layout
        int contentX = rect.x + style.paddingHorizontal;
        int contentY = rect.y + rect.height / 2;

        // A segment with a chip: icon, caption and chip as one group, centred
        // (or from the left padding), the caption shortened first when the
        // segment is too narrow for all three.
        if (!segment.badge.empty()) {
            const Size2Dd badge = BadgeSize(ctx, segment);
            const double iconPart = segment.HasIcon() ? style.iconSize + style.iconSpacing : 0.0;
            ITextLayout* text = segment.HasText() ? GetOrCreateTextLayout(ctx, segment) : nullptr;
            double textW = 0.0;
            if (text) {
                if (text->GetExplicitWidth() >= 0) text->SetExplicitWidth(-1);
                textW = text->GetLayoutSize().width;
            }
            const double gap = (text || segment.HasIcon()) ? style.iconSpacing : 0.0;
            const double room = rect.width - 2.0 * style.paddingHorizontal - iconPart - gap - badge.width;
            if (text && textW > room) {
                textW = std::max(0.0, room);
                text->SetExplicitWidth(static_cast<int>(textW));
            }
            const double groupW = iconPart + textW + gap + badge.width;
            double x = segment.alignment == TextAlignment::Center
                       ? rect.x + std::max<double>(style.paddingHorizontal, (rect.width - groupW) / 2.0)
                       : rect.x + style.paddingHorizontal;
            x = std::round(x);
            if (segment.HasIcon()) {
                const Rect2Dd iconRect(x, contentY - style.iconSize / 2, style.iconSize, style.iconSize);
                if (style.iconAsMask) ctx->DrawMask(textColor, segment.iconPath, iconRect, ImageFitMode::Contain);
                else ctx->DrawImage(segment.iconPath, iconRect, ImageFitMode::Contain);
                x += iconPart;
            }
            if (text && textW > 0) {
                text->ChangeAttribute(TextAttributeFactory::CreateForeground(textColor));
                if (text->GetExplicitHeight() != rect.height) text->SetExplicitHeight(rect.height);
                ctx->DrawTextLayout(*text, Point2Dd(x, rect.y));
                x += textW;
            }
            DrawBadge(ctx, segment, x + gap, rect.y + rect.height / 2.0, textColor, isSelected && segment.enabled);
            return;
        }

        // The icon above its caption (iconAbove): the two as one group in the
        // middle of the segment, each centred across it; the caption
        // shortened when the segment is narrower than it.
        if (style.iconAbove && segment.HasIcon() && segment.HasText()) {
            ITextLayout* text = GetOrCreateTextLayout(ctx, segment);
            if (text->GetExplicitWidth() >= 0) text->SetExplicitWidth(-1);
            const Size2Di natural = text->GetLayoutSize();
            const int room = std::max(0, rect.width - 2 * style.paddingHorizontal);
            const int textW = std::min(natural.width, room);
            if (natural.width > room) text->SetExplicitWidth(room);
            const double groupH = style.iconSize + style.iconSpacing + natural.height;
            const double top = std::round(rect.y + (rect.height - groupH) / 2.0);
            const Rect2Dd iconRect(std::round(rect.x + (rect.width - style.iconSize) / 2.0), top,
                                   style.iconSize, style.iconSize);
            if (style.iconAsMask) ctx->DrawMask(textColor, segment.iconPath, iconRect, ImageFitMode::Contain);
            else ctx->DrawImage(segment.iconPath, iconRect, ImageFitMode::Contain);
            text->ChangeAttribute(TextAttributeFactory::CreateForeground(textColor));
            if (text->GetExplicitHeight() != natural.height) text->SetExplicitHeight(natural.height);
            ctx->DrawTextLayout(*text, Point2Dd(std::round(rect.x + (rect.width - textW) / 2.0),
                                                top + style.iconSize + style.iconSpacing));
            return;
        }

        // Render icon if present. Alone in its segment it sits in the middle:
        // the segment is seldom exactly icon + padding wide (equal widths share
        // out the control), so the left padding would push it off centre.
        // Beside a centred caption the two are centred as one, rather than the
        // icon at the left edge and the text in the middle of what remains.
        ITextLayout* centredText = nullptr;
        if (segment.HasIcon() && segment.HasText() && segment.alignment == TextAlignment::Center) {
            centredText = GetOrCreateTextLayout(ctx, segment);
            if (centredText->GetExplicitWidth() >= 0) centredText->SetExplicitWidth(-1);
            const double textW = centredText->GetLayoutSize().width;
            const double groupW = style.iconSize + style.iconSpacing + textW;
            contentX = static_cast<int>(std::round(rect.x + std::max(0.0, (rect.width - groupW) / 2.0)));
        }
        if (segment.HasIcon()) {
            int iconX = segment.HasText() ? contentX
                                          : rect.x + (rect.width - style.iconSize) / 2;
            int iconY = contentY - style.iconSize / 2;
            const Rect2Dd iconRect(iconX, iconY, style.iconSize, style.iconSize);
            if (style.iconAsMask) ctx->DrawMask(textColor, segment.iconPath, iconRect, ImageFitMode::Contain);
            else ctx->DrawImage(segment.iconPath, iconRect, ImageFitMode::Contain);
            contentX += style.iconSize + style.iconSpacing;
        }
        // The caption gets the segment's height and centres itself in it
        // (VerticalAlignment::Middle): its capitals on the segment's middle,
        // as a button's caption is, wherever the font's line box sits.
        // Centring the line box put the text a few pixels high or low with
        // the font (high in the Windows demo).
        auto fitHeight = [&rect](ITextLayout* layout) {
            if (layout->GetExplicitHeight() != rect.height) layout->SetExplicitHeight(rect.height);
        };
        // One character alone in its segment - a pager's "<" and ">", a
        // "+" - centred on its ink (DrawTextCentredOnInk): centred on its
        // capitals' line, such a mark sat 1.5 to 2 px low.
        if (!segment.HasIcon() && segment.alignment == TextAlignment::Center && IsSingleCharacterText(segment.text)) {
            FontStyle font;
            font.fontFamily = style.fontFamily;
            font.fontSize = style.fontSize;
            font.fontWeight = style.fontWeight;
            ctx->SetTextPaint(textColor);
            if (DrawTextCentredOnInk(ctx, segment.inkLayout, segment.text, font,
                                     Rect2Dd(rect.x, rect.y, rect.width, rect.height))) {
                return;
            }
        }
        if (centredText) {
            centredText->ChangeAttribute(TextAttributeFactory::CreateForeground(textColor));
            fitHeight(centredText);
            ctx->DrawTextLayout(*centredText, Point2Dd(contentX, rect.y));
            return;
        }

        // Render text
        if (segment.HasText()) {
            ITextLayout* textLayout = GetOrCreateTextLayout(ctx, segment);
//            Rect2Dd textRect(contentX, contentY, rect.width - ((contentX - rect.x) + style.paddingHorizontal), textSize.height);
            textLayout->ChangeAttribute(TextAttributeFactory::CreateForeground(textColor));
            auto layoutWidth = rect.width - ((contentX - rect.x) + style.paddingHorizontal);
            if (textLayout->GetExplicitWidth() != layoutWidth) {
                textLayout->SetExplicitWidth(layoutWidth);
            }
            fitHeight(textLayout);
            ctx->DrawTextLayout(*textLayout, Point2Dd(contentX, rect.y));
        }
    }

    ITextLayout* UltraCanvasSegmentedControl::GetOrCreateTextLayout(IRenderContext* ctx, SegmentData& segment) {
        if (segment.HasText()) {
            if (!segment.textLayout) {
                FontStyle fstyle = {
                        .fontFamily = style.fontFamily,
                        .fontSize = shownFontSize > 0.0f ? shownFontSize : style.fontSize,
                        .fontWeight = style.fontWeight,
                        .fontSlant = FontSlant::Normal
                };
                segment.textLayout = ctx->CreateTextLayout("<span>"+segment.text+"</span>", true);
                // The layout's own font, not font attributes over its text:
                // the vertical centring measures the capitals of the layout's
                // font, and would measure the default size's instead.
                segment.textLayout->SetFontStyle(fstyle);
                segment.textLayout->SetAlignment(segment.alignment);
                segment.textLayout->SetVerticalAlignment(VerticalAlignment::Middle);
                // One line, shortened with an ellipsis when the segment is too
                // narrow: a caption wrapped onto a second line ran out of the
                // segment above and below.
                segment.textLayout->SetWrap(TextWrap::WrapNone);
            }
            return segment.textLayout.get();
        } else {
            return nullptr;
        }
    }

// ===== ANIMATION =====

    void UltraCanvasSegmentedControl::UpdateAnimation() {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - animationStartTime
        ).count();

        float progress = elapsed / (style.animationDuration * 1000.0f);
        selectionAnimationProgress = std::min(1.0f, progress);

        if (selectionAnimationProgress >= 1.0f) {
            animationFromIndex = -1;
            animationToIndex = -1;
        }

        RequestRedraw();
    }

// ===== EVENT HANDLING =====

    bool UltraCanvasSegmentedControl::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;

        switch (event.type) {
            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; segments must react to every click.
            case UCEventType::MouseDoubleClick:
                return HandleMouseDown(event);

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::MouseEnter:
                // Before the application reads the tooltip to show it
                if (Contains(event.pointer)) UpdateSegmentTooltip(event, GetSegmentAtPosition(event.pointer.x, event.pointer.y));
                return false;

            case UCEventType::MouseMove:
                return HandleMouseMove(event);

            case UCEventType::MouseLeave:
                hoveredIndex = -1;
                RequestRedraw();
                return false;

            case UCEventType::KeyDown:
                return HandleKeyDown(event);

            default:
                return false;
        }
    }

    bool UltraCanvasSegmentedControl::HandleMouseDown(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;

        int index = GetSegmentAtPosition(event.pointer.x, event.pointer.y);
        if (index >= 0 && segments[index].enabled) {
            pressedIndex = index;
            RequestRedraw();
            return true;
        }

        return false;
    }

    bool UltraCanvasSegmentedControl::HandleMouseUp(const UCEvent &event) {
        if (pressedIndex >= 0) {
            int index = GetSegmentAtPosition(event.pointer.x, event.pointer.y);

            if (index == pressedIndex && segments[index].enabled) {
                // Handle click based on selection mode
                if (selectionMode == SegmentSelectionMode::Single) {
                    SelectSegment(index, !IsSegmentSelected(index));
                } else if (selectionMode == SegmentSelectionMode::Toggle) {
                    // In toggle mode, always toggle
                    ToggleSegmentSelection(index);
                } else {
                    // Multiple mode - toggle with modifier key, replace otherwise
                    if (event.ctrl || event.shift) {
                        ToggleSegmentSelection(index);
                    } else {
                        // Clear and select only this one
                        selectedIndices.clear();
                        selectedIndices.insert(index);

                        if (onSelectionChanged) {
                            onSelectionChanged(GetSelectedIndices());
                        }
                    }
                }

                if (onSegmentClick) {
                    onSegmentClick(index);
                }
            }

            pressedIndex = -1;
            RequestRedraw();
            return true;
        }
        return false;
    }

    bool UltraCanvasSegmentedControl::HandleMouseMove(const UCEvent& event) {
        if (!Contains(event.pointer)) {
            if (hoveredIndex != -1) {
                hoveredIndex = -1;
                RequestRedraw();
            }
            return false;
        }

        int index = GetSegmentAtPosition(event.pointer.x, event.pointer.y);
        if (index != hoveredIndex) {
            hoveredIndex = index;
            UpdateSegmentTooltip(event, index);

            if (hoveredIndex >= 0 && onSegmentHover) {
                onSegmentHover(hoveredIndex);
            }

            RequestRedraw();
        }

        return hoveredIndex >= 0;
    }

    bool UltraCanvasSegmentedControl::HandleKeyDown(const UCEvent& event) {
        if (!IsFocused()) return false;

        int newIndex = selectedIndex;

        switch (event.virtualKey) {
            case UCKeys::Left:
            case UCKeys::Up:
                // Move to previous enabled segment
                if (newIndex > 0) {
                    newIndex--;
                    while (newIndex >= 0 && !segments[newIndex].enabled) {
                        newIndex--;
                    }
                    if (newIndex >= 0) {
                        SetSelectedIndex(newIndex);
                        return true;
                    }
                }
                break;

            case UCKeys::Right:
            case UCKeys::Down:
                // Move to next enabled segment
                if (newIndex < static_cast<int>(segments.size()) - 1) {
                    newIndex++;
                    while (newIndex < static_cast<int>(segments.size()) && !segments[newIndex].enabled) {
                        newIndex++;
                    }
                    if (newIndex < static_cast<int>(segments.size())) {
                        SetSelectedIndex(newIndex);
                        return true;
                    }
                }
                break;

            case UCKeys::Home:
                // Select first enabled segment
                for (int i = 0; i < static_cast<int>(segments.size()); i++) {
                    if (segments[i].enabled) {
                        SetSelectedIndex(i);
                        return true;
                    }
                }
                break;

            case UCKeys::End:
                // Select last enabled segment
                for (int i = static_cast<int>(segments.size()) - 1; i >= 0; i--) {
                    if (segments[i].enabled) {
                        SetSelectedIndex(i);
                        return true;
                    }
                }
                break;

            default:
                break;
        }

        return false;
    }

    int UltraCanvasSegmentedControl::GetSegmentAtPosition(int x, int y) const {
        for (size_t i = 0; i < segmentRects.size(); i++) {
            if (segmentRects[i].Contains(x, y)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int UltraCanvasSegmentedControl::AddSegment(const std::string &text, TextAlignment alignment) {
        segments.push_back(SegmentData(text, alignment));
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();

        // Select first segment by default in single mode
        if (segments.size() == 1 && !allowNoSelection && selectionMode == SegmentSelectionMode::Single) {
            SetSelectedIndex(0);
        }

        return static_cast<int>(segments.size() - 1);
    }

    int UltraCanvasSegmentedControl::AddSegment(const std::string &text, const std::string &iconPath, TextAlignment alignment) {
        segments.push_back(SegmentData(text, iconPath, alignment));
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();

        if (segments.size() == 1 && !allowNoSelection && selectionMode == SegmentSelectionMode::Single) {
            SetSelectedIndex(0);
        }

        return static_cast<int>(segments.size() - 1);
    }

    int UltraCanvasSegmentedControl::InsertSegment(int index, const std::string &text, TextAlignment alignment) {
        if (index < 0 || index > static_cast<int>(segments.size())) return -1;

        segments.insert(segments.begin() + index, SegmentData(text, alignment));
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();

        // Adjust selected indices
        if (selectionMode == SegmentSelectionMode::Single) {
            if (selectedIndex >= index) {
                selectedIndex++;
            }
        } else {
            std::set<int> newSelection;
            for (int idx : selectedIndices) {
                if (idx >= index) {
                    newSelection.insert(idx + 1);
                } else {
                    newSelection.insert(idx);
                }
            }
            selectedIndices = newSelection;
        }

        return index;
    }

    void UltraCanvasSegmentedControl::RemoveSegment(int index) {
        if (index < 0 || index >= static_cast<int>(segments.size())) return;

        segments.erase(segments.begin() + index);
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();

        // Adjust selection for single mode
        if (selectionMode == SegmentSelectionMode::Single) {
            if (selectedIndex == index) {
                selectedIndex = -1;
                if (!allowNoSelection && !segments.empty()) {
                    SetSelectedIndex(std::min(index, static_cast<int>(segments.size()) - 1));
                }
            } else if (selectedIndex > index) {
                selectedIndex--;
            }
        }
            // Adjust selection for multiple mode
        else {
            std::set<int> newSelection;
            for (int idx : selectedIndices) {
                if (idx < index) {
                    newSelection.insert(idx);
                } else if (idx > index) {
                    newSelection.insert(idx - 1);
                }
                // Skip the removed index
            }
            selectedIndices = newSelection;
        }
    }

    void UltraCanvasSegmentedControl::ClearSegments() {
        segments.clear();
        selectedIndex = -1;
        selectedIndices.clear();
        hoveredIndex = -1;
        pressedIndex = -1;
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasSegmentedControl::SetSegmentText(int index, const std::string &text) {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            segments[index].text = text;
            segments[index].textLayout.reset();  // rebuild cached layout for new text
            layoutDirty = true;
            InvalidateLayout();
            RequestRedraw();
        }
    }

    std::string UltraCanvasSegmentedControl::GetSegmentText(int index) const {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            return segments[index].text;
        }
        return "";
    }

    void UltraCanvasSegmentedControl::SetSegmentIcon(int index, const std::string &iconPath) {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            segments[index].iconPath = iconPath;
            layoutDirty = true;
            InvalidateLayout();
            RequestRedraw();
        }
    }

    void UltraCanvasSegmentedControl::SetSegmentTextColor(int index, const Color& color) {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            segments[index].textColor = color;
            RequestRedraw();
        }
    }

    void UltraCanvasSegmentedControl::SetSegmentTooltip(int index, const std::string& text) {
        if (index >= 0 && index < static_cast<int>(segments.size())) segments[index].tooltip = text;
    }

    void UltraCanvasSegmentedControl::SetSegmentBadge(int index, const std::string& text) {
        if (index < 0 || index >= static_cast<int>(segments.size()) || segments[index].badge == text) return;
        segments[index].badge = text;
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

    std::string UltraCanvasSegmentedControl::GetSegmentBadge(int index) const {
        if (index >= 0 && index < static_cast<int>(segments.size())) return segments[index].badge;
        return {};
    }

    std::string UltraCanvasSegmentedControl::GetSegmentTooltip(int index) const {
        if (index >= 0 && index < static_cast<int>(segments.size())) return segments[index].tooltip;
        return {};
    }

    void UltraCanvasSegmentedControl::UpdateSegmentTooltip(const UCEvent& event, int index) {
        bool anyOwn = false;
        for (const auto& segment : segments) anyOwn = anyOwn || !segment.tooltip.empty();
        if (!anyOwn) return;   // the control's tooltip alone, as before
        // The control's own tooltip, as it was before a segment's replaced it
        if (!controlTooltipKept || GetTooltip() != lastSegmentTooltip) {
            controlTooltip = GetTooltip();
            controlTooltipKept = true;
        }
        std::string text = controlTooltip;
        if (index >= 0 && index < static_cast<int>(segments.size()) && !segments[index].tooltip.empty())
            text = segments[index].tooltip;
        if (text == GetTooltip()) return;
        SetTooltip(text);
        lastSegmentTooltip = text;
        // The manager took the old text when the pointer came in: give it
        // the new one where it is up or about to be
        UltraCanvasWindowBase* win = GetWindow();
        if (win && (UltraCanvasTooltipManager::IsVisible() || UltraCanvasTooltipManager::IsPending())) {
            if (text.empty()) UltraCanvasTooltipManager::HideTooltip();
            else UltraCanvasTooltipManager::UpdateAndShowTooltip(win, text, event.pointerWindow);
        }
    }

    void UltraCanvasSegmentedControl::SetSegmentEnabled(int index, bool enabled) {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            segments[index].enabled = enabled;

            if (!enabled) {
                // Handle disabling in single selection mode
                if (selectionMode == SegmentSelectionMode::Single && selectedIndex == index) {
                    selectedIndex = -1;
                    if (!allowNoSelection) {
                        // Find next enabled segment
                        for (int i = 0; i < static_cast<int>(segments.size()); i++) {
                            if (segments[i].enabled) {
                                SetSelectedIndex(i);
                                break;
                            }
                        }
                    }
                }
                    // Handle disabling in multiple selection mode
                else if (selectionMode != SegmentSelectionMode::Single) {
                    selectedIndices.erase(index);
                }
            }
        }
    }

    bool UltraCanvasSegmentedControl::IsSegmentEnabled(int index) const {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            return segments[index].enabled;
        }
        return false;
    }

    void UltraCanvasSegmentedControl::SetSegmentWidth(int index, float width) {
        if (index >= 0 && index < static_cast<int>(segments.size())) {
            segments[index].customWidth = width;
            layoutDirty = true;
            InvalidateLayout();
            RequestRedraw();
        }
    }

    void UltraCanvasSegmentedControl::SetSelectionMode(SegmentSelectionMode mode) {
        if (selectionMode == mode) return;

        SegmentSelectionMode oldMode = selectionMode;
        selectionMode = mode;

        // Convert selection when switching modes
        if (oldMode == SegmentSelectionMode::Single && mode != SegmentSelectionMode::Single) {
            // Converting from single to multiple/toggle
            selectedIndices.clear();
            if (selectedIndex >= 0) {
                selectedIndices.insert(selectedIndex);
            }
            selectedIndex = -1;
        } else if (oldMode != SegmentSelectionMode::Single && mode == SegmentSelectionMode::Single) {
            // Converting from multiple/toggle to single
            selectedIndex = -1;
            if (!selectedIndices.empty()) {
                selectedIndex = *selectedIndices.begin();
                selectedIndices.clear();
            }

            // Ensure selection if not allowed to have no selection
            if (selectedIndex == -1 && !allowNoSelection && !segments.empty()) {
                for (int i = 0; i < static_cast<int>(segments.size()); i++) {
                    if (segments[i].enabled) {
                        selectedIndex = i;
                        break;
                    }
                }
            }
        }

        RequestRedraw();
    }

    void UltraCanvasSegmentedControl::SetSelectedIndex(int index) {
        if (selectionMode != SegmentSelectionMode::Single) {
            // In multiple mode, clear others and select this one
            selectedIndices.clear();
            if (index >= 0 && index < static_cast<int>(segments.size()) && segments[index].enabled) {
                selectedIndices.insert(index);

                if (onSelectionChanged) {
                    onSelectionChanged(GetSelectedIndices());
                }
            }
            RequestRedraw();
            return;
        }

        if (index < -1 || index >= static_cast<int>(segments.size())) return;

        // Check if no selection is allowed
        if (index == -1 && !allowNoSelection && !segments.empty()) return;

        // Check if segment is enabled
        if (index >= 0 && !segments[index].enabled) return;

        if (selectedIndex != index) {
            int oldIndex = selectedIndex;

            // Start animation if enabled
            if (style.enableAnimation && oldIndex >= 0 && index >= 0) {
                animationFromIndex = oldIndex;
                animationToIndex = index;
                selectionAnimationProgress = 0.0f;
                animationStartTime = std::chrono::steady_clock::now();
            }

            selectedIndex = index;

            if (onSegmentSelected) {
                onSegmentSelected(index);
            }

            RequestRedraw();
        }
    }

    int UltraCanvasSegmentedControl::GetSelectedIndex() const {
        if (selectionMode == SegmentSelectionMode::Single) {
            return selectedIndex;
        } else {
            // Return first selected index for backward compatibility
            return selectedIndices.empty() ? -1 : *selectedIndices.begin();
        }
    }

    std::string UltraCanvasSegmentedControl::GetSelectedText() const {
        int idx = GetSelectedIndex();
        if (idx >= 0 && idx < static_cast<int>(segments.size())) {
            return segments[idx].text;
        }
        return "";
    }

    // ===== MULTIPLE SELECTION =====

    void UltraCanvasSegmentedControl::SetSelectedIndices(const std::vector<int>& indices) {
        selectedIndices.clear();

        for (int index : indices) {
            if (index >= 0 && index < static_cast<int>(segments.size()) && segments[index].enabled) {
                selectedIndices.insert(index);
            }
        }

        if (onSelectionChanged) {
            onSelectionChanged(GetSelectedIndices());
        }

        RequestRedraw();
    }

    std::vector<int> UltraCanvasSegmentedControl::GetSelectedIndices() const {
        if (selectionMode == SegmentSelectionMode::Single) {
            if (selectedIndex >= 0) {
                return {selectedIndex};
            }
            return {};
        }
        return std::vector<int>(selectedIndices.begin(), selectedIndices.end());
    }

    void UltraCanvasSegmentedControl::SelectSegment(int index, bool select) {
        if (index < 0 || index >= static_cast<int>(segments.size()) || !segments[index].enabled) return;

        if (selectionMode == SegmentSelectionMode::Single) {
            if (select) {
                SetSelectedIndex(index);
            } else if (selectedIndex == index && allowNoSelection) {
                SetSelectedIndex(-1);
            }
            return;
        }

        bool changed = false;

        if (select) {
            if (CanSelectSegment(index)) {
                selectedIndices.insert(index);
                changed = true;
            }
        } else {
            if (CanDeselectSegment(index)) {
                selectedIndices.erase(index);
                changed = true;
            }
        }

        if (changed) {
            if (onSelectionChanged) {
                onSelectionChanged(GetSelectedIndices());
            }
            RequestRedraw();
        }
    }

    void UltraCanvasSegmentedControl::ToggleSegmentSelection(int index) {
        if (index < 0 || index >= static_cast<int>(segments.size()) || !segments[index].enabled) return;

        bool isSelected = IsSegmentSelected(index);
        SelectSegment(index, !isSelected);
    }

    bool UltraCanvasSegmentedControl::IsSegmentSelected(int index) const {
        if (selectionMode == SegmentSelectionMode::Single) {
            return index == selectedIndex;
        }
        return selectedIndices.find(index) != selectedIndices.end();
    }

    void UltraCanvasSegmentedControl::SelectAll() {
        if (selectionMode == SegmentSelectionMode::Single) return;

        selectedIndices.clear();
        for (int i = 0; i < static_cast<int>(segments.size()); i++) {
            if (segments[i].enabled) {
                selectedIndices.insert(i);
            }
        }

        if (onSelectionChanged) {
            onSelectionChanged(GetSelectedIndices());
        }

        RequestRedraw();
    }

    void UltraCanvasSegmentedControl::DeselectAll() {
        if (selectionMode == SegmentSelectionMode::Single) {
            if (allowNoSelection) {
                SetSelectedIndex(-1);
            }
        } else {
            selectedIndices.clear();

            if (onSelectionChanged) {
                onSelectionChanged(GetSelectedIndices());
            }

            RequestRedraw();
        }
    }

    std::vector<std::string> UltraCanvasSegmentedControl::GetSelectedTexts() const {
        std::vector<std::string> texts;

        if (selectionMode == SegmentSelectionMode::Single) {
            if (selectedIndex >= 0 && selectedIndex < static_cast<int>(segments.size())) {
                texts.push_back(segments[selectedIndex].text);
            }
        } else {
            for (int index : selectedIndices) {
                if (index >= 0 && index < static_cast<int>(segments.size())) {
                    texts.push_back(segments[index].text);
                }
            }
        }

        return texts;
    }

    void UltraCanvasSegmentedControl::SetAllowNoSelection(bool allow) {
        allowNoSelection = allow;

        // If no selection not allowed and nothing selected, select first enabled segment
        if (!allow && selectedIndex == -1 && !segments.empty()) {
            for (int i = 0; i < static_cast<int>(segments.size()); i++) {
                if (segments[i].enabled) {
                    SetSelectedIndex(i);
                    break;
                }
            }
        }
    }

    void UltraCanvasSegmentedControl::SetWidthMode(SegmentWidthMode mode) {
        widthMode = mode;
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasSegmentedControl::SetStyle(SegmentedControlStyle st) {
        StyleSetByHand();
        style = st;
        // Font lives in the style — drop cached text layouts so they re-measure.
        for (auto& segment : segments) segment.textLayout.reset();
        layoutDirty = true;
        InvalidateLayout();
        RequestRedraw();
    }

// ===== INTERNAL HELPERS =====

    bool UltraCanvasSegmentedControl::CanDeselectSegment(int index) const {
        if (selectionMode == SegmentSelectionMode::Single) {
            return allowNoSelection;
        }

        if (selectionMode == SegmentSelectionMode::Toggle) {
            return true; // Always can deselect in toggle mode
        }

        // Multiple mode
        return true;
    }

    bool UltraCanvasSegmentedControl::CanSelectSegment(int index) const {
        if (!segments[index].enabled) return false;

        if (selectionMode == SegmentSelectionMode::Single) {
            return true;
        }

        return true;
    }

// ===== THE THEME =====
    SegmentedControlStyle SegmentedControlStyle::FromTheme(const UltraCanvasTheme& theme, const SegmentedControlStyle& base) {
        SegmentedControlStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.normalColor = r.raised;
        s.selectedColor = r.accent;
        s.hoverColor = r.hover;
        s.disabledColor = r.panel;
        s.normalTextColor = r.ink;
        s.selectedTextColor = r.onAccent;
        s.hoverTextColor = r.ink;
        s.disabledTextColor = r.inkFaint;
        s.borderColor = r.lineStrong;
        s.separatorColor = r.line;
        return s;
    }
} // namespace UltraCanvas
