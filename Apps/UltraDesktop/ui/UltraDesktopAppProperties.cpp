// Apps/UltraDesktop/ui/UltraDesktopAppProperties.cpp
// An application's Properties window. See the header.
// Version: 1.0.0
// Last Modified: 2026-12-13
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopAppProperties.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr int kWindowWidth = 560;
constexpr int kWindowHeight = 500;
constexpr float kCaptionWidth = 130;
constexpr int kIcon = 40;

const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }

// What the entry is, as the type row says it.
std::string TypeOf(const UCDesktopEntry& entry, bool added) {
    std::string type;
    if (!entry.appUserModelId.empty()) {
        type = Tr("Microsoft Store application");
    } else if (!entry.shortcutPath.empty()) {
        std::string lower = entry.shortcutPath;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
        type = lower.size() > 4 && lower.compare(lower.size() - 4, 4, ".app") == 0 ? Tr("Application bundle")
                                                                                     : Tr("Shortcut");
    } else if (!entry.entryFile.empty()) {
        type = Tr("Desktop entry");
    } else {
        type = Tr("Program");
    }
    if (added) type += " - " + Tr("added to the Apps window");
    return type;
}

std::string Joined(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) {
        if (part.empty()) continue;
        if (!out.empty()) out += ", ";
        out += part;
    }
    return out;
}

std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id, const std::string& text, float width) {
    auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 28, text);
    button->SetStyle(ButtonStyle::FromTheme());
    button->layoutItem.SetFlexShrink(0.0f);
    return button;
}

// caption | value, the value selectable so a path can be copied.
std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, const std::string& caption,
                                              const std::string& value) {
    auto row = CreateContainer(id + ":row", 0, 0, 0, 0);
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    row->layoutItem.SetFlexShrink(0.0f);
    auto label = CreateLabel(id + ":caption", caption);
    label->SetTextColor(Roles().inkMuted);
    label->size.width = CSSLayout::Dimension::Px(kCaptionWidth);
    label->layoutItem.SetFlexShrink(0.0f);
    row->AddChild(label);
    auto text = CreateLabel(id, value);
    text->SetTextColor(Roles().ink);
    text->SetWrap(TextWrap::WrapWordChar);
    text->SetSelectable(true);
    text->SetTooltip(value);
    text->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    row->AddChild(text);
    return row;
}

std::shared_ptr<UltraCanvasLabel> MakeSectionTitle(const std::string& id, const std::string& text) {
    auto title = CreateLabel(id, text);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(Roles().ink);
    title->SetMargin(8, 0, 0, 0);
    title->layoutItem.SetFlexShrink(0.0f);
    return title;
}

} // namespace

std::string AppLocationFolder(const UCDesktopEntry& entry) {
    std::string file = !entry.shortcutPath.empty() ? entry.shortcutPath
                     : !entry.entryFile.empty()    ? entry.entryFile
                                                   : entry.program;
    if (file.empty()) return {};
    return PathToUtf8(PathFromUtf8(file).parent_path());
}

