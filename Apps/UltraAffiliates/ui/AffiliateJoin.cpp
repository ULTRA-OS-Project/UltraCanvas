// Apps/UltraAffiliates/ui/AffiliateJoin.cpp
// Signing in with the browser, applying to the programme, what an applicant
// still has to do, and an affiliate's own details.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateWindow.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraAffiliates {

// ===========================================================================
// Before the pages
// ===========================================================================
void AffiliateWindow::BuildLoading() { AddStageTitle("", Tr("Loading…")); }

void AffiliateWindow::BuildUnreachable() {
    const Error& error = programmeError_ ? *programmeError_ : *meError_;
    AddStageTitle(Tr("The store does not answer"), ErrorText(error));
    auto row = Ui::MakeRow("uaRetryRow");
    auto retry = Ui::MakePill("uaRetry", Tr("Try again"), 110, ButtonVariant::Primary);
    retry->onClick = [this]() {
        app_.PostToUIThread([this]() {   // the button is on the page that goes
            const bool programme = programmeError_ || !programme_;
            programmeError_.reset();
            meError_.reset();
            Decide();
            if (programme) LoadProgramme();
            if (SignedIn()) LoadMe();
        });
    };
    row->AddChild(retry);
    row->AddStretchSpacer(1);
    pane_->AddChild(row);
}

void AffiliateWindow::BuildNoProgramme() {
    AddStageTitle(Tr("No affiliate programme"), TrF("{0} runs no affiliate programme at the moment.", client_.Url()));
}

void AffiliateWindow::AddTerms(UltraCanvasContainer& pane) {
    if (!programme_) return;
    const Programme& p = *programme_;
    auto section = Ui::MakeSection("uaTerms", Tr("The programme"));
    auto grid = CreateFormGrid("uaTermsGrid", 4.0f, 18.0f);
    auto add = [&grid](const std::string& id, const std::string& caption, const std::string& text) {
        auto value = Ui::MakeWrapped("uaTerm" + id, text, Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold);
        AddFormRow(grid, "uaTerm" + id, caption, value);
    };
    if (!p.ownHardwarePercent.empty()) add("Hardware", Tr("ULTRA OS hardware"), PercentText(p.ownHardwarePercent));
    if (!p.ownSoftwarePercent.empty()) add("Software", Tr("ULTRA OS software"), PercentText(p.ownSoftwarePercent));
    add("Share", Tr("Other products"), TrF("{0}, and what the publisher adds", PercentText(p.basePercent)));
    add("Link", Tr("A link counts for"), DaysText(p.linkDays));
    add("Sure", Tr("A commission is approved after"), TrF("{0}, for hardware from its delivery", DaysText(p.approvalDays)));
    if (p.holdbackMonths > 0) add("Held", Tr("Held back for refunds"), TrF("{0}, for {1} months", PercentText(p.holdbackPercent), p.holdbackMonths));
    double minimum = 0;
    if (TryParseFloat(p.payoutMinimum, minimum)) add("Minimum", Tr("Paid out from"), UltraLocalisation::FormatNumber(minimum, 2));
    add("Recruits", Tr("From affiliates you bring in"), TrF("{0} of what they earn, on top of it", PercentText(p.superPercent)));
    section->AddContent(grid);
    pane.AddChild(section);
}

void AffiliateWindow::BuildOnceMore() {
    AddStageTitle(Tr("Sign in once more"), meError_ && meError_->status == 401
                                               ? ErrorText(*meError_)
                                               : Tr("You are signed in from before UltraAffiliates was here. Sign in once more to let it show what you earn."));
    auto row = Ui::MakeRow("uaOnceMoreRow", Ui::kControlHeight + 4);
    auto signIn = Ui::MakePill("uaOnceMore", Tr("Sign in with UltraAccount"), 200, ButtonVariant::Primary);
    signIn->onClick = [this]() { StartSignIn(UltraAccount::SignInStart::ChooseAccount); };
    row->AddChild(signIn);
    row->AddStretchSpacer(1);
    pane_->AddChild(row);
}

