// UltraCanvas/Plugins/Vector/UltraCanvasVectorPictures.cpp
// A picture's bytes and pixels, and a keyhole's outline, for the Vector
// plugin's writers - see the header.
// Version: 1.0.0 - PictureBytes, DecodePicture, JpegSize, PictureDib, Ascii85, OutlineSegs, TurnPicture
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasVectorPictures.h"
#include "UltraCanvasTextUtils.h"     // Base64Decode
#include "UltraCanvasImage.h"         // UCImage
#include "UltraCanvasFileLoader.h"    // LoadFile: a picture kept as a path

#include <algorithm>
#include <cmath>

namespace UltraCanvas {
namespace VectorConverter {

using namespace VectorStorage;
using namespace PathOps;

bool PictureBytes(const VectorImage& image, std::vector<uint8_t>& bytes, std::string& mime) {
    bytes = image.EmbeddedData;
    mime = image.MimeType;
    if (bytes.empty() && image.Source.compare(0, 5, "data:") == 0) {
        const size_t comma = image.Source.find(',');
        if (comma != std::string::npos && image.Source.find(";base64") < comma) {
            bytes = Base64Decode(image.Source.substr(comma + 1));
            if (mime.empty()) mime = image.Source.substr(5, image.Source.find_first_of(";,", 5) - 5);
        }
    } else if (bytes.empty() && !image.Source.empty()) {
        const auto r = UltraCanvasFileLoader::LoadFile(image.Source);
        if (r.success) bytes = r.bytes;
    }
    return !bytes.empty();
}

bool IsJpeg(const std::vector<uint8_t>& bytes, const std::string& mime) {
    return mime == "image/jpeg" || (bytes.size() > 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF);
}

bool JpegSize(const std::vector<uint8_t>& bytes, int& width, int& height, int& components) {
    size_t i = 2;
    while (i + 4 <= bytes.size()) {
        if (bytes[i] != 0xFF) return false;
        const uint8_t marker = bytes[i + 1];
        if (marker == 0xFF) { ++i; continue; }   // fill byte
        if (marker == 0xD8 || (marker >= 0xD0 && marker <= 0xD7) || marker == 0x01) { i += 2; continue; }
        const size_t length = (static_cast<size_t>(bytes[i + 2]) << 8) | bytes[i + 3];
        // A frame header: SOF0..SOF15 but DHT (C4), JPG (C8) and DAC (CC).
        if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
            if (i + 10 > bytes.size()) return false;
            height = (bytes[i + 5] << 8) | bytes[i + 6];
            width = (bytes[i + 7] << 8) | bytes[i + 8];
            components = bytes[i + 9];
            return width > 0 && height > 0;
        }
        if (marker == 0xD9 || marker == 0xDA) return false;   // the end, or the scan, before a frame
        i += 2 + length;
    }
    return false;
}

bool DecodePicture(const std::vector<uint8_t>& bytes, PicturePixels& out) {
    if (bytes.empty()) return false;
    auto decoded = UCImage::LoadFromMemory(bytes);
    auto pm = decoded ? decoded->GetPixmap() : nullptr;
    if (!pm || !pm->IsValid()) return false;
    out.width = pm->GetWidth();
    out.height = pm->GetHeight();
    if (out.width <= 0 || out.height <= 0) return false;
    out.rgba.resize(static_cast<size_t>(out.width) * out.height * 4);
    out.opaque = true;
    uint8_t* o = out.rgba.data();
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x, o += 4) {
            const uint32_t px = pm->GetPixel(x, y);   // premultiplied ARGB
            const uint32_t a = px >> 24;
            o[3] = static_cast<uint8_t>(a);
            if (a != 255) out.opaque = false;
            if (a == 0) { o[0] = o[1] = o[2] = 0; continue; }
            o[0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((px >> 16) & 0xFF) * 255 / a));
            o[1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((px >> 8) & 0xFF) * 255 / a));
            o[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (px & 0xFF) * 255 / a));
        }
    return true;
}