std::shared_ptr<UltraCanvasWindow> ShowAppProperties(UltraCanvasWindowBase* parent,
                                                     const AppPropertiesRequest& request) {
    const UCDesktopEntry& entry = request.entry;
    WindowConfig config;
    config.title = TrF("Properties of {0}", entry.name);
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    config.minWidth = 420;
    config.minHeight = 360;
    config.type = WindowType::Dialog;
    config.parentWindow = parent;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) return nullptr;
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(Roles().ground);
    UltraCanvasWindow* raw = window.get();
    // Escape closes, as every dialog of the framework does.
    window->SetEventCallback([raw](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
            raw->Close();
            return true;
        }
        return false;
    });

    auto content = CreateContainer("appProps:content", 0, 0, 0, 0);
    content->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    content->SetPadding(14, 16, 10, 16);
    content->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    {
        ContainerStyle style = ContainerStyle::FromTheme();
        style.autoShowScrollbars = true;
        style.autoShowHorizontalScrollbar = false;
        content->SetContainerStyle(style);
    }

    // The icon, the name, what it is for.
    auto head = CreateContainer("appProps:head", 0, 0, 0, 0);
    head->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    head->layoutItem.SetFlexShrink(0.0f);
    if (!entry.iconFile.empty()) {
        auto icon = std::make_shared<UltraCanvasImageElement>("appProps:icon", kIcon, kIcon);
        icon->LoadFromFile(entry.iconFile);
        icon->layoutItem.SetFlexShrink(0.0f);
        head->AddChild(icon);
    }
    auto titles = CreateContainer("appProps:titles", 0, 0, 0, 0);
    titles->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    titles->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    auto name = CreateLabel("appProps:name", entry.name);
    name->SetFontSize(15);
    name->SetFontWeight(FontWeight::Bold);
    name->SetTextColor(Roles().ink);
    titles->AddChild(name);
    const std::string about = entry.comment.empty() ? entry.genericName : entry.comment;
    if (!about.empty()) {
        auto line = CreateLabel("appProps:about", about);
        line->SetTextColor(Roles().inkMuted);
        line->SetWrap(TextWrap::WrapWord);
        titles->AddChild(line);
    }
    head->AddChild(titles);
    content->AddChild(head);

    // Where it is.
    content->AddChild(MakeSectionTitle("appProps:whereTitle", Tr("Location")));
    content->AddChild(MakeRow("appProps:type", Tr("Type"), TypeOf(entry, request.added)));
    if (!entry.program.empty()) content->AddChild(MakeRow("appProps:program", Tr("Program"), entry.program));
    if (!entry.shortcutPath.empty() && entry.shortcutPath != entry.program) {
        content->AddChild(MakeRow("appProps:shortcut", Tr("Shortcut"), entry.shortcutPath));
    }
    if (!entry.entryFile.empty()) content->AddChild(MakeRow("appProps:entryFile", Tr("Defined in"), entry.entryFile));
    if (!entry.exec.empty() && entry.shortcutPath.empty()) {
        content->AddChild(MakeRow("appProps:command", Tr("Command"), entry.exec));
    }
    if (!entry.workingDirectory.empty()) {
        content->AddChild(MakeRow("appProps:folder", Tr("Starts in"), entry.workingDirectory));
    }
    if (!entry.appUserModelId.empty()) {
        content->AddChild(MakeRow("appProps:storeId", Tr("Application ID"), entry.appUserModelId));
    }
    if (!entry.categories.empty()) {
        content->AddChild(MakeRow("appProps:categories", Tr("Categories"), Joined(entry.categories)));
    }
    auto status = CreateLabel("appProps:status", "");
    status->SetTextColor(Roles().inkMuted);
    status->layoutItem.SetFlexShrink(0.0f);
    const std::string folder = AppLocationFolder(entry);
    if (!folder.empty()) {
        auto open = MakeButton("appProps:openLocation", Tr("Open file location"), 160);
        open->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        open->SetTooltip(folder);
        UltraCanvasLabel* said = status.get();
        open->onClick = [folder, said]() {
            std::string error;
            if (!FileAssociations::OpenWithDefaultApplication({folder}, error)) {
                said->SetText(TrF("The folder could not be opened: {0}", error));
            }
        };
        content->AddChild(open);
    }

    // How it starts.
    content->AddChild(MakeSectionTitle("appProps:startTitle", Tr("Start options")));
    const bool store = !entry.appUserModelId.empty();
    auto admin = std::make_shared<UltraCanvasCheckbox>("appProps:admin", 0, 0, 420, 24, Tr("Run as administrator"));
    admin->SetChecked(request.options.asAdministrator);
    admin->layoutItem.SetFlexShrink(0.0f);
    if (store || !UltraCanvasDesktopShell::CanLaunchAsAdministrator()) {
        admin->SetChecked(false);
        admin->SetDisabled(true);
        admin->SetTooltip(store ? Tr("A Microsoft Store application cannot be started as administrator.")
                                : Tr("Not available here: starting a program as administrator needs pkexec (polkit)."));
    } else {
        admin->SetTooltip(Tr("Starts the application with administrator rights - the system asks you to allow it each time."));
    }
    content->AddChild(admin);

    const std::vector<DesktopCompatibilityMode> modes = UltraCanvasDesktopShell::CompatibilityModes();
    std::shared_ptr<UltraCanvasCheckbox> compat;
    std::shared_ptr<UltraCanvasDropdown> compatMode;
    if (!modes.empty()) {
        compat = std::make_shared<UltraCanvasCheckbox>("appProps:compat", 0, 0, 420, 24,
                                                       Tr("Run this program in compatibility mode for:"));
        compat->layoutItem.SetFlexShrink(0.0f);
        compatMode = std::make_shared<UltraCanvasDropdown>("appProps:compatMode", 0, 0, 260, 28);
        compatMode->layoutItem.SetFlexShrink(0.0f).SetAlignSelf(CSSLayout::AlignSelf::Start);
        compatMode->SetMargin(0, 0, 0, 24);
        int chosen = -1, windows7 = 0;
        for (size_t i = 0; i < modes.size(); ++i) {
            compatMode->AddItem(modes[i].name, modes[i].id);
            if (modes[i].id == request.options.compatibilityMode) chosen = static_cast<int>(i);
            if (modes[i].id == "WIN7RTM") windows7 = static_cast<int>(i);
        }
        compat->SetChecked(chosen >= 0);
        compatMode->SetSelectedIndex(chosen >= 0 ? chosen : windows7, false);
        compatMode->SetDisabled(chosen < 0);
        UltraCanvasDropdown* list = compatMode.get();
        compat->onStateChanged = [list](CheckedState, CheckedState now) {
            list->SetDisabled(now != CheckedState::Checked);
        };
        if (store) {
            compat->SetChecked(false);
            compat->SetDisabled(true);
            compatMode->SetDisabled(true);
        }
        content->AddChild(compat);
        content->AddChild(compatMode);
    }
    content->AddChild(status);
    window->AddChild(content);

    // OK keeps the choice, Cancel does not.
    auto bottom = CreateContainer("appProps:bottom", 0, 0, 0, 0);
    bottom->layout.SetFlexRow().SetFlexGap(8).SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bottom->layoutItem.SetFlexShrink(0.0f);
    bottom->SetPadding(8, 12, 8, 12);
    bottom->SetBorderTop(1, Roles().line);
    auto cancel = MakeButton("appProps:cancel", Tr("Cancel"), 90);
    cancel->onClick = [raw]() { raw->Close(); };
    auto ok = MakeButton("appProps:ok", Tr("OK"), 90);
    auto onSave = request.onSave;
    UltraCanvasCheckbox* adminBox = admin.get();
    UltraCanvasCheckbox* compatBox = compat.get();
    UltraCanvasDropdown* compatList = compatMode.get();
    std::vector<DesktopCompatibilityMode> offered = modes;
    ok->onClick = [raw, onSave, adminBox, compatBox, compatList, offered]() {
        DesktopLaunchOptions chosen;
        chosen.asAdministrator = adminBox->IsChecked() && !adminBox->IsDisabled();
        if (compatBox && compatList && compatBox->IsChecked() && !compatBox->IsDisabled()) {
            const int index = compatList->GetSelectedIndex();
            if (index >= 0 && static_cast<size_t>(index) < offered.size()) chosen.compatibilityMode = offered[index].id;
        }
        if (onSave) onSave(chosen);
        raw->Close();
    };
    bottom->AddChild(cancel);
    bottom->AddChild(ok);
    window->AddChild(bottom);

    window->Show();
    return window;
}

} // namespace UltraDesktop
