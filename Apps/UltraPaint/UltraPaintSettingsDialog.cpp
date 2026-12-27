// Apps/UltraPaint/UltraPaintSettingsDialog.cpp
// UltraPaint's settings window. Its pages - Display > Mouse pointer
// magnification glass, Tab style, Tool palette and Theme - are laid out the
// way UltraFiler's settings are: a bold title, a caption, the controls, and
// where it helps a notes block at the foot that says what the setting does. The tree's root
// row is hidden, so Display is the top level; selecting it moves on to its
// first page.
// Version: 1.6.0 - Display > Tab style: the designs of the image tabs, each shown by an example
//                  (UltraCanvasTabDesign); the window taller, so that they are all in view
// Version: 1.5.2 - the note on the pixel grid gives the rule (magnification times the view's zoom,
//                  from 8x) rather than 4x alone; the window taller for it
// Version: 1.5.1 - the magnification glass: 5x and 6x beside 2x, 3x and 4x; the window taller for them
// Version: 1.5.0 - a dark look: the dialog's colours are the theme's roles under a dark theme and follow a change (UltraCanvasThemeFollow); its light look is unchanged
// Version: 1.4.0 - Display > Theme: the look of UltraPaint alone - System, Light or Dark (SetAppLook)
// Version: 1.3.0 - the choices wrap a longer translation onto another line (SetLabelWrap)
// Version: 1.2.0 - every text in the person's language (Tr); the bottom buttons size to their text
// Version: 1.1.0 - Display > Tool palette: an adaptive or a static toolbar
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraPaintSettingsDialog.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasTabDesign.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraPaintDialogs.h"   // UltraPaintDialogParts::SizeButtonToText
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {
    constexpr float kTitleFontSize = 15.0f;
    constexpr float kTextFontSize  = 10.0f;
    constexpr float kNoteFontSize  = 9.0f;
    constexpr float kTreeFontSize  = 9.0f;
    constexpr int   kPagePadding   = 20;
    constexpr int   kTextWidth     = 400;
    constexpr int   kControlHeight = 22;

    // The dialog's light colours are its own; under a dark look the theme's
    // roles. Each is a function, read when an element is styled and again
    // when the look changes (UltraCanvasThemeFollow) - the look can be
    // changed on this dialog's own Theme page.
    using UltraPaintDialogParts::LookColor;
    using Tone = UltraCanvasThemeFollow::Tone;
    Color TextColor()      { return LookColor(Color( 40,  40,  44, 255), &ThemeRoles::ink); }
    Color NoteTextColor()  { return LookColor(Color( 96,  96, 104, 255), &ThemeRoles::inkMuted); }
    Color NoteBackground() { return LookColor(Color(244, 245, 248, 255), &ThemeRoles::well); }
    Color NoteAccent()     { return LookColor(Color(160, 176, 200, 255), &ThemeRoles::lineStrong); }
    Color DialogGround()   { return LookColor(Color(249, 249, 251, 255), &ThemeRoles::ground); }
    Color TreeGround()     { return LookColor(Color(243, 243, 246, 255), &ThemeRoles::well); }
    Color PageGround()     { return LookColor(Color(255, 255, 255, 255), &ThemeRoles::panel); }
    Color BottomLine()     { return LookColor(Color(225, 225, 230, 255), &ThemeRoles::line); }

    // A note box under a page: a soft ground with a bar down its left edge.
    void StyleNotes(const std::shared_ptr<UltraCanvasContainer>& notes) {
        UltraCanvasThemeFollow::Fill(notes, NoteBackground);
        UltraCanvasThemeFollow::Style(notes, "bar", [](UltraCanvasContainer& n, const UltraCanvasTheme&) {
            n.SetBorderLeft(3, NoteAccent());
        });
    }

    // A radio's or a checkbox's label in the dialog's text colour and size:
    // the theme over the element first (a style set by hand stops it
    // following), then the dialog's own.
    template <typename Toggle>
    void StyleToggle(const std::shared_ptr<Toggle>& toggle) {
        UltraCanvasThemeFollow::Style(toggle, "style", [](Toggle& t, const UltraCanvasTheme& theme) {
            t.ApplyTheme(theme);
            auto style = t.GetVisualStyle();
            style.base.fontSize       = kTextFontSize;
            style.base.textColor      = TextColor();
            style.base.textHoverColor = TextColor();
            t.SetVisualStyle(style);
        });
    }

    // Page ids double as tree node ids.
    constexpr const char* kPageDisplay   = "display";
    constexpr const char* kPageMagnifier = "display/magnifier";
    constexpr const char* kPageTabStyle  = "display/tabs";
    constexpr const char* kPagePalette   = "display/palette";
    constexpr const char* kPageTheme     = "display/theme";

    std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id, const std::string& text,
                                                float fontSize = kTextFontSize, Tone color = TextColor) {
        auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 20);
        l->SetText(text);
        l->SetFontSize(fontSize);
        UltraCanvasThemeFollow::Ink(l, color);
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        l->size.width  = CSSLayout::Dimension::Auto();
        l->size.height = CSSLayout::Dimension::Auto();
        return l;
    }

    // A paragraph: word-wrapped at `width`, as tall as its lines.
    std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id, const std::string& text,
                                               int width = kTextWidth, float fontSize = kTextFontSize,
                                               Tone color = TextColor) {
        auto l = MakeLabel(id, text, fontSize, color);
        l->SetWrap(TextWrap::WrapWord);
        l->size.width = CSSLayout::Dimension::Px(width);
        return l;
    }

    std::shared_ptr<UltraCanvasRadio> MakeChoice(const std::string& id, const std::string& text, bool checked) {
        auto radio = UltraCanvasRadio::Create(id, -1, -1, text, checked);
        StyleToggle(radio);
        // A longer translation wraps onto a second line instead of being cut off
        radio->SetLabelWrap(true);
        radio->size.width  = CSSLayout::Dimension::Px(kTextWidth);
        radio->size.height = CSSLayout::Dimension::Auto();
        radio->boxConstraints = CSSLayout::BoxConstraints{};
        radio->boxConstraints->minHeight = CSSLayout::Dimension::Px(kControlHeight);
        radio->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return radio;
    }
}

