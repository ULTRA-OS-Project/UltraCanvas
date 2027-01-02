// core/UltraCanvasScriptWindow.cpp
// The Script Editor and the list of script permissions: see
// UltraCanvasScriptWindow.h.
// Author: UltraCanvas Framework

#include "UltraCanvasScriptWindow.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSplitPane.h"
#include "UltraScript/UltraScriptApplications.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

namespace UltraCanvas {

namespace {
    constexpr const char* kExtension = "ultrascript";
    constexpr float kCodeSize = 13.0f;
    constexpr size_t kMostBytes = 4u * 1024u * 1024u;       // of a script file

    constexpr UltraScriptSyntax kSyntaxes[] = { UltraScriptSyntax::Modern, UltraScriptSyntax::Natural, UltraScriptSyntax::Classic };

    std::string NameOf(UltraScriptSyntax syntax) {
        switch (syntax) {
            case UltraScriptSyntax::Natural: return TrC("script syntax", "Natural");
            case UltraScriptSyntax::Classic: return TrC("script syntax", "Classic");
            default: return TrC("script syntax", "Modern");
        }
    }

    std::string ReadText(const std::filesystem::path& path) {
        if (path.empty()) return std::string();
        std::ifstream in(path, std::ios::binary);
        return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) : std::string();
    }

    std::string NameOf(const std::string& path) { return path.substr(path.find_last_of("/\\") + 1); }

    // The look of a settings window: the section page, its parts in a column.
    void StyleWindow(UltraCanvasWindow& window, WindowConfig& config, int width, int height, int minWidth, int minHeight) {
        config.width = width; config.height = height;
        config.minWidth = minWidth; config.minHeight = minHeight;
        config.resizable = true;
        config.deleteOnClose = true;
        config.backgroundColor = GroupBoxVisualStyle::SectionPageColor();
        window.SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());
        window.SetPadding(10);
        window.layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }

    void SizeButtonToText(const std::shared_ptr<UltraCanvasButton>& button) {
        button->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(88.0f);
        button->boxConstraints = limits;
        button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    }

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
        explicit ReferenceWindow(const std::string& words) : UltraCanvasWindow() {
            config_.title = Tr("Script Reference");
            StyleWindow(*this, config_, 760, 640, 360, 240);
            SetPadding(0);
            auto text = CodeArea("script-reference");
            text->SetReadOnly(true);
            text->SetWordWrap(true);
            text->SetText(words);
            AddChild(text);
        }
    };
}

