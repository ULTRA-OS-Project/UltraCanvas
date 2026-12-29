// dialogs/UltraCanvasCurvesDialog.cpp
// Implementation of the Curves dialog. See UltraCanvasCurvesDialog.h.
// Version: 1.2.0 - its texts go through Tr; captions and buttons as wide as their text, and
//                  OK / Cancel onto a line of their own where the buttons do not fit on one
// Version: 1.1.0 - SetHistograms
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasCurvesDialog.h"
#include "CSSLayout/CSSLayout.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <string>

namespace UltraCanvas {

namespace {
    constexpr float kSpacing = 10.0f;
    constexpr float kRowHeight = 28.0f;

    // As wide as its own text, never narrower than the width it was laid out
    // at: a translated caption ("Kanal zurücksetzen") must not be clipped.
    void FitToText(const std::shared_ptr<UltraCanvasUIElement>& element, float minWidth) {
        if (!element) return;
        element->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits = element->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(minWidth);
        element->boxConstraints = limits;
    }

    ToneCurveChannel ChannelFromIndex(int index) {
        switch (index) {
            case 1:  return ToneCurveChannel::Red;
            case 2:  return ToneCurveChannel::Green;
            case 3:  return ToneCurveChannel::Blue;
            default: return ToneCurveChannel::RGB;
        }
    }
}

UltraCanvasCurvesDialog::UltraCanvasCurvesDialog()
    : UltraCanvasWindow() {
    config_.width = 480;
    config_.height = 560;
    config_.minWidth = 400;
    config_.minHeight = 440;
    config_.deleteOnClose = true;
    config_.title = Tr("Curves");

    SetPadding(12);
    BuildLayout();

    // Closing through the window frame counts as cancelling the edit.
    onWindowClosed = [this]() {
        if (!accepted && onCancel) onCancel();
    };
    ApplyThemeIfFollowing();
}

void UltraCanvasCurvesDialog::ApplyTheme(const UltraCanvasTheme& theme) {
    UltraCanvasWindow::ApplyTheme(theme);
    config_.backgroundColor = theme.roles.ground;   // what Create() paints
    SetBackgroundColor(theme.roles.ground);
}

UltraCanvasCurvesDialog::UltraCanvasCurvesDialog(const ToneCurveSet& initial)
    : UltraCanvasCurvesDialog() {
    SetCurves(initial);
}

void UltraCanvasCurvesDialog::SetCurves(const ToneCurveSet& set) {
    if (editor) editor->SetCurves(set);
    UpdateReadout();
}

const ToneCurveSet& UltraCanvasCurvesDialog::GetCurves() const {
    static ToneCurveSet empty;
    return editor ? editor->GetCurves() : empty;
}

void UltraCanvasCurvesDialog::SetHistogram(ToneCurveChannel channel,
                                           const std::vector<uint32_t>& bins) {
    if (editor) editor->SetHistogram(channel, bins);
}

void UltraCanvasCurvesDialog::SetHistograms(const ImageHistogram& histogram) {
    if (editor) editor->SetHistograms(histogram);
}

void UltraCanvasCurvesDialog::BuildLayout() {
    layout.SetFlexColumn().SetFlexGap(static_cast<int>(kSpacing))
          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // ----- CHANNEL SELECTOR + PREVIEW TOGGLE -----
    headerRow = std::make_shared<UltraCanvasContainer>("CurvesHeader", 0, 0, 0, kRowHeight);
    headerRow->layout.SetFlexRow().SetFlexGap(static_cast<int>(kSpacing))
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    headerRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    channelLabel = std::make_shared<UltraCanvasLabel>("CurvesChannelLabel", 0, 0, 80, kRowHeight, Tr("Channel:"));
    channelLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(channelLabel, 80.0f);
    headerRow->AddChild(channelLabel);

    channelDropdown = std::make_shared<UltraCanvasDropdown>("CurvesChannel", 0, 0, 130, kRowHeight);
    channelDropdown->AddItem("RGB");
    channelDropdown->AddItem(Tr("Red"));
    channelDropdown->AddItem(Tr("Green"));
    channelDropdown->AddItem(Tr("Blue"));
    channelDropdown->SetSelectedIndex(0, false);
    channelDropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (editor) editor->SetActiveChannel(ChannelFromIndex(index));
        UpdateReadout();
    };
    channelDropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    headerRow->AddChild(channelDropdown);

    previewCheckbox = std::make_shared<UltraCanvasCheckbox>("CurvesPreview", 0, 0, 100, kRowHeight, Tr("Preview"));
    previewCheckbox->SetChecked(true);
    previewCheckbox->onStateChanged = [this](CheckedState, CheckedState newState) {
        previewEnabled = (newState == CheckedState::Checked);
        // Turning the preview back on re-sends the current curves; turning it
        // off sends the identity so the host shows the untouched image again.
        if (onCurvesChanged) {
            if (previewEnabled && editor) onCurvesChanged(editor->GetCurves());
            else onCurvesChanged(ToneCurveSet());
        }
    };
    previewCheckbox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(previewCheckbox, 100.0f);
    headerRow->AddChild(previewCheckbox);
    AddChild(headerRow);

