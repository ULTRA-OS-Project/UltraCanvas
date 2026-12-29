// Apps/UltraPaint/UltraPaintAdjustPanel.cpp
// UltraPaint's Adjust panel. See UltraPaintAdjustPanel.h.
// Version: 1.2.0 - the Tint section; one MakeSliderRow behind every slider of the panel
// Version: 1.1.1 - the sliders are reached by Tab; dragging one leaves the keys with the canvas
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraPaintAdjustPanel.h"
#include "UltraPaintDialogs.h"   // UltraPaintDialogParts::LookColor, SizeButtonToText
#include "UltraPaintTools.h"     // PaintOptionWidgets::FormatValue
#include "Plugins/Charts/Engine/Charts/UltraCanvasHistogramChart.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

namespace {
    using UltraPaintDialogParts::LookColor;

    constexpr float kGap = 8.0f;            // around the panel and between its parts, as the tool cards'
    constexpr float kHeaderH = 30.0f;
    constexpr float kHistogramH = 112.0f;
    constexpr float kSwitchH = 22.0f;
    constexpr float kCaptionH = 18.0f;
    constexpr float kSliderH = 20.0f;
    constexpr float kQuickH = 28.0f;        // a one-click button
    constexpr float kFooterH = 30.0f;
    constexpr float kCurveSide = 224.0f;
    constexpr float kSectionInset = 10.0f;  // left and right of a section's controls
    constexpr float kPickerScale = 0.78f;   // Tint's colour picker: the size of the one in the Colour card
    constexpr float kScrollbarRoom = 14.0f; // right of the sections, for their scrollbar

    // The sections the panel is made of: each a title and the catalogue
    // steps it lists. A step of the catalogue named in none of them goes to
    // "more" (parameters) or to the one-click row (none).
    struct SectionPlan { const char* id; std::vector<std::string> steps; };
    const std::vector<SectionPlan>& Plan() {
        static const std::vector<SectionPlan> plan = {
            { "light",   { "brightness-contrast", "gamma" } },
            { "colour",  { "hue-saturation" } },
            { "tint",    { "tint" } },
            { "levels",  { "levels" } },
            { "curves",  { "curves" } },
            { "effects", { "posterize", "threshold", "solarize" } },
            { "alpha",   { "colour-to-alpha" } },
        };
        return plan;
    }

    // One Tr literal per text, for the catalogue (extract_ui_strings.py reads Tr sites).
    std::string SectionTitle(const std::string& id) {
        if (id == "light") return Tr("Light");
        if (id == "colour") return Tr("Colour");
        if (id == "tint") return Tr("Tint");
        if (id == "levels") return Tr("Levels");
        if (id == "curves") return Tr("Curves");
        if (id == "effects") return Tr("Effects");
        if (id == "alpha") return Tr("Colour to Alpha");
        return Tr("More");
    }

    // The short word under a one-click adjustment's icon; the filter's own
    // name is its tooltip.
    std::string QuickCaption(const PaintFilter& filter) {
        if (filter.id == "auto-contrast") return Tr("Auto");
        if (filter.id == "equalize") return Tr("Equalize");
        if (filter.id == "desaturate") return Tr("Grey");
        if (filter.id == "sepia") return Tr("Sepia");
        if (filter.id == "invert") return Tr("Invert");
        return filter.DisplayTitle();
    }

    // A slider's track as what the value does, where that can be drawn: from
    // dark to light, around the colour circle, from grey to colour.
    std::vector<GradientStop> TrackFor(const std::string& step, const std::string& param) {
        const Color dark(38, 38, 42, 255), light(244, 244, 246, 255), mid(128, 128, 130, 255);
        if (param == "Brightness" || param == "Lightness" || param == "Gamma" || param == "Level" ||
            param == "Levels" || param == "Threshold" || step == "levels") {
            return { GradientStop(0.0, dark), GradientStop(1.0, light) };
        }
        if (param == "Contrast") return { GradientStop(0.0, mid), GradientStop(0.5, Color(96, 96, 100, 255)), GradientStop(1.0, light) };
        if (param == "Hue") {
            // -180 .. +180 degrees round the circle, red at both ends and in no place twice
            return { GradientStop(0.0, Color(0, 200, 220, 255)), GradientStop(1.0 / 6, Color(60, 80, 235, 255)),
                     GradientStop(2.0 / 6, Color(220, 60, 220, 255)), GradientStop(3.0 / 6, Color(235, 60, 60, 255)),
                     GradientStop(4.0 / 6, Color(235, 215, 50, 255)), GradientStop(5.0 / 6, Color(60, 200, 80, 255)),
                     GradientStop(1.0, Color(0, 200, 220, 255)) };
        }
        if (param == "Saturation") return { GradientStop(0.0, mid), GradientStop(1.0, Color(232, 64, 90, 255)) };
        return {};
    }

