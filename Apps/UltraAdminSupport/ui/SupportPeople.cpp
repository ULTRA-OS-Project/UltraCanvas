// Apps/UltraAdminSupport/ui/SupportPeople.cpp
// A person's page, and what is done to an account: signed out everywhere,
// cloud storage stopped or given more of, a lost second factor taken off by
// two operators and after 72 hours.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraAdminSupport {

void SupportWindow::AskForAccount(const std::string& account, const std::string& email) {
    Action action;
    action.id = "pa";
    action.title = Tr("Open an account");
    action.intro = Tr("Say why, in a few words. The audit log keeps who opened it, when and for what.");
    action.button = Tr("Open");
    if (account.empty()) action.fields.push_back({"account", Tr("Email"), FieldKind::Email, {}, {}, Tr("Enter the account's email address."), {}});
    else action.intro = email + "\n" + action.intro;
    action.fields.push_back({"why", Tr("Why"), FieldKind::Line, {}, Tr("Called about an invoice, for example"), Tr("Say why you open it."), {}});
    struct Answer {
        Person person;
        Source from;
    };
    AskFor<Answer>(
        window_.get(), async_, action,
        [store = Store(), account](const Values& values) {
            const Source from = Source::Reason(values.at("why"));
            const Result<Person> person = store.OpenPerson(from, account.empty() ? values.at("account") : account);
            return person ? Result<Answer>::Succeed({person.Value(), from}) : Result<Answer>::Fail(person.error);
        },
        [this](const Answer& answer) {
            SetNotice("");
            trail_.clear();
            open_ = {Opened::Kind::Person, answer.person.id, answer.from};
            ++openTurn_;
            MarkOpen();
            ShowPerson(answer.person);
        });
}

void SupportWindow::LoadPerson(const std::string& account, const Source& from) {
    async_.Run([store = Store(), account, from]() { return store.OpenPerson(from, account); },
               [this, turn = openTurn_](const Result<Person>& person) {
                   if (turn != openTurn_) return;
                   if (person) {
                       ShowPerson(person.Value());
                       return;
                   }
                   ShowNothing(person.error.message);
                   if (person.error.status == 401) Failed(person.error);
               });
}

