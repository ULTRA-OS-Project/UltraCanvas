// Apps/UltraToDo/ui/SettingsDialog.cpp
// See SettingsDialog.h.
// Version: 0.3.0 - the daily check, and starting with the computer
// Version: 0.2.0 - Theme: System, Light or Dark for UltraToDo alone, applied as it is chosen
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SettingsDialog.h"

#include "ToDoTheme.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLaunchAtLogin.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRadio.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <memory>

using namespace UltraCanvas;

namespace UltraToDo {

namespace {
// One choice: the radio or the checkbox, and under it what it means,
// indented to its text.
std::shared_ptr<UltraCanvasContainer> Choice(const std::string& id, const std::shared_ptr<UltraCanvasUIElement>& choice,
                                             const std::string& meaning) {
    auto box = CreateContainer(id, 0, 0, 0, 0);
    box->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    box->size.height = CSSLayout::Dimension::Auto();
    box->layoutItem.SetFlexShrink(0);
    box->AddChild(choice);
    auto text = Theme::MakeRoleWrapped(id + ".meaning", meaning, Theme::SizeSmall(), LabelVariant::Muted);
    text->SetMargin(0, 0, 0, 26);
    box->AddChild(text);
    return box;
}
} // namespace

void SettingsDialog::Show(UltraCanvasWindowBase* parent, const ToDoSettings& settings,
                          bool startsWithComputer,
                          std::function<void(const ToDoSettings&, bool startWithComputer)> onSave) {
    DialogConfig config;
    config.title      = Tr("UltraToDo settings");
    config.width      = 560;
    config.height     = 660;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;
    config.showIcon   = false;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Theme::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);

    dialog->AddChild(Theme::MakeRoleLine("setTitle", Tr("Settings"), 28, Theme::SizeTitle(), LabelVariant::Heading,
                                         FontWeight::Bold));

    // ----- level of management -----
    dialog->AddChild(Theme::MakeRoleLine("setManagement", Tr("Level of management"), 22, Theme::SizeHeading(),
                                         LabelVariant::Body, FontWeight::Bold));
    const bool supervised = settings.Supervised();
    auto simple = std::make_shared<UltraCanvasRadio>("setSimple", 0, 0, 0, Theme::kControlHeight, Tr("Simple"));
    auto watched = std::make_shared<UltraCanvasRadio>("setSupervised", 0, 0, 0, Theme::kControlHeight,
                                                      Tr("With task supervision"));
    simple->SetChecked(!supervised);
    watched->SetChecked(supervised);
    // The group keeps the two exclusive; it lives as long as the dialog's
    // answer can come (the result handler below holds it).
    auto group = std::make_shared<UltraCanvasRadioGroup>();
    group->AddRadioButton(simple);
    group->AddRadioButton(watched);
    dialog->AddChild(Choice("setSimpleChoice", simple,
                            Tr("Tasks with their planned end, the time they need, reminders and alarms.")));
    dialog->AddChild(Choice("setSupervisedChoice", watched,
                            Tr("As Simple, and UltraToDo follows the work: a Start button to say you have begun a "
                               "task, an orange ring blinking round a task to start now and a red border "
                               "blinking round an overdue one.")));

    // ----- the daily check -----
    dialog->AddChild(Theme::MakeRoleLine("setCheck", Tr("Daily check"), 22, Theme::SizeHeading(), LabelVariant::Body,
                                         FontWeight::Bold));
    auto check = UltraCanvasCheckbox::CreateCheckbox("setDailyCheck", 0, 0, 0, Theme::kControlHeight,
                                                     Tr("Warn of overdue tasks and tasks to start"),
                                                     settings.dailyCheck);
    dialog->AddChild(Choice("setDailyCheckChoice", check,
                            Tr("Once a day, and when the computer starts or wakes up, until the task is marked "
                               "done.")));
    // The startup list is the computer's own; where a program cannot add
    // itself to it the choice stays, switched off, and says so.
    const bool canStart = LaunchAtLoginAvailable();
    auto startup = UltraCanvasCheckbox::CreateCheckbox("setStartup", 0, 0, 0, Theme::kControlHeight,
                                                       Tr("Start UltraToDo with the computer"), startsWithComputer);
    startup->SetDisabled(!canStart);
    dialog->AddChild(Choice("setStartupChoice", startup,
                            canStart ? Tr("In the background, as you sign in. Reminders, alarms and warnings then come "
                                          "without the window being open.")
                                     : Tr("This computer cannot start programs when you sign in.")));

    // ----- theme -----
    // UltraToDo's own look, whatever the desktop shows. It is the
    // application's, not one of these settings: a choice applies at once
    // and Cancel does not take it back.
    dialog->AddChild(Theme::MakeRoleLine("setTheme", AppLookCaption(), 22, Theme::SizeHeading(), LabelVariant::Body,
                                         FontWeight::Bold));
    auto look = CreateAppLookDropdown("setThemeChoice", 180, Theme::kControlHeight);
    look->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    dialog->AddChild(look);
    dialog->AddChild(Theme::MakeRoleWrapped("setThemeMeaning", AppLookNote(), Theme::SizeSmall(), LabelVariant::Muted));

    auto spacer = CreateContainer("setSpacer", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);

    // ----- Cancel / Save -----
    auto buttons = CreateContainer("setButtons", 0, 0, 0, Theme::kControlHeight + 4);
    buttons->layout.SetFlexRow().SetFlexGap(Theme::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttons->layoutItem.SetFlexShrink(0);
    buttons->AddStretchSpacer(1);
    auto cancel = Theme::MakePill("setCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto save = Theme::MakePill("setSave", Tr("Save"), 90, /*main=*/true);
    save->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttons->AddChild(save);
    dialog->AddChild(buttons);

    dialog->SetFollowTheme(true);
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [settings, group, watched, check, startup, onSave](DialogResult result) {
            if (result != DialogResult::OK || !onSave) return;
            ToDoSettings out = settings;
            out.management = watched->IsChecked() ? ManagementLevel::Supervised : ManagementLevel::Simple;
            out.dailyCheck = check->IsChecked();
            onSave(out, startup->IsChecked());
        },
        parent);
}

} // namespace UltraToDo
