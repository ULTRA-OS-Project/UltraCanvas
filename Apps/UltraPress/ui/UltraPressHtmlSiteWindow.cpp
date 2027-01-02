// Apps/UltraPress/ui/UltraPressHtmlSiteWindow.cpp
// See UltraPressHtmlSiteWindow.h: an existing website walked by its links
// and its text edited where it is shown.
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressHtmlSiteWindow.h"

#include "UltraPressTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace UltraCanvas;

namespace UltraPress {

namespace {

const char* kFont = "Ubuntu";
const float kSideWidth = 290;
const float kStatusHeight = 28;

// A pane that scrolls its content and, once a layout pass has placed it,
// tells its owner: the place to put the scroll position back after the
// content was built again, and to notice a new width.
class ScrollPane : public UltraCanvasContainer {
public:
    explicit ScrollPane(const std::string& id) : UltraCanvasContainer(id) {
        ContainerStyle style = GetContainerStyle();
        style.autoShowScrollbars = true;
        style.forceShowVerticalScrollbar = true;
        style.autoShowHorizontalScrollbar = false;
        SetContainerStyle(style);
    }
    std::function<void()> afterLayout;
    // Where to scroll to once the content is laid out; -1: stay.
    int pendingScrollY = -1;
    std::string pendingFragment;

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasContainer::Arrange(finalRect, ctx);
        if (afterLayout) afterLayout();
    }
};

ScrollPane* PaneOf(const std::shared_ptr<UltraCanvasContainer>& container) {
    return static_cast<ScrollPane*>(container.get());
}

// The side column's own pieces, as the block editor's column has them
// (UltraPressWindow.cpp): captions and buttons in the column's colours,
// which the column - rebuilt on every change of the look - reads once.
std::shared_ptr<UltraCanvasLabel> SideCaption(const std::string& id, const std::string& text, const Color& color,
                                              float size = 12, bool bold = true) {
    auto label = CreateLabel(id, text);
    label->SetFont(kFont, size, bold ? FontWeight::Bold : FontWeight::Normal);
    label->SetTextColor(color);
    label->SetWrap(TextWrap::WrapWord);
    label->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    return label;
}

std::shared_ptr<UltraCanvasButton> SideButton(const std::string& id, const std::string& text, bool active) {
    const SideColors side = SideColorsOf(UltraCanvasTheme::Current());
    auto button = CreateButton(id, 0, 0, 0, 30, text);
    button->SetFont(kFont, 13, active ? FontWeight::Bold : FontWeight::Normal);
    button->SetColors(active ? side.active : Colors::Transparent, side.hover);
    button->SetTextColors(active ? side.inkStrong : side.ink, side.inkStrong);
    button->SetBorder(0, Colors::Transparent);
    button->SetTextAlign(TextAlignment::Left);
    button->SetPadding(0, 8);
    button->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(30));
    button->SetMouseCursor(UCMouseCursor::Hand);
    return button;
}

std::shared_ptr<UltraCanvasContainer> Gap(float height) {
    auto spacer = CreateContainer("");
    spacer->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(height));
    return spacer;
}

// Two buttons side by side, each half the column.
std::shared_ptr<UltraCanvasContainer> Pair(const std::string& id, const std::shared_ptr<UltraCanvasButton>& left,
                                           const std::shared_ptr<UltraCanvasButton>& right) {
    auto row = CreateContainer(id);
    row->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(30));
    row->layout.SetFlexRow().SetFlexGap(6);
    for (const auto& button : {left, right}) {
        button->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(30));
        button->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->AddChild(button);
    }
    return row;
}

// `to` in the place `from` has among its parent's children.
bool SwapChild(UltraCanvasContainer* parent, const std::shared_ptr<UltraCanvasUIElement>& from,
               const std::shared_ptr<UltraCanvasUIElement>& to) {
    if (!parent || !from || !to) return false;
    const std::vector<std::shared_ptr<UltraCanvasUIElement>> children = parent->GetChildren();
    if (std::find(children.begin(), children.end(), from) == children.end()) return false;
    parent->ClearChildren();
    for (const auto& child : children) parent->AddChild(child == from ? to : child);
    return true;
}

} // namespace

HtmlSiteWindow::HtmlSiteWindow(HtmlSite theSite) : site(std::move(theSite)) {
    // Style sheets and pictures a page takes from the web, through the file
    // loader (which hands an http(s) address to UltraNet where the build
    // has it; without it they are simply left out).
    site.fetchRemote = [this](const std::string& url) {
        if (!webResources) return std::vector<uint8_t>{};
        FileBytesResult loaded = UltraCanvasFileLoader::LoadFile(url);
        return loaded.success ? std::move(loaded.bytes) : std::vector<uint8_t>{};
    };
}

