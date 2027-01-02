// Apps/UltraVerify/core/DocumentPicture.h
// The picture of an identity document, prepared on the person's own device
// before anything is sent:
//
// - it is drawn anew, no larger than it takes to read it, which leaves behind
//   what a camera writes beside a picture - the place, the device, the time;
// - what it is for ("Copy for UltraVerify") and the date go across it;
// - what the person covers - the document's number - is black in the picture
//   that is sent, not a layer over it.
//
// It is held in memory and nowhere else. The framework keeps a fitted copy of
// a large picture file in its thumbnail cache on disk, so the picture is made
// from the file's bytes here and never from its path.
//
// The website does the same (Server/UltraStorePortal/ultrastore_portal/static/
// portal/picture.js), and the service makes the picture anew once more.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_DOCUMENTPICTURE_H
#define ULTRAVERIFY_DOCUMENTPICTURE_H

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRenderContext.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraVerify {

inline constexpr int kPictureSide = 2400;      // the longer side of what is sent, at most
inline constexpr int kPictureLeast = 400;      // and the shorter one at least: the service refuses less
inline constexpr double kCoverLeast = 12;      // what is narrower is a click that slipped, no cover

class DocumentPicture {
public:
    // Null, with `error` for the person, for bytes that are no picture to read.
    static std::shared_ptr<DocumentPicture> FromBytes(const std::vector<uint8_t>& bytes, std::string& error);
    static std::shared_ptr<DocumentPicture> FromPixels(std::shared_ptr<UltraCanvas::UCPixmap> pixels);

    int Width() const { return width_; }
    int Height() const { return height_; }

    // The covers, in the picture's pixels.
    const std::vector<UltraCanvas::Rect2Dd>& Covers() const { return covers_; }
    bool AddCover(const UltraCanvas::Rect2Dd& cover);   // cut to the picture; false when too little of it is left
    void ChangeLast(double dx, double dy, double dw, double dh);
    void RemoveLast();

    void SetStamp(const std::string& stamp) { stamp_ = stamp; }

    // As it will be sent, into `where`; `drawing` is a cover still being drawn.
    void Draw(UltraCanvas::IRenderContext& ctx, const UltraCanvas::Rect2Dd& where, const UltraCanvas::Rect2Dd* drawing = nullptr) const;
    // What is sent: a JPEG. Empty with `error` when it could not be made.
    std::string Jpeg(std::string& error) const;

private:
    std::shared_ptr<UltraCanvas::UCPixmap> pixels_;
    int width_ = 0, height_ = 0;
    std::vector<UltraCanvas::Rect2Dd> covers_;
    std::string stamp_;
};

} // namespace UltraVerify

#endif // ULTRAVERIFY_DOCUMENTPICTURE_H
