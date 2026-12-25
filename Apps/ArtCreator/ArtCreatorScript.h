// Apps/ArtCreator/ArtCreatorScript.h
// UltraScript in ArtCreator: what a script finds - `app`, `document`, layers
// and shapes with their properties and commands - and the running of one on a
// window's drawing. Script > Script Editor and Script > Run Script use it
// through ArtCreatorWindow::RunScript.
//
// A script is one undo step. One that fails leaves nothing behind: the
// drawing, its pages, the selection and the unsaved-changes mark are as they
// were. It reaches the drawing shown, the commands of the menus that ask
// nothing, and other applications that have allowed it (application()); not
// files, not the network (Docs/ArtCreator/Scripting.md). A script of another
// application finds the same names here (ServeOthers).
// Version: 1.2.0 - other applications: application() in scripts, and scripts of others on the
//                  drawing of the window used last
// Version: 1.1.0 - gradients, shadow, feather, dashes, arrowheads and line shapes, a path's data,
//                  underline, alignment and spacing of a text; document.plainStyle; what the
//                  recorder (ArtCreatorScriptRecorder.h) shares: ArtScriptWords
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraCanvasCommandRegistry.h"
#include "UltraScript/UltraScriptApplications.h"
#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScript/UltraScriptWriter.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class ArtCreatorWindow;

// The words scripts use for what the drawing's data holds as numbers and
// parts: what a script reads and sets, and the recorder writes.
namespace ArtScriptWords {
    // By the index the data has: ArtLineGallery's dash patterns, width
    // profiles and brushes, VectorStorage::ArrowheadKind, ShadowKind, TextAnchor.
    const std::vector<std::string>& Dashes();
    const std::vector<std::string>& Profiles();
    const std::vector<std::string>& Brushes();
    const std::vector<std::string>& Arrowheads();
    const std::vector<std::string>& Shadows();
    const std::vector<std::string>& Alignments();

    // What an element is: "rectangle", "path", "group" ...
    std::string KindOf(const VectorStorage::VectorElement& element);

    // The words of a text with a line break where it begins a new line, and
    // the way back: each line a span of its own, as typed on the page.
    std::string TextOf(const VectorStorage::VectorText& text);
    void SetText(VectorStorage::VectorText& text, const std::string& words);

    // Changes the style of a text and of all its words; its lines move to the
    // spacing the new size needs.
    void Restyle(VectorStorage::VectorText& text, const std::function<void(VectorStorage::VectorTextStyle&)>& change);

    // Path data as document.path() reads it, every number exact.
    std::string DataOf(const VectorStorage::PathData& path);

    // How a new shape of a script looks with document.plainStyle: a black
    // line 1 point wide, no fill.
    VectorStorage::StrokeData PlainLine();
}

class ArtCreatorScriptHost {
public:
    // In any of UltraScript's syntaxes: which one, its lines tell.
    static UltraScriptResult Run(ArtCreatorWindow& window, const std::string& script,
                                 const std::function<void(const std::string&)>& log);

    // From now on scripts of other applications find `document` and what
    // `app` can do here too. Call once, at the start.
    static void ServeOthers();

    // Everything a script can say, to read, and as the dictionary's XML.
    static std::string ReferenceText(UltraScriptSyntax syntax = UltraScriptSyntax::Modern);
    static std::string DictionaryXml();

    // The same script in another syntax, for the editor.
    static UltraScriptWritten Translate(const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to);

    // Why app.run() refuses a command of the menus; empty when it runs it.
    static std::string RefusalOf(const MenuCommand& command);

private:
    struct Session;
    struct AppObject;
    struct DocumentObject;
    struct LayerObject;
    struct ShapeObject;
    static void Describe(UltraScriptEnvironment& names, const std::shared_ptr<Session>& session);
    // Makes the window ready for a script; else why it cannot have one now.
    static std::string RefusalNow(ArtCreatorWindow& window);
    struct Words;
};

} // namespace UltraCanvas
