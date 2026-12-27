// Apps/UltraStore/ui/StoreAds.cpp
// The advertisements among the store's pages (UltraAds): the Sponsored tiles
// of Discover, of a search's results, of a category's list and of an app
// page. A page says where it has room (OfferAdSlot); what goes there is
// asked of the service the catalog names, on a thread, without saying who
// asks (Promote.h).
//
// Every tile says *Sponsored* above its card, has "Why this ad?" beside it -
// the service's page that names who pays and what was matched - and "Hide
// this ad", which is remembered on this machine alone. An app's
// advertisement is the app's own card; a direct ad is a picture, a headline,
// a line and the website it leads to, opened in the browser.
//
// The rest of a page is as it would be without them: they are asked for
// after the page is there, and take no result's place.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreWindow.h"

#include "StoreCards.h"
#include "StoreTheme.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <thread>

using namespace UltraCanvas;

namespace UltraStore::Ui {

namespace {

constexpr unsigned int kStandstillMs = 500;                 // a page or a word asked for once it stands still
constexpr auto kAnswerLasts = std::chrono::minutes(10);     // then the place is asked for again
constexpr int kOftenEnough = 6;                             // showings of a campaign in one run; the service then leaves it out
constexpr auto kArmed = std::chrono::milliseconds(700);     // a tile that has just come in is no target yet

// The tile: a column that says when it was first on the screen. A
// container draws only the children in its view, so the first drawing is it.
class AdTile : public UltraCanvasContainer {
public:
    explicit AdTile(const std::string& id) : UltraCanvasContainer(id) {
        ContainerStyle none;
        none.autoShowScrollbars = false;
        SetContainerStyle(none);
        layout.SetFlexColumn().SetFlexGap(Theme::Px(6.0f)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    std::function<void()> onSeen;
    // A click on the way to what was in this place a moment ago is not one on the advertisement.
    bool Armed() const { return seen_ && std::chrono::steady_clock::now() - at_ >= kArmed; }
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        UltraCanvasContainer::Render(ctx, dirtyRect);
        if (seen_) return;
        seen_ = true;
        at_ = std::chrono::steady_clock::now();
        if (onSeen) onSeen();
    }

private:
    bool seen_ = false;
    std::chrono::steady_clock::time_point at_{};
};

std::shared_ptr<UltraCanvasButton> SmallLink(const std::string& id, const std::string& text) {
    auto b = Theme::Button(id, text, 40, Theme::ButtonKind::Ghost, 26.0f);
    ButtonStyle style = b->GetStyle();
    style.fontSize = Theme::Pt(12.0f);
    b->SetStyle(style);
    b->SetPadding(0.0f, Theme::Px(8.0f));
    b->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(Theme::Px(26.0f)));
    return b;
}

} // namespace

// ===========================================================================
// Where, and what
// ===========================================================================

void StoreWindow::ClearAdSlots(const std::string& page) {
    adSlots_.erase(std::remove_if(adSlots_.begin(), adSlots_.end(), [&](const AdSlot& s) { return s.page == page; }), adSlots_.end());
}

void StoreWindow::OfferAdSlot(const std::string& page, AdQuestion question, const std::shared_ptr<UltraCanvasContainer>& grid,
                              const std::shared_ptr<UltraCanvasContainer>& around, std::set<std::string> listed) {
    if (!catalog_ || catalog_->promoteUrl.empty() || !grid) return;
    question.os = OSName(platform_.target.os);
    AdSlot slot;
    slot.page = page;
    slot.question = std::move(question);
    slot.question.listed.assign(listed.begin(), listed.end());
    slot.listed = std::move(listed);
    slot.grid = grid;
    slot.around = around;
    // A page built again shows what it showed.
    const auto known = adAnswers_.find(slot.question.Key());
    if (known != adAnswers_.end() && !known->second.asking && std::chrono::steady_clock::now() - known->second.at < kAnswerLasts) FillAdSlot(slot, known->second);
    adSlots_.push_back(std::move(slot));
    if (page == currentPage_) ServeAds();
}

void StoreWindow::ServeAds() {
    if (adTimer_ != InvalidTimerId) app_.StopTimer(adTimer_);
    adTimer_ = InvalidTimerId;
    const bool waiting = std::any_of(adSlots_.begin(), adSlots_.end(), [&](const AdSlot& s) { return !s.filled && s.page == currentPage_; });
    if (!waiting) return;
    adTimer_ = app_.StartTimer(kStandstillMs, false, [this](TimerId) {
        adTimer_ = InvalidTimerId;
        ServeAdsNow();
    });
}

void StoreWindow::StopAds() {
    if (adTimer_ != InvalidTimerId) app_.StopTimer(adTimer_);
    adTimer_ = InvalidTimerId;
    adSlots_.clear();
}

void StoreWindow::ServeAdsNow() {
    if (!catalog_ || catalog_->promoteUrl.empty()) return;
    const auto now = std::chrono::steady_clock::now();
    for (AdSlot& slot : adSlots_) {
        if (slot.filled || slot.page != currentPage_ || slot.grid.expired()) continue;
        const std::string key = slot.question.Key();
        AdAnswer& answer = adAnswers_[key];
        if (answer.asking) continue;
        if (answer.at.time_since_epoch().count() != 0 && now - answer.at < kAnswerLasts) { FillAdSlot(slot, answer); continue; }
        answer.asking = true;
        AdQuestion question = slot.question;
        for (const auto& [campaign, times] : adsShown_) if (times >= kOftenEnough) question.seen.push_back(campaign);
        std::weak_ptr<int> token = alive_;
        std::thread([this, token, url = catalog_->promoteUrl, question = std::move(question), key]() {
            // No token of the account: the question does not say who asks.
            auto ads = AskForAds(url, question, UltraNetHttpCall());
            if (!token.lock()) return;
            app_.PostToUIThread([this, token, key, ads = std::move(ads)]() {
                if (!token.lock()) return;
                const auto at = std::chrono::steady_clock::now();
                for (auto it = adAnswers_.begin(); it != adAnswers_.end();) {
                    if (it->first != key && !it->second.asking && at - it->second.at >= kAnswerLasts) it = adAnswers_.erase(it);
                    else ++it;
                }
                AdAnswer& answered = adAnswers_[key];
                answered.asking = false;
                answered.at = at;
                answered.ads = ads ? ads.Value() : std::vector<Advertisement>{};   // no answer: a page without advertisements
                for (AdSlot& waiting : adSlots_) if (!waiting.filled && waiting.question.Key() == key) FillAdSlot(waiting, answered);
            });
        }).detach();
    }
}

void StoreWindow::FillAdSlot(AdSlot& slot, const AdAnswer& answer) {
    auto grid = slot.grid.lock();
    if (!grid) return;
    slot.filled = true;
    for (const Advertisement& ad : answer.ads) {
        if (settings_.IsHiddenAd(ad.campaign) || slot.listed.count(ad.app)) continue;
        auto tile = MakeAdTile(ad, "usAd" + std::to_string(adTiles_++));
        if (!tile) continue;
        tile->layoutItem.SetFlexOrder(-1);   // before the results
        grid->AddChild(tile);
        slot.tiles.emplace_back(ad.campaign, tile);
    }
    if (slot.tiles.empty()) return;
    if (auto around = slot.around.lock()) around->SetVisible(true);
    grid->InvalidateLayout();
    grid->RequestRedraw();
}

// ===========================================================================
// A tile
// ===========================================================================

std::shared_ptr<UltraCanvasContainer> StoreWindow::MakeAdTile(const Advertisement& ad, const std::string& id) {
    auto tile = Theme::Pin(std::make_shared<AdTile>(id));
    std::weak_ptr<AdTile> weak = tile;
    const auto clicked = [this, weak, ad]() {
        const auto on = weak.lock();
        if (!on || !on->Armed()) return false;
        AdClicked(ad);
        return true;
    };

    std::shared_ptr<UltraCanvasCard> card;
    if (!ad.Direct()) {
        // The catalog's own entry, or nothing: an app that is not in the
        // person's catalog, does not run here, or is theirs already is no
        // use as an advertisement.
        const Component* app = catalog_->FindApp(ad.app);
        if (!app || Bought(app->id)) return nullptr;
        const AppListing listing = ListingFor(*catalog_, *app, platform_, installed_, channel_);
        if (listing.Installed() || !listing.Available()) return nullptr;
        card = MakeAppCard(listing, id + ".card", clicked);
    } else {
        card = Theme::Pin(CreateCard(id + ".card", ad.headline, Tr("Direct ad")));
        CardLook(card, []() { return CardStyleFor(); });
        if (!ad.pictureUrl.empty()) {
            // The picture is 1200 x 440 at its best size.
            auto picture = MakePicture(id + ".picture", ad.pictureUrl, Theme::kCardWidth - 2 * Theme::kCardPadding, 96.0f);
            picture->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(Theme::Px(96.0f)));
            picture->SetFitMode(ImageFitMode::Cover);
            card->AddContent(picture);
        }
        if (!ad.text.empty()) card->AddContent(Theme::Text(id + ".text", ad.text, 14.0f, FontWeight::Normal, Theme::TextBody));
        auto domain = Theme::Caption(id + ".domain", ad.domain);
        domain->SetWrap(TextWrap::WrapNone);
        domain->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        card->AddAction(domain);
        auto visit = Theme::Button(id + ".visit", Tr("Visit website"), 88, Theme::ButtonKind::Secondary);
        visit->SetPadding(0.0f, Theme::Px(16.0f));
        visit->onClick = [clicked]() { clicked(); };
        card->AddAction(visit);
        card->SetClickable(true);
        card->onClick = [clicked]() { clicked(); };
    }
    // The grid sizes the tile; the card fills it, as tall as its neighbours.
    card->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    card->boxConstraints.reset();
    card->layoutItem.SetFlexGrow(1).SetFlexShrink(0);

