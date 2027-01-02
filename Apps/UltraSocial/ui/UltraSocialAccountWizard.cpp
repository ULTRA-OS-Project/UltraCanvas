// Apps/UltraSocial/ui/UltraSocialAccountWizard.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraSocialAccountWizard.h"
#include "UltraSocialTheme.h"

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
#include <vector>

using namespace UltraCanvas;

namespace UltraSocial {

namespace {

// Per-network form wording. The fields keep their positions; only labels,
// placeholders and the hint change with the dropdown.
//
// An EMPTY label means this network has no such field, and the row leaves the
// form: no network needs all four, and a row captioned "(not used)" over an
// input that does nothing is a question the user has to answer ("do I fill
// this in?") where there should be no question at all.
struct NetworkForm {
    SocialNetwork network = SocialNetwork::Mastodon;
    std::string dropdownText;
    std::string hint;
    // The hint once Settings hold this network's app registration: the
    // client-id fields are gone then, so the hint no longer talks of them.
    // Empty for networks that need no registration.
    std::string configuredHint;
    // [caption, placeholder] of each field.
    struct Field {
        std::string label;
        std::string placeholder;
    };
    Field server, identifier, secret, clientId;
};

// The forms in the person's language, in the order the dropdown lists them.
std::vector<NetworkForm> NetworkForms() {
    const std::string serverCaption = Tr("Server");
    const std::string byDefault     = Tr("(default)");

    NetworkForm mastodon;
    mastodon.network      = SocialNetwork::Mastodon;
    mastodon.dropdownText = "Mastodon / Fediverse";
    mastodon.hint = Tr("Enter your instance - UltraSocial registers itself there and "
                       "signs you in through your browser. No keys are needed. To do "
                       "without the browser, paste an access token instead.");
    mastodon.server = {Tr("Instance"), "mastodon.social"};
    mastodon.secret = {Tr("Access token"), Tr("optional - empty opens the browser")};

    NetworkForm bluesky;
    bluesky.network      = SocialNetwork::Bluesky;
    bluesky.dropdownText = "Bluesky";
    bluesky.hint = Tr("Create an app password on Bluesky, under Settings > App "
                      "Passwords, and sign in with it here - never with your main "
                      "password.");
    bluesky.server     = {serverCaption + " (PDS)", "bsky.social"};
    bluesky.identifier = {Tr("Handle or e-mail"), "erika.bsky.social"};
    bluesky.secret     = {Tr("App password"), "xxxx-xxxx-xxxx-xxxx"};

    NetworkForm telegram;
    telegram.network      = SocialNetwork::Telegram;
    telegram.dropdownText = Tr("Telegram channel");
    telegram.hint = TrF("Create a bot with {0}, add it to your channel as an "
                        "administrator and paste its token here.", "@BotFather");
    telegram.server     = {serverCaption, byDefault};
    telegram.identifier = {Tr("Channel"), "@mychannel"};
    telegram.secret     = {Tr("Bot token"), "123456:ABC-DEF…"};

    NetworkForm reddit;
    reddit.network      = SocialNetwork::Reddit;
    reddit.dropdownText = "Reddit";
    reddit.configuredHint = Tr("Sign in through your browser. Posts go to the subreddit "
                               "entered here, or to your profile when it is empty.");
    reddit.hint = TrF("Register an app of the type \"installed app\" at {0} with the "
                      "redirect {1} and paste its client ID.",
                      "reddit.com/prefs/apps", "http://127.0.0.1:17995/callback") +
                  " " + reddit.configuredHint;
    reddit.server     = {serverCaption, byDefault};
    reddit.identifier = {"Subreddit", TrF("optional, e.g. {0}", "r/test")};
    reddit.clientId   = {Tr("Client ID"), TrF("from {0}", "reddit.com/prefs/apps")};

    NetworkForm x;
    x.network      = SocialNetwork::X;
    x.dropdownText = "X (Twitter)";
    x.configuredHint = Tr("Sign in through your browser. A free X account may post only a "
                          "limited number of times a month.");
    x.hint = TrF("Register an app in the X developer portal (OAuth 2.0, public client) "
                 "with the redirect {0} and paste its client ID.",
                 "http://127.0.0.1:17996/callback") +
             " " + x.configuredHint;
    x.server   = {serverCaption, byDefault};
    x.clientId = {Tr("Client ID"), Tr("from the X developer portal")};

    NetworkForm linkedIn;
    linkedIn.network      = SocialNetwork::LinkedIn;
    linkedIn.dropdownText = "LinkedIn";
    linkedIn.configuredHint = Tr("Sign in through your browser.");
    linkedIn.hint = TrF("Register an app at {0} with the products {1} and {2} and the "
                        "redirect {3}, and paste its client ID and client secret.",
                        "linkedin.com/developers", "\"Sign In with LinkedIn\"",
                        "\"Share on LinkedIn\"", "http://127.0.0.1:17997/callback") +
                    " " + linkedIn.configuredHint;
    linkedIn.server   = {serverCaption, byDefault};
    linkedIn.secret   = {Tr("Client secret"), Tr("from your LinkedIn app")};
    linkedIn.clientId = {Tr("Client ID"), Tr("from your LinkedIn app")};

    NetworkForm facebook;
    facebook.network      = SocialNetwork::Facebook;
    facebook.dropdownText = NetworkDisplayName(SocialNetwork::Facebook);
    facebook.hint = TrF("Posts go to a Page you manage: Facebook lets no program post to a "
                        "personal profile. Create a Meta app, grant it {0} for your Page, "
                        "and paste the Page ID and a long-lived Page access token.",
                        "pages_manage_posts");
    facebook.server     = {serverCaption, byDefault};
    facebook.identifier = {Tr("Page ID"), TrF("e.g. {0}", "103245…")};
    facebook.secret     = {Tr("Page access token"), "EAAB…"};

    NetworkForm discord;
    discord.network      = SocialNetwork::Discord;
    discord.dropdownText = Tr("Discord channel");
    discord.hint = Tr("In Discord, open the channel's settings > Integrations > Webhooks, "
                      "create a webhook - its name and picture are what posts show - and "
                      "paste its URL here. Discord lets no program post as yourself.");
    discord.secret = {Tr("Webhook URL"), "https://discord.com/api/webhooks/…"};

    return {mastodon, bluesky, telegram, reddit, x, linkedIn, facebook, discord};
}

} // namespace

void AccountWizard::Show(UltraCanvasWindowBase* parent,
                         const SignInSettings& settings,
                         std::function<void(const WizardInput&)> onSubmit) {
    DialogConfig config;
    config.title      = Tr("Add social account");
    config.width      = 500;
    config.height     = 390;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;  // Custom dialog builds its own.

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    // Raw pointer for button callbacks: the dialog outlives its buttons and
    // owns them, so capturing the shared_ptr would form a reference cycle.
    auto* dlg = dialog.get();

    dialog->layout.SetFlexColumn()
                  .SetFlexGap(12)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(16);

    const auto forms = std::make_shared<const std::vector<NetworkForm>>(NetworkForms());

    // One two-column grid rather than a flex container per field. The
    // captions here are rewritten every time the network changes - "Access
    // token" becomes "Page access token" - and are in the person's language,
    // so a caption column that measures its own text is not a nicety: a fixed
    // 120 px would have to be wide enough for the longest wording of all the
    // networks, and would cut off the first one that grows past it. The grid is also
    // flex-shrink: 0 and never scrolls, so a field can no longer be squeezed
    // below the input inside it and raise a scrollbar across its own caption.
    auto content = CreateFormGrid("swForm", 8.0f, 8.0f);

    // A [caption | input] row. The input gets no width of its own: the `1fr`
    // column hands it whatever is left after the caption column.
    struct Row {
        std::shared_ptr<UltraCanvasLabel> label;
        std::shared_ptr<UltraCanvasTextInput> input;
    };
    auto addRow = [&content](const std::string& id, const std::string& labelText,
                             const std::shared_ptr<UltraCanvasTextInput>& input) {
        auto label = CreateFormCaption(id + "Label", labelText);
        label->SetFontSize(Theme::kSizeBody);
        Theme::Ink(label, Theme::TextSecondary);
        Theme::StyleInput(input);
        AddFormRow(content, label, input);
        return Row{label, input};
    };

    // Network picker row.
    auto network = CreateDropdown("swNetwork", 0, 0, 0, 28);
    Theme::StyleDropdown(network);
    for (const auto& form : *forms) network->AddItem(form.dropdownText);
    auto networkLabel = CreateFormCaption("swNetworkLabel", Tr("Network"));
    networkLabel->SetFontSize(Theme::kSizeBody);
    Theme::Ink(networkLabel, Theme::TextSecondary);
    AddFormRow(content, networkLabel, network);

    // How to get the credentials this network asks for, in a tinted box
    // under the fields. It lives outside the grid: a wrapped label in a flex
    // column is measured at the column's width and gets the height of its
    // lines, where the grid row cut the hint to its middle line.
    auto hint = Theme::MakeWrapped("swHint", forms->front().hint, Theme::kSizeBody,
                                   Theme::TextSecondary);
    auto hintBox = CreateContainer("swHintBox", 0, 0, 0, 0);
    Theme::Fill(hintBox, Theme::AccentSoft);
    hintBox->SetBorders(0.0f, Colors::Transparent, Theme::kControlRadius);
    hintBox->SetPadding(10, 12);
    hintBox->layout.SetFlexColumn()
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    hintBox->layoutItem.SetFlexShrink(0);
    Theme::NoScrollbars(hintBox);
    hintBox->AddChild(hint);

    auto server = CreateTextInput("swServer", 0, 0, 0, 28);
    Row serverRow = addRow("swServer", forms->front().server.label, server);

    auto identifier = CreateTextInput("swIdentifier", 0, 0, 0, 28);
    Row identifierRow = addRow("swIdentifier", forms->front().identifier.label, identifier);

    auto secret = CreatePasswordInput("swSecret", 0, 0, 0, 28);
    Row secretRow = addRow("swSecret", forms->front().secret.label, secret);

    auto clientId = CreateTextInput("swClientId", 0, 0, 0, 28);
    Row clientIdRow = addRow("swClientId", forms->front().clientId.label, clientId);

    // A row this network does not use (empty caption) leaves the grid
    // entirely - hiding both cells is display:none, so no gap is left behind -
    // and its input is emptied on the way out. That last part is not tidiness:
    // a Bluesky app password typed before switching to Reddit would otherwise
    // still be in the box at submit time, now invisible, and would be sent as
    // Reddit's secret.
    auto applyRow = [](const Row& row, const std::string& caption, const std::string& placeholder) {
        const bool used = !caption.empty();
        row.label->SetVisible(used);
        row.input->SetVisible(used);
        if (!used) {
            row.input->SetText("");
            return;
        }
        row.label->SetText(caption);
        row.input->SetPlaceholder(placeholder);
    };

    // Set up as standard: a network whose app registration is in Settings
    // drops its client-id rows (LinkedIn's client secret is part of the
    // registration too), and a server field shows the default it falls back
    // to when left empty.
    auto applyForm = [hint, applyRow, serverRow, identifierRow, secretRow,
                      clientIdRow, settings, forms](int index) {
        const auto& form = (*forms)[static_cast<std::size_t>(index)];
        const bool registered = !form.configuredHint.empty() &&
                                !NeedsClientId(form.network, settings);
        hint->SetText(registered ? form.configuredHint : form.hint);

        std::string serverPlaceholder = form.server.placeholder;
        if (form.network == SocialNetwork::Mastodon)
            serverPlaceholder = TrF("{0} (default)", settings.mastodonInstance);
        else if (form.network == SocialNetwork::Bluesky)
            serverPlaceholder = TrF("{0} (default)", settings.blueskyServer);

        applyRow(serverRow,     form.server.label,     serverPlaceholder);
        applyRow(identifierRow, form.identifier.label, form.identifier.placeholder);
        const bool secretIsRegistration = form.network == SocialNetwork::LinkedIn;
        applyRow(secretRow, registered && secretIsRegistration ? std::string() : form.secret.label,
                 form.secret.placeholder);
        applyRow(clientIdRow, registered ? std::string() : form.clientId.label,
                 form.clientId.placeholder);
    };
    applyForm(0);
    network->SetSelectedIndex(0, /*runNotifications=*/false);
    network->onSelectionChanged = [applyForm, forms](int index, const DropdownItem&) {
        if (index >= 0 && index < static_cast<int>(forms->size())) applyForm(index);
    };

    dialog->AddChild(content);
    dialog->AddChild(hintBox);
    // The grid keeps its rows at their own height; the spacer takes the slack
    // so the buttons stay at the bottom of the dialog.
    dialog->AddChild(std::make_shared<UltraCanvasSpacer>(0, 0, 1.0f));

    // ===== BUTTON ROW: Connect / Cancel =====
    auto buttonRow = CreateContainer("swButtons", 0, 0, 0, 36);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(10)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);

    auto connectBtn = Theme::MakeButton("swConnect", Tr("Connect"), true, "user-plus.svg",
                                        100.0f, 28.0f);
    connectBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttonRow->AddChild(connectBtn);

    auto cancelBtn = Theme::MakeButton("swCancel", Tr("Cancel"), false, "", 80.0f, 28.0f);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);

    dialog->AddChild(buttonRow);

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [network, server, identifier, secret, clientId, forms,
         onSubmit](DialogResult result) {
            if (result != DialogResult::OK || !onSubmit) return;
            int index = network->GetSelectedIndex();
            if (index < 0 || index >= static_cast<int>(forms->size())) index = 0;
            WizardInput input;
            input.network    = (*forms)[static_cast<std::size_t>(index)].network;
            input.server     = server->GetText();
            input.identifier = identifier->GetText();
            input.secret     = secret->GetText();
            input.clientId   = clientId->GetText();
            onSubmit(input);
        },
        parent);
}

} // namespace UltraSocial
