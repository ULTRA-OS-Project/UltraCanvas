// core/UltraCanvasFileSaveSettingsDialog.cpp
// UltraCanvasFileLoader::ShowSaveSettingsDialog: one format's save settings
// in a modal dialog - a checkbox, a slider or a list per setting, built from
// the format's description, so it needs to know nothing about the format.
// The Save dialog's Settings button opens it. See UltraCanvasFileSaveSettings.h.
// For a picture of known size a bitmap format's dialog starts with a Size row:
// width x height and Keep proportions, for this save only. A drawing has no
// pixel size of its own: its row opens on the size it is drawn at and says it
// is drawn sharp at any.
// The dialog is drawn at the caller's type size when one is given (a
// settings window's), its rows and columns scaled to it, and is as wide as
// its captions and controls need.
// Version: 1.6.0 - a preview beside the controls where the picture is given (FileSavePicture::pixels):
//                  a part of the file as it will be written, enlarged 1 to 5 times, left of it a map
//                  to choose the part, and the file's size; a setting another one switches off is greyed out (Quality while
//                  Lossless is on); a slider's number follows while it is dragged
// Version: 1.5.1 - a slider's value is as tall as its row, not 24 px: at a small type size the last
//                  setting was cut off at the bottom
// Version: 1.5.0 - every text in the reader's language: the settings' captions, help and choices
//                  (kept in English with the formats), the Size row, the tooltips and the title
// Version: 1.4.0 - one type size for everything in it: the theme's body size unless the
//                  caller gives one (the Save dialog gives its own), the size fields and
//                  lists included
// Version: 1.3.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFileSaveSettings.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasExportPreview.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

    namespace {
        // The sizes below are for the dialog's own type size (12); a dialog
        // asked for at another size (a settings window's 10) scales them, so
        // its rows, columns and window fit the text instead of leaving it
        // swimming in room made for larger type.
        constexpr float kBaseFontSize = 12.0f;
        constexpr float kRowHeight = 28.0f;
        constexpr float kRowGap = 10.0f;
        constexpr float kColumnGap = 16.0f;
        // Every control is this wide and starts where the captions end, so
        // the sliders, lists and size fields make one straight column; a
        // slider's value sits right beside it rather than at the far edge.
        constexpr float kControlWidth = 260.0f;
        constexpr float kValueWidth = 36.0f;
        constexpr float kSliderGap = 10.0f;
        constexpr float kSpinnerWidth = 92.0f;
        constexpr float kCellGap = 6.0f;

        // The geometry at one type size.
        struct Metrics {
            float fontSize = kBaseFontSize;
            int rowHeight = 28;
            float rowGap = kRowGap;
            float columnGap = kColumnGap;
            int controlWidth = 260;
            int valueWidth = 36;
            float sliderGap = kSliderGap;
            int sliderWidth = 214;
            int spinnerWidth = 92;
            // The preview beside the form: the map with the zoom list, and
            // right of it the square. They show a picture, not text, so they
            // shrink less than the rows do.
            int previewHeight = 260;
            int previewWidth = 260 + 12 + 160;
            float previewGap = 28.0f;

            explicit Metrics(float size) : fontSize(size) {
                const float k = size / kBaseFontSize;
                auto px = [k](float v) { return static_cast<int>(std::lround(v * k)); };
                rowHeight = std::max(20, px(kRowHeight));
                rowGap = std::round(kRowGap * k);
                columnGap = std::round(kColumnGap * k);
                valueWidth = px(kValueWidth);
                sliderGap = std::round(kSliderGap * k);
                spinnerWidth = std::max(72, px(kSpinnerWidth));
                // The size row (two fields, "x", "px") must fit the column.
                const int sizeRow = 2 * spinnerWidth + px(14) + px(22) + 3 * static_cast<int>(kCellGap);
                controlWidth = std::max(px(kControlWidth), sizeRow);
                sliderWidth = controlWidth - valueWidth - static_cast<int>(sliderGap);
                previewHeight = std::max(240, px(260));
                previewWidth = previewHeight + 12 + std::max(140, px(160));
                previewGap = std::round(28.0f * k);
            }

            // A text's width before the window can measure it: an average
            // advance of 0.6 em per character, which errs a little wide.
            float TextWidth(const std::string& text) const {
                return static_cast<float>(utf8_length(text)) * fontSize * 0.6f;
            }
            // A checkbox: its box, the gap, and its label.
            float CheckboxWidth(const std::string& text) const {
                return fontSize * 1.6f + 6.0f + TextWidth(text);
            }
        };

        // The element id of a setting's control, which a test (or an
        // application driving the dialog) finds it by.
        std::string ControlId(const FileSaveSettingSpec& spec) {
            return "SaveSetting_" + spec.key;
        }

        int ChoiceIndex(const FileSaveSettingSpec& spec, const std::string& value) {
            for (size_t i = 0; i < spec.choices.size(); ++i)
                if (spec.choices[i].value == value) return static_cast<int>(i);
            return 0;
        }

        // The largest side a bitmap is offered at: JPEG's limit, and far
        // beyond any screen.
        constexpr int kMaxSide = 65535;

        // The Size row's state while the dialog is open. `syncing` is set
        // while one side is being made to follow the other, so the follower's
        // own change does not turn round and move the first.
        struct SizeChoice {
            int pictureWidth = 0;
            int pictureHeight = 0;
            int width = 0;
            int height = 0;
            bool keep = true;
            bool syncing = false;

            int Follow(int side, int fromSide, int toSide) const {
                const long long scaled = std::llround(static_cast<double>(side) * toSide / fromSide);
                return static_cast<int>(std::clamp<long long>(scaled, 1, kMaxSide));
            }
            int HeightFor(int w) const { return Follow(w, pictureWidth, pictureHeight); }
            int WidthFor(int h) const { return Follow(h, pictureHeight, pictureWidth); }
        };
    } // namespace

    void UltraCanvasFileLoader::ShowSaveSettingsDialog(const std::string& extensionOrPath,
                                                       UltraCanvasWindowBase* parent,
                                                       std::function<void(DialogResult)> onClosed) {
        FileSaveFormat format;
        if (!FindSaveFormat(extensionOrPath, format) || format.settings.empty()) {
            if (onClosed) onClosed(DialogResult::Cancel);
            return;
        }
        ShowSaveSettingsDialog(extensionOrPath, 0, 0, FileSaveImageSize(), parent,
                [onClosed](DialogResult result, const FileSaveImageSize&) {
                    if (onClosed) onClosed(result);
                });
    }

    void UltraCanvasFileLoader::ShowSaveSettingsDialog(
            const std::string& extensionOrPath, int pictureWidth, int pictureHeight,
            const FileSaveImageSize& size, UltraCanvasWindowBase* parent,
            std::function<void(DialogResult, const FileSaveImageSize&)> onClosed) {
        FileSavePicture picture;
        picture.width = pictureWidth;
        picture.height = pictureHeight;
        ShowSaveSettingsDialog(extensionOrPath, picture, size, parent, std::move(onClosed));
    }

    void UltraCanvasFileLoader::ShowSaveSettingsDialog(
            const std::string& extensionOrPath, const FileSavePicture& picture,
            const FileSaveImageSize& size, UltraCanvasWindowBase* parent,
            std::function<void(DialogResult, const FileSaveImageSize&)> onClosed, float fontSize) {
        const int pictureWidth = picture.width;
        const int pictureHeight = picture.height;
        FileSaveFormat format;
        const bool found = FindSaveFormat(extensionOrPath, format);
        // The size is offered for a picture of known size in a pixel format,
        // even one with no settings of its own (BMP); a drawing's is the size
        // it is drawn at.
        const bool offerSize = found && format.bitmap && picture.HasSize();
        const bool drawing = offerSize && picture.drawing;
        if (!found || (format.settings.empty() && !offerSize)) {
            if (onClosed) onClosed(DialogResult::Cancel, size);
            return;
        }
        // What the controls change. Stored only on OK, so Cancel leaves every
        // application's settings as they were.
        auto values = std::make_shared<FileSaveSettings>(GetSaveSettings(format.Key()));
        auto chosen = std::make_shared<SizeChoice>();
        chosen->pictureWidth = pictureWidth;
        chosen->pictureHeight = pictureHeight;
        chosen->width = size.IsOriginal() ? pictureWidth : std::min(size.width, kMaxSide);
        chosen->height = size.IsOriginal() ? pictureHeight : std::min(size.height, kMaxSide);
        chosen->keep = size.keepProportions;

        DialogConfig config;
        config.title = TrF("{0} settings", format.name);
        // No text above the controls: the title names the format, and what a
        // setting does is its tooltip.
        // Information builds the message column the form goes into (Custom
        // builds nothing); the severity icon is left off.
        config.dialogType = DialogType::Information;
        config.buttons = DialogButtons::OKCancel;
        config.defaultButton = DialogButton::OK;
        config.showIcon = false;
        // The type size: the caller's (a settings window, or the Save dialog
        // it is opened from, at its own, so it reads as part of that window),
        // else the theme's body size - the size the spinners and lists below
        // take from the theme anyway. A fixed 12 here drew the captions,
        // checkboxes and buttons a third larger than the fields beside them
        // on Windows, whose body text is smaller.
        const ModalDialogStyle defaultLook = ModalDialogStyle::Default();
        if (fontSize <= 0.0f) fontSize = ModalDialogStyle::FromTheme().messageFontSize;
        if (fontSize <= 0.0f) fontSize = defaultLook.messageFontSize;
        const Metrics m(fontSize);

        // As wide as the captions and controls need, and no wider: a fixed
        // width left a band of empty room right of the controls. The footer
        // widens the window further when its buttons need it.
        // A setting's caption, help and choices are kept in English (the
        // formats are described once, and a plugin's in its own words) and
        // shown in the reader's language here; one the catalogue lacks - a
        // proper name such as LZW, a plugin's own text - shows as written.
        float captionWidth = offerSize ? m.TextWidth(Tr("Size:")) : 0.0f;
        float controlColumn = static_cast<float>(m.controlWidth);
        if (offerSize) controlColumn = std::max(controlColumn, m.CheckboxWidth(Tr("Keep proportions")));
        for (const FileSaveSettingSpec& spec : format.settings) {
            if (spec.kind == FileSaveSettingKind::Toggle)
                controlColumn = std::max(controlColumn, m.CheckboxWidth(Tr(spec.label)));
            else
                captionWidth = std::max(captionWidth, m.TextWidth(Tr(spec.label) + ":"));
        }
        const float formWidth = std::ceil(captionWidth + m.columnGap + controlColumn);
        // What the file will look like, beside the controls: for a picture
        // whose pixels the caller gave, in a type this build reads back.
        const bool offerPreview = offerSize && picture.pixels && UltraCanvasExportPreview::CanPreview(format.Key());
        config.width = static_cast<int>(std::ceil(2.0f * defaultLook.padding + formWidth +
                                                  (offerPreview ? m.previewGap + m.previewWidth : 0.0f)));
        config.height = 160;
        auto dialog = UltraCanvasDialogManager::CreateDialog(config);
        if (!dialog) {
            if (onClosed) onClosed(DialogResult::Cancel, size);
            return;
        }
        {
            ModalDialogStyle look = dialog->GetStyle();
            look.messageFontSize = fontSize;
            look.buttonFontSize = fontSize;
            look.buttonWidth = std::round(look.buttonWidth * fontSize / kBaseFontSize);
            dialog->SetStyle(look);
        }
        if (auto message = dialog->FindChildById("MessageArea")) message->SetVisible(false);

        // "caption: control", one row per setting; a rule between the size,
        // which is this save's, and the format's own settings. The grid
        // carries its own height so the dialog is sized for it before
        // anything is measured.
        auto form = CreateFormGrid("SaveSettingsForm", m.rowGap, m.columnGap);
        const bool rule = offerSize && !format.settings.empty();
        const int rows = static_cast<int>(format.settings.size()) + (offerSize ? 2 : 0);
        const int gaps = rows - 1 + (rule ? 1 : 0);
        form->size.height = CSSLayout::Dimension::Px(
                static_cast<float>(rows * m.rowHeight + (rule ? 1 : 0)) + m.rowGap * static_cast<float>(gaps));

        // Sets every control from `values` (and the size from `chosen`)
        // again: the Defaults button.
        auto refreshers = std::make_shared<std::vector<std::function<void()>>>();
        // Run after a control changed `values` or `chosen`: greys out what
        // the settings now leave unused, and asks for a new preview. The
        // controls are reached by plain pointers - they own the callbacks
        // that hold this.
        auto followers = std::make_shared<std::vector<std::function<void()>>>();
        auto changed = [followers]() {
            for (const auto& follow : *followers) follow();
        };
        // Greys `parts` while the setting is unused.
        auto greyWhileUnused = [followers, values](const FileSaveSettingSpec& spec,
                                                   std::vector<UltraCanvasUIElement*> parts) {
            if (spec.unusedWhen.empty()) return;
            followers->push_back([values, spec, parts = std::move(parts)]() {
                const bool unused = spec.IsUnused(*values);
                for (UltraCanvasUIElement* part : parts)
                    if (part && part->IsDisabled() != unused) {
                        part->SetDisabled(unused);
                        part->RequestRedraw();
                    }
            });
        };

        if (offerSize) {
            // "Size: [ 1920 ] x [ 1080 ] px", and Keep proportions under it.
            auto cell = CreateFormCellRow("SaveSize-row", kCellGap, m.rowHeight);
            cell->size.width = CSSLayout::Dimension::Px(m.controlWidth);
            auto width = CreateIntSpinner("SaveSizeWidth", 0, 0, m.spinnerWidth, m.rowHeight,
                                          1, kMaxSide, chosen->width, 1);
            auto height = CreateIntSpinner("SaveSizeHeight", 0, 0, m.spinnerWidth, m.rowHeight,
                                           1, kMaxSide, chosen->height, 1);
            width->SetTooltip(drawing ? Tr("Width in pixels: the drawing is drawn sharp at any")
                                      : Tr("Width in pixels"));
            height->SetTooltip(drawing ? Tr("Height in pixels: the drawing is drawn sharp at any")
                                       : Tr("Height in pixels"));
            width->layoutItem.SetFlexShrink(0);
            height->layoutItem.SetFlexShrink(0);
            // The numbers at the dialog's size, as the captions are.
            for (const auto& field : {width, height}) {
                SpinnerVisualStyle look = field->GetStyle();
                if (look.fontStyle.fontSize != fontSize) {
                    look.fontStyle.fontSize = fontSize;
                    field->SetStyle(look);
                }
            }
            auto times = std::make_shared<UltraCanvasLabel>("SaveSize-times", 0, 0, 14, m.rowHeight, "\u00D7");
            auto unit = std::make_shared<UltraCanvasLabel>("SaveSize-unit", 0, 0, 22, m.rowHeight, "px");
            for (const auto& label : {times, unit}) {
                label->SetFontSize(fontSize);
                label->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
                label->layoutItem.SetFlexShrink(0);
            }
            cell->AddChild(width);
            cell->AddChild(times);
            cell->AddChild(height);
            cell->AddChild(unit);
            auto caption = AddFormRow(form, "SaveSize", Tr("Size:"), cell);
            if (caption) caption->SetFontSize(fontSize);

            auto keep = UltraCanvasCheckbox::CreateCheckbox("SaveSizeKeepProportions", 0, 0, -1, m.rowHeight,
                                                            Tr("Keep proportions"), chosen->keep);
            keep->SetFontSize(fontSize);
            keep->layoutItem.SetJustifySelf(CSSLayout::JustifySelf::Start);
            keep->SetTooltip(drawing ? Tr("Change one side and the other follows, as the drawing is shaped")
                                     : Tr("Change one side and the other follows, as the picture is shaped"));
            auto keepCaption = AddFormRow(form, "SaveSizeKeep", "", keep);
            if (keepCaption) keepCaption->SetFontSize(fontSize);

            UltraCanvasSpinner* widthRaw = width.get();
            UltraCanvasSpinner* heightRaw = height.get();
            width->onValueChanged = [chosen, heightRaw, changed](double v) {
                if (chosen->syncing) return;
                chosen->width = static_cast<int>(std::llround(v));
                if (chosen->keep) {
                    chosen->syncing = true;
                    chosen->height = chosen->HeightFor(chosen->width);
                    heightRaw->SetValue(chosen->height);
                    chosen->syncing = false;
                }
                changed();
            };
            height->onValueChanged = [chosen, widthRaw, changed](double v) {
                if (chosen->syncing) return;
                chosen->height = static_cast<int>(std::llround(v));
                if (chosen->keep) {
                    chosen->syncing = true;
                    chosen->width = chosen->WidthFor(chosen->height);
                    widthRaw->SetValue(chosen->width);
                    chosen->syncing = false;
                }
                changed();
            };
            keep->onStateChanged = [chosen, heightRaw, changed](CheckedState, CheckedState now) {
                chosen->keep = now == CheckedState::Checked;
                if (!chosen->keep || chosen->syncing) return;
                // Locked again: the height falls back in line with the width.
                chosen->syncing = true;
                chosen->height = chosen->HeightFor(chosen->width);
                heightRaw->SetValue(chosen->height);
                chosen->syncing = false;
                changed();
            };
            UltraCanvasCheckbox* keepRaw = keep.get();
            refreshers->push_back([chosen, widthRaw, heightRaw, keepRaw]() {
                chosen->syncing = true;
                chosen->width = chosen->pictureWidth;
                chosen->height = chosen->pictureHeight;
                chosen->keep = true;
                widthRaw->SetValue(chosen->width);
                heightRaw->SetValue(chosen->height);
                keepRaw->SetChecked(true);
                chosen->syncing = false;
            });

            if (rule) {
                auto line = std::make_shared<UltraCanvasSeparator>(false, 1, m.controlWidth);
                line->size.width = CSSLayout::Dimension::Auto();
                line->layoutItem.SetJustifySelf(CSSLayout::JustifySelf::Stretch);
                AddFormWideRow(form, line);
            }
        }

        for (const FileSaveSettingSpec& spec : format.settings) {
            const std::string id = ControlId(spec);
            const std::string key = spec.key;
            switch (spec.kind) {
                case FileSaveSettingKind::Toggle: {
                    // The checkbox is its own caption; it lines up with the
                    // other controls rather than with the captions.
                    auto box = UltraCanvasCheckbox::CreateCheckbox(id, 0, 0, -1, m.rowHeight, Tr(spec.label),
                                                                   values->GetBool(key));
                    box->SetFontSize(fontSize);
                    box->layoutItem.SetJustifySelf(CSSLayout::JustifySelf::Start);
                    if (!spec.help.empty()) box->SetTooltip(Tr(spec.help));
                    box->onStateChanged = [values, key, changed](CheckedState, CheckedState now) {
                        values->SetBool(key, now == CheckedState::Checked);
                        changed();
                    };
                    UltraCanvasCheckbox* raw = box.get();
                    refreshers->push_back([values, key, raw]() { raw->SetChecked(values->GetBool(key)); });
                    auto caption = AddFormRow(form, id, "", box);
                    if (caption) caption->SetFontSize(fontSize);
                    greyWhileUnused(spec, {raw});
                    break;
                }
                case FileSaveSettingKind::Number: {
                    auto cell = CreateFormCellRow(id + "-row", m.sliderGap, m.rowHeight);
                    cell->size.width = CSSLayout::Dimension::Px(m.controlWidth);
                    auto slider = std::make_shared<UltraCanvasSlider>(id, 0, 0, m.sliderWidth, 24);
                    // A horizontal slider draws its track and handle along its
                    // bottom edge (the room above is for a value shown over
                    // it). Exactly as tall as the handle, the row centres it
                    // on the caption and the value beside it.
                    const SliderVisualStyle& look = slider->GetStyle();
                    const float sliderHeight = std::ceil(std::max(look.handleSize,
                                                                  look.trackHeight + 2.0f * look.borderWidth));
                    slider->size.height = CSSLayout::Dimension::Px(sliderHeight);
                    slider->SetRange(static_cast<float>(spec.minimum), static_cast<float>(spec.maximum));
                    slider->SetStep(1.0f);
                    slider->SetValue(static_cast<float>(values->GetInt(key, spec.minimum)));
                    slider->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                    if (!spec.help.empty()) slider->SetTooltip(Tr(spec.help));
                    // As tall as the row, which the form's height counts it
                    // as: a fixed 24 stood out of the 21 px rows of Windows'
                    // smaller text and pushed the last setting out of the
                    // dialog.
                    auto number = std::make_shared<UltraCanvasLabel>(id + "-value", 0, 0, m.valueWidth, m.rowHeight,
                            std::to_string(values->GetInt(key, spec.minimum)));
                    number->SetFontSize(fontSize);
                    number->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
                    number->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                    UltraCanvasLabel* numberRaw = number.get();
                    // While it is dragged as well: the number and the preview
                    // follow the handle.
                    slider->onValueChanged = [values, key, numberRaw, changed](float v) {
                        const int n = static_cast<int>(std::lround(v));
                        values->SetInt(key, n);
                        numberRaw->SetText(std::to_string(n));
                        changed();
                    };
                    slider->onValueChanging = slider->onValueChanged;
                    UltraCanvasSlider* sliderRaw = slider.get();
                    const int fallback = spec.minimum;
                    refreshers->push_back([values, key, sliderRaw, numberRaw, fallback]() {
                        const int n = values->GetInt(key, fallback);
                        sliderRaw->SetValue(static_cast<float>(n));
                        numberRaw->SetText(std::to_string(n));
                    });
                    cell->AddChild(slider);
                    cell->AddChild(number);
                    auto caption = AddFormRow(form, id, Tr(spec.label) + ":", cell);
                    if (caption) caption->SetFontSize(fontSize);
                    greyWhileUnused(spec, {sliderRaw, numberRaw, caption.get()});
                    break;
                }
                case FileSaveSettingKind::Choice: {
                    auto list = std::make_shared<UltraCanvasDropdown>(id, 0, 0, m.controlWidth, m.rowHeight);
                    list->size.width = CSSLayout::Dimension::Px(m.controlWidth);
                    list->layoutItem.SetJustifySelf(CSSLayout::JustifySelf::Start);
                    if (list->GetStyle().fontSize != fontSize) {
                        DropdownStyle look = list->GetStyle();
                        look.fontSize = fontSize;
                        list->SetStyle(look);
                    }
                    for (const FileSaveChoice& choice : spec.choices) list->AddItem(Tr(choice.label), choice.value);
                    list->SetSelectedIndex(ChoiceIndex(spec, values->Get(key)), false);
                    if (!spec.help.empty()) list->SetTooltip(Tr(spec.help));
                    const std::vector<FileSaveChoice> choices = spec.choices;
                    list->onSelectionChanged = [values, key, choices, changed](int index, const DropdownItem&) {
                        if (index < 0 || index >= static_cast<int>(choices.size())) return;
                        values->Set(key, choices[static_cast<size_t>(index)].value);
                        changed();
                    };
                    UltraCanvasDropdown* raw = list.get();
                    const FileSaveSettingSpec copy = spec;
                    refreshers->push_back([values, key, raw, copy]() {
                        raw->SetSelectedIndex(ChoiceIndex(copy, values->Get(key)), false);
                    });
                    auto caption = AddFormRow(form, id, Tr(spec.label) + ":", list);
                    if (caption) caption->SetFontSize(fontSize);
                    greyWhileUnused(spec, {raw, caption.get()});
                    break;
                }
            }
        }
        if (!offerPreview) {
            dialog->AddDialogElement(form);
        } else {
            // The form, and beside it: a caption, the preview, and a line on
            // how it stands - the file's size once that is known.
            const float formHeight = static_cast<float>(rows * m.rowHeight + (rule ? 1 : 0)) +
                                     m.rowGap * static_cast<float>(gaps);
            const float gap = std::round(m.rowGap / 2);
            const float columnHeight = static_cast<float>(m.previewHeight + 2 * m.rowHeight) + 2.0f * gap;
            auto column = CreateFormCellRow("SaveSettingsPreview", gap, m.rowHeight);
            column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
            column->size.width = CSSLayout::Dimension::Px(static_cast<float>(m.previewWidth));
            column->size.height = CSSLayout::Dimension::Px(columnHeight);
            column->layoutItem.SetFlexGrow(0).SetFlexShrink(0);

            auto preview = CreateExportPreview("SaveSettingsPreviewPicture", static_cast<float>(m.previewWidth),
                                               static_cast<float>(m.previewHeight));
            preview->SetFontSize(fontSize);
            auto heading = std::make_shared<UltraCanvasLabel>("SaveSettingsPreviewCaption", 0, 0, m.previewWidth,
                    m.rowHeight, Tr("Preview"));
            auto status = std::make_shared<UltraCanvasLabel>("SaveSettingsPreviewStatus", 0, 0, m.previewWidth,
                                                             m.rowHeight, "");
            for (const auto& label : {heading, status}) {
                label->SetFontSize(fontSize);
                label->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
            }
            status->SetThemeVariant(LabelVariant::Muted);
            for (const std::shared_ptr<UltraCanvasUIElement>& part :
                 std::initializer_list<std::shared_ptr<UltraCanvasUIElement>>{heading, preview, status}) {
                part->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                column->AddChild(part);
            }
            UltraCanvasExportPreview* previewRaw = preview.get();
            UltraCanvasLabel* statusRaw = status.get();
            preview->onStateChanged = [previewRaw, statusRaw]() {
                switch (previewRaw->GetState()) {
                    case ExportPreviewState::Empty:    statusRaw->SetText(""); break;
                    case ExportPreviewState::Updating: statusRaw->SetText(Tr("Updating\u2026")); break;
                    case ExportPreviewState::Failed:   statusRaw->SetText(previewRaw->GetFailureText()); break;
                    case ExportPreviewState::Ready:
                        // About: what the writer adds of its own (a colour
                        // profile, the camera's notes) is not counted.
                        statusRaw->SetText(previewRaw->GetFileSize() == 0 ? std::string()
                                : TrF("File size: about {0}",
                                      UltraLocalisation::FormatFileSize(previewRaw->GetFileSize())));
                        break;
                }
            };
            preview->SetPicture(picture);
            followers->push_back([previewRaw, values, chosen]() {
                FileSaveImageSize at;
                at.width = chosen->width;
                at.height = chosen->height;
                previewRaw->ShowExport(*values, at);
            });

            auto both = CreateFormCellRow("SaveSettingsColumns", m.previewGap, m.rowHeight);
            both->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
            both->size.height = CSSLayout::Dimension::Px(std::max(formHeight, columnHeight));
            // As tall as it is: the dialog, laid out low to be measured, would
            // press it flat and then be sized for that.
            both->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            form->size.width = CSSLayout::Dimension::Px(formWidth);
            form->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            both->AddChild(form);
            both->AddChild(column);
            dialog->AddDialogElement(both);
        }
        changed();

        // Back to the format's defaults, in the controls only: OK stores them,
        // Cancel keeps what was there.
        auto defaults = std::make_shared<UltraCanvasButton>("SaveSettingsDefaults", 0, 0, 90, 28);
        defaults->SetText(Tr("Defaults"));
        defaults->SetFontSize(fontSize);
        defaults->SetTooltip(!offerSize ? TrF("Put every setting back to {0}'s default", format.name)
                             : drawing  ? TrF("Put every setting back to {0}'s default, and the size back to the drawing's",
                                              format.name)
                                        : TrF("Put every setting back to {0}'s default, and the size back to the picture's",
                                              format.name));
        // As wide as its label, as the OK and Cancel beside it are: at a
        // fixed 90 a longer translation ("Standardwerte") filled it edge to
        // edge.
        defaults->size.width = CSSLayout::Dimension::Auto();
        defaults->size.height = CSSLayout::Dimension::Px(28);
        {
            CSSLayout::BoxConstraints limits = defaults->boxConstraints.value_or(CSSLayout::BoxConstraints{});
            limits.minWidth = CSSLayout::Dimension::Px(dialog->GetStyle().buttonWidth);
            defaults->boxConstraints = limits;
        }
        const std::vector<FileSaveSettingSpec> specs = format.settings;
        defaults->onClick = [values, specs, refreshers, changed]() {
            for (const FileSaveSettingSpec& spec : specs) values->Set(spec.key, spec.defaultValue);
            for (const auto& refresh : *refreshers) refresh();
            changed();
        };
        dialog->AddFooterElement(defaults);

        UltraCanvasDialogManager::ShowDialog(dialog,
                [values, chosen, offerSize, size, onClosed](DialogResult result) {
            FileSaveImageSize picked = size;
            if (result == DialogResult::OK) {
                if (!values->values.empty()) SetSaveSettings(*values);
                if (offerSize) {
                    picked.keepProportions = chosen->keep;
                    // The picture's own size is no size to choose.
                    const bool own = chosen->width == chosen->pictureWidth &&
                                     chosen->height == chosen->pictureHeight;
                    picked.width = own ? 0 : chosen->width;
                    picked.height = own ? 0 : chosen->height;
                }
            }
            if (onClosed) onClosed(result, picked);
        }, parent);
    }

} // namespace UltraCanvas
