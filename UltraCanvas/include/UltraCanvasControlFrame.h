// include/UltraCanvasControlFrame.h
// The frame a control draws around itself, one for all of them: the face, the
// border, the corners the theme gives it, and the focus line in the border's
// place while it has the keyboard. A button, a field, a dropdown and a
// spinner in one row then agree about their corners and about how strong the
// focus shows, and a changed setting reaches them all.
//
//   ControlFrame frame;
//   frame.face = style.backgroundColor;
//   frame.border = style.borderColor;
//   frame.borderWidth = style.borderWidth;
//   frame.radius = style.cornerRadius;          // ThemeRadius::Control: the theme's
//   frame.focused = IsFocused();
//   frame.focusColor = style.focusBorderColor;
//   DrawControlFrame(ctx, GetLocalBounds(), frame);
//
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_CONTROL_FRAME_H
#define ULTRACANVAS_CONTROL_FRAME_H

#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"

namespace UltraCanvas {

struct ControlFrame {
    Color face = Colors::Transparent;
    Color border = Colors::Transparent;
    float borderWidth = 1.0f;
    float radius = ThemeRadius::Control;   // or a number of 0 or more
    bool focused = false;                  // the focus line instead of the border
    Color focusColor = Colors::Transparent;
};

// How wide the focus line is: ThemeShape::focusWidth of the theme in force.
inline float FocusLineWidth() { return UltraCanvasTheme::Current().shape.focusWidth; }

// One pixel of `color` just inside the focus line of `rect`: it keeps the line
// apart from a face in the line's own colour. `corner`: the line's, in pixels.
inline void DrawFocusGap(IRenderContext* ctx, const Rect2Dd& rect, const Color& color, float corner) {
    const float width = FocusLineWidth();
    ctx->DrawFilledRectangle(Rect2Dd(rect.x + width, rect.y + width, rect.width - 2.0 * width, rect.height - 2.0 * width),
                             Colors::Transparent, 1.0f, color, corner > width ? corner - width : 0.0f);
}

// The focus line by itself, inside `rect` along its corners: for a control
// whose face is painted in several parts. `gap`: DrawFocusGap's colour, where
// one of those parts may have the line's own.
inline void DrawFocusLine(IRenderContext* ctx, const Rect2Dd& rect, const Color& color,
                          float radius = ThemeRadius::Control, const Color& gap = Colors::Transparent) {
    const float corner = ThemeCorners(radius, rect.width, rect.height);
    ctx->DrawFilledRectangle(rect, Colors::Transparent, FocusLineWidth(), color, corner);
    if (gap.a > 0) DrawFocusGap(ctx, rect, gap, corner);
}

// The frame inside `rect`: border and focus line lie within it, so nothing
// moves when the focus comes and goes and nothing is cut off at the edge. On
// a face in the line's colour - a dialog's main button - the gap shows it.
inline void DrawControlFrame(IRenderContext* ctx, const Rect2Dd& rect, const ControlFrame& frame) {
    const float radius = ThemeCorners(frame.radius, rect.width, rect.height);
    if (!frame.focused) {
        ctx->DrawFilledRectangle(rect, frame.face, frame.borderWidth, frame.border, radius);
        return;
    }
    ctx->DrawFilledRectangle(rect, frame.face, FocusLineWidth(), frame.focusColor, radius);
    if (frame.face.a > 0 && UltraCanvasTheme::Contrast(frame.face, frame.focusColor) < 1.5)
        DrawFocusGap(ctx, rect, UltraCanvasTheme::Current().roles.ground, radius);
}

} // namespace UltraCanvas

#endif // ULTRACANVAS_CONTROL_FRAME_H