void TurnPicture(const PicturePixels& picture, const Rect2Dd& bounds, const Matrix3x3& transform,
                 PicturePixels& turned, Rect2Dd& box, int mostSide) {
    const Point2Dd corners[4] = {
        transform.Transform(Point2Dd(bounds.x, bounds.y)),
        transform.Transform(Point2Dd(bounds.x + bounds.width, bounds.y)),
        transform.Transform(Point2Dd(bounds.x + bounds.width, bounds.y + bounds.height)),
        transform.Transform(Point2Dd(bounds.x, bounds.y + bounds.height))};
    double x0 = corners[0].x, y0 = corners[0].y, x1 = x0, y1 = y0;
    for (const auto& c : corners) {
        x0 = std::min(x0, c.x); x1 = std::max(x1, c.x);
        y0 = std::min(y0, c.y); y1 = std::max(y1, c.y);
    }
    box = Rect2Dd(x0, y0, x1 - x0, y1 - y0);
    // Pixels per page unit: the picture's own, along its sharper side, but
    // at least two (144 dpi) so the turned edges stay smooth.
    const double across = std::hypot(corners[1].x - corners[0].x, corners[1].y - corners[0].y);
    const double down = std::hypot(corners[3].x - corners[0].x, corners[3].y - corners[0].y);
    double density = std::max(across > 0 ? picture.width / across : 1.0, down > 0 ? picture.height / down : 1.0);
    if (!(density > 0) || !std::isfinite(density)) density = 1.0;
    density = std::max(density, 2.0);
    density = std::min(density, mostSide / std::max({box.width, box.height, 1e-9}));
    turned.width = std::max(1, static_cast<int>(std::ceil(box.width * density)));
    turned.height = std::max(1, static_cast<int>(std::ceil(box.height * density)));
    turned.rgba.assign(static_cast<size_t>(turned.width) * turned.height * 4, 0);
    turned.opaque = false;
    if (picture.width <= 0 || picture.height <= 0 || std::fabs(transform.Determinant()) < 1e-12) return;

    const Matrix3x3 back = transform.Inverse();
    const double toU = picture.width / bounds.width, toV = picture.height / bounds.height;
    const double stepX = box.width / turned.width, stepY = box.height / turned.height;
    auto at = [&](int x, int y) {
        x = std::clamp(x, 0, picture.width - 1);
        y = std::clamp(y, 0, picture.height - 1);
        return picture.rgba.data() + (static_cast<size_t>(y) * picture.width + x) * 4;
    };
    uint8_t* o = turned.rgba.data();
    for (int j = 0; j < turned.height; ++j)
        for (int i = 0; i < turned.width; ++i, o += 4) {
            const Point2Dd q = back.Transform(Point2Dd(box.x + (i + 0.5) * stepX, box.y + (j + 0.5) * stepY));
            const double u = (q.x - bounds.x) * toU - 0.5, v = (q.y - bounds.y) * toV - 0.5;
            if (u < -0.5 || v < -0.5 || u > picture.width - 0.5 || v > picture.height - 0.5) continue;
            const int ux = static_cast<int>(std::floor(u)), vy = static_cast<int>(std::floor(v));
            const double fx = u - ux, fy = v - vy;
            const uint8_t* p[4] = {at(ux, vy), at(ux + 1, vy), at(ux, vy + 1), at(ux + 1, vy + 1)};
            const double w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
            double sum[4] = {0, 0, 0, 0};   // premultiplied, so a clear neighbour lends no colour
            for (int k = 0; k < 4; ++k) {
                const double a = p[k][3] * w[k];
                sum[0] += p[k][0] * a; sum[1] += p[k][1] * a; sum[2] += p[k][2] * a; sum[3] += a;
            }
            if (sum[3] <= 0) continue;
            for (int c = 0; c < 3; ++c) o[c] = static_cast<uint8_t>(std::clamp(std::lround(sum[c] / sum[3]), 0L, 255L));
            o[3] = static_cast<uint8_t>(std::clamp(std::lround(sum[3]), 0L, 255L));
        }
}