    // The mark is never shortened: where the links beside it are long (a
    // translation, a narrow tile) they go to a line of their own.
    auto head = Theme::Row(id + ".head", 4.0f, true);
    auto mark = Theme::Text(id + ".mark", Tr("Sponsored"), 12.0f, FontWeight::Bold, Theme::TextSecondary);
    mark->SetWrap(TextWrap::WrapNone);
    mark->layoutItem.SetFlexGrow(1).SetFlexShrink(0);
    head->AddChild(mark);
    auto why = SmallLink(id + ".why", Tr("Why this ad?"));
    why->SetTooltip(TrF("Paid for by {0}", ad.payer));
    why->onClick = [url = ad.whyUrl]() { OpenURL(url); };
    head->AddChild(why);
    auto hide = SmallLink(id + ".hide", Tr("Hide this ad"));
    hide->onClick = [this, campaign = ad.campaign]() {
        // The tile goes with its button, so not from within the click.
        std::weak_ptr<int> token = alive_;
        app_.PostToUIThread([this, token, campaign]() { if (token.lock()) HideAd(campaign); });
    };
    head->AddChild(hide);
    tile->AddChild(head);
    tile->AddChild(card);
    GridTile(tile, Theme::kCardWidth, Theme::kCardWidth * 1.4f);

