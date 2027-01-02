// Apps/UltraDrivers/ui/UltraDriversWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDriversWindow.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>

#ifndef ULTRADRIVERS_VERSION
#error "ULTRADRIVERS_VERSION is not defined: build through CMake, which reads it from Docs/UltraDrivers/CHANGELOG.md"
#endif

using namespace UltraCanvas;
using namespace UltraCanvas::SettingsPageKit;

namespace UltraDrivers {
namespace {

constexpr int kWidth = 860;
constexpr int kHeight = 640;
constexpr int kPagesWidth = 210;
constexpr int kButtonWidth = 130;
constexpr int kRowText = 420;        // beside one button
constexpr const char* kTestPage = "/usr/share/cups/data/default-testpage.pdf";

std::string JoinComma(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) out += (out.empty() ? "" : ", ") + part;
    return out;
}

} // namespace

UltraDriversWindow::~UltraDriversWindow() {
    *alive_ = false;
    if (worker_.joinable()) worker_.join();
}

bool UltraDriversWindow::Create(const std::string& startPage) {
    canInstall_ = CanInstall();

    SettingsWindowOptions options;
    options.width = kWidth;
    options.height = kHeight;
    options.treeWidth = kPagesWidth;
    options.dialog = false;
    options.closeLabel = Tr("Close");
    if (!shell_.Create(nullptr, std::string("UltraDrivers ") + ULTRADRIVERS_VERSION, options)) return false;
    shell_.tree->SetBorders(0);
    shell_.tree->SetRowHeight(32);
    shell_.AddSection(kPageVideos, Tr("Videos"), "UltraDrivers/videos.svg");
    shell_.AddSection(kPageDevices, Tr("Printers and scanners"), "UltraDrivers/devices.svg");
    shell_.AddSection(kPageDrivers, Tr("All drivers"), "UltraDrivers/drivers.svg");

    videos_ = MakePage("ud-videos", Tr("Videos"), Tr("Which kinds of video this computer plays:"), true);
    AddNote(videos_, "ud-videos-note",
            Tr("What is installed here serves every program that plays videos with GStreamer, not only those of ULTRA OS. "
               "A video that is playing now has to be opened again."));
    devices_ = MakePage("ud-devices", Tr("Printers and scanners"),
                        Tr("The printers and scanners connected to this computer:"), true);
    AddNote(devices_, "ud-devices-note",
            Tr("Connect the device with its USB cable and switch it on, then press Look again. Most printers and "
               "scanners on the network need no driver: programs find them on their own."));
    drivers_ = MakePage("ud-drivers", Tr("All drivers"),
                        Tr("Drivers for printers and scanners, also for those not connected now:"), true);
    AddNote(drivers_, "ud-drivers-note",
            canInstall_ ? Tr("All of these are free software from your system's own package sources.")
                        : Tr("UltraDrivers can install on Debian and the systems made from it, such as Ubuntu, Linux Mint "
                             "and ULTRA OS. On this system, install what is missing with its own package program."));
    for (const auto& [id, page] : { std::pair{ kPageVideos, &videos_ }, { kPageDevices, &devices_ },
                                    { kPageDrivers, &drivers_ } }) {
        shell_.AddPage(id, page->page);
        shell_.resets[id] = { Tr("Look again"), 130, [this]() { Refresh(Tr("Looking at this computer...")); } };
    }

    // Between the two buttons at the foot: what is going on, and how far.
    auto foot = shell_.restoreButton->GetParentContainer();
    foot->layout.SetFlexGap(12);
    status_ = MakeLabel("ud-status", "", NoteFontSize(), NoteTextColor());
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    foot->AddChild(status_);
    bar_ = CreateGaugeDiagramElement("ud-bar", 0, 0, 200, 10);
    bar_->SetMode(GaugeMode::LinearBar);
    bar_->SetMinValue(0);
    bar_->SetMaxValue(1);
    bar_->SetShowLabels(false);
    FollowKitLook(bar_, [](UltraCanvasUIElement& e) {
        auto& bar = static_cast<UltraCanvasGaugeDiagramElement&>(e);
        bar.SetGaugeColor(UltraCanvasTheme::Current().roles.accent);
        bar.SetTrackColor(Rule());
        bar.SetBackgroundColor(WindowBackground());
    });
    bar_->SetGaugeColor(UltraCanvasTheme::Current().roles.accent);
    bar_->SetTrackColor(Rule());
    bar_->SetBackgroundColor(WindowBackground());
    bar_->size.width = CSSLayout::Dimension::Px(200);
    bar_->size.height = CSSLayout::Dimension::Px(10);
    bar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    bar_->SetVisible(false);
    bar_->SetMargin(0, 12, 0, 0);
    foot->AddChild(bar_);

    // An installation half done is worse than a window that waits.
    shell_.window->onWindowClosing = [this]() {
        if (!installing_) return true;
        UltraCanvasDialogManager::ShowInformation(Tr("Something is being installed. The window can be closed when that is done."),
                                                  "UltraDrivers", nullptr, shell_.window.get());
        return false;
    };

    const std::string page = shell_.pages.count(startPage) ? startPage : kPageVideos;
    shell_.Finish(page, false);
    shell_.SelectPage(page);
    Refresh(Tr("Looking at this computer..."));
    return true;
}

