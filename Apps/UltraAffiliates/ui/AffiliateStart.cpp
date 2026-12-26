// Apps/UltraAffiliates/ui/AffiliateStart.cpp
// The start page, for whoever is not signed in: what the programme is, what
// each kind of product earns, how it goes, and the way in. Every number on
// it is the store's own (GET /v1/affiliates/programme): a rate the store
// does not pay is not shown.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateWindow.h"

#include "UltraCanvasFormLayout.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>

using namespace UltraCanvas;

namespace UltraAffiliates {

namespace {
constexpr float kBannerPadding = 34.0f;
constexpr float kBannerRadius = 18.0f;
constexpr float kPictureRoom = 340.0f;      // the banner's right side, for the drawing
constexpr float kNarrow = 760.0f;           // under this width the banner has its text alone

// The banner behind the headline: a colour that runs from violet over indigo
// to teal, as the application's icon, with rising bars and the line that
// climbs over them. White text has 5:1 and more on every part of it. A
// picture, so it is the same in the light and the dark look.
class Banner : public UltraCanvasContainer {
public:
    explicit Banner(const std::string& id) : UltraCanvasContainer(id, 0, 0, 0, 0) {}

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        const Rect2Df area = GetLocalBounds();
        ctx->PushState();
        ctx->SetFillPaint(ctx->CreateLinearGradientPattern(0, 0, area.width, area.height,
                                                           {GradientStop(0.0, Color(91, 33, 182)), GradientStop(0.5, Color(55, 48, 163)), GradientStop(1.0, Color(14, 116, 144))}));
        ctx->FillRoundedRectangle(Rect2Dd(0, 0, area.width, area.height), kBannerRadius);
        if (area.width >= kNarrow) DrawRising(ctx, area);
        ctx->PopState();
        UltraCanvasContainer::Render(ctx, dirtyRect);
    }

private:
    static void DrawRising(IRenderContext* ctx, const Rect2Df& area) {
        constexpr int kBars = 5;
        constexpr double kHeights[kBars] = {0.20, 0.31, 0.40, 0.55, 0.70};
        const double left = area.width - kPictureRoom, base = area.height - kBannerPadding;
        const double step = (kPictureRoom - kBannerPadding) / kBars, wide = step * 0.62;
        std::vector<Point2Dd> tops;
        for (int i = 0; i < kBars; ++i) {
            const double height = area.height * kHeights[i], x = left + i * step;
            ctx->SetFillPaint(Color(255, 255, 255, 26 + 14 * i));
            ctx->FillRoundedRectangle(Rect2Dd(x, base - height, wide, height), 7);
            tops.emplace_back(x + wide / 2, base - height - 18);
        }
        const Color gold(251, 191, 36);
        ctx->SetStrokePaint(gold);
        ctx->SetStrokeWidth(4);
        for (size_t i = 1; i < tops.size(); ++i) ctx->DrawLine(tops[i - 1], tops[i]);
        ctx->SetFillPaint(gold);
        for (size_t i = 0; i < tops.size(); ++i) ctx->FillCircle(tops[i], i + 1 == tops.size() ? 11 : 6);
    }
};

std::shared_ptr<UltraCanvasLabel> BannerText(const std::string& id, const std::string& text, float size, FontWeight weight, const Color& colour) {
    auto label = Ui::MakeWrapped(id, text, size, LabelVariant::Body, weight);
    label->SetFollowTheme(false);
    label->SetTextColor(colour);
    return label;
}

std::shared_ptr<UltraCanvasButton> BannerButton(const std::string& id, const std::string& text, float minWidth, bool filled) {
    auto button = Ui::MakePill(id, text, minWidth);
    button->SetFollowTheme(false);
    ButtonStyle style = button->GetStyle();
    style.fontStyle.fontSize = 15.0f;
    style.fontStyle.fontWeight = FontWeight::Bold;
    button->SetStyle(style);
    button->SetCornerRadius(10);
    button->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(42));
    if (filled) {
        button->SetColors(Colors::White, Color(237, 233, 254), Color(221, 214, 254), Colors::White);
        button->SetTextColors(Color(67, 24, 145));
    } else {
        button->SetColors(Color(255, 255, 255, 36), Color(255, 255, 255, 64), Color(255, 255, 255, 88), Color(255, 255, 255, 36));
        button->SetTextColors(Colors::White);
    }
    return button;
}

