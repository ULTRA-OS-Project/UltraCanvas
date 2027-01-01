// Apps/UltraAuthenticator/FormDialog.h
// The base of the app's dialogs, and the few pieces they are made of.
//
// A form is a column: texts, captioned fields, an error line, a row of
// buttons. Nothing in it has a position or a height of its own, because
// either is right for one language only: an introduction that takes three
// lines in English takes five in Greek, and drawn into a box for three it
// lay over the field below it. The window has the width the dialog gives it
// and the height its content needs, also after an error of two lines
// appears (WindowConfig::autoResizeToContent).
//
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef AUTHENTICATOR_FORMDIALOG_H
#define AUTHENTICATOR_FORMDIALOG_H

#include "Theme.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextInput.h"

#include <memory>
#include <string>

namespace UltraCanvas {
namespace Authenticator {

class FormDialog : public UltraCanvasModalDialog {
public:
    // Takes the content's height before it is placed, so a dialog is centred
    // at the size it opens with.
    void ShowModal(UltraCanvasWindowBase* parent = nullptr) override {
        MaybeResizeToContent();
        UltraCanvasModalDialog::ShowModal(parent);
    }

protected:
    // The window, `width` wide, its content a column. A `gate` is a dialog
    // that is no detour from a window but the way into the app: it has no
    // close button, and Escape does nothing.
    void CreateForm(const std::string& title, int width, bool gate = false) {
        DialogConfig cfg;
        cfg.title         = title;
        cfg.width         = width;
        cfg.height        = 200;   // until the content is measured
        cfg.minWidth      = width;
        cfg.maxWidth      = width;
        cfg.message       = "";
        cfg.buttons       = DialogButtons::NoButtons;   // the form has its own
        cfg.position      = DialogPosition::CenterParent;
        cfg.resizable     = false;
        cfg.closable      = !gate;
        cfg.closeOnEscape = !gate;
        // DialogType::Custom skips BuildDialogLayout(), whose icon column and
        // footer a form has no use for. AddDialogElement() must not be used
        // with it: it appends to a container that was never made. The form's
        // pieces go straight onto the dialog.
        cfg.dialogType          = DialogType::Custom;
        cfg.autoResizeToContent = true;
        autoSizeHeight          = false;   // that is the height of `message`
        CreateDialog(cfg);
        layout.SetFlexColumn()
              .SetFlexGap(12)
              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        SetPadding(static_cast<float>(Theme::kMargin));
    }
};

namespace Form {

// A text as tall as its lines.
inline std::shared_ptr<UltraCanvasLabel> Text(const std::string& id, const std::string& text, float size,
                                              const Theme::Tone& ink, FontWeight weight = FontWeight::Normal) {
    auto label = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 0, text);
    label->SetFont(Theme::kUiFont, size, weight);
    label->SetWrap(TextWrap::WrapWord);
    label->layoutItem.SetFlexShrink(0);
    Theme::SetInk(label, ink);
    return label;
}
inline std::shared_ptr<UltraCanvasLabel> Title(const std::string& id, const std::string& text) {
    return Text(id, text, Theme::kSizeTitle, Theme::TextPrimary, FontWeight::Bold);
}
// The heading of a part of the form.
inline std::shared_ptr<UltraCanvasLabel> Heading(const std::string& id, const std::string& text) {
    return Text(id, text, Theme::kSizeBody, Theme::TextPrimary, FontWeight::Bold);
}
inline std::shared_ptr<UltraCanvasLabel> Caption(const std::string& id, const std::string& text) {
    return Text(id, text, Theme::kSizeSecondary, Theme::TextSecondary);
}

// The line for what went wrong. It keeps the height of `height` while it is
// empty, so an error of one line moves nothing.
inline std::shared_ptr<UltraCanvasLabel> ErrorLine(const std::string& id, float height = 18) {
    auto label = Text(id, "", Theme::kSizeSecondary, Theme::Danger);
    CSSLayout::BoxConstraints limits;
    limits.minHeight = CSSLayout::Dimension::Px(height);
    label->boxConstraints = limits;
    return label;
}

inline std::shared_ptr<UltraCanvasContainer> Column(const std::string& id, float gap = 12) {
    auto column = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexShrink(0);
    DisableScrollbars(column);
    return column;
}

// A row whose elements go on in a second line where the first is full.
inline std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float gap = static_cast<float>(Theme::kButtonGap)) {
    auto row = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 0);
    row->layout.SetFlexRow()
               .SetFlexWrap(CSSLayout::FlexWrap::Wrap)
               .SetFlexGap(gap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    DisableScrollbars(row);
    return row;
}

// The buttons at the foot, at the right end.
inline std::shared_ptr<UltraCanvasContainer> Buttons(const std::string& id) {
    auto row = Row(id);
    row->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::End);
    return row;
}