    std::shared_ptr<UltraCanvasLabel> Caption(const std::string& id, const std::string& text, float height = kCaptionH) {
        auto label = CreateLabel(id, 0, 0, 0, height, text);
        label->SetFontSize(11);
        label->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
        return label;
    }

    std::shared_ptr<UltraCanvasSegmentedControl> SmallSwitch(const std::string& id, const std::vector<std::string>& items,
                                                              int selected) {
        auto sw = CreateSegmentedControl(id, 0, 0, 0, kSwitchH);
        SegmentedControlStyle st = sw->GetStyle();
        st.fontSize = 11.0f;
        st.cornerRadius = 5.0f;
        st.paddingVertical = 2;
        st.paddingHorizontal = 6;
        sw->SetStyle(st);
        if (UltraCanvasUIElement::FollowThemeByDefault()) sw->SetFollowTheme(true);   // the shape above, the look's colours
        sw->SetWidthMode(SegmentWidthMode::Equal);
        for (const auto& item : items) sw->AddSegment(item);
        sw->SetSelectedIndex(selected);
        sw->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return sw;
    }
}

// ===========================================================================
// CONSTRUCTION
// ===========================================================================

UltraPaintAdjustPanel::UltraPaintAdjustPanel(const std::string& id, float panelWidth, Host h)
    : UltraCanvasContainer(id, 0, 0, panelWidth, 0), host(std::move(h)), width(panelWidth) {
    layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    SetPadding(kGap);

    BuildHeader();
    BuildHistogram();

    // What scrolls: the one-click row and the sections. Up and down only.
    sections = CreateScrollableContainer(id + "-sections", 0, 0, 0, 0);
    ContainerStyle scrolling = sections->GetContainerStyle();
    scrolling.autoShowHorizontalScrollbar = false;
    sections->SetContainerStyle(scrolling);
    sections->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    sections->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    sections->SetPadding(0, kScrollbarRoom, 0, 0);   // the cards end where the scrollbar begins
    AddChild(sections);

    // The catalogue's steps the plan does not name: toggles to the one-click
    // row, the rest to "More".
    std::vector<std::string> planned;
    for (const SectionPlan& s : Plan()) planned.insert(planned.end(), s.steps.begin(), s.steps.end());
    std::vector<std::string> toggles, more;
    for (const std::string& step : stack.Order()) {
        const PaintFilter* filter = stack.FilterOf(step);
        if (!filter || std::find(planned.begin(), planned.end(), step) != planned.end()) continue;
        if (PaintAdjustStack::KindOf(*filter) == PaintAdjustKind::Toggle) toggles.push_back(step);
        else more.push_back(step);
    }
    if (!toggles.empty()) BuildQuickRow(toggles);

    for (const SectionPlan& planItem : Plan()) {
        const std::string sectionId = planItem.id;
        // Light and Colour open: what is reached for first. The rest folded, so the list reads at a
        // glance. The window puts the sections back as they were left (SetOpenSections).
        Section& section = AddSection(sectionId, SectionTitle(sectionId), planItem.steps,
                                      sectionId == "light" || sectionId == "colour");
        if (sectionId == "curves") { BuildCurves(section); continue; }
        if (sectionId == "tint") { BuildTint(section); continue; }
        if (sectionId == "alpha") { BuildColourToAlpha(section); continue; }
        for (const std::string& step : planItem.steps)
            if (const PaintFilter* filter = stack.FilterOf(step)) AddFilterRows(section, *filter);
    }
    if (!more.empty()) {
        Section& section = AddSection("more", SectionTitle("more"), more, false);
        for (const std::string& step : more)
            if (const PaintFilter* filter = stack.FilterOf(step)) AddFilterRows(section, *filter);
    }

    BuildFooter();
    ApplyLook();
    RefreshState();
}

void UltraPaintAdjustPanel::BuildHeader() {
    auto row = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-header", 0, 0, 0, kHeaderH);
    row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto title = CreateLabel(GetIdentifier() + "-title", 0, 0, 0, kHeaderH, Tr("Adjust"));
    title->SetFontSize(15);
    title->SetFontWeight(FontWeight::Bold);
    title->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    title->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(title);

    // Back to the colour, tool option and layer cards.
    auto back = std::make_shared<UltraCanvasButton>(GetIdentifier() + "-back", 0, 0, 84, 26, Tr("Back to Tools"));
    back->SetFontSize(11);
    back->SetTooltip(Tr("Back to the colour, tool options and layers"));
    back->onClick = [this]() { if (onClose) onClose(); };
    UltraPaintDialogParts::SizeButtonToText(back);
    row->AddChild(back);
    AddChild(row);
}

