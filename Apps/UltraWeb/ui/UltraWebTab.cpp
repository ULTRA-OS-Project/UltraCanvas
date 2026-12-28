// Apps/UltraWeb/ui/UltraWebTab.cpp
// One browser tab (UltraWebTab.h): what used to be the whole window's page
// or app, now one per tab.
// Version: 0.5.1 - the error title and the permission bar follow the dark look
// Version: 0.5.0 - titles, statuses and errors in the user's language (Tr)
// Version: 0.4.0 - apps' calls: WebSockets and UltraRTC services, the device
//                  permission bar (kept per origin, PermissionStore)
// Version: 0.3.0 - pages carry the browser's cookies (SharedCookieJar)
// Version: 0.2.0 - target="_blank" links go to the window (a new tab)
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraWebTab.h"

#include "../host/UltraWebCookies.h"
#include "../host/UltraWebFetch.h"
#include "../host/UltraWebPages.h"
#include "../host/UltraWebPermissions.h"
#include "../host/UltraWebStorage.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "WasmHost/UltraCanvasWasmHost.h"

#include <cstdio>

using namespace UltraCanvas;

namespace UltraWeb {

namespace {

void AppLog(const std::string& line) { std::fprintf(stderr, "[UltraWeb app] %s\n", line.c_str()); }

// The services an app reaches beside its elements (GuestServices), real
// ones: the application's timers, UltraNet for fetch and WebSockets, a store
// on disk per origin, the system clipboard, UltraRTC for peer connections.
GuestServices RealServices(const std::string& address, std::function<void(std::function<void()>)> post,
                           std::function<void(const std::string&, std::function<void(bool)>)> askPermission) {
    GuestServices services;
    services.startTimer = [](uint32_t ms, bool repeat, std::function<void()> fire) -> uint32_t {
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return 0;
        return app->StartTimer(ms, repeat, [fire](TimerId) { fire(); });
    };
    services.stopTimer = [](uint32_t id) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(id);
    };
    services.fetch = MakeNetworkFetch(post);
    std::string problem;
    services.storage = UltraWebStorage::Open(UltraWebStorage::DefaultDirectory(),
                                             UltraWebStorage::PartitionFor(address), problem);
    if (!problem.empty()) AppLog("UltraWeb: storage kept in memory only: " + problem);
    services.writeClipboard = [](const std::string& text) { return SetClipboardText(text); };
    services.webSocket = MakeNetworkSockets(post);
    services.rtc = MakeEngineRtc(post);
    services.askPermission = std::move(askPermission);
    return services;
}

} // namespace

