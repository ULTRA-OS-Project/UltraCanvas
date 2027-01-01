// Apps/UltraAuthenticator/EditAccountDialog.cpp
// Version: 0.3.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.2.0 - the colours follow the look (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "EditAccountDialog.h"
#include "Theme.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <string>

namespace UltraCanvas {
namespace Authenticator {

namespace {

std::string Trim(const std::string& text) {
    size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return std::string();
    size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

// Parses a bounded unsigned field. Returns false on anything that is not a
// plain run of digits, so "30abc" is rejected rather than quietly read as 30.
bool ParseBounded(const std::string& text, uint64_t low, uint64_t high,
                  uint64_t& out) {
    const std::string t = Trim(text);
    if (t.empty() || t.size() > 20) return false;
    uint64_t value = 0;
    for (char c : t) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<uint64_t>(c - '0');
        if (value > high) return false;
    }
    if (value < low) return false;
    out = value;
    return true;
}

} // namespace

void EditAccountDialog::CreateEditAccountDialog(const Otp::Parameters& current) {
    current_ = current;
    CreateForm(Tr("Edit account"), kDialogWidth);

    // --- Label ------------------------------------------------------------
    auto name = Form::Column("edit-name", 4);
    name->AddChild(Form::Heading("edit-sec1", Tr("Name")));
    name->AddChild(Form::Text("edit-name-help", Tr("Only affects how this account is shown here."),
                              Theme::kSizeSmall, Theme::TextMuted));
    AddChild(name);

    issuerInput_ = Form::Input("edit-issuer");
    issuerInput_->SetText(current.issuer);
    accountInput_ = Form::Input("edit-account");
    accountInput_->SetText(current.accountName);
    AddChild(Form::Halves("edit-names", Form::Field("edit-issuer", Tr("Service (issuer)"), issuerInput_),
                          Form::Field("edit-account", Tr("Account name"), accountInput_)));

    // --- Parameters -------------------------------------------------------
    auto settings = Form::Column("edit-settings", 4);
    settings->SetMargin(6, 0, 0, 0);
    settings->AddChild(Form::Heading("edit-sec2", Tr("Code settings")));
    settings->AddChild(Form::Text("edit-warn",
                                  Tr("These must match what the service expects. Changing them does not "
                                     "tell the service anything — a wrong value just produces codes it "
                                     "will reject."),
                                  Theme::kSizeSmall, Theme::Danger));
    AddChild(settings);

    digitsDrop_ = std::make_shared<UltraCanvasDropdown>("edit-digits", 0, 0, 0, Form::kFieldHeight);
    digitsDrop_->AddItem("6");
    digitsDrop_->AddItem("7");
    digitsDrop_->AddItem("8");
    digitsDrop_->SetSelectedIndex(
        static_cast<int>(current.digits) - static_cast<int>(Otp::kMinDigits),
        false);
    Theme::StyleDropdown(digitsDrop_);

    algorithmDrop_ = std::make_shared<UltraCanvasDropdown>("edit-alg", 0, 0, 0, Form::kFieldHeight);
    algorithmDrop_->AddItem("SHA-1");
    algorithmDrop_->AddItem("SHA-256");
    algorithmDrop_->AddItem("SHA-512");
    algorithmDrop_->SetSelectedIndex(static_cast<int>(current.algorithm), false);
    Theme::StyleDropdown(algorithmDrop_);
    AddChild(Form::Halves("edit-code", Form::Field("edit-digits", Tr("Digits"), digitsDrop_),
                          Form::Field("edit-alg", Tr("Algorithm"), algorithmDrop_)));

    // Period applies to TOTP; counter applies to HOTP. Only one of the two can
    // ever be meaningful, so only the relevant one is built.
    if (current.type == Otp::Type::Totp) {
        periodInput_ = Form::Input("edit-period");
        periodInput_->SetText(std::to_string(current.periodSeconds));
        AddChild(Form::Halves("edit-step", Form::Field("edit-period", Tr("Period (seconds)"), periodInput_),
                              Form::Column("edit-period-side")));
    } else {
        counterInput_ = Form::Input("edit-counter");
        counterInput_->SetText(std::to_string(current.counter));
        auto step = Form::Column("edit-counter-step", 4);
        step->AddChild(Form::Halves("edit-step", Form::Field("edit-counter", Tr("Counter"), counterInput_),
                                    Form::Column("edit-counter-side")));
        // Below the row, not beside the counter: half the dialog is three lines of it in German.
        step->AddChild(Form::Text("edit-counter-help", Tr("Set this only to resynchronise with the service."),
                                  Theme::kSizeSmall, Theme::TextMuted));
        AddChild(step);
    }

    errorLabel_ = Form::ErrorLine("edit-error");
    AddChild(errorLabel_);

    auto buttons = Form::Buttons("edit-buttons");
    auto saveBtn = Form::Button("edit-ok", Tr("Save"));
    Theme::StylePrimary(saveBtn);
    saveBtn->onClick = [this]() { Accept(); };
    buttons->AddChild(saveBtn);
    auto cancelBtn = Form::Button("edit-cancel", Tr("Cancel"));
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancelBtn);
    AddChild(buttons);
}

void EditAccountDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void EditAccountDialog::Accept() {
    if (!issuerInput_ || !accountInput_) return;

    // Start from what the account already is, so any field this dialog does
    // not offer survives the edit untouched.
    Otp::Parameters edited = current_;
    edited.issuer      = Trim(issuerInput_->GetText());
    edited.accountName = Trim(accountInput_->GetText());

    if (edited.accountName.empty()) {
        SetError(Tr("Enter the account name."));
        return;
    }

    if (digitsDrop_) {
        const int index = digitsDrop_->GetSelectedIndex();
        if (index >= 0) {
            edited.digits = Otp::kMinDigits + static_cast<uint32_t>(index);
        }
    }
    if (algorithmDrop_) {
        const int index = algorithmDrop_->GetSelectedIndex();
        if (index >= 0) {
            edited.algorithm = static_cast<Otp::Algorithm>(index);
        }
    }

    if (periodInput_) {
        uint64_t period = 0;
        if (!ParseBounded(periodInput_->GetText(), Otp::kMinPeriodSeconds,
                          Otp::kMaxPeriodSeconds, period)) {
            SetError(TrF("The period must be a whole number between {0} and {1} seconds.",
                         Otp::kMinPeriodSeconds, Otp::kMaxPeriodSeconds));
            return;
        }
        edited.periodSeconds = static_cast<uint32_t>(period);
    }

    if (counterInput_) {
        uint64_t counter = 0;
        if (!ParseBounded(counterInput_->GetText(), 0,
                          static_cast<uint64_t>(-1) / 2, counter)) {
            SetError(Tr("The counter must be a whole number."));
            return;
        }
        edited.counter = counter;
    }

    std::string error;
    if (onAccept) error = onAccept(edited);
    if (!error.empty()) {
        SetError(error);
        return;
    }
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