UltraPaintSettingsDialog::UltraPaintSettingsDialog(UltraPaintSettings* s) : UltraCanvasWindow(), settings(s) {
    config_.title = Tr("UltraPaint - Settings");
    // Every tab design in view at once - the page scrolls in a smaller
    // window - and five magnifications above the notes, whose longer
    // translations take a line or two more than the English
    config_.width = 700; config_.height = 690;
    config_.minWidth = 600; config_.minHeight = 400;
    config_.resizable = true;
    config_.type = WindowType::Dialog;
    config_.deleteOnClose = true;
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    SetBackgroundColor(DialogGround());

    // ----- settings-page tree | page area -----
    auto content = std::make_shared<UltraCanvasContainer>("ups-content");
    content->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    content->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    tree = std::make_shared<UltraCanvasTreeView>("ups-tree");
    tree->SetFontSize(kTreeFontSize);
    tree->SetRowHeight(24);
    tree->SetSelectionMode(TreeSelectionMode::Single);
    tree->SetLineStyle(TreeLineStyle::NoLine);
    UltraCanvasThemeFollow::Fill(tree, TreeGround);
    // A section (Display) has no page of its own: selecting it moves on to
    // its first page.
    tree->SetShowFirstChildOnExpand(true);
    tree->SetAutoExpandSelectedNode(true);
    // Wide enough for "Mouse pointer magnification glass" at the tree's font.
    tree->size.width = CSSLayout::Dimension::Px(240);
    tree->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    TreeNodeData rootData;
    rootData.nodeId = "settings";
    rootData.text = Tr("Settings");
    tree->SetRootNode(rootData);
    TreeNodeData display;
    display.nodeId = kPageDisplay;
    display.text = Tr("Display");
    tree->AddNode("settings", display);
    TreeNodeData magnifier;
    magnifier.nodeId = kPageMagnifier;
    magnifier.text = Tr("Mouse pointer magnification glass");
    tree->AddNode(kPageDisplay, magnifier);
    TreeNodeData tabStyle;
    tabStyle.nodeId = kPageTabStyle;
    tabStyle.text = Tr("Tab style");
    tree->AddNode(kPageDisplay, tabStyle);
    TreeNodeData palette;
    palette.nodeId = kPagePalette;
    palette.text = Tr("Tool palette");
    tree->AddNode(kPageDisplay, palette);
    TreeNodeData theme;
    theme.nodeId = kPageTheme;
    theme.text = AppLookCaption();
    tree->AddNode(kPageDisplay, theme);
    // After the nodes: hiding the root promotes its children to the top
    // level, which it can only do once they exist.
    tree->SetRootVisible(false);
    content->AddChild(tree);

    pageArea = std::make_shared<UltraCanvasContainer>("ups-pages");
    pageArea->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pageArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    UltraCanvasThemeFollow::Fill(pageArea, PageGround);
    content->AddChild(pageArea);

    auto page = BuildMagnifierPage();
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    pages[kPageMagnifier] = page;
    pageArea->AddChild(page);
    auto tabStylePage = BuildTabStylePage();
    tabStylePage->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    pages[kPageTabStyle] = tabStylePage;
    pageArea->AddChild(tabStylePage);
    auto palettePage = BuildPalettePage();
    palettePage->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    pages[kPagePalette] = palettePage;
    pageArea->AddChild(palettePage);
    auto themePage = BuildThemePage();
    themePage->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    pages[kPageTheme] = themePage;
    pageArea->AddChild(themePage);
    AddChild(content);

    // ----- bottom bar: [Restore defaults]            [Close] -----
    auto bottom = std::make_shared<UltraCanvasContainer>("ups-bottom");
    bottom->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center)
                  .SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    bottom->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    bottom->SetPadding(8, 12, 8, 12);
    // no fill of its own: the window's ground, which follows the theme
    UltraCanvasThemeFollow::Style(bottom, "line", [](UltraCanvasContainer& b, const UltraCanvasTheme&) {
        b.SetBorderTop(1, BottomLine());
    });

    auto restore = std::make_shared<UltraCanvasButton>("ups-restore", 0, 0, 150, 28, Tr("Restore defaults"));
    restore->SetFontSize(kTextFontSize);
    UltraPaintDialogParts::SizeButtonToText(restore);   // a longer translation widens it
    // The page shown goes back to its defaults; the other pages keep theirs.
    restore->onClick = [this]() {
        if (!settings) return;
        if (currentPage == kPageTheme) {
            // The look is the application's own, kept beside the desktop's
            // (Appearance.UltraPaint.conf), not in these settings.
            ChooseAppLook("system", this);
            UpdateThemeControls();
            return;
        }
        if (currentPage == kPagePalette) {
            settings->RestorePaletteDefaults();
            UpdatePaletteControls();
        } else if (currentPage == kPageTabStyle) {
            settings->RestoreTabDefaults();
            UpdateTabStyleControls();
        } else {
            settings->RestoreMagnifierDefaults();
            UpdateMagnifierControls();
        }
        Changed();
    };
    bottom->AddChild(restore);

    auto close = std::make_shared<UltraCanvasButton>("ups-close", 0, 0, 90, 28, Tr("Close"));
    close->SetFontSize(kTextFontSize);
    UltraPaintDialogParts::SizeButtonToText(close);
    close->onClick = [this]() { Close(); };
    bottom->AddChild(close);
    AddChild(bottom);

    tree->onNodeSelected = [this](TreeNode* node) {
        if (!node) return;
        TreeNode* leaf = node;
        while (leaf && leaf->HasChildren()) leaf = leaf->FirstChild();
        if (leaf && leaf != node) { tree->SelectNode(leaf); return; }
        ShowPage(node->data.nodeId);
    };
    // The first page is up from the start, with its row selected.
    if (TreeNode* node = tree->FindNode(kPageMagnifier)) {
        for (TreeNode* parent = node->parent; parent; parent = parent->parent) tree->ExpandNode(parent);
        tree->SelectNode(node);
    }
    ShowPage(kPageMagnifier);

    // Escape closes, matching the framework's dialog convention.
    SetEventCallback([this](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) { Close(); return true; }
        return false;
    });
}

