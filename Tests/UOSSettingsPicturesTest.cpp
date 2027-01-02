// Tests/UOSSettingsPicturesTest.cpp
// The drawings UOS-Settings' choices are made by (Apps/UOSSettings/ui/
// UOSSettingsPictures.cpp): each is a picture the framework can read, of the
// size it promises, and no two choices of one setting look the same. And a
// wallpaper that ships with ULTRA OS, kept by its name
// (DesktopSettings::WallpaperFile). No display.
// Author: UltraCanvas Framework / ULTRA OS
#include "UOSSettingsPictures.h"
#include "UltraCanvasImage.h"

#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UOSSettings;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  ok   " : "  FAIL ") << what << "\n";
    if (!condition) ++g_failures;
}

// The pictures of one setting: readable, of one size, each its own.
void CheckChoice(const std::string& name, const std::vector<std::string>& pictures,
                 int width = Pictures::kWidth, int height = Pictures::kHeight) {
    bool readable = true;
    bool sized = true;
    for (const std::string& svg : pictures) {
        auto image = UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size());
        readable = readable && image && image->IsValid();
        sized = sized && image && image->GetWidth() == width && image->GetHeight() == height;
    }
    Check(readable, name + ": every picture can be read");
    Check(sized, name + ": every picture is " + std::to_string(width) + " x " + std::to_string(height));
    Check(std::set<std::string>(pictures.begin(), pictures.end()).size() == pictures.size(),
          name + ": no two look the same");
}

void TestPictures() {
    using Edge = UltraDesktop::TaskbarEdge;
    CheckChoice("apps shown", {Pictures::AppsShown(false), Pictures::AppsShown(true)});
    CheckChoice("app order", {Pictures::AppOrder(false), Pictures::AppOrder(true)});
    CheckChoice("placing", {Pictures::PlacingHorizontal(false), Pictures::PlacingHorizontal(true),
                            Pictures::PlacingVertical(false), Pictures::PlacingVertical(true)});
    CheckChoice("tool applications", {Pictures::ToolApps(false), Pictures::ToolApps(true)});
    std::vector<std::string> taskbar, shown, sizes, magnified;
    for (const char* show : UltraDesktop::kBarShows) {
        taskbar.push_back(Pictures::TaskbarShown(show));
        shown.push_back(Pictures::DockShown(show));
    }
    for (const char* size : UltraDesktop::kDockSizes) sizes.push_back(Pictures::DockSize(size));
    for (const int percent : UltraDesktop::kDockMagnify) magnified.push_back(Pictures::DockMagnified(percent));
    CheckChoice("when the taskbar is seen", taskbar);
    CheckChoice("when the dock is seen", shown);
    CheckChoice("the dock's icons", sizes);
    CheckChoice("the dock's icons under the pointer", magnified);
    CheckChoice("the dock's names", {Pictures::DockNames(true), Pictures::DockNames(false)});
    CheckChoice("a bar's place", {Pictures::BarAt(Edge::Left, true), Pictures::BarAt(Edge::Right, true),
                                  Pictures::BarAt(Edge::Top, true), Pictures::BarAt(Edge::Bottom, true),
                                  Pictures::BarAt(Edge::Left, false)});
    CheckChoice("tool order", {Pictures::ToolOrder(false), Pictures::ToolOrder(true)});
    CheckChoice("battery icon", {Pictures::BatteryIcon(false), Pictures::BatteryIcon(true)});
    CheckChoice("cards", {Pictures::StickerCard(Pictures::Card::Text), Pictures::StickerCard(Pictures::Card::Thumbnail),
                          Pictures::StickerCard(Pictures::Card::Row)});
    CheckChoice("hover preview", {Pictures::HoverPreview(0), Pictures::HoverPreview(1), Pictures::HoverPreview(2)});
    CheckChoice("dropped files", {Pictures::DroppedFiles(false), Pictures::DroppedFiles(true)});
    CheckChoice("Apps window", {Pictures::AppsWindowAs(Pictures::AppsWindow::Cards),
                                Pictures::AppsWindowAs(Pictures::AppsWindow::Groups),
                                Pictures::AppsWindowAs(Pictures::AppsWindow::Tree)});
    CheckChoice("card style", {Pictures::CardStyle(false), Pictures::CardStyle(true)});
    CheckChoice("app icons", {Pictures::AppIcons(false), Pictures::AppIcons(true)});
    CheckChoice("look", {Pictures::Look(Pictures::LookOf::System), Pictures::Look(Pictures::LookOf::Light),
                         Pictures::Look(Pictures::LookOf::Dark)});
    CheckChoice("wallpaper size", {Pictures::WallpaperFit(Pictures::Fit::Fill), Pictures::WallpaperFit(Pictures::Fit::Whole),
                                   Pictures::WallpaperFit(Pictures::Fit::Stretch)});
    CheckChoice("emoji", {Pictures::Emoji(Pictures::EmojiAs::Colour), Pictures::Emoji(Pictures::EmojiAs::Monochrome),
                          Pictures::Emoji(Pictures::EmojiAs::System)});
    CheckChoice("last folder", {Pictures::LastFolder(false), Pictures::LastFolder(true)});
    CheckChoice("battery levels", {Pictures::BatteryLevels(25, 5), Pictures::BatteryLevels(25, 0),
                                   Pictures::BatteryLevels(0, 5), Pictures::BatteryLevels(0, 0),
                                   Pictures::BatteryLevels(50, 10)}, 260, 64);
    CheckChoice("in place of a wallpaper", {Pictures::Earth(), Pictures::NoPicture()}, 320, 180);
}

void TestWallpapers() {
    using UltraDesktop::DesktopSettings;
    const auto& shipped = DesktopSettings::ShippedWallpapers();
    Check(!shipped.empty(), "there are wallpapers that ship");
    std::set<std::string> files;
    for (const UltraDesktop::ShippedWallpaper& wallpaper : shipped) {
        const std::string file = DesktopSettings::WallpaperFile(wallpaper.name);
        files.insert(file);
        Check(file != wallpaper.name && file.find(wallpaper.name) != std::string::npos,
              std::string(wallpaper.name) + " is a file of that name in the resources");
    }
    Check(files.size() == shipped.size(), "each its own");
    Check(DesktopSettings::WallpaperFile("") == DesktopSettings::WallpaperFile(shipped.front().name),
          "none chosen is the first one");
    Check(DesktopSettings::WallpaperFile("/home/me/ULTRA OS H.jpg") == "/home/me/ULTRA OS H.jpg",
          "a path stays as it is");
    Check(DesktopSettings::WallpaperFile("ULTRA OS Z") == "ULTRA OS Z", "so does a name that does not ship");
}

}  // namespace

int main() {
    std::cout << "=== UOS-Settings pictures test ===\n";
    TestPictures();
    TestWallpapers();
    std::cout << (g_failures ? "FAILED\n" : "all passed\n");
    return g_failures ? 1 : 0;
}
