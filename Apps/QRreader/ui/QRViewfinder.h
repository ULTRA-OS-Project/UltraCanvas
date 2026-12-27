// Apps/QRreader/ui/QRViewfinder.h
// The frame a scanner app draws around what it reads: a rounded surface with
// four corner brackets, and a line that sweeps over it while it looks. On
// the start page it is around the QR code, on the other one around the
// picture. A container: what is inside is laid out as in any other.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasTimer.h"

#include <chrono>
#include <string>

namespace QRreader {

class QRViewfinder : public UltraCanvas::UltraCanvasContainer {
public:
    explicit QRViewfinder(const std::string& identifier);
    ~QRViewfinder() override;

    // A picture is held over the window: the frame lights up.
    void SetTargeted(bool targeted);
    // The scan line, moving down and up until it is turned off.
    void SetSweeping(bool sweeping);
    // The scan line down and up again, once.
    void SweepOnce();

    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    void PaintBrackets(UltraCanvas::IRenderContext* ctx) const;
    void PaintSweep(UltraCanvas::IRenderContext* ctx) const;

    bool targeted_ = false;
    bool once_ = false;
    UltraCanvas::TimerId sweepTimer_ = UltraCanvas::InvalidTimerId;
    std::chrono::steady_clock::time_point sweepStart_;
};

} // namespace QRreader