HtmlSiteWindow::~HtmlSiteWindow() {
    if (std::shared_ptr<UltraCanvasWindow> window = windowRef.lock()) {
        window->onWindowClosing = nullptr;
        window->UnInstallWindowEventFilter("UltraPressWebsiteKeys");
    }
}

void HtmlSiteWindow::Later(std::function<void()> task) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) {
        task();
        return;
    }
    app->PostToUIThread([alive = std::weak_ptr<bool>(alive), task = std::move(task)]() {
        if (!alive.expired()) task();
    });
}

void HtmlSiteWindow::SetStatus(const std::string& text) {
    statusText = text;
    if (status) status->SetText(text);
}

HtmlPage* HtmlSiteWindow::PageOf(const std::string& page) {
    auto it = pages.find(page);
    return it == pages.end() ? nullptr : it->second.get();
}

void HtmlSiteWindow::Build(const std::shared_ptr<UltraCanvasWindow>& window) {
    windowRef = window;
    auto frame = CreateContainer("Frame");
    frame->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Pct(100));
    frame->layout.SetFlexRow();

    auto sidePane = std::make_shared<ScrollPane>("Side");
    sidePane->SetElementSize(CSSLayout::Dimension::Px(kSideWidth), CSSLayout::Dimension::Pct(100));
    sidePane->layout.SetDisplay(CSSLayout::DisplayType::Block);
    sidePane->SetPadding(16);
    sidePane->layoutItem.SetFlexShrink(0);
    // The column is built again on every change; it stays where it was
    // scrolled to.
    sidePane->afterLayout = [pane = sidePane.get()]() {
        if (pane->pendingScrollY < 0) return;
        const int y = pane->pendingScrollY;
        pane->pendingScrollY = -1;
        pane->ScrollToVertical(y);
    };
    side = sidePane;
    frame->AddChild(side);

    // The page, and under it the line that says what happened and where a
    // link leads - in a place of its own, so nothing moves when it speaks.
    auto column = CreateContainer("PageColumn");
    column->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Pct(100));
    column->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    column->layout.SetFlexColumn();
    auto pagePane = std::make_shared<ScrollPane>("PageArea");
    pagePane->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    pagePane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pagePane->layout.SetDisplay(CSSLayout::DisplayType::Block);
    pagePane->SetBackgroundColor(Colors::White);
    pagePane->afterLayout = [this, pane = pagePane.get()]() {
        // The page laid out: back to where it was scrolled, or to the
        // #fragment the link named; and at a new width, built again for it
        // (@media rules, auto-fill grids) - later, never from inside layout.
        if (pane->pendingScrollY >= 0) {
            const int y = pane->pendingScrollY;
            pane->pendingScrollY = -1;
            pane->ScrollToVertical(y);
        } else if (!pane->pendingFragment.empty()) {
            const std::string fragment = std::move(pane->pendingFragment);
            pane->pendingFragment.clear();
            ScrollToFragment(fragment);
        }
        const float width = static_cast<float>(pane->GetWidth());
        if (!current.empty() && editing < 0 && width > 0 && std::fabs(width - builtWidth) > 1) {
            builtWidth = width;   // asked for once per width
            Later([this]() {
                if (editing < 0) RenderPage();
            });
        }
    };
    pageArea = pagePane;
    column->AddChild(pageArea);
    statusBar = CreateContainer("StatusBar");
    statusBar->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(kStatusHeight));
    statusBar->layoutItem.SetFlexShrink(0);
    statusBar->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    statusBar->SetPadding(0, 14);
    status = CreateLabel("Status", statusText);
    status->SetFont(kFont, 12);
    status->SetWrap(TextWrap::WrapNone);
    status->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    statusBar->AddChild(status);
    column->AddChild(statusBar);
    frame->AddChild(column);

    window->AddChild(frame);
    // The keys of the window: Ctrl+S saves from anywhere; Undo, Redo, Back
    // and Forward only while no field is typed into, whose keys they are.
    window->InstallEventFilter("UltraPressWebsiteKeys", [this, raw = window.get()](const UCEvent& event) {
        if (event.type != UCEventType::KeyDown) return false;
        if (event.ctrl && !event.alt && event.virtualKey == UCKeys::S) {
            Later([this]() { Save(); });
            return true;
        }
        const UltraCanvasUIElement* focused = raw->GetFocusedElement();
        if (editing >= 0 || (focused && focused->GetIdentifier() == "PageTitle")) return false;
        if (event.ctrl && !event.alt && event.virtualKey == UCKeys::Z) {
            if (event.shift) Later([this]() { Redo(); });
            else Later([this]() { Undo(); });
            return true;
        }
        if (event.ctrl && !event.alt && event.virtualKey == UCKeys::Y) {
            Later([this]() { Redo(); });
            return true;
        }
        if (event.alt && !event.ctrl && event.virtualKey == UCKeys::Left) {
            Later([this]() { GoBack(); });
            return true;
        }
        if (event.alt && !event.ctrl && event.virtualKey == UCKeys::Right) {
            Later([this]() { GoForward(); });
            return true;
        }
        return false;
    }, {UCEventType::KeyDown});
    // Closing over changes that are not saved: asked first. The window owns
    // this callback, so it is captured raw.
    window->onWindowClosing = [this, raw = window.get()]() -> bool {
        if (editing >= 0) CommitTextEdit();
        const size_t changed = ModifiedPages().size();
        if (changed == 0) return true;
        UltraCanvasDialogManager::ShowMessage(
            TrN("{n} page has changes that are not saved. Save it before closing?",
                "{n} pages have changes that are not saved. Save them before closing?", static_cast<long long>(changed)),
            Tr("Changes not saved"), DialogType::Question, DialogButtons::YesNoCancel,
            [this, alive = std::weak_ptr<bool>(alive), raw](DialogResult answer) {
                if (alive.expired() || windowRef.expired()) return;
                if (answer == DialogResult::Yes) {
                    if (Save()) raw->PerformClose();   // a page that would not save keeps the window open
                } else if (answer == DialogResult::No) {
                    raw->PerformClose();
                }
            },
            raw);
        return false;
    };
    // What the page is first built at: the window's width without the
    // column. The first layout corrects it if it is another.
    int width = 0, height = 0;
    window->GetWindowSize(width, height);
    builtWidth = width > kSideWidth ? static_cast<float>(width) - kSideWidth : 0;
    ApplyLook();
    if (!Open(site.FrontPage(), std::string(), true)) RebuildSide();
}