void UltraPaintAdjustPanel::BuildHistogram() {
    // A card as the sections below it: the cards' fill, hairline and corners.
    auto card = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-histogram-card", 0, 0, 0, 0);
    card->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    card->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    card->SetPadding(8);
    UltraCanvasThemeFollow::Style(card, "card", [](UltraCanvasContainer& box, const UltraCanvasTheme&) {
        const GroupBoxVisualStyle look = GroupBoxVisualStyle::SectionCard();
        box.SetBackgroundColor(look.backgroundColor);
        box.SetBorders(look.borderWidth, look.borderColor, look.cornerRadius);
    });

    // Luminosity behind red, green and blue: every channel and the overall
    // one at once. The plot alone - no axes or legend in a panel this narrow;
    // the level under the pointer still reads out.
    histogram = CreateHistogramChart(GetIdentifier() + "-histogram", 0, 0, 0, static_cast<int>(kHistogramH));
    histogram->SetCompact(true);
    histogram->SetClipEndPeaks(true);       // blown highlights must not flatten the rest to a line
    histogram->SetDisplay(HistogramDisplay::All);
    histogram->SetFillOpacity(0.38f);
    histogram->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // The chart's own theme, with the card's colours behind the plot: a
    // white plot in a dark card otherwise.
    UltraCanvasThemeFollow::Style(histogram, "chart", [](UltraCanvasHistogramChart& chart, const UltraCanvasTheme& theme) {
        ChartTheme look = theme.dark ? ChartThemes::Dark() : ChartThemes::Light();
        const GroupBoxVisualStyle card = GroupBoxVisualStyle::SectionCard();
        look.backgroundColor = card.backgroundColor;
        look.plotAreaColor = theme.dark ? theme.roles.well : Color(250, 250, 252, 255);
        chart.SetTheme(look);
        // Luminosity as the look's quiet ink: a mid grey is lost on a dark plot.
        chart.SetChannelColor(HistogramChannel::Luminosity,
                              theme.dark ? Color(196, 198, 206, 255) : Color(108, 112, 120, 255));
    });
    card->AddChild(histogram);

    // Letters for the three colours - a word each would not fit five to the
    // row in every language - with the names as the segments' tooltips.
    histogramChannels = SmallSwitch(GetIdentifier() + "-histogram-channels",
                                    { Tr("All"), "R", "G", "B", Tr("Lightness") }, 0);
    histogramChannels->SetWidthMode(SegmentWidthMode::FitContent);
    histogramChannels->SetSegmentTooltip(0, Tr("Red, green and blue over the overall lightness"));
    histogramChannels->SetSegmentTooltip(1, Tr("Red"));
    histogramChannels->SetSegmentTooltip(2, Tr("Green"));
    histogramChannels->SetSegmentTooltip(3, Tr("Blue"));
    histogramChannels->SetSegmentTooltip(4, Tr("The overall lightness of every pixel"));
    histogramChannels->onSegmentSelected = [this](int index) {
        static const HistogramDisplay displays[] = { HistogramDisplay::All, HistogramDisplay::Red, HistogramDisplay::Green,
                                                     HistogramDisplay::Blue, HistogramDisplay::Luminosity };
        if (histogram && index >= 0 && index < 5) histogram->SetDisplay(displays[index]);
    };
    card->AddChild(histogramChannels);
    AddChild(card);
}

void UltraPaintAdjustPanel::BuildQuickRow(const std::vector<std::string>& toggles) {
    // One button each, its picture beside its word, pressed while it is
    // part of the stack: a click puts it in, another takes it out. Two to a
    // line, each half the panel: room for "Automatisch" and "Invertieren",
    // which five to a line cut down to "Auto..." and "Inver...".
    quickSteps = toggles;
    quickRow = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-quick", 0, 0, 0, 0);
    quickRow->layout.SetFlexColumn().SetFlexGap(5).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    quickRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    std::shared_ptr<UltraCanvasContainer> line;
    for (size_t i = 0; i < toggles.size(); ++i) {
        const PaintFilter* filter = stack.FilterOf(toggles[i]);
        if (!filter) continue;
        auto button = std::make_shared<UltraCanvasButton>(GetIdentifier() + "-quick-" + filter->id, 0, 0, 0, kQuickH,
                                                          QuickCaption(*filter));
        if (host.menuIconPath) {
            button->SetIcon(host.menuIconPath(filter->id + ".svg"));
            button->SetIconSize(16, 16);
        }
        button->SetFontSize(11);
        button->SetPadding(2, 8);
        button->SetTooltip(filter->DisplayTitle());
        button->SetCanToggled(true);
        button->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0.0f));
        UltraCanvasThemeFollow::Style(button, "chip", [](UltraCanvasButton& b, const UltraCanvasTheme& theme) {
            ButtonStyle look = ButtonStyle::FromTheme(theme, b.GetStyle());
            look.cornerRadius = 6.0f;
            look.pressedColor = theme.roles.accent.WithAlpha(theme.dark ? 110 : 70);   // on: the accent, as a wash
            b.SetStyle(look);
            b.SetUseIconAsMask(true);                 // the menu's line icons, in the look's ink
            b.SetIconMaskColor(theme.roles.ink);
        });
        const std::string step = filter->id;
        button->onToggle = [this, step](bool on) {
            if (syncing) return;
            stack.SetOn(step, on);
            Changed();
        };
        if (!line || line->GetChildren().size() >= 2) {
            line = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-quick-line-" + std::to_string(i / 2),
                                                          0, 0, 0, kQuickH);
            line->layout.SetFlexRow().SetFlexGap(5).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            line->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            quickRow->AddChild(line);
        }
        line->AddChild(button);
        quickButtons.push_back(button);
    }
    // An odd one out keeps the width of the others: an empty half beside it.
    if (line && line->GetChildren().size() == 1) {
        auto half = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-quick-half", 0, 0, 0, kQuickH);
        half->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0.0f));
        line->AddChild(half);
    }
    sections->AddChild(quickRow);
}

