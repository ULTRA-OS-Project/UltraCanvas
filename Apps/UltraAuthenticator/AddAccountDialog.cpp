// Apps/UltraAuthenticator/AddAccountDialog.cpp
// Version: 0.4.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h)
// Version: 0.2.0 - styled from Theme.h like the other dialogs
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "AddAccountDialog.h"
#include "Theme.h"

#include "UltraCrypt/UltraCryptCore.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <string>

namespace UltraCanvas {
namespace Authenticator {

namespace {

// Percent-encodes the characters that would otherwise change the shape of the
// URI. The label and issuer are free text typed by the user, so a ':' or '?'
// in an account name must not be able to invent a new field.
std::string PercentEncode(const std::string& text) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size());
    for (unsigned char c : text) {
        const bool unreserved = std::isalnum(c) || c == '-' || c == '.' ||
                                c == '_' || c == '~' || c == '@';
        if (unreserved) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[(c >> 4) & 0x0F]);
            out.push_back(kHex[c & 0x0F]);
        }
    }
    return out;
}

std::string Trim(const std::string& text) {
    size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return std::string();
    size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

} // namespace

void AddAccountDialog::CreateAddAccountDialog() {
    CreateForm(Tr("Add account"), kDialogWidth);

    AddChild(Form::Caption("add-intro", Tr("Enter the setup key exactly as the service showed it. "
                                           "Spaces and lower case are fine.")));

    issuerInput_ = Form::Input("add-issuer");
    issuerInput_->SetPlaceholder(Tr("Example"));
    AddChild(Form::Field("add-issuer", Tr("Service (issuer)"), issuerInput_));

    accountInput_ = Form::Input("add-account");
    accountInput_->SetPlaceholder("you@example.com");
    AddChild(Form::Field("add-account", Tr("Account name"), accountInput_));

    // Password mode: the setup key is the second factor itself, so it is
    // masked exactly like a password would be.
    secretInput_ = Form::PasswordInput("add-secret");
    AddChild(Form::Field("add-secret", Tr("Setup key"), secretInput_));

    errorLabel_ = Form::ErrorLine("add-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("add-buttons");
    auto addBtn = Form::Button("add-ok", Tr("Add"));
    Theme::StylePrimary(addBtn);
    addBtn->onClick = [this]() { Accept(); };
    buttons->AddChild(addBtn);
    auto cancelBtn = Form::Button("add-cancel", Tr("Cancel"));
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancelBtn);
    AddChild(buttons);
}

void AddAccountDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void AddAccountDialog::Accept() {
    if (!issuerInput_ || !accountInput_ || !secretInput_) return;

    const std::string issuer  = Trim(issuerInput_->GetText());
    const std::string account = Trim(accountInput_->GetText());
    std::string secret        = Trim(secretInput_->GetText());

    if (account.empty()) {
        SetError(Tr("Enter the account name."));
        return;
    }
    if (secret.empty()) {
        SetError(Tr("Enter the setup key."));
        return;
    }

    // Assemble the provisioning URI. Validation deliberately is not repeated
    // here: ParseOtpAuthUri behind AccountStore::AddFromUri is the single
    // gate, so manual entry cannot accept a key the QR path would reject.
    std::string label = PercentEncode(account);
    if (!issuer.empty()) label = PercentEncode(issuer) + ":" + label;

    std::string uri = "otpauth://totp/" + label + "?secret=" + secret;
    if (!issuer.empty()) uri += "&issuer=" + PercentEncode(issuer);

    std::string error;
    if (onAccept) error = onAccept(uri);

    // Wipe the assembled URI and the typed key: both carry the seed.
    UltraCrypt_SecureZero(&uri[0], uri.size());
    if (!secret.empty()) UltraCrypt_SecureZero(&secret[0], secret.size());
    secretInput_->SetText("");

    if (!error.empty()) {
        SetError(error);
        return;
    }
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
