// core/UltraCanvasEBookViewer.cpp
// eBook reading widget: engine chapters → HTML::ElementBuilder → CSSLayout.
// Version: 2.3.1 - zoom to width counts the scrollbar the content really has
// Version: 2.3.0 - the open contents button in the theme's accent
// Version: 2.2.2 - Prev, Next and Theme show flat icons, not "◀" "▶" "☾"
// Version: 2.2.1 - the system font size (pt) is converted to the builder's CSS px
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasEBookViewer.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"   // GetResourcesDir
#include "UltraCanvasUtils.h"    // NormalizePath
#include "HTMLReader/HTMLElementBuilder.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

// ============================================================================
// THEMES
// ============================================================================

struct UltraCanvasEBookViewer::ThemeColors {
    HTML::CssColor pageBackground;
    HTML::CssColor text;
    HTML::CssColor link;
    Color chromeBackground;    // toolbar / TOC panel
    Color chromeText;
    bool overrideAuthorColors;
};

UltraCanvasEBookViewer::ThemeColors
UltraCanvasEBookViewer::CurrentThemeColors() const {
    switch (theme) {
        case EBookViewerTheme::Sepia:
            return {{251, 241, 219, 255},          // warm paper
                    {90, 70, 50, 255},             // brown text
                    {120, 80, 40, 255},
                    Color(240, 228, 204, 255),
                    Color(90, 70, 50, 255),
                    true};
        case EBookViewerTheme::Night:
            return {{30, 30, 30, 255},
                    {201, 201, 201, 255},
                    {120, 160, 255, 255},
                    Color(45, 45, 45, 255),
                    Color(200, 200, 200, 255),
                    true};
        case EBookViewerTheme::Normal:
        default:
            return {{255, 255, 255, 255},
                    {20, 20, 20, 255},
                    {0, 0, 238, 255},
                    Color(245, 245, 245, 255),
                    Color(40, 40, 40, 255),
                    false};
    }
}

// ============================================================================
// CONSTRUCTION / UI
// ============================================================================

UltraCanvasEBookViewer::UltraCanvasEBookViewer(const std::string& id,
                                               float w, float h)
    : UltraCanvasContainer(id, w, h) {
    // Book text starts at the interface font size (A-/A+ adjust from there).
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        float systemSize = static_cast<float>(app->GetSystemFontStyle().fontSize);
        // The system size is in points; the HTML builder takes CSS px.
        if (systemSize > 0.f) baseFontSizePx = systemSize * 96.f / 72.f;
    }
    BuildUI();
    ApplyThemeColors();
    RefreshToolbarState();
}