void UltraDriversWindow::Show() {
    if (shell_.window) shell_.window->Show();
}

void UltraDriversWindow::Present(const std::string& page) {
    if (shell_.pages.count(page)) shell_.SelectPage(page);
    if (shell_.window) {
        shell_.window->Show();
        UltraCanvasSingleInstance::BringToFront();
    }
}

// ===== JOBS =====

void UltraDriversWindow::PostToWindow(std::function<void()> task) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    app->PostToUIThread([alive = std::weak_ptr<bool>(alive_), task = std::move(task)]() {
        const auto here = alive.lock();
        if (here && *here) task();
    });
}

void UltraDriversWindow::RunJob(const std::string& message, std::function<std::function<void()>()> work) {
    if (busy_) return;
    busy_ = true;
    for (const auto& button : actions_)
        if (const Button b = button.lock()) b->SetDisabled(true);
    shell_.restoreButton->SetDisabled(true);
    ShowStatus(message, -1);
    if (worker_.joinable()) worker_.join();
    worker_ = std::thread([this, work = std::move(work)]() {
        std::function<void()> after = work();
        PostToWindow([this, after = std::move(after)]() {
            busy_ = false;
            installing_ = false;
            shell_.restoreButton->SetDisabled(false);
            for (const auto& button : actions_)
                if (const Button b = button.lock()) b->SetDisabled(false);
            ShowStatus("");
            if (after) after();
        });
    });
}

void UltraDriversWindow::ShowStatus(const std::string& text, double fraction) {
    status_->SetText(text);
    bar_->SetVisible(fraction >= -1);
    if (fraction >= 0) {
        bar_->SetIndeterminate(false);
        bar_->SetValue(fraction);
    } else if (fraction >= -1) {
        bar_->SetIndeterminate(true);
    }
    status_->RequestRedraw();
}

void UltraDriversWindow::Refresh(const std::string& message) {
    RunJob(message, [this]() -> std::function<void()> {
        auto found = std::make_shared<Found>();
        found->videos = CheckVideoFormats();
        Computer computer = ReadComputer();
        found->devices = JudgeDevices(computer);
        found->packages = std::move(computer.packages);
        std::vector<std::string> missing;
        for (const VideoFormatSupport& video : found->videos)
            for (const MissingVideoDecoder& decoder : video.missing)
                if (!decoder.broughtBy.empty()) missing.push_back(decoder.broughtBy);
        if (!missing.empty()) found->missingDownload = MeasureDownload(missing);
        return [this, found]() { Apply(std::move(*found)); };
    });
}

void UltraDriversWindow::Apply(Found found) {
    found_ = std::move(found);
    actions_.clear();
    FillVideos();
    FillDevices();
    FillDrivers();
}

