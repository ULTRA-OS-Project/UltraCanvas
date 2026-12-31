// Apps/ChatCube/ui/ChatCubeControls.cpp
// The window's controls in ChatCube's look - see the header.
// Version: 0.3.0 - MakeCheckbox, MakeChoice, MakeIcon, MakeScrollPage
// Version: 0.2.0 - the look follows a change while ChatCube runs (OnLook): the buttons and fields
// Version: 0.1.0 - out of ChatCubeWindow.cpp, for the Edit profile window too
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeControls.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtils.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

Color Darker(const Color& c, int by) {
    auto d = [by](uint8_t v) { return static_cast<uint8_t>(std::max(0, v - by)); };
    return Color(d(c.r), d(c.g), d(c.b), c.a);
}

std::string Trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id, const std::string& text,
                                            float fontSize, LookRole role) {
    auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 20);
    l->SetText(text);
    l->SetFontSize(fontSize);
    SetInk(l, role);
    l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    l->size.width = CSSLayout::Dimension::Auto();
    l->size.height = CSSLayout::Dimension::Auto();
    return l;
}

namespace {

// A button's colours, again on every change of the look.
void ColourButton(UltraCanvasButton& b, bool primary, bool ghost) {
    ButtonStyle st = b.GetStyle();
    st.borderColor = L().line;
    if (primary) {
        st.normalColor = L().accent;
        st.hoverColor = L().accentHover;
        st.pressedColor = Darker(L().accentHover, 16);
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = L().onAccent;
        st.disabledColor = L().pressed;
        st.disabledTextColor = L().inkFaint;
    } else {
        st.normalColor = ghost ? Colors::Transparent : L().panel;
        st.hoverColor = L().hover;
        st.pressedColor = L().pressed;
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = L().ink;
        st.disabledColor = ghost ? Colors::Transparent : L().well;
        st.disabledTextColor = L().inkFaint;
    }
    b.SetStyle(st);
}

} // namespace

// A button in the window's look: rounded, a hairline border at rest, the
// accent fill when primary, no fill at rest when ghost (the icon buttons).
// The shape is set once (an icon button rounds it further); the colours
// follow the look.
void StyleButton(const std::shared_ptr<UltraCanvasButton>& button, bool primary, bool ghost) {
    ButtonStyle st = button->GetStyle();
    st.cornerRadius = kControlRadius;
    st.fontSize = kTextFont;
    st.borderWidth = ghost || primary ? 0.0f : 1.0f;
    button->SetStyle(st);
    OnLook(button, [primary, ghost](UltraCanvasButton& b) { ColourButton(b, primary, ghost); });
}

std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id, const std::string& text, int width,
                                              bool primary) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, kControlHeight, text);
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    StyleButton(b, primary);
    return b;
}

// A button with an icon from media/icons/chatcube, drawn in the text colour;
// `text` beside it when given, else the icon alone on a round button.
std::shared_ptr<UltraCanvasButton> MakeIconButton(const std::string& id, const std::string& icon,
                                                  const std::string& text, int width,
                                                  bool primary, bool ghost) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, kIconButton, text);
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    StyleButton(b, primary, ghost && !primary);
    if (text.empty()) b->GetStyle().cornerRadius = kIconButton / 2.0f;
    b->SetIcon(IconPath(icon));
    b->SetIconSize(18, 18);
    b->SetUseIconAsMask(true);
    b->SetIconSpacing(6);
    return b;
}

std::shared_ptr<UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& placeholder, int width,
                                                bool pill) {
    auto t = std::make_shared<UltraCanvasTextInput>(id, 0, 0, width, kControlHeight);
    t->SetPlaceholder(placeholder);
    t->SetFontSize(kTextFont);
    t->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    TextInputStyle shape = t->GetStyle();
    shape.borderRadius = pill ? kControlHeight / 2 : static_cast<int>(kControlRadius);
    shape.paddingLeft = shape.paddingRight = pill ? 14 : 10;
    t->SetStyle(shape);
    OnLook(t, [](UltraCanvasTextInput& field) {
        TextInputStyle st = field.GetStyle();
        st.backgroundColor = L().panel;
        st.borderColor = L().line;
        st.focusBorderColor = L().accent;
        st.textColor = L().ink;
        st.placeholderColor = L().inkFaint;
        st.caretColor = L().ink;
        st.selectionColor = Color(L().accent.r, L().accent.g, L().accent.b, 90);
        field.SetStyle(st);
    });
    return t;
}

