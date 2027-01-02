// Apps/UltraDrivers/ui/UltraDriversWindow.h
// UltraDrivers' window: three pages in the settings windows' look.
//
//   Videos           the kinds of video, which play here and which package is
//                    missing for the others
//   Printers ...     the printers and scanners of this computer and what each
//                    still needs: nothing, a driver, setting up
//   All drivers      every driver package there is, by maker, for a device
//                    that is not connected yet
//
// Reading the computer and installing take seconds to minutes, so they run on
// one worker thread, one job at a time; what comes back is shown on the UI
// thread. The foot of the window says what is going on.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Devices.h"
#include "DriverPackages.h"

#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasVideo.h"

#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasGaugeDiagramElement;
}

namespace UltraDrivers {

inline constexpr const char* kPageVideos = "videos";
inline constexpr const char* kPageSounds = "sounds";
inline constexpr const char* kPageDevices = "devices";
inline constexpr const char* kPageDrivers = "drivers";

class UltraDriversWindow {
public:
    ~UltraDriversWindow();

    bool Create(const std::string& startPage);
    void Show();
    // A later start of the program: its page, and the window in front.
    void Present(const std::string& page);

private:
    using Button = std::shared_ptr<UltraCanvas::UltraCanvasButton>;
    using Box = std::shared_ptr<UltraCanvas::UltraCanvasContainer>;

    // What a look at the computer found.
    struct Found {
        std::vector<UltraCanvas::MediaFormatSupport> formats;
        std::vector<Device> devices;
        PackageStates packages;
        uint64_t videoDownload = 0;     // of all packages missing for videos
        uint64_t soundDownload = 0;     // and for sound files
    };

    void Refresh(const std::string& message);
    void Apply(Found found);
    void FillFormats(bool sound);
    void FillDevices();
    void FillDrivers();
    // What the symbol in front of a row says. Off: not installed, and nothing
    // connected asks for it; Unmarked: no symbol.
    enum class Mark { Unmarked, Works, Missing, NoHelp, Off };
    // A card with its symbol, a name, a line under it and, when given, a button.
    void AddRow(const Box& body, Mark mark, const std::string& name, const std::string& text, const std::string& buttonText,
                std::function<void()> onClick, const std::string& secondText = {},
                std::function<void()> onSecond = {});

    void Install(const std::vector<std::string>& packages);
    void SetUp(const Device& device);
    void PrintTestPage(const std::string& queue);

    // `work` runs on the worker; what it returns runs on the UI thread after.
    void RunJob(const std::string& message, std::function<std::function<void()>()> work);
    void PostToWindow(std::function<void()> task);
    void ShowStatus(const std::string& text, double fraction = -2);   // -1: a moving bar, -2: no bar

    UltraCanvas::SettingsPageKit::UltraCanvasSettingsWindow shell_;
    UltraCanvas::SettingsPageKit::PageParts videos_, sounds_, devices_, drivers_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> bar_;
    std::vector<std::weak_ptr<UltraCanvas::UltraCanvasButton>> actions_;   // off while a job runs

    Found found_;
    bool canInstall_ = false;
    bool busy_ = false;
    bool installing_ = false;           // the window stays open until it is done
    std::thread worker_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // read and cleared on the UI thread
};

} // namespace UltraDrivers