UltraCanvasScriptWindow::UltraCanvasScriptWindow(UltraCanvasScriptWindowOptions given) : UltraCanvasWindow(), options(std::move(given)) {
    config_.title = Tr("Script Editor");
    StyleWindow(*this, config_, 720, 560, 480, 320);
    // The script and its output from edge to edge; only the buttons keep a margin.
    SetPadding(0);
    layout.SetFlexGap(0);

    auto bar = std::make_shared<UltraCanvasContainer>("script-bar", 0, 0, 0, 48);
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
    runButton = button("script-run", Tr("Run"), [this]() { Run(); });
    runButton->SetStyle(ButtonStyles::PrimaryStyle());
    runButton->SetTooltip("F5");
    button("script-open", Tr("Open..."), [this]() { Open(); });
    button("script-save", Tr("Save"), [this]() { Save(false); });
    button("script-save-as", Tr("Save As..."), [this]() { Save(true); });
    button("script-reference-button", TrC("script", "Reference"), [this]() { ShowReference(); });
    auto space = std::make_shared<UltraCanvasContainer>("script-space", 0, 0, 0, 1);
    space->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bar->AddChild(space);
    syntaxList = CreateDropdown("script-syntax", 0, 0, 120, 28);
    for (const auto s : kSyntaxes) syntaxList->AddItem(NameOf(s));
    syntaxList->SetTooltip(Tr("The syntax scripts are written in"));
    syntaxList->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    syntaxList->onSelectionChanged = [this](int index, const DropdownItem&) { if (index >= 0 && index < 3) ChooseSyntax(kSyntaxes[index]); };
    bar->AddChild(syntaxList);
    AddChild(bar);

    auto split = CreateVerticalSplitPane("script-split", 0, 0, 0, 0);
    split->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    const auto pane = [&split](double weight, const std::shared_ptr<UltraCanvasTextArea>& area) {
        auto p = split->AddPane(weight);
        p->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        p->AddChild(area);
    };
    code = CodeArea("script-code");
    code->SetHighlightSyntax(true);
    code->SetShowLineNumbers(true);
    code->SetHighlightCurrentLine(true);            // where an error is
    code->SetTabSize(4);
    code->SetOnTextChanged([this](const std::string&) { code->ClearMarkers(); });    // it spoke of the text before
    pane(3.0, code);
    output = CodeArea("script-output");
    output->SetReadOnly(true);
    output->SetWordWrap(true);
    pane(1.0, output);
    split->SetPaneMinSize(0, 100);
    split->SetPaneMinSize(1, 60);
    AddChild(split);

    InstallEventFilter("script-keys", [this](const UCEvent& e) {
        if (e.virtualKey != UCKeys::F5) return false;
        Run();
        return true;
    }, { UCEventType::KeyDown });

    const std::string draft = ReadText(options.draftFile);
    code->SetText(draft.empty() ? InSyntax(options.firstScript, options.syntax) : draft);
    if (draft.empty()) savedText = code->GetText();
    ShowSyntax(UltraScriptParser::SyntaxOf(code->GetText(), options.syntax));
}

void UltraCanvasScriptWindow::SetScript(const std::string& script) {
    code->ClearMarkers();
    code->SetText(script);
    output->SetText("");
    ShowSyntax(UltraScriptParser::SyntaxOf(script, syntax));
}

// ===== SYNTAX =====

std::string UltraCanvasScriptWindow::InSyntax(const std::string& script, UltraScriptSyntax wanted) const {
    if (wanted == UltraScriptSyntax::Modern || !options.translate) return script;
    const UltraScriptWritten w = options.translate(script, UltraScriptSyntax::Modern, wanted);
    return w.success ? w.text : script;
}

void UltraCanvasScriptWindow::ShowSyntax(UltraScriptSyntax now) {
    syntax = now;
    // Modern has JavaScript's words, the other two AppleScript's.
    code->SetProgrammingLanguage(now == UltraScriptSyntax::Modern ? "JavaScript" : "AppleScript");
    syntaxList->SetSelectedIndex(static_cast<int>(std::find(std::begin(kSyntaxes), std::end(kSyntaxes), now) - std::begin(kSyntaxes)), false);
}