void HtmlSiteWindow::SetDark(bool wantDark) {
    dark = wantDark;
    ApplyLook();
    if (side) RebuildSide();
}

void HtmlSiteWindow::ApplyLook() {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    if (std::shared_ptr<UltraCanvasWindow> window = windowRef.lock()) window->SetBackgroundColor(theme.roles.ground);
    const SideColors look = SideColorsOf(theme);
    if (side) side->SetBackgroundColor(look.panel);
    if (statusBar) statusBar->SetBackgroundColor(look.panel);
    if (status) status->SetTextColor(look.ink);
    // The page is the site's, in the site's colours, in both looks.
}

// ===== walking the site ========================================================

bool HtmlSiteWindow::ShowPage(const std::string& page, const std::string& fragment) {
    return Open(page, fragment, true);
}

bool HtmlSiteWindow::Open(const std::string& page, const std::string& fragment, bool remember) {
    if (editing >= 0) CommitTextEdit();
    if (!PageOf(page)) {
        auto loaded = std::make_unique<HtmlPage>();
        std::string error;
        if (!site.HasPage(page) || !loaded->Load(site.FilePath(page), error)) {
            SetStatus(error.empty() ? TrF("\"{0}\" is not a page of this folder.", page) : error);
            return false;
        }
        pages[page] = std::move(loaded);
    }
    current = page;
    if (remember) {
        history.resize(static_cast<size_t>(historyAt + 1));
        history.emplace_back(page, fragment);
        historyAt = static_cast<int>(history.size()) - 1;
    }
    RenderPage();
    if (pageArea) {
        // A page newly on show starts at its top, or at the link's fragment.
        PaneOf(pageArea)->pendingScrollY = fragment.empty() ? 0 : -1;
        PaneOf(pageArea)->pendingFragment = fragment;
    }
    RebuildSide();
    const HtmlPage* shown = PageOf(page);
    SetStatus(shown && !shown->CanEdit() ? shown->WhyReadOnly() : std::string());
    return true;
}

