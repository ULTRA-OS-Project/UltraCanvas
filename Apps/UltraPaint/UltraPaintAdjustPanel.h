// Apps/UltraPaint/UltraPaintAdjustPanel.h
// UltraPaint's Adjust panel: every adjustment of the image in one column,
// in the place of the colour, tool option and layer cards while the Adjust
// menu is chosen.
//
//   Adjust                                   [ Tools ]
//   +----------------------------------------------+
//   | histogram: luminosity behind red, green, blue |   always in view
//   | [ All | R | G | B | L ]                       |
//   +----------------------------------------------+
//   one click   [Auto] [Equalize] [Grey] [Sepia] [Invert]   toggle buttons, wrapping
//   > Light     Brightness, Contrast, Gamma
//   > Colour    Hue, Saturation, Lightness
//   > Tint      Strength, and the colour in a colour picker
//   > Levels    ...                                     the sections scroll
//   > Curves    the curve editor
//   > Effects   Posterize, Threshold, Solarize
//   > Colour to Alpha
//   3 adjustments
//   [       Reset       ] [       Apply       ]             always in view
//
// The panel holds a PaintAdjustStack and changes it; every change calls
// onChanged, and the window previews the stack on the image and feeds the
// histogram back. Apply makes the preview one undo step; Reset puts every
// control back. The sections are built from the filter catalogue, so an
// adjustment added there appears here (under More) without a line in this
// file. Every control is a framework element: sliders, switches, the curve
// editor, the histogram chart, collapsible panels.
// Version: 1.2.0 - the Tint section: a colour picker and a strength; OfferForeground, Host's
//                  pickerLook and pickerDesign
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraPaintAdjustments.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasCollapsiblePanel.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasCurveEditor.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasHistogramModel.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSlider.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraCanvasHistogramChart;

class UltraPaintAdjustPanel : public UltraCanvasContainer {
public:
    // What the panel asks of the window it is in.
    struct Host {
        std::function<std::string(const std::string& file)> menuIconPath;   // "sepia.svg" -> the 16 px icon's path
        std::function<Color()> foreground;                                  // the colours Colour to Alpha offers;
        std::function<Color()> background;                                  // Tint starts with the foreground
        std::function<ColorPickerStyle()> pickerLook;                       // Tint's picker looks as the window's own does
        std::function<ColorPickerWheelStyle()> pickerDesign;                // and has the design chosen there
    };

    UltraPaintAdjustPanel(const std::string& id, float width, Host host);

    PaintAdjustStack& Stack() { return stack; }
    const PaintAdjustStack& Stack() const { return stack; }

    std::function<void()> onChanged;   // a control changed the stack: preview it
    std::function<void()> onApply;     // Apply: make the preview one undo step
    std::function<void()> onReset;     // Reset: the stack is neutral again, the preview goes
    std::function<void()> onClose;     // back to the tools
    std::function<void()> onSectionsChanged;   // a section folded or unfolded: OpenSections() is to be remembered

    // The picture as it is shown now (the preview included): the histogram.
    void SetHistogram(const ImageHistogram& shown);
    // The picture before the adjustments: the backdrop of the curve editor.
    void SetSourceHistogram(const ImageHistogram& source);
    // The panel is about to show: Tint's colour is the foreground colour, when
    // that changed since it was last asked for. A colour picked in the panel
    // stays until then, for the next picture, and one on the picture now is
    // left alone.
    void OfferForeground();
    // Every control back to neutral, without calling onChanged or onReset:
    // after Apply, where the stack starts again on the changed picture.
    void ResetControls();
    // Unfolds a section ("light", "colour", "levels", "curves", "effects",
    // "alpha", "more"), folds nothing else, and scrolls the column to it when
    // it is not wholly in view.
    void ExpandSection(const std::string& sectionId);
    // The unfolded sections' names, in the panel's order.
    std::vector<std::string> OpenSections() const;
    // Unfolds exactly these and folds the others, without calling
    // onSectionsChanged: the panel as it was left. A name the panel does
    // not have is passed over.
    void SetOpenSections(const std::vector<std::string>& sectionIds);
    // The panel's own colours again after a change of look.
    void ApplyLook();
    // The footer and the sections' "changed" marks, from the stack.
    void RefreshState();

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

private:
    struct SliderBinding {
        std::string step;
        size_t param = 0;
        std::shared_ptr<UltraCanvasSlider> slider;
        std::shared_ptr<UltraCanvasLabel> value;
        bool integer = false;
        float neutral = 0.0f;
    };
    struct Section {
        std::string id;
        std::shared_ptr<UltraCanvasCollapsiblePanel> panel;
        std::shared_ptr<UltraCanvasButton> reset;
        std::vector<std::string> steps;
    };