UltraPaintAdjustPanel::Section& UltraPaintAdjustPanel::AddSection(const std::string& id, const std::string& title,
                                                                    const std::vector<std::string>& steps, bool expanded) {
    Section section;
    section.id = id;
    section.steps = steps;
    section.panel = CreateCollapsiblePanel(GetIdentifier() + "-" + id, title);
    section.panel->SetResizable(false);     // a list of sections, not a docked panel: no grip on its top edge
    section.panel->SetExpanded(expanded);
    section.panel->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // Rounded like the cards beside the picture, with a lower header.
    UltraCanvasThemeFollow::Style(section.panel, "section", [](UltraCanvasCollapsiblePanel& panel, const UltraCanvasTheme& theme) {
        CollapsiblePanelStyle look = CollapsiblePanelStyle::FromTheme(theme, panel.GetStyle());
        const GroupBoxVisualStyle card = GroupBoxVisualStyle::SectionCard();
        look.backgroundColor = card.backgroundColor;
        look.headerBackgroundColor = card.backgroundColor;
        look.borderColor = card.borderColor;
        look.cornerRadius = card.cornerRadius;
        look.headerHeight = 28.0f;
        look.paddingH = 8.0f;
        look.titleFont.fontSize = 12.0f;
        look.detailFont.fontSize = 11.0f;
        look.detailColor = theme.roles.accent;      // "changed"
        panel.SetStyle(look);
    });
    auto body = section.panel->GetBody();
    body->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->SetPadding(6, kSectionInset, 10, kSectionInset);

    // Its own Reset in the header, there only while the section changes something.
    const std::string sectionId = id;
    section.reset = section.panel->AddHeaderButton(GetIdentifier() + "-" + id + "-reset", Tr("Reset"),
                                                   [this, sectionId]() { ResetSection(sectionId); }, 48.0f);
    section.reset->SetFontSize(10.5f);
    section.reset->SetTooltip(Tr("Put this section back as it was"));
    section.reset->SetVisible(false);

    // Folded or unfolded by hand (or by ExpandSection): the window remembers it.
    section.panel->onExpandedChanged = [this](bool) {
        if (!restoringSections && onSectionsChanged) onSectionsChanged();
    };

    sections->AddChild(section.panel);
    sectionList.push_back(std::move(section));
    return sectionList.back();
}

UltraPaintAdjustPanel::SliderBinding UltraPaintAdjustPanel::MakeSliderRow(UltraCanvasContainer& body,
                                                                          const std::string& rowId,
                                                                          const std::string& caption,
                                                                          const PaintFilterParam& p) {
    // The caption and its value on one line, the slider under them the
    // section's whole width: long enough to set a value finely.
    auto row = std::make_shared<UltraCanvasContainer>(rowId, 0, 0, 0, kCaptionH + kSliderH);
    row->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto top = std::make_shared<UltraCanvasContainer>(rowId + "-top", 0, 0, 0, kCaptionH);
    top->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    top->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto name = Caption(rowId + "-caption", caption);
    name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    top->AddChild(name);
    auto value = CreateLabel(rowId + "-value", 0, 0, 52, kCaptionH, "");
    value->SetFontSize(11);
    value->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
    value->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    top->AddChild(value);
    row->AddChild(top);

    auto slider = CreateHorizontalSlider(rowId + "-slider", 0, 0, 100, kSliderH, p.minValue, p.maxValue);
    slider->SetStep(p.step);
    slider->SetFocusOnClick(false);   // the canvas keeps the keys
    slider->SetValue(p.value);
    slider->SetValueDisplay(SliderValueDisplay::NoDisplay);
    slider->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    row->AddChild(slider);
    body.AddChild(row);

    SliderBinding binding;
    binding.slider = slider;
    binding.value = value;
    binding.integer = p.integer;
    binding.neutral = p.value;
    ShowValue(binding, p.value);
    return binding;
}

