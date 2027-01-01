// Apps/UltraSocial/ui/UltraSocialSettingsDialog.cpp
// Version: 0.4.0 - every text goes through Tr
// Version: 0.3.0 - a dark look: the headings, the captions, the fields and
//                  the hint box take their colours from the look in force,
//                  and again when Theme is changed here
// Version: 0.2.0 - Display > Theme: System, Light or Dark for UltraSocial alone
// Version: 0.1.0 - sign-in settings set as standard, editable here
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraSocialSettingsDialog.h"
#include "UltraSocialTheme.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpacer.h"
#include "UltraCanvasTextInput.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>
#include <string>

using namespace UltraCanvas;

namespace UltraSocial {

void SettingsDialog::Show(UltraCanvasWindowBase* parent,
                          const SignInSettings& current,
                          std::function<void(const SignInSettings&)> onSave) {
    DialogConfig config;
    config.title      = Tr("Settings");
    config.width      = 540;
    config.height     = 540;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    // Raw pointer for the button callbacks: the dialog owns its buttons.
    auto* dlg = dialog.get();

    dialog->layout.SetFlexColumn()
                  .SetFlexGap(12)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(16);

    dialog->AddChild(Theme::MakeWrapped(
        "stIntro",
        Tr("Used for every account you add. They come set as standard - change "
           "them only to use a different server or your own app registration."),
        Theme::kSizeBody, Theme::TextSecondary));

    auto form = CreateFormGrid("stForm", 8.0f, 8.0f);

    auto heading = [&form](const std::string& id, const std::string& text) {
        AddFormWideRow(form, Theme::MakeText(id, text, Theme::kSizeBody,
                                             Theme::TextPrimary, FontWeight::Bold));
    };
    auto field = [&form](const std::string& id, const std::string& caption,
                         const std::string& value, const std::string& placeholder,
                         bool secret) {
        auto input = secret ? CreatePasswordInput(id, 0, 0, 0, 28)
                            : CreateTextInput(id, 0, 0, 0, 28);
        Theme::StyleInput(input);
        input->SetText(value);
        input->SetPlaceholder(placeholder);
        auto label = CreateFormCaption(id + "Label", caption);
        label->SetFontSize(Theme::kSizeBody);
        Theme::Ink(label, Theme::TextSecondary);
        AddFormRow(form, label, input);
        return input;
    };

    heading("stServers", Tr("Default servers"));
    auto mastodon = field("stMastodon", Tr("Mastodon instance"), current.mastodonInstance,
                          "mastodon.social", false);
    auto bluesky  = field("stBluesky", Tr("Bluesky server"), current.blueskyServer,
                          "bsky.social", false);

    heading("stApps", Tr("App registrations"));
    auto reddit   = field("stReddit", TrF("{0} client ID", "Reddit"), current.redditClientId,
                          TrF("from {0}", "reddit.com/prefs/apps"), false);
    auto x        = field("stX", TrF("{0} client ID", "X"), current.xClientId,
                          Tr("from the X developer portal"), false);
    auto linkedIn = field("stLinkedIn", TrF("{0} client ID", "LinkedIn"), current.linkedInClientId,
                          TrF("from {0}", "linkedin.com/developers"), false);
    auto linkedInSecret = field("stLinkedInSecret", TrF("{0} client secret", "LinkedIn"),
                                current.linkedInClientSecret,
                                Tr("from your LinkedIn app"), true);

    // UltraSocial's own look, whatever the desktop shows. The application's,
    // not one of the sign-in settings: it applies as it is chosen.
    heading("stDisplay", Tr("Display"));
    auto look = CreateAppLookDropdown("stTheme", 0, 28);
    Theme::StyleDropdown(look);
    auto lookLabel = CreateFormCaption("stThemeLabel", AppLookCaption());
    lookLabel->SetFontSize(Theme::kSizeBody);
    Theme::Ink(lookLabel, Theme::TextSecondary);
    AddFormRow(form, lookLabel, look);
    dialog->AddChild(form);

    // Where the registrations come from, for anyone using their own.
    auto hint = Theme::MakeWrapped(
        "stHint",
        Tr("Own app registration: use the redirect http://127.0.0.1:17995/callback "
           "for Reddit, :17996 for X and :17997 for LinkedIn. A field left empty "
           "goes back to its standard value."),
        Theme::kSizeSecondary, Theme::TextSecondary);
    auto hintBox = CreateContainer("stHintBox", 0, 0, 0, 0);
    Theme::Fill(hintBox, Theme::AccentSoft);
    hintBox->SetBorders(0.0f, Colors::Transparent, Theme::kControlRadius);
    hintBox->SetPadding(10, 12);
    hintBox->layout.SetFlexColumn()
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    hintBox->layoutItem.SetFlexShrink(0);
    Theme::NoScrollbars(hintBox);
    hintBox->AddChild(hint);
    dialog->AddChild(hintBox);

    dialog->AddChild(std::make_shared<UltraCanvasSpacer>(0, 0, 1.0f));

    // ===== BUTTON ROW: Reset to standard | Save / Cancel =====
    auto buttonRow = CreateContainer("stButtons", 0, 0, 0, 36);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(10)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);

    auto resetBtn = Theme::MakeButton("stReset", Tr("Reset to standard"), false, "", 0.0f, 28.0f);
    resetBtn->onClick = [mastodon, bluesky, reddit, x, linkedIn, linkedInSecret]() {
        const SignInSettings standard = DefaultSignInSettings();
        mastodon->SetText(standard.mastodonInstance);
        bluesky->SetText(standard.blueskyServer);
        reddit->SetText(standard.redditClientId);
        x->SetText(standard.xClientId);
        linkedIn->SetText(standard.linkedInClientId);
        linkedInSecret->SetText(standard.linkedInClientSecret);
    };
    buttonRow->AddChild(resetBtn);
    buttonRow->AddStretchSpacer(1);

    auto saveBtn = Theme::MakeButton("stSave", Tr("Save"), true, "", 80.0f, 28.0f);
    saveBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttonRow->AddChild(saveBtn);

    auto cancelBtn = Theme::MakeButton("stCancel", Tr("Cancel"), false, "", 80.0f, 28.0f);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);

    dialog->AddChild(buttonRow);

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [mastodon, bluesky, reddit, x, linkedIn, linkedInSecret,
         onSave](DialogResult result) {
            if (result != DialogResult::OK || !onSave) return;
            // A pasted id often carries a stray space or line break.
            auto text = [](const std::shared_ptr<UltraCanvasTextInput>& in) {
                std::string s = in->GetText();
                const auto first = s.find_first_not_of(" \t\r\n");
                if (first == std::string::npos) return std::string();
                const auto last = s.find_last_not_of(" \t\r\n");
                return s.substr(first, last - first + 1);
            };
            SignInSettings edited;
            edited.mastodonInstance     = text(mastodon);
            edited.blueskyServer        = text(bluesky);
            edited.redditClientId       = text(reddit);
            edited.xClientId            = text(x);
            edited.linkedInClientId     = text(linkedIn);
            edited.linkedInClientSecret = text(linkedInSecret);
            onSave(edited);
        },
        parent);
}

} // namespace UltraSocial