std::shared_ptr<UltraCanvasContainer> UltraPaintSettingsDialog::BuildMagnifierPage() {
    const std::string id = "ups-page-magnifier";
    auto page = std::make_shared<UltraCanvasContainer>(id);
    page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto title = MakeLabel(id + "-title", Tr("Mouse pointer magnification glass"), kTitleFontSize);
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText(id + "-caption",
            Tr("A small view over the canvas that shows the pixels around the pointer enlarged, "
               "with a crosshair on the pointer's own pixel, while the rectangle selection tool is active:"));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>(id + "-body");
    body->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    body->SetMargin(14, 0, 0, 0);

    magnifierBox = std::make_shared<UltraCanvasCheckbox>(id + "-enabled", 0, 0,
            static_cast<float>(kTextWidth), static_cast<float>(kControlHeight), Tr("Show the magnification glass"));
    magnifierBox->SetFontSize(kTextFontSize);
    StyleToggle(magnifierBox);
    magnifierBox->SetLabelWrap(true);   // a longer translation wraps instead of being cut off
    magnifierBox->size.width  = CSSLayout::Dimension::Px(kTextWidth);
    magnifierBox->size.height = CSSLayout::Dimension::Auto();
    magnifierBox->boxConstraints = CSSLayout::BoxConstraints{};
    magnifierBox->boxConstraints->minHeight = CSSLayout::Dimension::Px(kControlHeight);
    magnifierBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    magnifierBox->onStateChanged = [this](CheckedState, CheckedState now) {
        if (syncing || !settings) return;
        settings->magnifierEnabled = (now == CheckedState::Checked);
        Changed();
    };
    body->AddChild(magnifierBox);

    auto factorCaption = MakeText(id + "-factor-caption", Tr("Magnification, on top of the view's own zoom:"));
    factorCaption->SetMargin(10, 0, 0, 0);
    body->AddChild(factorCaption);
    // One choice for every factor the settings take
    const std::vector<std::string> factorTexts = { Tr("2x - twice the size"), Tr("3x - three times the size"),
                                                   Tr("4x - four times the size"), Tr("5x - five times the size"),
                                                   Tr("6x - six times the size") };
    const size_t factorCount = std::min(factorTexts.size(), static_cast<size_t>(
            UltraPaintSettings::kMaxMagnifierFactor - UltraPaintSettings::kMinMagnifierFactor + 1));
    factorRadios.assign(factorCount, nullptr);
    for (size_t i = 0; i < factorCount; ++i) {
        const int factor = UltraPaintSettings::kMinMagnifierFactor + static_cast<int>(i);
        factorRadios[i] = MakeChoice(id + "-factor-" + std::to_string(factor), factorTexts[i],
                                     settings && settings->magnifierFactor == factor);
        factorGroup.AddRadioButton(factorRadios[i]);
        body->AddChild(factorRadios[i]);
    }
    factorGroup.onSelectionChanged = [this](std::shared_ptr<UltraCanvasRadio> selected) {
        if (syncing || !selected || !settings) return;
        for (size_t i = 0; i < factorRadios.size(); ++i)
            if (selected == factorRadios[i])
                settings->magnifierFactor = UltraPaintSettings::kMinMagnifierFactor + static_cast<int>(i);
        Changed();
    };

    auto sizeRow = std::make_shared<UltraCanvasContainer>(id + "-size-row");
    sizeRow->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    sizeRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    sizeRow->size.width  = CSSLayout::Dimension::Px(kTextWidth);
    sizeRow->size.height = CSSLayout::Dimension::Px(32);
    sizeRow->SetMargin(10, 0, 0, 0);
    auto sizeLabel = MakeLabel(id + "-size-label", Tr("Window size:"));
    // 110 at least, wider for a longer caption in another language; the
    // slider gives way to it
    sizeLabel->size.width  = CSSLayout::Dimension::Auto();
    sizeLabel->size.height = CSSLayout::Dimension::Px(20);
    {
        CSSLayout::BoxConstraints limits = sizeLabel->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(110.0f);
        sizeLabel->boxConstraints = limits;
    }
    sizeLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    sizeRow->AddChild(sizeLabel);
    sizeSlider = CreateSlider(id + "-size", 0, 0, 200, 24);
    sizeSlider->SetRange(static_cast<float>(UltraPaintSettings::kMinMagnifierSize),
                         static_cast<float>(UltraPaintSettings::kMaxMagnifierSize));
    sizeSlider->SetStep(10.0f);
    sizeSlider->SetValue(static_cast<float>(settings ? settings->magnifierSize : UltraPaintSettings::kDefaultMagnifierSize));
    sizeSlider->size.width  = CSSLayout::Dimension::Px(200);
    sizeSlider->size.height = CSSLayout::Dimension::Px(24);
    sizeSlider->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    // Reported while the handle is dragged and when it is let go, so the
    // glass follows the slider instead of jumping at the end.
    auto sizeChanged = [this](float v) {
        if (syncing || !settings) return;
        settings->magnifierSize = static_cast<int>(v + 0.5f);
        if (sizeValue) { sizeValue->SetText(std::to_string(settings->magnifierSize) + " px"); sizeValue->RequestRedraw(); }
        Changed();
    };
    sizeSlider->onValueChanging = sizeChanged;
    sizeSlider->onValueChanged = sizeChanged;
    sizeRow->AddChild(sizeSlider);
    sizeValue = MakeLabel(id + "-size-value", "");
    sizeValue->size.width  = CSSLayout::Dimension::Px(60);
    sizeValue->size.height = CSSLayout::Dimension::Px(20);
    sizeRow->AddChild(sizeValue);
    body->AddChild(sizeRow);
    page->AddChild(body);

    // The spacer pushes the notes to the foot of the page.
    auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);

    auto notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
    notes->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    StyleNotes(notes);
    notes->SetPadding(10, 12, 10, 12);
    notes->AddChild(MakeText(id + "-note1",
            Tr("The glass sits in a corner of the canvas and moves to another one when the pointer "
               "comes near it, so it never covers the spot being selected. Its crosshair leaves the "
               "centre pixel clear: that pixel is the one under the pointer."),
            kTextWidth - 10, kNoteFontSize, NoteTextColor));
    notes->AddChild(MakeText(id + "-note2",
            Tr("The pixel grid appears in the glass from 8x in all - the magnification times the "
               "view's own zoom: at 2x with the view at 400 %, at 4x at 200 %, at 6x from 134 %."),
            kTextWidth - 10, kNoteFontSize, NoteTextColor));
    page->AddChild(notes);

    UpdateMagnifierControls();
    return page;
}

