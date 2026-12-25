// Apps/ArtCreator/ArtCreatorScriptWindow.cpp
// Script > Script Editor: see ArtCreatorScriptWindow.h.
// Version: 1.2.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "ArtCreatorScriptWindow.h"
#include "ArtCreatorDialogs.h"
#include "ArtCreatorScript.h"
#include "ArtCreatorSettings.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSplitPane.h"
#include "UltraScript/UltraScriptApplications.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace UltraCanvas {

using namespace ArtCreatorDialogParts;

namespace {
    constexpr const char* kExtension = "ultrascript";
    constexpr float kCodeSize = 13.0f;
    constexpr size_t kMostBytes = 4u * 1024u * 1024u;       // of a script file

    // What the editor shows the first time: something to press Run on.
    constexpr const char* kFirstScript =
        "// A ring of circles. Press Run; Edit > Undo takes it back.\n"
        "const x = document.width / 2;\n"
        "const y = document.height / 2;\n"
        "const r = mm(50);\n"
        "const ring = [];\n"
        "\n"
        "for (let angle = 0; angle < 360; angle += 30) {\n"
        "    const a = radians(angle);\n"
        "    const dot = document.circle(x + r * cos(a), y + r * sin(a), mm(10));\n"
        "    dot.fill = hsl(angle, 80, 55);\n"
        "    ring.append(dot);\n"
        "}\n"
        "document.selection = [document.group(ring)];\n"
        "log(\"Drew \" + ring.length + \" circles\");\n";

    constexpr UltraScriptSyntax kSyntaxes[] = { UltraScriptSyntax::Modern, UltraScriptSyntax::Natural, UltraScriptSyntax::Classic };

    std::string NameOf(UltraScriptSyntax syntax) {
        switch (syntax) {
            case UltraScriptSyntax::Natural: return Tr("Natural");
            case UltraScriptSyntax::Classic: return Tr("Classic");
            default: return Tr("Modern");
        }
    }

    // `script`, written in Modern, in the syntax the user chose. One that
    // cannot be stays Modern.
    std::string InSyntax(const std::string& script, UltraScriptSyntax wanted) {
        if (wanted == UltraScriptSyntax::Modern) return script;
        const UltraScriptWritten w = ArtCreatorScriptHost::Translate(script, UltraScriptSyntax::Modern, wanted);
        return w.success ? w.text : script;
    }

    // The program's own file, not one of the user's.
    std::filesystem::path DraftPath() {
        const std::filesystem::path folder = ArtCreatorSettings::ConfigFolder();
        return folder.empty() ? folder : folder / "draft.ultrascript";
    }

    std::string ReadDraft() {
        const auto path = DraftPath();
        if (path.empty()) return std::string();
        std::ifstream in(path, std::ios::binary);
        return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) : std::string();
    }

    std::string NameOf(const std::string& path) { return path.substr(path.find_last_of("/\\") + 1); }

    std::shared_ptr<UltraCanvasTextArea> CodeArea(const std::string& id) {
        auto area = std::make_shared<UltraCanvasTextArea>(id, 0, 0, 0, 0);
        area->SetFontFamily("monospace");
        area->SetFontSize(kCodeSize);
        area->SetWordWrap(false);
        area->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return area;
    }

    // The reference, in a window of its own to read beside the script.
    class ReferenceWindow : public UltraCanvasWindow {
    public:
        explicit ReferenceWindow(UltraScriptSyntax syntax) : UltraCanvasWindow() {
            config_.title = Tr("Script Reference");
            config_.width = 760; config_.height = 640;
            config_.minWidth = 360; config_.minHeight = 240;
            config_.resizable = true;
            config_.deleteOnClose = true;
            StyleDialog(*this, config_);
            SetPadding(0);
            auto text = CodeArea("acs-reference");
            text->SetReadOnly(true);
            text->SetWordWrap(true);
            text->SetText(ArtCreatorScriptHost::ReferenceText(syntax));
            AddChild(text);
        }
    };
}

