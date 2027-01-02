// Apps/UOSSettings/ui/UOSSettingsPictures.h
// The pictures of UOS-Settings' choices: what a setting does, drawn small,
// in place of words in a list. Each function gives a whole SVG drawing; the
// parts that are "yours" - the application used last, the bar chosen - are in
// the accent colour, and the colours are read when it is drawn, so a picture
// is made again after a change of the look. Drawn for a tile of
// UltraCanvasGalleryPicker (PictureChoice in UOSSettingsWindow.cpp).
//
// No text in them: a picture is the same in every language.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopSettings.h"   // Apps/UltraDesktop: TaskbarEdge

#include <string>

namespace UOSSettings::Pictures {

// The size the pictures are drawn in, and how large they are shown.
inline constexpr int kWidth = 132;
inline constexpr int kHeight = 82;

// ----- Desktop > Taskbar -----
// When it is seen (DesktopSettings::taskbarShow): always, with the window
// above it; going out of a window's way; coming up for the pointer.
std::string TaskbarShown(const std::string& show);
// The running applications' icons: every one on each of two screens' bars, or
// on each its own screen's.
std::string AppsShown(bool ownScreenOnly);
// The icons moving by themselves, the one used last to the end, or as a
// pointer drags them.
std::string AppOrder(bool manual);
// Where the one used last goes: on a lying bar the right or the left end, on
// an upright one the top or the bottom. It is the one in the accent colour,
// the others paler the longer ago they were used, and an arrow shows it
// coming from its old place.
std::string PlacingHorizontal(bool left);
std::string PlacingVertical(bool bottom);
// The tools' windows on the toolbar's tool group alone, or on the taskbar too.
std::string ToolApps(bool onTaskbarToo);

// ----- Desktop > Dock -----
// When it is seen (DockSettings::show): always, with the window above it;
// going out of a window's way; coming up for the pointer at the edge.
std::string DockShown(const std::string& show);
// Its icons' size (DockSettings::size), beside the same window.
std::string DockSize(const std::string& size);
// Its icons under the pointer, grown to `percent`; 100: all of one size.
std::string DockMagnified(int percent);
// The name of the icon under the pointer over it, or none.
std::string DockNames(bool shown);

// ----- Desktop > Screens and layout -----
// A bar at an edge of the screen, the other bar pale; `shown` false: none.
std::string BarAt(UltraDesktop::TaskbarEdge edge, bool shown);

// ----- Desktop > Toolbar -----
std::string ToolOrder(bool fixed);
std::string BatteryIcon(bool withPercentage);

// ----- Desktop > Sticker board -----
enum class Card { Text, Thumbnail, Row };
std::string StickerCard(Card card);
std::string HoverPreview(int size);   // 0 small, 1 medium, 2 large
std::string DroppedFiles(bool onDesktop);

// ----- Apps > Apps window -----
enum class AppsWindow { Cards, Groups, Tree };
std::string AppsWindowAs(AppsWindow display);
std::string CardStyle(bool boxed);
std::string AppIcons(bool onPlate);

// ----- Appearance -----
enum class LookOf { System, Light, Dark };
std::string Look(LookOf look);
enum class Fit { Fill, Whole, Stretch };
std::string WallpaperFit(Fit fit);
enum class EmojiAs { Colour, Monochrome, System };
std::string Emoji(EmojiAs style);
// The Earth on black, 16:9: the preview while a live picture is the wallpaper.
std::string Earth();
// In place of a picture whose file is gone or cannot be read, 16:9.
std::string NoPicture();

// ----- Files > File dialogs -----
std::string LastFolder(bool ownFolders);

// ----- Power -----
// A battery with the two warning levels marked: red up to the second, amber
// up to the first, green above. A level of 0 is off. 260 x 64.
std::string BatteryLevels(int low, int critical);

} // namespace UOSSettings::Pictures