void UltraPaintAdjustPanel::AddSliderRow(UltraCanvasContainer& body, const std::string& rowId, const std::string& caption,
                                         const std::string& step, size_t param, const PaintFilterParam& p) {
    SliderBinding binding = MakeSliderRow(body, rowId, caption, p);
    binding.step = step;
    binding.param = param;
    const std::vector<GradientStop> track = TrackFor(step, p.name);
    if (!track.empty()) binding.slider->SetTrackGradient(track);
    const size_t index = sliders.size();
    sliders.push_back(binding);

    // While it is dragged and when it is let go: the picture follows the handle.
    auto moved = [this, index](float v) {
        if (syncing) return;
        const SliderBinding& b = sliders[index];
        const float taken = b.integer ? std::round(v) : v;
        ShowValue(b, taken);
        stack.SetValue(b.step, b.param, taken);
        // An effect moved is an effect wanted: its switch goes on with it.
        if (const PaintFilter* filter = stack.FilterOf(b.step)) {
            if (PaintAdjustStack::KindOf(*filter) == PaintAdjustKind::Effect && !stack.IsOn(b.step)) {
                stack.SetOn(b.step, true);
                for (auto& sw : effectSwitches) {
                    if (sw.first != b.step) continue;
                    syncing = true;
                    sw.second->SetChecked(true);
                    syncing = false;
                }
            }
        }
        Changed();
    };
    binding.slider->onValueChanging = moved;
    binding.slider->onValueChanged = moved;
}

void UltraPaintAdjustPanel::AddFilterRows(Section& section, const PaintFilter& filter) {
    auto body = section.panel->GetBody();
    const std::string base = GetIdentifier() + "-" + filter.id;
    if (PaintAdjustStack::KindOf(filter) == PaintAdjustKind::Effect) {
        // Off until asked for: at its defaults it already changes the picture.
        auto box = std::make_shared<UltraCanvasCheckbox>(base + "-on", 0, 0, 0, kSwitchH, filter.DisplayTitle());
        box->SetFontSize(11);
        box->SetChecked(false);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        const std::string step = filter.id;
        box->onStateChanged = [this, step](CheckedState, CheckedState now) {
            if (syncing) return;
            stack.SetOn(step, now == CheckedState::Checked);
            Changed();
        };
        body->AddChild(box);
        effectSwitches.emplace_back(filter.id, box);
    }
    for (size_t i = 0; i < filter.params.size(); ++i) {
        const PaintFilterParam& p = filter.params[i];
        AddSliderRow(*body, base + "-" + std::to_string(i), p.DisplayName(), filter.id, i, p);
    }
}

void UltraPaintAdjustPanel::BuildCurves(Section& section) {
    auto body = section.panel->GetBody();
    curveChannels = SmallSwitch(GetIdentifier() + "-curve-channels", { "RGB", Tr("Red"), Tr("Green"), Tr("Blue") }, 0);
    curveChannels->onSegmentSelected = [this](int index) {
        if (curveEditor && index >= 0 && index < 4) curveEditor->SetActiveChannel(static_cast<ToneCurveChannel>(index));
    };
    body->AddChild(curveChannels);

    curveEditor = CreateCurveEditor(GetIdentifier() + "-curve", 0, 0, kCurveSide, kCurveSide);
    curveEditor->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    curveEditor->onCurveChanged = [this](const ToneCurveSet& set) {
        if (syncing) return;
        stack.curves = set;
        Changed();
    };
    body->AddChild(curveEditor);

    auto hint = Caption(GetIdentifier() + "-curve-hint", Tr("Click the line to add a point, drag it; drag a point out to remove it."),
                        32.0f);
    hint->SetWrap(TextWrap::WrapWord);
    UltraCanvasThemeFollow::Style(hint, "ink", [](UltraCanvasLabel& l, const UltraCanvasTheme&) {
        l.SetTextColor(LookColor(Color(100, 100, 110, 255), &ThemeRoles::inkMuted));
    });
    body->AddChild(hint);
}

