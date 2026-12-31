// include/UltraCanvasScriptWindow.h
// The Script Editor every application with scripts can open: an UltraScript
// to type, open, save and run, what it writes with log() below it, the
// reference of everything it can say in a window beside, and a list that
// writes the script in another of the three syntaxes. The window stays open
// next to what the scripts work on; what is in it is kept between starts.
//
// The application says what a script finds (translate, reference) and runs it
// (onRun); the window knows nothing about either.
//
// UltraCanvasScriptPermissionsWindow lists which application may control
// which with its scripts, and takes that back.
// Version: 1.3.0 - for any application (UltraCanvasScriptWindowOptions; it was ArtCreator's):
//                  OpenFile, ReadScript, a folder scripts are opened from and saved in, and Stop
//                  for a script that goes on after onRun has returned
// Version: 1.2.0 - a list to choose the syntax in - Modern, Natural, Classic - which writes the
//                  script in the editor in it
// Version: 1.1.0 - TakeRecorded: a script recorded in the application
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraScript/UltraScriptParser.h"
#include "UltraScript/UltraScriptValue.h"
#include "UltraScript/UltraScriptWriter.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

// What an application gives its Script Editor.
struct UltraCanvasScriptWindowOptions {
    // The same script in another syntax, and the reference: both from the
    // names the application's scripts find (UltraScriptWriter::Translate,
    // UltraScriptEnvironment::DictionaryText).
    std::function<UltraScriptWritten(const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to)> translate;
    std::function<std::string(UltraScriptSyntax)> reference;

    // What the editor shows the first time, in Modern: something to press Run on.
    std::string firstScript;
    // Where what is in the editor is kept between starts, a file of the
    // application's own; empty: it is not.
    std::filesystem::path draftFile;
    // Where Open and Save As begin (UTF-8); empty: where the system says.
    std::string folder;

    // The syntax chosen last, and a new choice to keep.
    UltraScriptSyntax syntax = UltraScriptSyntax::Modern;
    std::function<void(UltraScriptSyntax)> onSyntaxChosen;
};

class UltraCanvasScriptWindow : public UltraCanvasWindow {
public:
    explicit UltraCanvasScriptWindow(UltraCanvasScriptWindowOptions options);

    // Runs the script, passing on each line it writes, and hands over the
    // result, all on the UI thread: at once, or later - a script that controls
    // other applications waits for these, and one that takes long is run on a
    // thread. `progress` says what is waited for.
    using Say = std::function<void(const std::string&)>;
    std::function<void(const std::string& script, const Say& log, const Say& progress, const std::function<void(const UltraScriptResult&)>& done)> onRun;
    // Ends the script at work; its result still comes. When set, Run is Stop
    // for as long as one is.
    std::function<void()> onStop;

    void Run();
    bool IsRunning() const { return running; }
    // Keeps what is in the editor for the next time it opens.
    void SaveDraft() const;

    std::string GetScript() const { return code->GetText(); }
    void SetScript(const std::string& script);
    // The script of a file, as Open does with the one chosen: after asking
    // when the one in the editor has unsaved changes.
    void OpenFile(const std::string& path);
    // The syntax the list shows, which is that of the script. Chosen there,
    // or here, the script is written in it, and what is recorded later too; a
    // script that cannot be stays, and the output says why.
    UltraScriptSyntax GetSyntax() const { return syntax; }
    void ChooseSyntax(UltraScriptSyntax wanted);

    // A script just recorded, in Modern: in place of the one in the editor,
    // after asking when that has unsaved changes - or below it.
    void TakeRecorded(const std::string& recorded);
    std::string GetOutput() const { return output->GetText(); }

    // A script file's text. False when it cannot be read or is no text, with
    // the system's reason if there is one.
    static bool ReadScript(const std::string& path, std::string& script, std::string& error);
    // Asks for a script file, in `folder` at first, and hands over its path
    // and text. One that cannot be read is reported here.
    static void ChooseScript(UltraCanvasWindowBase* parent, const std::string& folder,
                             const std::function<void(const std::string& path, const std::string& script)>& onChosen);

private:
    void Open();
    void Save(bool askWhere);
    bool WriteTo(const std::string& path);
    void SetFile(const std::string& path);
    // Does it now, or once the user has agreed to lose the unsaved changes.
    void UnlessUnsaved(const std::function<void()>& act);
    void ShowReference();
    // The list and the colours of the words for this syntax.
    void ShowSyntax(UltraScriptSyntax now);
    void ShowError(const std::string& message, int line);
    void ShowOutput(const std::string& lines);
    void ShowResult(const UltraScriptResult& result, std::string lines);
    void ShowRunning(bool now);
    // `script`, written in Modern, in the syntax chosen. One that cannot be
    // stays Modern.
    std::string InSyntax(const std::string& script, UltraScriptSyntax wanted) const;

    UltraCanvasScriptWindowOptions options;                 // options.syntax: the one chosen
    std::shared_ptr<UltraCanvasButton> runButton;
    std::shared_ptr<UltraCanvasTextArea> code;
    std::shared_ptr<UltraCanvasTextArea> output;
    std::shared_ptr<UltraCanvasDropdown> syntaxList;
    UltraScriptSyntax syntax = UltraScriptSyntax::Modern;   // of the script in the editor
    bool running = false;
    std::string filePath;           // of the script open; empty for one never saved
    std::string savedText;          // as it is there
    std::shared_ptr<UltraCanvasWindow> referenceWindow;
    std::shared_ptr<bool> here = std::make_shared<bool>();      // gone with the window: a result may come later
};

// Which application may control which, and a button to take it back.
class UltraCanvasScriptPermissionsWindow : public UltraCanvasWindow {
public:
    UltraCanvasScriptPermissionsWindow();

private:
    void Fill();
    std::shared_ptr<UltraCanvasContainer> list;
};

} // namespace UltraCanvas