ArtCreatorScriptWindow::ArtCreatorScriptWindow() : UltraCanvasWindow() {
    config_.title = Tr("Script Editor");
    config_.width = 720; config_.height = 560;
    config_.minWidth = 480; config_.minHeight = 320;
    config_.resizable = true;
    config_.deleteOnClose = true;
    StyleDialog(*this, config_);
    // The script and its output from edge to edge; only the buttons keep a margin.
    SetPadding(0);
    layout.SetFlexGap(0);

    auto bar = std::make_shared<UltraCanvasContainer>("acs-bar", 0, 0, 0, 48);
    bar->SetPadding(9, 10);
    bar->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    const auto button = [&bar](const std::string& id, const std::string& text, std::function<void()> act) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, 84, 28, text);
        b->onClick = std::move(act);
        SizeButtonToText(b);
        bar->AddChild(b);
        return b;
    };
    auto run = button("acs-run", Tr("Run"), [this]() { Run(); });
    run->SetStyle(ButtonStyles::PrimaryStyle());
    run->SetTooltip("F5");
    button("acs-open", Tr("Open..."), [this]() { Open(); });
    button("acs-save", Tr("Save"), [this]() { Save(false); });
    button("acs-save-as", Tr("Save As..."), [this]() { Save(true); });
    button("acs-reference-button", Tr("Reference"), [this]() { ShowReference(); });
    auto space = std::make_shared<UltraCanvasContainer>("acs-space", 0, 0, 0, 1);
    space->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bar->AddChild(space);
    syntaxList = CreateDropdown("acs-syntax", 0, 0, 120, 28);
    for (const auto s : kSyntaxes) syntaxList->AddItem(NameOf(s));
    syntaxList->SetTooltip(Tr("The syntax scripts are written in"));
    syntaxList->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    syntaxList->onSelectionChanged = [this](int index, const DropdownItem&) { if (index >= 0 && index < 3) ChooseSyntax(kSyntaxes[index]); };
    bar->AddChild(syntaxList);
    AddChild(bar);

    auto split = CreateVerticalSplitPane("acs-split", 0, 0, 0, 0);
    split->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    const auto pane = [&split](double weight, const std::shared_ptr<UltraCanvasTextArea>& area) {
        auto p = split->AddPane(weight);
        p->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        p->AddChild(area);
    };
    code = CodeArea("acs-code");
    code->SetHighlightSyntax(true);
    code->SetShowLineNumbers(true);
    code->SetHighlightCurrentLine(true);            // where an error is
    code->SetTabSize(4);
    code->SetOnTextChanged([this](const std::string&) { code->ClearMarkers(); });    // it spoke of the text before
    pane(3.0, code);
    output = CodeArea("acs-output");
    output->SetReadOnly(true);
    output->SetWordWrap(true);
    pane(1.0, output);
    split->SetPaneMinSize(0, 100);
    split->SetPaneMinSize(1, 60);
    AddChild(split);

    InstallEventFilter("acs-keys", [this](const UCEvent& e) {
        if (e.virtualKey != UCKeys::F5) return false;
        Run();
        return true;
    }, { UCEventType::KeyDown });

    const std::string draft = ReadDraft();
    ArtCreatorSettings settings;
    settings.Load();
    code->SetText(draft.empty() ? InSyntax(kFirstScript, settings.scriptSyntax) : draft);
    if (draft.empty()) savedText = code->GetText();
    ShowSyntax(UltraScriptParser::SyntaxOf(code->GetText(), settings.scriptSyntax));
}

void ArtCreatorScriptWindow::SetScript(const std::string& script) {
    code->ClearMarkers();
    code->SetText(script);
    output->SetText("");
    ShowSyntax(UltraScriptParser::SyntaxOf(script, syntax));
}

// ===== SYNTAX =====

void ArtCreatorScriptWindow::ShowSyntax(UltraScriptSyntax now) {
    syntax = now;
    // Modern has JavaScript's words, the other two AppleScript's.
    code->SetProgrammingLanguage(now == UltraScriptSyntax::Modern ? "JavaScript" : "AppleScript");
    syntaxList->SetSelectedIndex(static_cast<int>(std::find(std::begin(kSyntaxes), std::end(kSyntaxes), now) - std::begin(kSyntaxes)), false);
}

void ArtCreatorScriptWindow::ChooseSyntax(UltraScriptSyntax wanted) {
    const std::string script = code->GetText();
    const UltraScriptSyntax now = UltraScriptParser::SyntaxOf(script, syntax);
    if (now != wanted && script.find_first_not_of(" \t\r\n") != std::string::npos) {
        const UltraScriptWritten written = ArtCreatorScriptHost::Translate(script, now, wanted);
        if (!written.success) {
            ShowSyntax(now);
            output->SetText(TrF("This script cannot be written in the {0} syntax:", NameOf(wanted)) + "\n" +
                            (written.errorLine > 0 ? TrF("Line {0}: {1}", std::to_string(written.errorLine), written.errorMessage) : written.errorMessage) + "\n");
            ShowError(written.errorMessage, written.errorLine);
            return;
        }
        const bool untouched = script == savedText && filePath.empty();
        code->ClearMarkers();
        code->SetText(written.text);
        output->SetText("");
        if (untouched) savedText = code->GetText();       // still nothing of the user's
    }
    ShowSyntax(wanted);
    ArtCreatorSettings settings;
    settings.Load();
    settings.Update([wanted](ArtCreatorSettings& s) { s.scriptSyntax = wanted; });
    if (referenceWindow) referenceWindow->Close();        // which speaks of the other
}

