// Apps/UltraAuthenticator/LockScreenDialog.cpp
// Version: 0.4.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h)
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS

#include "LockScreenDialog.h"

#include "UltraLocalisation/UltraLocalisation.h"
#include "BrandHeader.h"
#include "Theme.h"

#include "UltraCrypt/UltraCryptCore.h"

namespace UltraCanvas {
namespace Authenticator {

namespace {

void WipeString(std::string& s) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
}

} // namespace

void LockScreenDialog::CreateLockScreenDialog(const std::string& message) {
    CreateForm("UltraAuthenticator — " + Tr("Locked"), kDialogWidth, /*gate=*/true);

    // The window manager's close button lands here. Refuse it unless the
    // dialog is closing itself; otherwise "close the lock screen" would be a
    // way past the lock.
    onWindowClosing = [this]() { return unlocked_ || quitting_; };

    AddChild(BrandHeader("lock"));

    auto heading = Form::Column("lock-heading", 6);
    heading->AddChild(Form::Title("lock-title", Tr("Locked")));
    reasonLabel_ = Form::Text("lock-reason", message, Theme::kSizeSmall, Theme::TextSecondary);
    heading->AddChild(reasonLabel_);
    AddChild(heading);

    passwordInput_ = Form::PasswordInput("lock-pw");
    passwordInput_->onEnterPressed = [this](const std::string&) {
        Attempt();
        return true;
    };
    AddChild(Form::Field("lock-pw", Tr("Master password"), passwordInput_));

    errorLabel_ = Form::ErrorLine("lock-error", 34);
    AddChild(errorLabel_);

    // Recovery is offered whatever the vault's state: the dialog it opens says
    // when recovery was never turned on, which is itself what a person who
    // forgot the password needs to hear.
    auto forgot = Form::Row("lock-left");
    auto forgotBtn = Form::Button("lock-forgot", Tr("Forgot password"), 0);
    Theme::StyleButton(forgotBtn, &Theme::GhostButton);
    forgotBtn->onClick = [this]() {
        if (onForgot && !unlocked_ && !quitting_) onForgot();
    };
    forgot->AddChild(forgotBtn);

    auto buttons = Form::Buttons("lock-right");
    unlockButton_ = Form::Button("lock-unlock", Tr("Unlock"));
    Theme::StylePrimary(unlockButton_);
    unlockButton_->onClick = [this]() { Attempt(); };
    buttons->AddChild(unlockButton_);
    auto quitBtn = Form::Button("lock-quit", Tr("Quit"));
    Theme::StyleSecondary(quitBtn);
    quitBtn->onClick = [this]() {
        quitting_ = true;
        if (passwordInput_) passwordInput_->SetText("");
        CloseDialog(DialogResult::Cancel);
        if (onQuit) onQuit();
    };
    buttons->AddChild(quitBtn);
    AddChild(Form::Ends("lock-buttons", forgot, buttons));

    RefreshWaitState();
}

void LockScreenDialog::CompleteUnlock() {
    if (unlocked_ || quitting_) return;
    if (passwordInput_) passwordInput_->SetText("");
    unlocked_ = true;
    CloseDialog(DialogResult::OK);
}

void LockScreenDialog::ShowModal(UltraCanvasWindowBase* parent) {
    FormDialog::ShowModal(parent);
    if (passwordInput_) SetFocusedElement(passwordInput_.get());
}

void LockScreenDialog::SetError(const std::string& text) {
    if (errorLabel_) errorLabel_->SetText(text);
}

void LockScreenDialog::RefreshWaitState() {
    const uint32_t wait = onQueryWait ? onQueryWait() : 0;
    if (unlockButton_) unlockButton_->SetDisabled(wait > 0);
    if (wait != lastWaitShown_) {
        // Only rewrite the label when the number changes, so a typed error
        // message is not clobbered every second while no delay is running.
        if (wait > 0) {
            SetError(TrN("Too many wrong passwords. Try again in {n} second.",
                         "Too many wrong passwords. Try again in {n} seconds.", wait));
        } else if (lastWaitShown_ > 0) {
            SetError("");
        }
        lastWaitShown_ = wait;
    }
}

void LockScreenDialog::Tick() {
    if (unlocked_ || quitting_) return;
    RefreshWaitState();
}

void LockScreenDialog::Attempt() {
    if (unlocked_ || quitting_ || !passwordInput_ || !onUnlock) return;

    std::string password = passwordInput_->GetText();
    passwordInput_->SetText("");

    if (password.empty()) {
        WipeString(password);
        SetError(Tr("Enter the master password."));
        return;
    }

    std::string error = onUnlock(password);
    WipeString(password);

    if (!error.empty()) {
        SetError(error);
        // A failure may have started a delay; grey the button right away
        // rather than on the next tick, so the state on screen matches. When
        // a delay is running its countdown replaces the error text.
        RefreshWaitState();
        return;
    }

    unlocked_ = true;
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