UltraWebTab::UltraWebTab(const std::string& id, Host host)
    : host_(std::move(host)), loader_(host_.post) {
    // The page: the permission bar while an app asks for a device, then the area.
    page_ = CreateContainer(id + "Page", 0, 0, 0, 0);
    page_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    page_->layoutItem.SetFlexGrow(1);
    page_->layoutItem.SetFlexShrink(1);
    page_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ContainerStyle pagePlain;
    pagePlain.autoShowScrollbars = false;
    page_->SetContainerStyle(pagePlain);

    bar_ = CreateContainer(id + "PermissionBar", 0, 0, 0, 0);
    bar_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar_->layout.SetFlexGap(8);
    bar_->SetPadding(8);
    // A soft yellow the theme's ink reads on: dark amber under the dark looks' white.
    UltraCanvasThemeFollow::Style(bar_, "fill", [](UltraCanvasContainer& bar, const UltraCanvasTheme& theme) {
        bar.SetBackgroundColor(theme.dark ? Color(72, 58, 16) : Color(255, 244, 206));
    });
    bar_->SetContainerStyle(pagePlain);
    barText_ = CreateLabel(id + "PermissionText", "");
    barText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    barText_->SetWrap(TextWrap::WrapWord);
    allow_ = CreateButton(id + "PermissionAllow", 0, 0, 90, 28, Tr("Allow"));
    block_ = CreateButton(id + "PermissionBlock", 0, 0, 90, 28, Tr("Block"));
    allow_->SetOnClick([this]() { AnswerPermission(true); });
    block_->SetOnClick([this]() { AnswerPermission(false); });
    bar_->AddChild(barText_);
    bar_->AddChild(allow_);
    bar_->AddChild(block_);

    // UC_ROOT_HANDLE: a flex column the app fills; how its children sit
    // across it is the app's to say (UC_PROP_ALIGN), start until then.
    area_ = CreateContainer(id, 0, 0, 0, 0);
    area_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Start);
    area_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    area_->layoutItem.SetFlexGrow(1);
    area_->layoutItem.SetFlexShrink(1);
    area_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ContainerStyle plain;
    plain.autoShowScrollbars = false;
    area_->SetContainerStyle(plain);
    page_->AddChild(area_);

    errorTitle_ = CreateLabel(id + "ErrorTitle", "");
    errorTitle_->SetFontSize(16);
    UltraCanvasThemeFollow::Ink(errorTitle_, &ThemeRoles::danger);
    errorDetail_ = CreateLabel(id + "ErrorDetail", "");
    errorDetail_->SetWrap(TextWrap::WrapWord);

    // Web pages: the HTML reader on UltraNet. The view joins the area while
    // a page is shown.
    webView_ = std::make_shared<UltraCanvasWebView>(id + "WebView");
    webView_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    webView_->layoutItem.SetFlexGrow(1);
    webView_->layoutItem.SetFlexShrink(1);
    webView_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    webView_->SetServices(MakePageServices(host_.post, SharedCookieJar()));
    webView_->SetScheduler(host_.post);
    HTML::BuildOptions pageOptions;
    pageOptions.style.baseFontSizePx = 16.f;
    pageOptions.linkTooltips = false;          // the status bar shows the address
    webView_->SetBuildOptions(pageOptions);
    webView_->onUrlChanged = [this](const std::string& url) {
        address_ = url;
        Changed();
    };
    webView_->onTitleChanged = [this](const std::string&) { Changed(); };
    webView_->onLoadingChanged = [this](bool loading) {
        SetStatus(loading ? TrF("Loading {0}\xE2\x80\xA6", address_) : address_);
    };
    webView_->onLinkHovered = [this](const std::string& url) {
        SetStatus(url.empty() ? address_ : url);
    };
    webView_->onExternalLink = [this](const std::string& url) {
        SetStatus(TrF("Opening {0} with the system\xE2\x80\xA6", url));
        OpenURL(url);
    };
    if (host_.onOpenInNewTab) {
        webView_->onOpenInNewWindow = [this](const std::string& url) { host_.onOpenInNewTab(*this, url); };
    }
    // A file input's button: the system's (or the framework's) file dialog,
    // filtered by the input's accept="" list where it names extensions.
    webView_->onChooseFiles = [](bool multiple, const std::string& accept,
                                 std::function<void(std::vector<std::string>)> done) {
        FileDialogOptions options;
        options.title = multiple ? Tr("Choose files to upload") : Tr("Choose a file to upload");
        std::vector<std::string> extensions = AcceptExtensions(accept);
        if (!extensions.empty()) options.filters.emplace_back(Tr("Accepted files"), extensions);
        options.filters.emplace_back(Tr("All files"), std::vector<std::string>{ "*" });
        if (multiple) {
            UltraCanvasFileLoader::OpenMultipleFilesDialog(options,
                [done](DialogResult result, const std::vector<std::string>& paths) {
                    done(result == DialogResult::OK ? paths : std::vector<std::string>{});
                });
        } else {
            UltraCanvasFileLoader::OpenFileDialog(options, [done](DialogResult result, const std::string& path) {
                done(result == DialogResult::OK && !path.empty() ? std::vector<std::string>{ path }
                                                                 : std::vector<std::string>{});
            });
        }
    };
    webView_->onNonHtml = [this](const HTML::LoadedPage& page) {
        // An app served without .wasm in its address runs; anything else
        // that is no page is a file to save.
        if (!page.attachment && page.contentType.find("application/wasm") != std::string::npos) RunApp(page.url);
        else if (host_.onDownload) host_.onDownload(*this, page);
    };
}

UltraWebTab::~UltraWebTab() {
    alive_.reset();
    loader_.Cancel();
    guest_.reset();
    if (showingPage_) webView_->Stop();
    webView_->onUrlChanged = nullptr;
    webView_->onTitleChanged = nullptr;
    webView_->onLoadingChanged = nullptr;
    webView_->onLinkHovered = nullptr;
    webView_->onExternalLink = nullptr;
    webView_->onOpenInNewWindow = nullptr;
    webView_->onNonHtml = nullptr;
}

std::string UltraWebTab::Title() const {
    // The view's own: a download keeps the page, and its title, on show.
    if (showingPage_) {
        const std::string title = webView_->GetTitle();
        if (!title.empty()) return title;
    }
    if (!address_.empty()) return address_;
    return Tr("New tab");
}

void UltraWebTab::Navigate(const std::string& address) {
    const std::string target = UltraWebLoader::Normalise(address);
    if (IsAppAddress(target)) RunApp(target);
    else OpenPage(ToPageUrl(target));
}

void UltraWebTab::Reload() {
    if (showingPage_) webView_->Reload();
    else if (!address_.empty()) Navigate(address_);
}

void UltraWebTab::GoBack() { if (showingPage_) webView_->GoBack(); }
void UltraWebTab::GoForward() { if (showingPage_) webView_->GoForward(); }
bool UltraWebTab::CanGoBack() const { return showingPage_ && webView_->CanGoBack(); }
bool UltraWebTab::CanGoForward() const { return showingPage_ && webView_->CanGoForward(); }

void UltraWebTab::OpenPage(const std::string& url) {
    loader_.Cancel();
    guest_.reset();
    if (!showingPage_) {
        ClearArea();
        area_->AddChild(webView_);
        showingPage_ = true;
    }
    webView_->Navigate(url);
    area_->InvalidateLayout();
    Changed();
}