void UltraCanvasScriptWindow::ChooseSyntax(UltraScriptSyntax wanted) {
    const std::string script = code->GetText();
    const UltraScriptSyntax now = UltraScriptParser::SyntaxOf(script, syntax);
    if (now != wanted && options.translate && script.find_first_not_of(" \t\r\n") != std::string::npos) {
        const UltraScriptWritten written = options.translate(script, now, wanted);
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
    options.syntax = wanted;
    if (options.onSyntaxChosen) options.onSyntaxChosen(wanted);
    if (referenceWindow) referenceWindow->Close();        // which speaks of the other
}

void UltraCanvasScriptWindow::ShowError(const std::string& message, int line) {
    if (line <= 0) return;
    code->AddErrorMarker(line - 1, message);
    code->GoToLine(line - 1);
    code->SetFocus(true);
}

void UltraCanvasScriptWindow::TakeRecorded(const std::string& recorded) {
    const std::string script = InSyntax(recorded, options.syntax);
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

// ===== RUNNING =====

void UltraCanvasScriptWindow::Run() {
    if (running && onStop) { onStop(); return; }
    if (!onRun) return;
    // Kept before it runs: whatever the script does, it is not lost.
    SaveDraft();
    code->ClearMarkers();
    struct Progress { std::string lines; bool later = false; };     // later: onRun has returned, the script goes on
    const auto now = std::make_shared<Progress>();
    running = true;
    output->SetText("");
    onRun(code->GetText(),
          [this, still = std::weak_ptr<bool>(here), now](const std::string& line) {
              now->lines += line + "\n";
              if (now->later && !still.expired()) ShowOutput(now->lines);
          },
          [this, still = std::weak_ptr<bool>(here)](const std::string& waiting) { if (!still.expired()) output->SetText(waiting + "\n"); },
          [this, still = std::weak_ptr<bool>(here), now](const UltraScriptResult& result) {
              if (still.expired()) return;
              running = false;
              ShowRunning(false);
              ShowResult(result, now->lines);
          });
    now->later = true;
    if (running) ShowRunning(true);
}

void UltraCanvasScriptWindow::ShowRunning(bool now) {
    if (onStop) runButton->SetText(now ? Tr("Stop") : Tr("Run"));
}

void UltraCanvasScriptWindow::ShowOutput(const std::string& lines) {
    output->SetText(lines);
    output->GoToLine(static_cast<int>(std::count(lines.begin(), lines.end(), '\n')));     // the end of it in view
}

void UltraCanvasScriptWindow::ShowResult(const UltraScriptResult& result, std::string lines) {
    if (result.success) {
        if (!result.value.IsNull()) lines += "= " + result.valueText + "\n";
    } else {
        lines += result.ErrorText() + "\n";
        ShowError(result.errorMessage, result.errorLine);
    }
    ShowSyntax(UltraScriptParser::SyntaxOf(code->GetText(), syntax));       // of what was typed or pasted
    ShowOutput(lines);
}

// ===== FILES =====

void UltraCanvasScriptWindow::SaveDraft() const {
    if (options.draftFile.empty()) return;
    std::error_code ignored;
    std::filesystem::create_directories(options.draftFile.parent_path(), ignored);
    std::ofstream out(options.draftFile, std::ios::binary | std::ios::trunc);
    if (out) out << code->GetText();
}

void UltraCanvasScriptWindow::SetFile(const std::string& path) {
    filePath = path;
    savedText = code->GetText();
    SetWindowTitle(NameOf(path) + " - " + Tr("Script Editor"));
}

bool UltraCanvasScriptWindow::ReadScript(const std::string& path, std::string& script, std::string& error) {
    const FileBytesResult read = UltraCanvasFileLoader::LoadFile(path);
    error = read.error;
    // A text, not a picture picked by mistake.
    if (!read.success || read.bytes.size() > kMostBytes || std::find(read.bytes.begin(), read.bytes.end(), uint8_t{0}) != read.bytes.end()) return false;
    script.assign(read.bytes.begin(), read.bytes.end());
    if (script.rfind("\xEF\xBB\xBF", 0) == 0) script.erase(0, 3);
    return true;
}

namespace {
    void SayNotOpened(UltraCanvasWindowBase* parent, const std::string& path, const std::string& error) {
        UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", NameOf(path)) + (error.empty() ? std::string() : "\n" + error),
                                            Tr("Open Script"), nullptr, parent);
    }
}

void UltraCanvasScriptWindow::ChooseScript(UltraCanvasWindowBase* parent, const std::string& folder,
                                           const std::function<void(const std::string&, const std::string&)>& onChosen) {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Open Script"))
        .AddFilter(Tr("Scripts"), std::vector<std::string>{ kExtension })
        .AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetInitialDirectory(folder)
        .SetParentWindow(parent);
    const auto asking = parent ? parent->weak_from_this() : std::weak_ptr<UltraCanvasUIElement>();
    UltraCanvasFileLoader::OpenFileDialog(opts, [parent, asking, onChosen](DialogResult r, const std::string& path) {
        if (r != DialogResult::OK || path.empty()) return;
        std::string script, error;
        if (ReadScript(path, script, error)) onChosen(path, script);
        else SayNotOpened(asking.expired() ? nullptr : parent, path, error);
    });
}

void UltraCanvasScriptWindow::UnlessUnsaved(const std::function<void()>& act) {
    if (code->GetText().empty() || code->GetText() == savedText) { act(); return; }
    UltraCanvasDialogManager::ShowConfirmation(Tr("The script has unsaved changes. Discard them?"), Tr("Open Script"),
                                               [act, still = std::weak_ptr<bool>(here)](bool yes) {
        if (yes && !still.expired()) act();
    }, this);
}

void UltraCanvasScriptWindow::Open() {
    UnlessUnsaved([this]() {
        ChooseScript(this, options.folder, [this, still = std::weak_ptr<bool>(here)](const std::string& path, const std::string& script) {
            if (still.expired()) return;
            SetScript(script);
            SetFile(path);
        });
    });
}

void UltraCanvasScriptWindow::OpenFile(const std::string& path) {
    if (path == filePath && code->GetText() == savedText) return;       // it is there
    UnlessUnsaved([this, path]() {
        std::string script, error;
        if (!ReadScript(path, script, error)) { SayNotOpened(this, path, error); return; }
        SetScript(script);
        SetFile(path);
    });
}

bool UltraCanvasScriptWindow::WriteTo(const std::string& path) {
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

void UltraCanvasScriptWindow::Save(bool askWhere) {
    if (!askWhere && !filePath.empty()) { WriteTo(filePath); return; }
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save Script"))
        .AddFilter(Tr("Scripts"), std::vector<std::string>{ kExtension })
        .SetDefaultFileName(filePath.empty() ? std::string("script.") + kExtension : NameOf(filePath))
        .SetDefaultExtension(kExtension)
        .SetInitialDirectory(filePath.empty() ? options.folder : std::string())
        .SetParentWindow(this);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult r, const std::string& path) {
        if (r == DialogResult::OK && !path.empty()) WriteTo(path);
    });
}

