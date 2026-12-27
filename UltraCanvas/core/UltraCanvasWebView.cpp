// core/UltraCanvasWebView.cpp
// A web page as an element: PageLoader + ElementBuilder + history.
// See include/UltraCanvasWebView.h.
// Version: 1.7.0 - the error page in the user's language (Tr)
// Version: 1.6.0 - SetOpensWebLinks: http(s) links to onExternalLink when off;
//                  ScrollBy; Clear
// Version: 1.5.0 - <video> and <audio> in the framework's video player, kept
//                  across rebuilds of one page (MakeMedia)
// Version: 1.4.0 - onOpenInNewWindow: target="_blank" links go to the host
// Version: 1.3.0 - a download keeps the page on show, its address and history
// Version: 1.2.0 - file inputs choose through onChooseFiles
// Version: 1.1.0 - forms the reader fills in and sends: SetInteractiveForms,
//                  SubmitForm (GET as a navigation, POST through LoadPost); what
//                  was typed survives a rebuild
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasWebView.h"
#include "UltraCanvasApplication.h"
#include "HTMLReader/HTMLParser.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_set>

namespace UltraCanvas {

namespace {

std::string WithoutFragment(const std::string& url) {
    const size_t hash = url.find('#');
    return hash == std::string::npos ? url : url.substr(0, hash);
}

std::string FragmentOf(const std::string& url) {
    const size_t hash = url.find('#');
    return hash == std::string::npos ? std::string() : url.substr(hash + 1);
}

std::string SchemeOf(const std::string& url) {
    const size_t colon = url.find(':');
    if (colon == std::string::npos || colon == 0) return std::string();
    std::string scheme = url.substr(0, colon);
    for (char& c : scheme) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (!std::isalnum(u) && c != '+' && c != '-' && c != '.') return std::string();
        c = static_cast<char>(std::tolower(u));
    }
    return scheme;
}

// "%20" and friends, as a fragment may carry them.
std::string PercentDecoded(const std::string& text) {
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() && hex(text[i + 1]) >= 0 && hex(text[i + 2]) >= 0) {
            out += static_cast<char>(hex(text[i + 1]) * 16 + hex(text[i + 2]));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

} // namespace

UltraCanvasWebView::UltraCanvasWebView(const std::string& identifier, float w, float h)
    : UltraCanvasContainer(identifier, w, h), alive(std::make_shared<bool>(true)) {
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    ContainerStyle own = GetContainerStyle();
    own.autoShowScrollbars = false;
    SetContainerStyle(own);

    // The page scrolls inside this pane; it reflows to the width, so it never
    // scrolls sideways.
    content = std::make_shared<UltraCanvasContainer>(identifier + "_page");
    content->layoutItem.SetFlexGrow(1.f).SetFlexShrink(1.f);
    ContainerStyle style = content->GetContainerStyle();
    style.autoShowScrollbars = true;
    style.autoShowHorizontalScrollbar = false;
    content->SetContainerStyle(style);
    content->SetBackgroundColor(Colors::White);
    AddChild(content);
}

UltraCanvasWebView::~UltraCanvasWebView() {
    *alive = false;
    DropMedia();
}

void UltraCanvasWebView::SetServices(HTML::PageLoaderServices services, HTML::PageLoaderLimits limits) {
    loader = std::make_unique<HTML::PageLoader>(std::move(services), limits);
    loader->onResourcesArrived = [this]() { ScheduleRebuild(); };
}

void UltraCanvasWebView::SetScheduler(std::function<void(std::function<void()>)> post) {
    scheduler = std::move(post);
}

void UltraCanvasWebView::SetBuildOptions(const HTML::BuildOptions& options) {
    baseOptions = options;
    if (page) ScheduleRebuild();
}

void UltraCanvasWebView::Post(std::function<void()> task) {
    std::weak_ptr<bool> weak = alive;
    auto guarded = [weak, task = std::move(task)]() {
        auto living = weak.lock();
        if (living && *living) task();
    };
    if (scheduler) { scheduler(std::move(guarded)); return; }
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) { app->PostToUIThread(std::move(guarded)); return; }
    guarded();
}

// ===== NAVIGATION ============================================================

void UltraCanvasWebView::Navigate(const std::string& url) {
    if (url.empty()) return;
    // Another place on the page on show: scroll there, and remember it.
    if (page && !loading && !FragmentOf(url).empty() &&
        WithoutFragment(url) == WithoutFragment(page->url)) {
        RememberScroll();
        history.resize(static_cast<size_t>(historyIndex + 1));
        history.push_back({ url, GetTitle(), 0 });
        ++historyIndex;
        page->url = url;
        ScrollToFragment(FragmentOf(url));
        if (onUrlChanged) onUrlChanged(url);
        return;
    }
    RememberScroll();
    history.resize(static_cast<size_t>(historyIndex + 1));
    history.push_back({ url, std::string(), 0 });
    ++historyIndex;
    StartLoad(url, 0, /*pushedHistory=*/true);
}