// ===========================================================================
// Signing in
// ===========================================================================
void AffiliateWindow::BuildSigningIn() {
    AddStageTitle(Tr("Go on in your browser"),
                  signInStart_ == UltraAccount::SignInStart::CreateAccount
                      ? Tr("Create the account there, confirm your address with the link in the mail - opened in the same browser - and allow "
                           "UltraAccount. This window goes on by itself.")
                      : Tr("Sign in there and allow UltraAccount. This window goes on by itself."));
    auto row = Ui::MakeRow("uaWaitingRow", Ui::kControlHeight + 4);
    auto again = Ui::MakePill("uaOpenAgain", Tr("Open the page again"), 150);
    again->onClick = [this]() {
        if (!signInUrl_.empty()) OpenURL(signInUrl_);
    };
    row->AddChild(again);
    auto cancel = Ui::MakePill("uaCancelSignIn", Tr("Cancel"), 100);
    cancel->onClick = [this]() { CancelSignIn(); };
    row->AddChild(cancel);
    row->AddStretchSpacer(1);
    pane_->AddChild(row);
}

void AffiliateWindow::StopSignInThread() {
    if (signInRun_) signInRun_->cancelled = true;
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
}

void AffiliateWindow::StartSignIn(UltraAccount::SignInStart start) {
    StopSignInThread();   // one that was called off a moment ago: it has ended, or does now
    auto run = std::make_shared<SignInRun>();
    signInRun_ = run;
    signInStart_ = start;
    signInUrl_.clear();
    SetNotice("");
    // The thread has its own copy of the client and reaches the window only
    // through the application's queue, which the window outlives.
    signInThread_ = std::thread([this, run, start, client = accountClient_]() {
        const auto open = [this, run](const std::string& url) {
            app_.PostToUIThread([this, run, url]() {
                if (run != signInRun_) return;
                signInUrl_ = url;
                OpenURL(url);
            });
        };
        const Result<UltraAccount::Session> signedIn = client.SignIn(open, [run]() { return run->cancelled.load(); }, start);
        app_.PostToUIThread([this, run, signedIn]() { FinishSignIn(run, signedIn); });
    });
    app_.PostToUIThread([this]() { Decide(); });   // the button is on the page that goes
}

void AffiliateWindow::CancelSignIn() {
    if (signInRun_) signInRun_->cancelled = true;   // FinishSignIn goes back once the wait has ended
}

void AffiliateWindow::FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<UltraAccount::Session>& signedIn) {
    if (run != signInRun_) return;   // an earlier run's answer
    if (signInThread_.joinable()) signInThread_.join();
    signInRun_.reset();
    signInUrl_.clear();
    if (!signedIn) {
        Decide();
        if (signedIn.error.code != "cancelled") SetNotice(UltraAccount::Describe(signedIn.error), true);
        return;
    }
    const bool kept = signedIn.Value().Save();
    if (kept) {
        FollowSession();   // reads it back, as every other application does
    } else {
        session_ = signedIn.Value();
        me_.reset();
        LoadMe();
    }
    Decide();
    if (!kept) SetNotice(Tr("Signed in, but the session could not be kept on this machine"), true);
    if (window_) window_->Show();   // back to the front, from the browser
}

// ===========================================================================
// Applying
// ===========================================================================
namespace {
// What is asked when applying and can be changed later.
void AddDetails(Ui::Form& form, const Profile& now, bool skrill) {
    form.AddLine("website", Tr("Website"), Tr("Where you publish, if it is a website."), now.website);
    form.AddArea("channels", Tr("Where you will share your links"), Tr("A blog, a channel, a newsletter"), now.channels);
    form.AddLine("legal_name", Tr("Name for the payouts"), Tr("Yours, or your company's."), now.legalName);
    form.AddLine("vat_id", Tr("VAT number"), Tr("If you have one."), now.vatId);
    form.AddArea("payout_details", Tr("Bank account"), Tr("The account holder and the IBAN, with the BIC outside the SEPA area."), now.payoutDetails);
    if (skrill) form.AddLine("skrill_email", Tr("Skrill address"), Tr("If you want to be paid through Skrill rather than by transfer."), now.skrillEmail);
}
} // namespace