    void BuildHeader();
    void BuildHistogram();
    void BuildQuickRow(const std::vector<std::string>& toggles);
    void BuildFooter();
    Section& AddSection(const std::string& id, const std::string& title, const std::vector<std::string>& steps,
                        bool expanded);
    void AddFilterRows(Section& section, const PaintFilter& filter);
    void AddSliderRow(UltraCanvasContainer& body, const std::string& rowId, const std::string& caption,
                      const std::string& step, size_t param, const PaintFilterParam& p);
    // A row of its own in `body`: the caption with the value beside it, the
    // slider under them, standing at the parameter's value. Its callbacks and
    // its step are the caller's to set.
    SliderBinding MakeSliderRow(UltraCanvasContainer& body, const std::string& rowId, const std::string& caption,
                                const PaintFilterParam& p);
    void BuildCurves(Section& section);
    void BuildTint(Section& section);
    void ShowTintTrack();                        // the strength slider's track, up to the tint's colour
    void BuildColourToAlpha(Section& section);
    void Changed();                              // RefreshState, then onChanged
    void SyncControls();                         // every control from the stack
    void ResetSection(const std::string& id);
    void ShowValue(const SliderBinding& binding, float value);
    Color AlphaChoiceColour(int index) const;

    Host host;
    float width = 300.0f;
    PaintAdjustStack stack;
    bool syncing = false;                        // SyncControls is setting controls: their callbacks stand down
    std::string revealSection;                   // the section to scroll to after the next layout; empty: none
    bool restoringSections = false;              // SetOpenSections is folding: onSectionsChanged stands down

    std::shared_ptr<UltraCanvasHistogramChart> histogram;
    std::shared_ptr<UltraCanvasSegmentedControl> histogramChannels;
    std::shared_ptr<UltraCanvasContainer> sections;      // the scrolling column
    std::shared_ptr<UltraCanvasContainer> quickRow;
    std::vector<std::shared_ptr<UltraCanvasButton>> quickButtons;
    std::vector<std::string> quickSteps;                 // a button's index -> its step
    std::vector<SliderBinding> sliders;
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvasCheckbox>>> effectSwitches;
    std::vector<Section> sectionList;
    std::shared_ptr<UltraCanvasCurveEditor> curveEditor;
    std::shared_ptr<UltraCanvasSegmentedControl> curveChannels;
    std::shared_ptr<UltraCanvasColorPicker> tintPicker;
    SliderBinding tintStrength;                          // step unused
    std::optional<Color> offeredForeground;              // the foreground colour OfferForeground last took
    std::shared_ptr<UltraCanvasCheckbox> alphaSwitch, alphaDespill;
    std::shared_ptr<UltraCanvasDropdown> alphaColour;
    std::vector<SliderBinding> alphaSliders;             // tolerance, softness, transparency (step unused)
    int alphaChoice = 0;                                 // white, black, foreground, background
    std::shared_ptr<UltraCanvasLabel> summary;
    std::shared_ptr<UltraCanvasButton> applyButton, resetButton;
};

} // namespace UltraCanvas
