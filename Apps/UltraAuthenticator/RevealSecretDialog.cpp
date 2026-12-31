// Apps/UltraAuthenticator/RevealSecretDialog.cpp
// Version: 0.3.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.2.0 - the colours follow the look (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "RevealSecretDialog.h"
#include "Theme.h"

#include "UltraCrypt/UltraCryptCore.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {
namespace Authenticator {

namespace {

// Pulls the Base32 secret out of an otpauth:// URI for separate display. Most
// services ask for this run of characters, not the whole URI, when enrolling
// by hand.
std::string ExtractSecret(const std::string& uri) {
    const std::string needle = "secret=";
    size_t at = uri.find(needle);
    if (at == std::string::npos) return std::string();
    at += needle.size();
    size_t end = uri.find('&', at);
    if (end == std::string::npos) end = uri.size();
    return uri.substr(at, end - at);
}

void WipeString(std::string& s) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
}

} // namespace

RevealSecretDialog::~RevealSecretDialog() {
    WipeShownSecret();
}

void RevealSecretDialog::CreateRevealSecretDialog(const std::string& displayName) {
    CreateForm(Tr("Show setup key"), kDialogWidth);

    AddChild(Form::Heading("rev-title", displayName));
    promptLabel_ = Form::Caption("rev-prompt",
                                 Tr("The setup key is the second factor itself: anyone who copies it can "
                                    "generate this account's codes forever. Enter your master password to "
                                    "show it."));
    AddChild(promptLabel_);

    step_ = Form::Column("rev-step");
    passwordInput_ = Form::PasswordInput("rev-pw");
    step_->AddChild(Form::Field("rev-pw", Tr("Master password"), passwordInput_));
    AddChild(step_);

    errorLabel_ = Form::ErrorLine("rev-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("rev-buttons");
    showButton_ = Form::Button("rev-ok", Tr("Show"));
    Theme::StylePrimary(showButton_, "show");
    showButton_->onClick = [this]() { Attempt(); };
    buttons->AddChild(showButton_);
    auto closeBtn = Form::Button("rev-close", Tr("Close"));
    Theme::StyleSecondary(closeBtn);
    closeBtn->onClick = [this]() {
        WipeShownSecret();
        CloseDialog(DialogResult::Cancel);
    };
    buttons->AddChild(closeBtn);
    AddChild(buttons);
}

void RevealSecretDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void RevealSecretDialog::Attempt() {
    if (revealed_ || !passwordInput_ || !onReveal) return;

    std::string password = passwordInput_->GetText();
    std::string uri;
    std::string error = onReveal(password, uri);

    WipeString(password);
    passwordInput_->SetText("");

    if (!error.empty()) {
        WipeString(uri);
        SetError(error);
        return;
    }

    SetError("");
    ShowSecret(uri);
    WipeString(uri);
}

void RevealSecretDialog::ShowSecret(const std::string& uri) {
    revealed_ = true;

    // The password step is finished; replace its instructions rather than
    // leaving a stale prompt above the secret.
    if (promptLabel_) {
        promptLabel_->SetText(
            Tr("Enter this on the other device, or scan it there if you can "
               "generate a QR code from the URI below."));
    }
    // The key takes the password field's place. The field is taken away, not
    // hidden: the password has been spent, and so has the button that sent it.
    if (passwordInput_) {
        passwordInput_->SetText("");
        passwordInput_.reset();
    }
    step_->ClearChildren();
    if (showButton_) showButton_->SetVisible(false);
    SetError("");

    // Text inputs rather than labels, because the point of showing this is to
    // copy it, and a label cannot be selected.
    secretField_ = Form::Input("rev-secret");
    secretField_->SetText(ExtractSecret(uri));
    step_->AddChild(Form::Field("rev-secret", Tr("Setup key"), secretField_));

    uriField_ = Form::Input("rev-uri");
    uriField_->SetText(uri);
    step_->AddChild(Form::Field("rev-uri", Tr("Full otpauth:// URI"), uriField_));

    step_->AddChild(Form::Text("rev-warn",
                               Tr("Do not photograph this or paste it into a chat. Close this window "
                                  "once the other device is enrolled."),
                               Theme::kSizeSmall, Theme::Danger));
}

void RevealSecretDialog::WipeShownSecret() {
    // Overwrite before clearing: SetText("") alone would drop the reference
    // and leave the seed in whatever buffer the widget had grown.
    if (secretField_) {
        std::string blanked(secretField_->GetText().size(), 'x');
        secretField_->SetText(blanked);
        secretField_->SetText("");
    }
    if (uriField_) {
        std::string blanked(uriField_->GetText().size(), 'x');
        uriField_->SetText(blanked);
        uriField_->SetText("");
    }
}

} // namespace Authenticator
} // namespace UltraCanvas