void HtmlSiteWindow::FollowLink(const std::string& href) {
    HtmlPage* page = Page();
    if (!page) return;
    const HtmlLinkTarget target = site.ResolveLink(current, href, page->BaseHref());
    switch (target.kind) {
        case HtmlLinkTarget::Kind::Page:
            Open(target.page, target.fragment, true);
            break;
        case HtmlLinkTarget::Kind::SamePage:
            ScrollToFragment(target.fragment);
            break;
        case HtmlLinkTarget::Kind::File:
            // A PDF, a picture, a download: the system shows it.
            OpenURL(site.FilePath(target.page));
            SetStatus(TrF("{0} is no page; it was opened with its own program.", target.page));
            break;
        case HtmlLinkTarget::Kind::External: {
            // Out of the folder: a web address, a mail address or a phone
            // number goes to the system; anything else (javascript:) nowhere.
            std::string url = href;
            while (!url.empty() && (url.front() == ' ' || url.front() == '\t' || url.front() == '\n')) url.erase(0, 1);
            if (url.rfind("//", 0) == 0) url = "https:" + url;
            std::string scheme = url.substr(0, url.find(':'));
            for (char& c : scheme) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (scheme == "http" || scheme == "https" || scheme == "mailto" || scheme == "tel") {
                if (onExternalLink) onExternalLink(url);
                else OpenURL(url);
                SetStatus(TrF("{0} leads out of this folder; it was opened outside UltraPress.", url));
            } else {
                SetStatus(TrF("{0} is not a link to a page.", href));
            }
            break;
        }
        case HtmlLinkTarget::Kind::Missing:
            SetStatus(TrF("This link leads to \"{0}\", which is not in the folder.", target.page));
            break;
    }
}

void HtmlSiteWindow::GoBack() {
    if (!CanGoBack()) return;
    --historyAt;
    Open(history[static_cast<size_t>(historyAt)].first, history[static_cast<size_t>(historyAt)].second, false);
}

void HtmlSiteWindow::GoForward() {
    if (!CanGoForward()) return;
    ++historyAt;
    Open(history[static_cast<size_t>(historyAt)].first, history[static_cast<size_t>(historyAt)].second, false);
}

void HtmlSiteWindow::ReloadPage() {
    if (current.empty()) return;
    if (editing >= 0) CancelTextEdit();
    const std::string page = current;
    runs.clear();   // they name nodes of the page that goes
    pages.erase(page);
    Open(page, std::string(), false);
    if (StatusLine().empty()) SetStatus(Tr("Read from the file again"));
}

void HtmlSiteWindow::SetFollowLinks(bool follow) {
    if (followLinks == follow) return;
    followLinks = follow;
    RenderPage();
    RebuildSide();
    SetStatus(follow ? Tr("A click on a link follows it") : Tr("A click on a link edits its text"));
}

void HtmlSiteWindow::SetLoadsWebResources(bool load) {
    if (webResources == load) return;
    webResources = load;
    RenderPage();
    RebuildSide();
}

void HtmlSiteWindow::ScrollToFragment(const std::string& fragment) {
    if (!pageArea) return;
    if (fragment.empty() || fragment == "top") {
        pageArea->ScrollToVertical(0);
        pageArea->RequestRedraw();
        return;
    }
    auto it = anchors.find(fragment);
    if (it == anchors.end() || !it->second) {
        SetStatus(TrF("This page has no place named \"{0}\".", fragment));
        return;
    }
    // Bounds are relative to the parent: the offset is the sum up the chain
    // to the scrolling pane.
    float y = 0;
    CSSLayout::Element* element = it->second.get();
    while (element && element != pageArea.get()) {
        y += element->finalBounds.y;
        element = element->Parent();
    }
    if (!element) return;
    y -= pageArea->GetBorderTopWidth() + pageArea->GetPaddingTop();
    pageArea->ScrollToVertical(std::max(0, static_cast<int>(y)));
    pageArea->RequestRedraw();
}

// ===== the page ================================================================