void UltraPaintAdjustPanel::BuildTint(Section& section) {
    auto body = section.panel->GetBody();
    const std::string base = GetIdentifier() + "-tint";

    // The strength is the switch too: at 0 there is no tint.
    tintStrength = MakeSliderRow(*body, base + "-strength", Tr("Strength %"),
                                 PaintFilterParam{ "strength", 0.0f, 100.0f, static_cast<float>(stack.tint.strength), 1.0f, true });
    auto moved = [this](float v) {
        if (syncing) return;
        ShowValue(tintStrength, std::round(v));
        stack.tint.strength = static_cast<int>(std::lround(v));
        Changed();
    };
    tintStrength.slider->onValueChanging = moved;
    tintStrength.slider->onValueChanged = moved;

    // The window's colour picker is out of sight behind this panel: one of
    // the section's own, in the same look and design, for the one colour.
    const float innerWidth = width - 2 * kGap - kScrollbarRoom - 2 * kSectionInset;
    tintPicker = CreateColorPicker(base + "-colour", stack.tint.colour, 0, 0, innerWidth, 240);
    tintPicker->SetShowAlpha(false);
    tintPicker->SetShowBackgroundColor(false);
    tintPicker->SetSaveSpace(true);
    tintPicker->SetSlidersCollapsible(true, false);
    if (host.pickerDesign) tintPicker->SetWheelStyle(host.pickerDesign());
    tintPicker->SetUIScale(kPickerScale);
    tintPicker->SetAutoHeight(true);
    tintPicker->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
    auto picked = [this](const Color& c) {
        if (syncing) return;
        stack.tint.colour = Color(c.r, c.g, c.b, 255);
        // A tint is of a colour, never of a transparent one, though the
        // picker's transparent tile and its hex field can ask for that.
        if (c.a != 255) tintPicker->SetColor(stack.tint.colour, false);
        ShowTintTrack();
        // A colour picked is the tint wanted.
        if (stack.tint.strength <= 0) {
            stack.tint.strength = PaintAdjustTint::PickedStrength;
            syncing = true;
            tintStrength.slider->SetValue(static_cast<float>(stack.tint.strength));
            syncing = false;
            ShowValue(tintStrength, static_cast<float>(stack.tint.strength));
        }
        Changed();
    };
    tintPicker->onColorChanging = picked;
    tintPicker->onColorChanged = picked;
    body->AddChild(tintPicker);
    ShowTintTrack();
}

void UltraPaintAdjustPanel::ShowTintTrack() {
    if (!tintStrength.slider) return;
    tintStrength.slider->SetTrackGradient({ GradientStop(0.0, Color(128, 128, 130, 255)), GradientStop(1.0, stack.tint.colour) });
}

void UltraPaintAdjustPanel::OfferForeground() {
    // The picker's design as it was last chosen in the Colour card.
    if (tintPicker && host.pickerDesign) tintPicker->SetWheelStyle(host.pickerDesign());
    if (!host.foreground || !stack.IsNeutral(PaintAdjustStack::TintId())) return;
    const Color foreground = host.foreground();
    if (offeredForeground && *offeredForeground == foreground) return;
    offeredForeground = foreground;
    stack.tint.colour = PaintAdjustTint::ColourFor(foreground);
    SyncControls();
}

Color UltraPaintAdjustPanel::AlphaChoiceColour(int index) const {
    Color c = Colors::White;
    if (index == 1) c = Colors::Black;
    else if (index == 2 && host.foreground) c = host.foreground();
    else if (index == 3 && host.background) c = host.background();
    c.a = 255;
    return c;
}

void UltraPaintAdjustPanel::BuildColourToAlpha(Section& section) {
    auto body = section.panel->GetBody();
    const std::string base = GetIdentifier() + "-alpha";

    alphaSwitch = std::make_shared<UltraCanvasCheckbox>(base + "-on", 0, 0, 0, kSwitchH, Tr("Make a colour transparent"));
    alphaSwitch->SetFontSize(11);
    alphaSwitch->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    alphaSwitch->onStateChanged = [this](CheckedState, CheckedState now) {
        if (syncing) return;
        stack.colourToAlpha.on = now == CheckedState::Checked;
        stack.colourToAlpha.colour = AlphaChoiceColour(alphaChoice);   // the foreground as it is now
        Changed();
    };
    body->AddChild(alphaSwitch);

    auto row = std::make_shared<UltraCanvasContainer>(base + "-colour-row", 0, 0, 0, 24);
    row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto label = Caption(base + "-colour-label", Tr("Colour"), 24);
    label->size.width = CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->AddChild(label);
    alphaColour = CreateDropdown(base + "-colour", 0, 0, 120, 24);
    alphaColour->SetFontSize(11.0f);
    for (const std::string& name : { Tr("White"), Tr("Black"), Tr("Foreground colour"), Tr("Background colour") })
        alphaColour->AddItem(name);
    alphaColour->SetSelectedIndex(0, false);
    alphaColour->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    alphaColour->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (syncing) return;
        alphaChoice = std::clamp(index, 0, 3);
        stack.colourToAlpha.colour = AlphaChoiceColour(alphaChoice);
        // A colour picked is the adjustment wanted.
        if (!stack.colourToAlpha.on) {
            stack.colourToAlpha.on = true;
            syncing = true;
            alphaSwitch->SetChecked(true);
            syncing = false;
        }
        Changed();
    };
    row->AddChild(alphaColour);
    body->AddChild(row);

    struct AlphaParam { const char* key; std::string caption; float maxValue; int PaintAdjustColourToAlpha::* field; };
    const std::vector<AlphaParam> params = {
        { "tolerance", Tr("Tolerance"), 255.0f, &PaintAdjustColourToAlpha::tolerance },
        { "softness", Tr("Softness"), 255.0f, &PaintAdjustColourToAlpha::softness },
        { "transparency", Tr("Transparency %"), 100.0f, &PaintAdjustColourToAlpha::transparency },
    };
    for (const AlphaParam& a : params) {
        const PaintFilterParam p{ a.key, 0.0f, a.maxValue, static_cast<float>(stack.colourToAlpha.*(a.field)), 1.0f, true };
        const size_t index = alphaSliders.size();
        alphaSliders.push_back(MakeSliderRow(*body, base + "-" + a.key, a.caption, p));
        int PaintAdjustColourToAlpha::* field = a.field;
        auto moved = [this, index, field](float v) {
            if (syncing) return;
            ShowValue(alphaSliders[index], std::round(v));
            stack.colourToAlpha.*field = static_cast<int>(std::lround(v));
            if (stack.colourToAlpha.on) Changed();
        };
        alphaSliders[index].slider->onValueChanging = moved;
        alphaSliders[index].slider->onValueChanged = moved;
    }

    alphaDespill = std::make_shared<UltraCanvasCheckbox>(base + "-despill", 0, 0, 0, kSwitchH,
                                                         Tr("Remove colour fringe from soft edges"));
    alphaDespill->SetFontSize(11);
    alphaDespill->SetChecked(stack.colourToAlpha.despill);
    alphaDespill->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    alphaDespill->onStateChanged = [this](CheckedState, CheckedState now) {
        if (syncing) return;
        stack.colourToAlpha.despill = now == CheckedState::Checked;
        if (stack.colourToAlpha.on) Changed();
    };
    body->AddChild(alphaDespill);
}