void UltraCanvasEBookViewer::BuildUI() {
    layout.SetFlex(CSSLayout::FlexDirection::Column).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // Only the content pane scrolls; the viewer itself and its chrome rows
    // must never sprout their own scrollbars over the toolbar.
    auto disableScrollbars = [](UltraCanvasContainer& container) {
        ContainerStyle style = container.GetContainerStyle();
        style.autoShowScrollbars = false;
        container.SetContainerStyle(style);
    };
    disableScrollbars(*this);

    // ---- toolbar ----
    toolbar = std::make_shared<UltraCanvasContainer>(id + "_toolbar");
    disableScrollbars(*toolbar);
    toolbar->size.height = CSSLayout::Dimension::Px(40);
    // The body's flex base size is the chapter's content height, so a long
    // chapter puts the column into shrink mode — the toolbar must keep its
    // 40px; the body absorbs the overflow and the content pane scrolls.
    toolbar->layoutItem.SetFlexShrink(0);
    toolbar->layout.SetFlex(CSSLayout::FlexDirection::Row);
    toolbar->layout.SetFlexGap(4.f);
    toolbar->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    toolbar->box.padding.left = CSSLayout::Dimension::Px(6);
    toolbar->box.padding.right = CSSLayout::Dimension::Px(6);

    auto makeButton = [&](const char* name, const char* text, float width = 34.f) {
        auto button = std::make_shared<UltraCanvasButton>(id + name, text);
        button->size.width = CSSLayout::Dimension::Px(width);
        button->size.height = CSSLayout::Dimension::Px(28);
        toolbar->AddChild(button);
        return button;
    };

    // The icon buttons draw their icon as a mask so it takes the button's
    // text color, tracking the normal/active/disabled state (dark on the
    // toolbar, light when the contents pane is open). Prev, Next and Theme
    // used to be "◀", "▶" and "☾", which the bundled UI font lacks: where no
    // fallback font has them either they showed as hex boxes.
    auto makeIconButton = [&](const char* name, const char* iconFile, const char* tooltip) {
        auto button = makeButton(name, "");
        button->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/" + iconFile));
        button->SetIconPosition(ButtonIconPosition::Center);
        button->SetIconSize(18, 18);
        button->SetUseIconAsMask(true);
        button->SetIconMaskColor(Colors::Transparent);   // follow the text color
        button->SetTooltip(tooltip);
        return button;
    };

    // All controls sit on the left; the chapter title fills the rest.
    btnPrev = makeIconButton("_prev", "menu/chevron-left.svg", "Previous chapter");
    btnNext = makeIconButton("_next", "menu/chevron-right.svg", "Next chapter");
    btnFontMinus = makeButton("_fminus", "A-", 40.f);
    btnFontPlus = makeButton("_fplus", "A+", 40.f);
    btnTheme = makeIconButton("_theme", "menu/moon.svg", "Page colours: normal, sepia, night");
    btnToc = makeIconButton("_toc", "list-ordered.svg", "Contents");

    chapterLabel = std::make_shared<UltraCanvasLabel>(id + "_chapter", "");
    chapterLabel->layoutItem.SetFlexGrow(1.f);
    chapterLabel->box.margin.left = CSSLayout::Dimension::Px(8);
    chapterLabel->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    toolbar->AddChild(chapterLabel);

    AddChild(toolbar);

    // ---- body: TOC ║ content (split pane with a draggable splitter) ----
    bodySplit = std::make_shared<UltraCanvasSplitPane>(
        id + "_body", SplitOrientation::Horizontal);
    bodySplit->layoutItem.SetFlexGrow(1.f).SetFlexShrink(1.f);

    tocList = std::make_shared<UltraCanvasListView>(id + "_toclist");
    tocList->layoutItem.SetFlexGrow(1.f);

    contentScroll = std::make_shared<UltraCanvasContainer>(id + "_content");
    contentScroll->layoutItem.SetFlexGrow(1.f);
    // Chapter content reflows to the pane width (images are capped at 100%),
    // so horizontal scrolling is never meaningful here. Without this, the
    // vertical scrollbar appearing narrows the viewport by its track size and
    // fabricates a track-sized horizontal overflow — a stray scrollbar with a
    // ~full-width thumb at the bottom of every long chapter.
    {
        ContainerStyle contentStyle = contentScroll->GetContainerStyle();
        // This pane IS the scroll view for a chapter taller than the window,
        // so it opts in: containers do not scroll unless asked.
        contentStyle.autoShowScrollbars = true;
        contentStyle.autoShowHorizontalScrollbar = false;
        contentScroll->SetContainerStyle(contentStyle);
    }

    contentPane = bodySplit->AddPane(1.0);
    disableScrollbars(*contentPane);
    contentPane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    contentPane->AddChild(contentScroll);

    if (tocVisible) AttachTocPane();

    AddChild(bodySplit);

    // ---- wiring ----
    btnPrev->SetOnClick([this]() { PreviousChapter(); });
    btnNext->SetOnClick([this]() { NextChapter(); });
    btnFontMinus->SetOnClick([this]() { DecreaseFontSize(); });
    btnFontPlus->SetOnClick([this]() { IncreaseFontSize(); });
    btnTheme->SetOnClick([this]() {
        switch (theme) {
            case EBookViewerTheme::Normal: SetTheme(EBookViewerTheme::Sepia); break;
            case EBookViewerTheme::Sepia:  SetTheme(EBookViewerTheme::Night); break;
            case EBookViewerTheme::Night:  SetTheme(EBookViewerTheme::Normal); break;
        }
    });
    btnToc->SetOnClick([this]() { ToggleTableOfContents(); });

    tocList->onItemClicked = [this](int row) {
        if (row >= 0 && row < static_cast<int>(tocRowToChapter.size())) {
            int chapter = tocRowToChapter[static_cast<size_t>(row)];
            if (chapter >= 0) GoToChapter(chapter);
        }
    };

    // The TOC starts visible, so the button starts highlighted.
    RefreshTocButtonHighlight();
}

