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
// Version: 1.0.0
// Last Modified: 2026-12-16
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

// The name a page was given ("" when none), kept in its document.
std::string PageName(const VectorStorage::VectorDocument& document);
void SetPageName(VectorStorage::VectorDocument& document, const std::string& name);
// What the page manager writes under a page: "3. Cover" with a name, else
// "Page 3".
std::string PageCaption(const VectorStorage::VectorDocument& document, int number);

// A page in the page manager: drawn small, numbered and named, the active
// page highlighted. A click picks it, a double click names it.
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
    bool stale = true;
    float panelWidth = 0;
    Color caption = Color(40, 40, 44, 255);
};

} // namespace UltraCanvas
