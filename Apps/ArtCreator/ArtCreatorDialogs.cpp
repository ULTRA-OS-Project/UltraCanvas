// Apps/ArtCreator/ArtCreatorDialogs.cpp
// New Drawing / Document Setup windows.
// Version: 1.3.1 - the corners are the theme's
// Version: 1.3.0 - Portrait / Landscape are a page drawing above the name; the switches follow the look
// Version: 1.2.0 - the Text window is gone: text is typed on the page
// Version: 1.1.1 - the Text dialog opens with its text field focused
// Version: 1.1.0 - cards on the section page, segmented unit and orientation, the matching
//                 preset on open, Bold / Italic side by side and a preview of the text
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "ArtCreatorDialogs.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "ArtCreatorPictureEffects.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

namespace ArtCreatorDialogParts {

namespace {
    constexpr float kFieldW = 230.0f;    // every field of a form, so their right edges line up
    constexpr float kFieldH = 26.0f;
    constexpr float kPicturedFieldH = 44.0f;   // a switch whose choices are a drawing above a name
}

void StyleDialog(UltraCanvasWindow& win, WindowConfig& config) {
    config.backgroundColor = GroupBoxVisualStyle::SectionPageColor();
    win.SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());
    win.SetPadding(10);
    win.layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
}

std::shared_ptr<UltraCanvasGroupBox> FormCard(const std::string& id, const std::string& title,
                                              std::shared_ptr<UltraCanvasContainer>& grid) {
    auto card = CreateGroupBox(id, 0, 0, 0, 0, title);
    card->SetFrameStyle(GroupBoxFrameStyle::Header);
    GroupBoxVisualStyle style = GroupBoxVisualStyle::SectionCard();
    style.contentPadding = 12.0f;
    card->SetVisualStyle(style);
    card->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    card->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    grid = FormGrid(id + "-form");
    card->AddChild(grid);
    return card;
}

std::shared_ptr<UltraCanvasContainer> FormGrid(const std::string& id) {
    return CreateFormGrid(id, 8.0f, 12.0f);
}

std::shared_ptr<UltraCanvasLabel> FormRow(const std::shared_ptr<UltraCanvasContainer>& grid,
                                          const std::string& id, const std::string& label,
                                          std::shared_ptr<UltraCanvasUIElement> widget) {
    widget->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    return AddFormRow(grid, id, label, widget);
}

void FormWideRow(const std::shared_ptr<UltraCanvasContainer>& grid, std::shared_ptr<UltraCanvasUIElement> element) {
    AddFormWideRow(grid, element);
}

void SizeButtonToText(const std::shared_ptr<UltraCanvasButton>& button) {
    if (!button) return;
    button->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(88.0f);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

std::shared_ptr<UltraCanvasContainer> ButtonRow(const std::string& id, UltraCanvasWindow* win,
                                                const std::function<void()>& onOk, const std::string& okLabel) {
    // At the foot of the window, whatever room the cards leave.
    auto row = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 30);
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center)
                .SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto cancel = std::make_shared<UltraCanvasButton>(id + "-cancel", 0, 0, 84, 28, Tr("Cancel"));
    cancel->onClick = [win]() { win->Close(); };
    SizeButtonToText(cancel);
    row->AddChild(cancel);
    auto ok = std::make_shared<UltraCanvasButton>(id + "-ok", 0, 0, 84, 28, okLabel);
    ok->onClick = [win, onOk]() { if (onOk) onOk(); win->Close(); };
    ok->SetStyle(ButtonStyles::PrimaryStyle());
    SizeButtonToText(ok);
    row->AddChild(ok);
    return row;
}

} // namespace ArtCreatorDialogParts

using namespace ArtCreatorDialogParts;

// ===========================================================================
// PAGE
// ===========================================================================

