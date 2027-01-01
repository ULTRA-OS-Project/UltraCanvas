// Apps/UltraAuthenticator/NewVaultDialog.cpp
// Version: 0.4.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h); room for all four lines of the introduction
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS

#include "NewVaultDialog.h"
#include "BrandHeader.h"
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

void NewVaultDialog::CreateNewVaultDialog() {
    // Over no window: there is none yet (ShowModal centres it on the screen).
    CreateForm(Tr("Set up UltraAuthenticator"), kDialogWidth, /*gate=*/true);

    // The window manager's close button is not a third way out.
    onWindowClosing = [this]() { return created_ || quitting_; };

    AddChild(BrandHeader("nv"));

    // Small type under the title: this is the fine print, not a second title.
    auto heading = Form::Column("nv-heading", 6);
    heading->AddChild(Form::Title("nv-title", Tr("Choose a master password")));
    heading->AddChild(Form::Text("nv-intro",
                                 Tr("It protects every account in this app. Forget it and the accounts "
                                    "are gone - unless you turn on Recovery once the vault is made. It "
                                    "is typed twice, since a typo here would become the password."),
                                 Theme::kSizeSmall, Theme::TextSecondary));
    AddChild(heading);

    const long fieldWidth = kDialogWidth - 2 * Theme::kMargin;
    passwordInput_ = Form::PasswordInput("nv-pw");
    // The meter follows the first field as it is typed. It is advice, not a
    // gate: a short password is the user's decision, and it is theirs to make
    // with the bar in front of them rather than a rule in their way.
    strengthMeter_ = CreateBarStrengthMeter("nv-strength", 0, 0, static_cast<float>(fieldWidth), 18);
    strengthMeter_->LinkToInput(passwordInput_.get());
    strengthMeter_->layoutItem.SetFlexShrink(0);
    auto password = Form::Field("nv-pw", Tr("Master password"), passwordInput_);
    password->layout.SetFlexGap(5);
    password->AddChild(strengthMeter_);
    AddChild(password);

    // Why the bar is short, rule by rule. Also advice only: Create never
    // checks these (PasswordAdvice.h).
    AddChild(PasswordAdvice(*this, "nv", fieldWidth, passwordInput_.get()));

    confirmInput_ = Form::PasswordInput("nv-confirm");
    confirmInput_->onEnterPressed = [this](const std::string&) {
        Accept();
        return true;
    };
    AddChild(Form::Field("nv-confirm", Tr("Confirm master password"), confirmInput_));

    errorLabel_ = Form::ErrorLine("nv-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("nv-buttons");
    auto createBtn = Form::Button("nv-create", Tr("Create"));
    Theme::StylePrimary(createBtn);
    createBtn->onClick = [this]() { Accept(); };
    buttons->AddChild(createBtn);
    auto quitBtn = Form::Button("nv-quit", Tr("Quit"));
    Theme::StyleSecondary(quitBtn);
    quitBtn->onClick = [this]() {
        quitting_ = true;
        if (passwordInput_) passwordInput_->SetText("");
        if (confirmInput_)  confirmInput_->SetText("");
        CloseDialog(DialogResult::Cancel);
        if (onQuit) onQuit();
    };
    buttons->AddChild(quitBtn);
    AddChild(buttons);
}

void NewVaultDialog::ShowModal(UltraCanvasWindowBase* parent) {
    FormDialog::ShowModal(parent);
    if (passwordInput_) SetFocusedElement(passwordInput_.get());
}

void NewVaultDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void NewVaultDialog::Accept() {
    if (created_ || quitting_ || !passwordInput_ || !confirmInput_) return;

    std::string password = passwordInput_->GetText();
    std::string confirm  = confirmInput_->GetText();

    // Local checks first, so a mismatch costs no Argon2id work.
    const bool mismatch = !password.empty() && password != confirm;
    std::string error;
    if (password.empty()) {
        error = Tr("A master password is required.");
    } else if (mismatch) {
        error = Tr("The two passwords do not match.");
    }

    if (error.empty() && onAccept) error = onAccept(password);

    // A mismatch leaves the first field for correction of the second; any
    // other outcome, including success, wipes both.
    WipeAndClear(confirm, confirmInput_);
    if (!mismatch) WipeAndClear(password, passwordInput_);
    else if (!password.empty()) UltraCrypt_SecureZero(&password[0], password.size());

    if (!error.empty()) {
        SetError(error);
        if (mismatch && confirmInput_) SetFocusedElement(confirmInput_.get());
        return;
    }

    created_ = true;
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