void UltraCanvasWebView::Reload() {
    if (historyIndex < 0) return;
    RememberScroll();
    StartLoad(history[static_cast<size_t>(historyIndex)].url, history[static_cast<size_t>(historyIndex)].scrollY);
}

void UltraCanvasWebView::Stop() {
    if (loader) loader->Cancel();
    SetLoading(false);
}

void UltraCanvasWebView::Clear() {
    Stop();
    DropMedia();
    page.reset();
    content->ClearChildren();
    anchors.clear();
    forms.clear();
    formsDocument = nullptr;
    history.clear();
    historyIndex = -1;
    loadPushedHistory = false;
    builtWidth = -1.f;
    pendingFragment.clear();
    pendingScrollY = -1;
    content->ScrollToVertical(0);
    RequestRedraw();
}

bool UltraCanvasWebView::CanGoBack() const { return historyIndex > 0; }
bool UltraCanvasWebView::CanGoForward() const {
    return historyIndex >= 0 && static_cast<size_t>(historyIndex + 1) < history.size();
}

void UltraCanvasWebView::GoBack() {
    if (!CanGoBack()) return;
    RememberScroll();
    --historyIndex;
    const HistoryEntry& entry = history[static_cast<size_t>(historyIndex)];
    if (page && !loading && WithoutFragment(entry.url) == WithoutFragment(page->url)) {
        page->url = entry.url;                  // the same document: just scroll
        pendingScrollY = entry.scrollY;
        content->ScrollToVertical(entry.scrollY);
        if (onUrlChanged) onUrlChanged(entry.url);
        RequestRedraw();
        return;
    }
    StartLoad(entry.url, entry.scrollY);
}

void UltraCanvasWebView::GoForward() {
    if (!CanGoForward()) return;
    RememberScroll();
    ++historyIndex;
    const HistoryEntry& entry = history[static_cast<size_t>(historyIndex)];
    if (page && !loading && WithoutFragment(entry.url) == WithoutFragment(page->url)) {
        page->url = entry.url;
        if (!FragmentOf(entry.url).empty()) ScrollToFragment(FragmentOf(entry.url));
        else content->ScrollToVertical(entry.scrollY);
        if (onUrlChanged) onUrlChanged(entry.url);
        RequestRedraw();
        return;
    }
    StartLoad(entry.url, entry.scrollY);
}

void UltraCanvasWebView::RememberScroll() {
    if (historyIndex < 0 || !page) return;
    history[static_cast<size_t>(historyIndex)].scrollY = content->GetVerticalScrollPosition();
}

void UltraCanvasWebView::StartLoad(const std::string& url, int restoreScrollY, bool pushedHistory) {
    loadPushedHistory = pushedHistory;
    if (onUrlChanged) onUrlChanged(url);
    if (!loader) {
        ShowErrorPage(url, "This view has no way to fetch pages (no services were set).");
        return;
    }
    SetLoading(true);
    loader->Load(url, [this, restoreScrollY](HTML::LoadedPage loaded) {
        OnPage(std::move(loaded), restoreScrollY);
    });
}

void UltraCanvasWebView::OnPage(HTML::LoadedPage loaded, int restoreScrollY) {
    SetLoading(false);
    if (loaded.kind == HTML::PageKind::Other) {
        // A download: the page on show stays, and so does its address -
        // the history keeps no entry for the file.
        if (loadPushedHistory && historyIndex > 0 && page) {
            history.erase(history.begin() + historyIndex);
            --historyIndex;
        }
        loadPushedHistory = false;
        if (page && onUrlChanged) onUrlChanged(GetUrl());
        if (onNonHtml) onNonHtml(loaded);
        return;
    }
    if (loaded.kind == HTML::PageKind::Error || !loaded.document) {
        ShowErrorPage(loaded.url, loaded.error.empty() ? Tr("This page could not be shown") : loaded.error);
        return;
    }
    page = std::make_shared<HTML::LoadedPage>(std::move(loaded));
    if (historyIndex >= 0) {
        HistoryEntry& entry = history[static_cast<size_t>(historyIndex)];
        entry.url = page->url;                  // where a redirect ended
        entry.title = GetTitle();
    }
    if (onUrlChanged) onUrlChanged(page->url);
    if (onTitleChanged) onTitleChanged(GetTitle());
    Build();
    const std::string fragment = FragmentOf(page->url);
    if (!fragment.empty() && restoreScrollY <= 0) pendingFragment = fragment;
    else pendingScrollY = std::max(0, restoreScrollY);
    content->ScrollToVertical(0);
}

