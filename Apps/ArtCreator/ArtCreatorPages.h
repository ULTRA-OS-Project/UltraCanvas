// Apps/ArtCreator/ArtCreatorPages.h
// The page manager's pieces: a drawing's pages, each its own document with
// its own selection and undo history, and the thumbnail the page manager
// shows for one - the page drawn small on white, its number and name under
// it, the page being edited marked. ArtCreatorWindow keeps the list and the
// column the thumbnails stand in (BuildPageManager, RebuildPageManager).
//
// A page's name travels with its document (PageName / SetPageName, in the
// document's metadata), so a duplicated page keeps it and a page moved to
// another place keeps it too.
//
// Version: 1.2.0 - ArtPageStep: id, and script: the steps of one script are undone as one
// Version: 1.1.0 - ArtPageStep: a step of a drawing's undo list (a page's edit, or a page added,
//                  deleted, moved, renamed); a thumbnail is dragged to move its page (onDrag,
//                  onDrop, SetDropMark)
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasImage.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorEdit.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

// One page of a drawing: its document, and what belongs to editing it.
struct ArtDrawingPage {
    std::shared_ptr<VectorStorage::VectorDocument> document;
    std::shared_ptr<VectorEdit::VectorSelection>   selection;
    std::unique_ptr<VectorEdit::VectorHistory>     history;
    int activeLayerIndex = 0;
};

// One step of a drawing's undo list. A drawing of several pages keeps one
// list, in the order things were done: an edit on a page (its content, undone
// by that page's own history, the page shown first) or a change to the pages
// themselves - one added, deleted, moved or renamed. Undo and Redo walk it, so
// Ctrl+Z takes back a deleted page as it takes back a moved shape.
struct ArtPageStep {
    enum class Kind { Edit, Insert, Delete, Move, Rename };
    Kind kind = Kind::Edit;
    // The page it is about (Edit, Move, Rename); it lives as long as a step
    // can bring it back.
    ArtDrawingPage* page = nullptr;
    // Insert and Delete: the page while it is out of the list - an added
    // page undone, a deleted one not.
    std::unique_ptr<ArtDrawingPage> held;
    int index = 0;           // Insert, Delete: its place; Move: where it came from
    int to = 0;              // Move: where it went
    std::string before, after;   // Rename: the names
    std::string label;       // what Undo and Redo call it (not for Edit: the page's history says)
    int id = 0;              // no other step of the window has it; a later one has a greater one
    int script = 0;          // of one script: the same for all its steps, undone and redone as one
};

// The name a page was given ("" when none), kept in its document.
std::string PageName(const VectorStorage::VectorDocument& document);
void SetPageName(VectorStorage::VectorDocument& document, const std::string& name);
// What the page manager writes under a page: "3. Cover" with a name, else
// "Page 3".
std::string PageCaption(const VectorStorage::VectorDocument& document, int number);

// A page in the page manager: drawn small, numbered and named, the active
// page highlighted. A click picks it, a double click names it, a drag moves it.
class ArtPageThumbnail : public UltraCanvasUIElement {
public:
    ArtPageThumbnail(const std::string& id, float width);

    void SetPage(std::shared_ptr<const VectorStorage::VectorDocument> document, int number);
    void SetActive(bool active);
    // The caption's colour off the highlight: the theme's ink, so it reads
    // on a dark panel too.
    void SetCaptionColor(const Color& color);
    // The page changed: it is drawn again the next time it shows.
    void Invalidate();

    std::function<void()> onPick;
    std::function<void()> onRename;
    // Dragged (pressed and moved a few pixels): where the pointer is, in the
    // window, while it moves, and where it was let go. The thumbnail holds
    // the mouse until then.
    std::function<void(const Point2Di&)> onDrag;
    std::function<void(const Point2Di&)> onDrop;

    // Where a page dragged over the column would go, marked on this one: a
    // bar before it, after it, or none.
    enum class DropMark { Off, Before, After };
    void SetDropMark(DropMark mark);

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;

    // The thumbnail's height for a page of `pageWidth` x `pageHeight` in a
    // panel `width` wide: the picture fitted to the width (and to a square
    // at most), and the caption under it.
    static float HeightFor(float width, double pageWidth, double pageHeight);

private:
    void Layout();

    std::shared_ptr<const VectorStorage::VectorDocument> document;
    std::shared_ptr<UCPixmap> picture;
    int number = 1;
    bool active = false;
    DropMark dropMark = DropMark::Off;
    bool pressed = false, dragging = false;
    Point2Di pressAt;
    bool stale = true;
    float panelWidth = 0;
    Color caption = Color(40, 40, 44, 255);
};

} // namespace UltraCanvas
