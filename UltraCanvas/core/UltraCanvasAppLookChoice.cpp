// core/UltraCanvasAppLookChoice.cpp
// The controls for an application's own look. See UltraCanvasAppLookChoice.h.
//
// Every control here is one view of the same setting, so each follows the
// host appearance handler: a choice made in one - or in a second instance
// of the application, through the watched file - shows in the others. A
// control holds nothing that owns it: the handler keeps the element weakly
// and takes itself off the application once the element is gone.
// Version: 1.0.0
// Last Modified: 2026-12-11
// Author: UltraCanvas Framework

#include "UltraCanvasAppLookChoice.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"   // Tr, TrF

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    namespace {

        int IndexOfLook(const std::string& look) {
            return look == "light" ? 1 : look == "dark" ? 2 : 0;
        }

        // `show` is called with the look in force after every change of the
        // host appearance for as long as `element` lives.
        void FollowAppLook(const std::shared_ptr<UltraCanvasUIElement>& element,
                           std::function<void(UltraCanvasUIElement&, const std::string&)> show) {
            UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
            if (!app || !element || !show) return;
            auto id = std::make_shared<int>(0);
            std::weak_ptr<UltraCanvasUIElement> weak = element;
            *id = app->AddHostAppearanceHandler([weak, id, show = std::move(show)](const HostAppearance&) {
                UltraCanvasApplication* current = UltraCanvasApplication::GetInstance();
                if (auto alive = weak.lock()) {
                    show(*alive, CurrentAppLook());
                } else if (current) {
                    current->RemoveHostAppearanceHandler(*id);
                }
            });
        }

        // The three radios of a page or a dialog: one checked, a click on
        // another checks it alone and makes the choice. No radio group - a
        // group holds its radios, and nothing on the page could hold the
        // group without a cycle - so each radio reaches its two neighbours
        // weakly and unchecks them itself.
        struct LookRadios {
            std::array<std::shared_ptr<UltraCanvasRadio>, 3> radios;
        };

        void ShowLookOnRadios(const std::array<std::weak_ptr<UltraCanvasRadio>, 3>& radios, const std::string& look) {
            const int chosen = IndexOfLook(look);
            for (int i = 0; i < 3; ++i) {
                if (auto radio = radios[static_cast<size_t>(i)].lock()) {
                    if (radio->IsChecked() != (i == chosen)) radio->SetChecked(i == chosen);
                }
            }
        }

        // Wires three radios already built (checked or not) to the setting.
        // `afterTheClick`: the choice is made once the click has been dealt
        // with, not inside the radio's own handler - for a page in a
        // settings window that builds itself again on a theme change
        // (UltraSnip's does), which would otherwise replace the radio while
        // it is still handling its click.
        void WireLookRadios(const LookRadios& set, UltraCanvasWindowBase* parent, bool afterTheClick) {
            const std::array<std::weak_ptr<UltraCanvasRadio>, 3> weak = {set.radios[0], set.radios[1], set.radios[2]};
            for (int i = 0; i < 3; ++i) {
                const std::string look = AppLookNames()[static_cast<size_t>(i)];
                set.radios[static_cast<size_t>(i)]->onChecked = [weak, i, look, parent, afterTheClick]() {
                    for (int other = 0; other < 3; ++other) {
                        if (other == i) continue;
                        if (auto radio = weak[static_cast<size_t>(other)].lock()) {
                            if (radio->IsChecked()) radio->SetChecked(false);
                        }
                    }
                    if (CurrentAppLook() == look) return;
                    UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
                    if (afterTheClick && app) {
                        app->PostToUIThread([look]() { if (CurrentAppLook() != look) ChooseAppLook(look); });
                    } else {
                        ChooseAppLook(look, parent);
                    }
                };
            }
            // A change made elsewhere: the first radio carries the follower
            // for all three (they live and die together, on one page).
            FollowAppLook(set.radios[0], [weak](UltraCanvasUIElement&, const std::string& look) {
                ShowLookOnRadios(weak, look);
            });
        }

    }   // namespace

    const std::vector<std::string>& AppLookNames() {
        static const std::vector<std::string> names = {"system", "light", "dark"};
        return names;
    }

    std::string AppLookLabel(const std::string& look) {
        if (look == "light") return TrC("look", "Light");
        if (look == "dark") return TrC("look", "Dark");
        return Tr("System");
    }

    std::string AppLookCaption() {
        return TrC("look", "Theme");
    }

    std::string AppLookIntro() {
        return Tr("The colours of this application:");
    }

    std::string AppLookNote() {
        return Tr("System follows the look of the desktop, light or dark. Light and Dark hold for this "
                  "application alone, whatever the desktop shows.");
    }

    std::string CurrentAppLook() {
        UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
        return app ? app->GetAppLook() : std::string("system");
    }

    void ChooseAppLook(const std::string& look, UltraCanvasWindowBase* parent) {
        UltraCanvasApplication* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        std::string why;
        if (app->SetAppLook(look, &why)) return;
        // Applied for this run, but the next start will not have it: said,
        // with the system's reason.
        UltraCanvasDialogManager::ShowError(
            TrF("The theme could not be saved, so it holds only until the application is closed ({0}).", why),
            AppLookCaption(), nullptr, parent);
    }

    std::shared_ptr<UltraCanvasDropdown> CreateAppLookDropdown(const std::string& identifier, float width, float height) {
        auto dropdown = std::make_shared<UltraCanvasDropdown>(identifier, 0, 0, width, height);
        for (const std::string& look : AppLookNames()) dropdown->AddItem(AppLookLabel(look), look);
        dropdown->SetSelectedIndex(IndexOfLook(CurrentAppLook()), /*runNotifications=*/false);
        dropdown->SetAccessibleName(AppLookCaption());
        dropdown->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        dropdown->onSelectionChanged = [](int index, const DropdownItem&) {
            if (index < 0 || index > 2) return;
            const std::string look = AppLookNames()[static_cast<size_t>(index)];
            if (CurrentAppLook() != look) ChooseAppLook(look);
        };
        FollowAppLook(dropdown, [](UltraCanvasUIElement& element, const std::string& look) {
            auto& d = static_cast<UltraCanvasDropdown&>(element);
            if (d.GetSelectedIndex() != IndexOfLook(look)) d.SetSelectedIndex(IndexOfLook(look), /*runNotifications=*/false);
        });
        return dropdown;
    }

    std::shared_ptr<UltraCanvasSegmentedControl> CreateAppLookSegments(const std::string& identifier, float width, float height) {
        auto control = std::make_shared<UltraCanvasSegmentedControl>(identifier, 0, 0, width, height);
        for (const std::string& look : AppLookNames()) control->AddSegment(AppLookLabel(look));
        control->SetSelectedIndex(IndexOfLook(CurrentAppLook()));
        control->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // Set after the first selection, so showing the look in force is
        // not taken for a choice; a later SetSelectedIndex from the follower
        // names the look already in force, which changes nothing.
        control->onSegmentSelected = [](int index) {
            if (index < 0 || index > 2) return;
            const std::string look = AppLookNames()[static_cast<size_t>(index)];
            if (CurrentAppLook() != look) ChooseAppLook(look);
        };
        FollowAppLook(control, [](UltraCanvasUIElement& element, const std::string& look) {
            auto& c = static_cast<UltraCanvasSegmentedControl&>(element);
            if (c.GetSelectedIndex() != IndexOfLook(look)) c.SetSelectedIndex(IndexOfLook(look));
        });
        return control;
    }

    std::vector<MenuItemData> AppLookMenuItems() {
        const int group = 7411;   // this submenu's radio group
        const std::string current = CurrentAppLook();
        std::vector<MenuItemData> items;
        for (const std::string& look : AppLookNames()) {
            items.push_back(MenuItemData::Radio(AppLookLabel(look), group, current == look,
                                                [look]() { ChooseAppLook(look); }));
        }
        return items;
    }

    MenuItemData AppLookMenuItem() {
        return MenuItemData::Submenu(AppLookCaption(), []() { return AppLookMenuItems(); });
    }

    std::shared_ptr<UltraCanvasContainer> MakeAppLookRow(const std::string& id) {
        using namespace SettingsPageKit;
        auto dropdown = CreateAppLookDropdown(id + "-choice", 160, 28);
        dropdown->size.width = CSSLayout::Dimension::Px(160);
        dropdown->size.height = CSSLayout::Dimension::Px(28);
        return MakeLabelledRow(id, AppLookCaption(), dropdown, 120, 32);
    }

    std::shared_ptr<UltraCanvasContainer> MakeAppLookPage(const std::string& id) {
        using namespace SettingsPageKit;
        PageParts parts = MakePage(id + "-page", AppLookCaption(), AppLookIntro());
        const std::string current = CurrentAppLook();
        LookRadios set;
        for (int i = 0; i < 3; ++i) {
            const std::string& look = AppLookNames()[static_cast<size_t>(i)];
            set.radios[static_cast<size_t>(i)] = MakeChoice(id + "-" + look, AppLookLabel(look), current == look);
            parts.body->AddChild(set.radios[static_cast<size_t>(i)]);
        }
        WireLookRadios(set, nullptr, /*afterTheClick=*/true);
        AddNote(parts, id + "-note", AppLookNote());
        return parts.page;
    }

    void ShowAppLookDialog(UltraCanvasWindowBase* parent) {
        DialogConfig config;
        config.title = AppLookCaption();
        config.message = AppLookIntro();
        config.details = AppLookNote();
        config.dialogType = DialogType::Information;
        config.buttons = DialogButtons::NoButtons;
        config.showIcon = false;
        config.width = 420;
        config.height = 300;
        auto dialog = UltraCanvasDialogManager::CreateDialog(config);
        if (!dialog) return;

        auto column = std::make_shared<UltraCanvasContainer>("AppLookChoices");
        column->layout.SetFlexColumn().SetFlexGap(6);
        column->size.height = CSSLayout::Dimension::Px(3 * 26 + 2 * 6);
        const std::string current = CurrentAppLook();
        LookRadios set;
        for (int i = 0; i < 3; ++i) {
            const std::string& look = AppLookNames()[static_cast<size_t>(i)];
            auto radio = UltraCanvasRadio::Create("AppLook-" + look, -1, -1, AppLookLabel(look), current == look);
            radio->size.height = CSSLayout::Dimension::Px(26);
            radio->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            set.radios[static_cast<size_t>(i)] = radio;
            column->AddChild(radio);
        }
        WireLookRadios(set, dialog.get(), /*afterTheClick=*/false);
        dialog->AddDialogElement(column);
        dialog->AddCustomButton(Tr("Close"), DialogResult::OK, DialogButtonRole::Default);
        UltraCanvasDialogManager::ShowDialog(dialog, nullptr, parent);
    }

} // namespace UltraCanvas