void AffiliateWindow::BuildApply() {
    AddStageTitle(Tr("Become an affiliate"), TrF("You are signed in as {0}. The store looks at each application and at an identity document, "
                                                 "then your links count.", session_.email));
    auto section = Ui::MakeSection("uaApply", Tr("Your application"));
    form_ = std::make_unique<Ui::Form>("uaForm");
    form_->AddLine("handle", Tr("Your name as an affiliate"), Tr("Your links carry it, and it stays: 3 to 32 letters, digits, dots or underscores."));
    form_->AddLine("phone", Tr("Mobile number"), Tr("With the country's code, digits only: +491701234567."));
    AddDetails(*form_, Profile{}, programme_ && programme_->skrill);
    form_->AddLine("recruiter", Tr("Who told you about it"), Tr("An affiliate's name or their link, if somebody did."));
    section->AddContent(form_->Element());
    // The store's own sentence, in its own words: it is what is agreed to.
    accept_ = UltraCanvasCheckbox::CreateCheckbox("uaAccept", 0, 0, 0, Ui::kControlHeight, Tr("I accept the affiliate terms"), false);
    accept_->layoutItem.SetFlexShrink(0);
    section->AddContent(accept_);
    if (programme_ && !programme_->terms.empty())
        section->AddContent(Ui::MakeWrapped("uaTermsText", programme_->terms, Ui::SizeSmall(), LabelVariant::Muted));
    submit_ = section->AddActionButton("uaSubmit", Tr("Send the application"), [this]() { SendApplication(); }, 120.0f);
    submit_->SetThemeVariant(ButtonVariant::Primary);
    pane_->AddChild(section);
    AddTerms(*pane_);
}

void AffiliateWindow::SendApplication() {
    if (!form_ || !accept_) return;
    if (!accept_->IsChecked()) {
        SetNotice(Tr("Accept the affiliate terms first."), true);
        return;
    }
    Application a;
    a.handle = form_->Value("handle");
    a.phone = form_->Value("phone");
    a.website = form_->Value("website");
    a.channels = form_->Value("channels");
    a.legalName = form_->Value("legal_name");
    a.vatId = form_->Value("vat_id");
    a.payoutDetails = form_->Value("payout_details");
    a.skrillEmail = form_->Value("skrill_email");
    a.recruiter = form_->Value("recruiter");
    a.acceptTerms = true;
    submit_->SetDisabled(true);
    auto wrong = std::make_shared<FieldErrors>();
    async_.Run([client = client_, token = session_.token, a, wrong]() { return client.Apply(token, a, wrong.get()); },
               [this, wrong](const Result<Me>& me) {
                   if (submit_) submit_->SetDisabled(false);
                   if (me) {
                       form_.reset();   // done with: Decide may leave the page
                       GotMe(me.Value());
                       return;
                   }
                   if (Handled(me.error)) return;
                   const std::string rest = form_ ? form_->ShowErrors(*wrong) : std::string();
                   SetNotice(rest.empty() ? ErrorText(me.error) : rest, true);
               },
               pane_alive_);
}

void AffiliateWindow::ChangeProfile(std::function<Result<Me>(const Client& client, const std::string& token)> call, const std::string& done) {
    async_.Run([client = client_, token = session_.token, call = std::move(call)]() { return call(client, token); },
               [this, done](const Result<Me>& me) {
                   if (!me) {
                       if (!Handled(me.error)) SetNotice(ErrorText(me.error), true);
                       return;
                   }
                   form_.reset();
                   GotMe(me.Value());
                   SetNotice(done);
               },
               pane_alive_);
}

