// Apps/UltraVerify/core/DocumentPicture.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "DocumentPicture.h"

#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

#include <algorithm>
#include <cmath>
#include <exception>

using namespace UltraCanvas;

namespace UltraVerify {

std::shared_ptr<DocumentPicture> DocumentPicture::FromBytes(const std::vector<uint8_t>& bytes, std::string& error) {
    const UCImagePtr image = UCImage::LoadFromMemory(bytes.data(), bytes.size());
    if (!image || !image->IsValid() || image->GetWidth() <= 0 || image->GetHeight() <= 0) {
        error = Tr("That is no picture this program can open.");
        return nullptr;
    }
    const double scale = std::min(1.0, static_cast<double>(kPictureSide) / std::max(image->GetWidth(), image->GetHeight()));
    const int w = std::max(1, static_cast<int>(std::lround(image->GetWidth() * scale)));
    const int h = std::max(1, static_cast<int>(std::lround(image->GetHeight() * scale)));
    if (std::min(w, h) < kPictureLeast) {
        error = Tr("The picture is too small to read.");
        return nullptr;
    }
    // CreatePixmap and not GetPixmap: what it makes is kept in no cache.
    auto out = FromPixels(image->CreatePixmap(w, h, ImageFitMode::Contain, 1.0f));
    if (!out) error = Tr("That is no picture this program can open.");
    return out;
}

std::shared_ptr<DocumentPicture> DocumentPicture::FromPixels(std::shared_ptr<UCPixmap> pixels) {
    if (!pixels || !pixels->IsValid()) return nullptr;
    auto out = std::make_shared<DocumentPicture>();
    out->width_ = pixels->GetWidth();
    out->height_ = pixels->GetHeight();
    out->pixels_ = std::move(pixels);
    return out;
}

bool DocumentPicture::AddCover(const Rect2Dd& cover) {
    const double left = std::clamp(cover.x, 0.0, static_cast<double>(width_)), top = std::clamp(cover.y, 0.0, static_cast<double>(height_));
    const double right = std::clamp(cover.x + cover.width, 0.0, static_cast<double>(width_));
    const double bottom = std::clamp(cover.y + cover.height, 0.0, static_cast<double>(height_));
    if (right - left < kCoverLeast || bottom - top < kCoverLeast) return false;
    covers_.emplace_back(left, top, right - left, bottom - top);
    return true;
}

void DocumentPicture::ChangeLast(double dx, double dy, double dw, double dh) {
    if (covers_.empty()) return;
    Rect2Dd& last = covers_.back();
    last.width = std::clamp(last.width + dw, kCoverLeast, static_cast<double>(width_));
    last.height = std::clamp(last.height + dh, kCoverLeast, static_cast<double>(height_));
    last.x = std::clamp(last.x + dx, 0.0, width_ - last.width);
    last.y = std::clamp(last.y + dy, 0.0, height_ - last.height);
}

void DocumentPicture::RemoveLast() {
    if (!covers_.empty()) covers_.pop_back();
}

void DocumentPicture::Draw(IRenderContext& ctx, const Rect2Dd& where, const Rect2Dd* drawing) const {
    if (!pixels_ || where.width <= 0 || where.height <= 0) return;
    ctx.PushState();
    ctx.Translate(where.x, where.y);
    ctx.Scale(where.width / width_, where.height / height_);
    const Rect2Dd whole(0, 0, width_, height_);
    ctx.ClipRect(whole);
    ctx.DrawPixmap(*pixels_, whole, ImageFitMode::Fill);

    // What it is a copy for, three times across it, along half of its diagonal.
    if (!stamp_.empty()) {
        const double size = std::max(18.0, std::round(width_ / 22.0));
        FontStyle font = UltraCanvasTheme::Current().Font(ThemeTextRole::Body);
        font.fontSize = static_cast<float>(size);
        font.fontWeight = FontWeight::Bold;
        ctx.PushState();
        ctx.Translate(width_ / 2.0, height_ / 2.0);
        ctx.Rotate(-std::atan2(static_cast<double>(height_), static_cast<double>(width_)) / 2.0);
        ctx.SetFontStyle(font);
        Size2Di text = ctx.GetTextLineDimensions(stamp_);
        if (const double room = width_ * 0.75; text.width > room) {      // whole on the picture, whatever the font
            font.fontSize = static_cast<float>(size * room / text.width);
            ctx.SetFontStyle(font);
            text = ctx.GetTextLineDimensions(stamp_);
        }
        for (int row = -1; row <= 1; ++row) {
            const Point2Dd at(-text.width / 2.0, row * height_ / 3.0 - text.height / 2.0);
            ctx.ClearPath();
            ctx.AppendTextPath(stamp_, at);
            ctx.SetStrokePaint(Color(255, 255, 255, 140));
            ctx.SetStrokeWidth(std::max(2.0, size / 9.0));
            ctx.StrokePathPreserve();
            ctx.SetFillPaint(Color(160, 0, 0, 140));
            ctx.Fill();
        }
        ctx.PopState();
    }

    ctx.SetFillPaint(Colors::Black);
    for (const Rect2Dd& cover : covers_) ctx.FillRectangle(cover);
    if (drawing) ctx.FillRectangle(*drawing);
    ctx.PopState();
}

std::string DocumentPicture::Jpeg(std::string& error) const {
#ifdef HAS_LIBVIPS
    UCPixmap sheet;
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(width_, height_), nullptr);
    if (ctx && sheet.Init(width_, height_)) {
        ctx->Clear(Colors::White);
        Draw(*ctx, Rect2Dd(0, 0, width_, height_));
        ctx->FlushToSurface(sheet.GetSurface(), Point2Dd(0, 0));
        sheet.MarkDirty();
        sheet.Flush();
        if (const uint32_t* from = sheet.GetPixelData()) {
            std::vector<uint8_t> rgb;
            rgb.reserve(static_cast<size_t>(width_) * height_ * 3);
            for (int y = 0; y < height_; ++y) {
                const uint32_t* row = from + static_cast<size_t>(y) * sheet.GetRawWidth();
                for (int x = 0; x < width_; ++x) {
                    rgb.push_back(static_cast<uint8_t>(row[x] >> 16));
                    rgb.push_back(static_cast<uint8_t>(row[x] >> 8));
                    rgb.push_back(static_cast<uint8_t>(row[x]));
                }
            }
            try {
                const PixelFX::PFXImage picture = PixelFX::Conversion::FromMemory(rgb.data(), width_, height_, 3, PixelFX::BandFormat::FmtUChar);
                const std::vector<uint8_t> jpeg = PixelFX::FileIO::SaveToBuffer(picture, ".jpg[Q=90]");
                return std::string(jpeg.begin(), jpeg.end());
            } catch (const std::exception&) {
                // said below
            }
        }
    }
#endif
    error = Tr("The picture could not be made.");
    return {};
}

} // namespace UltraVerify
