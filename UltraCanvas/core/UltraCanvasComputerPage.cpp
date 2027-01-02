// core/UltraCanvasComputerPage.cpp
// The folders and drives of this computer on one page. See
// UltraCanvasComputerPage.h.
// Author: UltraCanvas Framework

#include "UltraCanvasComputerPage.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasCloudStorage.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVolumeMonitor.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <system_error>
#include <thread>
#include <utility>

namespace UltraCanvas {

    namespace {
        // Room for one row of medium tiles with two lines under them; the page
        // scrolls, not the tiles.
        constexpr int kFolderTilesHeight = 150;
        constexpr int kHeadingHeight = 22;
        constexpr int kCardGap = 12;

        std::string PageIconPath(const std::string& file) {
            return NormalizePath(GetResourcesDir() + "media/icons/" + file);
        }

        // UTF-8, as every path of the page is - on Windows from the wide
        // environment, where getenv would answer in the ANSI code page.
        std::string HomeFolder() {
#if defined(_WIN32) || defined(_WIN64)
            return GetEnvUtf8("USERPROFILE");
#else
            return GetEnvUtf8("HOME");
#endif
        }

        // The system root is "/" in the list of volumes, which leaves the
        // wording to whoever shows it.
        std::string DriveName(const MountedVolume& volume) {
            if (volume.path == "/") return Tr("File System");
            return volume.label.empty() ? volume.path : volume.label;
        }
    } // namespace

    UltraCanvasComputerPage::UltraCanvasComputerPage(const std::string& identifier)
            : UltraCanvasContainer(identifier) {
        const bool follows = GetFollowTheme();
        // The page's own scroll region: the tiles keep a fixed height and the
        // cards wrap into as many rows as they need.
        {
            ContainerStyle scrolling = GetContainerStyle();
            scrolling.autoShowScrollbars = true;
            scrolling.autoShowHorizontalScrollbar = false;
            SetContainerStyle(scrolling);
        }
        layout.SetFlexColumn().SetFlexGap(6)
              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        SetPadding(10, 12, 10, 12);

        const auto heading = [&](const std::string& id, const std::string& text) {
            auto label = std::make_shared<UltraCanvasLabel>(identifier + id, 0, 0, 200,
                                                            kHeadingHeight, text);
            label->SetFontWeight(FontWeight::Bold);
            label->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            AddChild(label);
            return label;
        };
        foldersHeading = heading("-folders-heading", Tr("Folders"));

        // The tiles are the file display's own, so they carry the folder
        // icons, open on a double-click and answer the keyboard as every other
        // folder does.
        folderTiles = std::make_shared<UltraCanvasFilerWidget>(identifier + "-folders", 0, 0, 0,
                                                               kFolderTilesHeight);
        folderTiles->SetViewType(FilerViewType::ThumbnailsMedium);
        folderTiles->SetSelectionInfoVisible(false);
        folderTiles->SetHoverIconMenuEnabled(false);
        // Home first, then the cloud folders in the order they were found;
        // listed on purpose, a dot in front of the name or not.
        folderTiles->SetFileListOrderPreserved(true);
        folderTiles->SetShowHiddenFiles(true);
        folderTiles->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // The home folder is called what the folder tree calls it, not by the
        // account it is named after, and carries its house.
        folderTiles->displayNameProvider = [home = HomeFolder()](const FilerEntry& entry) {
            return !home.empty() && entry.path == home ? TrC("folder", "Home") : std::string();
        };
        folderTiles->folderIconProvider = [home = HomeFolder()](const FilerEntry& entry) {
            return PageIconPath(!home.empty() && entry.path == home ? "home-user.svg" : "cloud.svg");
        };
        // The cloud is a black line drawing: in the theme's ink instead.
        folderTiles->folderIconIsLineArt = [cloud = PageIconPath("cloud.svg")](const std::string& icon) {
            return icon == cloud;
        };
        folderTiles->onSelectionChanged = [this](const std::vector<FilerEntry>& selected) {
            if (onSelectionChanged)
                onSelectionChanged(selected.empty() ? std::string() : selected.front().path);
        };
        // A folder tile is opened by the widget itself, which goes into the
        // folder; the page hands the folder on and shows its tiles again - on
        // the next turn of the event loop, not inside the widget's own event.
        folderTiles->onPathChanged = [this](const std::string& path) {
            if (path.empty()) return;
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
                app->PostToUIThread([weak, this]() {
                    if (!weak.expired()) ShowFolderTiles();
                });
            }
            if (onFolderOpened) onFolderOpened(path);
        };
        AddChild(folderTiles);

