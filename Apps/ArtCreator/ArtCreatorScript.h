// Apps/ArtCreator/ArtCreatorScript.h
// UltraScript in ArtCreator: what a script finds - `app`, `document`, layers
// and shapes with their properties and commands - and the running of one on a
// window's drawing. Script > Script Editor and Script > Run Script use it
// through ArtCreatorWindow::RunScript.
//
// A script is one undo step. One that fails leaves nothing behind: the
// drawing, its pages, the selection and the unsaved-changes mark are as they
// were. It reaches the drawing shown and the commands of the menus that ask
// nothing; not files, not other programs, not the network
// (Docs/ArtCreator/Scripting.md).
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommandRegistry.h"
#include "UltraScript/UltraScriptExecutor.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

class ArtCreatorWindow;

class ArtCreatorScriptHost {
public:
    static UltraScriptResult Run(ArtCreatorWindow& window, const std::string& script,
                                 const std::function<void(const std::string&)>& log);

    // Everything a script can say, to read, and as the dictionary's XML.
    static std::string ReferenceText();
    static std::string DictionaryXml();

    // Why app.run() refuses a command of the menus; empty when it runs it.
    static std::string RefusalOf(const MenuCommand& command);

private:
    struct Session;
    struct AppObject;
    struct DocumentObject;
    struct LayerObject;
    struct ShapeObject;
    static void Describe(UltraScriptEnvironment& names, const std::shared_ptr<Session>& session);
};

} // namespace UltraCanvas
