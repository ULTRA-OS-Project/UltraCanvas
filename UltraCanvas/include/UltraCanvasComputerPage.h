// include/UltraCanvasComputerPage.h
// What is on this computer, on one page, as UltraFiler's Computer page shows
// it: under "Folders" the home folder and the cloud-storage folders (OneDrive,
// Google Drive, Dropbox, iCloud Drive) as tiles, under "Drives" a card for
// every mounted volume with its used and free space (UltraCanvasDriveCard).
// The file dialog (UltraCanvasFileDialog) shows it behind its monitor button,
// as the place above the drives' roots.
//
// doc-check: example
//   auto page = std::make_shared<UltraCanvas::UltraCanvasComputerPage>("Computer");
//   page->onFolderOpened = [](const std::string& folder) { /* go there */ };
//   page->Refresh();
//
// The page lists when Refresh() is called - each time it is shown, so a stick
// plugged in since is on it. The drives' sizes and the cloud folders are read
// on a worker thread: a network share that is gone takes the system many
// seconds to say so. What was read before is on the cards at once.
//
// UltraFiler's own page adds what only it can open - phones, FTP servers and
// cloud accounts, RAM discs -, built from the same cards.
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasDriveCard.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasFilerWidget;
    class UltraCanvasLabel;

    class UltraCanvasComputerPage : public UltraCanvasContainer {
    public:
        explicit UltraCanvasComputerPage(const std::string& identifier);

        // Lists the folders and the drives again and reads the drives' sizes.
        void Refresh();

        // The type size of the page; the two headings are 2 points larger.
        void SetFontSize(float size);

        // The folder tile that is selected; empty when none is.
        std::string GetSelectedFolder() const;
        void ClearSelection();

        // The folder tiles - the framework's file display, for a host that
        // has icons or menus of its own for them.
        std::shared_ptr<UltraCanvasFilerWidget> GetFolderTiles() const { return folderTiles; }
        const std::vector<std::shared_ptr<UltraCanvasDriveCard>>& GetDriveCards() const { return cards; }

        // ===== CALLBACKS =====
        // A folder tile was double-clicked, or a drive's card clicked: the
        // folder, or the drive's root.
        std::function<void(const std::string& folder)> onFolderOpened;
        // A folder tile was selected, or the selection cleared ("").
        std::function<void(const std::string& folder)> onSelectionChanged;

        void ApplyTheme(const UltraCanvasTheme& theme) override;
        void OnThemeChanged(const UltraCanvasTheme& theme) override;

    private:
        void ShowFolderTiles();
        void RebuildDriveCards();
        // Reads the sizes of the drives on the page and looks for the cloud
        // folders, off the UI thread. One reading at a time: a Refresh during
        // one is served when it lands.
        void QueueReading();
        void ShowSpace(const VolumeSpace& space);
        void ApplyPageLook(const UltraCanvasTheme& theme);

        std::shared_ptr<UltraCanvasLabel> foldersHeading;
        std::shared_ptr<UltraCanvasLabel> drivesHeading;
        std::shared_ptr<UltraCanvasFilerWidget> folderTiles;
        std::shared_ptr<UltraCanvasContainer> driveRow;
        std::vector<std::shared_ptr<UltraCanvasDriveCard>> cards;

        float fontSize = 0.0f;
        std::vector<std::string> cloudFolders;        // as last found
        std::map<std::string, VolumeSpace> spaces;    // as last read, by mount point
        bool reading = false;
        bool readAgain = false;
    };

} // namespace UltraCanvas
