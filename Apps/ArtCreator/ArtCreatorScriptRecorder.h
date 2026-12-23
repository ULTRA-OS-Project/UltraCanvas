// Apps/ArtCreator/ArtCreatorScriptRecorder.h
// Script > Record Script: what is done to the drawing from there on, written
// as an UltraScript that does it again.
//
// It records what changed, not the mouse: after each undo step the page is
// compared with what it was, and the difference is said in statements - a
// rectangle drawn, a shape moved, a fill set. A command of the menus that
// works on the whole selection (align, combine, convert ...) is said as that
// command. Undo takes the last statement out again. What scripts have no word
// for is noted in a comment, never left out silently.
//
// Shapes that were selected when the recording began are `selected` in the
// script: run again, it works on what is selected then. Every other shape it
// did not draw itself is spoken of by its name (Docs/ArtCreator/Scripting.md).
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraScript/UltraScriptRecorder.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraCanvas {

class ArtCreatorWindow;
struct ArtDrawingPage;

class ArtCreatorScriptRecorder {
public:
    // Records the drawing the window shows, from now on.
    explicit ArtCreatorScriptRecorder(ArtCreatorWindow& window);

    // ----- told by the window -----
    void DocumentChanged();                         // the history of the page shown reported a change
    void PageShown();
    void BeginCommand(const std::string& id);       // a command of the menus, before and after it ran
    void EndCommand();
    void Missed(const std::string& label);          // something done that no script can do

    // Whether it is this drawing (a tab of the window) that is recorded.
    bool Records(const void* drawingTab) const { return drawingTab == drawing; }

    size_t StepCount() const { return steps.StepCount(); }
    std::string Script() const;
    std::function<void()> onChanged;                // another step, or one less

private:
    using Document = std::shared_ptr<const VectorStorage::VectorDocument>;
    struct Page {
        Document shown;                             // the page's own: held, so that no other page takes its place in `pages`
        int number = 0;                             // for the keys and as the undo track; not its place
        std::set<std::string> known;                // the Ids a script finds there without having made them
        std::map<std::string, std::string> layers;  // of the known layers: how a script says them
        Document now;       // as of the last step
        UltraScriptRecorder::Keys all;              // what Select All selected last, until it is used
        // The last step, while another one may go on with it.
        bool canContinue = false;
        std::string label;
        Document from;      // before it
        Document entry;     // the history's `before` for it
        std::set<std::string> objects;
    };

    bool Shown() const;                             // the drawing recorded is the one shown
    Page& See(const ArtDrawingPage& page);          // the page, looked at when it is new
    ArtDrawingPage& Current() const;
    std::string Scope(const Page& page) const { return std::to_string(page.number); }
    std::string PageNumber(const Page& page) const;
    UltraScriptRecorder::Keys Keys(const Page& page, const std::vector<std::string>& ids) const;
    std::string ActiveLayerKey(const Page& page) const;
    UltraScriptRecorder::Reach ReachOf(const std::string& key) const;

    void RecordEdit();
    void RecordCommand();
    bool RecordPageCommand();
    void SelectAllFirst(UltraScriptRecorder::Step& step, Page& page);
    void Add(UltraScriptRecorder::Step step, Page& page, bool replacesLast);
    void Changed() { if (onChanged) onChanged(); }

    ArtCreatorWindow& window;
    const void* drawing = nullptr;
    UltraScriptRecorder steps;
    std::map<const VectorStorage::VectorDocument*, Page> pages;
    // The pages in the order a script finds them: one deleted stays, as a
    // script cannot delete it.
    std::vector<Document> order;
    int depth = 0;                                  // of commands running one inside the other
    std::string command;
    int commandEdits = 0;                           // undo steps it made
    Document commandPage;
    std::vector<Document> commandOrder;
    std::string commandLayer;
    std::vector<std::string> commandSelection;
};

} // namespace UltraCanvas
