// Apps/UltraVerify/ui/VerifyOrganisation.cpp
// Organisation: what the person acts for - whether it is confirmed and until
// when, who may act for it, and its website.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyWindow.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;

namespace UltraVerify {

void VerifyWindow::BuildOrganisation() {
    // What the person acts for, and what they have asked to have confirmed:
    // its website can be proven meanwhile.
    Choices there;
    for (const Acting& row : me_->organisations) there.emplace_back(row.id, row.name);
    for (const CaseShort& check : me_->cases)
        if (check.open && !check.aboutAPerson && !check.organisationId.empty() &&
            std::none_of(there.begin(), there.end(), [&check](const auto& row) { return row.first == check.organisationId; }))
            there.emplace_back(check.organisationId, check.organisation);

    UltraCanvasContainer& pane = NewPane(Tr("Organisation"));
    if (there.empty()) {
        organisation_.clear();
        auto section = Ui::MakeSection("uvNoOrganisation", Tr("You act for no organisation here"));
        section->AddContent(Ui::MakeWrapped("uvNoOrganisationText",
            Tr("A company, an association, a school, a university or an authority can be confirmed: it gets a public page that says what was checked, and its people can act for it. "
               "Whoever acts for one that is confirmed already can ask you to act for it as well."),
            Ui::SizeBody()));
        section->AddActionButton("uvToApplication", Tr("Get an organisation confirmed"), [this]() { app_.PostToUIThread([this]() { ShowPage(Page::Get); }); }, 120.0f)
            ->SetThemeVariant(ButtonVariant::Primary);
        pane.AddChild(section);
        return;
    }
    size_t at = 0;
    for (size_t i = 0; i < there.size(); ++i)
        if (there[i].first == organisation_) at = i;
    organisation_ = there[at].first;
    if (there.size() > 1) {
        auto which = CreateDropdown("uvWhich", 0, 0, 0, Ui::kControlHeight);
        which->SetAccessibleName(Tr("Organisation"));
        which->layoutItem.SetFlexShrink(0);
        for (const auto& row : there) which->AddItem(row.second);
        which->SetSelectedIndex(static_cast<int>(at), false);
        which->onSelectionChanged = [this, there](int index, const DropdownItem&) {
            if (index < 0 || static_cast<size_t>(index) >= there.size()) return;
            organisation_ = there[static_cast<size_t>(index)].first;
            SetNotice("");
            SayLoading();      // nothing of the other one is left to press
            LoadManaged();
        };
        pane.AddChild(which);
    }
    managedPane_ = Ui::MakeColumn("uvManaged", Ui::kGap);
    SayLoading();
    pane.AddChild(managedPane_);
    LoadManaged();
}

void VerifyWindow::SayLoading() {
    managedPane_->ClearChildren();
    managedPane_->AddChild(Ui::MakeWrapped("uvManagedLoading", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted));
}

void VerifyWindow::LoadManaged() {
    const std::string id = organisation_;
    Ask<Managed>([id](const Client& client, const std::string& token) { return client.GetManaged(token, id); },
                 [this, id](const Managed& managed) {
                     if (id == organisation_) ShowManaged(managed);
                 },
                 [this, id](const Error&) {
                     if (id == organisation_ && managedPane_) managedPane_->ClearChildren();   // the notice says why
                 });
}

void VerifyWindow::ChangeManaged(const std::string& id, const std::string& action, const Fields& fields, const std::string& done) {
    SetNotice("");
    Ask<Managed>([id, action, fields](const Client& client, const std::string& token) { return client.Manage(token, id, action, fields); },
                 [this, id, done](const Managed& managed) {
                     if (managed.gone) {          // whoever steps down, or ends it, has no more to see of it
                         if (id == organisation_) organisation_.clear();
                         LoadMe();
                     } else if (id == organisation_) {
                         ShowManaged(managed);
                     }
                     SetNotice(done);
                 });
}

void VerifyWindow::ShowManaged(const Managed& m) {
    if (!managedPane_) return;
    managedPane_->ClearChildren();

    auto state = Ui::MakeSection("uvState", m.name);
    state->SetTrailing(MakeBadge("uvStateBadge", m.confirmed ? Tr("Confirmed") : Tr("Not confirmed yet"), m.confirmed ? BadgeVariant::Successful : BadgeVariant::Info));
    state->AddContent(Ui::MakeWrapped("uvStateText",
        m.confirmed ? TrF("Confirmed until {0}. We look at it again before, and write to you when we need something.", DayText(m.until))
                    : Tr("Its check goes on under Get verified. You can prove its website meanwhile."),
        Ui::SizeBody()));
    if (!m.url.empty()) state->AddActionButton("uvPublicPage", Tr("Its public page"), [url = m.url]() { OpenURL(url); }, 120.0f);
    managedPane_->AddChild(state);

    if (m.confirmed) {
        auto people = Ui::MakeSection("uvPeople", Tr("Who acts for it"));
        int n = 0;
        for (const Member& person : m.people) {
            const std::string id = "uvPerson" + std::to_string(++n);
            std::shared_ptr<UltraCanvasButton> end;
            if (person.me || m.mayManage) {
                end = Ui::MakePill(id + "End", person.me ? Tr("Step down") : Tr("Take off"), 90);
                end->SetAccessibleName(end->GetText() + ": " + person.name);
                end->onClick = [this, which = m.id, account = std::to_string(person.account), name = person.name, me = person.me]() {
                    UltraCanvasAlert::Confirm(me ? Tr("Step down? You act for it no more, and somebody has to ask you again.") : TrF("Take {0} off? They act for it no more.", name),
                                              me ? Tr("Step down") : Tr("Take off"),
                                              WhenYes([this, which, account]() { ChangeManaged(which, "end", {{"account", account}}, ""); }),
                                              window_.get());
                };
            }
            people->AddContent(MakeEntry(id, person.me ? TrF("{0} (you)", person.name) : person.name, "", {end}));
        }
        for (const Invitation& invitation : m.invitations) {
            const std::string id = "uvInvited" + std::to_string(++n);
            std::shared_ptr<UltraCanvasButton> back;
            if (m.mayManage) {
                back = Ui::MakePill(id + "Back", Tr("Take back"), 90);
                back->SetAccessibleName(Tr("Take back") + ": " + invitation.email);
                back->onClick = [this, which = m.id, mail = std::to_string(invitation.id)]() { ChangeManaged(which, "uninvite", {{"invitation", mail}}, ""); };
            }
            people->AddContent(MakeEntry(id, invitation.email, TrF("Asked; the link in the mail is good until {0}", DayText(invitation.until)), {back}));
        }
        if (m.mayManage) {
            auto row = Ui::MakeRow("uvInviteRow");
            auto email = Ui::Grow(CreateTextInput("uvInviteEmail", 0, 0, 0, Ui::kControlHeight));
            email->SetPlaceholder(Tr("Their email address"));
            email->SetAccessibleName(Tr("Their email address"));
            row->AddChild(email);
            auto invite = Ui::MakePill("uvInvite", Tr("Ask them to act for it"), 150);
            invite->onClick = [this, which = m.id, weak = std::weak_ptr<UltraCanvasTextInput>(email)]() {
                const auto line = weak.lock();
                if (line && !Trimmed(line->GetText()).empty()) ChangeManaged(which, "invite", {{"email", Trimmed(line->GetText())}}, Tr("They were asked by mail."));
            };
            row->AddChild(invite);
            people->AddContent(row);
            people->AddContent(Ui::MakeWrapped("uvInviteNote", Tr("They sign in with an UltraAccount, and their identity is checked in a video call."), Ui::SizeSmall(), LabelVariant::Faint));
        }
        managedPane_->AddChild(people);
    }

    auto site = Ui::MakeSection("uvSite", Tr("Website"));
    if (m.domainProven) {
        site->AddContent(Ui::MakeWrapped("uvSiteProven", TrF("{0} is proven. We look at the file again from time to time: leave it there.", m.domain), Ui::SizeBody()));
    } else if (!m.domain.empty()) {
        site->AddContent(Ui::MakeWrapped("uvSiteHow", Tr("Put a text file on your website, at exactly this address, with exactly this line:"), Ui::SizeBody()));
        int n = 0;
        for (const std::string& line : {"https://" + m.domain + m.domainPath, m.domainLine}) {
            const std::string id = "uvSiteLine" + std::to_string(++n);
            auto row = Ui::MakeRow(id + "Row");
            auto text = Ui::Grow(CreateTextInput(id, 0, 0, 0, Ui::kControlHeight));
            text->SetText(line);
            text->SetReadOnly(true);
            text->SetAccessibleName(n == 1 ? Tr("The file's address") : Tr("The file's line"));
            row->AddChild(text);
            auto copy = Ui::MakePill(id + "Copy", Tr("Copy"), 80);
            copy->onClick = [this, line]() {
                if (SetClipboardText(line)) SetNotice(Tr("Copied"));
            };
            row->AddChild(copy);
            site->AddContent(row);
        }
        site->AddActionButton("uvSiteCheck", Tr("Check it now"), [this, which = m.id]() { ChangeManaged(which, "check_domain", {}, Tr("The website is proven.")); }, 120.0f);
    }
    auto row = Ui::MakeRow("uvSiteRow");
    auto domain = Ui::Grow(CreateTextInput("uvDomain", 0, 0, 0, Ui::kControlHeight));
    domain->SetPlaceholder(m.domain.empty() ? "example.org" : Tr("Another domain"));
    domain->SetAccessibleName(Tr("Domain"));
    row->AddChild(domain);
    auto save = Ui::MakePill("uvDomainSave", Tr("Save"), 80);
    save->onClick = [this, which = m.id, weak = std::weak_ptr<UltraCanvasTextInput>(domain)]() {
        const auto line = weak.lock();
        if (line && !Trimmed(line->GetText()).empty()) ChangeManaged(which, "domain", {{"domain", Trimmed(line->GetText())}}, "");
    };
    row->AddChild(save);
    site->AddContent(row);
    managedPane_->AddChild(site);

    if (m.confirmed && m.mayManage) {
        auto end = Ui::MakeSection("uvEnd", Tr("End the confirmation"), Tr("The mark and the public page say at once that it is over, and nobody acts for it here any more."));
        end->AddActionButton("uvEndButton", Tr("End the confirmation"), [this, which = m.id, name = m.name]() {
            UltraCanvasAlert::Confirm(TrF("End the confirmation of {0}? It has to be checked from the start again.", name), Tr("End the confirmation"),
                                      WhenYes([this, which]() { ChangeManaged(which, "leave", {}, ""); }),
                                      window_.get());
        }, 120.0f);
        managedPane_->AddChild(end);
    }
}

} // namespace UltraVerify
