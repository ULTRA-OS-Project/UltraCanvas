// Apps/UltraAIApp/UltraAISettingsWidgets.cpp
// The settings pages' shared parts (UltraAISettingsWidgets.h).
// Version: 0.2.2 - the corners are the theme's
// Version: 0.2.1 - FrameWithRule
// Version: 0.2.0 - the theme's roles, followed on a theme change (FollowKitLook)
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAISettingsWidgets.h"

#include <utility>

namespace UltraAIApp {
namespace SettingsWidgets {

using namespace UltraCanvas;
using SettingsPageKit::FollowKitLook;

namespace {

// Which role a label's colour is, read when it is built: a label keeps a
// colour of its own (the Default providers page's green and amber).
enum class InkRole { Own, Text, Note };

InkRole InkRoleOf(const Color& color) {
    if (color == TextColor()) return InkRole::Text;
    if (color == NoteTextColor()) return InkRole::Note;
    return InkRole::Own;
}

Color InkOf(InkRole role) {
    return role == InkRole::Note ? NoteTextColor() : TextColor();
}

void ApplyCheckboxLook(UltraCanvasCheckbox& box) {
    CheckboxVisualStyle themed =
        CheckboxVisualStyle::FromTheme(UltraCanvasTheme::Current(), box.GetVisualStyle());
    themed.base.textColor      = TextColor();
    themed.base.textHoverColor = TextColor();
    box.SetVisualStyle(themed);
    box.SetFontSize(kTextFontSize);
}

void ApplyButtonLook(UltraCanvasButton& button) {
    button.SetColors(SettingsPageKit::ButtonFace(), SettingsPageKit::ButtonHover());
    button.SetTextColors(TextColor());
    button.SetBorder(1.0f, Rule());
}

} // namespace

// ===== TEXT =====

std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id,
                                            const std::string& text,
                                            float fontSize,
                                            const Color& color) {
    auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 20);
    l->SetText(text);
    l->SetFontSize(fontSize);
    l->SetTextColor(color);
    l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    l->size.width  = CSSLayout::Dimension::Auto();
    l->size.height = CSSLayout::Dimension::Auto();
    if (const InkRole ink = InkRoleOf(color); ink != InkRole::Own) {
        FollowKitLook(l, [ink](UltraCanvasUIElement& e) {
            static_cast<UltraCanvasLabel&>(e).SetTextColor(InkOf(ink));
        });
    }
    return l;
}

std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id,
                                           const std::string& text,
                                           int width,
                                           float fontSize,
                                           const Color& color) {
    auto l = MakeLabel(id, text, fontSize, color);
    l->SetWrap(TextWrap::WrapWord);
    l->size.width = CSSLayout::Dimension::Px(width);
    return l;
}

// ===== PAGE SKELETON =====

PageParts MakePage(const std::string& id, const std::string& title,
                   const std::string& caption) {
    PageParts parts;
    parts.page = std::make_shared<UltraCanvasContainer>(id);
    parts.page->layout.SetFlexColumn().SetFlexGap(0)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    parts.page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto titleLabel = MakeLabel(id + "-title", title, kTitleFontSize);
    titleLabel->SetFontWeight(FontWeight::Bold);
    parts.page->AddChild(titleLabel);

    auto captionLabel = MakeText(id + "-caption", caption);
    captionLabel->SetMargin(6, 0, 0, 0);
    parts.page->AddChild(captionLabel);

    parts.body = std::make_shared<UltraCanvasContainer>(id + "-body");
    parts.body->layout.SetFlexColumn().SetFlexGap(8)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Start);
    parts.body->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    parts.body->SetMargin(14, 0, 0, 0);
    parts.page->AddChild(parts.body);

    // The spacer pushes the notes to the foot of the page.
    auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    spacer->size.height = CSSLayout::Dimension::Px(16);
    parts.page->AddChild(spacer);

    parts.notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
    parts.notes->layout.SetFlexColumn().SetFlexGap(6)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Start);
    parts.notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    parts.notes->SetBackgroundColor(NoteBackground());
    parts.notes->SetBorderLeft(3, NoteAccent());
    parts.notes->SetPadding(10, 12, 10, 12);
    FollowKitLook(parts.notes, [](UltraCanvasUIElement& e) {
        e.SetBackgroundColor(NoteBackground());
        e.SetBorderLeft(3, NoteAccent());
    });
    parts.page->AddChild(parts.notes);
    return parts;
}

void AddNote(PageParts& parts, const std::string& id, const std::string& text) {
    parts.notes->AddChild(MakeText(id, text, kNoteWidth, kNoteFontSize,
                                   NoteTextColor()));
}

// ===== CONTROLS =====

std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id,
                                              const std::string& label,
                                              int width,
                                              std::function<void()> onClick) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 28, label);
    b->SetFontSize(kTextFontSize);
    ApplyButtonLook(*b);
    FollowKitLook(b, [](UltraCanvasUIElement& e) {
        ApplyButtonLook(static_cast<UltraCanvasButton&>(e));
    });
    if (onClick) b->SetOnClick(std::move(onClick));
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return b;
}

void StyleCheckbox(const std::shared_ptr<UltraCanvasCheckbox>& box) {
    if (!box) return;
    ApplyCheckboxLook(*box);
    FollowKitLook(box, [](UltraCanvasUIElement& e) {
        ApplyCheckboxLook(static_cast<UltraCanvasCheckbox&>(e));
    });
}

void FrameWithRule(const std::shared_ptr<UltraCanvasUIElement>& element) {
    if (!element) return;
    element->SetBorders(1.0f, Rule());
    FollowKitLook(element, [](UltraCanvasUIElement& e) { e.SetBordersColor(Rule()); });
}

std::shared_ptr<UltraCanvasCheckbox> MakeCheckbox(
        const std::string& id, const std::string& text, int width,
        bool checked, std::function<void(bool)> onChange) {
    auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0,
            static_cast<float>(width), static_cast<float>(kControlHeight),
            text);
    StyleCheckbox(box);
    box->SetChecked(checked);
    box->size.width  = CSSLayout::Dimension::Px(width);
    box->size.height = CSSLayout::Dimension::Px(kControlHeight);
    box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    box->onStateChanged = [onChange](CheckedState, CheckedState now) {
        if (onChange) onChange(now == CheckedState::Checked);
    };
    return box;
}

// A "label above input" field group for the endpoint editor; the input is
// handed back through `out`.
std::shared_ptr<UltraCanvasContainer> MakeField(
        const std::string& id, const std::string& label,
        const std::string& placeholder,
        std::shared_ptr<UltraCanvasTextInput>& out) {
    auto col = std::make_shared<UltraCanvasContainer>(id + "-grp");
    col->layout.SetFlexColumn().SetFlexGap(4)
               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    col->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    col->size.height = CSSLayout::Dimension::Px(50);

    auto lbl = MakeLabel(id + "-lbl", label);
    lbl->size.height = CSSLayout::Dimension::Px(18);
    col->AddChild(lbl);

    out = std::make_shared<UltraCanvasTextInput>(id, 0, 0, 0, 28);
    out->SetPlaceholder(placeholder);
    out->size.height = CSSLayout::Dimension::Px(28);
    out->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    col->AddChild(out);
    return col;
}


} // namespace SettingsWidgets
} // namespace UltraAIApp