void AffiliateWindow::AddReview(UltraCanvasContainer& pane) {
    const Profile& profile = *me_->profile;
    auto phone = Ui::MakeSection("uaPhone", Tr("Your phone number"));
    if (profile.phoneVerified) {
        phone->AddContent(Ui::MakeWrapped("uaPhoneText", TrF("{0} is proven.", profile.phone), Ui::SizeBody()));
    } else if (!programme_->canText) {
        phone->AddContent(Ui::MakeWrapped("uaPhoneText", TrF("The store confirms {0} when it checks your identity.", profile.phone), Ui::SizeBody()));
    } else {
        phone->AddContent(Ui::MakeWrapped("uaPhoneText", TrF("Prove that {0} is yours with a code by text.", profile.phone), Ui::SizeBody()));
        auto row = Ui::MakeRow("uaPhoneRow");
        auto send = Ui::MakePill("uaPhoneSend", Tr("Text me the code"), 150);
        send->onClick = [this]() {
            async_.Run([client = client_, token = session_.token]() { return client.SendPhoneCode(token); },
                       [this](const Result<std::string>& sent) {
                           if (sent) SetNotice(TrF("The code was sent to {0}.", sent.Value()));
                           else if (!Handled(sent.error)) SetNotice(ErrorText(sent.error), true);
                       },
                       pane_alive_);
        };
        row->AddChild(send);
        auto code = CreateTextInput("uaPhoneCode", 0, 0, 120, Ui::kControlHeight);
        code->SetPlaceholder(Tr("Code"));
        code->SetAccessibleName(Tr("Code"));
        code->layoutItem.SetFlexShrink(0);
        UltraCanvasTextInput* typed = code.get();
        const auto confirm = [this, typed]() {
            const std::string entered = Trimmed(typed->GetText());
            if (entered.empty()) return;
            ChangeProfile([entered](const Client& client, const std::string& token) { return client.ConfirmPhone(token, entered); },
                          Tr("Your phone number is proven."));
        };
        code->onEnterPressed = [confirm](const std::string&) {
            confirm();
            return true;
        };
        row->AddChild(code);
        auto button = Ui::MakePill("uaPhoneConfirm", Tr("Confirm"), 100, ButtonVariant::Primary);
        button->onClick = confirm;
        row->AddChild(button);
        row->AddStretchSpacer(1);
        phone->AddContent(row);
    }
    pane.AddChild(phone);

    AddIdentity(pane);
}

// Who somebody is, is checked by UltraVerify where the store has it, and by
// the store itself where it has not.
void AffiliateWindow::AddIdentity(UltraCanvasContainer& pane) {
    const Profile& profile = *me_->profile;
    auto identity = Ui::MakeSection("uaIdentity", Tr("Your identity"));
    std::string text;
    if (!profile.identityUrl.empty() && profile.Waiting())
        text = Tr("UltraVerify checks it once, in a video call: you have to be 18 or older. The store learns that you were checked, not your birthday. Then your profile is active.");
    else if (!profile.identityUrl.empty())
        text = TrF("UltraVerify checks who an affiliate is, once, in a video call. Please have it done by {0}. Your links count and you are paid meanwhile.", DayText(profile.identityBy));
    else if (profile.identityChecked)
        text = Tr("It is checked. The store looks at your application now, and writes to you.");
    else
        text = TrF("The store checks an identity document and writes down what it says; no picture of it is kept. "
                   "It writes to {0} how. Then your profile is active.", me_->email);
    identity->AddContent(Ui::MakeWrapped("uaIdentityText", text, Ui::SizeBody()));
    if (!profile.identityUrl.empty())
        identity->AddActionButton("uaIdentityGo", Tr("Open UltraVerify"), [url = profile.identityUrl]() { OpenURL(url); }, 130.0f)->SetThemeVariant(ButtonVariant::Primary);
    pane.AddChild(identity);
}