void UltraCanvasEBookViewer::AttachTocPane() {
    if (tocPane || !bodySplit) return;

    tocPane = bodySplit->InsertPane(0);
    ContainerStyle paneStyle = tocPane->GetContainerStyle();
    paneStyle.autoShowScrollbars = false;   // the ListView scrolls itself
    tocPane->SetContainerStyle(paneStyle);
    tocPane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tocPane->AddChild(tocList);
    tocList->SetVisible(true);

    bodySplit->SetPaneMinSize(0, 180);
    bodySplit->SetPaneMinSize(1, 240);
    int total = bodySplit->GetWidth();
    if (total > tocWidthPx + 240) {
        // Restore the remembered TOC width against the current body width.
        bodySplit->SetPaneSizes({tocWidthPx, total - tocWidthPx});
    } else {
        // Not laid out yet (or very narrow): fall back to a 30/70 split.
        bodySplit->SetPaneSizes({3, 7});
    }
}

void UltraCanvasEBookViewer::DetachTocPane() {
    if (!tocPane || !bodySplit) return;

    int width = tocPane->GetWidth();
    if (width > 0) tocWidthPx = width;

    tocList->SetVisible(false);
    tocPane->RemoveChild(tocList);
    bodySplit->RemovePane(tocPane.get());
    tocPane.reset();
}

// ============================================================================
// DOCUMENT
// ============================================================================

bool UltraCanvasEBookViewer::LoadDocument(const std::string& filePath) {
    CloseDocument();

    engine = CreateEBookEngineForFile(filePath);
    if (!engine) {
        lastError = "Unsupported eBook format: " + filePath;
        if (onError) onError(lastError);
        return false;
    }
    engine->onProgress = [this](float progress, const std::string& status) {
        if (onLoadProgress) onLoadProgress(progress, status);
    };

    if (!engine->LoadFromFile(filePath)) {
        lastError = engine->GetLastError();
        engine.reset();
        if (onError) onError(lastError);
        RebuildChapterContent();
        return false;
    }
    return FinishLoad();
}

bool UltraCanvasEBookViewer::LoadDocumentFromMemory(std::vector<uint8_t> data,
                                                    const std::string& nameHint) {
    CloseDocument();

    engine = CreateEBookEngineForFile(nameHint);
    if (!engine) {
        lastError = "Unsupported eBook format: " + nameHint;
        if (onError) onError(lastError);
        return false;
    }
    engine->onProgress = [this](float progress, const std::string& status) {
        if (onLoadProgress) onLoadProgress(progress, status);
    };

    if (!engine->LoadFromMemory(std::move(data))) {
        lastError = engine->GetLastError();
        engine.reset();
        if (onError) onError(lastError);
        RebuildChapterContent();
        return false;
    }
    return FinishLoad();
}

bool UltraCanvasEBookViewer::FinishLoad() {
    lastError.clear();
    currentChapter = -1;
    PopulateTOC();
    if (onDocumentLoaded) onDocumentLoaded(engine->GetMetadata());
    GoToChapter(0);
    return true;
}

void UltraCanvasEBookViewer::CloseDocument() {
    if (engine) {
        engine->Close();
        engine.reset();
    }
    currentChapter = -1;
    lastError.clear();
    tocRowToChapter.clear();
    if (tocModel) tocModel->Clear();
    RebuildChapterContent();
    RefreshToolbarState();
}

// ============================================================================
// NAVIGATION
// ============================================================================

void UltraCanvasEBookViewer::GoToChapter(int index) {
    if (!IsDocumentLoaded()) return;
    index = std::clamp(index, 0, engine->GetChapterCount() - 1);
    if (index == currentChapter) return;

    currentChapter = index;
    RebuildChapterContent();
    RefreshToolbarState();

    if (onChapterChanged) {
        onChapterChanged(currentChapter,
                         engine->GetChapter(currentChapter).title);
    }
}

// ============================================================================
// APPEARANCE / PANELS
// ============================================================================

void UltraCanvasEBookViewer::SetTheme(EBookViewerTheme newTheme) {
    if (theme == newTheme) return;
    theme = newTheme;
    ApplyThemeColors();
    RebuildChapterContent();
}

