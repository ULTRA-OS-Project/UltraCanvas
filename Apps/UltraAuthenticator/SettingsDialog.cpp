// Apps/UltraAuthenticator/SettingsDialog.cpp
// Version: 0.4.0 - every text in the person's language; laid out by its content (FormDialog.h)
// Version: 0.3.0 - the colours follow the look (Theme.h); the Theme choice stands in its row (it was drawn over
//                  the first heading)
// Version: 0.2.0 - Display has a Theme row: System, Light or Dark for UltraAuthenticator alone
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "SettingsDialog.h"
#include "Theme.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <iterator>
#include <string>

namespace UltraCanvas {
namespace Authenticator {

namespace {

// The idle choices offered, in seconds; 0 is never. A dropdown rather than a
// free number: "lock after 7 minutes" is not a decision anyone needs to make,
// and a typed value would need validation and a way to say "never".
constexpr uint32_t kIdleChoices[] = {60, 120, 300, 600, 1800, 0};

std::string IdleChoiceLabel(uint32_t seconds) {
    return seconds == 0 ? Tr("Never") : TrN("{n} minute", "{n} minutes", seconds / 60);
}

// The entry whose value matches, or the nearest one above it when a hand-
// edited file holds a value not on the list — a shorter timeout is the safe
// direction to round.
int IdleChoiceIndexFor(uint32_t seconds) {
    constexpr int count = static_cast<int>(std::size(kIdleChoices));
    if (seconds == 0) return count - 1;
    for (int i = 0; i + 1 < count; ++i) {
        if (seconds <= kIdleChoices[i]) return i;
    }
    return count - 2;  // 30 minutes
}

// A switch whose text goes on in a second line where it is longer than the
// dialog is wide.
std::shared_ptr<UltraCanvasSwitch> MakeSwitch(const std::string& id, const std::string& text, bool on) {
    auto sw = std::make_shared<UltraCanvasSwitch>(id, 0, 0, 0, 0, text);
    sw->SetLabelWrap(true);
    sw->SetChecked(on);
    sw->layoutItem.SetFlexShrink(0);
    CSSLayout::BoxConstraints limits;
    limits.minHeight = CSSLayout::Dimension::Px(26);
    sw->boxConstraints = limits;
    Theme::StyleSwitch(sw);
    return sw;
}

} // namespace

void SettingsDialog::CreateSettingsDialog(const Preferences& current) {
    original_ = current;
    CreateForm(Tr("Settings"), kDialogWidth);

    constexpr float kControlWidth = 206;

    AddChild(Form::Heading("set-lock-hd", Tr("Locking")));

    idleDropdown_ = std::make_shared<UltraCanvasDropdown>("set-idle", 0, 0, kControlWidth, 30);
    for (uint32_t seconds : kIdleChoices) {
        idleDropdown_->AddItem(IdleChoiceLabel(seconds), std::to_string(seconds));
    }
    idleDropdown_->SetSelectedIndex(IdleChoiceIndexFor(current.idleLockSeconds),
                                    /*runNotifications=*/false);
    Theme::StyleDropdown(idleDropdown_);
    AddChild(Form::Setting("set-idle", Tr("Lock after no input for"), idleDropdown_));

    minimizeSwitch_ = MakeSwitch("set-minimize", Tr("Lock when the window is minimised"), current.lockOnMinimize);
    AddChild(minimizeSwitch_);

    AddChild(Form::Text("set-lock-note",
                        Tr("Locking drops the decrypted accounts from memory; the master "
                           "password is needed to show codes again."),
                        Theme::kSizeSmall, Theme::TextMuted));

    auto display = Form::Heading("set-disp-hd", Tr("Display"));
    display->SetMargin(6, 0, 0, 0);
    AddChild(display);

    hideSwitch_ = MakeSwitch("set-hide", Tr("Hide codes until a card is clicked"), current.hideCodes);
    AddChild(hideSwitch_);

    // The application's own look, whatever the desktop shows. It is not one
    // of the preferences this dialog saves: a choice applies at once.
    auto lookDropdown = CreateAppLookDropdown("set-theme", kControlWidth, 30);
    Theme::StyleDropdown(lookDropdown);
    AddChild(Form::Setting("set-theme", AppLookCaption(), lookDropdown));

    auto buttons = Form::Buttons("set-buttons");
    buttons->SetMargin(10, 0, 0, 0);
    auto saveBtn = Form::Button("set-save", Tr("Save"));
    Theme::StylePrimary(saveBtn);
    saveBtn->onClick = [this]() { Save(); };
    buttons->AddChild(saveBtn);
    auto cancelBtn = Form::Button("set-cancel", Tr("Cancel"));
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [this]() { CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancelBtn);
    AddChild(buttons);
}

Preferences SettingsDialog::Collect() const {
    Preferences edited = original_;
    if (idleDropdown_) {
        const int index = idleDropdown_->GetSelectedIndex();
        if (index >= 0 && index < static_cast<int>(std::size(kIdleChoices))) {
            edited.idleLockSeconds = kIdleChoices[index];
        }
    }
    if (minimizeSwitch_) edited.lockOnMinimize = minimizeSwitch_->IsChecked();
    if (hideSwitch_)     edited.hideCodes      = hideSwitch_->IsChecked();
    return edited;
}

void SettingsDialog::Save() {
    const Preferences edited = Collect();
    if (edited != original_ && onSave) onSave(edited);
    CloseDialog(DialogResult::OK);
}

} // namespace Authenticator
} // namespace UltraCanvas
