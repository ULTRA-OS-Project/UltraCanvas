// Apps/UltraDrivers/ui/UltraDriversWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDriversWindow.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>
#include <future>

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
constexpr int kSymbolSize = 24;
constexpr int kRowText = 384;        // beside the symbol and one button
constexpr size_t kMostFound = 30;    // rows of a search; more than that, nobody reads
constexpr const char* kTestPage = "/usr/share/cups/data/default-testpage.pdf";

std::string JoinComma(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) out += (out.empty() ? "" : ", ") + part;
    return out;
}

// The packages that bring what is missing for the videos, or the sound files.
std::vector<std::string> MissingPackages(const std::vector<MediaFormatSupport>& formats, bool sound) {
    std::vector<std::string> packages;
    for (const MediaFormatSupport& format : formats) {
        if (format.sound != sound) continue;
        for (const MissingVideoDecoder& decoder : format.missing)
            if (!decoder.broughtBy.empty() &&
                std::find(packages.begin(), packages.end(), decoder.broughtBy) == packages.end())
                packages.push_back(decoder.broughtBy);
    }
    return packages;
}

} // namespace

UltraDriversWindow::~UltraDriversWindow() {
    *alive_ = false;
    isClosing_ = true;
    if (worker_.joinable()) worker_.join();
    if (driverlessLoader_.joinable()) driverlessLoader_.join();
}