namespace {

// A toggle as wide as asked, and as high as its words need.
void FitToggle(UltraCanvasLabeledToggleBase& toggle, int width) {
    toggle.SetLabelWrap(true);
    toggle.size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
    toggle.size.height = CSSLayout::Dimension::Auto();
    toggle.boxConstraints = CSSLayout::BoxConstraints{};
    toggle.boxConstraints->minHeight = CSSLayout::Dimension::Px(24);
    toggle.layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

} // namespace

std::shared_ptr<UltraCanvasCheckbox> MakeCheckbox(const std::string& id, const std::string& text, int width,
                                                  bool checked) {
    auto box = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, static_cast<float>(width), 24, text);
    box->SetChecked(checked);
    OnLook(box, [](UltraCanvasCheckbox& b) {
        CheckboxVisualStyle style = CheckboxVisualStyle::FromTheme(UltraCanvasTheme::Current(), b.GetVisualStyle());
        style.base.fontSize = kTextFont;                 // the size of the page's other text
        style.base.textColor = L().ink;
        style.base.textHoverColor = L().ink;
        style.boxColor = L().panel;
        style.boxBorderColor = L().lineStrong;
        style.boxHoverColor = L().hover;
        style.checkmarkColor = L().accent;
        style.checkmarkHoverColor = L().accent;
        b.SetVisualStyle(style);
    });
    FitToggle(*box, width);
    return box;
}

std::shared_ptr<UltraCanvasRadio> MakeChoice(const std::string& id, const std::string& text, bool checked, int width,
                                             float fontSize) {
    auto radio = UltraCanvasRadio::Create(id, -1, -1, text, checked);
    OnLook(radio, [fontSize](UltraCanvasRadio& r) {
        RadioVisualStyle style = RadioVisualStyle::FromTheme(UltraCanvasTheme::Current(), r.GetVisualStyle());
        style.base.fontSize = fontSize;
        style.base.textColor = L().ink;
        style.base.textHoverColor = L().ink;
        style.base.textDisabledColor = L().inkFaint;
        style.outerColor = L().panel;
        style.outerBorderColor = L().lineStrong;
        style.outerHoverColor = L().hover;
        style.outerPressedColor = L().pressed;
        style.innerDotColor = L().accent;
        r.SetVisualStyle(style);
    });
    FitToggle(*radio, width);
    return radio;
}

std::shared_ptr<UltraCanvasImageElement> MakeIcon(const std::string& id, const std::string& icon, int side,
                                                  LookRole role) {
    auto image = std::make_shared<UltraCanvasImageElement>(id, 0, 0, side, side);
    image->LoadFromFile(IconPath(icon));
    image->SetFitMode(ImageFitMode::Contain);
    image->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    image->size.width = CSSLayout::Dimension::Px(static_cast<float>(side));
    image->size.height = CSSLayout::Dimension::Px(static_cast<float>(side));
    OnLook(image, [role](UltraCanvasImageElement& e) { e.SetMaskColor(L().*role); });
    return image;
}

std::shared_ptr<UltraCanvasContainer> MakeScrollPage(const std::string& id, int gap) {
    auto page = std::make_shared<UltraCanvasContainer>(id);
    OnLook(page, [](UltraCanvasContainer& c) {
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
    });
    page->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return page;
}

// The ChatCube logo, `side` pixels square.
std::shared_ptr<UltraCanvasImageElement> MakeLogo(const std::string& id, int side) {
    auto logo = std::make_shared<UltraCanvasImageElement>(id, 0, 0, side, side);
    logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    logo->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    logo->size.width = CSSLayout::Dimension::Px(static_cast<float>(side));
    logo->size.height = CSSLayout::Dimension::Px(static_cast<float>(side));
    return logo;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, int gap) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return row;
}

} // namespace ChatCube