void UltraDriversWindow::Install(const std::vector<std::string>& packages) {
    if (busy_) return;
    installing_ = true;
    RunJob(Tr("Waiting for the administrator's password..."), [this, packages]() -> std::function<void()> {
        const Outcome outcome = InstallPackages(packages, [this](const Progress& progress) {
            PostToWindow([this, progress]() {
                switch (progress.step) {
                    case Progress::Step::Lists:    ShowStatus(Tr("Reading the package lists..."), progress.fraction); break;
                    case Progress::Step::Download: ShowStatus(Tr("Downloading..."), progress.fraction); break;
                    case Progress::Step::Install:  ShowStatus(Tr("Installing..."), progress.fraction); break;
                }
            });
        });
        return [this, outcome]() {
            if (outcome.refused) {
                ShowStatus(Tr("Nothing was installed: the password was not given."));
                return;
            }
            if (!outcome.ok)
                UltraCanvasDialogManager::ShowError(Tr("The installation did not work. The system says:") + "\n\n" + outcome.error,
                                                    "UltraDrivers", nullptr, shell_.window.get());
            Refresh(Tr("Looking at this computer..."));
        };
    });
}

void UltraDriversWindow::SetUp(const Device& device) {
    if (busy_) return;
    installing_ = true;
    RunJob(TrF("Setting up {0}...", device.name), [this, device]() -> std::function<void()> {
        const Outcome outcome = SetUpPrinter(device.serial, device.queue, device.driver);
        return [this, outcome, device]() {
            if (outcome.refused) {
                ShowStatus(Tr("The printer was not set up: the password was not given."));
                return;
            }
            if (!outcome.ok)
                UltraCanvasDialogManager::ShowError(TrF("{0} could not be set up. The system says:", device.name) + "\n\n" +
                                                        outcome.error,
                                                    "UltraDrivers", nullptr, shell_.window.get());
            Refresh(Tr("Looking at this computer..."));
        };
    });
}

void UltraDriversWindow::PrintTestPage(const std::string& queue) {
    RunJob(Tr("Sending the test page..."), [this, queue]() -> std::function<void()> {
        const ProcessOutput out = RunProcessCaptured({ FindTool("lp"), "-d", queue, kTestPage }, {});
        return [this, out]() {
            if (out.Succeeded()) ShowStatus(Tr("The test page is on its way to the printer."));
            else UltraCanvasDialogManager::ShowError(Tr("The test page could not be printed. The system says:") + "\n\n" +
                                                         (out.started ? out.standardError : out.error),
                                                     "UltraDrivers", nullptr, shell_.window.get());
        };
    });
}

// ===== THE PAGES =====

void UltraDriversWindow::AddRow(const Box& body, const std::string& name, const std::string& text,
                                const std::string& buttonText, std::function<void()> onClick,
                                const std::string& secondText, std::function<void()> onSecond) {
    const std::string id = body->GetIdentifier() + "-row" + std::to_string(body->GetChildren().size());
    const int width = kRowText - (secondText.empty() ? 0 : kButtonWidth + 12) + (buttonText.empty() ? kButtonWidth + 12 : 0);
    auto card = MakeCard(id);
    card->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto texts = std::make_shared<UltraCanvasContainer>(id + "-texts");
    texts->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    texts->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    auto title = MakeText(id + "-name", name, width);
    title->SetFontWeight(FontWeight::Bold);
    texts->AddChild(title);
    if (!text.empty()) texts->AddChild(MakeText(id + "-text", text, width, NoteFontSize(), NoteTextColor()));
    card->AddChild(texts);
    for (const auto& [label, action] : { std::pair{ buttonText, onClick }, { secondText, onSecond } }) {
        if (label.empty()) continue;
        auto button = MakeButton(id + "-" + label, label, kButtonWidth, action);
        card->AddChild(button);
        actions_.push_back(button);
    }
    body->AddChild(card);
}

std::vector<std::string> UltraDriversWindow::MissingVideoPackages() const {
    std::vector<std::string> packages;
    for (const VideoFormatSupport& video : found_.videos)
        for (const MissingVideoDecoder& decoder : video.missing)
            if (!decoder.broughtBy.empty() &&
                std::find(packages.begin(), packages.end(), decoder.broughtBy) == packages.end())
                packages.push_back(decoder.broughtBy);
    return packages;
}