void HtmlSiteWindow::RenderPage() {
    // A field still open: its text goes into the page first, and that commit
    // builds the fresh page itself.
    if (editing >= 0 && CommitTextEdit()) return;
    ++generation;
    runs.clear();
    anchors.clear();
    pageRoot.reset();
    int scrollY = -1;
    if (pageArea) {
        scrollY = pageArea->GetVerticalScrollPosition();
        pageArea->ClearChildren();
    }
    HtmlPage* page = Page();
    if (!page) return;

    HTML::BuildOptions options;
    const float width = pageArea && pageArea->GetWidth() > 0 ? static_cast<float>(pageArea->GetWidth()) : builtWidth;
    if (width > 0) options.viewportWidth = width;
    builtWidth = width;
    const std::string shown = current;
    const std::string base = page->BaseHref();
    options.resourceLoader = [this, shown, base](const std::string& href) { return site.LoadResource(shown, href, base); };
    options.linkTooltips = false;   // the status line says where a link leads
    if (followLinks) {
        // A click builds another page under the label being clicked: follow
        // it on the next turn, not from inside the label's own handler.
        options.onLinkActivated = [this](const std::string& href) {
            Later([this, href]() { FollowLink(href); });
        };
        options.onLinkHovered = [this, shown, base](const std::string& href) {
            if (href.empty() || editing >= 0) return;
            const HtmlLinkTarget target = site.ResolveLink(shown, href, base);
            switch (target.kind) {
                case HtmlLinkTarget::Kind::Page:
                case HtmlLinkTarget::Kind::File: SetStatus(TrF("Leads to {0}", target.page)); break;
                case HtmlLinkTarget::Kind::SamePage: SetStatus(TrF("Leads to #{0} on this page", target.fragment)); break;
                case HtmlLinkTarget::Kind::External: SetStatus(TrF("Leads out of this folder: {0}", href)); break;
                case HtmlLinkTarget::Kind::Missing: SetStatus(TrF("Leads to \"{0}\", which is not in the folder", target.page)); break;
            }
        };
    }

    HTML::ElementBuilder builder;
    HTML::BuildResult built = builder.BuildDocument(page->Document(), options);
    runs = std::move(built.textRuns);
    anchors = std::move(built.anchors);
    for (const std::string& warning : built.warnings) std::fprintf(stderr, "%s: %s\n", current.c_str(), warning.c_str());
    pageRoot = built.root;   // held here too: the labels of `runs` live in it, with or without a pane
    if (built.root && pageArea) {
        built.root->size.width = CSSLayout::Dimension::Pct(100);
        // The page's own ground under all of the pane, as a browser paints
        // the body's background over the whole window.
        const Color ground = built.root->GetBackgroundColor();
        pageArea->SetBackgroundColor(ground.a > 0 ? ground : Colors::White);
        pageArea->AddChild(built.root);
        PaneOf(pageArea)->pendingScrollY = scrollY;
        pageArea->RequestRedraw();
    }

    // Every line of text takes a click: it opens the field over itself. A
    // click on a link in it goes to the link first (the label's own rule),
    // so with links followed only the text that is no link edits.
    if (!page->CanEdit()) return;
    const unsigned build = generation;
    const size_t count = runs.size();
    for (size_t i = 0; i < runs.size(); ++i) {
        UltraCanvasLabel* label = runs[i].label.get();
        if (!label) continue;
        const int index = static_cast<int>(i);
        label->onClick = [this, index, build, count]() {
            // Queued behind the commit of a field that may still be open:
            // that commit builds the page again, and the line clicked is
            // the same one there as long as the page has as many lines.
            Later([this, index, build, count]() {
                if (generation == build || runs.size() == count) BeginTextEdit(index);
            });
        };
        // The text cursor says "click to type"; over a link that is
        // followed, the hand.
        label->SetMouseCursor(UCMouseCursor::Text);
        if (followLinks && !label->GetTextLinks().empty()) {
            auto say = label->onLinkHovered;
            label->onLinkHovered = [label, say](const std::string& href) {
                label->SetMouseCursor(href.empty() ? UCMouseCursor::Text : UCMouseCursor::Hand);
                if (say) say(href);
            };
        }
    }
}

// ===== text edited in place ====================================================

std::string HtmlSiteWindow::TextAt(int index) const {
    auto it = pages.find(current);
    if (it == pages.end() || index < 0 || index >= static_cast<int>(runs.size())) return std::string();
    return it->second->TextOf(runs[static_cast<size_t>(index)].parts).Text();
}

int HtmlSiteWindow::IndexOfText(const std::string& text) const {
    for (int i = 0; i < static_cast<int>(runs.size()); ++i)
        if (TextAt(i) == text) return i;
    return -1;
}

