// Apps/UltraVerify/ui/VerifyProofs.cpp
// My proofs: what is proven of the person and until when, the code to show
// somebody, the mark beside their name, the checks under way, and every
// service that was told something.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyWindow.h"

#include "UltraCanvasAlert.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>

using namespace UltraCanvas;

namespace UltraVerify {

namespace {
constexpr int kCodeSide = 300;      // about: a code's squares are whole pixels
constexpr int kQuietSquares = 4;      // the white around it a camera needs
}

void VerifyWindow::BuildProofs() {
    UltraCanvasContainer& pane = NewPane(Tr("My proofs"));
    const Me& me = *me_;
    auto section = Ui::MakeSection("uvProven", Tr("What is proven of you"));
    const auto add = [this, &section](const std::string& kind, const std::string& title, const Proof* proof, const std::string& text, const std::string& question) {
        std::shared_ptr<UltraCanvasButton> remove;
        if (proof) {
            remove = Ui::MakePill("uvDelete_" + kind, Tr("Delete"), 80);
            remove->SetAccessibleName(Tr("Delete") + ": " + title);
            remove->onClick = [this, kind, question]() { DeleteProof(kind, question); };
        }
        section->AddContent(MakeEntry("uvProof_" + kind, title, text,
                                      {MakeBadge("uvState_" + kind, proof ? Tr("Proven") : Tr("Not proven"), proof ? BadgeVariant::Successful : BadgeVariant::Neutral), remove}));
    };
    const Proof *identity = me.Find("identity"), *age = me.Find("age"), *phone = me.Find("phone");
    add("identity", Tr("Your identity"), identity,
        identity ? TrF("{0} on {1}, good until {2}. Your name and birthday are kept sealed.", HowText(identity->strength), DayText(identity->at), DayText(identity->until))
                 : Tr("Nobody has checked who you are yet."),
        Tr("Delete your identity check? Your name and birthday are deleted at once, and you act for no organisation any more."));
    if (me.endsSoon)
        section->AddContent(Ui::MakeWrapped("uvEndsSoon", Tr("It ends soon. Ask for a new check, with your new document."), Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    add("age", Tr("Your age"), age,
        age ? TrF("You are {0} or older. That stays true, also when your document runs out.", age->over)
            : Tr("Proven with your identity. A service is only ever told that you are old enough, never your birthday."),
        Tr("Delete the proof of your age? Your identity check goes with it."));
    add("phone", Tr("Your phone number"), phone,
        phone ? TrF("The number that ends in {0} reaches you. We did not keep the number.", phone->ends) : Tr("The affiliate programme asks for it."),
        Tr("Delete the proof of your phone number?"));
    if (!identity || !phone || me.endsSoon) {
        auto get = section->AddActionButton("uvGet", Tr("Get verified"), [this]() { app_.PostToUIThread([this]() { ShowPage(Page::Get); }); }, 120.0f);
        get->SetThemeVariant(!identity || me.endsSoon ? ButtonVariant::Primary : ButtonVariant::Standard);
    }
    pane.AddChild(section);

    if (!me.show.empty()) AddShow(pane);
    if (me.markPossible || me.markAsked) AddMark(pane);
    if (!me.cases.empty()) AddChecks(pane);
    AddTold(pane);
}

void VerifyWindow::DeleteProof(const std::string& kind, const std::string& question) {
    UltraCanvasAlert::Confirm(question, Tr("Delete"), [this, kind](bool yes) {
        if (yes) ChangeMe([kind](const Client& client, const std::string& token) { return client.DeleteProof(token, kind); }, Tr("It is deleted."));
    }, window_.get());
}

// ----- the code to show -----

void VerifyWindow::AddShow(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("uvShow", Tr("Show it to somebody"),
                                   Tr("A code for their telephone: one thing about you, your first name and an initial, good for five minutes."));
    auto row = Ui::MakeRow("uvShowRow");
    auto what = Ui::Grow(CreateDropdown("uvWhat", 0, 0, 0, Ui::kControlHeight));
    what->SetAccessibleName(Tr("What the code says"));
    for (const Showable& choice : me_->show) {
        std::string organisation = choice.organisation;
        for (const Acting& acting : me_->organisations)
            if (acting.id == choice.organisation) organisation = acting.name;
        what->AddItem(StatementText(choice.what, organisation));
    }
    what->SetSelectedIndex(0, false);
    row->AddChild(what);
    auto show = Ui::MakePill("uvShowButton", Tr("Show"), 100, ButtonVariant::Primary);
    show->onClick = [this, weak = std::weak_ptr<UltraCanvasDropdown>(what)]() {
        const auto choice = weak.lock();
        const int at = choice ? choice->GetSelectedIndex() : -1;
        if (!me_ || at < 0 || static_cast<size_t>(at) >= me_->show.size()) return;
        SetNotice("");
        Ask<ShownCode>([what = me_->show[static_cast<size_t>(at)]](const Client& client, const std::string& token) { return client.Show(token, what); },
                       [this](const ShownCode& code) { ShowTheCode(code); });
    };
    row->AddChild(show);
    section->AddContent(row);
    shownPane_ = Ui::MakeColumn("uvShown", 4);
    section->AddContent(shownPane_);
    pane.AddChild(section);
}

void VerifyWindow::ShowTheCode(const ShownCode& code) {
    if (!shownPane_) return;
    shownPane_->ClearChildren();
    auto picture = std::make_shared<UltraCanvasQRCode>("uvCode", 0, 0, kCodeSide, kCodeSide);
    picture->layoutItem.SetFlexShrink(0);
    picture->SetContent(code.url);
    const int squares = picture->GetModuleCount() + 2 * kQuietSquares;
    const float side = static_cast<float>(squares * std::max(4, kCodeSide / squares));
    picture->SetQuietZoneModules(kQuietSquares);
    picture->SetElementSize(CSSLayout::Dimension::Px(side), CSSLayout::Dimension::Px(side));
    auto row = Ui::MakeRow("uvCodeRow", side);
    picture->SetAccessibleName(Tr("The code to show"));
    row->AddChild(picture);
    auto words = Ui::Grow(Ui::MakeColumn("uvCodeWords", 6));
    words->AddChild(Ui::MakeWrapped("uvCodeText", code.text, Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    words->AddChild(Ui::MakeWrapped("uvCodeName", code.name, Ui::SizeHeading()));
    shownLeft_ = Ui::MakeWrapped("uvCodeLeft", "", Ui::SizeBody(), LabelVariant::Muted);
    words->AddChild(shownLeft_);
    row->AddChild(words);
    shownPane_->AddChild(row);
    shownUntil_ = code.until;
    UpdateShown();
}

void VerifyWindow::UpdateShown() {
    if (!shownPane_ || !shownLeft_) return;
    const int64_t left = shownUntil_ - std::time(nullptr);
    if (left > 0) {
        shownLeft_->SetText(TrF("Good for {0}", MinutesText(left)));
        return;
    }
    shownLeft_.reset();
    shownUntil_ = 0;
    shownPane_->ClearChildren();
    shownPane_->AddChild(Ui::MakeWrapped("uvCodeOver", Tr("This code has run out"), Ui::SizeBody(), LabelVariant::Muted));
}

// ----- the mark beside the name -----

void VerifyWindow::AddMark(UltraCanvasContainer& pane) {
    const Me& me = *me_;
    auto section = Ui::MakeSection("uvMark", Tr("A mark beside your name"));
    section->AddContent(Ui::MakeWrapped("uvMarkText",
        me.markShown ? Tr("A review you sign with your name has the mark beside it. Whoever presses it reads what was checked.")
        : me.markAsked ? Tr("Your account has another name now, and the mark is only beside the name we checked. It is not shown until the names match again.")
                       : Tr("If you like, a review you sign with your whole name has a mark beside it. Your account has to have the name in your document for it."),
        Ui::SizeBody()));
    if (!me.markShown)
        section->AddActionButton("uvMarkShow", Tr("Show the mark"), [this]() {
            ChangeMe([](const Client& client, const std::string& token) { return client.ShowMark(token, true); }, "");
        }, 120.0f);
    if (me.markAsked)
        section->AddActionButton("uvMarkHide", Tr("No mark"), [this]() {
            ChangeMe([](const Client& client, const std::string& token) { return client.ShowMark(token, false); }, "");
        }, 100.0f);
    pane.AddChild(section);
}

// ----- the checks -----

void VerifyWindow::AddChecks(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("uvChecks", Tr("Checks"));
    int n = 0;
    for (const CaseShort& check : me_->cases) {
        const std::string id = "uvCheck" + std::to_string(++n);
        auto open = Ui::MakePill(id + "Open", Tr("Open"), 80);
        open->SetAccessibleName(Tr("Open") + ": " + TitleOf(check));
        open->onClick = [this, which = check.id]() { OpenCase(which); };
        const std::string since = check.purpose == "renewal" ? Tr("We look at the confirmation again") : TrF("Since {0}", DayText(check.created));
        section->AddContent(MakeEntry(id, TitleOf(check), since, {MakeBadge(id + "State", StateText(check), StateVariant(check)), open}));
    }
    pane.AddChild(section);
}

// ----- who was told -----

void VerifyWindow::AddTold(UltraCanvasContainer& pane) {
    auto section = Ui::MakeSection("uvTold", Tr("Who was told"),
                                   me_->told.empty() ? std::string() : TrF("Written down for {0} months.", me_->toldMonths));
    if (me_->told.empty()) {
        section->AddContent(Ui::MakeWrapped("uvToldNobody", Tr("Nobody. A service asks you first, each time it wants to know something new, and you find it here."),
                                            Ui::SizeBody(), LabelVariant::Muted));
        pane.AddChild(section);
        return;
    }
    int n = 0;
    for (const Told& row : me_->told) {
        const std::string id = "uvTold" + std::to_string(++n);
        std::shared_ptr<UltraCanvasButton> end;
        if (row.ended.empty()) {
            end = Ui::MakePill(id + "End", Tr("No more"), 90);
            end->SetTooltip(TrF("{0} is not told this any more", row.service));
            end->onClick = [this, which = row.id]() {
                ChangeMe([which](const Client& client, const std::string& token) { return client.EndTold(token, which); }, Tr("It is told this no more."));
            };
        }
        const std::string when = row.ended.empty() ? TrF("Last on {0}", DayText(row.last.substr(0, 10))) : TrF("Not any more since {0}", DayText(row.ended.substr(0, 10)));
        section->AddContent(MakeEntry(id, row.service, ScopeText(row.scope) + ". " + when, {end}));
    }
    pane.AddChild(section);
}

} // namespace UltraVerify
