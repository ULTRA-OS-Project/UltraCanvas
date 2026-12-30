// Apps/UltraPassword/ui/ExportDialog.cpp
// Version: 0.4.0 - every text goes through Tr; a choice's note stands under its button, as tall as the language
//                  needs (beside it the warning about the plain CSV lost its first line)
// Version: 0.3.0 - the colours follow the look
// Version: 0.2.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ExportDialog.h"

#include "Theme.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>

using namespace UltraCanvas;

namespace UltraPassword {

void ExportDialog::Show(UltraCanvasWindowBase* parent,
                        std::function<void(ExportChoice)> onChoice) {
    DialogConfig config;
    config.title      = Tr("Export passwords");
    config.width      = 480;
    config.height     = 400;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn()
                  .SetFlexGap(12)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);
    Theme::SetFill(dialog, Theme::CardBackground);

    // The choice is remembered here and read when the dialog closes.
    auto choice = std::make_shared<ExportChoice>(ExportChoice::VaultCopy);

    auto addOption = [&dialog, dlg, choice](const std::string& id, const std::string& label,
                                            const std::string& text, ExportChoice value,
                                            bool primary, bool danger) {
        auto option = CreateContainer(id + "Option", 0, 0, 0, 0);
        option->size.height = CSSLayout::Dimension::Auto();
        option->layout.SetFlexColumn()
                      .SetFlexGap(4)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        option->layoutItem.SetFlexShrink(0);
        auto button = Theme::MakeButton(id, label, 170, primary);
        if (danger) Theme::StyleDanger(button);
        button->onClick = [dlg, choice, value]() {
            *choice = value;
            dlg->CloseDialog(DialogResult::OK);
        };
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        option->AddChild(button);
        auto line = Theme::MakeLine(id + "Text", text, 0, Theme::SizeSmall(),
                                    danger ? Theme::Danger : Theme::TextSecondary);
        line->SetWrap(TextWrap::WrapWord);
        line->size.height = CSSLayout::Dimension::Auto();
        option->AddChild(line);
        dialog->AddChild(option);
    };

    auto intro = Theme::MakeLine("exIntro",
        Tr("The vault file is the export: a copy opens in UltraPassword on any "
           "computer with its password."), 30, Theme::SizeBody(), Theme::TextSecondary);
    intro->SetWrap(TextWrap::WrapWord);
    intro->size.height = CSSLayout::Dimension::Auto();
    dialog->AddChild(intro);

    addOption("exCopy", Tr("Vault file…"),
              TrF("Encrypted copy (.{0}), opens with your master password.", "upwvault"),
              ExportChoice::VaultCopy, /*primary=*/true, false);
    addOption("exOwn", Tr("Vault file, own password…"),
              Tr("Encrypted copy under a separate password - for a backup kept apart or "
                 "to hand to someone."),
              ExportChoice::VaultWithPassword, false, false);
    addOption("exCsv", Tr("Plain CSV…"),
              Tr("NOT encrypted: every password readable by anyone with the file. For "
                 "importing into a browser or another password manager."),
              ExportChoice::PlainCsv, false, /*danger=*/true);

    auto buttonRow = CreateContainer("exButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttonRow->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);
    auto cancel = Theme::MakeButton("exCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancel);
    dialog->AddStretchSpacer(1);
    dialog->AddChild(buttonRow);

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [choice, onChoice](DialogResult result) {
            if (result == DialogResult::OK && onChoice) onChoice(*choice);
        },
        parent);
}

} // namespace UltraPassword
