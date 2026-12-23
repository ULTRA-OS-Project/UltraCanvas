// Apps/ArtCreator/ArtCreatorScriptWindow.h
// Script > Script Editor: a script to type, open and save, what it writes
// with log() below it, and the reference of everything it can say in a
// window beside. The window stays open next to the drawing; what is in it is
// kept between starts.
// Version: 1.1.0 - TakeRecorded: a script recorded in the drawing
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraScript/UltraScriptValue.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

class ArtCreatorScriptWindow : public UltraCanvasWindow {
public:
    ArtCreatorScriptWindow();

    // Runs the script on the drawing, passing on each line it writes.
    std::function<UltraScriptResult(const std::string& script, const std::function<void(const std::string&)>& log)> onRun;

    void Run();
    // Keeps what is in the editor for the next time it opens.
    void SaveDraft() const;

    std::string GetScript() const { return code->GetText(); }
    void SetScript(const std::string& script);
    // A script just recorded: in place of the one in the editor, after asking
    // when that has unsaved changes - or below it.
    void TakeRecorded(const std::string& script);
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

    std::shared_ptr<UltraCanvasTextArea> code;
    std::shared_ptr<UltraCanvasTextArea> output;
    std::string filePath;           // of the script open; empty for one never saved
    std::string savedText;          // as it is there
    std::shared_ptr<UltraCanvasWindow> referenceWindow;
};

} // namespace UltraCanvas
