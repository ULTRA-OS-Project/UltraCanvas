// Apps/UltraAlbum/ui/UltraAlbumWindow.h
// UltraAlbum's window: the library - every photo and video of the phone,
// newest first, under the day, month or year it was taken - and, until the
// user has given access to them, the page that asks.
//
// The look is the design's "photo first": a plain ground, one blue accent,
// the pictures edge to edge.
// Version: 0.3.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/AlbumDates.h"
#include "core/ThumbnailStore.h"

#include "UltraCanvasAlbum.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMediaViewerWindow.h"
#include "UltraCanvasPhotoLibrary.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraAlbum {

// The theme in the album's colours, light or dark as the system is.
UltraCanvas::UltraCanvasTheme ThemeFor(const UltraCanvas::HostAppearance& host);

// What is kept from one run to the next: how the library is shown.
struct AlbumSettings {
    Grouping grouping = Grouping::Days;
    // A tile's width in pixels, as the last pinch left it; 0 = the default.
    // Kept in place of a number of columns, so that a phone turned on its
    // side shows more of them, not larger ones.
    int tileWidth = 0;

    static std::string DefaultFolder();
    static AlbumSettings Load(const std::string& folder);
    bool Save(const std::string& folder) const;
};

class UltraAlbumWindow {
public:
    // `folders`: what the desktop version reads in place of Pictures and
    // Videos (UltraAlbum <folder>...).
    UltraAlbumWindow(UltraCanvas::UltraCanvasApplication& app, const std::vector<std::string>& folders);
    ~UltraAlbumWindow();

    bool Create();
    void Show();
    // Brought forward by a second start.
    void Present();

    // ----- for the tests -----
    UltraCanvas::UltraCanvasWindow* Window() const { return window_.get(); }
    UltraCanvas::UltraCanvasAlbum* Album() const { return album_.get(); }
    const std::vector<UltraCanvas::PhotoLibraryItem>& Photos() const { return photos_; }
    size_t ThumbnailsWaiting() const { return thumbnails_ ? thumbnails_->Waiting() : 0; }
    // Another library in place of the platform's, before Create.
    void UseLibrary(std::unique_ptr<UltraCanvas::UltraCanvasPhotoLibrary> library, std::string thumbnailFolder,
                    std::string settingsFolder);

private:
    void BuildHeader();
    void BuildAlbum();
    void BuildMessage();
    void BuildActions();

    // What access allows now, and the page or the photos that go with it.
    void Refresh();
    void LoadPhotos();
    void ShowPhotos(std::vector<UltraCanvas::PhotoLibraryItem> photos);
    // The page in place of the grid: what it says, and its button.
    enum class Page { Photos, Loading, Ask, Denied, Blocked, Unavailable, Empty };
    void ShowPage(Page page);
    void AskForAccess();
    void PressMessageButton();

    // The bar under the grid while photos are selected.
    void UpdateActions();
    void PerformOnSelected(UltraCanvas::PhotoLibraryAction action);

    void SetGrouping(Grouping grouping);
    // The header over the photo; asked in the album's order, so that the
    // text is made once for each group.
    std::string SectionOf(const UltraCanvas::PhotoLibraryItem& photo);
    void ShowNotice(const std::string& text, const std::string& button);
    void UpdateNotice();
    void LayoutColumns(int width);
    void UpdateHeader();
    void OpenPhoto(size_t index);
    void WantThumbnail(size_t index, int side);
    void AskForThumbnails();
    void ApplyLook();
    void SaveSettings();
    // For scripts/android-emulator-ultraalbum.sh: with the debug log on,
    // which page is shown and where what it taps is.
    void LogTestPlaces();

    UltraCanvas::UltraCanvasApplication& app_;
    std::string settingsFolder_;
    AlbumSettings settings_;

    // The library first, so that it goes last: the store and the window's
    // callbacks use it.
    std::unique_ptr<UltraCanvas::UltraCanvasPhotoLibrary> library_;
    std::unique_ptr<ThumbnailStore> thumbnails_;
    std::string thumbnailFolder_;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> header_, titleRow_, notice_, message_, actions_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> title_, count_, noticeText_, messageTitle_, messageText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> select_, noticeButton_, messageButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> share_, favourite_, delete_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> groupingSwitch_;
    std::shared_ptr<UltraCanvas::UltraCanvasAlbum> album_;
    UltraCanvas::UltraCanvasMediaViewerWindow viewer_;

    std::vector<UltraCanvas::PhotoLibraryItem> photos_;        // the album's items, one for one
    std::unordered_map<std::string, size_t> indexOf_;          // by the item's id
    UltraCanvas::PhotoLibraryAccess access_ = UltraCanvas::PhotoLibraryAccess::Unavailable;
    Page page_ = Page::Loading;
    bool canSelect_ = false;            // the library can do something with what is selected
    bool unfavourite_ = false;          // all that is selected are favourites: the button takes the mark away
    int64_t now_ = 0;                   // the moment "Today" is read against
    int64_t groupQuarter_ = -1;         // SectionOf's last answer, and the quarter of an hour it was for
    std::string groupTitle_;
    int listing_ = 0;                   // the listing asked for last; an earlier one's answer is dropped
    bool listed_ = false;               // one has come
    bool reloadWhenDone_ = false;       // the gallery changed while photos were being selected
    std::vector<std::pair<size_t, int>> wanted_;   // thumbnails this paint asked for: the photo and the size
    bool wantedPosted_ = false;
    int themeHandler_ = 0;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace UltraAlbum
