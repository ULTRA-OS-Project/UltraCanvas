// Apps/UltraCanvasStart/ui/UltraCanvasStartWindow.cpp
// Version: 0.8.1 - "Newest SDK" says when the server did not answer
// Version: 0.8.0 - the Framework step warns where the prebuilt SDK is not for this
//                  system (a Linux other than Ubuntu 22.04), and Download asks first
// Version: 0.7.2 - the checks' scrollbar is the theme's
// Version: 0.7.1 - "Newest SDK" offers the newest version that has this machine's
//                  archive while the newest of all lacks it (a Mac's, mostly)
// Version: 0.7.0 - a dark look: the window, the panes, the stepper, the dialogs and the Tools step's rows
//                  take the look in force (UltraCanvasStartTheme.h) and follow a change of it
// Version: 0.6.0 - a Theme button in the header: System, Light or Dark for UltraCanvasStart alone
// Version: 0.5.0 - the Framework step's "Newest SDK" row: the server's pub/LATEST
//                  against the SDK in use, Download <version> for a newer one,
//                  the matching UltraCanvasStart linked; Move a project...
//                  points an existing project at the SDK in the prefix field
// Version: 0.4.6 - Download fetches the SDK from start.ultraos.eu into a chosen
//                  folder, checks it against SHA256SUMS and unpacks it there;
//                  the download page row is the archive's address
// Version: 0.4.5 - the install and build output reach the console in batches,
//                  one UI update per 100 ms drain, not one per line
// Version: 0.4.4 - Windows without MSYS2: Install sets it up with winget, updates
//                  it and installs the missing with its pacman, then finds it
//                  again; any stage of the stepper can be clicked; the install
//                  and build output as it comes
// Version: 0.4.3 - the Tools step: a missing row's switch can be flipped,
//                  off leaves that package out of the install
// Version: 0.4.2 - the SDK from the UltraOS download page: Download page opens it in
//                  the browser, Unpack... unpacks the archive the user fetched
// Version: 0.4.1 - None (a local IDE or compiler) first among the AI assistants,
//                  in red; it turns the instruction file and the cloud option off
// Version: 0.4.0 - step 6, Build: the skeleton compiled from the window (StartBuild),
//                  the first prompt and the report after it
// Version: 0.3.1 - the Tools step: a row per check with a switch for whether
//                  it is there, and what Install will do above them
// Version: 0.3.0 - the stepper: five steps, Back / Next, the Guide and the
//                  Report as dialogs (the workflow proposal, implemented)
// Version: 0.2.0 - UltraMail's look: theme header, cards, Markdown views
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraCanvasStartWindow.h"

#include "StartChecks.h"
#include "StartGuide.h"
#include "StartPackages.h"
#include "StartPlan.h"
#include "StartProject.h"
#include "StartRunner.h"
#include "StartSdk.h"
#include "StartSystem.h"
#include "UltraCanvasStartTheme.h"

#ifndef ULTRACANVASSTART_VERSION
#error "ULTRACANVASSTART_VERSION is not defined: build through CMake, which reads it from Docs/UltraCanvasStart/CHANGELOG.md"
#endif

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSwitch.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>
#include <filesystem>

using namespace UltraCanvas;

namespace UltraCanvasStart {
namespace {

// Gathers a running command's output on the worker for the console. A large
// pacman or cmake run writes thousands of lines a second; one UI update per
// line would bury the UI queue. The first text after a hand-over queues one
// update (`post`), and that update takes everything gathered by the time the
// UI timer runs it (every 100 ms), so nothing waits for more output to come
// and the order with what the worker queues later is kept.
class OutputBatcher {
public:
    OutputBatcher(std::function<void(std::function<void()>)> post,
                  std::function<void(const std::string&)> show)
        : post_(std::move(post)), state_(std::make_shared<State>()) {
        state_->show = std::move(show);
    }

    // From the worker or a reader thread.
    void Add(const std::string& text) {
        bool first = false;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            first = state_->pending.empty();
            state_->pending += text;
        }
        if (!first) return;
        post_([state = state_]() {
            std::string text;
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                text.swap(state->pending);
            }
            if (!text.empty()) state->show(text);
        });
    }

private:
    struct State {
        std::mutex mutex;
        std::string pending;
        std::function<void(const std::string&)> show;
    };
    std::function<void(std::function<void()>)> post_;
    std::shared_ptr<State> state_;
};

constexpr float kWindowWidth   = 980.0f;
constexpr float kWindowHeight  = 720.0f;
constexpr float kSideMargin    = Theme::kPagePadding;
constexpr float kStepperHeight = 66.0f;
constexpr float kNavHeight     = 40.0f;
constexpr int   kStepCount     = static_cast<int>(Step::Count);

const DependencyGroup kGroups[] = {
    DependencyGroup::Toolchain, DependencyGroup::Core, DependencyGroup::Cdr,
    DependencyGroup::Pdf, DependencyGroup::Ocr, DependencyGroup::Vectorizer,
    DependencyGroup::Audio, DependencyGroup::Barcode, DependencyGroup::Net
};

// The pickers' segments, in order.
const Platform kPlatforms[] = { Platform::Linux, Platform::MacOS, Platform::Windows };
const Assistant kAssistants[] = { Assistant::NoAssistant, Assistant::ClaudeCode, Assistant::Codex,
                                  Assistant::Copilot, Assistant::Gemini, Assistant::Other };
constexpr int kAssistantCount = static_cast<int>(sizeof(kAssistants) / sizeof(kAssistants[0]));

int PlatformIndex(Platform platform) {
    for (int i = 0; i < 3; ++i) if (kPlatforms[i] == platform) return i;
    return 0;
}

int AssistantIndex(Assistant assistant) {
    for (int i = 0; i < kAssistantCount; ++i) if (kAssistants[i] == assistant) return i;
    return 0;
}

// What each step decides, under its heading.
const char* kStepHints[kStepCount] = {
    "What this computer has, and the way in for any platform. Nothing to decide here.",
    "Which features the application needs, and which AI assistant you work with.",
    "Whether the tools and libraries are there; what is missing can be installed from here.",
    "Where find_package(UltraCanvas) will look: the prebuilt SDK, or a clone built from source.",
    "The application: its name and folder, then the files are written.",
    "The proof: the project compiled the way a programmer does. Then the hand-over to the assistant."
};

std::string Join(const std::vector<std::string>& lines, const char* bullet = "") {
    std::string out;
    for (const auto& line : lines) out += bullet + line + "\n";
    return out;
}

// The architecture the instructions name: the machine's for its own
// platform, x86_64 for another one.
std::string GuideArchitecture(const SystemProfile& profile, Platform target) {
    return target == profile.platform && !profile.architecture.empty() ? profile.architecture : "x86_64";
}

ContainerStyle PlainContainer() {
    ContainerStyle plain;
    plain.autoShowScrollbars = false;
    return plain;
}

} // namespace

UltraCanvasStartWindow::~UltraCanvasStartWindow() {
    if (worker_.joinable()) worker_.join();
    if (updateWorker_.joinable()) updateWorker_.join();
    if (uiTimer_ != 0) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(uiTimer_);
    }
}

bool UltraCanvasStartWindow::Initialize() {
    profile_ = DetectSystem();
    choices_.platform = profile_.platform;
    guidePlatform_ = profile_.platform;
    ai_ = DetectAi(profile_);

    WindowConfig config;
    config.title  = std::string("UltraCanvasStart ") + ULTRACANVASSTART_VERSION;
    config.width  = static_cast<int>(kWindowWidth);
    config.height = static_cast<int>(kWindowHeight);
    config.minWidth  = 760;
    config.minHeight = 560;
    config.backgroundColor = Theme::PageBackground();
    window_ = CreateWindow(config);
    if (!window_) return false;
    // The header, the stepper and the bands below sit on the window itself.
    Theme::Fill(window_, Theme::PageBackground);

    header_ = BuildHeader();
    window_->AddChild(header_);

    stepper_ = BuildStepper();
    window_->AddChild(stepper_);

    // One pane per step; only the current one is visible, and the host lays
    // out the visible one over its whole area.
    paneHost_ = CreateContainer("ucsPanes", 0, 0, kWindowWidth, 400);
    paneHost_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    paneHost_->SetContainerStyle(PlainContainer());
    panes_ = { BuildComputerStep(), BuildFeaturesStep(), BuildToolsStep(),
               BuildFrameworkStep(), BuildProjectStep(), BuildCompileStep() };
    for (auto& pane : panes_) {
        pane->SetVisible(false);
        paneHost_->AddChild(pane);
    }
    window_->AddChild(paneHost_);

    navigation_ = BuildNavigation();
    window_->AddChild(navigation_);

    statusBand_ = CreateContainer("ucsStatusBand", 0, kWindowHeight - Theme::kStatusHeight,
                                  kWindowWidth, Theme::kStatusHeight);
    statusBand_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    statusBand_->SetPadding(0, Theme::kPagePadding + 6.0f);
    statusBand_->SetContainerStyle(PlainContainer());
    statusLabel_ = Theme::MakeText("ucsStatus", "", Theme::kSizeBody, Theme::TextSecondary);
    statusLabel_->layoutItem.SetFlexGrow(1);
    statusBand_->AddChild(statusLabel_);
    window_->AddChild(statusBand_);

    LayoutForSize(kWindowWidth, kWindowHeight);
    window_->onWindowResize = [this](int width, int height) {
        LayoutForSize(static_cast<float>(width), static_cast<float>(height));
    };

    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        uiTimer_ = app->StartTimer(100, /*periodic=*/true, [this](TimerId) { DrainUiQueue(); });
    }

    RefreshPlan();
    ShowStepPane(0);
    SetStatus("Step 1 of 6: this is what was found. Next goes on to the features.");
    return true;
}

void UltraCanvasStartWindow::Show() {
    if (window_) window_->Show();
}

bool UltraCanvasStartWindow::ShowStep(int number) {
    if (number < 1 || number > kStepCount || !stepper_) return false;
    // SetCurrentStep marks the earlier steps completed; a jump from the
    // command line skips their checks.
    stepper_->SetCurrentStep(number - 1, /*runCallback=*/false);
    ShowStepPane(number - 1);
    return true;
}

bool UltraCanvasStartWindow::ShowPage(const std::string& name) {
    static const std::map<std::string, int> kPages = {
        { "platform", 1 }, { "system", 1 }, { "choices", 2 }, { "ai", 2 },
        { "install", 3 }, { "framework", 4 }, { "project", 5 }, { "build", 6 }
    };
    if (name == "guide")  { ShowGuideDialog();  return true; }
    if (name == "report") { ShowReportDialog(); return true; }
    const auto found = kPages.find(name);
    return found != kPages.end() && ShowStep(found->second);
}