void HtmlSiteWindow::BeginTextEdit(int index) {
    if (editing >= 0) CommitTextEdit();
    HtmlPage* page = Page();
    if (!page || index < 0 || index >= static_cast<int>(runs.size())) return;
    if (!page->CanEdit()) {
        SetStatus(page->WhyReadOnly());
        return;
    }
    const HTML::BuiltTextRun& run = runs[static_cast<size_t>(index)];
    const HTML::SourceText text = page->TextOf(run.parts);
    if (!text.Editable() || !run.label) {
        SetStatus(Tr("This text is not in the page's file as it is shown, and cannot be changed here."));
        return;
    }

    // The field, in the label's own font and colour over the page's own
    // background, where the label was: the text stays where it stood.
    const LabelStyle& look = run.label->GetStyle();
    const float fontSize = static_cast<float>(look.fontStyle.fontSize);
    const float lineHeight = look.lineHeightPx > 0 ? look.lineHeightPx : fontSize * 1.45f;
    const float labelHeight = static_cast<float>(run.label->GetHeight());
    // Room for the text as it is and one line more, so a longer text shows.
    const float height = std::max(labelHeight, lineHeight) + lineHeight + 8;
    auto area = std::make_shared<UltraCanvasTextArea>("EditText", 0, 0, 0, height);
    TextAreaStyle style = area->GetStyle();
    style.fontStyle = look.fontStyle;
    style.fontColor = look.textColor;
    style.cursorColor = look.textColor;
    style.backgroundColor = Colors::Transparent;
    style.borderColor = UltraCanvasTheme::Current().roles.accent;
    style.showLineNumbers = false;
    style.highlightSyntax = false;
    area->SetStyle(style);
    area->SetHighlightCurrentLine(false);
    area->SetWordWrap(true);
    area->SetText(text.Text(), false);
    // As wide as the label: the whole line, or - a label sized to its text
    // in a row of others - its own width and room to type.
    const float labelWidth = static_cast<float>(run.label->GetWidth());
    if (run.label->size.width.isAuto() && labelWidth > 0)
        area->SetElementSize(CSSLayout::Dimension::Px(std::max(labelWidth + 4 * fontSize, 160.f)), CSSLayout::Dimension::Px(height));
    else
        area->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(height));
    area->onBeforeKeyDown = [this](const UCEvent& event) {
        if (event.virtualKey == UCKeys::Escape) {
            Later([this]() { CancelTextEdit(); });
            return true;
        }
        if (event.virtualKey == UCKeys::Return && !event.shift) {
            Later([this]() { CommitTextEdit(); });
            return true;
        }
        if (event.virtualKey == UCKeys::S && event.ctrl) {
            Later([this]() {
                CommitTextEdit();
                Save();
            });
            return true;
        }
        return false;
    };
    // The field grows with its text, so that none of it scrolls out of
    // sight. Measured on the next turn, when the text is the field's.
    area->onTextChanged = [this, field = area.get(), lineHeight](const std::string&) {
        Later([this, field, lineHeight]() {
            if (editing < 0 || editArea.get() != field) return;
            const float needed = field->MeasureContentHeight() + 2 * field->GetStyle().textPadding + lineHeight;
            if (needed <= static_cast<float>(field->GetHeight())) return;
            field->SetElementSize(field->size.width, CSSLayout::Dimension::Px(needed));
            field->ScrollTo(0);
        });
    };
    area->onFocusLost = [this, field = area.get()]() {
        Later([this, field]() {
            if (editing >= 0 && editArea.get() == field) CommitTextEdit();
        });
    };
    if (!SwapChild(run.label->GetParentContainer(), run.label, area)) {
        SetStatus(Tr("This text cannot be changed here."));
        return;
    }
    editing = index;
    editingWas = text.Text();
    editArea = area;
    area->SetFocus(true);
    SetStatus(Tr("Editing: Enter keeps the text, Shift+Enter starts a new line, Escape drops the change"));
}

void HtmlSiteWindow::EndEdit(bool restoreLabel) {
    if (restoreLabel && editing >= 0 && editing < static_cast<int>(runs.size()) && editArea) {
        const std::shared_ptr<UltraCanvasLabel>& label = runs[static_cast<size_t>(editing)].label;
        SwapChild(editArea->GetParentContainer(), editArea, label);
    }
    editing = -1;
    editingWas.clear();
    editArea.reset();
}

bool HtmlSiteWindow::CommitTextEdit() {
    if (editing < 0) return false;
    return CommitTextEdit(editArea ? editArea->GetText() : editingWas);
}

bool HtmlSiteWindow::CommitTextEdit(const std::string& text) {
    if (editing < 0 || editing >= static_cast<int>(runs.size())) return false;
    HtmlPage* page = Page();
    const int index = editing;
    if (!page || text == editingWas || !page->ChangeText(runs[static_cast<size_t>(index)].parts, text)) {
        CancelTextEdit();   // nothing changed: the label comes back as it was
        return false;
    }
    EndEdit(false);         // the field goes with the page, which is built again
    RenderPage();
    RebuildSide();
    SetStatus(text.empty() ? Tr("The text is gone from the page; Undo brings it back")
                           : Tr("Text changed; Save writes it to the file"));
    return true;
}

void HtmlSiteWindow::CancelTextEdit() {
    if (editing < 0) return;
    EndEdit(true);
    const HtmlPage* page = Page();
    SetStatus(page && page->IsModified() ? Tr("Changes not saved yet") : std::string());
}

bool HtmlSiteWindow::SetText(int index, const std::string& text) {
    if (editing >= 0) CommitTextEdit();
    if (index < 0 || index >= static_cast<int>(runs.size())) return false;
    BeginTextEdit(index);
    if (editing != index) return false;
    return CommitTextEdit(text);
}

