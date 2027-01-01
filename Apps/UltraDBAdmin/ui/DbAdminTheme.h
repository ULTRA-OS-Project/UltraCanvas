// Apps/UltraDBAdmin/ui/DbAdminTheme.h
// The look of UltraDBAdmin in one place: the framework theme it sets at
// start-up (the blue of its app icon for the accent, a grey ground with
// white cards on it), the icon set in media/icons/dbadmin, and the
// factories every page and dialog builds its buttons, cards and bars from,
// so a button looks the same wherever it is.
//
// Light or dark, as the host asks (the desktop's look, Appearance.conf, the
// app's own look in Appearance.UltraDBAdmin.conf, ULTRACANVAS_HOST_APPEARANCE
// for one run): main()'s provider builds AppTheme from it at start and on
// every change. The elements follow the theme (SetFollowThemeByDefault); a
// colour set here beyond the theme's own - a destructive button's red, a
// card's fill, a status line's muted ink - is kept with
// UltraCanvasThemeFollow and set again when the look changes, so an open
// window turns dark or light at once.
// Version: 0.2.1 - GrowWithText
// Version: 0.2.0 - a dark look; every colour set here follows the look (UltraCanvasThemeFollow);
//                  the styling helpers take the element's shared_ptr; MessageInk, AccentInk
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"

#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasListView;
class UltraCanvasTreeView;
}

namespace UltraDBAdmin {

// The theme the app runs in, its light or its dark look: the provider main()
// gives the application hands it the host's choice. Both keep the app's
// blue (its icon's) for the accent; the dark one is the framework's dark
// greys under it.
UltraCanvas::UltraCanvasTheme AppTheme(bool dark = false);

// An icon of media/icons/dbadmin by its name ("add", "node-table", ...).
std::string IconPath(const std::string& name);

// What a button does, which decides how it looks: Standard for most,
// Primary for the one action a bar exists for (Commit, Apply, Run, a
// dialog's OK), Danger for one that removes something.
enum class ButtonRole { Standard, Primary, Danger };

constexpr float kButtonHeight = 30.0f;

// A bar's button: its icon (an IconPath name, or "" for none) beside its
// label, as wide as both; the tooltip says what it does in full.
std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeActionButton(const std::string& id, const std::string& text,
                                                                 const std::string& icon,
                                                                 const std::string& tooltip,
                                                                 ButtonRole role = ButtonRole::Standard);

// A dialog's button, `width` wide (a minimum: a longer label grows it).
std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeDialogButton(const std::string& id, const std::string& text,
                                                                 float width, ButtonRole role = ButtonRole::Standard);

// The theme's look on a button made elsewhere, keeping its icon; styled
// again when the look changes.
void StyleButton(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button, ButtonRole role);

// A text that wraps - a note, a checkbox's label (SetLabelWrap) - as tall as
// its lines, which another language has more of, and no lower than `height`.
inline void GrowWithText(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& element, float height) {
    element->size.height = UltraCanvas::CSSLayout::Dimension::Auto();
    auto limits = element->boxConstraints.value_or(UltraCanvas::CSSLayout::BoxConstraints{});
    limits.minHeight = UltraCanvas::CSSLayout::Dimension::Px(height);
    element->boxConstraints = limits;
}

// A card on the ground: the panel colour, a hairline border, round corners.
void MakeCard(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& container);

// A thin upright line between two groups of a bar's buttons.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeBarDivider(const std::string& id);

// The theme's colours for a message: an error - and a production
// connection, a slip on which is the costly kind - in its danger red, any
// other status in its muted ink.
// Read when called: for a colour nothing keeps (a tree row's, a chart's).
UltraCanvas::Color ErrorColor();
UltraCanvas::Color StatusColor();
// The accent as text (a title, a filter in force): the deep blue on the
// light look, a light blue of the same hue on the dark, where the fill's
// blue would read too faintly.
UltraCanvas::Color AccentTextColor();

// A label's (or a field's) text in one of the three, kept through a change
// of the look; a later call replaces the earlier (a status that turns into
// an error and back).
template <class E>
void MessageInk(const std::shared_ptr<E>& element, bool error = false) {
    UltraCanvas::UltraCanvasThemeFollow::Ink(element, error ? &UltraCanvas::ThemeRoles::danger
                                                             : &UltraCanvas::ThemeRoles::inkMuted);
}
// The same for one a dialog's form holds by pointer (the dialog owns it).
template <class E>
void MessageInk(E* element, bool error = false) {
    if (element) MessageInk(std::static_pointer_cast<E>(element->shared_from_this()), error);
}
template <class E>
void AccentInk(const std::shared_ptr<E>& element) {
    UltraCanvas::UltraCanvasThemeFollow::Ink(element, &AccentTextColor);
}
// A text area's or an image's hairline frame, round-cornered.
template <class E>
void FrameLine(const std::shared_ptr<E>& element, float radius = 6.0f) {
    UltraCanvas::UltraCanvasThemeFollow::Frame(element, 1.0f, &UltraCanvas::ThemeRoles::line, radius);
}

// The lists' and the tree's colours, rows and header from the theme, set
// again when the look changes.
void StyleList(const std::shared_ptr<UltraCanvas::UltraCanvasListView>& view);
// A grid of query results (a ResultSetModel): every column as wide as its
// widest text and its title, measured by the view at the first paint after
// the rows change - not estimated from a character count - and at most
// kResultColumnMaxWidth, so one long text does not take the whole grid.
// The user's drag of a border ends the fitting.
void FitResultColumns(UltraCanvas::UltraCanvasListView& view);
void StyleTree(const std::shared_ptr<UltraCanvas::UltraCanvasTreeView>& tree);

} // namespace UltraDBAdmin