// What one kind of product earns: its picture, the share large, and what to do for it.
std::shared_ptr<UltraCanvasCard> RateCard(const std::string& kind, const std::string& percent, const std::string& title, const std::string& text, const Color& colour) {
    const std::string id = "uaRate_" + kind;
    auto card = CreateCard(id, "", "");
    CardStyle look = CardStyle::FromTheme();
    look.padding = 20.0f;
    look.cornerRadius = 16.0f;
    card->SetStyle(look);
    card->SetAccessibleName(title + ", " + percent);
    card->GetContent()->layout.SetFlexGap(6);

    auto head = Ui::MakeRow(id + "Head", 60);
    auto picture = std::make_shared<UltraCanvasImageElement>(id + "Picture", 0, 0, 56, 56);
    picture->LoadFromFile(NormalizePath(GetResourcesDir() + "media/icons/ultraaffiliates/" + kind + ".svg"));
    picture->SetFitMode(ImageFitMode::Contain);
    picture->layoutItem.SetFlexShrink(0);
    head->AddChild(picture);
    head->AddStretchSpacer(1);
    auto share = Ui::MakeLine(id + "Share", percent, 40.0f, LabelVariant::Heading, FontWeight::Bold);
    share->size.width = CSSLayout::Dimension::Auto();
    share->layoutItem.SetFlexShrink(0);
    share->SetFollowTheme(false);
    share->SetTextColor(colour);
    head->AddChild(share);
    card->AddContent(head);
    card->AddContent(Ui::MakeWrapped(id + "Title", title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    card->AddContent(Ui::MakeWrapped(id + "Text", text, Ui::SizeBody()));
    return Ui::Grow(card);
}

// One of the three steps: its number, what it is, and a sentence on it.
std::shared_ptr<UltraCanvasContainer> Step(int number, const std::string& title, const std::string& text) {
    const std::string id = "uaStep" + std::to_string(number);
    auto step = Ui::MakeRow(id);
    step->size.height = CSSLayout::Dimension::Auto();
    step->layout.SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    auto mark = CreateBadge(id + "Number", 0, 0, UltraLocalisation::FormatInteger(number), BadgeVariant::Primary);
    mark->layoutItem.SetFlexShrink(0);
    step->AddChild(mark);
    auto words = Ui::Grow(Ui::MakeColumn(id + "Words", 3));
    words->AddChild(Ui::MakeWrapped(id + "Title", title, Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    words->AddChild(Ui::MakeWrapped(id + "Text", text, Ui::SizeBody(), LabelVariant::Muted));
    step->AddChild(words);
    return Ui::Grow(step);
}

std::shared_ptr<UltraCanvasContainer> Beside(const std::string& id, float gap) {
    auto row = Ui::MakeRow(id);
    row->size.height = CSSLayout::Dimension::Auto();
    row->layout.SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    return row;
}
} // namespace

void AffiliateWindow::BuildWelcome() {
    UltraCanvasContainer& pane = NewPane("");
    const Programme& p = *programme_;
    const bool dark = UltraCanvasTheme::Current().dark;

    // ----- the banner -----
    auto banner = std::make_shared<Banner>("uaBanner");
    DisableScrollbars(banner);
    banner->SetPadding(kBannerPadding);
    banner->layout.SetFlexColumn().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    banner->size.height = CSSLayout::Dimension::Auto();
    banner->layoutItem.SetFlexShrink(0);
    const Color white = Colors::White, soft(226, 232, 255);
    for (const auto& label : {BannerText("uaHeadline", Tr("Earn with the ULTRA OS Ecosystem"), 32.0f, FontWeight::Bold, white),
                              BannerText("uaPromise", Tr("Join and start making money: share a link, and when somebody buys through it, a share of the price is yours."), 16.0f,
                                         FontWeight::Normal, soft)}) {
        CSSLayout::BoxConstraints limits = label->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.maxWidth = CSSLayout::Dimension::Px(620);
        label->boxConstraints = limits;
        label->size.width = CSSLayout::Dimension::Pct(66);
        banner->AddChild(label);
    }
    auto ways = Ui::MakeRow("uaWaysIn", 50);
    auto join = BannerButton("uaJoinNow", Tr("Join now"), 150, true);
    join->onClick = [this]() { StartSignIn(UltraAccount::SignInStart::ChooseAccount); };
    ways->AddChild(join);
    auto create = BannerButton("uaCreate", Tr("Create an account"), 170, false);
    create->onClick = [this]() { StartSignIn(UltraAccount::SignInStart::CreateAccount); };
    ways->AddChild(create);
    banner->AddChild(ways);
    banner->AddChild(BannerText("uaFree", Tr("Free, with the UltraAccount of every ULTRA OS application."), Ui::SizeSmall(), FontWeight::Normal, soft));
    pane.AddChild(banner);

    // ----- what each kind of product earns -----
    auto rates = Beside("uaRates", 14);
    if (!p.ownHardwarePercent.empty()) {
        const std::string percent = PercentText(p.ownHardwarePercent);
        rates->AddChild(RateCard("hardware", percent, Tr("ULTRA OS hardware"), TrF("Promote ULTRA OS hardware and earn {0} on all sales.", percent),
                                 dark ? Color(110, 176, 255) : Color(29, 78, 216)));
    }
    if (!p.ownSoftwarePercent.empty()) {
        const std::string percent = PercentText(p.ownSoftwarePercent);
        rates->AddChild(RateCard("software", percent, Tr("ULTRA OS software"), TrF("Promote ULTRA OS software and earn {0} on all sales.", percent),
                                 dark ? Color(190, 150, 255) : Color(109, 40, 217)));
    }
    const std::string percent = PercentText(p.basePercent);
    rates->AddChild(RateCard("products", percent, p.ownHardwarePercent.empty() && p.ownSoftwarePercent.empty() ? Tr("Every product") : Tr("Other products"),
                             TrF("Promote what others sell in the store and earn {0} - more where the publisher adds to it.", percent),
                             dark ? Color(61, 214, 172) : Color(13, 122, 104)));
    pane.AddChild(rates);

    // ----- how it goes -----
    double minimum = 0;
    TryParseFloat(p.payoutMinimum, minimum);
    auto how = Ui::MakeSection("uaHow", Tr("How it works"));
    auto steps = Beside("uaSteps", 24);
    steps->AddChild(Step(1, Tr("Join"), Tr("Sign in with your UltraAccount and fill in a short application. The store checks once who you are.")));
    steps->AddChild(Step(2, Tr("Share"), TrF("Make links and QR codes for every product. A link counts for {0} after somebody followed it.", DaysText(p.linkDays))));
    steps->AddChild(Step(3, Tr("Get paid"), TrF("A sale is yours for good after {0}. The store pays every month, from a balance of {1} on.", DaysText(p.approvalDays),
                                                UltraLocalisation::FormatNumber(minimum, 2))));
    how->AddContent(steps);
    pane.AddChild(how);

    std::string more = TrF("Bring in other affiliates, and you earn {0} of what they earn, on top of it.", PercentText(p.superPercent));
    std::string small = Tr("All shares are of the price without VAT and delivery.");
    double held = 0;
    if (TryParseFloat(p.holdbackPercent, held) && held > 0)
        small += " " + TrF("{0} of each commission is held back for {1} months, for refunds.", PercentText(p.holdbackPercent), p.holdbackMonths);
    pane.AddChild(Ui::MakeWrapped("uaMore", more, Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    pane.AddChild(Ui::MakeWrapped("uaSmallPrint", small, Ui::SizeSmall(), LabelVariant::Muted));
}

} // namespace UltraAffiliates