void SupportWindow::ShowPerson(const Person& person) {
    auto& pane = StartDetail();
    open_.id = person.id;
    pane.AddChild(Ui::MakeWrapped("suPersonName", person.name.empty() ? person.email : person.name, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));

    // ----- the account -----
    auto account = MakeBox("suAccountBox", Tr("Account"));
    auto facts = MakeFacts("suAccountFacts");
    AddFact(facts, "suPeEmail", Tr("Email"), person.emailVerified ? person.email : TrF("{0} (not confirmed)", person.email));
    AddFact(facts, "suPeShown", Tr("Others read"), person.shownName);
    AddFact(facts, "suPeSince", Tr("Since"), DayText(person.since));
    std::string state = AccountStateText(person.state);
    if (!person.eraseAfter.empty()) state += "  ·  " + TrF("erased after {0}", DayText(person.eraseAfter));
    AddFact(facts, "suPeState", Tr("State"), state);
    AddFact(facts, "suPeLast", Tr("Last sign-in"), person.lastSignIn.empty() ? Tr("never") : MomentText(person.lastSignIn));
    AddFact(facts, "suPeNow", Tr("Signed in on"),
            TrN("{n} browser", "{n} browsers", person.browsers) + ", " + TrN("{n} application", "{n} applications", person.applications) + ", " +
                TrN("{n} service", "{n} services", person.services));
    AddFact(facts, "suPeFactor", Tr("Two-factor sign-in"),
            person.twoFactor ? TrF("On since {0}", DayText(person.twoFactorSince)) + "  ·  " +
                                   TrN("{n} recovery code left", "{n} recovery codes left", person.recoveryCodesLeft)
                             : Tr("Off"));
    account->AddChild(facts);
    if (person.isOperator) AddText(account, "suPeOperator", Tr("This is an operator's account: only an administrator helps with it."), LabelVariant::Muted);
    std::vector<Act> acts;
    if (person.May("write")) acts.push_back({"suPeWrite", Tr("Write to them..."), [this, person]() { WriteTo(person); }});
    if (person.May("sign_out")) acts.push_back({"suPeOut", Tr("Sign out everywhere..."), [this, person]() { SignOutEverywhere(person); }});
    if (person.May("factor") && person.twoFactor && !person.removal)
        acts.push_back({"suPeFactorOff", Tr("Second factor lost..."), [this, person]() { WithFactor([this, person]() { AskFactorOff(person); }); }});
    AddActs(account, "suPeActs", acts);
    pane.AddChild(account);

    if (person.removal) AddRemoval(pane, *person.removal);

    // ----- the storage -----
    auto storage = MakeBox("suStorageBox", Tr("Cloud storage"));
    auto used = MakeFacts("suStorageFacts");
    AddFact(used, "suStUsed", Tr("Used"),
            TrF("{0} of {1}", UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(person.storageUsed)),
                UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(person.storageLimit))) +
                "  ·  " + TrN("{n} file", "{n} files", person.storageFiles));
    if (!person.storageOwn.empty())
        AddFact(used, "suStOwn", Tr("An amount of their own"),
                person.storageUntil.empty() ? TrF("{0} GB", NumberText(person.storageOwn)) : TrF("{0} GB until {1}", NumberText(person.storageOwn), DayText(person.storageUntil)));
    AddFact(used, "suStStopped", Tr("Stopped"), person.storageStopped);
    storage->AddChild(used);
    acts.clear();
    if (person.storageStopped.empty() && person.May("storage_stop")) acts.push_back({"suStStop", Tr("Stop..."), [this, person]() { ChangeStorage(person, "stop"); }});
    if (!person.storageStopped.empty() && person.May("storage_allow"))
        acts.push_back({"suStAllow", Tr("Allow again..."), [this, person]() { ChangeStorage(person, "allow"); }});
    if (person.May("storage_amount")) {
        acts.push_back({"suStAmount", Tr("Give an amount..."), [this, person]() { ChangeStorage(person, "amount"); }});
        if (!person.storageOwn.empty()) acts.push_back({"suStNoAmount", Tr("Back to the plan's..."), [this, person]() { ChangeStorage(person, "no_amount"); }});
    }
    AddActs(storage, "suStActs", acts);
    pane.AddChild(storage);

    // ----- what there is of theirs, each part only if it is open -----
    int n = 0;
    if (person.showsOrders) {
        auto box = MakeBox("suPeOrders", Tr("Purchases"));
        for (const OrderRow& order : person.orders) {
            auto card = MakeEntry("suPeOrder" + std::to_string(n++), order.name, MoneyText(order.amount, order.currency) + "  ·  " + DayText(order.at) + "  ·  " + OrderStatusText(order.status, order.statusName),
                                  [this, id = order.id]() { OpenFrom({Opened::Kind::Order, id, {}}); });
            box->AddChild(card);
        }
        if (person.orders.empty()) AddText(box, "suPeNoOrders", Tr("None"), LabelVariant::Muted);
        pane.AddChild(box);
    }
    if (person.showsConversations) {
        auto box = MakeBox("suPeTalks", Tr("Conversations"));
        for (const ConversationRow& row : person.conversations) {
            UltraFeedback::Item item;
            item.kind = row.kind;
            item.status = row.status;
            auto card = MakeEntry("suPeTalk" + std::to_string(n++), row.title,
                                  UltraFeedback::KindLabel(row.kind) + "  ·  " + UltraFeedback::StatusLabel(item, true) + "  ·  " + AgeText(row.updatedAt),
                                  [this, id = std::to_string(row.id)]() { OpenFrom({Opened::Kind::Conversation, id, {}}); });
            box->AddChild(card);
        }
        if (person.conversations.empty()) AddText(box, "suPeNoTalks", Tr("None"), LabelVariant::Muted);
        pane.AddChild(box);
    }
    if (person.showsPublishers && !person.publishers.empty()) {
        auto box = MakeBox("suPePublishers", Tr("Publishes as"));
        for (const PublisherRow& row : person.publishers) {
            const std::string id = "suPePublisher" + std::to_string(n++);
            if (HasDesk("publisher"))
                box->AddChild(MakeEntry(id, row.name, row.state + "  ·  " + row.role,
                                        [this, slug = row.slug]() { OpenFrom({Opened::Kind::Desk, slug, {}, "publisher"}); }));
            else AddText(box, id, row.name + "  ·  " + row.state + "  ·  " + row.role);
        }
        pane.AddChild(box);
    }
    AddHistory(pane, "suPeHistory", person.history);
}