void UltraDriversWindow::FillVideos() {
    const Box& body = videos_.body;
    body->ClearChildren();
    const std::vector<std::string> missing = MissingVideoPackages();
    if (!missing.empty() && canInstall_) {
        std::string what = JoinComma(missing);
        if (found_.missingDownload > 0)
            what += " - " + TrF("{0} to download", UltraLocalisation::FormatFileSize(found_.missingDownload));
        AddRow(body, Tr("Play all of them"), what, Tr("Install all"), [this, missing]() { Install(missing); });
    }
    // What is missing first.
    std::vector<VideoFormatSupport> videos = found_.videos;
    std::stable_partition(videos.begin(), videos.end(), [](const VideoFormatSupport& v) { return !v.missing.empty(); });
    for (const VideoFormatSupport& video : videos) {
        if (video.missing.empty()) {
            AddRow(body, video.name, (video.files.empty() ? "" : video.files + " - ") + Tr("plays"), "", {});
            continue;
        }
        std::vector<std::string> formats, packages;
        for (const MissingVideoDecoder& decoder : video.missing) {
            formats.push_back(decoder.format);
            if (!decoder.broughtBy.empty() &&
                std::find(packages.begin(), packages.end(), decoder.broughtBy) == packages.end())
                packages.push_back(decoder.broughtBy);
        }
        std::string text = (video.files.empty() ? "" : video.files + " - ") + TrF("missing: {0}", JoinComma(formats));
        if (!canInstall_ && !packages.empty()) text += "\n" + TrF("Package: {0}", JoinComma(packages));
        AddRow(body, video.name, text, canInstall_ && !packages.empty() ? Tr("Install") : "",
               [this, packages]() { Install(packages); });
    }
    if (found_.videos.empty())
        AddRow(body, Tr("This system does not say which videos it plays."), "", "", {});
    body->InvalidateLayout();
}

void UltraDriversWindow::FillDevices() {
    const Box& body = devices_.body;
    body->ClearChildren();
    for (const Device& device : found_.devices) {
        std::string text = DescribeDevice(device), button, second;
        std::function<void()> action, secondAction;
        switch (device.state) {
            case DeviceState::Ready:
                if (!device.queue.empty() && !FindTool("lp").empty() && std::filesystem::exists(kTestPage)) {
                    button = Tr("Test page");
                    action = [this, queue = device.queue]() { PrintTestPage(queue); };
                }
                break;
            case DeviceState::CanSetUp:
                button = Tr("Set up");
                action = [this, device]() { SetUp(device); };
                break;
            case DeviceState::NeedsPackages:
            case DeviceState::NeedsMakersFile:
                if (!device.packages.empty()) {
                    text += "\n" + JoinComma(device.packages);
                    if (canInstall_) {
                        button = Tr("Install");
                        action = [this, packages = device.packages]() { Install(packages); };
                    }
                }
                break;
            case DeviceState::WorksAlone:
            case DeviceState::NoDriver:
                break;
        }
        if ((device.state == DeviceState::NoDriver || device.state == DeviceState::NeedsMakersFile) &&
            !device.website.empty()) {
            second = Tr("Maker's website");
            secondAction = [url = device.website]() { OpenURL(url); };
        }
        AddRow(body, device.name, text, button, action, second, secondAction);
    }
    if (found_.devices.empty())
        AddRow(body, Tr("No printer or scanner was found."), "", "", {});
    body->InvalidateLayout();
}

void UltraDriversWindow::FillDrivers() {
    const Box& body = drivers_.body;
    body->ClearChildren();
    for (const DriverSet& set : DriverSets()) {
        const auto found = found_.packages.find(set.package);
        const bool installed = found != found_.packages.end() && found->second == PackageState::Installed;
        AddRow(body, set.maker.empty() ? set.what : set.maker + " - " + set.what,
               set.package + (installed ? " - " + Tr("installed") : ""),
               !installed && canInstall_ ? Tr("Install") : "", [this, package = set.package]() { Install({ package }); });
    }
    body->InvalidateLayout();
}

} // namespace UltraDrivers
