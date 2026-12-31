// Apps/UltraAuthenticator/RecoverVaultDialog.cpp
// Version: 0.3.0 - laid out by its content (FormDialog.h)
// Version: 0.2.0 - the colours follow the look (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "RecoverVaultDialog.h"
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

void RecoverVaultDialog::CreateRecoverVaultDialog() {
    CreateForm(Tr("Forgot the master password"), kDialogWidth);
    info_ = store_.LockedRecoveryInfo();

    AddChild(Form::Title("rv-title", Tr("Recover the vault")));

    auto buttons = Form::Buttons("rv-buttons");
    auto closeBtn = Form::Button("rv-close", Tr("Cancel"));
    Theme::StyleSecondary(closeBtn);
    closeBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };

    if (!info_.enabled) {
        AddChild(Form::Caption("rv-off",
                               Tr("Recovery was not turned on for this vault. Without its master password it cannot be opened - by you or by "
                                  "anyone else. If you have a backup file, its own passphrase opens it in a new vault.")));
        buttons->AddChild(closeBtn);
        AddChild(buttons);
        return;
    }

    std::string codeCaption = Tr("Type the recovery code you wrote down when you turned recovery on:");
    // ----- a code from the account -----
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    if (!info_.escrowId.empty()) {
        AddChild(Form::Caption("rv-account-intro",
                               Tr("Your recovery key is kept with your UltraAccount. Choose where the code goes:")));
        const auto keyInfo = UltraAccount::Client(info_.serviceUrl).GetRecoveryKeyInfo(info_.escrowId);
        if (!keyInfo) {
            AddChild(Form::Caption("rv-account-error", UltraAccount::Describe(keyInfo.error)));
        } else {
            auto channels = Form::Row("rv-channels", 12);
            for (const UltraAccount::Channel& channel : keyInfo.Value().channels) {
                auto button = Form::Button("rv-send-" + channel.channel,
                                           channel.channel == "sms" ? TrF("Text {0}", channel.to) : TrF("Mail {0}", channel.to),
                                           (kDialogWidth - 2 * Theme::kMargin - 12) / 2);
                Theme::StyleSecondary(button);
                const std::string name = channel.channel;
                button->onClick = [this, name]() { SendCode(name); };
                channels->AddChild(button);
            }
            AddChild(channels);
        }
        codeInput_ = Form::Input("rv-code");
        AddChild(Form::Field("rv-code", Tr("The code you received"), codeInput_));
        codeCaption = Tr("Or the recovery code you wrote down:");
    }
#endif
    recoveryCodeInput_ = Form::Input("rv-recovery-code");
    recoveryCodeInput_->SetPlaceholder("ABCD-EFGH-…");
    AddChild(Form::Field("rv-recovery-code", codeCaption, recoveryCodeInput_));

    newPassword_ = Form::PasswordInput("rv-new");
    AddChild(Form::Field("rv-new", Tr("New master password"), newPassword_));
    confirmPassword_ = Form::PasswordInput("rv-confirm");
    AddChild(Form::Field("rv-confirm", Tr("New master password again"), confirmPassword_));

    errorLabel_ = Form::ErrorLine("rv-error");
    AddChild(errorLabel_);

    auto recoverBtn = Form::Button("rv-go", Tr("Recover"), 120);
    Theme::StylePrimary(recoverBtn);
    recoverBtn->onClick = [this]() { Recover(); };
    buttons->AddChild(recoverBtn);
    buttons->AddChild(closeBtn);
    AddChild(buttons);
}

void RecoverVaultDialog::SetError(const std::string& text, bool isError) {
    if (!errorLabel_) return;
    errorLabel_->SetText(text);
    Theme::SetInk(errorLabel_, isError ? Theme::Danger : Theme::TextSecondary);
}

void RecoverVaultDialog::SendCode(const std::string& channel) {
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    const auto sent = UltraAccount::Client(info_.serviceUrl).SendRecoveryCode(info_.escrowId, channel);
    if (!sent) {
        SetError(UltraAccount::Describe(sent.error));
        return;
    }
    SetError(TrF("A code went to {0}. It is good for ten minutes.", sent.Value()), false);
#else
    (void)channel;
#endif
}

void RecoverVaultDialog::Recover() {
    std::string next = newPassword_->GetText();
    std::string confirm = confirmPassword_->GetText();
    newPassword_->SetText("");
    confirmPassword_->SetText("");
    if (next.empty()) {
        SetError(Tr("Choose a new master password."));
        return;
    }
    if (next != confirm) {
        Wipe(next);
        Wipe(confirm);
        SetError(Tr("The two passwords do not match."));
        return;
    }
    Wipe(confirm);
    UltraCryptSecureBuffer newPw = UltraCryptSecureBuffer::AdoptString(next);

    UltraCryptSecureBuffer share;
    std::string typedCode = recoveryCodeInput_ ? recoveryCodeInput_->GetText() : std::string();
    if (!typedCode.empty()) {
        const bool parsed = ParseRecoveryCode(typedCode, share);
        Wipe(typedCode);
        if (!parsed) {
            SetError(Tr("That is not a recovery code: 52 letters and digits in groups of four."));
            return;
        }
    } else {
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
        const std::string code = codeInput_ ? codeInput_->GetText() : std::string();
        if (code.empty()) {
            SetError(Tr("Enter the code you received, or your recovery code."));
            return;
        }
        auto released = UltraAccount::Client(info_.serviceUrl).ReleaseRecoveryKey(info_.escrowId, code);
        if (!released) {
            SetError(UltraAccount::Describe(released.error));
            return;
        }
        std::string hex = *released.value;
        const bool parsed = ShareFromHex(hex, share);
        Wipe(hex);
        Wipe(*released.value);
        if (!parsed) {
            SetError(Tr("The account service answered with something that is not a recovery key."));
            return;
        }
#else
        SetError(Tr("Enter your recovery code."));
        return;
#endif
    }

    StoreResult recovered = store_.Recover(share, newPw, now_ ? now_() : 0);
    if (!recovered) {
        SetError(recovered.code == StoreResultCode::AuthenticationFailed
                     ? Tr("That recovery key does not open this vault.")
                     : recovered.message);
        return;
    }
#ifdef ULTRAAUTHENTICATOR_HAVE_ACCOUNT
    // The key has been out: the account's copy goes too, when this machine
    // can ask for that. Otherwise the UltraAccount app lists it to remove.
    if (!info_.escrowId.empty()) {
        const auto session = UltraAccount::CurrentSession();
        if (session) UltraAccount::Client(session.Value().url).DeleteRecoveryKey(session.Value().token, info_.escrowId);
    }
#endif
    CloseDialog(DialogResult::OK);
    if (onRecovered) onRecovered();
}

} // namespace Authenticator
} // namespace UltraCanvas