void UltraCanvasStartWindow::PreselectPlatform(Platform platform) {
    if (guidePicker_) guidePicker_->SetSelectedIndex(PlatformIndex(platform));
    SelectGuidePlatform(platform);
}

void UltraCanvasStartWindow::PreselectAssistant(Assistant assistant) {
    if (assistantPicker_) assistantPicker_->SetSelectedIndex(AssistantIndex(assistant));
    SelectAssistant(assistant);
}

void UltraCanvasStartWindow::LayoutForSize(float width, float height) {
    if (!paneHost_) return;
    const float contentWidth = std::max(320.0f, width - 2 * kSideMargin);
    float y = 0;
    if (header_) {
        header_->SetElementAbsolutePosition(Point2Df(0, 0));
        header_->SetElementSize(Size2Df(width, Theme::kHeaderHeight));
    }
    y += Theme::kHeaderHeight;
    if (stepper_) {
        stepper_->SetElementAbsolutePosition(Point2Df(kSideMargin, y));
        stepper_->SetElementSize(Size2Df(contentWidth, kStepperHeight));
    }
    y += kStepperHeight + Theme::kGap;
    const float navTop = height - Theme::kStatusHeight - kNavHeight;
    const float paneHeight = std::max(200.0f, navTop - y - Theme::kGap);
    paneHost_->SetElementAbsolutePosition(Point2Df(kSideMargin, y));
    paneHost_->SetElementSize(Size2Df(contentWidth, paneHeight));
    paneHost_->InvalidateLayout();
    if (navigation_) {
        navigation_->SetElementAbsolutePosition(Point2Df(kSideMargin, navTop));
        navigation_->SetElementSize(Size2Df(contentWidth, kNavHeight));
    }
    if (statusBand_) {
        statusBand_->SetElementAbsolutePosition(Point2Df(0, height - Theme::kStatusHeight));
        statusBand_->SetElementSize(Size2Df(width, Theme::kStatusHeight));
    }
    if (window_) window_->AddDirtyRectangle(
        Rect2Di(0, 0, static_cast<int>(width), static_cast<int>(height)));
}

// ===== CONSTRUCTION =========================================================

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildHeader() {
    auto header = CreateContainer("ucsHeader", 0, 0, kWindowWidth, Theme::kHeaderHeight);
    header->layout.SetFlexRow().SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->SetPadding(0, Theme::kPagePadding + 6.0f);
    header->SetContainerStyle(PlainContainer());
    auto title = Theme::MakeText("ucsTitle", "UltraCanvasStart", Theme::kSizeTitle,
                                 Theme::TextPrimary, FontWeight::Bold);
    title->layoutItem.SetFlexShrink(0);
    header->AddChild(title);
    auto version = Theme::MakeText("ucsVersion", ULTRACANVASSTART_VERSION, Theme::kSizeBody, Theme::TextMuted);
    version->layoutItem.SetFlexShrink(0);
    header->AddChild(version);
    auto subtitle = Theme::MakeText("ucsSubtitle",
        "sets this computer up for UltraCanvas development  \xC2\xB7  " +
        PlatformName(profile_.platform) + " " + profile_.architecture + " detected",
        Theme::kSizeBody, Theme::TextSecondary);
    subtitle->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    header->AddChild(subtitle);
    // The reference panes: reading matter and the report, at any time.
    auto guide = Theme::MakeButton("ucsGuideButton", "Guide", false, 70);
    guide->SetTooltip("The way in for Linux, macOS or Windows, step by step");
    guide->onClick = [this]() { ShowGuideDialog(); };
    header->AddChild(guide);
    auto report = Theme::MakeButton("ucsReportButton", "Report", false, 70);
    report->SetTooltip("The system, the checks, the plan and the notes as text");
    report->onClick = [this]() { ShowReportDialog(); };
    header->AddChild(report);
    // No settings window here: the program's own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button.
    auto look = Theme::MakeButton("ucsThemeButton", AppLookCaption(), false, 70);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    header->AddChild(look);
    return header;
}

