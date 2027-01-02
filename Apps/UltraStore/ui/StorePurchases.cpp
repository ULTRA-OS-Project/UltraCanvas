// Apps/UltraStore/ui/StorePurchases.cpp
// "Your purchases" on the account's page: what the signed-in person bought,
// on whichever machine (core/Purchases.h). The licence of an app that this
// machine lacks is brought by a job, unasked - that is what the account is
// for; what was bought here signed out goes onto the account at the
// person's word, since it may be somebody else's.
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreWindow.h"

#include "StoreTheme.h"

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <utility>

using namespace UltraCanvas;

namespace UltraStore::Ui {

namespace {
constexpr size_t kShownAtFirst = 10;
}

void StoreWindow::TakePurchases(std::vector<AccountPurchase> purchases) {
    purchases_ = std::move(purchases);
    if (!catalog_ || !storeError_.empty()) return;
    if (LicencesToBring(licences_, *purchases_, catalog_->licenceKey, Today()).empty()) return;
    if (running_ && running_->kind == JobKind::AccountSync) return;
    for (const Job& j : pending_) if (j.kind == JobKind::AccountSync) return;
    Job job;
    job.kind = JobKind::AccountSync;
    job.title = Tr("Your licences");
    job.showInQueue = false;
    job.purchases = *purchases_;
    Enqueue(std::move(job));
}

void StoreWindow::AddPurchasesToAccount() {
    if (!purchases_ || !storeError_.empty()) return;
    Job job;
    job.kind = JobKind::AccountSync;
    job.title = Tr("Your licences");
    job.showInQueue = false;
    job.claim = true;
    job.purchases = *purchases_;
    Enqueue(std::move(job));
}

void StoreWindow::BuildPurchases() {
    if (!purchases_) return;
    const std::vector<LicenceRecord> onlyHere = LicencesNotOnAccount(licences_, *purchases_);
    if (purchases_->empty() && onlyHere.empty()) return;
    auto card = Theme::Surface("usB", Theme::kGap);
    card->AddChild(Theme::Heading("usB.title", Tr("Your purchases")));
    card->AddChild(Theme::Caption("usB.text", Tr("What you bought with this account, on any machine. The licence of an app comes to every machine you sign in on.")));

    if (!onlyHere.empty()) {
        std::string names;
        for (const LicenceRecord& r : onlyHere) {
            const Component* app = catalog_ ? catalog_->FindAny(r.app) : nullptr;
            names += (names.empty() ? "" : ", ") + (app && !app->name.empty() ? app->name : r.app);
        }
        auto row = Theme::Row("usB.here", Theme::kGap);
        auto text = Theme::Column("usB.here.text", 4.0f);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        text->AddChild(Theme::Text("usB.here.title", Tr("Bought on this machine, not on your account"), 14.0f, FontWeight::Bold));
        text->AddChild(Theme::Text("usB.here.names", names, 13.0f));
        text->AddChild(Theme::Caption("usB.here.note", Tr("Add them if they are yours: a purchase is on one account only.")));
        row->AddChild(text);
        auto add = Theme::Button("usB.here.add", Tr("Add to your account"), 180, Theme::ButtonKind::Primary);
        add->onClick = [this]() { AddPurchasesToAccount(); };
        row->AddChild(add);
        card->AddChild(row);
        if (!purchases_->empty()) card->AddChild(Theme::Rule("usB.here.rule"));
    }

    const std::string today = Today();
    const size_t shown = allPurchases_ ? purchases_->size() : std::min(purchases_->size(), kShownAtFirst);
    for (size_t n = 0; n < shown; ++n) {
        const AccountPurchase& p = (*purchases_)[n];
        const std::string id = "usB." + std::to_string(n);
        if (n > 0) card->AddChild(Theme::Rule(id + ".rule"));
        auto row = Theme::Row(id, Theme::kGap);
        auto text = Theme::Column(id + ".text", 4.0f);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        text->AddChild(Theme::Text(id + ".name", p.quantity > 1 ? std::to_string(p.quantity) + " × " + p.order.appName : p.order.appName, 14.0f, FontWeight::Bold));
        text->AddChild(Theme::Text(id + ".state", PurchaseSentence(p, today), 13.0f));
        if (!p.seller.empty()) text->AddChild(Theme::Caption(id + ".seller", p.seller));
        row->AddChild(text);
        if (p.kind == "app" && catalog_ && catalog_->FindApp(p.order.app)) {
            auto open = Theme::Button(id + ".open", Tr("Show the app"), 130, Theme::ButtonKind::Soft);
            open->onClick = [this, app = p.order.app]() { ShowDetails(app); };
            row->AddChild(open);
        }
        if (!p.url.empty()) {
            auto page = Theme::Button(id + ".page", Tr("Your purchase"), 140, Theme::ButtonKind::Secondary);
            page->SetTooltip(Tr("The page of this purchase in your browser: the receipt, the delivery, a return"));
            page->onClick = [url = p.url]() { OpenURL(url); };
            row->AddChild(page);
        }
        if (!p.order.orderId.empty()) {
            auto help = Theme::Button(id + ".help", Tr("Get help"), 100, Theme::ButtonKind::Ghost);
            help->SetTooltip(Tr("Ask the team about this purchase in UltraFeedback"));
            // The purchase's page has the same question for a machine without UltraFeedback.
            help->onClick = [about = "order:" + p.order.orderId, url = p.url]() {
                if (!UltraCanvasDesktopShell::LaunchProgram("UltraFeedback", {"--about", about}) && !url.empty()) OpenURL(url);
            };
            row->AddChild(help);
        }
        card->AddChild(row);
    }
    if (shown < purchases_->size()) {
        auto all = Theme::Button("usB.all", TrF("Show all {0}", purchases_->size()), 180, Theme::ButtonKind::Ghost);
        // The button goes with the page it is on: rebuilt once its click is over.
        all->onClick = [this]() {
            std::weak_ptr<int> token = alive_;
            app_.PostToUIThread([this, token]() {
                if (token.expired()) return;
                allPurchases_ = true;
                RebuildAccount();
            });
        };
        card->AddChild(all);
    }
    accountBody_->AddChild(card);
}

} // namespace UltraStore::Ui
