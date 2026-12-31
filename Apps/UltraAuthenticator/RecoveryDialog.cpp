// Apps/UltraAuthenticator/RecoveryDialog.cpp
// Version: 0.4.0 - laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h)
// Version: 0.2.0 - the machine's UltraAccount session (the UltraAccount app
//                  signs in, in the browser); no password is typed here
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "RecoveryDialog.h"
#include "RecoveryCode.h"
#include "Theme.h"

#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCrypt/UltraCryptCore.h"

#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
#include "UltraAccountClient.h"
#endif

namespace UltraCanvas {
namespace Authenticator {

namespace {

void Wipe(std::string& s) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
}

} // namespace

RecoveryDialog::~RecoveryDialog() {
    ClearCode();
}

void RecoveryDialog::CreateRecoveryDialog() {
    CreateForm(Tr("Recovery from a forgotten password"), kDialogWidth);

    AddChild(Form::Title("rec-title", Tr("Recovery")));
    stateLabel_ = Form::Heading("rec-state", "");
    AddChild(stateLabel_);
    AddChild(Form::Caption("rec-intro",
                           Tr("A code to your UltraAccount email, or the recovery code shown below, opens the vault once, to set a new "
                              "password. Neither opens anything without this vault file.")));

    auto account = Form::Column("rec-account-box", 6);
    useAccount_ = std::make_shared<UltraCanvasCheckbox>("rec-use-account", 0, 0, 0, 0,
                                                        Tr("Keep the recovery key with my UltraAccount"));
    useAccount_->SetLabelWrap(true);
    useAccount_->layoutItem.SetFlexShrink(0);
    account->AddChild(useAccount_);
    accountLabel_ = Form::Caption("rec-account", "");
    account->AddChild(accountLabel_);
    AddChild(account);

    masterInput_ = Form::PasswordInput("rec-master");
    AddChild(Form::Field("rec-master", Tr("Master password of this vault"), masterInput_));

    codeBox_ = Form::Column("rec-code-box", 6);
    codeCaption_ = Form::Caption("rec-code-lbl", "");
    codeBox_->AddChild(codeCaption_);
    codeLabel_ = Form::Heading("rec-code", "");
    codeLabel_->SetFont(Theme::kCodeFont, Theme::kSizeBody, FontWeight::Bold);
    Theme::SetInk(codeLabel_, Theme::CodeText);
    codeBox_->AddChild(codeLabel_);
    codeBox_->SetVisible(false);
    AddChild(codeBox_);

    errorLabel_ = Form::ErrorLine("rec-error");
    AddChild(errorLabel_);

    auto changes = Form::Row("rec-left", 12);
    onButton_ = Form::Button("rec-on", Tr("Turn on"), 130);
    Theme::StylePrimary(onButton_);
    onButton_->onClick = [this]() { TurnOn(); };
    changes->AddChild(onButton_);
    offButton_ = Form::Button("rec-off", Tr("Turn off"), 130);
    Theme::StyleSecondary(offButton_);
    offButton_->onClick = [this]() { TurnOff(); };
    changes->AddChild(offButton_);

    auto buttons = Form::Buttons("rec-right");
    auto closeBtn = Form::Button("rec-close", Tr("Close"));
    Theme::StyleSecondary(closeBtn);
    closeBtn->onClick = [this]() {
        ClearCode();
        CloseDialog(DialogResult::OK);
    };
    buttons->AddChild(closeBtn);
    AddChild(Form::Ends("rec-buttons", changes, buttons));

    Refresh();
}

void RecoveryDialog::Refresh() {
    const VaultRecoveryInfo info = store_.GetRecoveryInfo();
    if (!info.enabled) {
        stateLabel_->SetText(Tr("Recovery is off: without the master password, this vault cannot be opened."));
        Theme::SetInk(stateLabel_, Theme::Danger);
    } else if (info.escrowId.empty()) {
        stateLabel_->SetText(Tr("Recovery is on, with the recovery code you wrote down."));
        Theme::SetInk(stateLabel_, Theme::CountdownCalm);
    } else {
        stateLabel_->SetText(Tr("Recovery is on: a code to your UltraAccount, or the recovery code you wrote down."));
        Theme::SetInk(stateLabel_, Theme::CountdownCalm);
    }
    onButton_->SetText(info.enabled ? Tr("Renew") : Tr("Turn on"));
    offButton_->SetDisabled(!info.enabled);

#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    // Signing in to the account is the UltraAccount app's, in the browser:
    // no account password is typed into this application.
    const UltraAccount::Session session = UltraAccount::Session::Load();
    const bool signedIn = session.SignedIn();
    accountLabel_->SetText(signedIn ? TrF("Signed in to UltraAccount as {0}.", session.email)
                                    : Tr("Not signed in on this machine: sign in with the UltraAccount app, then open this again."));
    useAccount_->SetChecked(signedIn);
    useAccount_->SetDisabled(!signedIn);
#else
    accountLabel_->SetText(Tr("This build has no UltraAccount: recovery works with the recovery code alone."));
    useAccount_->SetChecked(false);
    useAccount_->SetDisabled(true);
#endif
}

void RecoveryDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void RecoveryDialog::ClearCode() {
    if (!codeLabel_) return;
    std::string shown = codeLabel_->GetText();
    Wipe(shown);
    codeLabel_->SetText("");
    if (codeCaption_) codeCaption_->SetText("");
    if (codeBox_) codeBox_->SetVisible(false);
}

void RecoveryDialog::TurnOn() {
    SetError("");
    ClearCode();
    std::string master = masterInput_->GetText();
    masterInput_->SetText("");
    if (master.empty()) {
        SetError(Tr("Enter the master password of this vault."));
        return;
    }
    UltraCryptSecureBuffer masterPw = UltraCryptSecureBuffer::AdoptString(master);

    UltraCryptSecureBuffer share;
    if (!UltraCrypt_RandomSecureBuffer(kRecoveryShareBytes, share)) {
        SetError(Tr("Could not draw a recovery key."));
        return;
    }

    std::string escrowId;
    std::string serviceUrl;
    const std::string previousEscrow = store_.GetRecoveryInfo().escrowId;
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    UltraAccount::Session session;
    if (useAccount_->IsChecked()) {
        // Check the master password before anything leaves the machine.
        StoreResult verified = store_.VerifyPassword(masterPw);
        if (!verified) {
            SetError(verified.message);
            return;
        }
        // The machine's session, its access token renewed when it has run out.
        const auto current = UltraAccount::CurrentSession();
        if (!current) {
            SetError(UltraAccount::Describe(current.error));
            Refresh();   // signed out meanwhile: the dialog says so
            return;
        }
        session = current.Value();
        UltraAccount::Client client(session.url);
        std::string hex = ShareToHex(share);
        const auto stored = client.StoreRecoveryKey(session.token, "UltraAuthenticator", UltraAccount::DefaultDeviceName(), hex);
        Wipe(hex);
        if (!stored) {
            SetError(UltraAccount::Describe(stored.error));
            return;
        }
        escrowId = stored.Value().id;
        serviceUrl = session.url;
    }
#endif

    StoreResult enabled = store_.EnableRecovery(masterPw, share, escrowId, serviceUrl);
    if (!enabled) {
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
        // The key the account now holds opens nothing: take it back.
        if (!escrowId.empty()) UltraAccount::Client(serviceUrl).DeleteRecoveryKey(session.token, escrowId);
#endif
        SetError(enabled.message);
        return;
    }
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    // A renewal: the account's copy of the previous key is spent.
    if (!previousEscrow.empty() && previousEscrow != escrowId && session.SignedIn()) {
        UltraAccount::Client(session.url).DeleteRecoveryKey(session.token, previousEscrow);
    }
#else
    (void)previousEscrow;
#endif

    codeCaption_->SetText(Tr("Your recovery code. Write it down and keep it away from this computer: it is shown only now, "
                             "and with this vault file it opens your second factors."));
    codeLabel_->SetText(FormatRecoveryCode(share));
    codeBox_->SetVisible(true);
    Refresh();
    if (onChanged) onChanged(escrowId.empty() ? Tr("Recovery is on, with the recovery code.")
                                              : Tr("Recovery is on: the key is kept with your UltraAccount."));
}

void RecoveryDialog::TurnOff() {
    SetError("");
    ClearCode();
    std::string master = masterInput_->GetText();
    masterInput_->SetText("");
    if (master.empty()) {
        SetError(Tr("Enter the master password of this vault."));
        return;
    }
    UltraCryptSecureBuffer masterPw = UltraCryptSecureBuffer::AdoptString(master);
    const VaultRecoveryInfo before = store_.GetRecoveryInfo();
    StoreResult disabled = store_.DisableRecovery(masterPw);
    if (!disabled) {
        SetError(disabled.message);
        return;
    }
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    if (!before.escrowId.empty()) {
        const auto session = UltraAccount::CurrentSession();
        if (session) UltraAccount::Client(session.Value().url).DeleteRecoveryKey(session.Value().token, before.escrowId);
    }
#else
    (void)before;
#endif
    Refresh();
    if (onChanged) onChanged(Tr("Recovery is off."));
}

} // namespace Authenticator
} // namespace UltraCanvas