std::shared_ptr<UltraCanvasContainer> UltraPaintSettingsDialog::BuildPalettePage() {
    const std::string id = "ups-page-palette";
    auto page = std::make_shared<UltraCanvasContainer>(id);
    page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto title = MakeLabel(id + "-title", Tr("Tool palette"), kTitleFontSize);
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText(id + "-caption",
            Tr("Tools of a kind share one button of the palette - the selections, the pens, the "
               "shapes, the shading tools. Resting the pointer on it folds out a bar with all of "
               "them. The button shows:"));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>(id + "-body");
    body->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    body->SetMargin(14, 0, 0, 0);
    const bool adaptive = !settings || settings->paletteAdaptive;
    adaptiveRadio = MakeChoice(id + "-adaptive", Tr("Adaptive toolbar - the tool last picked from the bar"), adaptive);
    staticRadio = MakeChoice(id + "-static", Tr("Static toolbar - always the group's main tool"), !adaptive);
    paletteGroup.AddRadioButton(adaptiveRadio);
    paletteGroup.AddRadioButton(staticRadio);
    body->AddChild(adaptiveRadio);
    body->AddChild(staticRadio);
    paletteGroup.onSelectionChanged = [this](std::shared_ptr<UltraCanvasRadio> selected) {
        if (syncing || !selected || !settings) return;
        settings->paletteAdaptive = (selected == adaptiveRadio);
        Changed();
    };
    page->AddChild(body);

    auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);

    auto notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
    notes->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    StyleNotes(notes);
    notes->SetPadding(10, 12, 10, 12);
    notes->AddChild(MakeText(id + "-note1",
            Tr("A small triangle in the corner of a button marks a group. A click on the button "
               "picks the tool it shows; a click in the bar picks that tool. A tool's shortcut "
               "key picks it as well."),
            kTextWidth - 10, kNoteFontSize, NoteTextColor));
    notes->AddChild(MakeText(id + "-note2",
            Tr("With the static toolbar the button stays highlighted while any tool of its group "
               "is in use, and the bar marks which one."),
            kTextWidth - 10, kNoteFontSize, NoteTextColor));
    page->AddChild(notes);

    UpdatePaletteControls();
    return page;
}