bool UltraDriversWindow::Create(const std::string& startPage, const std::string& printer) {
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
    shell_.AddSection(kPageAudio, Tr("Audio"), "UltraDrivers/audio.svg");
    shell_.AddSection(kPageDevices, Tr("Printers and scanners"), "UltraDrivers/devices.svg");
    shell_.AddSection(kPageFind, Tr("Find a driver"), "UltraDrivers/find.svg");
    shell_.AddSection(kPageDrivers, Tr("All drivers"), "UltraDrivers/drivers.svg");

    videos_ = MakePage("ud-videos", Tr("Videos"), Tr("Which kinds of video this computer plays:"), true);
    AddNote(videos_, "ud-videos-note",
            Tr("What is installed here serves every program that plays videos with GStreamer, not only those of ULTRA OS. "
               "A video that is playing now has to be opened again."));
    audio_ = MakePage("ud-audio", Tr("Audio"), Tr("Which kinds of audio file this computer plays:"), true);
    AddNote(audio_, "ud-audio-note",
            Tr("This is for every program that plays audio with GStreamer. The programs of ULTRA OS open MP3, AAC, WAV, "
               "FLAC, Ogg Vorbis, Opus, AIFF, Windows Media and Matroska files."));
    devices_ = MakePage("ud-devices", Tr("Printers and scanners"),
                        Tr("The printers and scanners connected to this computer:"), true);
    AddNote(devices_, "ud-devices-note",
            Tr("Connect the device with its USB cable and switch it on, then press Look again. Most printers and "
               "scanners on the network need no driver: programs find them on their own."));
    finder_ = MakePage("ud-find", Tr("Find a driver"), Tr("Any printer, also one that is not connected now:"), true);
    AddNote(finder_, "ud-find-note",
            Tr("CUPS, the printing system, sends PostScript and PDF as they are to printers that understand them. For the "
               "others, Ghostscript or a driver of their own turns the page into the printer's language. Which driver fits "
               "and how well a printer works is what OpenPrinting says."));
    search_ = CreateTextInput("ud-search", 0, 0, kTextWidth, 32);
    search_->SetInputType(TextInputType::Search);
    search_->SetPlaceholder(Tr("Maker and model, such as HL-2030"));
    search_->SetText(printer);
    search_->onTextChanged = [this](const std::string&) { FillFinder(); };
    finder_.body->AddChild(search_);
    results_ = std::make_shared<UltraCanvasContainer>("ud-results");
    results_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    results_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    finder_.body->AddChild(results_);
    drivers_ = MakePage("ud-drivers", Tr("All drivers"),
                        Tr("Drivers for printers and scanners, also for those not connected now:"), true);
    AddNote(drivers_, "ud-drivers-note",
            canInstall_ ? Tr("All of these are free software from your system's own package sources.")
                        : Tr("UltraDrivers can install on Debian and the systems made from it, such as Ubuntu, Linux Mint "
                             "and ULTRA OS. On this system, install what is missing with its own package program."));
    for (const auto& [id, page] : { std::pair{ kPageVideos, &videos_ }, { kPageAudio, &audio_ }, { kPageDevices, &devices_ },
                                    { kPageFind, &finder_ }, { kPageDrivers, &drivers_ } }) {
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

    shell_.onPageShown = [this](const std::string& page) {
        if (page != kPageFind) return;
        search_->SetFocus(true);
        LoadDriverless();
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

void UltraDriversWindow::Present(const std::string& page, const std::string& printer) {
    if (!printer.empty()) search_->SetText(printer);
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
    std::erase_if(actions_, [](const auto& button) { return button.expired(); });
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

// The formats are known at once, the printers take seconds: each is shown when
// it is there.
void UltraDriversWindow::Refresh(const std::string& message) {
    RunJob(message, [this]() -> std::function<void()> {
        auto formats = std::make_shared<std::vector<MediaFormatSupport>>(CheckMediaFormats());
        PostToWindow([this, formats]() {
            found_.formats = *formats;
            FillFormats(false);
            FillFormats(true);
        });
        auto found = std::make_shared<Found>();
        // apt and CUPS take two seconds for each question: all at once.
        const auto measure = [this](const std::vector<std::string>& packages) {
            return std::async(std::launch::async, [packages, ask = canInstall_ && !packages.empty()]() {
                return ask ? MeasureDownload(packages) : uint64_t{ 0 };
            });
        };
        auto videoDownload = measure(MissingPackages(*formats, false));
        auto audioDownload = measure(MissingPackages(*formats, true));
        auto listDownload = measure({ kPrinterListPackage });   // 0 when it is here
        Computer computer = ReadComputer();
        found->devices = JudgeDevices(computer);
        found->printers = std::move(computer.printers);
        found->packages = std::move(computer.packages);
        found->videoDownload = videoDownload.get();
        found->audioDownload = audioDownload.get();
        found->listDownload = listDownload.get();
        return [this, formats, found]() {
            found_ = std::move(*found);
            found_.formats = std::move(*formats);
            AddDriverless(found_.printers, driverless_);
            FillFormats(false);
            FillFormats(true);
            FillDevices();
            FillFinder();
            FillDrivers();
        };
    });
}

bool UltraDriversWindow::IsInstalled(const std::string& package) const {
    const auto found = found_.packages.find(package);
    return found != found_.packages.end() && found->second == PackageState::Installed;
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
                ShowStatus(Tr("Nothing was changed: the password was not given."));
                return;
            }
            if (!outcome.ok)
                UltraCanvasDialogManager::ShowError(Tr("This did not work. The system says:") + "\n\n" + outcome.error,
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
                ShowStatus(Tr("Nothing was changed: the password was not given."));
                return;
            }
            if (!outcome.ok)
                UltraCanvasDialogManager::ShowError(Tr("This did not work. The system says:") + "\n\n" + outcome.error,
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
            else UltraCanvasDialogManager::ShowError(Tr("This did not work. The system says:") + "\n\n" +
                                                         (out.started ? out.standardError : out.error),
                                                     "UltraDrivers", nullptr, shell_.window.get());
        };
    });
}

// ===== THE PAGES =====

void UltraDriversWindow::AddRow(const Box& body, Mark mark, const std::string& name, const std::string& text,
                                const std::string& buttonText, std::function<void()> onClick,
                                const std::string& secondText, std::function<void()> onSecond) {
    const std::string id = body->GetIdentifier() + "-row" + std::to_string(body->GetChildren().size());
    const int width = kRowText - (secondText.empty() ? 0 : kButtonWidth + 12) + (buttonText.empty() ? kButtonWidth + 12 : 0);
    auto card = MakeCard(id);
    card->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    if (mark != Mark::Unmarked) {
        const char* picture = mark == Mark::Works ? "works" : mark == Mark::Missing ? "missing" : mark == Mark::NoHelp ? "none" : "off";
        auto symbol = std::make_shared<UltraCanvasImageElement>(id + "-state", 0, 0, kSymbolSize, kSymbolSize);
        symbol->LoadFromFile(IconPath(std::string("UltraDrivers/state-") + picture + ".svg"));
        symbol->SetFitMode(ImageFitMode::Contain);
        symbol->layoutItem.SetFlexShrink(0);
        card->AddChild(symbol);
    }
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
        button->SetDisabled(busy_);
        card->AddChild(button);
        actions_.push_back(button);
    }
    body->AddChild(card);
}

