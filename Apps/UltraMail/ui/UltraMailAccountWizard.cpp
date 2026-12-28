// Apps/UltraMail/ui/UltraMailAccountWizard.cpp
// Version: 0.9.0 - every text goes through Tr; captions as wide as their widest word
// Version: 0.8.0 - the guide and the colours follow a change of the look (UltraMailTheme.h Follow)
// Version: 0.7.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.6.0 - a header (envelope tile, title, the one-line intro); Show
//                  info, Continue carry icons
// Version: 0.5.1 - Yahoo asks for an app password first (browser sign-in optional)
// Version: 0.5.0 - "How to set up an iCloud mail account" with a Show info
//                  button: the guide opens in an info area under the sign-in
//                  fields (ICloudSetupGuide), for iCloud addresses and
//                  addresses at domains no preset knows (iCloud+ own domains)
// Version: 0.4.1 - live hint per address: browser sign-in for Gmail / Outlook,
//                  an app password for Yahoo / iCloud (or a typed password
//                  at an OAuth2 provider)
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailAccountWizard.h"

#include "UltraCanvasModalDialog.h"
#include "UltraMailAlerts.h"
#include "UltraMailTheme.h"
#include "UltraMailDiscovery.h"
#include "UltraMailOAuth.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasButton.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <memory>

using namespace UltraCanvas;

namespace UltraMail {

namespace {
constexpr float kLabelWidth = 90.0f;
constexpr int   kWidth      = 420;
constexpr int   kHeight     = 320;   // the form with the guide closed
// The guide's info area: tall enough for most of it at once, and it scrolls.
constexpr int   kGuideHeight = 320;
constexpr float kPadding    = 20.0f;
constexpr float kFormWidth  = kWidth - 2 * kPadding;
constexpr float kHintHeight = 30.0f;   // two lines of advice
} // namespace

void AccountWizard::Show(UltraCanvasWindowBase* parent,
                         std::function<void(const AccountDraft&)> onSubmit) {
    DialogConfig config;
    config.title      = Tr("Add email account");
    config.width      = kWidth;
    config.height     = kHeight;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;  // Custom dialog builds its own.

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    // Raw pointer for button callbacks: the dialog outlives its buttons and owns
    // them, so capturing the shared_ptr would form a reference cycle.
    auto* dlg = dialog.get();

    // A Custom dialog builds its own window layout + children (see the framework's
    // Texter dialogs). Vertical stack: content grows, button row sits at the bottom.
    dialog->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(kPadding);
    Theme::SetFill(dialog, Theme::CardBackground);

    // ===== CONTENT: intro + labelled input rows =====
    auto content = CreateContainer("wizardForm", 0, 0, 0, 0);
    content->layout.SetFlexColumn()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto header = Theme::MakeDialogHeader("wizHeader", "account-add", Tr("Add an email account"),
        Tr("Enter your address and password — UltraMail finds the rest."), 18.0f);
    header->SetMargin(0, 0, 6, 0);
    content->AddChild(header);

    // Build a [label + input] flex row and append it to the content column.
    // Returns the row container so callers can hide/show a whole field at once.
    Theme::Captions captions;
    auto addRow = [&content, &captions](const std::string& id, const std::string& labelText,
                             const std::shared_ptr<UltraCanvasTextInput>& input) {
        auto row = CreateContainer(id + "Row", 0, 0, 0, Theme::kControlHeight);
        row->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);

        auto label = Theme::MakeLine(id + "Label", labelText, Theme::kControlHeight,
                                     Theme::SizeBody(), Theme::TextSecondary);
        row->AddChild(label);
        captions.push_back(label);

        Theme::StyleInput(input);
        row->AddChild(input);
        input->layoutItem.SetFlexGrow(1);

        content->AddChild(row);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return row;
    };

    auto name = CreateTextInput("wizName", 0, 0, 0, Theme::kControlHeight);
    name->SetPlaceholder(Tr("Erika Example"));
    addRow("wizName", Tr("Your name"), name);

    auto email = CreateEmailInput("wizEmail", 0, 0, 0, Theme::kControlHeight);
    email->SetPlaceholder(Tr("erika@example.com"));
    addRow("wizEmail", Tr("Email address"), email);

    auto password = CreatePasswordInput("wizPass", 0, 0, 0, Theme::kControlHeight);
    password->SetPlaceholder(Tr("Your password"));
    auto passRow = addRow("wizPass", Tr("Password"), password);

