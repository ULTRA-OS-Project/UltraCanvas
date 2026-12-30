// Apps/UltraCloudAdmin/ui/CloudFormDialog.cpp
// The dialog the pages change things with.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudFormDialog.h"

#include "UltraCanvasContainer.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraCloudAdmin {

namespace Ui = UltraAffiliates::Ui;

FormDialog MakeFormDialog(const std::string& id, const std::string& title, int width, int height, const Ui::Form& form, bool scrolls) {
    DialogConfig config;
    config.title = title;
    config.width = width;
    config.height = height;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    FormDialog out;
    out.dialog = UltraCanvasDialogManager::CreateDialog(config);
    out.dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    out.dialog->SetPadding(18);
    out.dialog->SetFollowTheme(true);
    form.Element()->size.width = CSSLayout::Dimension::Pct(100);   // known before the hints are measured, so that all their lines have room
    if (scrolls) {
        auto column = Ui::MakeScrollColumn(id + "Fields");
        column->SetPadding(2, 12, 2, 2);
        column->AddChild(form.Element());
        out.dialog->AddChild(column);
    } else {
        out.dialog->AddChild(form.Element());
    }
    out.error = Ui::MakeWrapped(id + "Error", "", Ui::SizeBody());
    out.error->SetTextColor(Ui::Roles().danger);
    out.dialog->AddChild(out.error);
    if (!scrolls) out.dialog->AddChild(Ui::Grow(CreateContainer(id + "Space", 0, 0, 0, 0)));
    auto buttons = Ui::MakeRow(id + "Buttons", Ui::kControlHeight + 4);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill(id + "Cancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg = out.dialog.get()]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    out.save = Ui::MakePill(id + "Save", Tr("Save"), 110, ButtonVariant::Primary);
    buttons->AddChild(out.save);
    out.dialog->AddChild(buttons);
    return out;
}

void ShowFormDialog(const FormDialog& parts, UltraCanvasWindowBase* parent) {
    UltraCanvasDialogManager::ShowDialog(parts.dialog, [open = parts.open](DialogResult) { *open = false; }, parent);
}

} // namespace UltraCloudAdmin