void UltraCanvasEBookViewer::SetBaseFontSize(float px) {
    px = std::clamp(px, 8.f, 48.f);
    if (px == baseFontSizePx) return;
    baseFontSizePx = px;
    RebuildChapterContent();
}

void UltraCanvasEBookViewer::SetContentFontFamily(const std::string& family) {
    if (contentFontFamily == family) return;
    contentFontFamily = family;
    RebuildChapterContent();
}

float UltraCanvasEBookViewer::EffectiveFontSize() const {
    return std::clamp(baseFontSizePx * zoomLevel, 6.f, 120.f);
}

void UltraCanvasEBookViewer::SetZoom(float level) {
    level = std::clamp(level, kMinZoom, kMaxZoom);
    if (std::abs(level - zoomLevel) < 0.001f) return;
    zoomLevel = level;
    RebuildChapterContent();
    if (onZoomChanged) onZoomChanged(GetZoomPercent());
}

void UltraCanvasEBookViewer::ZoomToWidth() {
    if (!IsDocumentLoaded() || !contentScroll) return;

    // The content pane width, minus the reading margins (RebuildChapterContent
    // sets 28px on each side) and room for the vertical scrollbar. Scale the
    // text so a comfortable line measure (~kTargetCharsPerLine characters at a
    // ~0.5em average advance) spans that width, so a wider pane reads larger.
    float paneWidth = contentScroll->GetWidth();
    if (paneWidth <= 0.f) return;
    constexpr float kReadingMarginsPx = 28.f * 2.f;
    const float scrollbarPx = static_cast<float>(contentScroll->GetContainerStyle().scrollbarStyle.Gutter());
    constexpr float kTargetCharsPerLine = 50.f;
    constexpr float kAverageAdvanceEm = 0.5f;
    float usableWidth = paneWidth - kReadingMarginsPx - scrollbarPx;
    if (usableWidth <= 0.f) return;

    float targetFont = usableWidth / (kTargetCharsPerLine * kAverageAdvanceEm);
    SetZoom(targetFont / baseFontSizePx);
}

void UltraCanvasEBookViewer::ZoomToHeight() {
    if (!IsDocumentLoaded() || !contentScroll || !contentRoot) return;

    // Fit the current chapter into the visible pane height. Both sizes come
    // from the last layout pass, so scaling the font by their ratio brings the
    // content close to a single screen; because reflow makes height only
    // roughly proportional to font size, clicking again refines the fit.
    float paneHeight = contentScroll->GetHeight();
    float contentHeight = contentRoot->GetHeight();
    if (paneHeight <= 0.f || contentHeight <= 0.f) return;

    SetZoom(zoomLevel * (paneHeight / contentHeight));
}

void UltraCanvasEBookViewer::ShowTableOfContents(bool show) {
    if (tocVisible == show) return;
    tocVisible = show;
    if (show) AttachTocPane();
    else      DetachTocPane();
    RefreshTocButtonHighlight();
    InvalidateLayout();
    RequestRedraw();
}

void UltraCanvasEBookViewer::RefreshTocButtonHighlight() {
    if (!btnToc) return;

    // Copy the current style so the icon / mask / size set in BuildUI survive;
    // only the state colors change. The icon is a mask that follows the text
    // color, so setting light text also lightens the icon when active.
    ButtonStyle style = btnToc->GetStyle();
    if (tocVisible) {
        // The theme's accent with the text that reads on it, so the button
        // reads as "on" in the desktop's accent colour.
        const ThemeRoles& r = UltraCanvasTheme::Current().roles;
        style.normalColor = r.accent;
        style.hoverColor = r.accentHover;
        style.pressedColor = r.accentHover;
        style.normalTextColor = r.onAccent;
        style.hoverTextColor = r.onAccent;
        style.pressedTextColor = r.onAccent;
        style.borderColor = r.accentHover;
    } else {
        style.normalColor = Colors::ButtonFace;
        style.hoverColor = Colors::SelectionHover;
        style.pressedColor = Color(204, 228, 247, 255);
        style.normalTextColor = Colors::TextDefault;
        style.hoverTextColor = Colors::TextDefault;
        style.pressedTextColor = Colors::TextDefault;
        style.borderColor = Colors::ButtonShadow;
    }
    btnToc->SetStyle(style);
    btnToc->RequestRedraw();
}

