// core/UltraCanvasDriveCard.cpp
// One drive as a card. See UltraCanvasDriveCard.h.
// Author: UltraCanvas Framework

#include "UltraCanvasDriveCard.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "Plugins/Charts/UltraCanvasPieChart.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace UltraCanvas {

    namespace {
        constexpr int kLineHeight = 18;

        std::string CardIconPath(const std::string& file) {
            return NormalizePath(GetResourcesDir() + "media/icons/" + file);
        }

        // Line art is drawn as a mask in the text colour, so it reads on a
        // dark card as on a light one; a bitmap such as drive.png would turn
        // into a black square and keeps its own colours.
        bool IsLineArt(const std::string& file) {
            return file.size() >= 4 && file.compare(file.size() - 4, 4, ".svg") == 0;
        }

        // These three read on a light and a dark ground alike; the free part
        // of the ring is the theme's line colour.
        Color UsedColor(double percent) {
            if (percent >= 90.0) return Color(198, 60, 60, 255);
            if (percent >= 75.0) return Color(214, 152, 46, 255);
            return Color(70, 150, 96, 255);
        }

        std::string BytesText(uint64_t bytes) {
            return UltraLocalisation::FormatFileSize(bytes, 1);
        }

        // The pie chart answers a press only on a slice (onSliceClick), and
        // the card wants every press on it: a click on the "used" part of the
        // ring was reported to do nothing on Windows while the "free" part
        // opened the drive. Any left press on the chart is the drive's;
        // hovering still shows the slices' sizes.
        class DriveRing : public UltraCanvasPieChartElement {
        public:
            using UltraCanvasPieChartElement::UltraCanvasPieChartElement;
            std::function<void()> onPress;
            bool OnEvent(const UCEvent& event) override {
                if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Left &&
                    IsVisible() && !IsDisabled() && onPress) {
                    onPress();
                    return true;
                }
                // A right press is the card's: it goes up to the card, which
                // opens the drive's menu, instead of to the chart.
                if ((event.type == UCEventType::MouseDown || event.type == UCEventType::MouseUp) &&
                    event.button == UCMouseButton::Right)
                    return false;
                return UltraCanvasPieChartElement::OnEvent(event);
            }
        };
    } // namespace

    UltraCanvasDriveCard::UltraCanvasDriveCard(const std::string& identifier)
            : UltraCanvasContainer(identifier, -1, -1, kCardWidth, kCardHeight) {
        const bool follows = GetFollowTheme();
        {
            // The card never scrolls; the page it is on does.
            ContainerStyle still = GetContainerStyle();
            still.autoShowScrollbars = false;
            still.forceShowVerticalScrollbar = false;
            still.forceShowHorizontalScrollbar = false;
            SetContainerStyle(still);
        }
        layout.SetFlexColumn().SetFlexGap(2)
              .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        layoutItem.SetFlexGrow(0).SetFlexShrink(0);

        // Used against free, as a ring with the percentage in its hole. No
        // slice labels - the lines under it say the numbers.
        auto chart = std::make_shared<DriveRing>(identifier + "-pie", 0, 0, kRingSize, kRingSize);
        chart->SetDonutMode(true);
        chart->SetInnerRadius(0.52f);
        chart->SetLabelPosition(LabelPosition::NoLabels);
        chart->SetBorderWidth(2.0f);
        chart->SetCenterFont("Arial", 15.0f, FontWeight::Bold);
        chart->SetTooltipsEnabled(true);
        chart->SetValueFormatter([](double v) {
            return BytesText(static_cast<uint64_t>(v < 0.0 ? 0.0 : v));
        });
        chart->SetEnableSelection(false);
        chart->SetEnableZoom(false);
        chart->SetEnablePan(false);
        chart->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // A click anywhere on the chart opens the drive, like the button under
        // it - the ring, its hole and the corners around it alike.
        chart->onPress = [this]() { Open(); };
        ring = chart;
        AddChild(ring);

        // In the ring's place when there is no size: what the drive is, in the
        // theme's muted ink so the black line icons read on a dark page too.
        // Hidden is out of the layout, so the card keeps one picture's height.
        symbol = CreateImageElement(identifier + "-symbol", kRingSize, kRingSize);
        symbol->SetFitMode(ImageFitMode::Contain);
        symbol->SetClickable(true);
        symbol->onClick = [this]() { Open(); };
        symbol->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        symbol->SetVisible(false);
        AddChild(symbol);

        openButton = std::make_shared<UltraCanvasButton>(identifier + "-open", 0, 0, 0, 28, "");
        openButton->SetIconPosition(ButtonIconPosition::Left);
        openButton->SetIconSpacing(5);
        // A click leaves the keyboard where it was; Tab still reaches it.
        openButton->SetFocusOnClick(false);
        openButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        openButton->SetOnClick([this]() { Open(); });
        AddChild(openButton);

        const auto line = [&](const std::string& id) {
            auto label = std::make_shared<UltraCanvasLabel>(identifier + id, 0, 0, kCardWidth,
                                                            kLineHeight, "");
            label->SetAlignment(TextAlignment::Center);
            label->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            AddChild(label);
            return label;
        };
        usageLabel = line("-usage");
        spaceLabel = line("-space");
        footnoteLabel = line("-mount");

        SetFontSize(static_cast<float>(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body)));
        SetDriveIcon("drive.png");
        SetSymbol("drive.png");
        ShowPending();
        // In the current theme's colours whether or not the application's
        // elements follow it.
        ApplyCardLook(UltraCanvasTheme::Current());
        if (follows) SetFollowTheme(true);
    }

    void UltraCanvasDriveCard::SetDrive(const std::string& path, const std::string& name) {
        drivePath = path;
        driveName = name;
        openButton->SetText(name);
        footnoteLabel->SetText(path);
    }

    void UltraCanvasDriveCard::SetFootnote(const std::string& text) {
        footnoteLabel->SetText(text);
    }

    void UltraCanvasDriveCard::SetDriveIcon(const std::string& iconFile) {
        openButton->SetIcon(CardIconPath(iconFile));
        openButton->SetIconSize(15, 15);
        openButton->SetUseIconAsMask(IsLineArt(iconFile));
    }

    void UltraCanvasDriveCard::SetSymbol(const std::string& iconFile, bool halfSize) {
        const int side = halfSize ? kRingSize / 2 : kRingSize;
        symbol->LoadFromFile(CardIconPath(iconFile));
        symbol->size.width = CSSLayout::Dimension::Px(static_cast<float>(side));
        symbol->size.height = CSSLayout::Dimension::Px(static_cast<float>(side));
        // The margins keep the card's lines level with its neighbours'.
        symbol->SetMargin(static_cast<float>(kRingSize - side) / 2.0f, 0.0f);
    }

    void UltraCanvasDriveCard::SetFontSize(float size) {
        openButton->SetFontSize(size);
        for (auto& label : {usageLabel, spaceLabel, footnoteLabel}) label->SetFontSize(size);
    }

    void UltraCanvasDriveCard::ShowRing(bool shown) {
        ring->SetVisible(shown);
        symbol->SetVisible(!shown);
        FillRing(UltraCanvasTheme::Current());
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasDriveCard::SetSpace(const VolumeSpace& read) {
        if (!read.known || read.totalBytes == 0) {
            ShowPending();
            return;
        }
        space = read;
        usageLabel->SetText(TrF("{0}% used", std::lround(VolumeUsedPercent(space))));
        spaceLabel->SetText(TrF("{0} free of {1}", BytesText(space.freeBytes),
                                BytesText(space.totalBytes)));
        ShowRing(true);
    }

    void UltraCanvasDriveCard::ShowPending() {
        space = VolumeSpace();
        usageLabel->SetText("");
        spaceLabel->SetText(Tr("Size not available"));
        ShowRing(true);
    }

    void UltraCanvasDriveCard::ShowNoSize(const std::string& usage) {
        ShowNoSize(usage, Tr("Size not available"));
    }

    void UltraCanvasDriveCard::ShowNoSize(const std::string& usage, const std::string& note) {
        space = VolumeSpace();
        usageLabel->SetText(usage);
        spaceLabel->SetText(note);
        ShowRing(false);
    }

    bool UltraCanvasDriveCard::IsRingShown() const { return ring->IsVisible(); }
    std::string UltraCanvasDriveCard::GetUsageText() const { return usageLabel->GetText(); }
    std::string UltraCanvasDriveCard::GetSpaceText() const { return spaceLabel->GetText(); }

    void UltraCanvasDriveCard::FillRing(const UltraCanvasTheme& theme) {
        std::vector<ChartDataPoint> slices;
        if (space.known) {
            const double used = static_cast<double>(VolumeUsedBytes(space));
            const double free = static_cast<double>(space.freeBytes);
            const double percent = VolumeUsedPercent(space);
            // A slice of nothing is left out: the chart would still draw its
            // border as a hairline across the ring.
            if (used > 0.0)
                slices.emplace_back(1, used, 0, TrC("drive space", "Used"), used, UsedColor(percent));
            if (free > 0.0)
                slices.emplace_back(2, free, 0, TrC("drive space", "Free"), free, theme.roles.line);
            char number[16];
            std::snprintf(number, sizeof number, "%.0f%%", percent);
            ring->SetCenterKPI(number, TrC("drive space", "used"));
        } else {
            slices.emplace_back(1, 1.0, 0, Tr("Size not available"), 1.0, theme.roles.line);
            ring->SetCenterKPI(Tr("n/a"), "");
        }
        auto data = std::make_shared<ChartDataVector>();
        data->LoadFromArray(slices);
        ring->SetDataSource(data);
        ring->RequestRedraw();
    }

    void UltraCanvasDriveCard::ApplyCardLook(const UltraCanvasTheme& theme) {
        if (!ring) return;   // the base constructor's own ApplyTheme
        const ThemeRoles& r = theme.roles;
        ring->SetBorderColor(r.panel);
        ring->SetCenterTextColor(r.ink);
        symbol->SetMaskColor(r.inkMuted);
        openButton->SetColors(r.raised, r.hover, r.pressed, r.panel);
        openButton->SetTextColors(r.ink, r.ink, r.ink, r.inkFaint);
        openButton->SetBorder(1.0f, r.line);
        usageLabel->SetTextColor(r.ink);
        spaceLabel->SetTextColor(r.inkMuted);
        footnoteLabel->SetTextColor(r.inkFaint);
        FillRing(theme);
    }

    void UltraCanvasDriveCard::ApplyTheme(const UltraCanvasTheme& theme) {
        UltraCanvasContainer::ApplyTheme(theme);
        ApplyCardLook(theme);
    }

    void UltraCanvasDriveCard::OnThemeChanged(const UltraCanvasTheme& theme) {
        // The container restyles its children after itself; the card's colours
        // for them go on last.
        UltraCanvasContainer::OnThemeChanged(theme);
        if (GetFollowTheme()) ApplyCardLook(theme);
    }

    bool UltraCanvasDriveCard::OnEvent(const UCEvent& event) {
        // None of the card's parts keeps a right press it has no menu for, so
        // one anywhere on the card arrives here.
        if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Right &&
            IsVisible() && !IsDisabled() && onContextMenu) {
            onContextMenu(event);
            return true;
        }
        return UltraCanvasContainer::OnEvent(event);
    }

} // namespace UltraCanvas