    // Provider-specific advice that follows the address as it is typed: Gmail
    // and Outlook sign in through the browser (OAuth2) when the password is
    // left empty; they, Yahoo and iCloud need an app password otherwise.
    auto hint = Theme::MakeLine("wizHint", "", kHintHeight, Theme::SizeBody(), Theme::TextSecondary);
    hint->SetWrap(TextWrap::WrapWord);
    content->AddChild(hint);
    hint->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // "How to set up an iCloud mail account" [Show info]: the guide opens in
    // an info area under the sign-in fields, and the dialog grows to hold it.
    // Apple takes only an app-specific password, made on account.apple.com -
    // without the steps, the first sign-in fails and says little about why.
    auto guideRow = CreateContainer("wizGuideRow", 0, 0, 0, Theme::kControlHeight);
    guideRow->layout.SetFlexRow()
                    .SetFlexGap(Theme::kInnerGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto guideLabel = Theme::MakeLine("wizGuideLabel", Tr("How to set up an iCloud mail account"),
                                      Theme::kControlHeight, Theme::SizeBody(),
                                      Theme::TextPrimary);
    guideLabel->SetWrap(TextWrap::WrapWord);
    guideRow->AddChild(guideLabel);
    guideLabel->layoutItem.SetFlexGrow(1);
    auto guideBtn = CreateButton("wizGuideBtn", 0, 0, 90, Theme::kControlHeight, Tr("Show info"));
    Theme::FitToLabel(guideBtn, 90);
    Theme::StyleSecondary(guideBtn);
    Theme::SetButtonIcon(guideBtn, "info");
    guideRow->AddChild(guideBtn);
    content->AddChild(guideRow);
    guideRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto guide = std::make_shared<UltraCanvasTextArea>("wizGuide");
    guide->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    guide->SetReadOnly(true);
    guide->SetWordWrap(true);
    guide->SetShowLineNumbers(false);
    guide->SetHighlightCurrentLine(false);
    Theme::SetFill(guide, Theme::Sidebar);
    Theme::SetFrame(guide, 1.0f, Theme::CardBorder, Theme::kControlRadius);
    guide->SetFontSize(Theme::SizeBody());
    Theme::SetInk(guide, Theme::TextPrimary);
    guide->SetText(ICloudSetupGuide(), false);
    guide->SetElementSize(Size2Df(0, static_cast<float>(kGuideHeight)));
    guide->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    guide->SetVisible(false);
    content->AddChild(guide);

    // Raw pointers: the dialog owns the button and the area, and the button's
    // own handler must not hold a reference to it.
    auto* guideBtnRaw = guideBtn.get();
    auto* guideRaw    = guide.get();
    auto* guideRowRaw = guideRow.get();
    // What the texts of the language shown take over the height the form was
    // made for: the header's, the guide row's, and the advice under the fields.
    struct Extra { float header = 0.0f, guide = 0.0f, hint = 0.0f; };
    auto extra = std::make_shared<Extra>();
    auto fitWindow = [dlg, guideRaw, extra]() {
        const float more = extra->header + extra->guide + extra->hint
                         + (guideRaw->IsVisible() ? kGuideHeight + Theme::kInnerGap : 0.0f);
        dlg->SetWindowSize(kWidth, kHeight + static_cast<int>(std::ceil(more)));
    };
    auto setGuideOpen = [fitWindow, guideBtnRaw, guideRaw](bool open) {
        if (guideRaw->IsVisible() == open) return;
        guideRaw->SetVisible(open);
        guideBtnRaw->SetText(open ? Tr("Hide info") : Tr("Show info"));
        fitWindow();
    };
    guideBtn->onClick = [setGuideOpen, guideRaw]() { setGuideOpen(!guideRaw->IsVisible()); };

    email->onTextChanged = [hint, password, passRow, guideRowRaw, setGuideOpen, fitWindow, extra](
                               const std::string& text) {
        // The guide is offered for iCloud addresses and for domains no preset
        // knows (an own domain on iCloud+); typing a Gmail address closes it.
        const bool offerGuide = OffersICloudSetupGuide(text);
        guideRowRaw->SetVisible(offerGuide);
        if (!offerGuide) setGuideOpen(false);

        const DiscoveryResult d = AutoDiscovery::FromPresets(text);
        const std::string provider = OAuthProviderFor(d);
        // Providers that no longer take a typed password (Google, Microsoft) sign
        // in through the browser only: drop the password field entirely so nothing
        // stale is submitted, rather than asking for a password we cannot use.
        const bool acceptsPassword = ProviderAcceptsPassword(d);
        if (!acceptsPassword) password->SetText("");
        passRow->SetVisible(acceptsPassword);
        if (!provider.empty() && !acceptsPassword) {
            // Microsoft / Google: the browser sign-in is the only way in.
            const std::string name = OAuthProviderDisplayName(provider);
            hint->SetText(OAuthApps::Has(provider)
                ? TrF("{0} signs in with {1} in your browser — no "
                      "password needed. Continue to open the sign-in page.", d.displayName, name)
                : TrF("{0} only accepts the {1} browser sign-in, which "
                      "needs an OAuth client configured ({2}).", d.displayName, name,
                      "Docs/UltraMail/AccountSetup.md"));
        } else if (provider == "yahoo") {
            // Yahoo: the app password comes first, because the browser sign-in
            // only works once Yahoo has granted the app Mail API access.
            hint->SetText(TrF("{0}: enter an app password (Yahoo account > Account security > "
                              "Generate app password).", d.displayName)
                          + std::string(OAuthApps::Has(provider)
                              ? " " + Tr("Leave it empty to sign in with Yahoo in your browser instead.")
                              : std::string()));
            password->SetPlaceholder(Tr("App password"));
        } else if (!provider.empty() && OAuthApps::Has(provider)) {
            const std::string name = OAuthProviderDisplayName(provider);
            hint->SetText(TrF("{0}: leave the password empty to sign in with "
                              "{1} in your browser, or enter an app password.", d.displayName, name));
            password->SetPlaceholder(TrF("Leave empty to sign in with {0}", name));
        } else if (d.displayName == "iCloud") {
            hint->SetText(Tr("iCloud takes an app-specific password, not your Apple Account "
                          "password - Show info below says where to make one."));
            password->SetPlaceholder(Tr("App-specific password"));
        } else if (ProviderNeedsAppPassword(d)) {
            hint->SetText(TrF("{0} rejects the normal password in mail programs: "
                              "enter an app password generated in your account's security "
                              "settings.", d.displayName));
            password->SetPlaceholder(Tr("App password"));
        } else {
            hint->SetText("");
            password->SetPlaceholder(Tr("Your password"));
        }
        const float more = Theme::FitWrapped(hint, kFormWidth, kHintHeight);
        if (more != extra->hint) {
            extra->hint = more;
            fitWindow();
        }
    };

    dialog->AddChild(content);
    Theme::FitCaptions(captions, kLabelWidth);
    extra->header = Theme::FitDialogHeader(header, kFormWidth);
    // Beside its button, the guide's line may need two.
    extra->guide = Theme::FitWrapped(guideLabel, kFormWidth - Theme::kInnerGap
                                     - std::max(90.0f, Theme::NaturalWidth(*guideBtn)), Theme::kControlHeight, /*inRow=*/true);
    guideRow->SetElementSize(Size2Df(0, Theme::kControlHeight + extra->guide));
    fitWindow();
    content->layoutItem.SetFlexGrow(1);

    // ===== BUTTON ROW: Continue / Cancel =====
    auto buttonRow = CreateContainer("wizButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kInnerGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);

    auto cancelBtn = CreateButton("wizCancel", 0, 0, 90, Theme::kControlHeight, Tr("Cancel"));
    Theme::FitToLabel(cancelBtn, 90);
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);

    auto continueBtn = CreateButton("wizContinue", 0, 0, 110, Theme::kControlHeight, Tr("Continue"));
    Theme::FitToLabel(continueBtn, 110);
    Theme::StylePrimary(continueBtn);
    Theme::SetButtonIcon(continueBtn, "arrow-right");
    continueBtn->SetIconPosition(ButtonIconPosition::Right);   // it leads on
    continueBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttonRow->AddChild(continueBtn);

    dialog->AddChild(buttonRow);

    // Enter in the password field confirms the dialog.
    password->onEnterPressed = [dlg](const std::string&) {
        dlg->CloseDialog(DialogResult::OK);
        return true;
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [name, email, password, onSubmit, parent](DialogResult result) {
            if (result != DialogResult::OK) return;
            AccountDraft draft;
            draft.displayName = name->GetText();
            draft.email       = email->GetText();
            draft.password    = password->GetText();

            // Say why nothing happened rather than discarding what was typed.
            if (draft.email.empty()) {
                AlertWarning(parent, Tr("No e-mail address was entered, so no "
                                     "account was added."),
                             Tr("Enter the address of the mailbox you want to add, "
                             "for example you@example.com."));
                return;
            }
            if (!LooksLikeEmailAddress(draft.email)) {
                AlertWarning(parent, TrF("\"{0}\" is not a valid "
                                     "e-mail address, so no account was added.", draft.email),
                             Tr("An address looks like you@example.com."));
                return;
            }
            if (onSubmit) onSubmit(draft);
        },
        parent);
}

} // namespace UltraMail