// Display > Tab style: the designs the tabs of the open images can have, each
// shown by a strip drawn in it. The gallery is larger than a small window's
// page, so it is what scrolls there, under the title and the caption.
std::shared_ptr<UltraCanvasContainer> UltraPaintSettingsDialog::BuildTabStylePage() {
    const std::string id = "ups-page-tabs";
    auto page = std::make_shared<UltraCanvasContainer>(id);
    page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto title = MakeLabel(id + "-title", Tr("Tab style"), kTitleFontSize);
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText(id + "-caption",
            Tr("How the tabs of the open images look. In each example the middle tab is the open one, "
               "and the dot marks unsaved changes:"));
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto view = std::make_shared<UltraCanvasContainer>(id + "-view");
    ContainerStyle scrolling = view->GetContainerStyle();
    scrolling.autoShowScrollbars = true;
    view->SetContainerStyle(scrolling);
    view->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    view->SetMargin(8, 0, 0, 0);
    TabDesignPickerOptions options;
    options.width = kTextWidth;
    options.titles = { "cat.png", "logo.png", "map.png" };   // what the strip shows: file names
    options.showUnsavedDot = true;
    tabDesigns = CreateTabDesignPicker(id + "-designs", settings ? settings->tabDesign : UltraPaintSettings::kDefaultTabDesign,
                                       [this](TabDesign design) {
        if (!settings) return;
        settings->tabDesign = design;
        Changed();
    }, options);
    view->AddChild(tabDesigns);
    page->AddChild(view);
    return page;
}

