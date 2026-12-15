// Tests/VectorPictureFixture.h
// The page the writer tests (PDF, EPS, EMF, WMF) export to check pictures
// and crops: a PNG with transparency, a JPEG, a picture cropped by a
// rectangle keyhole, one cropped by a circle and one turned by its group.
//
// Page 300 x 200 points. The PNG is 8 x 6 pixels: the left half opaque red
// (220, 20, 20), the right half blue (20, 20, 220), fully clear in the top
// three rows and half clear in the bottom three. The JPEG is 16 x 8 pixels
// of green (30, 170, 60).
//
//   PNG    (20, 20) 80 x 60      red at (40, 50), clear at (90, 30)
//   JPEG   (120, 20) 80 x 40     green at (160, 40)
//   crop   the PNG at (20, 110) 120 x 80 through the keyhole
//          (40, 120) 30 x 60     red at (55, 150); white at (30, 150)
//                                and at (100, 150), outside the keyhole
//   circle the JPEG at (160, 110) 60 x 60 through a circle of radius 25
//          about (190, 140)      green at (190, 140); white at (163, 113)
//   turned the JPEG at (240, 120) 40 x 40 turned 30 degrees about its
//          centre (260, 140)     green at (260, 140)
// Version: 1.0.0 - pictures and crops for the writer tests
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"

#include <memory>
#include <string>

namespace VectorPictureFixture {

using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;

inline const char* PngUri() {
    return "data:image/png;base64,"
           "iVBORw0KGgoAAAANSUhEUgAAAAgAAAAGCAYAAAD+Bd/7AAAAHUlEQVR4nGO4IyLyHxmLiNxhQMYMNFHQgIwpVwAAvzVOqXMMv6MAAAAASUVORK5CYII=";
}

inline const char* JpegUri() {
    return "data:image/jpeg;base64,"
           "/9j/4AAQSkZJRgABAQAAAAAAAAD/2wBDAAIBAQEBAQIBAQECAgICAgQDAgICAgUEBAMEBgUGBgYFBgYGBwkIBgcJBwYGCAsICQoK"
           "CgoKBggLDAsKDAkKCgr/2wBDAQICAgICAgUDAwUKBwYHCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoK"
           "CgoKCgoKCgr/wAARCAAIABADAREAAhEBAxEB/8QAFQABAQAAAAAAAAAAAAAAAAAAAAb/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QA"
           "FgEBAQEAAAAAAAAAAAAAAAAAAAcI/8QAFBEBAAAAAAAAAAAAAAAAAAAAAP/aAAwDAQACEQMRAD8Aj0DYLAf/2Q==";
}

inline std::shared_ptr<VectorImage> Picture(const char* uri, Rect2Dd bounds) {
    auto image = std::make_shared<VectorImage>();
    image->Source = uri;
    image->Bounds = bounds;
    return image;
}

inline std::shared_ptr<VectorDocument> BuildPictureDocument() {
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{300, 200};
    doc->Title = "Pictures and crops";
    auto layer = doc->AddLayer("Pictures");

    layer->AddChild(Picture(PngUri(), Rect2Dd{20, 20, 80, 60}));
    layer->AddChild(Picture(JpegUri(), Rect2Dd{120, 20, 80, 40}));

    auto crop = std::make_shared<VectorClipView>();
    auto keyhole = std::make_shared<VectorRect>();
    keyhole->Bounds = Rect2Dd{40, 120, 30, 60};
    keyhole->Style.Fill = Color(0, 0, 0, 255);
    crop->AddChild(keyhole);
    crop->AddChild(Picture(PngUri(), Rect2Dd{20, 110, 120, 80}));
    crop->Keyholes = 1;
    layer->AddChild(crop);

    auto round = std::make_shared<VectorClipView>();
    auto circle = std::make_shared<VectorCircle>();
    circle->Center = Point2Dd(190, 140);
    circle->Radius = 25;
    round->AddChild(circle);
    round->AddChild(Picture(JpegUri(), Rect2Dd{160, 110, 60, 60}));
    round->Keyholes = 1;
    layer->AddChild(round);

    auto turned = std::make_shared<VectorGroup>();
    turned->Transform = Matrix3x3::Translate(260, 140) * Matrix3x3::RotateDegrees(30) *
                        Matrix3x3::Translate(-260, -140);
    turned->AddChild(Picture(JpegUri(), Rect2Dd{240, 120, 40, 40}));
    layer->AddChild(turned);
    return doc;
}

}   // namespace VectorPictureFixture
