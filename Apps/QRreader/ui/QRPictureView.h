// Apps/QRreader/ui/QRPictureView.h
// The opened picture with the codes found in it outlined: the framework's
// zoom and pan view (wheel, drag, double-click), and over it a frame around
// each code - numbered, when there are several, as the cards beside it are.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasImageViewer.h"

#include <string>
#include <vector>

namespace QRreader {

// A code's corners in the picture's pixels, and the number of its card.
struct QRPictureMark {
    std::vector<UltraCanvas::Point2Df> corners;
    int number = 0;                 // 0: no number is drawn
};

class QRPictureView : public UltraCanvas::UltraCanvasZoomPanImage {
public:
    explicit QRPictureView(const std::string& identifier);

    // Another picture; the marks of the one before go with it.
    void ShowPicture(std::shared_ptr<UltraCanvas::UCImage> picture, bool sharpPixels);
    void SetMarks(std::vector<QRPictureMark> marks);

    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    std::shared_ptr<UltraCanvas::UCImage> picture_;
    std::vector<QRPictureMark> marks_;
};

} // namespace QRreader