void UltraDriversWindow::FillFormats(bool sound) {
    const Box& body = (sound ? audio_ : videos_).body;
    body->ClearChildren();
    const std::vector<std::string> missing = MissingPackages(found_.formats, sound);
    if (!missing.empty() && canInstall_) {
        std::string what = JoinComma(missing);
        if (const uint64_t size = sound ? found_.audioDownload : found_.videoDownload)
            what += " - " + TrF("{0} to download", UltraLocalisation::FormatFileSize(size));
        AddRow(body, Mark::Unmarked, Tr("Play all of them"), what, Tr("Install all"), [this, missing]() { Install(missing); });
    }
    std::vector<MediaFormatSupport> formats;
    for (const MediaFormatSupport& format : found_.formats)
        if (format.sound == sound) formats.push_back(format);
    // What is missing first.
    std::stable_partition(formats.begin(), formats.end(), [](const MediaFormatSupport& f) { return !f.missing.empty(); });
    for (const MediaFormatSupport& format : formats) {
        const std::string files = format.files.empty() ? "" : format.files + " - ";
        if (format.missing.empty()) {
            AddRow(body, Mark::Works, format.name, files + Tr("plays"), "", {});
            continue;
        }
        std::vector<std::string> lacks;
        for (const MissingVideoDecoder& decoder : format.missing) lacks.push_back(decoder.format);
        const std::vector<std::string> packages = MissingPackages({ format }, sound);
        std::string text = files + TrF("missing: {0}", JoinComma(lacks));
        if (!canInstall_ && !packages.empty()) text += "\n" + TrF("Package: {0}", JoinComma(packages));
        AddRow(body, packages.empty() ? Mark::NoHelp : Mark::Missing, format.name, text,
               canInstall_ && !packages.empty() ? Tr("Install") : "", [this, packages]() { Install(packages); });
    }
    if (formats.empty())
        AddRow(body, Mark::Unmarked, Tr("This system does not say what it plays."), "", "", {});
    body->InvalidateLayout();
}

void UltraDriversWindow::FillDevices() {
    const Box& body = devices_.body;
    body->ClearChildren();
    for (const Device& device : found_.devices) {
        std::string text = DescribeDevice(device), button, second;
        std::function<void()> action, secondAction;
        Mark mark = Mark::Missing;
        switch (device.state) {
            case DeviceState::Ready:
                mark = Mark::Works;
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
                mark = Mark::Works;
                break;
            case DeviceState::PrintingOff:
                break;
            case DeviceState::NoDriver:
                mark = Mark::NoHelp;
                break;
        }
        if (!device.languages.empty()) text += "\n" + TrF("Understands: {0}", device.languages);
        if (!device.through.empty()) text += "\n" + TrF("Prints through: {0}", device.through);
        if ((device.state == DeviceState::NoDriver || device.state == DeviceState::NeedsMakersFile) &&
            !device.website.empty()) {
            second = Tr("Maker's website");
            secondAction = [url = device.website]() { OpenURL(url); };
        }
        AddRow(body, mark, device.name, text, button, action, second, secondAction);
    }
    if (found_.devices.empty())
        AddRow(body, Mark::Unmarked, Tr("No printer or scanner was found."), "", "", {});
    body->InvalidateLayout();
}

void UltraDriversWindow::LoadDriverless() {
    if (driverlessLoader_.joinable()) return;
    driverlessLoader_ = std::thread([this]() {
        auto list = LoadDriverlessList(DriverlessListFile(), [this]() { return isClosing_.load(); });
        PostToWindow([this, list = std::move(list)]() {
            driverless_ = list;
            AddDriverless(found_.printers, driverless_);
            FillFinder();
        });
    });
}

