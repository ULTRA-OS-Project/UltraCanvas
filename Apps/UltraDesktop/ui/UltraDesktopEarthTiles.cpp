// Apps/UltraDesktop/ui/UltraDesktopEarthTiles.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEarthTiles.h"

#include "UltraCanvasMapView.h"   // WebMercator
#include "PixelFX/PixelFX.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr int kTile = WebMercator::kTileSize;

constexpr int kChannels = 3;

// How much of which pixels of a line go into one pixel of another.
struct Share {
    int first = 0;
    std::vector<float> weights;
};

// The pixel between `from` and `to` of a line of `count`: the nearest ones by
// their distance from its middle, over as many as it covers, so that a
// picture made smaller does not flicker and one made larger has no steps.
Share ShareOf(double from, double to, int count) {
    const double middle = (from + to) / 2;
    const double reach = std::max(1.0, to - from);
    Share share;
    share.first = std::clamp(static_cast<int>(std::floor(middle - reach)), 0, count - 1);
    const int last = std::clamp(static_cast<int>(std::ceil(middle + reach)), share.first, count - 1);
    float sum = 0;
    for (int i = share.first; i <= last; ++i) {
        const float weight = static_cast<float>(std::max(0.0, 1.0 - std::fabs(i + 0.5 - middle) / reach));
        share.weights.push_back(weight);
        sum += weight;
    }
    if (sum <= 0) {   // outside the line: its end
        share.weights.assign(1, 1.0f);
        share.first = middle < 0 ? 0 : count - 1;
        return share;
    }
    for (float& weight : share.weights) weight /= sum;
    return share;
}

uint8_t Rounded(float value) { return static_cast<uint8_t>(std::clamp(std::lround(value), 0L, 255L)); }

} // namespace

EarthTiles EarthTilesOf(const EarthView::Area& area, int width) {
    EarthTiles tiles;
    if (area.Empty() || width <= 0) return tiles;
    // A little less than the picture's own pixels is not seen, and the next
    // level is four times as many tiles.
    constexpr double kEnough = 0.85;
    const double wanted = width / (area.east - area.west) * 360.0 * kEnough;
    tiles.zoom = kEarthTilesFrom;
    while (tiles.zoom < kEarthTilesTo && kTile * std::pow(2.0, tiles.zoom) < wanted) ++tiles.zoom;
    const Point2Dd from = WebMercator::ToWorld(GeoPoint{area.north, area.west}, tiles.zoom);
    const Point2Dd to = WebMercator::ToWorld(GeoPoint{area.south, area.east}, tiles.zoom);
    tiles.column = static_cast<int>(std::floor(from.x / kTile));
    tiles.row = static_cast<int>(std::floor(from.y / kTile));
    tiles.across = static_cast<int>(std::ceil(to.x / kTile)) - tiles.column;
    tiles.down = static_cast<int>(std::ceil(to.y / kTile)) - tiles.row;
    return tiles;
}

std::string EarthPictureOfTiles(const EarthTiles& where, const std::vector<std::string>& tiles,
                                const EarthView::Area& area, int width, int height) {
    if (where.Count() == 0 || tiles.size() != where.Count() || area.Empty() || width <= 0 || height <= 0) return {};
    const double left = static_cast<double>(where.column) * kTile;
    const double top = static_cast<double>(where.row) * kTile;
    const auto lineOf = [&](double latitude) {
        return WebMercator::ToWorld(GeoPoint{latitude, area.west}, where.zoom).y - top;
    };
    const auto columnOf = [&](double longitude) {
        return WebMercator::ToWorld(GeoPoint{area.north, longitude}, where.zoom).x - left;
    };
    const double degrees = (area.east - area.west) / width;
    std::vector<Share> columns;
    for (int x = 0; x < width; ++x) {
        columns.push_back(ShareOf(columnOf(area.west + degrees * x), columnOf(area.west + degrees * (x + 1)),
                                  where.across * kTile));
    }

    try {
        // First to the picture's width, a row of tiles at a time.
        const size_t line = static_cast<size_t>(width) * kChannels;
        const size_t tileLine = static_cast<size_t>(kTile) * kChannels;
        const int lines = where.down * kTile;
        std::vector<uint8_t> narrow(line * static_cast<size_t>(lines));
        std::vector<uint8_t> row(tileLine * where.across * kTile);
        for (int down = 0; down < where.down; ++down) {
            for (int across = 0; across < where.across; ++across) {
                const std::string& file = tiles[static_cast<size_t>(down) * where.across + across];
                std::vector<uint8_t> bytes(file.begin(), file.end());
                const PixelFX::PFXImage tile = PixelFX::FileIO::LoadFromMemory(bytes);
                if (tile.width() != kTile || tile.height() != kTile || tile.bands() != kChannels) return {};
                const std::vector<uint8_t> pixels = PixelFX::Conversion::ToMemory(tile);
                if (pixels.size() != tileLine * kTile) return {};
                for (int y = 0; y < kTile; ++y) {
                    std::copy_n(pixels.begin() + static_cast<ptrdiff_t>(tileLine * y), tileLine,
                                row.begin() + static_cast<ptrdiff_t>(tileLine * (y * where.across + across)));
                }
            }
            for (int y = 0; y < kTile; ++y) {
                const uint8_t* from = row.data() + tileLine * where.across * y;
                uint8_t* to = narrow.data() + line * (static_cast<size_t>(down) * kTile + y);
                for (const Share& share : columns) {
                    for (int channel = 0; channel < kChannels; ++channel) {
                        float value = 0;
                        const uint8_t* at = from + share.first * kChannels + channel;
                        for (const float weight : share.weights) {
                            value += weight * *at;
                            at += kChannels;
                        }
                        *to++ = Rounded(value);
                    }
                }
            }
        }
        // Then down: a line of the picture is wherever its latitude is.
        std::vector<uint8_t> picture(line * static_cast<size_t>(height));
        std::vector<float> sums(line);
        const double step = (area.north - area.south) / height;
        for (int y = 0; y < height; ++y) {
            const Share share = ShareOf(lineOf(area.north - step * y), lineOf(area.north - step * (y + 1)), lines);
            std::fill(sums.begin(), sums.end(), 0.0f);
            for (size_t i = 0; i < share.weights.size(); ++i) {
                const uint8_t* from = narrow.data() + line * (static_cast<size_t>(share.first) + i);
                for (size_t x = 0; x < line; ++x) sums[x] += share.weights[i] * from[x];
            }
            std::transform(sums.begin(), sums.end(), picture.begin() + static_cast<ptrdiff_t>(line * y), Rounded);
        }
        const std::vector<uint8_t> file = PixelFX::FileIO::SaveToBuffer(
                PixelFX::Conversion::FromMemory(picture.data(), width, height, kChannels, PixelFX::BandFormat::FmtUChar)
                        .copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB)),
                ".jpg[Q=88]");
        return std::string(file.begin(), file.end());
    } catch (const std::exception&) {   // libvips on a tile that is no picture
        return {};
    }
}

} // namespace UltraDesktop