void UltraCanvasWebView::ShowErrorPage(const std::string& url, const std::string& message) {
    const std::string html =
        "<!DOCTYPE html><html><head><title>" + HTML::EscapeText(Tr("Page not shown")) + "</title></head>"
        "<body style='margin:40px;font-family:sans-serif;color:#333'>"
        "<h1 style='font-size:22px'>" + HTML::EscapeText(Tr("This page could not be shown")) + "</h1>"
        "<p style='color:#666'>" + HTML::EscapeText(url) + "</p>"
        "<p>" + HTML::EscapeText(message) + "</p></body></html>";
    auto error = std::make_shared<HTML::LoadedPage>();
    error->kind = HTML::PageKind::Error;
    error->url = url;
    error->error = message;
    HTML::Parser parser;
    error->document = std::make_shared<HTML::Document>(parser.Parse(html));
    page = error;
    SetLoading(false);
    if (onTitleChanged) onTitleChanged(GetTitle());
    Build();
    content->ScrollToVertical(0);
}

void UltraCanvasWebView::SetLoading(bool value) {
    if (loading == value) return;
    loading = value;
    if (onLoadingChanged) onLoadingChanged(value);
}

// ===== BUILDING ==============================================================

void UltraCanvasWebView::Build() {
    if (!page || !page->document) return;
    HTML::BuildOptions options = baseOptions;
    const float width = content->GetWidth() > 0 ? static_cast<float>(content->GetWidth())
                                                : static_cast<float>(GetWidth());
    if (width > 0.f) options.viewportWidth = width;
    // An error page never reaches the network.
    const bool live = page->kind != HTML::PageKind::Error;
    options.resourceLoader = [this, live](const std::string& href) {
        return (live && loader) ? loader->GetResource(href) : std::vector<uint8_t>{};
    };
    // A click rebuilds the page under the label being clicked: follow it on
    // the next turn, not from inside the label's own handler.
    options.onLinkActivated = [this](const std::string& href) {
        Post([this, href]() { OnLink(href); });
    };
    // A link that asks for another window (target="_blank") goes to the
    // host when it can open one, else it is followed here.
    if (onOpenInNewWindow) {
        options.onLinkActivatedNewWindow = [this](const std::string& href) {
            Post([this, href]() { OnNewWindowLink(href); });
        };
    }
    options.onLinkHovered = [this](const std::string& href) {
        if (onLinkHovered) onLinkHovered(href.empty() ? std::string() : ResolveLink(href));
    };
    // A form is sent on the next turn too: sending rebuilds the page.
    options.interactiveForms = interactiveForms && live;
    options.onFormSubmit = [this](const HTML::FormSubmission& submission) {
        Post([this, submission]() { SubmitForm(submission); });
    };
    if (onChooseFiles) {
        options.onChooseFiles = [this](bool multiple, const std::string& accept,
                                       std::function<void(std::vector<std::string>)> done) {
            if (onChooseFiles) onChooseFiles(multiple, accept, std::move(done));
        };
    }

    // <video> and <audio>: the players of this document, made once each.
    // Another document lets the last one's go (they stop).
    if (mediaDocument != page->document.get()) {
        DropMedia();
        mediaDocument = page->document.get();
    }
    auto usedMedia = std::make_shared<std::unordered_set<const HTML::Node*>>();
    if (mediaPlayback && live) {
        options.mediaFactory = [this, usedMedia](const HTML::MediaRequest& request) {
            usedMedia->insert(request.node);
            return MakeMedia(request);
        };
    }

    // The same document built again: keep what the reader typed.
    std::vector<HTML::FormController::State> typed;
    if (formsDocument == page->document.get())
        for (const auto& form : forms) typed.push_back(form->Save());

    HTML::ElementBuilder builder;
    HTML::BuildResult result = builder.BuildDocument(*page->document, options);
    content->ClearChildren();
    anchors.clear();
    if (result.root) {
        result.root->size.width = CSSLayout::Dimension::Pct(100.f);
        content->AddChild(result.root);
        anchors = std::move(result.anchors);
    }
    forms = std::move(result.forms);
    formsDocument = page->document.get();
    // A player this build no longer shows (an @media rule hid it) stops.
    for (auto it = media.begin(); it != media.end();) {
        if (usedMedia->count(it->first)) { ++it; continue; }
        it->second->Unload();
        it = media.erase(it);
    }
    if (typed.size() == forms.size())
        for (size_t i = 0; i < forms.size(); ++i) forms[i]->Restore(typed[i]);
    builtWidth = width;
    RequestRedraw();
}