void UltraDriversWindow::FillFinder() {
    const Box& body = results_;
    body->ClearChildren();
    const auto listState = found_.packages.find(kPrinterListPackage);
    if (listState != found_.packages.end() && listState->second != PackageState::Installed) {
        std::string what = Tr("Some 6000 printers, also old ones: what each understands, which driver it needs and how "
                              "well it works. Without the list, only printers whose driver is here are found.");
        if (found_.listDownload) what += " - " + TrF("{0} to download", UltraLocalisation::FormatFileSize(found_.listDownload));
        if (!canInstall_) what += "\n" + TrF("Package: {0}", kPrinterListPackage);
        AddRow(body, Mark::Off, Tr("OpenPrinting's list of printers"), what, canInstall_ ? Tr("Install") : "",
               [this]() { Install({ kPrinterListPackage }); });
    }

    const std::vector<const KnownPrinter*> printers = SearchPrinters(found_.printers, search_->GetText());
    for (size_t i = 0; i < std::min(printers.size(), kMostFound); ++i) {
        const KnownPrinter& printer = *printers[i];
        std::vector<std::string> lacking;
        for (const std::string& package : printer.way.packages)
            if (!IsInstalled(package)) lacking.push_back(package);
        // A package that has only many of these printers, and not this one.
        const bool hasDriver = printer.driverHere ||
                               (!printer.way.packages.empty() && lacking.empty() && !printer.way.perhaps);
        const bool helps = !hasDriver && !lacking.empty() && printer.grade != Grade::Not;
        const bool works = hasDriver || !printer.driverless.empty();

        std::vector<std::string> lines;
        if (const std::string languages = DescribeLanguages(printer.languages, printer.makersLanguage); !languages.empty())
            lines.push_back(TrF("Understands: {0}", languages));
        if (works || helps) {
            std::string ways = printer.driverless.empty() ? "" : "CUPS (" + printer.driverless + ")";
            if (hasDriver || helps) {
                ways += (ways.empty() ? "" : ", ") + printer.way.through;
                const std::string grade = printer.way.perhaps ? "" : DescribeGrade(printer.grade);
                if (!grade.empty()) ways += " - " + grade;
            }
            lines.push_back(TrF("Prints through: {0}", ways));
            if (!printer.driverless.empty()) lines.push_back(Tr("Needs no driver: programs find it on their own"));
            if (hasDriver) {
                if (printer.driverless.empty()) lines.push_back(Tr("Its driver is installed."));
            } else if (helps) {
                // AirPrint is a promise for the network; over USB many printers
                // of its first years still want their driver.
                lines.push_back(!printer.driverless.empty()
                                    ? TrF("With a USB cable it may need its driver: {0}", JoinComma(lacking))
                                : printer.way.perhaps ? TrF("This package may have its driver: {0}", JoinComma(lacking))
                                                      : TrF("Package: {0}", JoinComma(lacking)));
            }
        } else {
            lines.push_back(Tr("No free driver is known here. The maker may have one."));
        }
        std::string text;
        for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;

        std::string button;
        std::function<void()> action;
        if (helps && canInstall_) {
            button = Tr("Install");
            action = [this, lacking]() { Install(lacking); };
        } else if (!works && !helps) {
            if (const Maker* maker = FindMaker(printer.name)) {
                button = Tr("Maker's website");
                action = [url = std::string(maker->website)]() { OpenURL(url); };
            }
        }
        AddRow(body, works ? Mark::Works : helps ? Mark::Off : Mark::NoHelp, printer.name, text, button, action);
    }
    if (printers.size() > kMostFound)
        AddRow(body, Mark::Unmarked, TrF("And {0} more", std::to_string(printers.size() - kMostFound)),
               Tr("Type more of the name to see them."), "", {});
    else if (printers.empty() && !search_->GetText().empty() && !found_.printers.empty())
        AddRow(body, Mark::Unmarked, Tr("No printer of this name is in the list."),
               Tr("It may need no driver: programs find printers that know AirPrint or IPP Everywhere on their own."), "", {});
    body->InvalidateLayout();
}

void UltraDriversWindow::FillDrivers() {
    const Box& body = drivers_.body;
    body->ClearChildren();
    for (const DriverSet& set : DriverSets()) {
        const bool installed = IsInstalled(set.package);
        AddRow(body, installed ? Mark::Works : Mark::Off, set.maker.empty() ? set.what : set.maker + " - " + set.what,
               set.package + (installed ? " - " + Tr("installed") : ""),
               !installed && canInstall_ ? Tr("Install") : "", [this, package = set.package]() { Install({ package }); });
    }
    body->InvalidateLayout();
}

} // namespace UltraDrivers