void PictureDib(const PicturePixels& pixels, bool alpha, double opacity,
                std::vector<uint8_t>& header, std::vector<uint8_t>& bits) {
    const int w = pixels.width, h = pixels.height;
    const int bytesPerPixel = alpha ? 4 : 3;
    const size_t stride = (static_cast<size_t>(w) * bytesPerPixel + 3) & ~static_cast<size_t>(3);
    auto u32 = [&](uint32_t v) { for (int k = 0; k < 4; ++k) header.push_back(static_cast<uint8_t>(v >> (8 * k))); };
    auto u16 = [&](uint16_t v) { header.push_back(static_cast<uint8_t>(v)); header.push_back(static_cast<uint8_t>(v >> 8)); };
    header.clear();
    u32(40);
    u32(static_cast<uint32_t>(w));
    u32(static_cast<uint32_t>(h));              // positive: bottom-up
    u16(1);
    u16(static_cast<uint16_t>(bytesPerPixel * 8));
    u32(0);                                     // BI_RGB
    u32(static_cast<uint32_t>(stride * h));
    u32(2835); u32(2835);                       // 72 dpi
    u32(0); u32(0);
    bits.assign(stride * h, 0);
    opacity = std::clamp(opacity, 0.0, 1.0);
    for (int y = 0; y < h; ++y) {
        uint8_t* row = bits.data() + static_cast<size_t>(h - 1 - y) * stride;
        const uint8_t* in = pixels.rgba.data() + static_cast<size_t>(y) * w * 4;
        for (int x = 0; x < w; ++x, in += 4) {
            uint8_t* o = row + static_cast<size_t>(x) * bytesPerPixel;
            if (alpha) {
                const uint32_t a = in[3];
                o[0] = static_cast<uint8_t>(in[2] * a / 255);
                o[1] = static_cast<uint8_t>(in[1] * a / 255);
                o[2] = static_cast<uint8_t>(in[0] * a / 255);
                o[3] = static_cast<uint8_t>(a);
            } else {
                const double a = in[3] / 255.0 * opacity;
                o[0] = static_cast<uint8_t>(std::lround(in[2] * a + 255.0 * (1.0 - a)));
                o[1] = static_cast<uint8_t>(std::lround(in[1] * a + 255.0 * (1.0 - a)));
                o[2] = static_cast<uint8_t>(std::lround(in[0] * a + 255.0 * (1.0 - a)));
            }
        }
    }
}

std::string Ascii85(const uint8_t* data, size_t size) {
    std::string out;
    out.reserve(size * 5 / 4 + size / 64 + 8);
    size_t column = 0;
    auto put = [&](char c) {
        if (column == 0 && c == '%') { out.push_back(' '); ++column; }
        out.push_back(c);
        if (++column >= 72) { out.push_back('\n'); column = 0; }
    };
    for (size_t i = 0; i < size; i += 4) {
        const size_t n = std::min<size_t>(4, size - i);
        uint32_t v = 0;
        for (size_t k = 0; k < 4; ++k) v = (v << 8) | (k < n ? data[i + k] : 0);
        if (n == 4 && v == 0) { put('z'); continue; }
        char group[5];
        for (int k = 4; k >= 0; --k) { group[k] = static_cast<char>('!' + v % 85); v /= 85; }
        for (size_t k = 0; k < n + 1; ++k) put(group[k]);
    }
    if (column + 2 > 72) out.push_back('\n');
    out += "~>";
    return out;
}

std::vector<FlatSeg> OutlineSegs(const VectorElement& e) {
    switch (e.Type) {
        case VectorElementType::Rectangle:
        case VectorElementType::RoundedRectangle: {
            const auto& r = static_cast<const VectorRect&>(e);
            double rx = std::min<double>(r.RadiusX, r.Bounds.width / 2);
            double ry = std::min<double>(r.RadiusY, r.Bounds.height / 2);
            if (rx <= 0 && ry > 0) rx = ry;
            if (ry <= 0 && rx > 0) ry = rx;
            return rx > 0 ? RoundedRectSegs(r.Bounds, rx, ry) : RectSegs(r.Bounds);
        }
        case VectorElementType::Circle: {
            const auto& c = static_cast<const VectorCircle&>(e);
            return EllipseSegs(c.Center, c.Radius, c.Radius);
        }
        case VectorElementType::Ellipse: {
            const auto& el = static_cast<const VectorEllipse&>(e);
            return EllipseSegs(el.Center, el.RadiusX, el.RadiusY);
        }
        case VectorElementType::Line: {
            const auto& ln = static_cast<const VectorLine&>(e);
            return {{FlatSeg::Move, {ln.Start}, false}, {FlatSeg::Line, {ln.End}, false}};
        }
        case VectorElementType::Polyline:
        case VectorElementType::Polygon: {
            const auto& pts = e.Type == VectorElementType::Polygon ? static_cast<const VectorPolygon&>(e).Points
                                                                   : static_cast<const VectorPolyline&>(e).Points;
            std::vector<FlatSeg> segs;
            for (size_t i = 0; i < pts.size(); ++i) segs.push_back({i == 0 ? FlatSeg::Move : FlatSeg::Line, {pts[i]}, false});
            if (!segs.empty()) segs.back().closeAfter = true;
            return segs;
        }
        case VectorElementType::Path:
            return NormalizePath(static_cast<const VectorPath&>(e).Path);
        default:
            return {};
    }
}

} // namespace VectorConverter
} // namespace UltraCanvas