void UltraCanvasWebView::ScheduleRebuild() {
    if (rebuildQueued) return;
    rebuildQueued = true;
    Post([this]() {
        rebuildQueued = false;
        const int y = content->GetVerticalScrollPosition();
        Build();
        pendingScrollY = y;
    });
}

void UltraCanvasWebView::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    // A new width: build again at it (later - never from inside layout),
    // so @media rules and auto-fill grids follow the window.
    const float width = static_cast<float>(content->GetWidth());
    if (page && width > 0.f && std::fabs(width - builtWidth) > 1.f) ScheduleRebuild();
    if (!pendingFragment.empty()) {
        const std::string fragment = std::move(pendingFragment);
        pendingFragment.clear();
        ScrollToFragment(fragment);
    } else if (pendingScrollY >= 0) {
        const int y = pendingScrollY;
        pendingScrollY = -1;
        content->ScrollToVertical(y);
    }
}

bool UltraCanvasWebView::ScrollToFragment(const std::string& fragment) {
    if (fragment.empty() || fragment == "top") {
        content->ScrollToVertical(0);
        RequestRedraw();
        return true;
    }
    auto it = anchors.find(fragment);
    if (it == anchors.end()) it = anchors.find(PercentDecoded(fragment));
    if (it == anchors.end() || !it->second) return false;
    // finalBounds are relative to the parent: the offset is the sum up the
    // chain to the scrolling pane.
    float y = 0.f;
    CSSLayout::Element* element = it->second.get();
    while (element && element != content.get()) {
        y += element->finalBounds.y;
        element = element->Parent();
    }
    if (!element) return false;
    y -= content->GetBorderTopWidth() + content->GetPaddingTop();
    content->ScrollToVertical(std::max(0, static_cast<int>(y)));
    RequestRedraw();
    return true;
}

bool UltraCanvasWebView::ScrollBy(int dy) {
    return content->ScrollByVertical(dy);
}

// ===== LINKS =================================================================

std::string UltraCanvasWebView::ResolveLink(const std::string& href) const {
    if (!page) return std::string();
    if (page->kind == HTML::PageKind::Error) return href;
    return loader ? loader->Resolve(href) : std::string();
}

void UltraCanvasWebView::OnLink(const std::string& href) {
    const std::string target = ResolveLink(href);
    if (target.empty()) return;
    const std::string scheme = SchemeOf(target);
    if (scheme == "http" || scheme == "https") {
        if (opensWebLinks) Navigate(target);
        else if (onExternalLink) onExternalLink(target);
        return;
    }
    if (scheme == "file") {
        // Only a local page may open local files.
        if (page && SchemeOf(page->url) == "file") Navigate(target);
        return;
    }
    if (scheme == "javascript" || scheme == "data" || scheme.empty()) return;
    if (onExternalLink) onExternalLink(target);
}

void UltraCanvasWebView::OnNewWindowLink(const std::string& href) {
    const std::string target = ResolveLink(href);
    if (target.empty()) return;
    const std::string scheme = SchemeOf(target);
    // What this view would open itself opens in the other window instead;
    // anything else (mailto:, ...) is the same either way.
    const bool opens = ((scheme == "http" || scheme == "https") && opensWebLinks) ||
                       (scheme == "file" && page && SchemeOf(page->url) == "file");
    if (opens && onOpenInNewWindow) onOpenInNewWindow(target);
    else OnLink(href);
}