bool HtmlSiteWindow::SetPageTitle(const std::string& title) {
    HtmlPage* page = Page();
    if (editing >= 0) CommitTextEdit();
    if (!page || title == page->Title() || !page->SetTitle(title)) return false;
    RenderPage();   // the page was parsed again: its lines are new nodes
    RebuildSide();
    SetStatus(Tr("Title changed; Save writes it to the file"));
    return true;
}

bool HtmlSiteWindow::Undo() {
    if (editing >= 0) CommitTextEdit();
    HtmlPage* page = Page();
    if (!page || !page->Undo()) return false;
    RenderPage();
    RebuildSide();
    SetStatus(Tr("Undone"));
    return true;
}

bool HtmlSiteWindow::Redo() {
    if (editing >= 0) CommitTextEdit();
    HtmlPage* page = Page();
    if (!page || !page->Redo()) return false;
    RenderPage();
    RebuildSide();
    SetStatus(Tr("Done again"));
    return true;
}

// ===== the files ===============================================================

std::vector<std::string> HtmlSiteWindow::ModifiedPages() const {
    std::vector<std::string> modified;
    for (const auto& [path, page] : pages)
        if (page->IsModified()) modified.push_back(path);
    return modified;
}

bool HtmlSiteWindow::Save() {
    if (editing >= 0) CommitTextEdit();
    // A title still being typed is the title that is saved.
    if (HtmlPage* shown = Page(); shown && titleField && shown->CanEdit() && titleField->GetText() != shown->Title()) {
        if (shown->SetTitle(titleField->GetText())) RenderPage();
    }
    int saved = 0;
    std::string failure;
    for (const auto& [path, page] : pages) {
        if (!page->IsModified()) continue;
        std::string error;
        if (page->Save(error)) {
            ++saved;
        } else {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
            if (failure.empty()) failure = TrF("{0} was not saved: {1}", path, error);
        }
    }
    RebuildSide();
    if (!failure.empty()) SetStatus(failure);
    else if (saved == 0) SetStatus(Tr("Nothing to save"));
    else SetStatus(TrN("Saved {n} page", "Saved {n} pages", saved));
    return failure.empty();
}

// ===== the side column =========================================================

