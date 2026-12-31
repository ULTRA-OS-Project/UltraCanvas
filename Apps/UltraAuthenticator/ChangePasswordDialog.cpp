// Apps/UltraAuthenticator/ChangePasswordDialog.cpp
// Version: 0.4.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h)
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS

#include "ChangePasswordDialog.h"
#include "PasswordAdvice.h"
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

void ChangePasswordDialog::CreateChangePasswordDialog() {
    CreateForm(Tr("Change master password"), kDialogWidth);

    AddChild(Form::Caption("cpw-intro",
                           Tr("This re-encrypts the vault with a key derived from the new password. "
                              "Copies of the old file stay readable with the old password.")));

    currentInput_ = Form::PasswordInput("cpw-current");
    AddChild(Form::Field("cpw-current", Tr("Current password"), currentInput_));
    nextInput_ = Form::PasswordInput("cpw-next");
    AddChild(Form::Field("cpw-next", Tr("New password"), nextInput_));
    // The same safe-password checklist as the new-vault screen, under the
    // new password only. Advice: Change never requires it.
    AddChild(PasswordAdvice(*this, "cpw", kDialogWidth - 2 * Theme::kMargin, nextInput_.get()));
    confirmInput_ = Form::PasswordInput("cpw-confirm");
    AddChild(Form::Field("cpw-confirm", Tr("Confirm new password"), confirmInput_));

    errorLabel_ = Form::ErrorLine("cpw-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("cpw-buttons");
    auto okBtn = Form::Button("cpw-ok", Tr("Change"));
    Theme::StylePrimary(okBtn);
    okBtn->onClick = [this]() { Accept(); };
    buttons->AddChild(okBtn);
    auto cancelBtn = Form::Button("cpw-cancel", Tr("Cancel"));
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancelBtn);
    AddChild(buttons);
}

void ChangePasswordDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void ChangePasswordDialog::Accept() {
    if (!currentInput_ || !nextInput_ || !confirmInput_) return;

    std::string current = currentInput_->GetText();
    std::string next    = nextInput_->GetText();
    std::string confirm = confirmInput_->GetText();

    // Check what can be checked locally first, so an obvious typo does not
    // cost the ~100 ms Argon2id verification behind onAccept.
    std::string localError;
    if (next.empty()) {
        localError = Tr("Choose a new master password.");
    } else if (next != confirm) {
        localError = Tr("The two passwords do not match.");
    } else if (next == current) {
        localError = Tr("The new password is the same as the current one.");
    }

    std::string error = localError;
    if (error.empty() && onAccept) error = onAccept(current, next);

    // Wipe unconditionally: these are the keys to every second factor in the
    // vault, and a failed attempt is no reason to leave them in a widget.
    WipeAndClear(current, currentInput_);
    WipeAndClear(next, nextInput_);
    WipeAndClear(confirm, confirmInput_);

    if (!error.empty()) {
        SetError(error);
        return;
    }
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