void ArtCreatorScriptWindow::ShowError(const std::string& message, int line) {
    if (line <= 0) return;
    code->AddErrorMarker(line - 1, message);
    code->GoToLine(line - 1);
    code->SetFocus(true);
}

void ArtCreatorScriptWindow::TakeRecorded(const std::string& recorded) {
    ArtCreatorSettings settings;
    settings.Load();
    const std::string script = InSyntax(recorded, settings.scriptSyntax);
    const auto replace = [this, script]() {
        SetScript(script);
        filePath.clear();       // a script of its own: Save asks where
        savedText.clear();
        SetWindowTitle(Tr("Script Editor"));
    };
    if (code->GetText().empty() || code->GetText() == savedText) { replace(); return; }
    UltraCanvasDialogManager::ShowConfirmation(Tr("The script in the editor has unsaved changes. Replace it with the recorded one? No keeps it and adds the recorded one below."),
                                               Tr("Recorded Script"), [this, replace, recorded](bool yes) {
        if (yes) { replace(); return; }
        code->ClearMarkers();
        const std::string before = code->GetText();
        code->SetText(before + "\n\n" + InSyntax(recorded, UltraScriptParser::SyntaxOf(before, syntax)));
    }, this);
}

void ArtCreatorScriptWindow::Run() {
    if (!onRun) return;
    // Kept before it runs: whatever the script does, it is not lost.
    SaveDraft();
    code->ClearMarkers();
    const auto lines = std::make_shared<std::string>();
    onRun(code->GetText(), [lines](const std::string& line) { *lines += line + "\n"; },
          [this, still = std::weak_ptr<bool>(here)](const std::string& waiting) { if (!still.expired()) output->SetText(waiting + "\n"); },
          [this, still = std::weak_ptr<bool>(here), lines](const UltraScriptResult& result) { if (!still.expired()) ShowResult(result, *lines); });
}

void ArtCreatorScriptWindow::ShowResult(const UltraScriptResult& result, std::string lines) {
    if (result.success) {
        if (!result.value.IsNull()) lines += "= " + result.valueText + "\n";
    } else {
        lines += result.ErrorText() + "\n";
        ShowError(result.errorMessage, result.errorLine);
    }
    ShowSyntax(UltraScriptParser::SyntaxOf(code->GetText(), syntax));       // of what was typed or pasted
    output->SetText(lines);
    output->GoToLine(static_cast<int>(std::count(lines.begin(), lines.end(), '\n')));     // the end of it in view
}

// ===== FILES =====

void ArtCreatorScriptWindow::SaveDraft() const {
    const auto path = DraftPath();
    if (path.empty()) return;
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (out) out << code->GetText();
}

void ArtCreatorScriptWindow::SetFile(const std::string& path) {
    filePath = path;
    savedText = code->GetText();
    SetWindowTitle(NameOf(path) + " - " + Tr("Script Editor"));
}

void ArtCreatorScriptWindow::ChooseScript(UltraCanvasWindowBase* parent, const std::function<void(const std::string&, const std::string&)>& onChosen) {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open Script"))
        .AddFilter(Tr("Scripts"), std::vector<std::string>{ kExtension })
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(parent);
    UltraCanvasFileLoader::OpenFileDialog(opts, [parent, onChosen](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        const FileBytesResult read = UltraCanvasFileLoader::LoadFile(path);
        // A text, not a picture picked by mistake.
        const bool text = read.success && read.bytes.size() <= kMostBytes && std::find(read.bytes.begin(), read.bytes.end(), uint8_t{0}) == read.bytes.end();
        if (!text) {
            UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", NameOf(path)) + (read.error.empty() ? std::string() : "\n" + read.error),
                                                Tr("Open Script"), nullptr, parent);
            return;
        }
        std::string script(read.bytes.begin(), read.bytes.end());
        if (script.rfind("\xEF\xBB\xBF", 0) == 0) script.erase(0, 3);
        onChosen(path, script);
    });
}