void UltraPaintSettingsDialog::UpdateTabStyleControls() {
    if (settings && tabDesigns) SetPickedTabDesign(*tabDesigns, settings->tabDesign);
}

// Display > Theme: the look of UltraPaint alone. System follows the desktop;
// Light and Dark hold for this application whatever the desktop shows. The
// page keeps this window's own colours, like its two neighbours.
std::shared_ptr<UltraCanvasContainer> UltraPaintSettingsDialog::BuildThemePage() {
    const std::string id = "ups-page-theme";
    auto page = std::make_shared<UltraCanvasContainer>(id);
    page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto title = MakeLabel(id + "-title", AppLookCaption(), kTitleFontSize);
    title->SetFontWeight(FontWeight::Bold);
    page->AddChild(title);
    auto caption = MakeText(id + "-caption", AppLookIntro());
    caption->SetMargin(6, 0, 0, 0);
    page->AddChild(caption);

    auto body = std::make_shared<UltraCanvasContainer>(id + "-body");
    body->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    body->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    body->SetMargin(14, 0, 0, 0);
    const std::string look = CurrentAppLook();
    const std::vector<std::string>& names = AppLookNames();
    for (size_t i = 0; i < 3 && i < names.size(); ++i) {
        themeRadios[i] = MakeChoice(id + "-" + names[i], AppLookLabel(names[i]), names[i] == look);
        themeGroup.AddRadioButton(themeRadios[i]);
        body->AddChild(themeRadios[i]);
    }
    themeGroup.onSelectionChanged = [this](std::shared_ptr<UltraCanvasRadio> selected) {
        if (syncing || !selected) return;
        const std::vector<std::string>& lookNames = AppLookNames();
        for (size_t i = 0; i < 3 && i < lookNames.size(); ++i)
            if (selected == themeRadios[i]) ChooseAppLook(lookNames[i], this);
    };
    page->AddChild(body);

    auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    page->AddChild(spacer);

    auto notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
    notes->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    StyleNotes(notes);
    notes->SetPadding(10, 12, 10, 12);
    notes->AddChild(MakeText(id + "-note1", AppLookNote(), kTextWidth - 10, kNoteFontSize, NoteTextColor));
    page->AddChild(notes);
    return page;
}

void UltraPaintSettingsDialog::UpdateThemeControls() {
    const std::string look = CurrentAppLook();
    const std::vector<std::string>& names = AppLookNames();
    syncing = true;
    for (size_t i = 0; i < 3 && i < names.size(); ++i)
        if (themeRadios[i] && names[i] == look) themeGroup.SelectButton(themeRadios[i]);
    syncing = false;
}

void UltraPaintSettingsDialog::ShowPage(const std::string& pageId) {
    currentPage = pageId;
    for (auto& [id, page] : pages) page->SetVisible(id == pageId);
}

void UltraPaintSettingsDialog::UpdatePaletteControls() {
    if (!settings) return;
    syncing = true;
    if (adaptiveRadio && staticRadio) paletteGroup.SelectButton(settings->paletteAdaptive ? adaptiveRadio : staticRadio);
    syncing = false;
}

void UltraPaintSettingsDialog::UpdateMagnifierControls() {
    if (!settings) return;
    syncing = true;
    if (magnifierBox) magnifierBox->SetChecked(settings->magnifierEnabled);
    for (size_t i = 0; i < factorRadios.size(); ++i)
        if (factorRadios[i] && settings->magnifierFactor == UltraPaintSettings::kMinMagnifierFactor + static_cast<int>(i))
            factorGroup.SelectButton(factorRadios[i]);
    if (sizeSlider) sizeSlider->SetValue(static_cast<float>(settings->magnifierSize));
    if (sizeValue) { sizeValue->SetText(std::to_string(settings->magnifierSize) + " px"); sizeValue->RequestRedraw(); }
    syncing = false;
}

void UltraPaintSettingsDialog::Changed() {
    if (onChanged) onChanged();
    if (settings) settings->Save();
}

} // namespace UltraCanvas
