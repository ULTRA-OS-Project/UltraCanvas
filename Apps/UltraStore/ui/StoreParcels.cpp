// Apps/UltraStore/ui/StoreParcels.cpp
// "Your parcels" on the account's page: what the signed-in person bought in
// the shops and how far it is, with the seller's tracking link, and what is
// new since they last looked (core/Parcels.h). The number of news stands
// beside the name in the header. Asked for when the store starts, when the
// account's page is opened and every quarter of an hour, on a thread; a
// failure is silent, as nobody asked for anything.
// Version: 0.2.0 - the purchases are asked for with the parcels (StorePurchases.cpp)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreWindow.h"

#include "StoreTheme.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <thread>

using namespace UltraCanvas;

namespace UltraStore::Ui {

namespace {
constexpr unsigned kAskAgainMs = 15 * 60 * 1000;
}

int StoreWindow::ParcelNews() const { return parcels_ ? parcels_->Unread() : 0; }

void StoreWindow::StartParcels() {
    if (parcelTimer_ == InvalidTimerId) parcelTimer_ = app_.StartTimer(kAskAgainMs, true, [this](TimerId) { RefreshParcels(false); });
    if (!parcels_) RefreshParcels(false);
}

void StoreWindow::ForgetParcels() {
    parcels_.reset();
    purchases_.reset();
    allPurchases_ = false;
    parcelBadges_.clear();
    parcelsNeedSignIn_ = false;
    ++parcelAsk_;   // an answer that is still on its way is another person's
}

// `opened`: the person has the account's page in front of them, and what is
// new is shown to them with it. An answer that comes by the clock only puts
// the number beside the name: nobody may be looking.
void StoreWindow::RefreshParcels(bool opened) {
    if (!ultraSignedIn_ || !catalog_ || catalog_->paymentUrl.empty()) return;
    const uint64_t ask = ++parcelAsk_;
    std::weak_ptr<int> token = alive_;
    UltraCanvasApplication& app = app_;
    std::thread([this, &app, token, ask, opened, store = catalog_->paymentUrl]() {
        const std::string access = CheckoutToken(store);
        if (access.empty()) return;   // signed out meanwhile, or a store that is not the account's own
        const Result<ParcelList> answer = FetchParcels(store, access, UltraNetAccountCall());
        const Result<std::vector<AccountPurchase>> bought = FetchPurchases(store, access, UltraNetAccountCall());
        app.PostToUIThread([this, token, ask, opened, answer, bought]() {
            if (token.expired() || ask != parcelAsk_) return;
            const bool morePurchases = bought && (!purchases_ || purchases_->size() != bought.Value().size());
            if (bought) TakePurchases(bought.Value());
            bool changed = opened || morePurchases || !parcels_ || parcelsNeedSignIn_ == bool(answer);
            if (!answer) {
                if (answer.error.detail == "insufficient_scope" && !parcelsNeedSignIn_) parcelsNeedSignIn_ = true;
                else if (!morePurchases) return;
            } else {
                parcelsNeedSignIn_ = false;
                parcels_ = answer.Value();
                std::string news;
                for (const Parcel& p : parcels_->parcels) {
                    if (!p.unread) continue;
                    if (parcelBadges_.insert(p.NewsKey()).second && news.empty()) news = p.name;
                }
                changed = changed || !news.empty();
                if (!news.empty() && !opened) SetStatus(TrF("There is news about your parcel: {0}", news));
            }
            UpdateAccountPill();
            if (!changed || currentPage_ != "account") return;   // by the clock and nothing new: the page stays as it is read
            RebuildAccount();
            if (opened) ParcelsShown();
        });
    }).detach();
}

// The person sees the page: the number goes, the "New" beside each parcel
// stays until the page is opened again.
void StoreWindow::ParcelsShown() {
    if (!catalog_ || ParcelNews() == 0) return;
    for (Parcel& p : parcels_->parcels) p.unread = false;
    UpdateAccountPill();
    std::thread([store = catalog_->paymentUrl, asOf = parcels_->asOf]() {
        const std::string access = CheckoutToken(store);
        if (!access.empty()) MarkParcelsShown(store, access, asOf, UltraNetAccountCall());   // not told: they are news again next time
    }).detach();
}

void StoreWindow::OpenParcels() {
    parcelBadges_.clear();
    if (parcels_) {
        for (const Parcel& p : parcels_->parcels) if (p.unread) parcelBadges_.insert(p.NewsKey());
    }
}

void StoreWindow::BuildParcels() {
    if (parcelsNeedSignIn_) {
        auto card = Theme::Surface("usP.ask", Theme::kInnerGap);
        card->AddChild(Theme::Heading("usP.ask.title", Tr("Your parcels")));
        card->AddChild(Theme::Text("usP.ask.text", Tr("The store can tell you here how far your parcels are. Your sign-in is from before it could: sign in once more to allow it.")));
        auto go = Theme::Button("usP.ask.go", Tr("Sign in with the browser"), 220, Theme::ButtonKind::Primary);
        go->onClick = [this]() { ShowSignIn(); StartUltraSignIn(false); };
        card->AddChild(go);
        accountBody_->AddChild(card);
        return;
    }
    if (!parcels_ || parcels_->parcels.empty()) return;
    auto card = Theme::Surface("usP", Theme::kGap);
    card->AddChild(Theme::Heading("usP.title", Tr("Your parcels")));
    card->AddChild(Theme::Caption("usP.text", Tr("What you bought in the shops, and how far it is. You get a mail at every step too.")));
    size_t n = 0;
    for (const Parcel& p : parcels_->parcels) {
        const std::string id = "usP." + std::to_string(n);
        if (n++ > 0) card->AddChild(Theme::Rule(id + ".rule"));
        auto row = Theme::Row(id, Theme::kGap);
        auto text = Theme::Column(id + ".text", 4.0f);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        auto head = Theme::Row(id + ".head", Theme::kInnerGap);
        auto name = Theme::Text(id + ".name", p.quantity > 1 ? std::to_string(p.quantity) + " × " + p.name : p.name, 14.0f, FontWeight::Bold);
        name->layoutItem.SetFlexShrink(1);
        head->AddChild(name);
        if (parcelBadges_.count(p.NewsKey())) head->AddChild(Theme::Pin(CreateBadge(id + ".new", 0, 0, Tr("New"), BadgeVariant::Info)));
        text->AddChild(head);
        text->AddChild(Theme::Text(id + ".state", ParcelSentence(p), 13.0f));
        const bool follow = p.state == "shipped" && !p.trackingUrl.empty();
        std::string how = p.tracking.empty() ? std::string() : TrF("Tracking number {0}", p.tracking);
        if (follow) how += (how.empty() ? "" : " · ") + TrF("the seller's link leads to {0}", LinkHost(p.trackingUrl));
        if (!how.empty()) text->AddChild(Theme::Caption(id + ".how", how));
        row->AddChild(text);
        if (follow) {
            auto go = Theme::Button(id + ".follow", Tr("Follow the parcel"), 170, Theme::ButtonKind::Primary);
            go->SetTooltip(p.trackingUrl);
            go->onClick = [url = p.trackingUrl]() { OpenURL(url); };
            row->AddChild(go);
        }
        if (!p.url.empty()) {
            auto page = Theme::Button(id + ".page", Tr("Your purchase"), 140, Theme::ButtonKind::Secondary);
            page->SetTooltip(Tr("The page of this purchase in your browser: the receipt, the delivery, a return"));
            page->onClick = [url = p.url]() { OpenURL(url); };
            row->AddChild(page);
        }
        card->AddChild(row);
    }
    accountBody_->AddChild(card);
}

} // namespace UltraStore::Ui
