// include/UltraCanvasDriveCard.h
// One drive as a card: a ring of its used against its free space with the
// percentage in the hole, the drive's name as the button that opens it, "62%
// used" and "232.9 GB free of 476.2 GB" under it, and where it is mounted.
// The ring turns amber where space is getting tight (75% used) and red when
// the drive is nearly full (90%), so it answers "should I care?" before its
// number is read. UltraFiler's Computer page and the file dialog's
// (UltraCanvasComputerPage) are rows of these.
//
// doc-check: example
//   auto card = std::make_shared<UltraCanvas::UltraCanvasDriveCard>("SystemDrive");
//   card->SetDrive("/", "File System");
//   card->SetSpace(UltraCanvas::QueryVolumeSpace("/"));
//   card->onOpen = []() { /* show the drive */ };
//
// The card shows numbers, it does not read them: asking a network share that
// stopped answering for its size waits out a timeout, so its host calls
// QueryVolumeSpace (UltraCanvasVolumeSpace.h) on a worker thread and hands
// the answer over. Until then the ring is neutral and reads "n/a"
// (ShowPending); a drive that has no size to give shows a picture of what it
// is in the ring's place (ShowNoSize). It follows the theme.
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasVolumeSpace.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasPieChartElement;
    class UltraCanvasImageElement;
    class UltraCanvasButton;
    class UltraCanvasLabel;

    class UltraCanvasDriveCard : public UltraCanvasContainer {
    public:
        // The card's own size: a row of cards wraps them as they are.
        static constexpr int kCardWidth = 216;
        static constexpr int kCardHeight = 228;
        static constexpr int kRingSize = 128;

        explicit UltraCanvasDriveCard(const std::string& identifier);

        // ===== THE DRIVE =====
        // Where it is mounted ("/", "C:\\", "/media/me/STICK") and the name on
        // its button. The mount point is also the card's last line, unless
        // SetFootnote gives it another.
        void SetDrive(const std::string& path, const std::string& name);
        const std::string& GetDrivePath() const { return drivePath; }
        const std::string& GetDriveName() const { return driveName; }
        void SetFootnote(const std::string& text);
        // The icon on the name's button: a file in media/icons ("drive.png",
        // the default), line art (.svg) drawn in the text colour.
        void SetDriveIcon(const std::string& iconFile);
        // The picture shown in the ring's place when there is no size
        // (ShowNoSize): a file in media/icons, "drive.png" by default. A line
        // drawing that fills its box - a chip, a server, a cloud - outweighs
        // the rings beside it, so `halfSize` draws it at half the ring's size,
        // centred in its place.
        void SetSymbol(const std::string& iconFile, bool halfSize = false);
        // The type size of the name and the lines under it, in points.
        void SetFontSize(float size);

        // ===== WHAT IT SAYS =====
        // The sizes as read; `known == false` is ShowPending.
        void SetSpace(const VolumeSpace& space);
        // Nothing read yet: a neutral ring, "Size not available".
        void ShowPending();
        // There is no size: the symbol instead of the ring, and up to two
        // lines saying why ("" for none). `note` is "Size not available" by
        // default.
        void ShowNoSize(const std::string& usage = std::string());
        void ShowNoSize(const std::string& usage, const std::string& note);

        const VolumeSpace& GetSpace() const { return space; }
        bool IsRingShown() const;
        std::string GetUsageText() const;    // "62% used"
        std::string GetSpaceText() const;    // "232.9 GB free of 476.2 GB"

        // ===== CALLBACKS =====
        // The name's button, or a click anywhere on the ring or the symbol.
        std::function<void()> onOpen;
        // A right press anywhere on the card, for a menu of the drive's.
        // Unset, the press is not the card's.
        std::function<void(const UCEvent&)> onContextMenu;

        bool OnEvent(const UCEvent& event) override;
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        void OnThemeChanged(const UltraCanvasTheme& theme) override;

    private:
        void ApplyCardLook(const UltraCanvasTheme& theme);
        // Redraws the ring from `space` in the colours of `theme`.
        void FillRing(const UltraCanvasTheme& theme);
        void ShowRing(bool shown);
        void Open() { if (onOpen) onOpen(); }

        std::string drivePath;
        std::string driveName;
        VolumeSpace space;

        std::shared_ptr<UltraCanvasPieChartElement> ring;
        std::shared_ptr<UltraCanvasImageElement> symbol;
        std::shared_ptr<UltraCanvasButton> openButton;
        std::shared_ptr<UltraCanvasLabel> usageLabel;
        std::shared_ptr<UltraCanvasLabel> spaceLabel;
        std::shared_ptr<UltraCanvasLabel> footnoteLabel;
    };

} // namespace UltraCanvas