void UltraCanvasWebView::SubmitForm(const HTML::FormSubmission& submission) {
    if (!page || page->kind == HTML::PageKind::Error) return;
    const std::string target = submission.action.empty() ? WithoutFragment(page->url)
                                                         : ResolveLink(submission.action);
    if (target.empty()) return;
    const std::string scheme = SchemeOf(target);
    if (scheme == "javascript" || scheme == "data" || scheme.empty()) return;
    if (scheme != "http" && scheme != "https" && scheme != "file") {
        if (onExternalLink) onExternalLink(target);   // mailto: and the like
        return;
    }
    if (scheme == "file" && SchemeOf(page->url) != "file") return;   // only a local page opens local files

    if (submission.method == "post" && scheme != "file") {
        if (!loader) return;
        RememberScroll();
        history.resize(static_cast<size_t>(historyIndex + 1));
        history.push_back({ target, std::string(), 0 });   // back to it is a GET, as browsers re-ask
        ++historyIndex;
        if (onUrlChanged) onUrlChanged(target);
        SetLoading(true);
        char boundary[64];
        std::snprintf(boundary, sizeof(boundary), "----UltraCanvasForm%08x%08x",
                      ++formCounter, static_cast<unsigned>(reinterpret_cast<uintptr_t>(this) & 0xFFFFFFFFu));
        loader->LoadPost(target, submission.ContentType(boundary), submission.Body(boundary),
                         [this](HTML::LoadedPage loaded) { OnPage(std::move(loaded), 0); });
        return;
    }
    // GET: the fields replace the action's query; its fragment goes.
    const std::string base = target.substr(0, target.find_first_of("?#"));
    const std::string query = submission.Encoded();
    Navigate(query.empty() ? base + "?" : base + "?" + query);
}

// ===== MEDIA =================================================================

std::shared_ptr<UltraCanvasUIElement> UltraCanvasWebView::MakeMedia(const HTML::MediaRequest& request) {
    if (auto found = media.find(request.node); found != media.end()) return found->second;
    if (!loader || media.size() >= kMaxMediaPerPage) return nullptr;
    // The first source the page may load and the player can open: http(s)
    // (mixed content refused), a local file from a local page. A data: URL
    // is not played.
    std::string chosen;
    for (const HTML::MediaSource& source : request.sources) {
        const std::string url = ResolveLink(source.src);
        const std::string scheme = SchemeOf(url);
        if (scheme != "http" && scheme != "https" && scheme != "file") continue;
        std::string why;
        if (!loader->AllowsResource(url, why)) continue;
        chosen = WithoutFragment(url);
        break;
    }
    if (chosen.empty()) return nullptr;

    static unsigned counter = 0;
    auto player = std::make_shared<UltraCanvasVideoPlayerElement>(
        GetIdentifier() + "_media" + std::to_string(++counter), 0, 0,
        static_cast<long>(request.width), static_cast<long>(request.height));
    // Sound by itself is not played: autoplay only when muted. Without
    // controls and without autoplay a video could never start, so it gets
    // its controls anyway (a browser offers them in its context menu).
    const bool autoplay = request.autoplay && request.muted;
    VideoPlayerStyle style = player->GetStyle();
    style.showControls = request.controls || !autoplay;
    if (!request.video) {
        // An audio player is its control bar, opaque so that a source with
        // a picture shows none, and without the volume slider, which would
        // leave the seek bar no room at 300px (the mute button stays).
        style.autoHideControls = false;
        style.controlBarHeight = std::max(24, std::min(40, static_cast<int>(request.height)));
        style.backgroundColor = Color(48, 48, 48);
        style.controlBarColor = Color(48, 48, 48);
        style.showVolumeSlider = request.width >= 420.f;
    }
    player->SetStyle(style);
    auto engine = player->GetPlayer();
    engine->SetMute(request.muted);
    engine->SetLoop(request.loop);
    bool loaded = false;
    if (SchemeOf(chosen) == "file") {
        std::string path = PercentDecoded(chosen.substr(7));
        path = path.substr(0, path.find('?'));
#ifdef _WIN32
        if (path.size() >= 3 && path[0] == '/' && path[2] == ':') path.erase(0, 1);   // /C:/x -> C:/x
#endif
        loaded = player->LoadFromFile(path);
    } else {
        loaded = player->LoadFromUrl(chosen);
    }
    // No media framework in this build, or the source would not open: the
    // element's fallback content instead.
    if (!loaded) return nullptr;
    if (autoplay) player->Play();
    media[request.node] = player;
    return player;
}

void UltraCanvasWebView::DropMedia() {
    for (auto& entry : media) entry.second->Unload();
    media.clear();
    mediaDocument = nullptr;
}

std::vector<std::shared_ptr<UltraCanvasVideoPlayerElement>> UltraCanvasWebView::GetMediaPlayers() const {
    std::vector<std::shared_ptr<UltraCanvasVideoPlayerElement>> players;
    for (const auto& entry : media) players.push_back(entry.second);
    return players;
}

std::string UltraCanvasWebView::GetUrl() const {
    if (historyIndex >= 0) return history[static_cast<size_t>(historyIndex)].url;
    return page ? page->url : std::string();
}

std::string UltraCanvasWebView::GetTitle() const {
    if (!page) return std::string();
    if (page->document && !page->document->title.empty()) return page->document->title;
    return page->url;
}

} // namespace UltraCanvas