void UltraPaintAdjustPanel::BuildFooter() {
    // What is pending, then the two buttons side by side, each half the
    // panel: a long word ("Zurücksetzen") has its room, and the status line
    // is not squeezed to "No ch..." beside them.
    summary = Caption(GetIdentifier() + "-summary", "", 16.0f);
    summary->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    UltraCanvasThemeFollow::Style(summary, "ink", [](UltraCanvasLabel& l, const UltraCanvasTheme&) {
        l.SetTextColor(LookColor(Color(90, 90, 100, 255), &ThemeRoles::inkMuted));
    });
    AddChild(summary);

    auto row = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-footer", 0, 0, 0, kFooterH);
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    resetButton = std::make_shared<UltraCanvasButton>(GetIdentifier() + "-reset", 0, 0, 72, 28, Tr("Reset"));
    resetButton->SetTooltip(Tr("Put every adjustment back and show the picture as it was"));
    resetButton->onClick = [this]() {
        stack.Reset();
        SyncControls();
        RefreshState();
        if (onReset) onReset();
    };
    resetButton->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0.0f));
    row->AddChild(resetButton);

    applyButton = std::make_shared<UltraCanvasButton>(GetIdentifier() + "-apply", 0, 0, 72, 28, Tr("Apply"));
    applyButton->SetStyle(ButtonStyles::PrimaryStyle());
    applyButton->SetTooltip(Tr("Make the adjustments part of the picture, as one step to undo"));
    applyButton->onClick = [this]() { if (onApply) onApply(); };
    applyButton->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0.0f));
    row->AddChild(applyButton);
    AddChild(row);
}

// ===========================================================================
// STATE
// ===========================================================================

void UltraPaintAdjustPanel::ShowValue(const SliderBinding& binding, float value) {
    if (!binding.value) return;
    std::string text = PaintOptionWidgets::FormatValue(value, binding.integer);
    // A value that can go either way from zero says which way it went.
    if (binding.slider && binding.slider->GetMinValue() < 0.0f && value > 0.0f) text = "+" + text;
    binding.value->SetText(text);
    // In the accent once it is off its neutral value: what was touched shows at a glance.
    const bool changed = std::fabs(value - binding.neutral) > 1e-4f;
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    binding.value->SetTextColor(changed ? theme.roles.accent : LookColor(Color(70, 70, 80, 255), &ThemeRoles::inkMuted));
    binding.value->SetFontWeight(changed ? FontWeight::Bold : FontWeight::Normal);
}

void UltraPaintAdjustPanel::Changed() {
    RefreshState();
    if (onChanged) onChanged();
}

void UltraPaintAdjustPanel::RefreshState() {
    const std::vector<std::string> changed = stack.ChangedSteps();
    for (Section& section : sectionList) {
        bool sectionChanged = false;
        for (const std::string& step : section.steps) sectionChanged = sectionChanged || !stack.IsNeutral(step);
        section.panel->SetDetail(sectionChanged ? Tr("changed") : std::string());
        if (section.reset) section.reset->SetVisible(sectionChanged);
    }
    const bool any = !changed.empty();
    if (summary) {
        summary->SetText(any ? TrN("1 adjustment", "{n} adjustments", static_cast<long long>(changed.size()))
                             : Tr("No changes"));
    }
    if (applyButton) applyButton->SetDisabled(!any);
    if (resetButton) resetButton->SetDisabled(!any);
}