void UltraCanvasEBookViewer::ShowToolbar(bool show) {
    if (toolbar) toolbar->SetVisible(show);
    InvalidateLayout();
    RequestRedraw();
}

void UltraCanvasEBookViewer::ApplyThemeColors() {
    ThemeColors colors = CurrentThemeColors();
    SetBackgroundColor(colors.chromeBackground);
    if (toolbar) toolbar->SetBackgroundColor(colors.chromeBackground);
    if (contentScroll) {
        contentScroll->SetBackgroundColor(Color(colors.pageBackground.r,
                                                colors.pageBackground.g,
                                                colors.pageBackground.b,
                                                colors.pageBackground.a));
    }
    if (chapterLabel) chapterLabel->SetTextColor(colors.chromeText);
}

// ============================================================================
// CONTENT
// ============================================================================

void UltraCanvasEBookViewer::RebuildChapterContent() {
    if (!contentScroll) return;
    contentScroll->ClearChildren();
    contentRoot.reset();
    chapterAnchors.clear();
    pendingAnchorId.clear();

    if (!IsDocumentLoaded() || currentChapter < 0) {
        auto placeholder = std::make_shared<UltraCanvasLabel>(
            id + "_empty",
            lastError.empty() ? "No document loaded" : lastError);
        placeholder->box.margin.top = CSSLayout::Dimension::Px(32);
        placeholder->box.margin.left = CSSLayout::Dimension::Px(32);
        placeholder->SetTextColor(Color(128, 128, 128, 255));
        contentScroll->AddChild(placeholder);
        contentScroll->ScrollToVertical(0);
        RequestRedraw();
        return;
    }

    EBookChapter chapter = engine->GetChapter(currentChapter);
    ThemeColors colors = CurrentThemeColors();

    HTML::BuildOptions options;
    options.style.baseFontSizePx = EffectiveFontSize();
    options.style.baseFontFamily = contentFontFamily;
    options.style.textColor = colors.text;
    options.style.linkColor = colors.link;
    options.style.overrideAuthorColors = colors.overrideAuthorColors;
    options.resourceLoader = [this, chapter](const std::string& href) {
        return engine->GetResource(ResolveEBookHref(chapter.href, href));
    };
    options.onLinkActivated = [this, base = chapter.href](const std::string& href) {
        OpenLink(base, href);
    };

    HTML::ElementBuilder builder;
    HTML::BuildResult result = builder.Build(chapter.content, options);
    if (!result.root) {
        lastError = "Failed to build chapter content";
        if (onError) onError(lastError);
        return;
    }

    // Reading margins around the page content.
    result.root->box.padding.top = CSSLayout::Dimension::Px(24);
    result.root->box.padding.bottom = CSSLayout::Dimension::Px(48);
    result.root->box.padding.left = CSSLayout::Dimension::Px(28);
    result.root->box.padding.right = CSSLayout::Dimension::Px(28);

    chapterAnchors = std::move(result.anchors);
    contentRoot = result.root;
    contentScroll->AddChild(result.root);
    contentScroll->ScrollToVertical(0);
    RequestRedraw();
}

void UltraCanvasEBookViewer::OpenLink(const std::string& baseHref,
                                      const std::string& href) {
    if (href.empty() || !IsDocumentLoaded()) return;

    // External schemes are the application's business, not the reader's.
    if (href.find("://") != std::string::npos || href.rfind("mailto:", 0) == 0) {
        if (onExternalLink) onExternalLink(href);
        return;
    }

    std::string path = href;
    std::string fragment;
    size_t hash = path.find('#');
    if (hash != std::string::npos) {
        fragment = path.substr(hash + 1);
        path = path.substr(0, hash);
    }

    if (path.empty()) {                       // same-document fragment
        ScrollToAnchor(fragment);
        return;
    }

    int chapter = engine->GetChapterIndexForHref(ResolveEBookHref(baseHref, path));
    if (chapter < 0) return;
    if (chapter == currentChapter) {          // content already laid out
        ScrollToAnchor(fragment);
        return;
    }

    GoToChapter(chapter);
    // The new content has no layout yet, so anchor positions are unknown —
    // defer the fragment scroll until the next Arrange. (GoToChapter's
    // rebuild cleared any stale pending anchor.)
    if (currentChapter == chapter && !fragment.empty()) {
        pendingAnchorId = fragment;
    }
}

