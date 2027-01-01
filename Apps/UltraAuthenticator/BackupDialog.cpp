// Apps/UltraAuthenticator/BackupDialog.cpp
// Version: 0.3.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.2.0 - the colours follow the look (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "BackupDialog.h"
#include "Theme.h"

#include "UltraCrypt/UltraCryptCore.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {
namespace Authenticator {

namespace {

void WipeAndClear(std::string& s,
                  const std::shared_ptr<UltraCanvasTextInput>& input) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
    if (input) input->SetText("");
}

} // namespace

void BackupDialog::CreateBackupDialog() {
    const bool exporting = (mode_ == Mode::Export);
    CreateForm(exporting ? Tr("Back up accounts") : Tr("Restore accounts"), kDialogWidth);

    AddChild(Form::Caption("bk-intro",
        exporting ? Tr("This writes every account to one encrypted file. Keep it "
                       "somewhere safe: anyone who has both the file and its passphrase "
                       "has all of your second factors.")
                  : Tr("This adds the accounts from a backup file. Accounts you already "
                       "have are kept as they are, never replaced.")));

    if (exporting) {
        masterInput_ = Form::PasswordInput("bk-master");
        AddChild(Form::Field("bk-master", Tr("Master password"), masterInput_));
    }

    passphraseInput_ = Form::PasswordInput("bk-pass");
    AddChild(Form::Field("bk-pass", exporting ? Tr("New backup passphrase") : Tr("Backup passphrase"),
                         passphraseInput_));

    if (exporting) {
        confirmInput_ = Form::PasswordInput("bk-confirm");
        AddChild(Form::Field("bk-confirm", Tr("Confirm backup passphrase"), confirmInput_));

        AddChild(Form::Text("bk-note",
                            Tr("Use a different passphrase from your master password — a backup "
                               "travels, and this one is refused if they match."),
                            Theme::kSizeSmall, Theme::TextMuted));
    }

    errorLabel_ = Form::ErrorLine("bk-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("bk-buttons");
    auto okBtn = Form::Button("bk-ok", exporting ? Tr("Back up…") : Tr("Restore…"), 110);
    Theme::StylePrimary(okBtn, exporting ? "backup" : "restore");
    okBtn->onClick = [this]() { Accept(); };
    buttons->AddChild(okBtn);
    auto cancelBtn = Form::Button("bk-cancel", Tr("Cancel"));
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancelBtn);
    AddChild(buttons);
}

void BackupDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void BackupDialog::Accept() {
    if (!passphraseInput_) return;

    std::string master     = masterInput_ ? masterInput_->GetText() : std::string();
    std::string passphrase = passphraseInput_->GetText();
    std::string confirm    = confirmInput_ ? confirmInput_->GetText() : std::string();

    // Everything checkable locally is checked first, so an obvious typo costs
    // nothing: the handler behind this runs Argon2id at least once.
    std::string error;
    if (passphrase.empty()) {
        error = Tr("Enter the backup passphrase.");
    } else if (mode_ == Mode::Export) {
        if (master.empty()) {
            error = Tr("Enter the master password of this vault.");
        } else if (passphrase != confirm) {
            error = Tr("The two passphrases do not match.");
        }
    }

    if (error.empty() && onConfirm) error = onConfirm(master, passphrase);

    // Wipe unconditionally. Between them these two open the vault and every
    // backup ever written from it.
    WipeAndClear(master, masterInput_);
    WipeAndClear(passphrase, passphraseInput_);
    WipeAndClear(confirm, confirmInput_);

    if (!error.empty()) {
        SetError(error);
        return;
    }
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