namespace {
    // Presets in millimetres or pixels (unit index per ArtCreatorPageResult).
    struct PagePreset { std::string name; double w, h; int unit; };
    // Built when asked for, so the names are in the language in force.
    std::vector<PagePreset> Presets() {
        return {
            { Tr("Custom"), 0, 0, 0 },
            { Tr("A4 (210 x 297 mm)"), 210, 297, 0 },
            { Tr("A3 (297 x 420 mm)"), 297, 420, 0 },
            { Tr("A5 (148 x 210 mm)"), 148, 210, 0 },
            { Tr("US Letter (8.5 x 11 in)"), 8.5, 11, 2 },
            { Tr("US Legal (8.5 x 14 in)"), 8.5, 14, 2 },
            { Tr("Square 200 mm"), 200, 200, 0 },
            { Tr("Business card (85 x 55 mm)"), 85, 55, 0 },
            { Tr("Full HD (1920 x 1080 px)"), 1920, 1080, 4 },
            { Tr("4K (3840 x 2160 px)"), 3840, 2160, 4 },
            { Tr("Instagram (1080 x 1080 px)"), 1080, 1080, 4 },
            { Tr("Icon (512 x 512 px)"), 512, 512, 4 },
        };
    }
    const char* kUnitNames[] = { "mm", "cm", "in", "pt", "px" };

    // The preset a page is, in either orientation; 0 (Custom) for none.
    int MatchingPreset(const ArtCreatorPageResult& page) {
        const auto same = [](double a, double b) { return std::fabs(a - b) < 0.005; };
        const std::vector<PagePreset> presets = Presets();
        for (int i = 1; i < static_cast<int>(presets.size()); ++i) {
            const PagePreset& p = presets[i];
            if (p.unit != page.unit) continue;
            if ((same(p.w, page.width) && same(p.h, page.height)) || (same(p.h, page.width) && same(p.w, page.height))) return i;
        }
        return 0;
    }

    // The 16 px drawing of a choice: media/icons/artcreator/16/opt-<name>.svg.
    std::string ChoiceIcon(const std::string& name) {
        return NormalizePath(GetResourcesDir() + "media/icons/artcreator/16/opt-" + name + ".svg");
    }

    // A segmented switch as wide as the form's fields, its segments equal.
    // With `icons`, each choice is its drawing above its name, and the
    // switch as tall as both.
    std::shared_ptr<UltraCanvasSegmentedControl> Switch(const std::string& id, const std::vector<std::string>& items, int selected,
                                                        const std::vector<std::string>& icons = {}) {
        const bool pictured = !icons.empty();
        auto sw = CreateSegmentedControl(id, 0, 0, ArtCreatorDialogParts::kFieldW,
                                         pictured ? ArtCreatorDialogParts::kPicturedFieldH : ArtCreatorDialogParts::kFieldH);
        SegmentedControlStyle st = sw->GetStyle();
        st.cornerRadius = ThemeRadius::Control;
        st.paddingHorizontal = 6;
        st.paddingVertical = 4;
        if (pictured) {
            st.iconAbove = true;
            st.iconAsMask = true;   // line drawings, in the segment's text colour
            st.iconSpacing = 1;
        }
        sw->SetStyle(st);
        // The style above is the shape; the colours stay the look's, and
        // follow it when it changes while the window is open.
        if (UltraCanvasUIElement::FollowThemeByDefault()) sw->SetFollowTheme(true);
        sw->SetWidthMode(SegmentWidthMode::Equal);
        for (size_t i = 0; i < items.size(); ++i) {
            if (i < icons.size() && !icons[i].empty()) sw->AddSegment(items[i], icons[i]);
            else sw->AddSegment(items[i]);
        }
        sw->SetSelectedIndex(selected);
        return sw;
    }
}

double ArtCreatorPageResult::PointsPerUnit() const {
    switch (unit) {
        case 0: return 72.0 / 25.4;
        case 1: return 72.0 / 2.54;
        case 2: return 72.0;
        case 3: return 1.0;
        case 4: return 0.75;
        default: return 1.0;
    }
}

const char* ArtCreatorPageResult::UnitSymbol(int unit) {
    return (unit >= 0 && unit < 5) ? kUnitNames[unit] : "pt";
}