void HtmlSiteWindow::RebuildSide() {
    if (!side) return;
    const int scrollY = side->GetVerticalScrollPosition();
    titleField.reset();
    side->ClearChildren();
    PaneOf(side)->pendingScrollY = scrollY;
    const SideColors look = SideColorsOf(UltraCanvasTheme::Current());
    HtmlPage* page = Page();
    const std::vector<std::string> modified = ModifiedPages();

    auto title = SideCaption("SideTitle", site.Name(), look.inkStrong, 18);
    title->SetTooltip(site.Directory());
    side->AddChild(title);
    side->AddChild(Gap(12));

    auto save = CreateButton("Save", 0, 0, 0, 32,
                             modified.size() > 1 ? TrN("Save {n} page", "Save {n} pages", static_cast<long long>(modified.size()))
                                                 : Tr("Save"));
    save->SetFont(kFont, 14, FontWeight::Bold);
    save->SetBorder(0, Colors::Transparent);
    save->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(32));
    FollowTheme(save, ButtonVariant::Primary);
    save->SetDisabled(modified.empty());
    save->onClick = [this]() { Later([this]() { Save(); }); };
    side->AddChild(save);
    side->AddChild(Gap(8));

    auto undo = SideButton("Undo", Tr("Undo"), false);
    undo->SetDisabled(!page || !page->CanUndo());
    undo->onClick = [this]() { Later([this]() { Undo(); }); };
    auto redo = SideButton("Redo", Tr("Redo"), false);
    redo->SetDisabled(!page || !page->CanRedo());
    redo->onClick = [this]() { Later([this]() { Redo(); }); };
    side->AddChild(Pair("UndoRow", undo, redo));

    auto back = SideButton("Back", Tr("Back"), false);
    back->SetDisabled(!CanGoBack());
    back->onClick = [this]() { Later([this]() { GoBack(); }); };
    auto forward = SideButton("Forward", Tr("Forward"), false);
    forward->SetDisabled(!CanGoForward());
    forward->onClick = [this]() { Later([this]() { GoForward(); }); };
    side->AddChild(Pair("HistoryRow", back, forward));
    side->AddChild(Gap(16));

    // What a click on a link does: the two ways, the one in use marked.
    side->AddChild(SideCaption("LinksTitle", Tr("A CLICK ON A LINK"), look.accent));
    side->AddChild(Gap(4));
    auto follow = SideButton("LinksFollow", Tr("Follows it"), followLinks);
    follow->onClick = [this]() { Later([this]() { SetFollowLinks(true); }); };
    auto editLinks = SideButton("LinksEdit", Tr("Edits its text"), !followLinks);
    editLinks->onClick = [this]() { Later([this]() { SetFollowLinks(false); }); };
    side->AddChild(Pair("LinksRow", follow, editLinks));

    if (page) {
        side->AddChild(Gap(16));
        side->AddChild(SideCaption("PageTitleCaption", Tr("THIS PAGE"), look.accent));
        side->AddChild(Gap(4));
        side->AddChild(SideCaption("PagePath", current, look.ink, 12, false));
        side->AddChild(Gap(6));
        side->AddChild(SideCaption("PageTitleLabel", Tr("Title (the browser tab, search results)"), look.ink, 12, false));
        side->AddChild(Gap(4));
        auto titleInput = CreateTextInput("PageTitle", 0, 0, 0, 32);
        titleInput->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(32));
        titleInput->SetFontSize(13);
        titleInput->SetFollowTheme(true);
        titleInput->SetText(page->Title());
        titleInput->SetReadOnly(!page->CanEdit());
        // Kept on Enter and on leaving the field - not on every key, each
        // of which would be a step to undo.
        titleInput->onEnterPressed = [this, field = titleInput.get()](const std::string&) {
            const std::string text = field->GetText();
            Later([this, text]() { SetPageTitle(text); });
            return true;
        };
        titleInput->onFocusLost = [this, field = titleInput.get()]() {
            const std::string text = field->GetText();
            Later([this, text]() { SetPageTitle(text); });
        };
        titleField = titleInput;
        side->AddChild(titleInput);
        side->AddChild(Gap(6));
        if (!page->CanEdit())
            side->AddChild(SideCaption("PageReadOnly", page->WhyReadOnly(), look.ink, 12, false));
        auto reload = SideButton("Reload", Tr("Read the file again"), false);
        reload->onClick = [this]() {
            Later([this]() {
                HtmlPage* shown = Page();
                std::shared_ptr<UltraCanvasWindow> window = windowRef.lock();
                if (!shown || !shown->IsModified() || !window) {
                    ReloadPage();
                    return;
                }
                // The changes not saved would go: asked first.
                UltraCanvasDialogManager::ShowConfirmation(
                    Tr("This page has changes that are not saved. Read it from its file again and drop them?"),
                    Tr("Read the file again"),
                    [this, alive = std::weak_ptr<bool>(alive)](bool confirmed) {
                        if (confirmed && !alive.expired()) Later([this]() { ReloadPage(); });
                    },
                    window.get());
            });
        };
        side->AddChild(reload);
        auto browser = SideButton("Browser", Tr("Show in the browser"), false);
        browser->SetTooltip(Tr("The saved file, as the system's browser shows it - with its scripts"));
        browser->onClick = [this]() {
            const std::string file = site.FilePath(current);
            if (onExternalLink) onExternalLink(file);
            else OpenURL(file);
        };
        side->AddChild(browser);
    }

    side->AddChild(Gap(16));
    side->AddChild(SideCaption("PagesTitle", Tr("PAGES"), look.accent));
    side->AddChild(Gap(6));
    for (size_t i = 0; i < site.Pages().size(); ++i) {
        const std::string& path = site.Pages()[i];
        const bool changed = std::find(modified.begin(), modified.end(), path) != modified.end();
        // A changed page carries a dot until it is saved.
        auto button = SideButton("Page" + std::to_string(i), (changed ? "\xE2\x97\x8F " : "") + path, path == current);
        button->SetTooltip(path);
        button->onClick = [this, path]() { Later([this, path]() { ShowPage(path); }); };
        side->AddChild(button);
    }

    // What a page takes from other sites - a style sheet, a font's sheet, a
    // picture: fetched once each, or left out.
    side->AddChild(Gap(16));
    side->AddChild(SideCaption("WebTitle", Tr("STYLES AND PICTURES FROM THE WEB"), look.accent));
    side->AddChild(Gap(4));
    auto webOn = SideButton("WebShown", Tr("Shown"), webResources);
    webOn->onClick = [this]() { Later([this]() { SetLoadsWebResources(true); }); };
    auto webOff = SideButton("WebLeftOut", Tr("Left out"), !webResources);
    webOff->onClick = [this]() { Later([this]() { SetLoadsWebResources(false); }); };
    side->AddChild(Pair("WebRow", webOn, webOff));
}

} // namespace UltraPress