    tile->onSeen = [this, token = ad.token, campaign = ad.campaign]() {
        if (!adsTold_.insert(token).second) return;   // the same one, on a page built again
        ++adsShown_[campaign];
        TellAds({{token, AdEvent::Shown}});
    };
    return tile;
}

// ===========================================================================
// What became of it
// ===========================================================================

void StoreWindow::AdClicked(const Advertisement& ad) {
    if (ad.Direct()) {
        OpenURL(ad.openUrl);   // the service counts it on the way
        return;
    }
    settings_.RememberAdClick({ad.token, ad.app, Today()}, Today());
    settings_.Save();
    TellAds({{ad.token, AdEvent::Clicked}});
}

void StoreWindow::AdInstalled(const std::string& appId) {
    const std::string token = settings_.AdClickFor(appId, Today());
    if (!token.empty()) TellAds({{token, AdEvent::Installed}});
}

void StoreWindow::HideAd(int64_t campaign) {
    settings_.HideAd(campaign);
    settings_.Save();
    for (AdSlot& slot : adSlots_) {
        auto grid = slot.grid.lock();
        bool any = false;
        for (auto it = slot.tiles.begin(); it != slot.tiles.end();) {
            auto tile = it->second.lock();
            if (tile && it->first != campaign) { any = true; ++it; continue; }
            if (tile && grid) grid->RemoveChild(tile);
            it = slot.tiles.erase(it);
        }
        if (auto around = slot.around.lock(); around && !any) around->SetVisible(false);
        if (grid) { grid->InvalidateLayout(); grid->RequestRedraw(); }
    }
}

void StoreWindow::TellAds(std::vector<std::pair<std::string, AdEvent>> events) {
    if (!catalog_ || catalog_->promoteUrl.empty()) return;
    std::thread([url = catalog_->promoteUrl, events = std::move(events)]() { ReportAdEvents(url, events, UltraNetHttpCall()); }).detach();
}

} // namespace UltraStore::Ui