        drivesHeading = heading("-drives-heading", Tr("Drives"));
        driveRow = std::make_shared<UltraCanvasContainer>(identifier + "-drives");
        {
            ContainerStyle still = driveRow->GetContainerStyle();
            still.autoShowScrollbars = false;
            driveRow->SetContainerStyle(still);
        }
        driveRow->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                .SetFlexGap(kCardGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        driveRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        AddChild(driveRow);

        SetFontSize(static_cast<float>(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body)));
        // In the current theme's colours whether or not the application's
        // elements follow it.
        ApplyPageLook(UltraCanvasTheme::Current());
        if (follows) SetFollowTheme(true);
    }

    void UltraCanvasComputerPage::SetFontSize(float size) {
        fontSize = size;
        for (auto& label : {foldersHeading, drivesHeading}) label->SetFontSize(size + 2);
        const bool follows = folderTiles->GetFollowTheme();
        FilerStyle look = folderTiles->GetStyle();
        look.fontSize = size;
        look.smallFontSize = size;
        look.folderIconScale = 0.7f;
        folderTiles->SetStyle(look);
        if (follows) folderTiles->SetFollowTheme(true);
        for (auto& card : cards) card->SetFontSize(size);
    }

    std::string UltraCanvasComputerPage::GetSelectedFolder() const {
        const std::vector<FilerEntry> selected = folderTiles->GetSelectedEntries();
        return selected.empty() ? std::string() : selected.front().path;
    }

    void UltraCanvasComputerPage::ClearSelection() { folderTiles->ClearSelection(); }

    void UltraCanvasComputerPage::Refresh() {
        ShowFolderTiles();
        RebuildDriveCards();
        QueueReading();
    }

    void UltraCanvasComputerPage::ShowFolderTiles() {
        std::vector<std::string> folders;
        const std::string home = HomeFolder();
        std::error_code ec;
        if (!home.empty() && std::filesystem::is_directory(PathFromUtf8(home), ec) && !ec)
            folders.push_back(home);
        folders.insert(folders.end(), cloudFolders.begin(), cloudFolders.end());
        folderTiles->ShowFileList(folders);
    }

    void UltraCanvasComputerPage::RebuildDriveCards() {
        driveRow->ClearChildren();
        cards.clear();
        int index = 0;
        for (const MountedVolume& volume : ListMountedVolumes()) {
            auto card = std::make_shared<UltraCanvasDriveCard>(
                    GetIdentifier() + "-drive-" + std::to_string(index++));
            card->SetFontSize(fontSize);
            card->SetDrive(volume.path, DriveName(volume));
            card->onOpen = [this, path = volume.path]() {
                if (onFolderOpened) onFolderOpened(path);
            };
            const auto known = spaces.find(volume.path);
            if (known != spaces.end()) {
                // Asked before and no answer: a picture of the drive says more
                // than a grey ring.
                if (known->second.known) card->SetSpace(known->second);
                else card->ShowNoSize();
            }
            driveRow->AddChild(card);
            cards.push_back(std::move(card));
        }
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasComputerPage::ShowSpace(const VolumeSpace& space) {
        spaces[space.path] = space;
        for (const auto& card : cards) {
            if (card->GetDrivePath() != space.path) continue;
            if (space.known) card->SetSpace(space);
            else card->ShowNoSize();
        }
    }

    void UltraCanvasComputerPage::QueueReading() {
        if (reading) {
            readAgain = true;
            return;
        }
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        reading = true;

        std::vector<std::string> paths;
        for (const auto& card : cards) paths.push_back(card->GetDrivePath());
        std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
        // Detached, not joined: a share that is gone holds the system up for
        // many seconds, and closing the window must not wait for that. The
        // thread works on copies and reaches the page only through
        // PostToUIThread, guarded by the weak pointer.
        auto read = [weak, this, paths = std::move(paths)]() {
            const auto show = [&weak](std::function<void()> result) {
                if (auto* running = UltraCanvasApplicationBase::GetCurrent())
                    running->PostToUIThread([weak, result = std::move(result)]() {
                        if (!weak.expired()) result();
                    });
            };
            try {
                // Each drive as it answers: one that does not must not keep
                // the sizes of the others from being shown.
                for (const std::string& path : paths)
                    show([this, space = QueryVolumeSpace(path)]() { ShowSpace(space); });
                std::vector<std::string> found;
                for (const CloudStorageInfo& cloud : GetCloudStorageFolders()) found.push_back(cloud.path);
                show([this, found = std::move(found)]() {
                    if (cloudFolders == found) return;
                    cloudFolders = found;
                    ShowFolderTiles();
                });
            } catch (const std::exception&) {
                // An exception leaving a std::thread ends the process; what was
                // read up to here is shown.
            }
            show([this]() {
                reading = false;
                if (!readAgain) return;
                readAgain = false;
                QueueReading();
            });
        };
#ifdef __EMSCRIPTEN__
        read();   // a page has no drives to wait for, and no threads
#else
        std::thread(std::move(read)).detach();
#endif
    }

    void UltraCanvasComputerPage::ApplyPageLook(const UltraCanvasTheme& theme) {
        if (!driveRow) return;   // the base constructor's own ApplyTheme
        SetBackgroundColor(theme.roles.panel);
        for (auto& label : {foldersHeading, drivesHeading}) label->SetTextColor(theme.roles.ink);
    }

    void UltraCanvasComputerPage::ApplyTheme(const UltraCanvasTheme& theme) {
        UltraCanvasContainer::ApplyTheme(theme);
        ApplyPageLook(theme);
    }

    void UltraCanvasComputerPage::OnThemeChanged(const UltraCanvasTheme& theme) {
        // The container restyles its children after itself; the page's colours
        // for them go on last.
        UltraCanvasContainer::OnThemeChanged(theme);
        if (GetFollowTheme()) ApplyPageLook(theme);
    }

} // namespace UltraCanvas