ArtCreatorPageDialog::ArtCreatorPageDialog(const ArtCreatorPageResult& initial, bool setup) : UltraCanvasWindow() {
    config_.title = setup ? Tr("Document Setup") : Tr("New Drawing");
    config_.width = 400; config_.height = 280;
    config_.minWidth = 380; config_.minHeight = 280;
    config_.resizable = true;
    config_.deleteOnClose = true;
    StyleDialog(*this, config_);

    std::shared_ptr<UltraCanvasContainer> form;
    AddChild(FormCard("acp-card", Tr("Page"), form));

    presetDrop = CreateDropdown("acp-preset", 0, 0, kFieldW, kFieldH);
    for (const auto& p : Presets()) presetDrop->AddItem(p.name);
    presetDrop->SetSelectedIndex(MatchingPreset(initial), false);
    FormRow(form, "acp-preset-row", Tr("Preset:"), presetDrop);

    // Width x height on one line, each field half the column.
    auto sizeRow = std::make_shared<UltraCanvasContainer>("acp-size", 0, 0, kFieldW, kFieldH);
    sizeRow->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    const float spinW = (kFieldW - 22.0f) / 2.0f;
    widthSpin = CreateDecimalSpinner("acp-w", 0, 0, spinW, kFieldH, 1.0, 100000.0, initial.width, 1.0, 2);
    widthSpin->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    sizeRow->AddChild(widthSpin);
    auto times = CreateLabel("acp-x", 0, 0, 10, kFieldH, "x");
    times->SetAlignment(TextAlignment::Center);
    times->SetTextColor(UltraCanvasTheme::Current().ForThisLook(Colors::SectionCardCaption));
    times->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    sizeRow->AddChild(times);
    heightSpin = CreateDecimalSpinner("acp-h", 0, 0, spinW, kFieldH, 1.0, 100000.0, initial.height, 1.0, 2);
    heightSpin->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    sizeRow->AddChild(heightSpin);
    FormRow(form, "acp-size-row", Tr("Size:"), sizeRow);

    unitSwitch = Switch("acp-unit", { kUnitNames[0], kUnitNames[1], kUnitNames[2], kUnitNames[3], kUnitNames[4] },
                        std::clamp(initial.unit, 0, 4));
    FormRow(form, "acp-unit-row", Tr("Unit:"), unitSwitch);

    orientationSwitch = Switch("acp-orient", { Tr("Portrait"), Tr("Landscape") }, initial.landscape ? 1 : 0,
                               { ChoiceIcon("page-portrait"), ChoiceIcon("page-landscape") });
    FormRow(form, "acp-orient-row", Tr("Orientation:"), orientationSwitch);

    presetDrop->onSelectionChanged = [this](int i, const DropdownItem&) { ApplyPreset(i); };
    orientationSwitch->onSegmentSelected = [this](int) { SyncOrientation(); };
    unitSwitch->onSegmentSelected = [this](int i) {
        // Convert the numbers to the new unit so the page keeps its size.
        if (syncing) return;
        syncing = true;
        ArtCreatorPageResult from; from.unit = lastUnit; from.width = widthSpin->GetValue(); from.height = heightSpin->GetValue();
        ArtCreatorPageResult to; to.unit = i;
        widthSpin->SetValue(from.WidthPoints() / to.PointsPerUnit());
        heightSpin->SetValue(from.HeightPoints() / to.PointsPerUnit());
        lastUnit = i;
        syncing = false;
    };
    lastUnit = std::clamp(initial.unit, 0, 4);

    AddStretchSpacer();
    AddChild(ButtonRow("acp-buttons", this, [this]() {
        ArtCreatorPageResult r;
        r.width = widthSpin->GetValue();
        r.height = heightSpin->GetValue();
        r.unit = unitSwitch->GetSelectedIndex();
        r.landscape = orientationSwitch->GetSelectedIndex() == 1;
        if (onAccept) onAccept(r);
    }, setup ? Tr("Apply") : Tr("Create")));
}

void ArtCreatorPageDialog::ApplyPreset(int index) {
    const std::vector<PagePreset> presets = Presets();
    if (index <= 0 || index >= static_cast<int>(presets.size())) return;
    syncing = true;
    const PagePreset& p = presets[index];
    unitSwitch->SetSelectedIndex(p.unit);
    lastUnit = p.unit;
    const bool landscape = orientationSwitch->GetSelectedIndex() == 1;
    widthSpin->SetValue(landscape ? std::max(p.w, p.h) : std::min(p.w, p.h));
    heightSpin->SetValue(landscape ? std::min(p.w, p.h) : std::max(p.w, p.h));
    if (p.w == p.h) { widthSpin->SetValue(p.w); heightSpin->SetValue(p.h); }
    syncing = false;
}