bool UltraCanvasEBookViewer::ScrollToAnchor(const std::string& anchorId) {
    if (!contentScroll) return false;
    if (anchorId.empty()) {
        contentScroll->ScrollToVertical(0);
        return true;
    }

    auto it = chapterAnchors.find(anchorId);
    if (it == chapterAnchors.end() || !it->second) return false;

    // Children's finalBounds are in the parent's border-box frame, so the
    // anchor's offset inside the content pane is the plain sum up the chain.
    float y = 0.f;
    CSSLayout::Element* element = it->second.get();
    while (element && element != contentScroll.get()) {
        y += element->finalBounds.y;
        element = element->Parent();
    }
    if (!element) return false;   // not part of the current content tree

    // The scroll range is measured from the content-box origin.
    y -= contentScroll->GetBorderTopWidth() + contentScroll->GetPaddingTop();
    contentScroll->ScrollToVertical(std::max(0, static_cast<int>(y)));
    RequestRedraw();
    return true;
}

void UltraCanvasEBookViewer::Arrange(const Rect2Df& finalRect,
                                     const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    if (!pendingAnchorId.empty()) {
        std::string anchor = std::move(pendingAnchorId);
        pendingAnchorId.clear();
        ScrollToAnchor(anchor);
    }
}

void UltraCanvasEBookViewer::PopulateTOC() {
    tocRowToChapter.clear();
    tocModel = std::make_shared<UltraCanvasSimpleListModel>();

    if (IsDocumentLoaded()) {
        std::function<void(const std::vector<EBookTOCEntry>&, int)> add =
            [&](const std::vector<EBookTOCEntry>& entries, int depth) {
                for (const auto& entry : entries) {
                    std::string label(static_cast<size_t>(depth) * 2, ' ');
                    label += entry.title.empty() ? "(untitled)" : entry.title;
                    tocModel->AddItem(label);
                    tocRowToChapter.push_back(entry.pageNumber);
                    add(entry.children, depth + 1);
                }
            };
        add(engine->GetTableOfContents(), 0);
    }

    if (tocList) tocList->SetModel(tocModel);
}

void UltraCanvasEBookViewer::RefreshToolbarState() {
    bool hasDoc = IsDocumentLoaded();
    int count = hasDoc ? engine->GetChapterCount() : 0;

    if (btnPrev) btnPrev->SetDisabled(!hasDoc || currentChapter <= 0);
    if (btnNext) btnNext->SetDisabled(!hasDoc || currentChapter >= count - 1);
    if (btnFontMinus) btnFontMinus->SetDisabled(!hasDoc);
    if (btnFontPlus) btnFontPlus->SetDisabled(!hasDoc);

    if (chapterLabel) {
        if (hasDoc && currentChapter >= 0) {
            std::string title = engine->GetChapter(currentChapter).title;
            if (title.empty()) title = engine->GetMetadata().title;
            chapterLabel->SetText(title + "  (" +
                                  std::to_string(currentChapter + 1) + "/" +
                                  std::to_string(count) + ")");
        } else {
            chapterLabel->SetText("");
        }
    }
}

// ============================================================================
// EVENTS
// ============================================================================

bool UltraCanvasEBookViewer::OnEvent(const UCEvent& event) {
    if (event.type == UCEventType::KeyDown && IsDocumentLoaded()) {
        switch (event.virtualKey) {
            case UCKeys::Right:
            case UCKeys::PageDown:
                NextChapter();
                return true;
            case UCKeys::Left:
            case UCKeys::PageUp:
                PreviousChapter();
                return true;
            case UCKeys::Home:
                GoToChapter(0);
                return true;
            case UCKeys::End:
                GoToChapter(GetChapterCount() - 1);
                return true;
            default:
                break;
        }
    }
    return UltraCanvasContainer::OnEvent(event);
}

// ============================================================================
// FACTORY
// ============================================================================

std::shared_ptr<UltraCanvasEBookViewer> CreateEBookViewer(
    const std::string& id, float w, float h) {
    return std::make_shared<UltraCanvasEBookViewer>(id, w, h);
}

} // namespace UltraCanvas
