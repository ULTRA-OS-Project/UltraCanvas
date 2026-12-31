// Apps/UltraDBAdmin/ui/DbAdminTheme.cpp
// Version: 0.2.1 - the corners are the theme's
// Version: 0.2.0 - the dark look; the colours set here kept with UltraCanvasThemeFollow
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminTheme.h"

#include "UltraCanvasConfig.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"

using namespace UltraCanvas;

namespace UltraDBAdmin {
namespace {

// The blues of media/appicon/UltraDBAdmin.svg.
const Color kAccent(47, 111, 214);
const Color kAccentDeep(29, 79, 163);
// The deep blue's hue lifted for text on the dark panel (7:1 on it).
const Color kAccentLight(125, 172, 245);
const Color kDanger(190, 38, 38);
// The light look's own tints; ForThisLook turns each over for the dark one.
const Color kDangerSoft(252, 236, 236);
const Color kDangerPressed(246, 214, 214);
const Color kPrimaryDisabled(232, 235, 240);
const Color kListHeader(246, 247, 250);
const Color kListGrid(236, 239, 244);
const Color kListStripe(250, 251, 253);
const Color kRowHover(243, 246, 252);

constexpr float kCornerRadius = ThemeRadius::Control;
constexpr float kCardRadius   = ThemeRadius::Surface;
constexpr int   kIconSize     = 16;

ButtonStyle Shape() {
    ButtonStyle shape;
    shape.cornerRadius = kCornerRadius;
    shape.useIconAsMask = true;
    shape.iconSpacing = 6;
    shape.fontSize = 12.0f;
    return shape;
}

} // namespace

UltraCanvasTheme AppTheme(bool dark) {
    if (dark) {
        // The framework's dark greys, the app's blue for the accent: white
        // reads 4.8:1 on it, so a Primary button keeps its white label.
        UltraCanvasTheme theme = UltraCanvasTheme::Dark();
        theme.name = "UltraDBAdmin Dark";
        theme.roles = UltraCanvasTheme::DeriveAccent(theme.roles, kAccent, true);
        return theme;
    }
    UltraCanvasTheme theme = UltraCanvasTheme::Light();
    theme.name = "UltraDBAdmin";
    ThemeRoles& r = theme.roles;
    r.ground     = Color(240, 242, 246);
    r.panel      = Colors::White;
    r.well       = Color(248, 249, 251);
    r.raised     = Colors::White;
    r.hover      = Color(236, 241, 250);
    r.pressed    = Color(216, 228, 248);
    r.line       = Color(223, 227, 234);
    r.lineStrong = Color(192, 198, 208);
    r.ink        = Color(31, 35, 41);
    r.inkMuted   = Color(88, 96, 110);
    r.inkFaint   = Color(148, 154, 165);
    r.accent      = kAccent;
    r.accentHover = kAccentDeep;
    r.accentSoft  = Color(222, 233, 251);
    r.onAccent    = Colors::White;
    r.focus       = kAccent;
    r.danger      = kDanger;
    return theme;
}

std::string IconPath(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/dbadmin/" + name + ".svg");
}

void StyleButton(const std::shared_ptr<UltraCanvasButton>& button, ButtonRole role) {
    UltraCanvasThemeFollow::Style(button, "style", [role](UltraCanvasButton& b, const UltraCanvasTheme& theme) {
        ButtonStyle style = ButtonStyle::FromTheme(theme, Shape(),
                                                   role == ButtonRole::Primary ? ButtonVariant::Primary
                                                                               : ButtonVariant::Standard);
        if (role == ButtonRole::Primary) {
            // Disabled, the accent goes: a grey fill and the faint ink, so an
            // idle Commit does not read as one waiting to be pressed.
            style.fontWeight = FontWeight::Bold;
            style.disabledColor = theme.ForThisLook(kPrimaryDisabled);
        } else {
            style.borderColor = theme.roles.line;
            style.disabledColor = theme.roles.well;
        }
        if (role == ButtonRole::Danger) {
            style.normalTextColor = style.hoverTextColor = style.pressedTextColor = theme.roles.danger;
            style.hoverColor = theme.ForThisLook(kDangerSoft);
            style.pressedColor = theme.ForThisLook(kDangerPressed);
        }
        b.SetStyle(style);
    });
}

std::shared_ptr<UltraCanvasButton> MakeActionButton(const std::string& id, const std::string& text,
                                                    const std::string& icon, const std::string& tooltip,
                                                    ButtonRole role) {
    // As wide as its icon and label: given no width, the layout measures them.
    auto button = CreateButton(id, 0, 0, 0, kButtonHeight, text);
    StyleButton(button, role);
    if (!icon.empty()) {
        button->SetIcon(IconPath(icon));
        button->SetIconSize(kIconSize, kIconSize);
    }
    button->SetPadding(4.0f, 11.0f);
    button->SetTooltip(tooltip);
    if (text.empty()) button->SetAccessibleName(tooltip);   // an icon alone: a reader hears the tooltip
    button->layoutItem.SetFlexShrink(0);
    return button;
}

std::shared_ptr<UltraCanvasButton> MakeDialogButton(const std::string& id, const std::string& text,
                                                    float width, ButtonRole role) {
    auto button = CreateButton(id, 0, 0, width, kButtonHeight, text);
    StyleButton(button, role);
    button->layoutItem.SetFlexShrink(0);
    return button;
}

void MakeCard(const std::shared_ptr<UltraCanvasContainer>& container) {
    UltraCanvasThemeFollow::Fill(container, &ThemeRoles::panel);
    UltraCanvasThemeFollow::Frame(container, 1.0f, &ThemeRoles::line, kCardRadius);
}

std::shared_ptr<UltraCanvasContainer> MakeBarDivider(const std::string& id) {
    auto divider = CreateContainer(id, 0, 0, 1, 20);
    UltraCanvasThemeFollow::Fill(divider, &ThemeRoles::line);
    divider->layoutItem.SetFlexShrink(0);
    divider->SetMargin(0.0f, 2.0f);
    return divider;
}

Color ErrorColor() {
    return UltraCanvasTheme::Current().roles.danger;
}

Color StatusColor() {
    return UltraCanvasTheme::Current().roles.inkMuted;
}

Color AccentTextColor() {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    return theme.dark ? kAccentLight : theme.roles.accentHover;
}

void StyleList(const std::shared_ptr<UltraCanvasListView>& list) {
    UltraCanvasThemeFollow::Style(list, "style", [](UltraCanvasListView& view, const UltraCanvasTheme& theme) {
        // The theme's own style first (the list stopped following at the
        // SetStyle below), then the app's over it.
        view.ApplyTheme(theme);
        const ThemeRoles& r = theme.roles;
        ListViewStyle style = view.GetStyle();
        style.backgroundColor = r.panel;
        style.headerBackgroundColor = theme.ForThisLook(kListHeader);
        style.headerTextColor = r.inkMuted;
        style.headerHeight = 28;
        style.rowHeight = 26;
        style.gridLineColor = theme.ForThisLook(kListGrid);
        style.alternateRowColors = true;
        style.alternateRowColor = theme.ForThisLook(kListStripe);
        style.selectionBackgroundColor = r.accentSoft;
        style.hoverBackgroundColor = theme.ForThisLook(kRowHover);
        view.SetStyle(style);
        view.SetBorders(1.0f, r.line, kCornerRadius);
        // The selection is the soft accent, so its text stays the ink (the
        // delegate's own white would vanish on it).
        if (auto* cells = dynamic_cast<UltraCanvasDefaultListDelegate*>(view.GetDelegate())) {
            cells->SetTextColor(r.ink);
            cells->SetSelectedTextColor(r.ink);
        }
    });
}

void FitResultColumns(UltraCanvasListView& view) {
    constexpr int kResultColumnMinWidth = 60;
    constexpr int kResultColumnMaxWidth = 360;
    UltraCanvasListView::ColumnFitting fitting;
    fitting.enabled = true;
    fitting.font.fontSize = 12;        // the default delegate's
    fitting.padding = 12;              // its 6 px each side of the text
    fitting.minWidth = kResultColumnMinWidth;
    fitting.maxWidth = kResultColumnMaxWidth;
    view.SetColumnFitting(fitting);
}

void StyleTree(const std::shared_ptr<UltraCanvasTreeView>& view) {
    UltraCanvasThemeFollow::Style(view, "style", [](UltraCanvasTreeView& tree, const UltraCanvasTheme& theme) {
        const ThemeRoles& r = theme.roles;
        tree.SetRowHeight(26);
        tree.SetLineStyle(TreeLineStyle::NoLine);
        tree.SetExpanderStyle(TreeExpanderStyle::Chevron);
        tree.SetExpanderArrowColor(r.inkMuted);
        tree.SetSelectionColor(r.accentSoft);
        tree.SetSelectionTextColor(r.ink);   // the soft accent under it: the ink reads, white would not
        tree.SetHoverColor(theme.ForThisLook(kRowHover));
        tree.SetTextColor(r.ink);
        tree.SetBackgroundColor(r.panel);
        tree.SetBorders(0.0f);
        tree.SetVerticalScrollbarStyle(ScrollbarStyle::FromTheme(theme, ScrollbarStyle::Modern()));   // the lists' slim one
    });
}

} // namespace UltraDBAdmin
