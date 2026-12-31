// include/UltraCanvasReferencePointPicker.h
// Reference point picker: a 3 x 3 grid of points standing for the corners,
// edge midpoints and centre of a box. A drawing program's transform bar uses
// it to say which point of the selection stays put when it is moved, scaled,
// rotated or sheared, and which point the X / Y fields show.
//
// Click a point, or move between them with the arrow keys; Home picks the
// centre.
//
// A point that is none of the nine - a rotation centre dragged somewhere
// else - is shown as a free point: a ring in its direction across the grid,
// kept inside the frame (SetFreePoint).
//
// Version: 1.3.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.2.0 - ReferencePointPickerStyle::FromTheme, ApplyTheme: the picker follows the theme; a SetStyle by
//                  hand stops the following
// Version: 1.1.0 - SetFreePoint: a point off the nine, drawn as a ring kept inside the frame
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include <string>
#include <memory>
#include <functional>
#include <optional>

namespace UltraCanvas {

// The nine points, row by row from the top left.
    enum class ReferencePoint {
        TopLeft, TopCentre, TopRight,
        MiddleLeft, Centre, MiddleRight,
        BottomLeft, BottomCentre, BottomRight
    };

    // Where the point lies across a box, as fractions of its width and
    // height: 0, 0.5 or 1 (TopLeft is 0, 0; BottomRight 1, 1).
    Point2Dd ReferencePointFraction(ReferencePoint point);
    // The point itself in `box`.
    Point2Dd ReferencePointIn(ReferencePoint point, const Rect2Dd& box);
    // "Top left", "Centre", ...
    const char* ReferencePointName(ReferencePoint point);

    struct ReferencePointPickerStyle {
        Color frameColor        = Color(150, 150, 156);
        Color backgroundColor   = Color(255, 255, 255);
        Color pointColor        = Color(150, 150, 156);   // the eight points not picked
        Color hoverColor        = Color(90, 90, 96);
        Color selectedColor     = Color(0, 120, 215);
        Color focusColor        = Color(0, 120, 215);
        Color disabledColor     = Color(200, 200, 204);
        float frameWidth        = 1.0f;
        float cornerRadius      = ThemeRadius::Mark;   // or a number of pixels
        float pointSize         = 5.0f;    // side of a point's square
        float selectedPointSize = 7.0f;

        // The theme's roles over a base's own metrics: the well with the
        // control border, faint ink for the points not picked, muted ink
        // hovered, the accent picked, the focus ring, a hairline disabled
        static ReferencePointPickerStyle FromTheme(const UltraCanvasTheme& theme, const ReferencePointPickerStyle& base);
        static ReferencePointPickerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ReferencePointPickerStyle()); }
        static ReferencePointPickerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

    class UltraCanvasReferencePointPicker : public UltraCanvasUIElement {
    private:
        ReferencePoint point = ReferencePoint::Centre;
        std::optional<Point2Dd> freePoint;   // fractions of the box; none: one of the nine
        int hovered = -1;   // index of the point under the pointer, -1 none
        ReferencePointPickerStyle style;

    public:
        UltraCanvasReferencePointPicker(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasReferencePointPicker(const std::string& identifier, float w, float h)
            : UltraCanvasReferencePointPicker(identifier, -1, -1, w, h) {}
        explicit UltraCanvasReferencePointPicker(const std::string& identifier)
            : UltraCanvasReferencePointPicker(identifier, -1, -1, -1, -1) {}

        // Picks `p` (and clears a free point); `runCallback` fires
        // onPointChanged when it changes.
        void SetPoint(ReferencePoint p, bool runCallback = false);
        ReferencePoint GetPoint() const { return point; }
        // A point that is none of the nine, as fractions of the box's width
        // and height (0, 0 top left; 1, 1 bottom right; outside 0..1 when it
        // lies outside the box). None of the nine is lit while it is set; it
        // is drawn as a ring in its direction, clamped to the frame, so a
        // point far outside still shows which way it lies. A click on one
        // of the nine clears it; nullopt clears it too. Fires no callback.
        void SetFreePoint(const std::optional<Point2Dd>& fraction);
        const std::optional<Point2Dd>& GetFreePoint() const { return freePoint; }
        bool HasFreePoint() const { return freePoint.has_value(); }

        ReferencePointPickerStyle& GetStyle() { return style; }
        const ReferencePointPickerStyle& GetStyle() const { return style; }
        void SetStyle(const ReferencePointPickerStyle& s) { StyleSetByHand(); style = s; RequestRedraw(); }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(ReferencePointPickerStyle::FromTheme(theme, style)); }

        // ===== ACCESSIBILITY =====
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Group; }
        std::string GetAccessibleValueText() const override { return freePoint ? "Free point" : ReferencePointName(point); }

        // ===== OVERRIDES =====
        bool AcceptsFocus() const override { return true; }
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;

        // The point the user picked.
        std::function<void(ReferencePoint)> onPointChanged;

    private:
        Rect2Df GridRect() const;             // element-local square holding the points
        Point2Df PointCentre(int index) const;
        int PointAt(const Point2Df& local) const;
        bool HandleKeyDown(const UCEvent& event);
    };

    inline std::shared_ptr<UltraCanvasReferencePointPicker> CreateReferencePointPicker(
            const std::string& identifier, float x, float y, float w, float h,
            ReferencePoint point = ReferencePoint::Centre) {
        auto picker = std::make_shared<UltraCanvasReferencePointPicker>(identifier, x, y, w, h);
        picker->SetPoint(point);
        return picker;
    }

} // namespace UltraCanvas
