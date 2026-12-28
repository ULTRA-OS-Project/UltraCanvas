// core/UltraCanvasTextFormatBar.cpp
// The text formatting bar: see include/UltraCanvasTextFormatBar.h.
// Version: 1.2.1 - the line-spacing and letter-spacing icons show under a dark theme: a mask in the
//                  muted ink there (a tint cannot lighten dark line art)
// Version: 1.2.0 - the Font list is an UltraCanvasFontPicker: the document's fonts, the recent
//                  ones, every family with its format icon, the styles list; a style chosen
//                  is the family (its face's own name) with Bold and Italic; AddTextFormatFonts
// Version: 1.1.0 - letter spacing to and from the selected words (TextFormatCharDelta,
//                  TextFormatAtCaret); HasKeyboardFocus; the Font list made again when the
//                  fonts change (GetFontSetGeneration)
// Version: 1.0.0
// Last Modified: 2026-11-27
// Author: UltraCanvas Framework

#include "UltraCanvasTextFormatBar.h"

#include "UltraCanvasApplication.h"     // GetFontSetGeneration, PostToUIThread
#include "UltraCanvasButton.h"
#include "UltraCanvasConfig.h"          // GetResourcesDir
#include "UltraCanvasFontPicker.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasUtils.h"           // NormalizePath
#include "UltraCanvasWindow.h"          // GetFocusedElement
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

namespace UltraCanvas {

namespace {
    constexpr float kField = 26.0f;      // the fields' height
    constexpr float kButton = 30.0f;     // the toggles' side

    std::string IconPath(const std::string& file) {
        return NormalizePath(GetResourcesDir() + "media/icons/textformat/" + file);
    }

    std::string Lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    bool HasFamily(const std::vector<std::string>& list, const std::string& family) {
        const std::string key = Lower(family);
        return std::any_of(list.begin(), list.end(), [&key](const std::string& f) { return Lower(f) == key; });
    }