void ArtCreatorScriptWindow::Open() {
    const auto choose = [this]() {
        ChooseScript(this, [this](const std::string& path, const std::string& script) {
            SetScript(script);
            SetFile(path);
        });
    };
    if (code->GetText().empty() || code->GetText() == savedText) { choose(); return; }
    UltraCanvasDialogManager::ShowConfirmation(Tr("The script has unsaved changes. Discard them?"), Tr("Open Script"),
                                               [choose](bool yes) { if (yes) choose(); }, this);
}

bool ArtCreatorScriptWindow::WriteTo(const std::string& path) {
    const std::string text = code->GetText();
    std::string error;
    if (!UltraCanvasFileLoader::SaveFile(path, std::vector<uint8_t>(text.begin(), text.end()), error)) {
        UltraCanvasDialogManager::ShowError(TrF("Could not save {0}", NameOf(path)) + (error.empty() ? std::string() : "\n" + error),
                                            Tr("Save Script"), nullptr, this);
        return false;
    }
    SetFile(path);
    return true;
}

void ArtCreatorScriptWindow::Save(bool askWhere) {
    if (!askWhere && !filePath.empty()) { WriteTo(filePath); return; }
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save Script"))
        .AddFilter(Tr("Scripts"), std::vector<std::string>{ kExtension })
        .SetDefaultFileName(filePath.empty() ? std::string("script.") + kExtension : NameOf(filePath))
        .SetDefaultExtension(kExtension)
        .SetParentWindow(this);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r == DialogResult::OK && !path.empty()) WriteTo(path);
    });
}

void ArtCreatorScriptWindow::ShowReference() {
    if (referenceWindow) { referenceWindow->RaiseAndFocus(); return; }
    referenceWindow = std::make_shared<ReferenceWindow>(syntax);
    referenceWindow->onWindowClosed = [this]() { referenceWindow.reset(); };
    referenceWindow->Create();
    referenceWindow->SetTransientParent(this);
    referenceWindow->CenterOnParent(this);
    referenceWindow->Show();
}

// ===== PERMISSIONS =====

ArtCreatorScriptPermissionsWindow::ArtCreatorScriptPermissionsWindow() : UltraCanvasWindow() {
    config_.title = Tr("Script Permissions");
    config_.width = 520; config_.height = 360;
    config_.minWidth = 360; config_.minHeight = 220;
    config_.resizable = true;
    config_.deleteOnClose = true;
    StyleDialog(*this, config_);
    auto intro = CreateLabel("asp-intro", 0, 0, 0, 0, Tr("These applications may be controlled by the scripts of others. An application asks before it lets another one in; after Remove it asks again."));
    intro->SetWrap(TextWrap::WrapWord);
    intro->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    AddChild(intro);
    list = std::make_shared<UltraCanvasContainer>("asp-list", 0, 0, 0, 0);
    list->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    AddChild(list);
    Fill();
}

void ArtCreatorScriptPermissionsWindow::Fill() {
    list->ClearChildren();
    const auto transport = UltraScriptApplications::Transport();
    const auto permissions = transport ? transport->Permissions() : std::vector<UltraScriptPermission>();
    int number = 0;
    const auto label = [](const std::string& id, const std::string& text) {
        auto l = CreateLabel(id, 0, 0, 0, 28, text);
        l->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        return l;
    };
    for (const auto& p : permissions) {
        const std::string id = std::to_string(++number);
        auto row = std::make_shared<UltraCanvasContainer>("asp-row-" + id, 0, 0, 0, 30);
        row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        auto text = label("asp-text-" + id, TrF("{0} may control {1}", p.from, p.to));
        text->SetTooltip(p.fromProgram);
        row->AddChild(text);
        auto remove = std::make_shared<UltraCanvasButton>("asp-remove-" + id, 0, 0, 84, 28, Tr("Remove"));
        remove->SetAccessibleName(TrF("Remove: {0} may control {1}", p.from, p.to));
        SizeButtonToText(remove);
        // Later: the button is gone with its row.
        remove->onClick = [this, p]() {
            if (const auto now = UltraScriptApplications::Transport()) now->Revoke(p);
            if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                app->PostToUIThread([weak = std::weak_ptr<UltraCanvasContainer>(list), this]() { if (weak.lock()) Fill(); });
        };
        row->AddChild(remove);
        list->AddChild(row);
    }
    if (permissions.empty()) {
        auto none = label("asp-none", Tr("No application may be controlled by another."));
        none->layoutItem.SetFlexGrow(0).SetFlexShrink(0);    // at the top, where the rows are
        list->AddChild(none);
    }
}

} // namespace UltraCanvas