// ===========================================================================
// Acting
// ===========================================================================
void SupportWindow::SignOutEverywhere(const Person& person) {
    Action action;
    action.id = "so";
    action.title = Tr("Sign out everywhere");
    action.intro = TrF("{0} is signed out of every browser, application and service and has to sign in again. Nothing else changes.", person.email);
    action.button = Tr("Sign out everywhere");
    AskFor<Person>(window_.get(), async_, action,
                   [store = Store(), id = person.id, from = open_.from](const Values&) { return store.SignOutEverywhere(id, from); },
                   [this](const Person& now) {
                       SetNotice(Tr("Signed out everywhere."));
                       ShowPerson(now);
                   });
}

void SupportWindow::ChangeStorage(const Person& person, const std::string& what) {
    Action action;
    action.id = "st";
    Field why{"why", Tr("Why"), FieldKind::Line, {}, {}, Tr("Say why."), {}};
    if (what == "stop") {
        action.title = Tr("Stop the cloud storage");
        action.intro = Tr("Nothing is uploaded or shared any more; the person still fetches and removes what is theirs. They read the reason, in a conversation they can answer.");
        action.button = Tr("Stop the storage");
        action.dangerous = true;
        why.hint = Tr("The person reads this");
    } else if (what == "allow") {
        action.title = Tr("Allow the cloud storage again");
        action.button = Tr("Allow again");
        why.missing.clear();
    } else if (what == "amount") {
        action.title = Tr("Give an amount of storage");
        action.intro = Tr("Instead of what their plan has, until the day you name or until it is taken back.");
        action.button = Tr("Give it");
        action.fields.push_back({"gigabytes", Tr("Gigabytes"), FieldKind::Line, NumberText(person.storageOwn), {}, Tr("Say how many gigabytes."), {}});
        action.fields.push_back({"until", Tr("Until"), FieldKind::Day, {}, Tr("Until it is taken back"), {}, {}});
    } else {
        action.title = Tr("Back to the plan's amount");
        action.button = TrC("an amount of storage", "Take it back");
    }
    action.fields.push_back(why);
    AskFor<Person>(
        window_.get(), async_, action,
        [store = Store(), id = person.id, from = open_.from, what](const Values& values) {
            auto value = [&values](const char* name) {
                const auto at = values.find(name);
                return at == values.end() ? std::string() : at->second;
            };
            return store.SetStorage(id, from, what, value("why"), NumberFrom(value("gigabytes")), value("until"));
        },
        [this](const Person& now) {
            SetNotice(Tr("Done."));
            ShowPerson(now);
        });
}

// ----- a lost second factor -----
void SupportWindow::AskFactorOff(const Person& person) {
    Action action;
    action.id = "fo";
    action.title = Tr("A lost second factor");
    action.intro = TrF("For somebody who lost both their device and the recovery codes. A second operator confirms it; then {0} is told by mail and has 72 hours to stop it, and after that two-factor sign-in is off.", person.email);
    action.button = Tr("Ask for it");
    action.fields = {CodeField()};
    AskFor<Person>(window_.get(), async_, action,
                   [store = Store(), id = person.id, from = open_.from](const Values& values) { return store.AskFactorOff(id, from, values.at("code")); },
                   [this](const Person& now) {
                       SetNotice(Tr("Asked for. Another operator confirms it."));
                       ShowPerson(now);
                   });
}

