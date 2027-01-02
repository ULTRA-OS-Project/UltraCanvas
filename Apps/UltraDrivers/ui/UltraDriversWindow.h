// Apps/UltraDrivers/ui/UltraDriversWindow.h
// UltraDrivers' window: its pages in the settings windows' look.
//
//   Videos, Audio    the kinds of file, which play here and which package is
//                    missing for the others
//   Printers ...     the printers and scanners of this computer and what each
//                    still needs: nothing, a driver, setting up
//   Find a driver    a search through OpenPrinting's list of printers: what
//                    each understands, how a page gets to it, its driver
//   All drivers      every driver package there is, by maker, for a device
//                    that is not connected yet
//
// Reading the computer and installing take seconds to minutes, so they run on
// one worker thread, one job at a time; what comes back is shown on the UI
// thread. The foot of the window says what is going on.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Devices.h"
#include "DriverlessList.h"
#include "DriverPackages.h"

#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasVideo.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasGaugeDiagramElement;
class UltraCanvasTextInput;
}

namespace UltraDrivers {

inline constexpr const char* kPageVideos = "videos";
inline constexpr const char* kPageAudio = "audio";
inline constexpr const char* kPageDevices = "devices";
inline constexpr const char* kPageFind = "find";
inline constexpr const char* kPageDrivers = "drivers";

class UltraDriversWindow {
public:
    ~UltraDriversWindow();

    // `printer` is what the page "Find a driver" looks for at the start.
    bool Create(const std::string& startPage, const std::string& printer = {});
    void Show();
    // A later start of the program: its page, and the window in front.
    void Present(const std::string& page, const std::string& printer = {});

private:
    using Button = std::shared_ptr<UltraCanvas::UltraCanvasButton>;
    using Box = std::shared_ptr<UltraCanvas::UltraCanvasContainer>;

    // What a look at the computer found.
    struct Found {
        std::vector<UltraCanvas::MediaFormatSupport> formats;
        std::vector<Device> devices;
        std::vector<KnownPrinter> printers;
        PackageStates packages;
        uint64_t videoDownload = 0;     // of all packages missing for videos
        uint64_t audioDownload = 0;     // and for audio
        uint64_t listDownload = 0;      // of OpenPrinting's list, where it is missing
    };

    void Refresh(const std::string& message);
    bool IsInstalled(const std::string& package) const;
    void FillFormats(bool sound);
    void FillDevices();
    void FillFinder();
    // Fetches the printers that need no driver, once, when the page that shows
    // them is opened.
    void LoadDriverless();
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
    UltraCanvas::SettingsPageKit::PageParts videos_, audio_, devices_, finder_, drivers_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    Box results_;                       // under the search field
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> bar_;
    std::vector<std::weak_ptr<UltraCanvas::UltraCanvasButton>> actions_;   // off while a job runs

    Found found_;
    bool canInstall_ = false;
    bool busy_ = false;
    bool installing_ = false;           // the window stays open until it is done
    std::thread worker_;
    std::vector<DriverlessPrinter> driverless_;
    std::thread driverlessLoader_;
    std::atomic<bool> isClosing_{false};
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // read and cleared on the UI thread
};

} // namespace UltraDrivers
