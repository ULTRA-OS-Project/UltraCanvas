// Apps/UltraPassword/ui/EntryDialog.cpp
// Version: 0.4.0 - every text goes through Tr; the rows are a form grid, whose caption column fits the language
// Version: 0.3.0 - the colours follow the look
// Version: 0.2.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "EntryDialog.h"

#include "Theme.h"
#include "core/PasswordGenerator.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPasswordStrengthMeter.h"
#include "UltraCanvasTextArea.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <functional>
#include <memory>
#include <vector>

using namespace UltraCanvas;

namespace UltraPassword {

namespace {
// Every group as "Work / Cloud", in tree order, with the top level first.
std::vector<std::pair<std::string, std::string>> GroupChoices(const PasswordVault& vault) {
    std::vector<std::pair<std::string, std::string>> out = {
        {kRootGroupId, vault.GetName().empty() ? Tr("Top level") : TrF("{0} (top level)", vault.GetName())}};
    std::function<void(const std::string&)> walk = [&](const std::string& parent) {
        for (const PasswordGroup* g : vault.ChildGroups(parent)) {
            out.emplace_back(g->id, vault.GroupPath(g->id));
            walk(g->id);
        }
    };
    walk(kRootGroupId);
    return out;
}

// "https://www.github.com/login" -> "github.com", for an entry saved without a title.
std::string HostOf(const std::string& url) {
    std::string s = url;
    const size_t scheme = s.find("://");
    if (scheme != std::string::npos) s = s.substr(scheme + 3);
    const size_t end = s.find_first_of("/?#:");
    if (end != std::string::npos) s = s.substr(0, end);
    if (s.rfind("www.", 0) == 0) s = s.substr(4);
    return s.empty() ? url : s;
}

std::string MethodLine(SignInMethod m) {
    const auto info = GetSignInMethodInfo(m);
    return TrF("Security: {0}. {1}", SecurityLevelName(info.level), info.description);
}
} // namespace

void EntryDialog::Show(UltraCanvasWindowBase* parent, const PasswordVault& vault,
                       const PasswordEntry& entry,
                       std::function<void(PasswordEntry&)> onSubmit) {
    const bool editing = !entry.id.empty();

    DialogConfig config;
    config.title      = editing ? Tr("Edit password") : Tr("Add password");
    config.width      = 520;
    config.height     = 480;
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();

    dialog->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(20);
    Theme::SetFill(dialog, Theme::CardBackground);

    auto content = CreateContainer("edForm", 0, 0, 0, 0);
    content->layout.SetFlexColumn()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto form = CreateFormGrid("edRows", Theme::kInnerGap, Theme::kGap);
    // All the height there is: the grid's own estimate takes the note on the
    // sign-in method for one line, and cut off the fields under it.
    form->layoutItem.SetFlexGrow(1);
    content->AddChild(form);

    auto title = CreateTextInput("edTitle", 0, 0, 0, Theme::kControlHeight);
    title->SetPlaceholder("GitHub");
    title->SetText(entry.title);
    Theme::StyleInput(title);
    Theme::AddRow(form, "edTitleLabel", Tr("Title"), title);

    auto url = CreateTextInput("edUrl", 0, 0, 0, Theme::kControlHeight);
    url->SetPlaceholder("https://github.com/login");
    url->SetText(entry.url);
    Theme::StyleInput(url);
    Theme::AddRow(form, "edUrlLabel", Tr("Website"), url);

    auto user = CreateTextInput("edUser", 0, 0, 0, Theme::kControlHeight);
    user->SetPlaceholder(Tr("User name or e-mail address"));
    user->SetText(entry.username);
    Theme::StyleInput(user);
    Theme::AddRow(form, "edUserLabel", Tr("User name"), user);

    // ----- sign-in method, with what it means -----
    auto method = CreateDropdown("edMethod", 0, 0, 0, Theme::kControlHeight);
    int selected = 0;
    const auto& methods = AllSignInMethods();
    for (size_t i = 0; i < methods.size(); ++i) {
        const auto info = GetSignInMethodInfo(methods[i]);
        method->AddItem(info.name + "  -  " + SecurityLevelName(info.level));
        if (methods[i] == entry.method) selected = static_cast<int>(i);
    }
    method->SetSelectedIndex(selected, false);
    Theme::StyleDropdown(method);
    Theme::AddRow(form, "edMethodLabel", Tr("Sign-in"), method);

    auto methodInfo = Theme::MakeLine("edMethodInfo", MethodLine(entry.method), 42,
                                      Theme::SizeSmall(), Theme::TextSecondary);
    methodInfo->SetWrap(TextWrap::WrapWord);
    Theme::SetInk(methodInfo, [level = GetSignInMethodInfo(entry.method).level]() { return Theme::SecurityColor(level); });
    methodInfo->size.width = CSSLayout::Dimension::Auto();
    methodInfo->size.height = CSSLayout::Dimension::Auto();   // as many lines as the language needs
    AddFormWideRow(form, methodInfo);

    auto sso = CreateTextInput("edSso", 0, 0, 0, Theme::kControlHeight);
    sso->SetPlaceholder(Tr("Google, Apple, Microsoft, GitHub, ..."));
    sso->SetText(entry.ssoProvider);
    Theme::StyleInput(sso);
    auto ssoLabel = Theme::AddRow(form, "edSsoLabel", Tr("Signs in with"), sso);

    // ----- password + generator -----
    auto password = CreatePasswordInput("edPass", 0, 0, 0, Theme::kControlHeight);
    password->SetText(entry.password);
    Theme::StyleInput(password);
    auto generate = Theme::MakeButton("edGenerate", Tr("Generate"), 80);
    generate->SetTooltip(Tr("Fill in a random 20-character password"));
    // Raw pointer: the input lives in the dialog that owns the button.
    generate->onClick = [password = password.get()]() {
        std::string fresh = GeneratePassword();
        password->SetText(fresh);
        WipeString(fresh);
    };
    auto passRow = CreateFormCellRow("edPassRow", Theme::kInnerGap, static_cast<int>(Theme::kControlHeight));
    password->layoutItem.SetFlexGrow(1);
    passRow->AddChild(password);
    passRow->AddChild(generate);
    auto passLabel = Theme::AddRow(form, "edPassLabel", Tr("Password"), passRow);

    auto meter = CreateBarStrengthMeter("edStrength", 0, 0, 0, 16);
    meter->LinkToInput(password.get());
    auto meterLabel = Theme::AddRow(form, "edStrengthLabel", "", meter);

    // Raw pointers: the parts live in the dialog, as the callback below does.
    const std::vector<UltraCanvasUIElement*> ssoParts = {ssoLabel.get(), sso.get()};
    const std::vector<UltraCanvasUIElement*> passwordParts = {passLabel.get(), passRow.get(), meterLabel.get(), meter.get()};
    const bool showPassword = GetSignInMethodInfo(entry.method).usesPassword || !entry.password.empty();
    for (auto* part : ssoParts) part->SetVisible(entry.method == SignInMethod::SingleSignOn);
    for (auto* part : passwordParts) part->SetVisible(showPassword);

    method->onSelectionChanged =
        [methodInfo = std::weak_ptr<UltraCanvasLabel>(methodInfo), ssoParts, passwordParts,
         password = password.get()](int index, const DropdownItem&) {
            const auto& all = AllSignInMethods();
            if (index < 0 || static_cast<size_t>(index) >= all.size()) return;
            const SignInMethod m = all[static_cast<size_t>(index)];
            const auto info = GetSignInMethodInfo(m);
            if (auto line = methodInfo.lock()) {
                line->SetText(MethodLine(m));
                Theme::SetInk(line, [level = info.level]() { return Theme::SecurityColor(level); });
            }
            for (auto* part : ssoParts) part->SetVisible(m == SignInMethod::SingleSignOn);
            // A passkey-only or SSO account has no password to store; keep the
            // row while one is filled in, so nothing typed vanishes unseen.
            const bool show = info.usesPassword || !password->GetText().empty();
            for (auto* part : passwordParts) part->SetVisible(show);
        };

    // ----- group -----
    auto group = CreateDropdown("edGroup", 0, 0, 0, Theme::kControlHeight);
    const auto groups = GroupChoices(vault);
    int groupIndex = 0;
    for (size_t i = 0; i < groups.size(); ++i) {
        group->AddItem(groups[i].second, groups[i].first);
        if (groups[i].first == entry.groupId) groupIndex = static_cast<int>(i);
    }
    group->SetSelectedIndex(groupIndex, false);
    Theme::StyleDropdown(group);
    Theme::AddRow(form, "edGroupLabel", TrC("folder", "Group"), group);

    // ----- notes -----
    auto notes = std::make_shared<UltraCanvasTextArea>("edNotes", 0, 0, 0, 70);
    notes->SetWordWrap(true);
    notes->SetShowLineNumbers(false);
    notes->SetHighlightSyntax(false);
    notes->SetText(entry.notes, false);
    notes->SetPlaceholder(Tr("Recovery codes, security questions, ..."));
    notes->SetFontSize(Theme::SizeBody() + 1.0f);
    Theme::StyleTextArea(notes);
    auto notesLabel = Theme::AddRow(form, "edNotesLabel", Tr("Notes"), notes);
    notesLabel->layoutItem.SetGridAlignSelf(CSSLayout::AlignSelf::Start);

    auto error = Theme::MakeLine("edError", "", 18, Theme::SizeBody(), Theme::Danger);
    content->AddChild(error);

    dialog->AddChild(content);
    content->layoutItem.SetFlexGrow(1);

    // ----- Cancel / Save -----
    auto buttonRow = CreateContainer("edButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kInnerGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);
    auto cancelBtn = Theme::MakeButton("edCancel", Tr("Cancel"), 90);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);
    auto saveBtn = Theme::MakeButton("edSave", editing ? Tr("Save") : Tr("Add"), 90, /*primary=*/true);
    saveBtn->onClick = [dlg, title = title.get(), url = url.get(), error = error.get()]() {
        if (title->GetText().empty() && url->GetText().empty()) {
            error->SetText(Tr("Give the password a title or a website."));
            return;
        }
        dlg->CloseDialog(DialogResult::OK);
    };
    buttonRow->AddChild(saveBtn);
    dialog->AddChild(buttonRow);

    PasswordEntry base;
    base.id = entry.id;
    base.created = entry.created;

    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [title, url, user, password, method, sso, group, notes, groups, base,
         onSubmit](DialogResult result) {
            if (result != DialogResult::OK) {
                password->SetText("");
                return;
            }
            PasswordEntry out = base;
            out.title    = title->GetText();
            out.url      = url->GetText();
            out.username = user->GetText();
            out.password = password->GetText();
            password->SetText("");
            out.notes    = notes->GetText();
            const int mi = method->GetSelectedIndex();
            const auto& all = AllSignInMethods();
            if (mi >= 0 && static_cast<size_t>(mi) < all.size()) out.method = all[static_cast<size_t>(mi)];
            out.ssoProvider = out.method == SignInMethod::SingleSignOn ? sso->GetText() : "";
            const int gi = group->GetSelectedIndex();
            out.groupId = (gi >= 0 && static_cast<size_t>(gi) < groups.size())
                              ? groups[static_cast<size_t>(gi)].first : kRootGroupId;
            if (out.title.empty()) out.title = HostOf(out.url);
            if (onSubmit) onSubmit(out);
            out.Wipe();
        },
        parent);
    dlg->SetFocusedElement(title.get());
}

} // namespace UltraPassword