    // The names a text names that the text engine resolves itself: first in
    // the list, as the dropdown before the picker had them.
    constexpr const char* kGenericFamilies[] = { "Sans", "Serif", "Monospace" };
}

void AddTextFormatFonts(std::vector<std::string>& families, const std::string& base, const UCRichDocument* words) {
    auto add = [&families](const std::string& family) {
        if (!family.empty() && !HasFamily(families, family)) families.push_back(family);
    };
    add(base);
    if (!words) return;
    for (const auto& block : words->blocks)
        for (const auto& run : block.runs) add(run.fontFamily);
}

// ===== EDITOR HELPERS =====

RichCharFormatDelta TextFormatCharDelta(TextFormatAttribute attribute, const TextFormat& f, float pointsPerUnit) {
    RichCharFormatDelta d;
    switch (attribute) {
        case TextFormatAttribute::Font: d.setFontFamily = true; d.fontFamily = f.fontFamily; break;
        case TextFormatAttribute::Size: d.setFontSize = true; d.fontSizePt = std::max(0.1f, f.size) * pointsPerUnit; break;
        case TextFormatAttribute::Bold: d.setBold = true; d.bold = f.bold; break;
        case TextFormatAttribute::Italic: d.setItalic = true; d.italic = f.italic; break;
        case TextFormatAttribute::Underline: d.setUnderline = true; d.underline = f.underline; break;
        case TextFormatAttribute::Strikethrough: d.setStrikethrough = true; d.strikethrough = f.strikethrough; break;
        case TextFormatAttribute::LetterSpacing:
            d.setLetterSpacing = true;
            d.letterSpacingPt = f.letterSpacing * pointsPerUnit;
            break;
        default: break;
    }
    return d;
}

TextFormat TextFormatAtCaret(const RichCharFormatState& state, const TextFormat& base, float pointsPerUnit) {
    using Tri = RichCharFormatState::Tri;
    TextFormat f = base;
    if (!state.fontFamilyMixed && !state.fontFamily.empty()) f.fontFamily = state.fontFamily;
    if (!state.fontSizeMixed && state.fontSizePt > 0.0f && pointsPerUnit > 0.0f) f.size = state.fontSizePt / pointsPerUnit;
    if (state.bold == Tri::On) f.bold = true;
    if (state.italic == Tri::On) f.italic = true;
    if (state.underline != Tri::Mixed) f.underline = state.underline == Tri::On;
    if (state.strikethrough != Tri::Mixed) f.strikethrough = state.strikethrough == Tri::On;
    if (!state.letterSpacingMixed && state.letterSpacingPt && pointsPerUnit > 0.0f)
        f.letterSpacing = *state.letterSpacingPt / pointsPerUnit;
    return f;
}

// ===== THE BAR =====

bool UltraCanvasTextFormatBar::HasKeyboardFocus() const {
    // The open list takes the keys typed while the focus stays with the text.
    if (fontBox && fontBox->IsListOpen()) return true;
    UltraCanvasWindowBase* win = GetWindow();
    UltraCanvasUIElement* focused = win ? win->GetFocusedElement() : nullptr;
    return focused && focused != this && focused->IsDescendantOf(this);
}

UltraCanvasTextFormatBar::UltraCanvasTextFormatBar(const std::string& identifier, float height)
    : UltraCanvasContainer(identifier, 0, 0, 0, height) {
    Build(height);
    ApplyThemeIfFollowing();
}

UltraCanvasTextFormatBar::~UltraCanvasTextFormatBar() {
    if (alive) *alive = false;
}

void UltraCanvasTextFormatBar::Build(float height) {
    fontGeneration = GetFontSetGeneration();   // the list below is made from these fonts
    layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    SetPadding(0, 8);
    (void)height;

    auto rule = [this]() {
        auto line = std::make_shared<UltraCanvasSeparator>(true, 1, 28, Color(190, 190, 198, 255));
        line->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        line->SetMargin(0, 4);
        AddChild(line);
        rules.push_back(line);
    };

    // ----- Font -----
    // The font list: the text's fonts and the recent ones above every
    // installed family, each in itself. Its styles list (a family's Light,
    // Condensed, Black - what B and I cannot reach) sets the family and the
    // B and I below: the bar has no weight of its own to set.
    fontBox = CreateFontPicker(GetIdentifier() + "-font", 0, 0, 210, kField);
    FontPickerStyle fontStyle = fontBox->GetStyle();
    fontStyle.maxVisibleRows = 18;
    fontStyle.rowHeight = 26.0f;
    fontStyle.fontSize = 12.0f;
    fontBox->SetStyle(fontStyle);
    // A toolbar's list: the keyboard stays with the text being typed (the
    // open list still takes the keys typed), so the selected words stay
    // selected for the font chosen.
    fontBox->SetAcceptsFocus(false);
    // The one control that gives up width when the bar is narrower than its
    // controls (a program's narrow column): down to a name's first letters,
    // so every other control stays in reach. The open list is wider.
    fontBox->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    CSSLayout::BoxConstraints fontLimits = fontBox->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    fontLimits.minWidth = CSSLayout::Dimension::Px(90.0f);
    fontBox->boxConstraints = fontLimits;
    fontBox->onFontChosen = [this](const FontPickerChoice& choice) { FontChosen(choice); };
    fontBox->onListOpening = [this]() {
        if (onFontListOpening) onFontListOpening();
        PassDocumentFonts();
    };
    fontBox->onRecentFontsChanged = [this](const std::vector<std::string>& recent) {
        if (onRecentFontsChanged) onRecentFontsChanged(recent);
    };
    fontBox->onListClosed = [this]() { ControlDone(); };
    AddChild(fontBox);
    RefreshFonts();

    // A field: every step applies at once.
    auto field = [this](const std::string& id, float width, double minimum, double maximum, int decimals,
                        double step, const std::string& suffix, const std::string& tooltip) {
        auto s = CreateSpinner(GetIdentifier() + "-" + id, 0, 0, width, kField);
        s->SetDecimals(decimals);
        s->SetSnapToStep(false);
        s->SetRange(minimum, maximum);
        s->SetStep(step);
        s->SetLayout(SpinnerLayout::UpDownRight);
        s->SetButtonThickness(14.0f);
        s->SetSuffix(suffix);
        s->SetTooltip(tooltip);
        s->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        s->onStepsFinished = [this](double) { ControlDone(); };
        AddChild(s);
        return s;
    };
    sizeBox = field("size", 84, 1, 2000, 1, 1, " pt", Tr("Size"));
    sizeBox->onValueChanged = [this](double v) {
        if (showing) return;
        format.size = static_cast<float>(v);
        Changed(TextFormatAttribute::Size);
    };
    rule();

    // ----- Bold, Italic, Underline, Strikethrough -----
    auto toggle = [this](const std::string& id, const std::string& icon, const std::string& tooltip,
                         std::function<void(bool)> set, TextFormatAttribute attribute) {
        auto b = std::make_shared<UltraCanvasButton>(GetIdentifier() + "-" + id, 0, 0, kButton, kButton, "");
        b->SetIcon(IconPath(icon));
        b->SetIconSize(22, 22);
        b->SetUseIconAsMask(true);
        b->SetCanToggled(true);
        b->SetTooltip(tooltip);
        ButtonStyle st = b->GetStyle();
        st.cornerRadius = 6.0f;
        b->SetStyle(st);
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        b->onToggle = [this, set = std::move(set), attribute](bool on) {
            if (showing) return;
            set(on);
            Changed(attribute);
            ControlDone();
        };
        AddChild(b);
        return b;
    };
    boldButton = toggle("bold", "bold.svg", Tr("Bold (Ctrl+B while typing)"),
                        [this](bool on) { format.bold = on; }, TextFormatAttribute::Bold);
    italicButton = toggle("italic", "italic.svg", Tr("Italic (Ctrl+I while typing)"),
                          [this](bool on) { format.italic = on; }, TextFormatAttribute::Italic);
    underlineButton = toggle("underline", "underline.svg", Tr("Underline (Ctrl+U while typing)"),
                             [this](bool on) { format.underline = on; }, TextFormatAttribute::Underline);
    strikeButton = toggle("strike", "strike.svg", Tr("Crossed out (strikethrough)"),
                          [this](bool on) { format.strikethrough = on; }, TextFormatAttribute::Strikethrough);
    rule();

    // ----- Alignment -----
    alignSwitch = CreateSegmentedControl(GetIdentifier() + "-align", 0, 0, 108, kButton);
    SegmentedControlStyle alignStyle = alignSwitch->GetStyle();
    alignStyle.cornerRadius = 6.0f;
    alignStyle.iconAsMask = true;
    alignStyle.iconSize = 20;
    alignSwitch->SetStyle(alignStyle);
    alignSwitch->SetWidthMode(SegmentWidthMode::Equal);
    alignSwitch->AddSegment("", IconPath("align-left.svg"));
    alignSwitch->AddSegment("", IconPath("align-centre.svg"));
    alignSwitch->AddSegment("", IconPath("align-right.svg"));
    alignSwitch->SetSelectedIndex(0);
    alignSwitch->SetTooltip(Tr("Alignment: the lines start at, centre on or end at the text's point"));
    alignSwitch->SetElementSize(Size2Df(108, kButton));
    alignSwitch->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    alignSwitch->onSegmentSelected = [this](int index) {
        if (showing) return;
        format.align = static_cast<TextFormatAlign>(std::clamp(index, 0, 2));
        Changed(TextFormatAttribute::Align);
        ControlDone();
    };
    AddChild(alignSwitch);
    rule();

    // ----- Line spacing and letter spacing -----
    auto icon = [this](const std::string& id, const std::string& file, const std::string& tooltip) {
        auto image = CreateImageFromFile(GetIdentifier() + "-icon-" + id, 0, 0, 16, 16, IconPath(file));
        image->SetTooltip(tooltip);
        image->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        AddChild(image);
        return image;
    };
    lineSpacingIcon = icon("line", "line-spacing.svg", Tr("Line spacing"));
    lineSpacingBox = field("line", 84, 10, 1000, 0, 5, " %",
                           Tr("Line spacing: from one baseline to the next, in % of the size"));
    lineSpacingBox->onValueChanged = [this](double v) {
        if (showing) return;
        format.lineSpacing = static_cast<float>(v);
        Changed(TextFormatAttribute::LineSpacing);
    };
    letterSpacingIcon = icon("letter", "letter-spacing.svg", Tr("Letter spacing"));
    letterSpacingBox = field("letter", 84, -100, 1000, 1, 0.5, " pt",
                             Tr("Letter spacing (tracking): added between every two letters; below 0 sets them closer"));
    letterSpacingBox->onValueChanged = [this](double v) {
        if (showing) return;
        format.letterSpacing = static_cast<float>(v);
        Changed(TextFormatAttribute::LetterSpacing);
    };

    ApplyTheme(UltraCanvasTheme::Current());
    ShowFormat();
}

void UltraCanvasTextFormatBar::RefreshFonts() {
    fontGeneration = GetFontSetGeneration();
    // The generic names first (a text that names one finds it), then the
    // installed families with their styles and formats.
    auto installed = GetInstalledFontCatalogue();
    auto list = std::make_shared<std::vector<InstalledFontFamily>>();
    list->reserve((installed ? installed->size() : 0) + 3);
    for (const char* generic : kGenericFamilies) {
        if (installed && FindInstalledFontFamily(*installed, generic)) continue;
        InstalledFontFamily family;
        family.name = generic;
        InstalledFontStyle regular;
        regular.name = "Regular";
        family.styles.push_back(regular);   // one style: no styles list
        list->push_back(std::move(family));
    }
    if (installed) list->insert(list->end(), installed->begin(), installed->end());
    families.clear();
    families.reserve(list->size());
    for (const auto& family : *list) families.push_back(family.name);
    if (fontBox) {
        fontBox->SetFamilies(list);
        fontBox->SetTooltip(TrF("Font ({0} installed) - type its first letters to find one", families.size()));
    }
    ShowFormat();
}

void UltraCanvasTextFormatBar::SetDocumentFonts(const std::vector<std::string>& list) {
    documentFonts.clear();
    for (const auto& family : list)
        if (!family.empty() && !HasFamily(documentFonts, family)) documentFonts.push_back(family);
    PassDocumentFonts();
}

void UltraCanvasTextFormatBar::PassDocumentFonts() {
    if (!fontBox) return;
    // The text's own family is the document's too - named there when this
    // computer lacks it, as the list before the picker named it at its top.
    std::vector<std::string> shown = documentFonts;
    const std::string family = format.fontFamily.empty() ? std::string("Sans") : format.fontFamily;
    if (!fontBox->IsCurrentInstalled() && !HasFamily(shown, family)) shown.insert(shown.begin(), family);
    fontBox->SetDocumentFonts(shown);
}

void UltraCanvasTextFormatBar::SetRecentFonts(const std::vector<std::string>& list) {
    if (fontBox) fontBox->SetRecentFonts(list);
}

const std::vector<std::string>& UltraCanvasTextFormatBar::GetRecentFonts() const {
    static const std::vector<std::string> none;
    return fontBox ? fontBox->GetRecentFonts() : none;
}

void UltraCanvasTextFormatBar::FontChosen(const FontPickerChoice& choice) {
    if (showing) return;
    std::string family = choice.family.empty() ? std::string("Sans") : choice.family;
    bool bold = format.bold, italic = format.italic;
    if (choice.fromStyles) {
        // The bar has bold and italic, no weight: a style is its face's own
        // family name where the text engine reaches the face by it ("Ubuntu
        // Light", with bold where that name's bold is the face), else the
        // family with bold from the style's weight; italic from its slant.
        if (!choice.faceFamily.empty()) {
            family = choice.faceFamily;
            bold = choice.faceFamilyBold;
        } else {
            bold = choice.weight >= 600;
        }
        italic = choice.slant != FontSlant::Normal;
    }
    const bool boldChanged = bold != format.bold, italicChanged = italic != format.italic;
    format.fontFamily = family;
    format.bold = bold;
    format.italic = italic;
    ShowFormat();
    // One call each. A host shows the text's format again after each
    // (SetFormat), still without the bold or italic the next call brings:
    // each is put back before its own call.
    Changed(TextFormatAttribute::Font);
    if (boldChanged) {
        format.bold = bold;
        Changed(TextFormatAttribute::Bold);
    }
    if (italicChanged) {
        format.bold = bold;
        format.italic = italic;
        Changed(TextFormatAttribute::Italic);
    }
    ShowFormat();
}

void UltraCanvasTextFormatBar::SetFormat(const TextFormat& f) {
    format = f;
    ShowFormat();
}

void UltraCanvasTextFormatBar::ShowFormat() {
    showing = true;
    if (fontBox) fontBox->SetCurrentFont(format.fontFamily.empty() ? std::string("Sans") : format.fontFamily);
    if (sizeBox) sizeBox->SetValue(format.size);
    if (boldButton) boldButton->SetPressed(format.bold);
    if (italicButton) italicButton->SetPressed(format.italic);
    if (underlineButton) underlineButton->SetPressed(format.underline);
    if (strikeButton) strikeButton->SetPressed(format.strikethrough);
    if (alignSwitch) alignSwitch->SetSelectedIndex(static_cast<int>(format.align));
    if (lineSpacingBox) lineSpacingBox->SetValue(format.lineSpacing);
    if (letterSpacingBox) letterSpacingBox->SetValue(format.letterSpacing);
    showing = false;
}

void UltraCanvasTextFormatBar::InvalidateLayout() {
    UltraCanvasContainer::InvalidateLayout();
    // The fonts changed since the list was made: the list again - after the
    // window's pass over its elements, not inside it.
    if (!fontBox || fontRefreshQueued || fontGeneration == GetFontSetGeneration()) return;
    fontRefreshQueued = true;
    std::weak_ptr<bool> token = alive;
    auto refresh = [this, token]() {
        auto still = token.lock();
        if (!still || !*still) return;
        fontRefreshQueued = false;
        RefreshFonts();
    };
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(refresh);
    else refresh();
}

void UltraCanvasTextFormatBar::Changed(TextFormatAttribute attribute) {
    if (onFormatChanged) onFormatChanged(attribute, format);
}

void UltraCanvasTextFormatBar::ControlDone() {
    if (!onControlDone) return;
    std::weak_ptr<bool> token = alive;
    auto done = [this, token]() {
        auto still = token.lock();
        if (still && *still && onControlDone) onControlDone();
    };
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(done);
    else done();
}

std::shared_ptr<UltraCanvasUIElement> UltraCanvasTextFormatBar::ControlOf(TextFormatAttribute attribute) const {
    switch (attribute) {
        case TextFormatAttribute::Font: return fontBox;
        case TextFormatAttribute::Size: return sizeBox;
        case TextFormatAttribute::Bold: return boldButton;
        case TextFormatAttribute::Italic: return italicButton;
        case TextFormatAttribute::Underline: return underlineButton;
        case TextFormatAttribute::Strikethrough: return strikeButton;
        case TextFormatAttribute::Align: return alignSwitch;
        case TextFormatAttribute::LineSpacing: return lineSpacingBox;
        case TextFormatAttribute::LetterSpacing: return letterSpacingBox;
    }
    return nullptr;
}

void UltraCanvasTextFormatBar::SetAttributeVisible(TextFormatAttribute attribute, bool visible) {
    if (auto control = ControlOf(attribute)) control->SetVisible(visible);
    if (attribute == TextFormatAttribute::LineSpacing && lineSpacingIcon) lineSpacingIcon->SetVisible(visible);
    if (attribute == TextFormatAttribute::LetterSpacing && letterSpacingIcon) letterSpacingIcon->SetVisible(visible);
    // A rule only between two groups that both show something.
    const bool styles = IsAttributeVisible(TextFormatAttribute::Bold) || IsAttributeVisible(TextFormatAttribute::Italic) ||
                        IsAttributeVisible(TextFormatAttribute::Underline) || IsAttributeVisible(TextFormatAttribute::Strikethrough);
    const bool align = IsAttributeVisible(TextFormatAttribute::Align);
    const bool spacing = IsAttributeVisible(TextFormatAttribute::LineSpacing) || IsAttributeVisible(TextFormatAttribute::LetterSpacing);
    if (rules.size() == 3) {
        rules[0]->SetVisible(styles);
        rules[1]->SetVisible(align);
        rules[2]->SetVisible(spacing);
    }
    InvalidateLayout();
    RequestRedraw();
}

bool UltraCanvasTextFormatBar::IsAttributeVisible(TextFormatAttribute attribute) const {
    auto control = ControlOf(attribute);
    return control && control->IsVisible();
}

void UltraCanvasTextFormatBar::SetSizeUnit(const std::string& suffix, double minimum, double maximum,
                                           int decimals, double step) {
    if (sizeBox) {
        sizeBox->SetSuffix(suffix);
        sizeBox->SetRange(minimum, maximum);
        sizeBox->SetDecimals(decimals);
        sizeBox->SetStep(step);
    }
    if (!letterUnitOwn && letterSpacingBox) letterSpacingBox->SetSuffix(suffix);
    ShowFormat();
}

void UltraCanvasTextFormatBar::SetLetterSpacingUnit(const std::string& suffix, double minimum, double maximum,
                                                    int decimals, double step) {
    letterUnitOwn = true;
    if (letterSpacingBox) {
        letterSpacingBox->SetSuffix(suffix);
        letterSpacingBox->SetRange(minimum, maximum);
        letterSpacingBox->SetDecimals(decimals);
        letterSpacingBox->SetStep(step);
    }
    ShowFormat();
}

void UltraCanvasTextFormatBar::ApplyTheme(const UltraCanvasTheme& theme) {
    const ThemeRoles& r = theme.roles;
    SetBackgroundColor(r.panel);
    if (fontBox) fontBox->SetStyle(FontPickerStyle::FromTheme(theme, fontBox->GetStyle()));
    for (auto* b : { boldButton.get(), italicButton.get(), underlineButton.get(), strikeButton.get() }) {
        if (!b) continue;
        ButtonStyle st = ButtonStyle::FromTheme(theme, b->GetStyle(), ButtonVariant::Standard);
        st.useIconAsMask = true;
        st.cornerRadius = 6.0f;
        b->SetStyle(st);
    }
    for (auto* s : { sizeBox.get(), lineSpacingBox.get(), letterSpacingBox.get() }) {
        if (!s) continue;
        SpinnerVisualStyle& st = s->GetStyle();
        st.backgroundColor = r.well;
        st.borderColor = r.line;
        st.focusBorderColor = r.focus;
        st.textColor = r.ink;
        st.caretColor = r.accent;
        st.buttonColor = r.raised;
        st.buttonHoverColor = r.hover;
        st.buttonPressedColor = r.pressed;
        st.buttonBorderColor = r.line;
        st.glyphColor = r.inkMuted;
        s->RequestRedraw();
    }
    if (alignSwitch) {
        SegmentedControlStyle st = alignSwitch->GetStyle();
        st.normalColor = r.raised;
        st.hoverColor = r.hover;
        st.selectedColor = r.accent;
        st.normalTextColor = r.ink;
        st.hoverTextColor = r.ink;
        st.selectedTextColor = r.onAccent;
        st.borderColor = r.line;
        st.separatorColor = r.line;
        alignSwitch->SetStyle(st);
    }
    // The two spacing icons are dark line art. A tint multiplies, so it
    // leaves them dark on a dark bar: there they are drawn as a mask in the
    // muted ink. Under a light theme they stay as they were, tinted.
    for (auto* image : { lineSpacingIcon.get(), letterSpacingIcon.get() }) {
        if (!image) continue;
        image->SetTintColor(r.inkMuted);
        image->SetMaskColor(theme.dark ? r.inkMuted : Colors::Transparent);
    }
    for (auto& rule : rules) rule->SetColor(r.line);
    RequestRedraw();
}

} // namespace UltraCanvas