// ===========================================================================
// The details
// ===========================================================================
void AffiliateWindow::AddSanction(UltraCanvasContainer& pane, const Sanction& sanction, bool mayAnswer) {
    const std::string id = "uaSanction" + std::to_string(sanction.id);
    std::string title = SanctionLabel(sanction.kind) + ", " + DayText(sanction.at);
    if (!sanction.until.empty()) title = TrF("{0} until {1}", SanctionLabel(sanction.kind), DayText(sanction.until));
    auto card = Ui::MakeSection(id, title);
    const auto add = [&card, &id](const char* part, const std::string& caption, const std::string& text) {
        if (text.empty()) return;
        card->AddContent(Ui::MakeWrapped(id + part + "Caption", caption, Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
        card->AddContent(Ui::MakeWrapped(id + part, text, Ui::SizeBody()));
    };
    add("Rule", Tr("The rule"), sanction.rule);
    add("Facts", Tr("What happened"), sanction.facts);
    add("Money", Tr("The money"), sanction.money);
    add("Said", Tr("What you said to it"), sanction.statement);
    if (mayAnswer) {
        auto said = Ui::MakeArea(id + "Answer", Tr("What you say to it"));
        said->SetPlaceholder(Tr("What you say to it goes on the record, and the store answers by mail."));
        said->layoutItem.SetFlexShrink(0);
        card->AddContent(said);
        card->AddActionButton(id + "Send", Tr("Put it on the record"), [this, typed = said.get(), number = sanction.id]() {
            const std::string text = Trimmed(typed->GetText());
            if (text.empty()) return;
            ChangeProfile([number, text](const Client& client, const std::string& token) { return client.SayTo(token, number, text); },
                          Tr("It is on the record."));
        });
    }
    pane.AddChild(card);
}

void AffiliateWindow::BuildDetails() {
    UltraCanvasContainer& pane = NewPane(Tr("Your details"));
    const Profile& profile = *me_->profile;
    auto section = Ui::MakeSection("uaDetails", profile.handle, Tr("The store pays to what stands here when a payout is made."));
    section->SetTrailing(CreateBadge("uaDetailsState", 0, 0, StateLabel(profile.state), StateVariant(profile.state)));
    AddPayoutWait(*section);
    form_ = std::make_unique<Ui::Form>("uaForm");
    AddDetails(*form_, profile, programme_->skrill || !profile.skrillEmail.empty());
    section->AddContent(form_->Element());
    submit_ = section->AddActionButton("uaSubmit", Tr("Save"), [this]() { SaveDetails(); }, 110.0f);
    submit_->SetThemeVariant(ButtonVariant::Primary);
    pane.AddChild(section);

    if (profile.state == "active" || profile.state == "paused") {
        const bool active = profile.Active();
        auto pause = Ui::MakeSection("uaPause", active ? Tr("Take a break") : Tr("Your profile is paused"),
                                     active ? Tr("While your profile is paused your links win nothing. What you have earned stays yours.")
                                            : Tr("Your links win nothing until you go on. What you have earned stays yours."));
        pause->AddActionButton("uaPauseButton", active ? Tr("Pause") : Tr("Resume"), [this, active]() {
            if (!active) {
                ChangeProfile([](const Client& client, const std::string& token) { return client.Resume(token); }, Tr("Your links count again."));
                return;
            }
            UltraCanvasAlert::Confirm(Tr("Pause your affiliate profile? Your links win nothing until you resume it."), Tr("Pause"),
                                      [this](bool yes) {
                                          if (yes)
                                              ChangeProfile([](const Client& client, const std::string& token) { return client.Pause(token); },
                                                            Tr("Your profile is paused"));
                                      },
                                      window_.get());
        }, 110.0f);
        pane.AddChild(pause);
    }
    if (!profile.sanctions.empty()) {
        pane.AddChild(Ui::MakeWrapped("uaRecordTitle", Tr("The record"), Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
        for (const Sanction& sanction : profile.sanctions) AddSanction(pane, sanction, &sanction == profile.InForce());
    }
}

void AffiliateWindow::SaveDetails() {
    if (!form_) return;
    Details d;
    d.website = form_->Value("website");
    d.channels = form_->Value("channels");
    d.legalName = form_->Value("legal_name");
    d.vatId = form_->Value("vat_id");
    d.payoutDetails = form_->Value("payout_details");
    d.skrill = form_->Has("skrill_email");
    d.skrillEmail = form_->Value("skrill_email");
    submit_->SetDisabled(true);
    auto wrong = std::make_shared<FieldErrors>();
    async_.Run([client = client_, token = session_.token, d, wrong]() { return client.Change(token, d, wrong.get()); },
               [this, wrong](const Result<Me>& me) {
                   if (submit_) submit_->SetDisabled(false);
                   const std::string rest = form_ ? form_->ShowErrors(*wrong) : std::string();
                   if (me) {
                       form_.reset();
                       GotMe(me.Value());
                       SetNotice(Tr("Saved."));
                       return;
                   }
                   if (!Handled(me.error)) SetNotice(rest.empty() ? ErrorText(me.error) : rest, true);
               },
               pane_alive_);
}

} // namespace UltraAffiliates