void UltraWebTab::RunApp(const std::string& target) {
    if (!UltraCanvasWasm_IsAvailable()) {
        if (showingPage_) { webView_->Stop(); showingPage_ = false; }
        ClearArea();
        address_ = target;
        ShowError(Tr("This UltraWeb cannot run apps"), UltraCanvasWasm_EngineDescription());
        SetStatus(TrF("Not running: {0}", target));
        return;
    }
    address_ = target;
    SetStatus(TrF("Loading {0}\xE2\x80\xA6", target));
    loader_.Load(target, [this](LoadedApp app) { ShowApp(app); });
}

void UltraWebTab::ShowApp(const LoadedApp& app) {
    guest_.reset();
    if (showingPage_) {
        webView_->Stop();
        showingPage_ = false;
    }
    ClearArea();
    address_ = app.address;
    if (!app.ok) {
        ShowError(TrF("Could not open {0}", app.address), app.error);
        SetStatus(Tr("Not loaded"));
        return;
    }

    GuestOptions options;
    options.onLog = AppLog;
    options.address = app.address;
    std::weak_ptr<bool> asking = alive_;
    options.services = RealServices(app.address, host_.post,
        [this, asking](const std::string& device, std::function<void(bool)> answer) {
            if (!asking.expired()) AskPermission(device, std::move(answer));
        });
    std::weak_ptr<bool> alive = alive_;
    options.onFailure = [this, alive](const std::string& message) {
        if (alive.expired()) return;
        guest_.reset();
        ClearArea();
        ShowError(Tr("The app stopped"), message);
        SetStatus(TrF("Stopped: {0}", address_));
    };
    options.defer = host_.post;

    std::string error;
    guest_ = UltraWebGuest::Start(app.module, area_, std::move(options), error);
    if (!guest_) {
        ClearArea();
        ShowError(Tr("The app did not start"), error);
        SetStatus(TrF("Not running: {0}", app.address));
        return;
    }
    SetStatus(TrF("Running {0}", app.address) + "  \xC2\xB7  "
              + TrN("{n} element", "{n} elements", static_cast<long long>(guest_->ElementCount())) + "  \xC2\xB7  "
              + UltraCanvasWasm_EngineDescription());
}

void UltraWebTab::ShowError(const std::string& title, const std::string& detail) {
    errorTitle_->SetText(title);
    errorDetail_->SetText(detail);
    area_->AddChild(errorTitle_);
    area_->AddChild(errorDetail_);
    area_->InvalidateLayout();
    area_->RequestRedraw();
}

// ===== DEVICE PERMISSIONS =====

void UltraWebTab::AskPermission(const std::string& device, std::function<void(bool)> answer) {
    const std::string partition = UltraWebStorage::PartitionFor(address_);
    const PermissionStore::Answer kept = PermissionStore::Shared()->Get(partition, device);
    if (kept != PermissionStore::Answer::NotAsked) {
        // Answered before: on a later turn, as the bar's answer would come.
        const bool allowed = kept == PermissionStore::Answer::Allowed;
        host_.post([answer = std::move(answer), allowed]() { answer(allowed); });
        return;
    }
    questions_.push_back(Question{device, std::move(answer)});
    if (questions_.size() == 1) ShowNextQuestion();
}

void UltraWebTab::ShowNextQuestion() {
    page_->RemoveChild(bar_);
    if (!questions_.empty()) {
        std::string who = UltraWebStorage::PartitionFor(address_);
        if (who.rfind("file://", 0) == 0) who = who.substr(7);
        barText_->SetText(questions_.front().device == "camera" ? TrF("{0} wants to use your camera", who)
                                                                : TrF("{0} wants to use your microphone", who));
        page_->ClearChildren();
        page_->AddChild(bar_);
        page_->AddChild(area_);
    }
    page_->InvalidateLayout();
    page_->RequestRedraw();
}

std::string UltraWebTab::PermissionQuestion() const {
    return questions_.empty() ? std::string() : barText_->GetText();
}

void UltraWebTab::AnswerPermission(bool allowed) {
    if (questions_.empty()) return;
    const std::string device = questions_.front().device;
    PermissionStore::Shared()->Set(UltraWebStorage::PartitionFor(address_), device, allowed);
    // Every question about that device has its answer now.
    std::vector<std::function<void(bool)>> answers;
    for (auto it = questions_.begin(); it != questions_.end();) {
        if (it->device == device) {
            answers.push_back(std::move(it->answer));
            it = questions_.erase(it);
        } else {
            ++it;
        }
    }
    // The bar's own click is running: answer on the next turn, and show the
    // next question (or none) now.
    ShowNextQuestion();
    for (auto& answer : answers) host_.post([answer = std::move(answer), allowed]() { answer(allowed); });
}

void UltraWebTab::DropQuestions() {
    if (questions_.empty()) return;
    questions_.clear();
    ShowNextQuestion();
}

void UltraWebTab::ClearArea() {
    DropQuestions();
    area_->ClearChildren();
    area_->InvalidateLayout();
    area_->RequestRedraw();
}

void UltraWebTab::SetStatus(const std::string& text) {
    status_ = text;
    Changed();
}

void UltraWebTab::Changed() {
    if (host_.onChanged) host_.onChanged(*this);
}

} // namespace UltraWeb
