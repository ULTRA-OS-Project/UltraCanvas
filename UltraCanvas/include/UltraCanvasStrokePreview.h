// include/UltraCanvasStrokePreview.h
// A sample of a line as it will be drawn: a stroke of a given width in
// screen pixels across a small field, in the line's colour. A drawing
// program puts one beside its line width field and hands it the width at the
// view's zoom, so 0.25 pt at 400 % shows one pixel wide and 8 pt at 25 % two;
// a width below one pixel is drawn as thin as it is (antialiased), as the
// drawing shows it.
//
// doc-check: std::shared_ptr<UltraCanvasContainer> row; double zoom; Color lineColour;
// doc-check: example
//   auto preview = CreateStrokePreview("LineWidthPreview", 60, 24);
//   preview->SetStrokeWidth(2.0f * static_cast<float>(zoom));   // 2 pt at the view's zoom
//   preview->SetStrokeColor(lineColour);
//   row->AddChild(preview);
//
// A width wider than the field is drawn as wide as the field, and the field
// says so with a small "+" at its right end. It takes no events and no
// focus.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"

#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasStrokePreview : public UltraCanvasUIElement {
    public:
        UltraCanvasStrokePreview(const std::string& identifier, float x, float y, float w, float h);

        // The line's width in screen pixels (the document width times the
        // zoom); at least 0.
        void SetStrokeWidth(float px);
        float GetStrokeWidth() const { return strokeWidth; }

        void SetStrokeColor(const Color& c);
        const Color& GetStrokeColor() const { return strokeColor; }

        // The field behind the line (the page's white by default) and its
        // frame; a transparent frame draws none.
        void SetFieldColors(const Color& field, const Color& frame);
        const Color& GetFieldColor() const { return fieldColor; }
        const Color& GetFrameColor() const { return frameColor; }

        // Decoration only: never hit-tested, never focused.
        bool Contains(const Point2Df& /*point*/) override { return false; }
        bool AcceptsFocus() const override { return false; }

        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    private:
        float strokeWidth = 1.0f;
        Color strokeColor{0, 0, 0, 255};
        Color fieldColor{255, 255, 255, 255};
        Color frameColor{180, 180, 180, 255};
    };

    inline std::shared_ptr<UltraCanvasStrokePreview> CreateStrokePreview(const std::string& identifier,
                                                                         float w, float h) {
        return std::make_shared<UltraCanvasStrokePreview>(identifier, 0, 0, w, h);
    }

} // namespace UltraCanvas