    // ----- THE CURVE GRID -----
    editor = std::make_shared<UltraCanvasCurveEditor>("CurvesEditor", 0, 0, 0, 0);
    editor->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    editor->onCurveChanged = [this](const ToneCurveSet&) {
        UpdateReadout();
        EmitPreview();
    };
    editor->onSelectionChanged = [this](int) { UpdateReadout(); };
    AddChild(editor);

    // ----- SELECTED POINT READOUT -----
    readoutRow = std::make_shared<UltraCanvasContainer>("CurvesReadout", 0, 0, 0, 22);
    readoutRow->layout.SetFlexRow().SetFlexGap(static_cast<int>(kSpacing))
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    readoutRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    readoutLabel = std::make_shared<UltraCanvasLabel>("CurvesReadoutLabel", 0, 0, 0, 22, "");
    readoutLabel->SetFontSize(11);
    readoutLabel->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    readoutRow->AddChild(readoutLabel);
    AddChild(readoutRow);

    // ----- BUTTONS -----
    // Two groups - the resets on the left, OK / Cancel on the right - in a
    // row that wraps: where the translated labels need more than the window's
    // width ("Kanal zurücksetzen", "Abbrechen"), OK / Cancel go onto a line of
    // their own, still at the right edge, instead of off it.
    buttonRow = std::make_shared<UltraCanvasContainer>("CurvesButtons", 0, 0, 0, 34);
    buttonRow->size.height = CSSLayout::Dimension::Auto();
    buttonRow->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                     .SetFlexGap(kSpacing)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto makeGroup = [](const char* id) {
        auto group = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 30);
        group->size.width = CSSLayout::Dimension::Auto();
        group->layout.SetFlexRow().SetFlexGap(kSpacing)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        group->layoutItem.SetFlexShrink(0);
        return group;
    };
    auto resetGroup = makeGroup("CurvesResetButtons");
    auto answerGroup = makeGroup("CurvesAnswerButtons");
    // The rest of the line, its buttons at the right end of it.
    answerGroup->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd);
    answerGroup->layoutItem.SetFlexGrow(1);

    resetChannelButton = std::make_shared<UltraCanvasButton>("CurvesResetChannel", 0, 0, 124, 30, Tr("Reset channel"));
    resetChannelButton->onClick = [this]() {
        if (editor) editor->ResetActiveChannel();
        UpdateReadout();
    };
    resetChannelButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(resetChannelButton, 124.0f);
    resetGroup->AddChild(resetChannelButton);

    resetAllButton = std::make_shared<UltraCanvasButton>("CurvesResetAll", 0, 0, 96, 30, Tr("Reset all"));
    resetAllButton->onClick = [this]() {
        if (editor) editor->ResetAllChannels();
        UpdateReadout();
    };
    resetAllButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(resetAllButton, 96.0f);
    resetGroup->AddChild(resetAllButton);
    buttonRow->AddChild(resetGroup);

    okButton = std::make_shared<UltraCanvasButton>("CurvesOK", 0, 0, 80, 30, Tr("OK"));
    okButton->onClick = [this]() {
        accepted = true;
        if (onAccept && editor) onAccept(editor->GetCurves());
        PerformClose();
    };
    okButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(okButton, 80.0f);
    answerGroup->AddChild(okButton);

    cancelButton = std::make_shared<UltraCanvasButton>("CurvesCancel", 0, 0, 80, 30, Tr("Cancel"));
    cancelButton->onClick = [this]() {
        accepted = true;              // the close handler must not cancel twice
        if (onCancel) onCancel();
        PerformClose();
    };
    cancelButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    FitToText(cancelButton, 80.0f);
    answerGroup->AddChild(cancelButton);
    buttonRow->AddChild(answerGroup);
    AddChild(buttonRow);

    UpdateReadout();
}

void UltraCanvasCurvesDialog::UpdateReadout() {
    if (!readoutLabel || !editor) return;
    int in = -1, out = -1;
    editor->GetSelectedPointValues(in, out);
    if (in < 0) {
        readoutLabel->SetText(Tr("Click to add a point \xE2\x80\x94 right-click removes one"));
    } else {
        readoutLabel->SetText(TrF("Input {0}, output {1}", in, out));
    }
}

void UltraCanvasCurvesDialog::EmitPreview() {
    if (!previewEnabled || !onCurvesChanged || !editor) return;
    onCurvesChanged(editor->GetCurves());
}

} // namespace UltraCanvas