void UltraPaintAdjustPanel::SyncControls() {
    syncing = true;
    for (const SliderBinding& b : sliders) {
        const float v = stack.Value(b.step, b.param);
        b.slider->SetValue(v);
        ShowValue(b, v);
    }
    for (auto& sw : effectSwitches) sw.second->SetChecked(stack.IsOn(sw.first));
    for (size_t i = 0; i < quickButtons.size() && i < quickSteps.size(); ++i)
        quickButtons[i]->SetPressed(stack.IsOn(quickSteps[i]));
    if (curveEditor) curveEditor->SetCurves(stack.curves);
    if (tintStrength.slider) {
        tintStrength.slider->SetValue(static_cast<float>(stack.tint.strength));
        ShowValue(tintStrength, static_cast<float>(stack.tint.strength));
        ShowTintTrack();
    }
    if (tintPicker) tintPicker->SetColor(stack.tint.colour, false);
    if (alphaSwitch) alphaSwitch->SetChecked(stack.colourToAlpha.on);
    if (alphaDespill) alphaDespill->SetChecked(stack.colourToAlpha.despill);
    const float alphaValues[] = { static_cast<float>(stack.colourToAlpha.tolerance),
                                  static_cast<float>(stack.colourToAlpha.softness),
                                  static_cast<float>(stack.colourToAlpha.transparency) };
    for (size_t i = 0; i < alphaSliders.size() && i < 3; ++i) {
        alphaSliders[i].slider->SetValue(alphaValues[i]);
        ShowValue(alphaSliders[i], alphaValues[i]);
    }
    syncing = false;
}

void UltraPaintAdjustPanel::ResetSection(const std::string& id) {
    for (Section& section : sectionList) {
        if (section.id != id) continue;
        for (const std::string& step : section.steps) stack.Reset(step);
    }
    SyncControls();
    Changed();
}

void UltraPaintAdjustPanel::ResetControls() {
    stack.Reset();
    SyncControls();
    RefreshState();
}

void UltraPaintAdjustPanel::ExpandSection(const std::string& sectionId) {
    for (Section& section : sectionList)
        if (section.id == sectionId) {
            section.panel->SetExpanded(true);
            // Its place is known once the panel is laid out: Arrange scrolls.
            revealSection = sectionId;
            InvalidateLayout();
        }
}

void UltraPaintAdjustPanel::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    if (revealSection.empty() || !sections || !IsVisible()) return;
    const int view = static_cast<int>(sections->GetContentArea().height);
    if (view <= 0) return;   // not laid out yet: the next pass
    for (const Section& section : sectionList) {
        if (section.id != revealSection) continue;
        const Rect2Df place = section.panel->GetBounds();
        const int top = static_cast<int>(place.y);
        const int at = sections->GetVerticalScrollPosition();
        // A section wholly in view stays where it is; any other starts at the
        // top, so a tall one is seen from its title on.
        if (top < at || top + static_cast<int>(place.height) > at + view) sections->ScrollToVertical(std::max(0, top));
    }
    revealSection.clear();
}

std::vector<std::string> UltraPaintAdjustPanel::OpenSections() const {
    std::vector<std::string> open;
    for (const Section& section : sectionList)
        if (section.panel->IsExpanded()) open.push_back(section.id);
    return open;
}

void UltraPaintAdjustPanel::SetOpenSections(const std::vector<std::string>& sectionIds) {
    restoringSections = true;
    for (Section& section : sectionList)
        section.panel->SetExpanded(std::find(sectionIds.begin(), sectionIds.end(), section.id) != sectionIds.end());
    restoringSections = false;
}

void UltraPaintAdjustPanel::SetHistogram(const ImageHistogram& shown) {
    if (histogram) histogram->SetHistogram(shown);
}

void UltraPaintAdjustPanel::SetSourceHistogram(const ImageHistogram& source) {
    if (curveEditor) curveEditor->SetHistograms(source);
}

void UltraPaintAdjustPanel::ApplyLook() {
    // The page behind the cards, as the tool cards' column has it. The
    // elements that follow the theme have followed; the styles set through
    // UltraCanvasThemeFollow run again by themselves.
    SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());
    if (sections) sections->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());
    if (applyButton) applyButton->SetStyle(ButtonStyles::PrimaryStyle());
    for (const SliderBinding& b : sliders) ShowValue(b, stack.Value(b.step, b.param));
    ShowValue(tintStrength, static_cast<float>(stack.tint.strength));
    if (tintPicker && host.pickerLook) {
        ColorPickerStyle look = host.pickerLook();
        look.uiScale = tintPicker->GetUIScale();   // the scale is part of the style
        tintPicker->SetStyle(look);
    }
}

} // namespace UltraCanvas
