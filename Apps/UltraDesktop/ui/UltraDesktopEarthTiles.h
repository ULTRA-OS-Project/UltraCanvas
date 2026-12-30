// Apps/UltraDesktop/ui/UltraDesktopEarthTiles.h
// A picture of the Earth out of a web map's square tiles, for a service that
// has its map in no other form (EarthView::Service::JmaMap): which tiles an
// area takes, and the one JPEG made of them. The tiles are in Web Mercator,
// the picture's degrees are all the same size, as the other views' are.
//
// No network here (UltraDesktopWidgetFeeds fetches the tiles) and no UI: for a
// worker thread.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopWidgetFeeds.h"

#include <string>
#include <vector>

namespace UltraDesktop {

// The tiles an area lies in, counted from the north-west corner of the world.
// Columns run on past 180 degrees east: EarthTileUrl counts them round.
struct EarthTiles {
    int zoom = 0;
    int column = 0;            // the first one
    int row = 0;
    int across = 0;
    int down = 0;
    size_t Count() const { return static_cast<size_t>(across) * static_cast<size_t>(down); }
};

// The levels the service's map has.
inline constexpr int kEarthTilesFrom = 3;
inline constexpr int kEarthTilesTo = 5;

// The tiles for `area` (in degrees) as a picture of `width` pixels: of the
// first level about as sharp as the picture, or the sharpest there is.
EarthTiles EarthTilesOf(const EarthView::Area& area, int width);

// `tiles` are the JPEGs of `where`, row by row from the north-west; the picture
// is a JPEG too. Empty where a tile is no picture of a tile's size.
std::string EarthPictureOfTiles(const EarthTiles& where, const std::vector<std::string>& tiles,
                                const EarthView::Area& area, int width, int height);

} // namespace UltraDesktop