void UltraCanvasScriptWindow::ShowReference() {
    if (referenceWindow) { referenceWindow->RaiseAndFocus(); return; }
    if (!options.reference) return;
    referenceWindow = std::make_shared<ReferenceWindow>(options.reference(syntax));
    referenceWindow->onWindowClosed = [this, still = std::weak_ptr<bool>(here)]() {
        if (!still.expired()) referenceWindow.reset();
    };
    referenceWindow->Create();
    referenceWindow->SetTransientParent(this);
    referenceWindow->CenterOnParent(this);
    referenceWindow->Show();
}

// ===== PERMISSIONS =====

UltraCanvasScriptPermissionsWindow::UltraCanvasScriptPermissionsWindow() : UltraCanvasWindow() {
    config_.title = Tr("Script Permissions");
    StyleWindow(*this, config_, 520, 360, 360, 220);
    auto intro = CreateLabel("script-permission-intro", 0, 0, 0, 0, Tr("These applications may be controlled by the scripts of others. An application asks before it lets another one in; after Remove it asks again."));
    intro->SetWrap(TextWrap::WrapWord);
    intro->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    AddChild(intro);
    list = std::make_shared<UltraCanvasContainer>("script-permission-list", 0, 0, 0, 0);
    list->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    AddChild(list);
    Fill();
}

void UltraCanvasScriptPermissionsWindow::Fill() {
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
        auto row = std::make_shared<UltraCanvasContainer>("script-permission-row-" + id, 0, 0, 0, 30);
        row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        auto text = label("script-permission-text-" + id, TrF("{0} may control {1}", p.from, p.to));
        text->SetTooltip(p.fromProgram);
        row->AddChild(text);
        auto remove = std::make_shared<UltraCanvasButton>("script-permission-remove-" + id, 0, 0, 84, 28, Tr("Remove"));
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
        auto none = label("script-permission-none", Tr("No application may be controlled by another."));
        none->layoutItem.SetFlexGrow(0).SetFlexShrink(0);    // at the top, where the rows are
        list->AddChild(none);
    }
}

} // namespace UltraCanvas