void ArtCreatorPageDialog::SyncOrientation() {
    if (syncing) return;
    syncing = true;
    const double w = widthSpin->GetValue(), h = heightSpin->GetValue();
    const bool landscape = orientationSwitch->GetSelectedIndex() == 1;
    if ((landscape && h > w) || (!landscape && w > h)) { widthSpin->SetValue(h); heightSpin->SetValue(w); }
    syncing = false;
}

// ===========================================================================
// PICTURE EFFECTS
// ===========================================================================

ArtCreatorPictureEffectsDialog::ArtCreatorPictureEffectsDialog() : UltraCanvasWindow() {
    config_.title = Tr("Picture Effects");
    config_.width = 400; config_.height = 210;
    config_.minWidth = 380; config_.minHeight = 210;
    config_.resizable = true;
    config_.deleteOnClose = true;
    StyleDialog(*this, config_);

    std::shared_ptr<UltraCanvasContainer> form;
    AddChild(FormCard("ape-card", Tr("Effect"), form));

    effectDrop = CreateDropdown("ape-effect", 0, 0, ArtCreatorDialogParts::kFieldW, ArtCreatorDialogParts::kFieldH);
    for (int i = 0; i < static_cast<int>(ArtPictureEffect::Count); ++i)
        effectDrop->AddItem(ArtPictureEffectName(static_cast<ArtPictureEffect>(i)));
    effectDrop->SetSelectedIndex(0, false);
    FormRow(form, "ape-effect-row", Tr("Effect:"), effectDrop);

    auto amountRow = std::make_shared<UltraCanvasContainer>("ape-amount", 0, 0, ArtCreatorDialogParts::kFieldW, ArtCreatorDialogParts::kFieldH);
    amountRow->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    amountSlider = CreateHorizontalSlider("ape-amount-slider", 0, 0, ArtCreatorDialogParts::kFieldW - 46, ArtCreatorDialogParts::kFieldH, -100, 100);
    amountSlider->SetStep(1);
    amountSlider->SetValueDisplay(SliderValueDisplay::NoDisplay);
    amountSlider->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    amountRow->AddChild(amountSlider);
    amountValue = CreateLabel("ape-amount-value", 0, 0, 40, ArtCreatorDialogParts::kFieldH, "0");
    amountValue->SetAlignment(TextAlignment::Right);
    amountValue->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    amountRow->AddChild(amountValue);
    FormRow(form, "ape-amount-row", Tr("Amount:"), amountRow);
    ShowAmountFor(0);

    effectDrop->onSelectionChanged = [this](int i, const DropdownItem&) { ShowAmountFor(i); Changed(); };
    amountSlider->onValueChanging = [this](float v) { amountValue->SetText(std::to_string(static_cast<int>(std::lround(v)))); };
    amountSlider->onValueChanged = [this](float) { Changed(); };

    AddStretchSpacer();
    AddChild(ButtonRow("ape-buttons", this, [this]() {
        accepted = true;
        if (onAccept) onAccept();
    }, Tr("Apply")));
    onWindowClosed = [this]() { if (!accepted && onCancel) onCancel(); };
}

void ArtCreatorPictureEffectsDialog::ShowAmountFor(int effect) {
    const auto e = static_cast<ArtPictureEffect>(effect);
    const bool signedAmount = e == ArtPictureEffect::Brightness || e == ArtPictureEffect::Contrast ||
                              e == ArtPictureEffect::Saturation;
    amountSlider->SetRange(signedAmount ? -100.0f : 0.0f, 100.0f);
    amountSlider->SetValue(static_cast<float>(ArtPictureEffectDefaultAmount(e)));
    amountSlider->SetDisabled(!ArtPictureEffectHasAmount(e));
    amountValue->SetText(ArtPictureEffectHasAmount(e) ? std::to_string(ArtPictureEffectDefaultAmount(e)) : "-");
}

void ArtCreatorPictureEffectsDialog::Changed() {
    if (onPreview) onPreview(effectDrop->GetSelectedIndex(), static_cast<int>(std::lround(amountSlider->GetValue())));
}

} // namespace UltraCanvas
