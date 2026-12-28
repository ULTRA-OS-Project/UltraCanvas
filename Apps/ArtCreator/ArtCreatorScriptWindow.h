// Apps/ArtCreator/ArtCreatorScriptWindow.h
// Script > Script Editor: a script to type, open and save, what it writes
// with log() below it, and the reference of everything it can say in a
// window beside. The window stays open next to the drawing; what is in it is
// kept between starts.
// Version: 1.2.0 - a list to choose the syntax in - Modern, Natural, Classic - which writes the
//                  script in the editor in it
// Version: 1.1.0 - TakeRecorded: a script recorded in the drawing
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraScript/UltraScriptParser.h"
#include "UltraScript/UltraScriptValue.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

class ArtCreatorScriptWindow : public UltraCanvasWindow {
public:
    ArtCreatorScriptWindow();

    // Runs the script on the drawing, passing on each line it writes, and
    // hands over the result: at once, or - for a script that controls other
    // applications - when these are ready. `progress` says what is waited for.
    using Say = std::function<void(const std::string&)>;
    std::function<void(const std::string& script, const Say& log, const Say& progress, const std::function<void(const UltraScriptResult&)>& done)> onRun;

    void Run();
    // Keeps what is in the editor for the next time it opens.
    void SaveDraft() const;

    std::string GetScript() const { return code->GetText(); }
    void SetScript(const std::string& script);
    // The syntax the list shows, which is that of the script. Chosen there,
    // or here, the script is written in it, and what is recorded later too; a
    // script that cannot be stays, and the output says why.
    UltraScriptSyntax GetSyntax() const { return syntax; }
    void ChooseSyntax(UltraScriptSyntax wanted);

    // A script just recorded: in place of the one in the editor, after asking
    // when that has unsaved changes - or below it.
    void TakeRecorded(const std::string& recorded);
    std::string GetOutput() const { return output->GetText(); }

    // Asks for a script file and hands over its path and text. One that
    // cannot be read is reported here.
    static void ChooseScript(UltraCanvasWindowBase* parent, const std::function<void(const std::string& path, const std::string& script)>& onChosen);

private:
    void Open();
    void Save(bool askWhere);
    bool WriteTo(const std::string& path);
    void SetFile(const std::string& path);
    void ShowReference();
    // The list and the colours of the words for this syntax.
    void ShowSyntax(UltraScriptSyntax now);
    void ShowError(const std::string& message, int line);
    void ShowResult(const UltraScriptResult& result, std::string lines);

    std::shared_ptr<UltraCanvasTextArea> code;
    std::shared_ptr<UltraCanvasTextArea> output;
    std::shared_ptr<UltraCanvasDropdown> syntaxList;
    UltraScriptSyntax syntax = UltraScriptSyntax::Modern;
    std::string filePath;           // of the script open; empty for one never saved
    std::string savedText;          // as it is there
    std::shared_ptr<UltraCanvasWindow> referenceWindow;
    std::shared_ptr<bool> here = std::make_shared<bool>();      // gone with the window: a result may come later
};

// Script > Script Permissions: which application may control which, and a
// button to take it back.
class ArtCreatorScriptPermissionsWindow : public UltraCanvasWindow {
public:
    ArtCreatorScriptPermissionsWindow();

private:
    void Fill();
    std::shared_ptr<UltraCanvasContainer> list;
};

} // namespace UltraCanvas
