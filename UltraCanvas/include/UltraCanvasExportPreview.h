// include/UltraCanvasExportPreview.h
// What a picture will look like in the file it is about to be saved as: a
// square part of it enlarged, and left of that a small map of the whole
// picture with a frame round the part. Drag the frame - or the enlarged part
// itself, or use the arrow keys - to look elsewhere; the list under the map
// says how much the part is enlarged, 1 to 5 times.
//
// What it shows is no simulation: the picture is written with the image
// writer's own options for the settings given, to a temporary file, and that
// file is read back. So a low quality shows its blocks, a palette its bands,
// a JPEG its white ground. The work runs on a thread; the part shown is
// written first, on its own, so a change is seen quickly even where the whole
// file takes long, and then the whole file, which also gives its size.
//
// The save settings dialog (UltraCanvasFileLoader::ShowSaveSettingsDialog)
// has one beside its controls whenever the picture's pixels are given.
//
// doc-check: std::shared_ptr<UltraCanvasContainer> row; std::shared_ptr<VectorStorage::VectorDocument> drawing;
// doc-check: example
//   FileSavePicture picture;
//   picture.width = 794;
//   picture.height = 1123;
//   picture.drawing = true;
//   picture.pixels = UltraCanvasFileLoader::DrawingPixels(drawing);
//   auto preview = CreateExportPreview("ExportPreview", 432, 260);
//   preview->SetPicture(picture);
//   preview->ShowExport(UltraCanvasFileLoader::GetSaveSettings("webp"), FileSaveImageSize());
//   row->AddChild(preview);
//
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasFileSaveSettings.h"
#include "UltraCanvasImage.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

    enum class ExportPreviewState {
        Empty,      // nothing asked for yet
        Updating,   // the settings changed; the enlarged part may be there already
        Ready,      // shows the export; GetFileSize() where the whole file was written
        Failed      // no preview: GetFailureText() says why
    };

    class UltraCanvasExportPreview : public UltraCanvasContainer {
    public:
        UltraCanvasExportPreview(const std::string& identifier, float x, float y, float w, float h);
        ~UltraCanvasExportPreview() override;

        // Whether a file of this type can be previewed: this build writes it
        // and reads it back. Without that there is nothing to show.
        static bool CanPreview(const std::string& extensionOrPath);

        // The picture: its size and its pixels (FileSavePicture::pixels).
        void SetPicture(const FileSavePicture& picture);
        // Shows it as `settings` (their format, FileSaveSettings::format) would
        // write it at `size`. Called on every change of a control: a moment
        // later, once they rest, the preview is made, on a thread.
        void ShowExport(const FileSaveSettings& settings, const FileSaveImageSize& size);

        ExportPreviewState GetState() const;
        // The bytes the file takes, or 0 while that is not known - also when
        // writing the whole file only to learn it would take too long.
        uint64_t GetFileSize() const;
        // Why there is no preview (Failed), in the reader's language.
        const std::string& GetFailureText() const;
        std::function<void()> onStateChanged;

        // How much the part is enlarged, 1 to 5: 2, as it starts, is two
        // screen pixels for one of the picture's. The list under the map sets
        // it too.
        static constexpr int kMostZoom = 5;
        void SetZoom(int factor);
        int GetZoom() const;

        // The size of the zoom list's text; the theme's body size unless set.
        void SetFontSize(float size);

        // The part shown, in pixels of the exported picture.
        Rect2Dd GetVisibleArea() const;
        void SetVisibleAreaCenter(const Point2Dd& center);
        std::function<void(const Rect2Dd&)> onVisibleAreaChanged;

        // The exported pixels shown, and where they lie in the exported
        // picture; null before the first ones are there.
        std::shared_ptr<UCPixmap> GetExportedPixels(Rect2Di* area = nullptr) const;

        // Where the enlarged part and the map's picture are drawn, in the
        // element's own coordinates.
        Rect2Dd GetZoomBounds() const;
        Rect2Dd GetMapBounds() const;

        // Waits for the previews still being made, in any element: the
        // application does it before the image library shuts down.
        static void FinishBackgroundWork();

        // ===== OVERRIDES =====
        bool AcceptsFocus() const override { return true; }
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Group; }
        bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

    inline std::shared_ptr<UltraCanvasExportPreview> CreateExportPreview(const std::string& identifier,
                                                                         float w, float h) {
        return std::make_shared<UltraCanvasExportPreview>(identifier, 0, 0, w, h);
    }

} // namespace UltraCanvas
