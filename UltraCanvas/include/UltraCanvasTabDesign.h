// include/UltraCanvasTabDesign.h
// The looks a tab strip can have, by name, and the control a person picks one
// with. A design is a whole look - the shape of the tabs, the strip behind
// them, what sets the open tab apart, the X, the unsaved dot and the + - in
// the theme's roles, so it is right in a light, a dark and a high contrast
// look. An application keeps the design as a setting, puts it on every strip
// it shows and offers it in its settings window:
//
//   ApplyTabDesign         one design on one strip
//   CreateTabDesignPicker  the designs as a gallery: each a small strip drawn
//                          in that design, one tab open, over its name
//   MakeTabDesignPage      a whole "Tab style" page for a settings window built
//                          with the SettingsPageKit, the gallery on it
//
// Every design sets every field it depends on, so going from one to another
// leaves nothing of the first behind. The colours are read from the theme when
// the design is put on: put it on again when the theme changes
// (UltraCanvasThemeFollow::Style does both). What an application chose for
// itself - the tabs' height and widths, the close buttons, the + and its place,
// the overflow list - is left alone.
//
// doc-check: std::shared_ptr<UltraCanvas::UltraCanvasTabbedContainer> tabStrip; std::shared_ptr<UltraCanvas::UltraCanvasContainer> page;
// doc-check: example
//   using namespace UltraCanvas;
//   static TabDesign design = TabDesign::FilledCapsule;                       // the application's setting
//   auto style = [](UltraCanvasTabbedContainer& t, const UltraCanvasTheme&) { ApplyTabDesign(t, design); };
//   UltraCanvasThemeFollow::Style(tabStrip, "design", style);                 // now, and after every change of look
//   page->AddChild(CreateTabDesignPicker("tab-design", design, [&](TabDesign picked) {
//       design = picked;
//       ApplyTabDesign(*tabStrip, design);
//   }));
//
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasTabbedContainer.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasContainer;
    class UltraCanvasGalleryPicker;

    enum class TabDesign {
        FilledCapsule,      // the open tab a capsule filled with the accent
        OutlinedCapsule,    // the open tab a light capsule with an accent outline, the others text only
        Boxes,              // every tab a box with an outline, the open one tinted and outlined in the accent
        LineBelow,          // flat tabs, a line in the accent under the open one
        LineAbove,          // flat tabs, a line in the accent over the open one
        Rounded             // rounded tabs as in a browser, the open one joined to the page
    };

    // Every design, in the order the picker shows them.
    const std::vector<TabDesign>& AllTabDesigns();
    // The word for a settings file ("filled-capsule", "line-below" ...), and
    // back; a word that names no design - a later release's - gives `fallback`.
    std::string TabDesignId(TabDesign design);
    TabDesign TabDesignFromId(const std::string& id, TabDesign fallback);
    // What a person reads for it, translated: "Filled capsule", "Line below" ...
    std::string TabDesignLabel(TabDesign design);

    // Puts the design on a strip, in the colours of the theme in force.
    void ApplyTabDesign(UltraCanvasTabbedContainer& tabs, TabDesign design);

    // How the picker's examples look: like the application's own strip.
    struct TabDesignPickerOptions {
        // How wide the picker is; two columns from about 670 on. Its height is
        // what the designs need.
        int width = 440;
        // The titles of the example's three tabs; the middle one is open.
        // Empty: "Documents", "Pictures", "Music", translated.
        std::vector<std::string> titles;
        // The third tab with the dot of a document that is not saved.
        bool showUnsavedDot = false;
    };

    // The designs to pick from, each shown by an example. `onPicked` runs when
    // a person picks another one (a click, the arrow keys), not when the
    // application sets one with SetPickedTabDesign. The examples follow the
    // theme. In a page that can be too short for it, put it into a container
    // that scrolls: a design picked with the keys is scrolled into view.
    std::shared_ptr<UltraCanvasGalleryPicker> CreateTabDesignPicker(
            const std::string& id, TabDesign current, std::function<void(TabDesign)> onPicked,
            const TabDesignPickerOptions& options = TabDesignPickerOptions());
    // A whole page for an application's settings window, in the
    // SettingsPageKit look: the title "Tab style", a line on how to read the
    // examples (and the dot, with showUnsavedDot) and the picker, both
    // options.width wide. In a window too short for the designs the page
    // scrolls.
    struct TabDesignPage {
        std::shared_ptr<UltraCanvasContainer> page;
        std::shared_ptr<UltraCanvasGalleryPicker> designs;   // for SetPickedTabDesign: "Restore defaults"
    };
    TabDesignPage MakeTabDesignPage(const std::string& id, TabDesign current, std::function<void(TabDesign)> onPicked,
                                    const TabDesignPickerOptions& options = TabDesignPickerOptions());
    void SetPickedTabDesign(UltraCanvasGalleryPicker& picker, TabDesign design);
    TabDesign GetPickedTabDesign(const UltraCanvasGalleryPicker& picker);

} // namespace UltraCanvas