// Two groups of buttons, one at each end; the second goes under the first
// where the two do not fit beside each other.
inline std::shared_ptr<UltraCanvasContainer> Ends(const std::string& id, const std::shared_ptr<UltraCanvasContainer>& left,
                                                  const std::shared_ptr<UltraCanvasContainer>& right) {
    auto row = Row(id);
    row->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    row->AddChild(left);
    row->AddChild(right);
    return row;
}

// A caption at the left of its control, on as many lines as it needs.
inline std::shared_ptr<UltraCanvasContainer> Setting(const std::string& id, const std::string& caption,
                                                     const std::shared_ptr<UltraCanvasUIElement>& control) {
    auto row = Row(id + "-row", 14);
    row->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
    auto label = Caption(id + "-lbl", caption);
    CSSLayout::BoxConstraints limits;
    limits.minWidth = CSSLayout::Dimension::Px(0);
    label->boxConstraints = limits;
    label->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    control->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->AddChild(label);
    row->AddChild(control);
    return row;
}

// A field with its caption over it.
inline std::shared_ptr<UltraCanvasContainer> Field(const std::string& id, const std::string& caption,
                                                   const std::shared_ptr<UltraCanvasUIElement>& control) {
    auto field = Column(id + "-field", 3);
    field->AddChild(Caption(id + "-lbl", caption));
    field->AddChild(control);
    return field;
}

// Two halves of one row, as wide as each other whatever is in them.
inline std::shared_ptr<UltraCanvasContainer> Halves(const std::string& id, const std::shared_ptr<UltraCanvasUIElement>& left,
                                                    const std::shared_ptr<UltraCanvasUIElement>& right) {
    auto row = Row(id, 14);
    row->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap).SetFlexAlignItems(CSSLayout::AlignItems::End);
    for (const auto& half : {left, right}) {
        CSSLayout::BoxConstraints limits;
        limits.minWidth = CSSLayout::Dimension::Px(0);
        half->boxConstraints = limits;
        // Half of the row, less half of the gap. A basis of 0 gives the same
        // halves in a row as tall as their captions are at no width at all.
        half->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Pct(50));
        row->AddChild(half);
    }
    return row;
}

constexpr long kFieldHeight = 28;

inline std::shared_ptr<UltraCanvasTextInput> Input(const std::string& id) {
    auto input = std::make_shared<UltraCanvasTextInput>(id, 0, 0, 0, kFieldHeight);
    Theme::StyleInput(input);
    return input;
}
inline std::shared_ptr<UltraCanvasTextInput> PasswordInput(const std::string& id) {
    auto input = CreatePasswordInput(id, 0, 0, 0, kFieldHeight);
    Theme::StyleInput(input);
    return input;
}

// A button at least `width` wide, wider where its text is.
inline std::shared_ptr<UltraCanvasButton> Button(const std::string& id, const std::string& text,
                                                 long width = Theme::kButtonDialog) {
    auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, width, Theme::kButtonHeight);
    button->SetText(text);
    Theme::FitToLabel(button, static_cast<float>(width));
    return button;
}

} // namespace Form

} // namespace Authenticator
} // namespace UltraCanvas

#endif // AUTHENTICATOR_FORMDIALOG_H
