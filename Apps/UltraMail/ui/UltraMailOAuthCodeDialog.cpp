// Apps/UltraMail/ui/UltraMailOAuthCodeDialog.cpp
// Version: 0.6.0 - every text goes through Tr; captions as wide as their widest word
// Version: 0.5.0 - the colours follow a change of the look
// Version: 0.4.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.3.0 - a header (globe tile, "Sign in with ..."); Continue carries
//                  an icon
// Version: 0.2.0 - accepts the redirect address as well as the bare code
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailOAuthCodeDialog.h"

#include "UltraMailAlerts.h"
#include "UltraMailTheme.h"

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasButton.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cmath>
#include <memory>

using namespace UltraCanvas;

namespace UltraMail {

namespace {
// Trim surrounding whitespace: a pasted code often carries a leading/trailing
// space or newline from the browser's copy.
std::string Trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
} // namespace

void OAuthCodeDialog::Show(UltraCanvasWindowBase* parent,
                           const std::string& providerName,
                           const std::string& email,
                           std::function<void(const std::string&)> onSubmit) {
    DialogConfig config;
    config.title      = TrF("Sign in with {0}", providerName);
    config.width      = 440;
    config.height     = 270;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;  // Custom dialog builds its own.

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    // Raw pointer for button callbacks: the dialog outlives its buttons and owns
    // them, so capturing the shared_ptr would form a reference cycle.
    auto* dlg = dialog.get();

    dialog->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);
    Theme::SetFill(dialog, Theme::CardBackground);

    auto content = CreateContainer("oauthCodeForm", 0, 0, 0, 0);
    content->layout.SetFlexColumn()
                   .SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto header = Theme::MakeDialogHeader("oauthCodeHeader", "globe",
        TrF("Sign in with {0}", providerName),
        TrF("Your browser has opened {0}'s sign-in page. Sign in as {1} and allow UltraMail to read "
            "and send your mail. {0} will then show an authorization code — copy it and paste it "
            "here. If the browser lands on a page that cannot be reached instead, copy the whole "
            "address from its address bar and paste that.", providerName, email), 96.0f);
    header->SetMargin(0, 0, 4, 0);
    content->AddChild(header);

    auto row = CreateContainer("oauthCodeRow", 0, 0, 0, Theme::kControlHeight);
    row->layout.SetFlexRow()
               .SetFlexGap(Theme::kInnerGap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto label = Theme::MakeLine("oauthCodeLbl", TrC("sign-in", "Code"), Theme::kControlHeight,
                                 Theme::SizeBody(), Theme::TextSecondary);
    row->AddChild(label);
    auto code = CreateTextInput("oauthCodeField", 0, 0, 0, Theme::kControlHeight);
    code->SetPlaceholder(TrF("Paste the code or address from {0}", providerName));
    Theme::StyleInput(code);
    row->AddChild(code);
    code->layoutItem.SetFlexGrow(1);
    content->AddChild(row);
    row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    dialog->AddChild(content);
    Theme::FitCaptions({ label }, 60.0f);
    const float more = Theme::FitDialogHeader(header, config.width - 40.0f);
    dialog->SetWindowSize(config.width, config.height + static_cast<int>(std::ceil(more)));
    content->layoutItem.SetFlexGrow(1);

    // ===== BUTTON ROW =====
    auto buttonRow = CreateContainer("oauthCodeButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kInnerGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);

    auto cancelBtn = CreateButton("oauthCodeCancel", 0, 0, 90, Theme::kControlHeight, Tr("Cancel"));
    Theme::FitToLabel(cancelBtn, 90);
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);

    auto okBtn = CreateButton("oauthCodeOk", 0, 0, 140, Theme::kControlHeight, Tr("Continue"));
    Theme::FitToLabel(okBtn, 140);
    Theme::StylePrimary(okBtn);
    Theme::SetButtonIcon(okBtn, "arrow-right");
    okBtn->SetIconPosition(ButtonIconPosition::Right);   // it leads on
    okBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttonRow->AddChild(okBtn);

    dialog->AddChild(buttonRow);

    // Enter in the code field confirms the dialog.
    code->onEnterPressed = [dlg](const std::string&) {
        dlg->CloseDialog(DialogResult::OK);
        return true;
    };

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [code, onSubmit, parent, providerName](DialogResult result) {
            if (result != DialogResult::OK) return;   // cancelled: no sign-in
            const std::string entered = Trim(code->GetText());
            if (entered.empty()) {
                AlertWarning(parent, Tr("No code was entered."),
                             TrF("Paste the code {0} showed after sign-in, "
                                 "or add the account again to retry.", providerName));
                return;
            }
            if (onSubmit) onSubmit(entered);
        },
        parent);
}

} // namespace UltraMail