void SupportWindow::ShowFactor(const FactorRemoval& removal) {
    auto& pane = StartDetail();
    pane.AddChild(Ui::MakeWrapped("suFactorTitle", removal.email, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    AddRemoval(pane, removal);
}

void SupportWindow::AddRemoval(UltraCanvasContainer& pane, const FactorRemoval& removal) {
    auto box = MakeBox("suRemoval", Tr("A lost second factor"));
    if (removal.again)
        AddText(box, "suReAgain", Tr("Asked for again within a day after it was stopped: somebody may be pretending. Talk to the person in the conversation before you confirm."));
    auto facts = MakeFacts("suReFacts");
    AddFact(facts, "suReAsked", Tr("Asked for by"), TrF("{0}, {1}", removal.askedBy, MomentText(removal.askedAt)));
    if (!removal.confirmedAt.empty()) AddFact(facts, "suReConfirmed", Tr("Confirmed by"), TrF("{0}, {1}", removal.confirmedBy, MomentText(removal.confirmedAt)));
    AddFact(facts, "suReDue", Tr("Off on"), removal.dueAt.empty() ? Tr("72 hours after it is confirmed") : MomentText(removal.dueAt));
    box->AddChild(facts);
    const auto reload = [this]() {
        Open(open_, true);
        Reload();
        RefreshWaiting();
    };
    std::vector<Act> acts;
    if (removal.conversation > 0 && me_.Opens("feedback") && open_.kind == Opened::Kind::Factor)
        acts.push_back({"suReTalk", Tr("Read the conversation"),
                        [this, id = std::to_string(removal.conversation)]() { OpenFrom({Opened::Kind::Conversation, id, {}}); }});
    if (me_.May("people.help")) {
        if (removal.waitsFor == "operator" && !removal.yours)
            acts.push_back({"suReConfirm", Tr("Confirm..."),
                            [this, removal, reload]() {
                                Action action;
                                action.id = "fc";
                                action.title = Tr("Confirm a lost second factor");
                                action.intro = TrF("Read the conversation first. {0} is told by mail and can stop it for 72 hours; after that two-factor sign-in is off.", removal.email);
                                action.button = Tr("Confirm");
                                action.dangerous = true;
                                action.fields = {CodeField()};
                                AskFor<UltraFeedback::Done>(
                                    window_.get(), async_, action,
                                    [store = Store(), id = removal.id](const Values& values) { return store.ConfirmFactor(id, values.at("code")); },
                                    [this, reload](const UltraFeedback::Done&) {
                                        SetNotice(Tr("Confirmed. The person has 72 hours to stop it."));
                                        reload();
                                    });
                            },
                            ButtonVariant::Primary});
        acts.push_back({"suReStop", Tr("Stop it..."),
                        [this, id = removal.id, reload]() {
                            Action action;
                            action.id = "fs";
                            action.title = Tr("Leave the second factor on");
                            action.button = Tr("Leave it on");
                            action.fields = {{"why", Tr("Why"), FieldKind::Line, {}, {}, Tr("Say why."), {}}};
                            AskFor<UltraFeedback::Done>(
                                window_.get(), async_, action, [store = Store(), id](const Values& values) { return store.StopFactor(id, values.at("why")); },
                                [this, reload](const UltraFeedback::Done&) {
                                    SetNotice(Tr("Stopped: the second factor stays on."));
                                    reload();
                                });
                        }});
    }
    if (removal.yours && removal.waitsFor == "operator") AddText(box, "suReYours", Tr("You asked for it: somebody else confirms it."), LabelVariant::Muted);
    AddActs(box, "suReActs", acts);
    pane.AddChild(box);
}

} // namespace UltraAdminSupport