std::shared_ptr<UltraCanvasStepper> UltraCanvasStartWindow::BuildStepper() {
    auto stepper = CreateStepper("ucsStepper", kSideMargin, Theme::kHeaderHeight,
                                 kWindowWidth - 2 * kSideMargin, kStepperHeight);
    stepper->SetSteps({
        { "Your computer", "what was found" },
        { "Features",      "what for, which AI assistant" },
        { "Tools",         "checks and install" },
        { "Framework",     "SDK or source" },
        { "Project",       "name, folder, create" },
        { "Build",         "compile, hand over" },
    });
    // Any stage can be clicked, ahead as well as back (Next is a shortcut);
    // UpdateNavigation locks it while something runs.
    stepper->SetNavigation(StepperNavigation::NonLinear);
    stepper->SetMarkerStyle(StepMarkerStyle::NumberedCircle);
    // Under a dark look the theme's own stepper (ApplyTheme) at this design's
    // sizes; under a light one the design's colours over it, as before. Again
    // when the look changes.
    UltraCanvasThemeFollow::Style(stepper, "style", [](UltraCanvasStepper& s, const UltraCanvasTheme& theme) {
        s.ApplyTheme(theme);
        auto& style = s.GetStyle();
        if (!theme.dark) {
            style.completedColor          = Theme::kAccent;
            style.activeColor             = Theme::kAccent;
            style.connectorCompletedColor = Theme::kAccent;
            style.upcomingColor           = Theme::kCardBorder;
            style.upcomingGlyphColor      = Theme::kTextSecondary;
            style.markerBackground        = Theme::kCardBackground;
            style.connectorColor          = Theme::kCardBorder;
            style.errorColor              = Theme::kWarnText;
            style.titleColor              = Theme::kTextSecondary;
            style.activeTitleColor        = Theme::kTextPrimary;
            style.descriptionColor        = Theme::kTextMuted;
        }
        style.markerSize              = 24.0f;
        style.titleFontSize           = Theme::kSizeBody + 1.0f;
        style.descriptionFontSize     = Theme::kSizeSecondary;
        s.RequestRedraw();
    });
    // The stepper lives inside the window that owns this object; a raw
    // capture of `this` is the convention (AGENTS.md: no shared_ptr in a
    // callback).
    stepper->onStepChanged = [this](int index) { ShowStepPane(index); };
    return stepper;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildNavigation() {
    auto row = CreateContainer("ucsNavigation", 0, 0, kWindowWidth, kNavHeight);
    row->layout.SetFlexRow().SetFlexGap(Theme::kGap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->SetContainerStyle(PlainContainer());
    stepHint_ = Theme::MakeText("ucsStepHint", "", Theme::kSizeBody, Theme::TextSecondary);
    stepHint_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(stepHint_);
    backButton_ = Theme::MakeButton("ucsBack", "Back", false, 90);
    backButton_->onClick = [this]() { GoBack(); };
    row->AddChild(backButton_);
    nextButton_ = Theme::MakeButton("ucsNext", "Next", true, 110);
    nextButton_->onClick = [this]() { GoNext(); };
    row->AddChild(nextButton_);
    return row;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::NewPane(const std::string& id) {
    auto pane = CreateContainer(id, 0, 0, 0, 0);
    pane->layout.SetFlexColumn()
                .SetFlexGap(Theme::kGap)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Theme::Fill(pane, Theme::PageBackground);
    pane->SetContainerStyle(PlainContainer());
    pane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildGuideCard(
    const std::string& id, std::shared_ptr<UltraCanvasSegmentedControl>& picker,
    std::shared_ptr<UltraCanvasTextArea>& view, float height) {
    auto card = Theme::MakeCard(id);
    auto row = Theme::MakeRow(id + ".row");
    auto label = Theme::MakeText(id + ".label", "Read the guide for", Theme::kSizeBody, Theme::TextSecondary);
    label->layoutItem.SetFlexShrink(0);
    row->AddChild(label);
    picker = Theme::MakeSegmented(id + ".picker",
        { PlatformName(Platform::Linux), PlatformName(Platform::MacOS), PlatformName(Platform::Windows) },
        PlatformIndex(guidePlatform_), 300);
    row->AddChild(picker);
    auto hint = Theme::MakeText(id + ".hint",
        "Preselected to this computer's platform; only that one can be checked and installed.",
        Theme::kSizeBody, Theme::TextMuted);
    hint->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(hint);
    card->AddChild(row);
    view = Theme::MakeMarkdownView(id + ".view", height);
    view->SetText(PlatformGuide(guidePlatform_, FrameworkVersion(),
                                GuideArchitecture(profile_, guidePlatform_)), false);
    Theme::Grow(view);
    card->AddChild(view);
    Theme::GrowCard(card);
    return card;
}

// ===== STEPS ================================================================

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildComputerStep() {
    auto pane = NewPane("ucsComputerStep");

    auto computer = Theme::MakeCard("ucsComputerCard", "This computer");
    Theme::AddKeyValue(computer, "ucsSysPlatform", "Platform", PlatformName(profile_.platform));
    Theme::AddKeyValue(computer, "ucsSysOs", "Operating system",
                       profile_.osName + (profile_.osVersion.empty() ? "" : " " + profile_.osVersion));
    Theme::AddKeyValue(computer, "ucsSysArch", "Architecture", profile_.architecture);
    if (!profile_.distributionId.empty()) {
        Theme::AddKeyValue(computer, "ucsSysDistro", "Distribution",
                           profile_.distributionId +
                           (profile_.distributionLike.empty() ? "" : " (like " + profile_.distributionLike + ")"));
    }
    {
        auto row = Theme::MakeKeyRow("ucsSysManager", "Package manager");
        const bool found = !profile_.packageManagerPath.empty();
        row->AddChild(Theme::MakeStatusBadge("ucsSysManagerBadge", found,
                                             found ? PackageManagerName(profile_.packageManager) : "none on PATH"));
        row->AddChild(Theme::MakeValue("ucsSysManagerPath",
                                       found ? profile_.packageManagerPath
                                             : (profile_.packageManager == PackageManager::NoPackageManager
                                                    ? "no apt, dnf, pacman, zypper or brew was found"
                                                    : PackageManagerName(profile_.packageManager) + " was not found on PATH"),
                                       found ? Theme::TextPrimary : Theme::TextSecondary));
        computer->AddChild(row);
    }
    if (profile_.platform == Platform::Windows) {
        auto row = Theme::MakeKeyRow("ucsSysMsys", "MSYS2");
        const bool found = !profile_.msysPrefix.empty();
        row->AddChild(Theme::MakeStatusBadge("ucsSysMsysBadge", found));
        if (found) {
            row->AddChild(Theme::MakeValue("ucsSysMsysPath", profile_.msysPrefix));
        } else {
            row->AddChild(Theme::MakeLink("ucsSysMsysLink", "install it from https://www.msys2.org",
                                          "https://www.msys2.org"));
        }
        computer->AddChild(row);
        if (!profile_.msystem.empty()) Theme::AddKeyValue(computer, "ucsSysMsystem", "MSYSTEM", profile_.msystem);
    }
    Theme::AddKeyValue(computer, "ucsSysHome", "Home", profile_.homeDirectory);
    {
        auto row = Theme::MakeKeyRow("ucsSysAssistants", "AI assistants");
        bool any = false;
        for (auto assistant : kAssistants) {
            const AssistantStatus* status = ai_.StatusOf(assistant);
            if (!status || !status->installed) continue;
            any = true;
            row->AddChild(Theme::MakeStatusBadge("ucsSysAssistant" + AssistantName(assistant), true,
                                                 AssistantName(assistant) +
                                                 (status->version.empty() ? "" : " " + status->version)));
        }
        if (!any) row->AddChild(Theme::MakeStatusBadge("ucsSysAssistantNone", false, "none found"));
        row->AddChild(Theme::MakeValue("ucsSysAssistantHint",
                                       any ? (ai_.claudeInstalled ? ai_.claudePath : std::string())
                                           : "step 2 says how to install one",
                                       any ? Theme::TextPrimary : Theme::TextSecondary));
        computer->AddChild(row);
    }
    {
        auto row = Theme::MakeKeyRow("ucsSysGit", "git");
        row->AddChild(Theme::MakeStatusBadge("ucsSysGitBadge", ai_.gitInstalled,
                                             ai_.gitInstalled ? "installed" : "not found"));
        computer->AddChild(row);
    }
    Theme::AddKeyValue(computer, "ucsSysVersion", "UltraCanvas", FrameworkVersion() +
                       "  (this build of UltraCanvasStart, and the SDK that matches it; step 4 fetches it)");
    pane->AddChild(computer);

    auto guide = BuildGuideCard("ucsGuide", guidePicker_, guideView_, 200);
    guidePicker_->onSegmentSelected = [this](int index) { SelectGuidePlatform(kPlatforms[index]); };
    pane->AddChild(guide);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildFeaturesStep() {
    auto pane = NewPane("ucsFeaturesStep");

    auto features = Theme::MakeCard("ucsFeaturesCard", "What does the application need?");
    features->AddChild(Theme::MakeHint("ucsChoicesHint",
        "Features decide which development packages step 3 checks and installs. "
        "The toolchain and the framework core are always needed.", 20));
    for (auto group : kGroups) {
        const bool mandatory = group == DependencyGroup::Toolchain || group == DependencyGroup::Core;
        auto box = UltraCanvasCheckbox::CreateCheckbox(
            "ucsGroup" + DependencyGroupTitle(group), 0, 0, 800, Theme::kRowHeight,
            DependencyGroupTitle(group) + "  -  " + DependencyGroupDescription(group),
            choices_.Has(group));
        Theme::StyleCheckbox(box);
        if (mandatory) box->SetDisabled(true);
        box->layoutItem.SetFlexShrink(0);
        box->onStateChanged = [this](CheckedState, CheckedState) { ReadChoicesFromPanes(); RefreshPlan(); };
        groupBoxes_[group] = box;
        features->AddChild(box);
    }
    pane->AddChild(features);

    auto assistant = Theme::MakeCard("ucsAssistantCard", "Which AI assistant do you work with?");
    auto pickRow = Theme::MakeRow("ucsAssistantRow");
    std::vector<std::string> names;
    for (auto a : kAssistants) {
        names.push_back(a == Assistant::NoAssistant ? "None" : a == Assistant::Other ? "Other" : AssistantName(a));
    }
    assistantPicker_ = Theme::MakeSegmented("ucsAssistantPicker", names,
                                            AssistantIndex(choices_.assistant), 648);
    // None - a local IDE or the compiler, no assistant - stands out in red.
    UltraCanvasThemeFollow::Style(assistantPicker_, "none", [](UltraCanvasSegmentedControl& picker, const UltraCanvasTheme&) {
        picker.SetSegmentTextColor(AssistantIndex(Assistant::NoAssistant), Theme::AlertText());
    });
    assistantPicker_->onSegmentSelected = [this](int index) { SelectAssistant(kAssistants[index]); };
    pickRow->AddChild(assistantPicker_);
    assistant->AddChild(pickRow);
    aiBox_ = UltraCanvasCheckbox::CreateCheckbox("ucsUseAi", 0, 0, 800, Theme::kRowHeight,
        "Write its instruction file into the project and prepare the first prompt",
        choices_.useAi && choices_.assistant != Assistant::NoAssistant);
    aiBox_->SetDisabled(choices_.assistant == Assistant::NoAssistant);
    cloudBox_ = UltraCanvasCheckbox::CreateCheckbox("ucsCloud", 0, 0, 800, Theme::kRowHeight,
        "...through GitHub only, with no compiler on this machine (Docs/GettingStarted-Cloud.md)",
        choices_.cloudOnly);
    for (auto& box : { aiBox_, cloudBox_ }) {
        Theme::StyleCheckbox(box);
        box->layoutItem.SetFlexShrink(0);
        box->onStateChanged = [this](CheckedState, CheckedState) { ReadChoicesFromPanes(); RefreshPlan(); };
        assistant->AddChild(box);
    }
    aiView_ = Theme::MakeMarkdownView("ucsAiView", 160);
    aiView_->SetText(AiGuide(ai_, profile_.platform, choices_.assistant), false);
    Theme::Grow(aiView_);
    assistant->AddChild(aiView_);
    Theme::GrowCard(assistant);
    pane->AddChild(assistant);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildToolsStep() {
    auto pane = NewPane("ucsToolsStep");

    auto checks = Theme::MakeCard("ucsChecksCard", "Tools and libraries");
    auto row = Theme::MakeRow("ucsInstallRow");
    installButton_ = Theme::MakeButton("ucsInstall", "Install what is missing", true, 170);
    installButton_->onClick = [this]() { StartInstall(); };
    checkButton_ = Theme::MakeButton("ucsCheck", "Check again", false, 110);
    checkButton_->onClick = [this]() { StartChecks(); };
    installBadge_ = Theme::MakeStatusBadge("ucsInstallBadge", false, "not checked yet");
    installBadge_->SetVariant(BadgeVariant::Neutral);
    row->AddChild(installButton_);
    row->AddChild(checkButton_);
    row->AddChild(installBadge_);
    checks->AddChild(row);
    // What Install will do: a sentence, then the command it runs
    // (RefreshInstallPreview), each as tall as its wrapped lines.
    installSummary_ = Theme::MakeHint("ucsInstallSummary", InstallPreview(plan_));
    installSummary_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    checks->AddChild(installSummary_);
    installCommand_ = Theme::MakeHint("ucsInstallCommand", "");
    installCommand_->SetFont("monospace", Theme::kSizeBody);
    Theme::Ink(installCommand_, Theme::CodeText);
    installCommand_->SetWrap(TextWrap::WrapWordChar);   // a long package manager path breaks too
    installCommand_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    installCommand_->SetVisible(false);
    checks->AddChild(installCommand_);
    // One row per check (RefreshCheckRows), scrolling down only: a row too long
    // for the card is cut, not given a horizontal bar.
    checksList_ = CreateContainer("ucsChecksList", 0, 0, 0, 260);
    ContainerStyle listStyle = checksList_->GetContainerStyle();
    listStyle.autoShowScrollbars = true;
    listStyle.autoShowHorizontalScrollbar = false;
    checksList_->SetContainerStyle(listStyle);
    checksList_->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Theme::Grow(checksList_);
    checks->AddChild(checksList_);
    Theme::GrowCard(checks, 1.0f);
    pane->AddChild(checks);

    // A few lines: the list above gets the room, the console scrolls.
    auto output = Theme::MakeCard("ucsOutputCard", "Install output");
    installOutput_ = Theme::MakeConsole("ucsInstallOutput", 56);
    installOutput_->SetPlaceholder("The package manager's output appears here.");
    output->AddChild(installOutput_);
    pane->AddChild(output);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildFrameworkStep() {
    auto pane = NewPane("ucsFrameworkStep");
    const std::string version = FrameworkVersion();
    const std::string archive = SdkArchiveName(profile_.platform, version, profile_.architecture);

    auto card = Theme::MakeCard("ucsFrameworkCard", "How does the application get the framework?");
    auto wayRow = Theme::MakeRow("ucsWayRow");
    wayPicker_ = Theme::MakeSegmented("ucsWayPicker", { "The prebuilt SDK", "A clone, built from source" },
                                      choices_.useSdk ? 0 : 1, 360);
    wayPicker_->onSegmentSelected = [this](int index) { SelectFrameworkWay(index == 0); };
    wayRow->AddChild(wayPicker_);
    frameworkBadge_ = Theme::MakeStatusBadge("ucsFrameworkBadge", false, "not set yet");
    frameworkBadge_->SetVariant(BadgeVariant::Neutral);
    wayRow->AddChild(frameworkBadge_);
    card->AddChild(wayRow);
    sdkWarning_ = Theme::MakeHint("ucsSdkWarning", SdkSystemWarning(profile_), 34, Theme::WarnText);
    card->AddChild(sdkWarning_);

    // ----- the SDK -----
    Theme::AddKeyValue(card, "ucsFwVersion", "UltraCanvas", version +
                       "  (this build of UltraCanvasStart, and the SDK that matches it)");
    {
        auto row = Theme::MakeKeyRow("ucsFwSdk", "Matching SDK");
        row->AddChild(Theme::MakeCodeLine("ucsFwSdkName", archive, { archive }));
        card->AddChild(row);
    }
    {
        const std::string url = SdkDownloadUrl(profile_.platform, version, profile_.architecture);
        auto row = Theme::MakeKeyRow("ucsFwDownload", "Download from");
        row->AddChild(Theme::MakeLink("ucsFwDownloadLink", url, url));
        card->AddChild(row);
    }
    {
        auto row = Theme::MakeKeyRow("ucsFwReleasePage", "Also on GitHub");
        row->AddChild(Theme::MakeLink("ucsFwReleasePageLink", SdkReleasePage(version), SdkReleasePage(version)));
        card->AddChild(row);
    }
    {
        // The newest SDK on the server (pub/LATEST), against the one in use.
        auto row = Theme::MakeKeyRow("ucsFwUpdate", "Newest SDK");
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(Theme::kControlHeight + 4.0f));
        updateText_ = Theme::MakeValue("ucsFwUpdateText", "not asked yet");
        row->AddChild(updateText_);
        // Secondary: the step's one accent button stays Download.
        updateDownloadButton_ = Theme::MakeButton("ucsFwUpdateDownload", "Download", false, 150);
        updateDownloadButton_->onClick = [this]() {
            const std::string version = SdkVersionToOffer(update_, InstalledSdkVersion());
            if (!version.empty()) DownloadSdkArchive(version);
        };
        updateDownloadButton_->SetVisible(false);
        row->AddChild(updateDownloadButton_);
        updateCheckButton_ = Theme::MakeButton("ucsFwUpdateCheck", "Check again", false, 110);
        updateCheckButton_->onClick = [this]() { StartUpdateCheck(); };
        row->AddChild(updateCheckButton_);
        card->AddChild(row);
    }
    {
        // A newer SDK can need a package this build's checks do not know:
        // the UltraCanvasStart of the same release does.
        updateStartRow_ = Theme::MakeKeyRow("ucsFwUpdateStart", "Its UltraCanvasStart");
        updateStartLink_ = Theme::MakeLink("ucsFwUpdateStartLink", "", "");
        updateStartRow_->AddChild(updateStartLink_);
        updateStartRow_->SetVisible(false);
        card->AddChild(updateStartRow_);
    }
    sdkRow_ = Theme::MakeRow("ucsSdkRow");
    auto prefixLabel = Theme::MakeText("ucsSdkLabel", "SDK prefix", Theme::kSizeBody, Theme::TextSecondary);
    prefixLabel->SetElementSize(Size2Df(Theme::kKeyWidth, Theme::kControlHeight));
    prefixLabel->layoutItem.SetFlexShrink(0);
    sdkRow_->AddChild(prefixLabel);
    sdkPrefixInput_ = CreateTextInput("ucsSdkPrefix", 0, 0, 480, Theme::kControlHeight);
    Theme::StyleInput(sdkPrefixInput_);
    sdkPrefixInput_->SetPlaceholder("the unpacked UltraCanvas-SDK-... folder (CMAKE_PREFIX_PATH)");
    sdkPrefixInput_->layoutItem.SetFlexGrow(1);
    sdkPrefixInput_->onTextChanged = [this](const std::string&) { ReadChoicesFromPanes(); RefreshFrameworkStep(); };
    sdkRow_->AddChild(sdkPrefixInput_);
    downloadButton_ = Theme::MakeButton("ucsDownloadSdk", "Download", true, 100);
    downloadButton_->onClick = [this]() { DownloadSdkArchive(FrameworkVersion()); };
    sdkRow_->AddChild(downloadButton_);
    unpackButton_ = Theme::MakeButton("ucsUnpackSdk", "Unpack...", false, 90);
    unpackButton_->onClick = [this]() { UnpackSdk(); };
    sdkRow_->AddChild(unpackButton_);
    findButton_ = Theme::MakeButton("ucsFindSdk", "Find...", false, 80);
    findButton_->onClick = [this]() { FindSdk(); };
    sdkRow_->AddChild(findButton_);
    moveProjectButton_ = Theme::MakeButton("ucsMoveProject", "Move a project...", false, 130);
    moveProjectButton_->onClick = [this]() { MoveProjectToSdk(); };
    sdkRow_->AddChild(moveProjectButton_);
    card->AddChild(sdkRow_);

    // ----- either way: what the choice means, in words -----
    frameworkView_ = Theme::MakeMarkdownView("ucsFrameworkView", 120);
    Theme::Grow(frameworkView_);
    card->AddChild(frameworkView_);
    Theme::GrowCard(card);
    pane->AddChild(card);
    RefreshFrameworkStep();
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildProjectStep() {
    auto pane = NewPane("ucsProjectStep");

    projectCard_ = Theme::MakeCard("ucsProjectCard", "A new application");
    auto labelFor = [](const std::string& id, const std::string& text) {
        auto label = Theme::MakeText(id, text, Theme::kSizeBody, Theme::TextSecondary);
        label->SetElementSize(Size2Df(110, Theme::kControlHeight));
        label->layoutItem.SetFlexShrink(0);
        return label;
    };
    auto nameRow = Theme::MakeRow("ucsNameRow");
    nameRow->AddChild(labelFor("ucsNameLabel", "Application name"));
    appNameInput_ = CreateTextInput("ucsAppName", 0, 0, 240, Theme::kControlHeight);
    Theme::StyleInput(appNameInput_);
    appNameInput_->SetText(choices_.appName);
    appNameInput_->onTextChanged = [this](const std::string&) { ReadChoicesFromPanes(); RefreshPlan(); };
    nameRow->AddChild(appNameInput_);
    projectCard_->AddChild(nameRow);

    auto folderRow = Theme::MakeRow("ucsFolderRow");
    folderRow->AddChild(labelFor("ucsFolderLabel", "Project folder"));
    folderInput_ = CreateTextInput("ucsFolder", 0, 0, 480, Theme::kControlHeight);
    Theme::StyleInput(folderInput_);
    folderInput_->SetPlaceholder("an empty folder for the application");
    folderInput_->layoutItem.SetFlexGrow(1);
    if (!profile_.homeDirectory.empty()) {
        folderInput_->SetText(profile_.homeDirectory + "/" + choices_.appName);
    }
    folderRow->AddChild(folderInput_);
    auto browse = Theme::MakeButton("ucsBrowse", "Choose...", false, 90);
    browse->onClick = [this]() { ChooseProjectFolder(); };
    folderRow->AddChild(browse);
    projectCard_->AddChild(folderRow);

    auto actionRow = Theme::MakeRow("ucsProjectActions");
    createButton_ = Theme::MakeButton("ucsCreate", "Create the project", true, 150);
    createButton_->onClick = [this]() { CreateProject(); };
    actionRow->AddChild(createButton_);
    auto hint = Theme::MakeText("ucsProjectHint",
        "Writes CMakeLists.txt, main.cpp, CMakePresets.json, README.md and the assistant's instruction file. Preview below.",
        Theme::kSizeBody, Theme::TextSecondary);
    hint->layoutItem.SetFlexGrow(1);
    actionRow->AddChild(hint);
    projectCard_->AddChild(actionRow);
    pane->AddChild(projectCard_);

    previewCard_ = Theme::MakeCard("ucsPreviewCard", "The files");
    projectPreview_ = Theme::MakeConsole("ucsProjectPreview", 300, /*dark=*/false);
    Theme::Grow(projectPreview_);
    previewCard_->AddChild(projectPreview_);
    Theme::GrowCard(previewCard_);
    pane->AddChild(previewCard_);

    // ----- Written: shown instead of the two cards above once the project exists -----
    doneCard_ = Theme::MakeCard("ucsDoneCard", "The project");
    doneView_ = Theme::MakeMarkdownView("ucsDoneView", 200);
    Theme::Grow(doneView_);
    doneCard_->AddChild(doneView_);
    Theme::GrowCard(doneCard_);
    doneCard_->SetVisible(false);
    pane->AddChild(doneCard_);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartWindow::BuildCompileStep() {
    auto pane = NewPane("ucsBuildStep");

    buildCard_ = Theme::MakeCard("ucsBuildCard", "Compile the project");
    auto intro = Theme::MakeHint("ucsBuildIntro",
        "The two commands a programmer runs, in the project folder. When they succeed, the toolchain, "
        "the framework and the skeleton work together on this computer, and the application is in build/.");
    intro->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    buildCard_->AddChild(intro);
    buildCommands_ = Theme::MakeHint("ucsBuildCommands", "");
    buildCommands_->SetFont("monospace", Theme::kSizeBody);
    Theme::Ink(buildCommands_, Theme::CodeText);
    buildCommands_->SetWrap(TextWrap::WrapWordChar);
    buildCommands_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    buildCard_->AddChild(buildCommands_);
    auto row = Theme::MakeRow("ucsBuildRow");
    buildButton_ = Theme::MakeButton("ucsBuild", "Build the project", true, 150);
    buildButton_->onClick = [this]() { StartBuild(); };
    row->AddChild(buildButton_);
    buildBadge_ = Theme::MakeStatusBadge("ucsBuildBadge", false, "not built yet");
    buildBadge_->SetVariant(BadgeVariant::Neutral);
    row->AddChild(buildBadge_);
    auto copyReport = Theme::MakeButton("ucsCopyReport", "Copy the report", false, 130);
    copyReport->onClick = [this]() { CopyReport(); };
    row->AddChild(copyReport);
    auto reportHint = Theme::MakeText("ucsReportHint",
        "The report: the system, the checks, the plan and the notes as text - for a colleague, an issue or the assistant.",
        Theme::kSizeBody, Theme::TextSecondary);
    reportHint->layoutItem.SetFlexGrow(1);
    row->AddChild(reportHint);
    buildCard_->AddChild(row);
    buildOutput_ = Theme::MakeConsole("ucsBuildOutput", 160);
    buildOutput_->SetPlaceholder("cmake's output appears here.");
    Theme::Grow(buildOutput_);
    buildCard_->AddChild(buildOutput_);
    Theme::GrowCard(buildCard_);
    pane->AddChild(buildCard_);

    promptCard_ = Theme::MakeCard("ucsPromptCard", "The first prompt");
    auto promptRow = Theme::MakeRow("ucsPromptRow");
    auto copyPrompt = Theme::MakeButton("ucsCopyPrompt", "Copy the first prompt", true, 160);
    copyPrompt->onClick = [this]() { CopyPrompt(); };
    promptRow->AddChild(copyPrompt);
    auto promptHint = Theme::MakeText("ucsPromptHint",
        "Open the project folder with the assistant and paste this as the first message.",
        Theme::kSizeBody, Theme::TextSecondary);
    promptHint->layoutItem.SetFlexGrow(1);
    promptRow->AddChild(promptHint);
    promptCard_->AddChild(promptRow);
    promptText_ = Theme::MakeConsole("ucsPromptText", 120, /*dark=*/false);
    Theme::Grow(promptText_);
    promptCard_->AddChild(promptText_);
    Theme::GrowCard(promptCard_);
    promptCard_->SetVisible(false);
    pane->AddChild(promptCard_);
    return pane;
}

// ===== NAVIGATION ===========================================================

void UltraCanvasStartWindow::ShowStepPane(int index) {
    if (index < 0 || index >= static_cast<int>(panes_.size())) return;
    if (index != currentStep_) OnLeaveStep(currentStep_);
    currentStep_ = index;
    for (int i = 0; i < static_cast<int>(panes_.size()); ++i) panes_[i]->SetVisible(i == index);
    if (paneHost_) paneHost_->InvalidateLayout();
    OnEnterStep(index);
    UpdateNavigation();
    if (window_) window_->RequestRedraw();
}

void UltraCanvasStartWindow::GoNext() {
    if (!stepper_ || working_) return;
    if (currentStep_ + 1 >= kStepCount) return;
    stepper_->NextStep();   // onStepChanged shows the pane
}

void UltraCanvasStartWindow::GoBack() {
    if (!stepper_ || working_) return;
    if (currentStep_ == 0) return;
    stepper_->PrevStep();
}

void UltraCanvasStartWindow::OnLeaveStep(int index) {
    if (!stepper_) return;
    ReadChoicesFromPanes();
    RefreshPlan();
    if (index == static_cast<int>(Step::Tools)) {
        // Going on with something missing is allowed (a programmer may
        // install by hand); the marker says so until the checks pass.
        const bool missing = !checks_.empty() && plan_.MissingCount() > 0 &&
                             choices_.platform == profile_.platform;
        stepper_->SetStepError(index, missing);
    } else if (index == static_cast<int>(Step::Framework)) {
        const bool unset = choices_.useSdk && (!sdkPrefixInput_ || sdkPrefixInput_->GetText().empty());
        stepper_->SetStepError(index, unset);
    } else if (index == static_cast<int>(Step::Project)) {
        // The Build step has nothing to compile without a project.
        stepper_->SetStepError(index, !projectCreated_);
    }
}

void UltraCanvasStartWindow::OnEnterStep(int index) {
    if (index == static_cast<int>(Step::Tools) && checks_.empty() && !working_ &&
        choices_.platform == profile_.platform) {
        StartChecks();
    }
    if (index == static_cast<int>(Step::Framework) || index == static_cast<int>(Step::Project)) {
        ReadChoicesFromPanes();
        RefreshPlan();
    }
    // The first visit to the Framework step asks the server once; Check
    // again asks again.
    if (index == static_cast<int>(Step::Framework) && !updateAsked_ && SdkDownloadAvailable()) {
        StartUpdateCheck();
    }
    if (index == static_cast<int>(Step::Project) && doneCard_) {
        doneCard_->SetVisible(projectCreated_);
        projectCard_->SetVisible(!projectCreated_);
        previewCard_->SetVisible(!projectCreated_);
    }
    if (index == static_cast<int>(Step::Build)) RefreshBuildStep();
    static const char* kStatus[kStepCount] = {
        "Step 1 of 6: this is what was found. Next goes on to the features.",
        "Step 2 of 6: tick what the application needs and pick your AI assistant, or None.",
        "Step 3 of 6: the checks run now; Install what is missing runs the package manager.",
        "Step 4 of 6: download the SDK and unpack it here, or choose to build the framework from source.",
        "Step 5 of 6: name the application and create it.",
        "Step 6 of 6: build the project to prove the installation, then hand it to the assistant."
    };
    if (index == static_cast<int>(Step::Build) && !projectCreated_) {
        SetStatus("Step 6 of 6: there is no project yet - go back and create it in step 5.");
        return;
    }
    SetStatus(kStatus[index]);
}

void UltraCanvasStartWindow::UpdateNavigation() {
    if (stepper_) stepper_->SetNavigation(working_ ? StepperNavigation::Display : StepperNavigation::NonLinear);
    if (stepHint_) stepHint_->SetText(kStepHints[currentStep_]);
    if (backButton_) backButton_->SetDisabled(currentStep_ == 0 || working_);
    if (nextButton_) {
        const bool last = currentStep_ + 1 >= kStepCount;
        nextButton_->SetVisible(!last);
        nextButton_->SetDisabled(last || working_);
    }
}

// ===== ACTIONS ==============================================================

void UltraCanvasStartWindow::SelectGuidePlatform(Platform platform) {
    guidePlatform_ = platform;
    if (guideView_) {
        guideView_->SetText(PlatformGuide(platform, FrameworkVersion(),
                                          GuideArchitecture(profile_, platform)), false);
    }
}

void UltraCanvasStartWindow::SelectAssistant(Assistant assistant) {
    const bool wasNone = choices_.assistant == Assistant::NoAssistant;
    const bool none = assistant == Assistant::NoAssistant;
    choices_.assistant = assistant;
    if (aiView_) aiView_->SetText(AiGuide(ai_, profile_.platform, assistant), false);
    // Without an assistant there is no instruction file to write and no
    // GitHub-only way of working: the box is unticked and off, and ticked
    // again when an assistant is picked.
    if (aiBox_) {
        if (none != wasNone) aiBox_->SetChecked(!none);
        aiBox_->SetDisabled(none);
    }
    ReadChoicesFromPanes();
    RefreshPlan();
}

void UltraCanvasStartWindow::SelectFrameworkWay(bool useSdk) {
    choices_.useSdk = useSdk;
    choices_.cloneFramework = !useSdk;
    RefreshFrameworkStep();
    RefreshPlan();
}

void UltraCanvasStartWindow::StartChecks() {
    if (working_) return;
    ReadChoicesFromPanes();
    if (worker_.joinable()) worker_.join();
    working_ = true;
    SetBusy(true);
    SetStatus("Checking the tools and libraries...");
    if (installOutput_) installOutput_->SetText("");
    const SystemProfile profile = profile_;
    const Choices choices = choices_;
    worker_ = std::thread([this, profile, choices]() {
        auto results = RunChecks(profile, choices, [this](const std::string& title) {
            RunOnUiThread([this, title]() { SetStatus("Checking " + title + "..."); });
        });
        RunOnUiThread([this, results]() {
            checks_ = results;
            working_ = false;
            SetBusy(false);
            RefreshCheckRows();
            RefreshPlan();
            const size_t missing = plan_.MissingCount();
            if (stepper_) stepper_->SetStepError(static_cast<int>(Step::Tools), missing > 0);
            SetStatus(missing == 0 ? "Everything the chosen features need is installed. Next goes on to the framework."
                      : CanInstall() ? std::to_string(missing) + " missing; \"Install what is missing\" " +
                                           (profile_.packageManagerPath.empty() ? "sets up MSYS2, then installs them."
                                                                                : "runs the package manager.")
                                     : std::to_string(missing) + " missing; no package manager was found to install them with.");
        });
    });
}

void UltraCanvasStartWindow::StartInstall() {
    if (working_) return;
    ReadChoicesFromPanes();
    RefreshPlan();
    // Every install step in order: on Windows without MSYS2 the set-up ones
    // (winget, the first start, the update) come before pacman.
    std::vector<PlanStep> steps;
    bool setsUp = false;
    for (const auto& step : plan_.steps) {
        if (step.kind != StepKind::Install || step.argv.empty()) continue;
        steps.push_back(step);
        setsUp |= step.setsUpPackageManager;
    }
    if (steps.empty() || !CanInstall()) {
        UltraCanvasDialogManager::ShowInformation(
            "Nothing to install: every package the chosen features need is present, "
            "or no package manager was recognised.", "Install", nullptr, window_.get());
        return;
    }
    std::string commands;
    bool elevation = false;
    for (const auto& step : steps) {
        commands += DisplayCommand(step.argv, step.needsElevation) + "\n";
        elevation |= step.needsElevation;
    }
    UltraCanvasDialogManager::ShowConfirmation(
        std::string(setsUp ? "MSYS2 is not installed. This installs it with winget, updates it and then "
                             "installs the packages with its pacman:\n\n"
                           : "This runs the package manager:\n\n") + commands +
        (elevation ? "\nIt needs administrator rights; the system will ask for your password." : "") +
        (setsUp ? "\nWindows may ask for administrator rights for the MSYS2 installer. "
                  "It takes several minutes; the output appears as it comes."
                : profile_.packageManager == PackageManager::Msys2Pacman
                      ? "\nOn Windows the packages are installed into the MSYS2 tree." : ""),
        setsUp ? "Install MSYS2 and the development packages?" : "Install the development packages?",
        [this, steps](bool confirmed) {
            if (!confirmed) return;
            if (worker_.joinable()) worker_.join();
            working_ = true;
            SetBusy(true);
            SetStatus("Installing... this can take a few minutes.");
            if (installOutput_) installOutput_->SetText("");
            const SystemProfile profile = profile_;
            worker_ = std::thread([this, steps, profile]() {
                bool ok = true;
                std::string failure;
                for (size_t i = 0; i < steps.size() && ok; ++i) {
                    const PlanStep& step = steps[i];
                    const std::string head = "$ " + DisplayCommand(step.argv, step.needsElevation) + "\n";
                    const std::string status = step.title + " (" + std::to_string(i + 1) + " of " +
                                               std::to_string(steps.size()) + ")...";
                    RunOnUiThread([this, head, status]() {
                        SetStatus(status);
                        if (installOutput_) installOutput_->AppendText(head);
                    });
                    // The output line by line as it comes: the MSYS2 set-up
                    // and a large install take minutes.
                    OutputBatcher batch([this](std::function<void()> action) { RunOnUiThread(std::move(action)); },
                                        [this](const std::string& text) {
                                            if (installOutput_) installOutput_->AppendText(text);
                                        });
                    const RunResult result = RunStep(step, profile, [&batch](const std::string& line) {
                        batch.Add(line + "\n");
                    });
                    std::string tail;
                    if (!result.started) {
                        tail += result.error + "\n";
                        if (step.setsUpPackageManager && step.argv.front() == "winget") {
                            tail += "winget is part of App Installer (Microsoft Store). Without it, install "
                                    "MSYS2 from https://www.msys2.org to C:\\msys64 and press Check again.\n";
                        }
                    }
                    if (result.Succeeded()) {
                        tail += "[done]\n\n";
                    } else if (step.mayFail) {
                        tail += "[exit " + std::to_string(result.exitCode) + ", going on]\n\n";
                    } else {
                        tail += "[failed, exit " + std::to_string(result.exitCode) + "]\n";
                        ok = false;
                        failure = result.started ? step.title + " reported an error; see the output."
                                                 : result.error;
                    }
                    RunOnUiThread([this, tail]() {
                        if (installOutput_) installOutput_->AppendText(tail);
                    });
                }
                // MSYS2 may be there now: find it again, so the checks look
                // in its tree and pacman is its own.
                const SystemProfile detected = DetectSystem();
                RunOnUiThread([this, ok, failure, detected]() {
                    profile_ = detected;
                    working_ = false;
                    SetBusy(false);
                    if (ok) {
                        SetStatus("Installed. Checking again...");
                        StartChecks();
                    } else {
                        RefreshPlan();
                        SetStatus(failure);
                    }
                });
            });
        },
        window_.get());
}

void UltraCanvasStartWindow::ChooseProjectFolder() {
    const std::string chosen = UltraCanvasNativeDialogs::SelectFolder(
        "Where should the application live?", profile_.homeDirectory, window_.get());
    if (chosen.empty()) return;
    if (folderInput_) folderInput_->SetText(chosen);
    ReadChoicesFromPanes();
    RefreshPlan();
}

void UltraCanvasStartWindow::FindSdk() {
    const std::string chosen = UltraCanvasNativeDialogs::SelectFolder(
        "Where is the unpacked SDK?", profile_.homeDirectory, window_.get());
    if (chosen.empty()) return;
    const std::string prefix = FindSdkPrefix(chosen);
    if (prefix.empty()) {
        UltraCanvasDialogManager::ShowError(
            "No lib/cmake/UltraCanvas/UltraCanvasConfig.cmake under " + chosen +
            ".\n\n\"Download\" fetches and unpacks " +
            SdkArchiveName(profile_.platform, FrameworkVersion(), profile_.architecture) +
            ", or \"Unpack...\" unpacks one you downloaded yourself.",
            "Not an SDK folder", nullptr, window_.get());
        return;
    }
    if (sdkPrefixInput_) sdkPrefixInput_->SetText(prefix);
    ReadChoicesFromPanes();
    RefreshFrameworkStep();
    RefreshPlan();
}

namespace {
// "12.3 MB" from a byte count, in integers: a status line, not a number
// anything reads back.
std::string Megabytes(int64_t bytes) {
    const int64_t tenths = (bytes + 50000) / 100000;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
}
} // namespace

void UltraCanvasStartWindow::DownloadSdkArchive(const std::string& version) {
    if (working_) return;
    if (SdkFitsSystem(profile_)) {
        FetchSdkArchive(version);
        return;
    }
    UltraCanvasDialogManager::ShowConfirmation(
        SdkSystemWarning(profile_) + "\n\nDownload it anyway?",
        "The SDK is not made for this system",
        [this, version](bool confirmed) {
            if (confirmed) FetchSdkArchive(version);
            else SetStatus("The SDK was not downloaded. Choose \"A clone, built from source\" to go on.");
        },
        window_.get());
}

void UltraCanvasStartWindow::FetchSdkArchive(const std::string& version) {
    if (working_) return;
    const std::string archiveName = SdkArchiveName(profile_.platform, version, profile_.architecture);
    if (!SdkDownloadAvailable()) {
        OpenURL(SdkDownloadUrl(profile_.platform, version, profile_.architecture));
        SetStatus("Download " + archiveName + " in the browser, then Unpack... it.");
        return;
    }
    const std::string folder = UltraCanvasNativeDialogs::SelectFolder(
        "Where should the SDK go? It is unpacked there.", profile_.homeDirectory, window_.get());
    if (folder.empty()) return;

    if (worker_.joinable()) worker_.join();
    working_ = true;
    SetBusy(true);
    SetStatus("Downloading " + archiveName + "...");
    const SystemProfile profile = profile_;
    worker_ = std::thread([this, profile, version, archiveName, folder]() {
        // At most four status lines a second: progress fires per chunk.
        auto last = std::chrono::steady_clock::now() - std::chrono::seconds(1);
        const auto progress = [this, archiveName, &last](int64_t now, int64_t total) {
            const auto t = std::chrono::steady_clock::now();
            if (t - last < std::chrono::milliseconds(250)) return;
            last = t;
            std::string text = "Downloading " + archiveName + ": " + Megabytes(now);
            if (total > 0) {
                text += " of " + Megabytes(total) + " (" + std::to_string(now * 100 / total) + "%)";
            }
            RunOnUiThread([this, text]() { SetStatus(text); });
        };
        const SdkDownloadResult result =
            DownloadSdk(profile.platform, version, profile.architecture, folder, progress);
        RunOnUiThread([this, result, archiveName]() {
            working_ = false;
            SetBusy(false);
            if (!result.ok) {
                SetStatus(archiveName + " was not downloaded.");
                UltraCanvasDialogManager::ShowError(result.error, "Download the SDK", nullptr, window_.get());
                return;
            }
            // Unchecked only in a build without SHA-256; say so, then go on.
            if (!result.verified) {
                SetStatus(archiveName + " downloaded, but this build cannot check its SHA-256 (" +
                          result.sha256 + "). Unpacking...");
            }
            StartUnpack(result.archive);
        });
    });
}

void UltraCanvasStartWindow::UnpackSdk() {
    if (working_) return;
    FileDialogOptions options;
    options.title = "Which SDK archive did you download?";
    options.initialDirectory = profile_.homeDirectory;
    options.parentWindow = window_.get();
    options.registerAsRecent = false;
    options.AddFilter("SDK archives", std::vector<std::string>{ "zip", "xz", "gz" });
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& archive) {
        if (result != DialogResult::OK || archive.empty()) return;
        StartUnpack(archive);
    });
}

void UltraCanvasStartWindow::StartUnpack(const std::string& archive) {
    if (working_) return;
    // Beside the archive: unpacked, it is a folder named like it.
    const std::string folder = PathToUtf8(PathFromUtf8(archive).parent_path());
    const std::string archiveName = PathToUtf8(PathFromUtf8(archive).filename());

    if (worker_.joinable()) worker_.join();
    working_ = true;
    SetBusy(true);
    SetStatus("Unpacking " + archiveName + "...");
    const SystemProfile profile = profile_;
    worker_ = std::thread([this, archive, folder, profile]() {
        std::string error;
        const RunResult unpack = RunStep(UnpackStep(archive, folder), profile);
        bool ok = unpack.Succeeded();
        if (!ok) error = unpack.started ? "tar could not unpack the archive:\n" + unpack.output
                                       : unpack.error;
        std::string prefix;
        if (ok) {
            // The folder named like the archive first: the download folder
            // may hold other SDKs.
            prefix = FindSdkPrefix(SdkUnpackedFolder(archive));
            if (prefix.empty()) prefix = FindSdkPrefix(folder);
            if (prefix.empty()) {
                ok = false;
                error = "The archive was unpacked, but no lib/cmake/UltraCanvas/UltraCanvasConfig.cmake "
                        "was found under " + folder;
            }
        }
        RunOnUiThread([this, ok, error, prefix]() {
            working_ = false;
            SetBusy(false);
            if (!ok) {
                SetStatus("The SDK was not unpacked.");
                UltraCanvasDialogManager::ShowError(error, "Unpack the SDK", nullptr, window_.get());
                return;
            }
            if (sdkPrefixInput_) sdkPrefixInput_->SetText(prefix);
            ReadChoicesFromPanes();
            RefreshFrameworkStep();
            RefreshPlan();
            for (auto& step : plan_.steps) if (step.kind == StepKind::Download) step.done = true;
            if (stepper_) stepper_->SetStepError(static_cast<int>(Step::Framework), false);
            RefreshUpdateRow();
            SetStatus("SDK unpacked into " + prefix + ". Next goes on to a new project; "
                      "Move a project... points an existing one at it.");
        });
    });
}

void UltraCanvasStartWindow::StartUpdateCheck() {
    if (updateChecking_) return;
    if (updateWorker_.joinable()) updateWorker_.join();
    updateAsked_ = true;
    updateChecking_ = true;
    if (updateText_) updateText_->SetText("asking " + SdkLatestUrl() + "...");
    if (updateCheckButton_) updateCheckButton_->SetDisabled(true);
    const SystemProfile profile = profile_;
    const std::string installed = InstalledSdkVersion();
    updateWorker_ = std::thread([this, profile, installed]() {
        const SdkUpdateCheck check = CheckSdkUpdate(profile.platform, installed, profile.architecture);
        RunOnUiThread([this, check]() {
            update_ = check;
            updateChecking_ = false;
            if (updateCheckButton_) updateCheckButton_->SetDisabled(false);
            RefreshUpdateRow();
        });
    });
}

std::string UltraCanvasStartWindow::InstalledSdkVersion() const {
    const std::string prefix = sdkPrefixInput_ ? sdkPrefixInput_->GetText() : "";
    const std::string fromPrefix = SdkPrefixVersion(prefix);
    return fromPrefix.empty() ? FrameworkVersion() : fromPrefix;
}

void UltraCanvasStartWindow::RefreshUpdateRow() {
    if (!updateText_) return;
    std::string offered;   // the version to download; empty: none
    std::string text;
    if (updateChecking_) {
        text = "asking " + SdkLatestUrl() + "...";
    } else if (!updateAsked_) {
        text = SdkDownloadAvailable() ? "not asked yet"
                                      : "this build cannot ask; the newest is named in " + SdkLatestUrl();
    } else if (!update_.ok) {
        text = update_.error;   // a sentence of its own
    } else {
        // Measured against the SDK in the prefix field now, which a
        // Download, Unpack... or Find... may have changed since the check.
        const std::string installed = InstalledSdkVersion();
        const bool newer = CompareVersions(update_.latest, installed) > 0;
        if (!newer) {
            text = update_.latest + " - the SDK in use (" + installed + ") is the newest";
        } else {
            offered = SdkVersionToOffer(update_, installed);
            if (offered.empty()) {
                text = update_.latest + " is out, without " + update_.archive + " yet";
            } else {
                text = offered + " is newer than " + installed;
                if (offered != update_.latest) text += "; " + update_.latest + " has no SDK for this machine yet";
            }
        }
    }
    const bool offer = !offered.empty();
    updateText_->SetText(text);
    if (updateDownloadButton_) {
        updateDownloadButton_->SetVisible(offer);
        if (offer) {
            updateDownloadButton_->SetText("Download " + offered);
            Theme::FitToLabel(updateDownloadButton_, 150);
            updateDownloadButton_->SetDisabled(working_);
        }
    }
    if (updateStartRow_) {
        updateStartRow_->SetVisible(offer);
        if (offer && updateStartLink_) {
            const std::string url = StartAppDownloadUrl(profile_.platform, offered, profile_.architecture);
            const std::string label = StartAppArchiveName(profile_.platform, offered, profile_.architecture) +
                                      " - its checks know what the new SDK needs";
            updateStartLink_->SetText("<u>" + Theme::EscapeMarkup(label) + "</u>");
            LabelTextLink link;
            link.startByte = 0;
            link.endByte = static_cast<int>(label.size());
            link.href = url;
            updateStartLink_->SetTextLinks({ link });
            updateStartLink_->SetShowLinkTooltips(true);
        }
    }
    if (paneHost_) paneHost_->InvalidateLayout();
}

void UltraCanvasStartWindow::MoveProjectToSdk() {
    if (working_) return;
    const std::string prefix = sdkPrefixInput_ ? sdkPrefixInput_->GetText() : "";
    const std::string sdk = FindSdkPrefix(prefix);
    if (sdk.empty()) {
        UltraCanvasDialogManager::ShowError(
            "Set the SDK prefix first: Download, Unpack... or Find... the SDK the project should use.",
            "No SDK", nullptr, window_.get());
        return;
    }
    const std::string start = choices_.projectFolder.empty() ? profile_.homeDirectory : choices_.projectFolder;
    const std::string folder = UltraCanvasNativeDialogs::SelectFolder(
        "Which project should use this SDK? (the folder with its CMakePresets.json)", start, window_.get());
    if (folder.empty()) return;
    const RepointResult result = RepointProjectSdk(folder, sdk);
    if (!result.ok) {
        UltraCanvasDialogManager::ShowError(result.error, "The project was not moved", nullptr, window_.get());
        return;
    }
    const std::string version = SdkPrefixVersion(sdk);
    std::string message;
    if (!result.changed) {
        message = result.presets + " already uses this SDK.";
    } else {
        message = result.presets + " now uses the SDK" + (version.empty() ? "" : " " + version) + " in\n" + sdk;
        if (!result.oldPrefix.empty()) message += "\n\ninstead of\n" + result.oldPrefix;
    }
    if (result.cacheRemoved) {
        message += "\n\nbuild/CMakeCache.txt was removed, so the next configure finds the new SDK.";
    }
    message += "\n\nBuild it again: cmake --preset default, then cmake --build --preset default.";
    UltraCanvasDialogManager::ShowInformation(message, "Project moved", nullptr, window_.get());
    SetStatus(result.changed ? "The project in " + folder + " now uses " + sdk + "."
                             : "The project in " + folder + " already used " + sdk + ".");
}

void UltraCanvasStartWindow::CreateProject() {
    ReadChoicesFromPanes();
    if (choices_.projectFolder.empty()) {
        UltraCanvasDialogManager::ShowError("Choose a project folder first.", "No folder", nullptr, window_.get());
        return;
    }
    ProjectOptions options;
    options.folder = choices_.projectFolder;
    options.appName = choices_.appName;
    options.useSdk = choices_.useSdk;
    options.sdkPrefix = sdkPrefixInput_ ? sdkPrefixInput_->GetText() : "";
    options.withAiNotes = choices_.useAi;
    options.assistant = choices_.assistant;
    const ProjectResult result = ScaffoldProject(options);
    if (!result.ok) {
        UltraCanvasDialogManager::ShowError(result.error, "The project was not created", nullptr, window_.get());
        return;
    }
    for (auto& step : plan_.steps) if (step.kind == StepKind::Scaffold) step.done = true;
    projectCreated_ = true;

    projectBuilt_ = false;
    buildFailed_ = false;
    if (stepper_) stepper_->SetStepError(static_cast<int>(Step::Project), false);

    // What was written, and what the Build step does with it.
    std::string done = "### Written\n\n";
    for (const auto& path : result.written) done += "- `" + path + "`\n";
    done += "\n### Next\n\n";
    done += "The Build step compiles the project with `cmake --preset default` and "
            "`cmake --build --preset default`, the way you would from a terminal.\n";
    if (options.useSdk && options.sdkPrefix.empty()) {
        done += "\nThe SDK prefix is empty: unpack the SDK (step 4) and set `CMAKE_PREFIX_PATH` in `CMakePresets.json` first.\n";
    }
    if (choices_.useAi) {
        done += "\nAfter the build, open the folder with **" + AssistantName(choices_.assistant) +
                "** and paste the first prompt as the first message.\n";
    }
    if (doneView_) doneView_->SetText(done, false);
    OnEnterStep(static_cast<int>(Step::Project));
    if (paneHost_) paneHost_->InvalidateLayout();
    SetStatus("Project created in " + options.folder + ". Next compiles it.");
}

void UltraCanvasStartWindow::StartBuild() {
    if (working_) return;
    ReadChoicesFromPanes();
    if (!projectCreated_ || choices_.projectFolder.empty()) {
        UltraCanvasDialogManager::ShowError("Create the project in step 5 first.", "No project", nullptr, window_.get());
        return;
    }
    if (worker_.joinable()) worker_.join();
    working_ = true;
    buildFailed_ = false;
    SetBusy(true);
    if (buildBadge_) { buildBadge_->SetText("building..."); buildBadge_->SetVariant(BadgeVariant::Neutral); }
    if (buildOutput_) buildOutput_->SetText("");
    SetStatus("Building... the first build takes a minute.");
    const std::string folder = choices_.projectFolder;
    const SystemProfile profile = profile_;
    worker_ = std::thread([this, folder, profile]() {
        // Each command's line and output reach the console as they come.
        OutputBatcher batch([this](std::function<void()> action) { RunOnUiThread(std::move(action)); },
                            [this](const std::string& text) { if (buildOutput_) buildOutput_->AppendText(text); });
        const BuildResult result = BuildProject(folder, profile, [&batch](const std::string& text) {
            batch.Add(text);
        });
        RunOnUiThread([this, result, folder]() {
            working_ = false;
            projectBuilt_ = result.Succeeded();
            buildFailed_ = !projectBuilt_;
            if (buildOutput_) {
                if (!result.started && !result.error.empty() && result.output.find(result.error) == std::string::npos) {
                    buildOutput_->AppendText(result.error + "\n");
                }
                buildOutput_->AppendText(projectBuilt_ ? "\n[built]\n"
                                         : "\n[failed, exit " + std::to_string(result.exitCode) + "]\n");
            }
            if (stepper_) stepper_->SetStepError(static_cast<int>(Step::Build), buildFailed_);
            SetBusy(false);
            RefreshBuildStep();
            if (projectBuilt_) {
                SetStatus("Built. The application is in " + folder + "/build. That was the last step.");
            } else if (!result.started) {
                SetStatus(result.error);
            } else if (!result.configured) {
                SetStatus("cmake could not configure the project; see the output. The SDK prefix in CMakePresets.json is the usual cause.");
            } else {
                SetStatus("The compiler reported an error; see the output.");
            }
        });
    });
}

void UltraCanvasStartWindow::CopyReport() {
    ReadChoicesFromPanes();
    RefreshPlan();
    SetStatus(SetClipboardText(RenderReport(plan_)) ? "Report copied to the clipboard."
                                                    : "The clipboard could not be written.");
}

void UltraCanvasStartWindow::CopyPrompt() {
    ReadChoicesFromPanes();
    SetStatus(SetClipboardText(FirstPrompt(choices_)) ? "Prompt copied to the clipboard."
                                                      : "The clipboard could not be written.");
}

void UltraCanvasStartWindow::ShowGuideDialog() {
    DialogConfig config;
    config.title      = "The way in";
    config.width      = 820;
    config.height     = 560;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(Theme::kPagePadding);
    Theme::Fill(dialog, Theme::PageBackground);

    std::shared_ptr<UltraCanvasSegmentedControl> picker;
    std::shared_ptr<UltraCanvasTextArea> view;
    auto card = BuildGuideCard("ucsGuideDialog", picker, view, 400);
    // The dialog's own view follows its own picker; raw pointers, since the
    // dialog owns both (AGENTS.md: no shared_ptr in a callback).
    auto* viewRaw = view.get();
    const SystemProfile profile = profile_;
    picker->onSegmentSelected = [viewRaw, profile](int index) {
        const Platform platform = kPlatforms[index];
        viewRaw->SetText(PlatformGuide(platform, FrameworkVersion(), GuideArchitecture(profile, platform)), false);
    };
    dialog->AddChild(card);

    auto row = Theme::MakeRow("ucsGuideDialogRow");
    row->AddStretchSpacer(1);
    auto close = Theme::MakeButton("ucsGuideDialogClose", "Close", true, 90);
    close->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    row->AddChild(close);
    dialog->AddChild(row);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
}

void UltraCanvasStartWindow::ShowReportDialog() {
    ReadChoicesFromPanes();
    RefreshPlan();
    DialogConfig config;
    config.title      = "The report";
    config.width      = 820;
    config.height     = 560;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(Theme::kPagePadding);
    Theme::Fill(dialog, Theme::PageBackground);

    auto card = Theme::MakeCard("ucsReportDialogCard");
    auto text = Theme::MakeConsole("ucsReportDialogText", 420, /*dark=*/false);
    text->SetText(RenderReport(plan_));
    Theme::Grow(text);
    card->AddChild(text);
    Theme::GrowCard(card);
    dialog->AddChild(card);

    auto row = Theme::MakeRow("ucsReportDialogRow");
    auto hint = Theme::MakeText("ucsReportDialogHint",
        "The system, the checks, the plan and the notes as text - for a colleague, an issue or the assistant.",
        Theme::kSizeBody, Theme::TextSecondary);
    hint->layoutItem.SetFlexGrow(1);
    row->AddChild(hint);
    auto copy = Theme::MakeButton("ucsReportDialogCopy", "Copy", true, 90);
    copy->onClick = [this]() { CopyReport(); };
    row->AddChild(copy);
    auto close = Theme::MakeButton("ucsReportDialogClose", "Close", false, 90);
    close->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    row->AddChild(close);
    dialog->AddChild(row);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
}

// ===== VIEW UPDATES =========================================================

void UltraCanvasStartWindow::ReadChoicesFromPanes() {
    for (const auto& [group, box] : groupBoxes_) choices_.Set(group, box->IsChecked());
    if (wayPicker_) {
        choices_.useSdk = wayPicker_->GetSelectedIndex() == 0;
        choices_.cloneFramework = !choices_.useSdk;
    }
    if (aiBox_)    choices_.useAi = aiBox_->IsChecked() && choices_.assistant != Assistant::NoAssistant;
    if (cloudBox_) choices_.cloudOnly = cloudBox_->IsChecked() && choices_.useAi;
    if (appNameInput_ && !appNameInput_->GetText().empty()) choices_.appName = appNameInput_->GetText();
    if (folderInput_) choices_.projectFolder = folderInput_->GetText();
}

void UltraCanvasStartWindow::RefreshCheckRows() {
    if (!checksList_) return;
    checksList_->ClearChildren();
    DependencyGroup current = DependencyGroup::Toolchain;
    for (size_t i = 0; i < checks_.size(); ++i) {
        const CheckResult& c = checks_[i];
        const std::string id = "ucsCheck" + std::to_string(i);
        if (i == 0 || c.group != current) {
            checksList_->AddChild(Theme::MakeLine(id + ".group", DependencyGroupTitle(c.group), 24,
                                                  Theme::kSizeBody + 1.0f, Theme::TextPrimary,
                                                  FontWeight::Bold));
            current = c.group;
        }
        const bool there = c.checked && c.present && c.versionOk;
        auto row = Theme::MakeRow(id, Theme::kRowHeight + 2.0f);
        if (there || c.packageName.empty()) {
            // Installed, or nothing here installs it: the switch only reports.
            auto indicator = Theme::MakeIndicatorSwitch(id + ".switch", there);
            indicator->SetAccessibleName(c.title + (there ? ": installed" : c.checked ? ": missing" : ": not checked"));
            row->AddChild(indicator);
        } else {
            // Missing or unchecked: on installs it with the rest, off leaves it
            // out. The rows stay; only the plan, the preview and the badge
            // follow (rebuilding the rows here would delete this switch).
            const std::string dependencyId = c.dependencyId;
            const std::string name = c.title + (c.checked ? ": missing" : ": not checked");
            auto choice = Theme::MakeChoiceSwitch(id + ".switch", !choices_.Skips(dependencyId));
            choice->SetAccessibleName(name + (choice->IsChecked() ? ", will be installed" : ", switched off"));
            auto* raw = choice.get();
            choice->onStateChanged = [this, raw, dependencyId, name](CheckedState, CheckedState state) {
                const bool on = state == CheckedState::Checked;
                choices_.SetSkipped(dependencyId, !on);
                raw->SetAccessibleName(name + (on ? ", will be installed" : ", switched off"));
                RefreshPlan();
                RefreshInstallBadge();
            };
            row->AddChild(choice);
        }
        const std::string detail = CheckDetail(c);
        const bool warns = c.checked && !there;
        auto text = Theme::MakeText(id + ".text", "", Theme::kSizeBody);
        text->SetTextIsMarkup(true);
        // The detail's colour is part of the markup: written again when the look changes.
        UltraCanvasThemeFollow::Style(text, "markup",
            [title = c.title, detail, warns](UltraCanvasLabel& label, const UltraCanvasTheme&) {
                const Color detailColor = warns ? Theme::WarnText() : Theme::TextSecondary();
                label.SetText("<b>" + Theme::EscapeMarkup(title) + "</b>" +
                              (detail.empty() ? std::string()
                                              : "   <span foreground=\"" + detailColor.ToHexString() + "\">" +
                                                    Theme::EscapeMarkup(detail) + "</span>"));
            });
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        row->AddChild(text);
        checksList_->AddChild(row);
    }
    checksList_->InvalidateLayout();
    checksList_->RequestRedraw();
    RefreshInstallBadge();
}

void UltraCanvasStartWindow::RefreshInstallBadge() {
    if (!installBadge_) return;
    size_t missing = 0, skipped = 0;
    for (const CheckResult& c : checks_) {
        if (!c.checked || (c.present && c.versionOk)) continue;
        ++missing;
        if (choices_.Skips(c.dependencyId)) ++skipped;
    }
    {
        if (checks_.empty()) {
            installBadge_->SetText("not checked yet");
            installBadge_->SetVariant(BadgeVariant::Neutral);
        } else if (missing == 0) {
            installBadge_->SetText("everything installed");
            installBadge_->SetVariant(BadgeVariant::Successful);
        } else {
            installBadge_->SetText(std::to_string(missing) + " missing" +
                                   (skipped ? ", " + std::to_string(skipped) + " off" : std::string()));
            installBadge_->SetVariant(BadgeVariant::Warning);
        }
    }
}

bool UltraCanvasStartWindow::CanInstall() const {
    // A manager that was found, or MSYS2 that the plan sets up first.
    if (plan_.MissingCount() == 0) return false;
    bool any = false, setsUp = false;
    for (const auto& step : plan_.steps) {
        if (step.kind != StepKind::Install || step.argv.empty()) continue;
        any = true;
        setsUp |= step.setsUpPackageManager;
    }
    return any && (setsUp || !profile_.packageManagerPath.empty());
}

void UltraCanvasStartWindow::RefreshInstallPreview() {
    if (!installSummary_) return;
    // The sentence, then the command on a line of its own in the code colour.
    const std::string preview = InstallPreview(plan_);
    const size_t newline = preview.find('\n');
    installSummary_->SetText(preview.substr(0, newline));
    if (installCommand_) {
        installCommand_->SetText(newline == std::string::npos ? std::string() : preview.substr(newline + 1));
        installCommand_->SetVisible(newline != std::string::npos);
    }
    if (installButton_) installButton_->SetDisabled(working_ || !CanInstall());
}

void UltraCanvasStartWindow::RefreshFrameworkStep() {
    const bool sdk = !wayPicker_ || wayPicker_->GetSelectedIndex() == 0;
    const std::string prefix = sdkPrefixInput_ ? sdkPrefixInput_->GetText() : "";
    if (sdkRow_) sdkRow_->SetVisible(sdk);
    const bool sdkFits = SdkFitsSystem(profile_);
    if (sdkWarning_) sdkWarning_->SetVisible(sdk && !sdkFits);
    if (moveProjectButton_) moveProjectButton_->SetDisabled(working_ || prefix.empty());
    RefreshUpdateRow();
    if (frameworkBadge_) {
        if (!sdk) {
            frameworkBadge_->SetText("clone and build");
            frameworkBadge_->SetVariant(BadgeVariant::Info);
        } else if (!sdkFits) {
            frameworkBadge_->SetText("made for Ubuntu " + std::string(kSdkUbuntuVersion));
            frameworkBadge_->SetVariant(BadgeVariant::Warning);
        } else if (prefix.empty()) {
            frameworkBadge_->SetText("no SDK yet");
            frameworkBadge_->SetVariant(BadgeVariant::Warning);
        } else {
            frameworkBadge_->SetText("SDK found");
            frameworkBadge_->SetVariant(BadgeVariant::Successful);
        }
    }
    if (frameworkView_) {
        std::string text;
        if (sdk) {
            text += "The SDK is the framework already built: the headers, the libraries, the plug-ins and the "
                    "CMake package that `find_package(UltraCanvas)` reads "
                    "([Docs/UltraCanvasSDK.md](https://github.com/ULTRA-OS-Project/UltraCanvas/blob/main/Docs/UltraCanvasSDK.md)).\n\n";
            text += "1. **Download** fetches the archive named above from " + SdkDownloadBase() +
                    " into a folder you choose, checks it against the version's `SHA256SUMS`, unpacks it "
                    "there and fills the prefix in.\n";
            text += "2. **Unpack...** does the same for an archive you downloaded yourself "
                    "(from the address above, or from the GitHub release).\n";
            text += "3. Or unpack it yourself and use **Find...** to point at the folder.\n";
            text += "4. The prefix goes into the project's `CMakePresets.json` as `CMAKE_PREFIX_PATH`.\n";
            text += "5. **Newest SDK** asks " + SdkLatestUrl() + " for the newest release (or, while that "
                    "has no SDK for this machine, the newest one that has). When it is newer "
                    "than the SDK in use, **Download** it, then **Move a project...** points an existing "
                    "project at it. The UltraCanvasStart of that release is linked too: its Tools step "
                    "knows what the newer SDK needs.\n";
            if (!prefix.empty()) text += "\nThe prefix is `" + prefix + "`.\n";
            else text += "\nWithout a prefix the project is still written; set `CMAKE_PREFIX_PATH` in `CMakePresets.json` later.\n";
        } else {
            const std::string destination = choices_.projectFolder.empty()
                ? std::string("UltraCanvas") : choices_.projectFolder + "/../UltraCanvas";
            const PlanStep clone = CloneStep(destination);
            text += "The framework is cloned next to the project and built with CMake; the project's "
                    "`CMakeLists.txt` expects the checkout at `../UltraCanvas`.\n\n";
            text += "1. `" + DisplayCommand(clone.argv, false) + "`\n";
            text += "2. Build it the way step 1 of [Docs/GettingStarted.md]"
                    "(https://github.com/ULTRA-OS-Project/UltraCanvas/blob/main/Docs/GettingStarted.md) says for " +
                    PlatformName(profile_.platform) + ".\n";
            text += "3. Create the project (step 5); it finds the checkout by that path.\n";
        }
        frameworkView_->SetText(text, false);
    }
    if (paneHost_) paneHost_->InvalidateLayout();
}

void UltraCanvasStartWindow::RefreshBuildStep() {
    ReadChoicesFromPanes();
    if (buildCommands_) {
        // The commands for the folder; nothing to show without a project (the
        // badge and the status line say so).
        buildCommands_->SetText(projectCreated_ ? BuildCommandsText(choices_.projectFolder) : "");
        buildCommands_->SetVisible(projectCreated_);
    }
    if (buildButton_) buildButton_->SetDisabled(working_ || !projectCreated_);
    if (buildBadge_) {
        if (working_) { buildBadge_->SetText("building..."); buildBadge_->SetVariant(BadgeVariant::Neutral); }
        else if (projectBuilt_) { buildBadge_->SetText("built"); buildBadge_->SetVariant(BadgeVariant::Successful); }
        else if (buildFailed_) { buildBadge_->SetText("failed"); buildBadge_->SetVariant(BadgeVariant::Warning); }
        else { buildBadge_->SetText(projectCreated_ ? "not built yet" : "no project yet"); buildBadge_->SetVariant(BadgeVariant::Neutral); }
    }
    if (promptCard_) promptCard_->SetVisible(choices_.useAi);
    if (paneHost_) paneHost_->InvalidateLayout();
}

void UltraCanvasStartWindow::RefreshPlan() {
    const std::vector<CheckResult> checks = choices_.platform == profile_.platform ? checks_
                                                                                  : std::vector<CheckResult>();
    plan_ = BuildPlan(profile_, choices_, checks);
    if (projectPreview_) {
        ProjectOptions options;
        options.folder = choices_.projectFolder;
        options.appName = choices_.appName;
        options.useSdk = choices_.useSdk;
        options.sdkPrefix = sdkPrefixInput_ ? sdkPrefixInput_->GetText() : "";
        options.withAiNotes = choices_.useAi;
        options.assistant = choices_.assistant;
        projectPreview_->SetText("--- CMakeLists.txt\n" + ProjectCMakeLists(options) +
                                 "\n--- CMakePresets.json\n" + ProjectPresets(options) +
                                 "\n--- main.cpp\n" + ProjectMainCpp(options));
    }
    if (promptText_) promptText_->SetText(FirstPrompt(choices_));
    if (cloudBox_) cloudBox_->SetDisabled(!choices_.useAi);
    RefreshInstallPreview();
}

void UltraCanvasStartWindow::SetBusy(bool busy) {
    if (checkButton_) checkButton_->SetDisabled(busy);
    // The install button is for what the checks found missing and a package
    // manager here can install; otherwise it stays off (CanInstall).
    if (installButton_) installButton_->SetDisabled(busy || !CanInstall());
    if (downloadButton_) downloadButton_->SetDisabled(busy);
    if (unpackButton_) unpackButton_->SetDisabled(busy);
    if (findButton_) findButton_->SetDisabled(busy);
    if (updateDownloadButton_) updateDownloadButton_->SetDisabled(busy);
    if (moveProjectButton_) {
        moveProjectButton_->SetDisabled(busy || !sdkPrefixInput_ || sdkPrefixInput_->GetText().empty());
    }
    if (createButton_) createButton_->SetDisabled(busy);
    if (buildButton_) buildButton_->SetDisabled(busy || !projectCreated_);
    UpdateNavigation();
}

void UltraCanvasStartWindow::SetStatus(const std::string& text) {
    if (statusLabel_) statusLabel_->SetText(text);
}

// ===== THREAD PLUMBING ======================================================

void UltraCanvasStartWindow::RunOnUiThread(std::function<void()> action) {
    std::lock_guard<std::mutex> lock(uiQueueMutex_);
    uiQueue_.push_back(std::move(action));
}

void UltraCanvasStartWindow::DrainUiQueue() {
    std::vector<std::function<void()>> actions;
    {
        std::lock_guard<std::mutex> lock(uiQueueMutex_);
        actions.swap(uiQueue_);
    }
    for (auto& action : actions) action();
}

} // namespace UltraCanvasStart
