// core/UltraCanvasAlbum.cpp
// Photo / video / music album widget with selectable layout designs, per-item
// crop / zoom / stretch fitting, action icons and visitor / edit / admin modes.
// Version: 1.20.0 - OnWheelTravel: a wheel event's measured travel scrolls the pictures
// Version: 1.19.0 - decodeInBackground (DrawDecodedPicture, OnPixels); a thumbnail made for a tile out of
//                  reach repaints nothing
// Version: 1.18.0 - wholeAtOnePerRow and columns without a rest at the right edge (LayoutUniformGrid);
//                  onSharperThumbnailNeeded
// Version: 1.17.0 - thumbnails on demand (onThumbnailNeeded, SetItemThumbnail, AskForThumbnailsNearby); a
//                  text badge and a heart on a tile
// Version: 1.16.0 - section headers, the current one pinned (LayoutSections, PinnedHeader); a finger-sized
//                  scroll handle with a label; hold and drag to select, with check marks; a dragged
//                  scrollbar holds the mouse; its position in 64 bits, for libraries of 100,000 photos
// Version: 1.15.0 - a two-finger pinch changes the items per row (HandlePinch); a second finger landing
//                  ends the first one's press without a click
// Version: 1.14.0 - a finger's drag scrolls the album (CanScrollByTouch / ScrollByTouch); a drag on its
//                  scrollbar, or on a tile in an edit mode, is not a scroll (ClaimsTouchDrag)
// Version: 1.12.0 - Make/Register descriptor: "album" in the element registry, bundled or as a runtime module
// Version: 1.11.0 - onItemPressed on a tile's press; ReleaseDrag forgets it for an owner carrying the tile; DragOut gone
// Version: 1.10.0 - AlbumConfig::FromTheme
// Version: 1.9.0
// Last Modified: 2026-12-27
// V1.8.0: A picture saved over shows its new content. The paths a paint drew
//   go to an UltraCanvasImageFileWatch, whose worker checks the files and
//   drops a changed one from the image cache; the album then relayouts and
//   repaints. Nothing touches the disk on the paint path for it.
// V1.7.0: Video tiles extract their own poster frame (AlbumConfig::
//   videoPosterFrames) — a Video item with no thumbnailPath gets one frame of
//   the clip decoded on a background worker and cached in memory, so the tile
//   shows a real cover instead of the play-triangle placeholder. Previously the
//   app had to pre-generate poster files next to the clips, which cannot work
//   when the media is read-only (a code-signed macOS .app bundle, an AppImage,
//   any read-only install) — the case that left every macOS video tile blank.
// V1.6.1: A hover preview no longer keeps playing next to the full video —
//   activating a tile (click, double-click, action icon or context-menu action)
//   stops the running preview before the app callback fires, and previews only
//   run while the album's window is the application's focused window, so a
//   player window opened over the still-hovered tile is never accompanied by
//   the inline preview.
// V1.6.0: Hover animation preview (AlbumConfig::animationHoverPreview) —
//   resting the cursor on a tile whose bitmap is an animated image (GIF,
//   animated WebP) plays the animation in place of its static first frame,
//   sharing the video preview's dwell delay / duration / loop knobs (backed
//   by UCImageAnimationController; the preview frame is drawn with the same
//   fitting as the thumbnail so nothing jumps when it starts or ends).
// V1.5.0: Hover video preview (AlbumConfig::videoHoverPreview) — resting the
//   cursor on a Video tile plays a short muted preview of the clip in place of
//   its static thumbnail, with configurable dwell delay, duration, loop, start
//   offset and mute (backed by the new UltraCanvasVideoHoverPreview engine).
// V1.4.0: The self-rendered scrollbar reacts to the mouse — drag the thumb or
//   click the track to scroll (DrawScrollbar and the event handler now share
//   ScrollbarGeometry so a click hits exactly what is drawn).
// V1.3.0: AlbumItem::linkIconPath paints an icon before the subtitle link text
//   (e.g. a YouTube badge), included in the link's clickable hit area.
// V1.2.0: Action-icon background shape is configurable (AlbumActionIconBackground
//   — round / square / rounded-square) with a configurable backing colour
//   (AlbumConfig::actionIconBgColor).
// V1.1.0: Action icons can anchor to any corner of the image or the caption
//   text-block (AlbumConfig::actionAnchor); image corners are now configurable
//   independently of the tile frame (AlbumConfig::imageCornerRadius — square or
//   rounded); the subtitle row can be a clickable link (AlbumItem::link +
//   onLinkClicked, painted in linkColor and underlined).
// V1.0.3: Per-item action gating by media type (AlbumAction::mediaTypes), so an
//   action can be offered for photos only; AlbumItem gained a description field
//   for richer detail / full-size views.
// V1.0.2: Caption title/subtitle block is now vertically centred inside the
//   caption strip; action icons show a hover tooltip (their label); added
//   SetAllItemsFocus() so a single control can set the crop focus point.
// V1.0.1: EnsureLayout() now reflows the tile layout when the content area
//   changes size, so the grid responds to window resize / flex-driven growth.
// Author: UltraCanvas Framework

#include "UltraCanvasAlbum.h"
#include "UltraCanvasElementPlugins.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasVideoHoverPreview.h"
#include "UltraCanvasVideoThumbnail.h"
#include "UltraCanvasImageAnimation.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace UltraCanvas {

    namespace {
        constexpr int kDragThreshold = 6;       // px before a press becomes a drag
        constexpr int kWheelStep     = 64;      // px per wheel notch
        constexpr int kHandleWidth   = 28;      // the fast-scroll handle, px
        constexpr int kHandleHeight  = 52;

        int clampi(int v, int lo, int hi) {
            return v < lo ? lo : (v > hi ? hi : v);
        }
    }

    UltraCanvasAlbum::UltraCanvasAlbum(const std::string& identifier,
                                       float x, float y, float w, float h)
            : UltraCanvasContainer(identifier, x, y, w, h) {
        SetMouseCursor(UCMouseCursor::Default);
        SetBackgroundColor(config.backgroundColor);
        // The album paints its own tiles; hide the container's child scrollbars.
        ContainerStyle cs = GetContainerStyle();
        cs.autoShowScrollbars = false;
        cs.forceShowVerticalScrollbar = false;
        cs.forceShowHorizontalScrollbar = false;
        SetContainerStyle(cs);
        BindScrollAnimators();
        ApplyThemeIfFollowing();
    }

    UltraCanvasAlbum::~UltraCanvasAlbum() {
        // The album-owned preview timers capture `this`; cancel them before
        // the members go away. (The preview engines cancel their own timers
        // in their destructors.)
        CancelAnimationPreviewTimers();
        CancelFastScrollTimer();
        StopDragSelection();
        // A poster repaint already queued on the UI thread must not run against
        // a destroyed album, and the worker touches our members, so it is joined
        // before anything goes away.
        posterAlive->store(false);
        StopPosterWorker();
    }

    // ===== CONFIGURATION =====
    void UltraCanvasAlbum::SetConfig(const AlbumConfig& cfg) {
        StyleSetByHand();
        config = cfg;
        SetBackgroundColor(config.backgroundColor);
        if (!config.videoHoverPreview) StopVideoHoverPreview();
        if (!config.animationHoverPreview) StopAnimationHoverPreview();
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetLayout(AlbumLayout layout) {
        if (config.layout == layout) return;
        config.layout = layout;
        CancelScrollAnimations();   // the relaid-out album starts at the top
        scrollOffsetX = scrollOffsetY = 0;
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetMode(AlbumMode mode) {
        if (config.mode == mode) return;
        config.mode = mode;
        if (mode == AlbumMode::Display) ClearSelection();
        dragging = dragArmed = false;
        dragItem = -1;
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetImageDisplay(AlbumImageDisplay d) {
        config.imageDisplay = d;
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetActionDisplay(AlbumActionDisplay d) {
        config.actionDisplay = d;
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetAllItemsFocus(const Point2Df& focus) {
        config.defaultFocus = focus;
        for (auto& it : items) it.focusPoint = focus;
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetItemsPerRow(int count) {
        config.sizingMode = AlbumSizingMode::ItemsPerRow;
        config.itemsPerRow = std::max(1, count);
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetTargetImageSize(int width, int height) {
        config.sizingMode = AlbumSizingMode::ImageSize;
        config.targetImageWidth  = std::max(16, width);
        config.targetImageHeight = std::max(16, height);
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    // ===== ITEM MANAGEMENT =====
    void UltraCanvasAlbum::AddItem(const AlbumItem& item) {
        items.push_back(item);
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetItems(const std::vector<AlbumItem>& newItems) {
        StopDragSelection();
        items = newItems;
        ClearSelection();
        StopHoverPreview();
        DropVideoPosters();
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::ClearItems() {
        StopDragSelection();
        items.clear();
        selection.clear();
        hoveredItem = -1;
        StopHoverPreview();
        DropVideoPosters();
        CancelScrollAnimations();
        scrollOffsetX = scrollOffsetY = 0;
        InvalidateAlbumLayout();
        RequestRedraw();
    }

    void UltraCanvasAlbum::SetItemThumbnail(size_t index, const std::string& path, int side) {
        if (index >= items.size()) return;
        // The same name again: the file could not be read, and was made anew.
        if (decoder && items[index].thumbnailPath == path) decoder->Forget(path);
        items[index].thumbnailPath = path;
        items[index].thumbnailSide = side;
        // One made ahead for a tile far out of view: nothing to paint yet.
        if (layoutValid && index < tiles.size() && tiles[index].itemIndex == index) {
            const bool across = config.layout == AlbumLayout::Filmstrip;
            const Rect2Di& tile = tiles[index].rect;
            const int view = static_cast<int>(across ? GetWidth() : GetHeight());
            const int start = across ? tile.x - scrollOffsetX : tile.y - scrollOffsetY;
            if (start > 2 * view || start + (across ? tile.width : tile.height) < -view) return;
        }
        RequestRedraw();
    }

    AlbumItem* UltraCanvasAlbum::GetItem(size_t index) {
        return index < items.size() ? &items[index] : nullptr;
    }

    bool UltraCanvasAlbum::RemoveItem(size_t index) {
        if (index >= items.size()) return false;
        StopDragSelection();
        items.erase(items.begin() + index);
        // Selection indices shift; rebuild conservatively.
        selection.erase(std::remove(selection.begin(), selection.end(), index),
                        selection.end());
        for (auto& s : selection) if (s > index) --s;
        hoveredItem = -1;
        StopHoverPreview();
        InvalidateAlbumLayout();
        if (onItemRemoved) onItemRemoved(index);
        RequestRedraw();
        return true;
    }

    bool UltraCanvasAlbum::MoveItem(size_t from, size_t to) {
        if (from >= items.size() || to >= items.size() || from == to) return false;
        StopDragSelection();
        AlbumItem moved = items[from];
        items.erase(items.begin() + from);
        items.insert(items.begin() + to, moved);
        selection.clear();
        StopHoverPreview();
        InvalidateAlbumLayout();
        if (onItemsReordered) onItemsReordered(from, to);
        RequestRedraw();
        return true;
    }

    void UltraCanvasAlbum::SetItemSections(const std::function<AlbumSection(const AlbumItem&)>& sectionOf) {
        if (!sectionOf) return;
        EnsureLayout();
        const int top = TopItem();
        const TileLayout* was = TileOfItem(top);
        const int topOnScreen = was ? was->rect.y - scrollOffsetY : 0;
        const bool atStart = scrollOffsetY == 0;
        for (auto& item : items) {
            AlbumSection section = sectionOf(item);
            item.section = std::move(section.title);
            item.sectionDetail = std::move(section.detail);
        }
        CancelScrollAnimations();
        InvalidateAlbumLayout();
        EnsureLayout();
        if (!atStart && !IsHorizontal()) {
            if (const TileLayout* now = TileOfItem(top)) {
                scrollOffsetY = now->rect.y - topOnScreen;
                ClampScroll();
            }
        }
        RequestRedraw();
    }

    // ===== ACTIONS =====
    void UltraCanvasAlbum::AddAction(const AlbumAction& action) {
        actions.push_back(action);
        RequestRedraw();
    }

    void UltraCanvasAlbum::ClearActions() {
        actions.clear();
        RequestRedraw();
    }

    // ===== SELECTION =====
    void UltraCanvasAlbum::ClearSelection() {
        if (selection.empty()) return;
        selection.clear();
        if (onSelectionChanged) onSelectionChanged(selection);
        RequestRedraw();
    }

    bool UltraCanvasAlbum::IsSelected(size_t index) const {
        return std::find(selection.begin(), selection.end(), index) != selection.end();
    }

    void UltraCanvasAlbum::ToggleSelection(size_t itemIndex) {
        auto it = std::find(selection.begin(), selection.end(), itemIndex);
        if (it != selection.end()) selection.erase(it);
        else selection.push_back(itemIndex);
        if (onSelectionChanged) onSelectionChanged(selection);
        RequestRedraw();
    }

    void UltraCanvasAlbum::SelectAll() {
        if (selection.size() == items.size()) return;
        StopDragSelection();
        selection.resize(items.size());
        for (size_t i = 0; i < selection.size(); ++i) selection[i] = i;
        if (onSelectionChanged) onSelectionChanged(selection);
        RequestRedraw();
    }

    void UltraCanvasAlbum::BeginSelecting() {
        if (selecting) return;
        selecting = true;
        dragging = dragArmed = false;
        dragItem = -1;
        StopHoverPreview();
        RequestRedraw();
        if (onSelectingChanged) onSelectingChanged(true);
    }

    void UltraCanvasAlbum::EndSelecting() {
        if (!selecting) return;
        StopDragSelection();
        selecting = false;
        ClearSelection();
        RequestRedraw();
        if (onSelectingChanged) onSelectingChanged(false);
    }

    // ===== HOLD, THEN DRAG =====
    void UltraCanvasAlbum::StartDragSelection(int item, const Point2Di& localPoint) {
        BeginSelecting();
        StopDragSelection();
        dragSelecting = true;
        // Begun on a selected tile, the drag takes tiles out.
        dragSelectAdds = !IsSelected(static_cast<size_t>(item));
        dragSelectBase = selection;
        dragSelectFrom = item;
        dragSelectTo = -1;
        dragSelectPoint = localPoint;
        ExtendDragSelection(item);
        if (!dragSelecting) return;   // the app ended it from onSelectionChanged
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            dragSelectTimerId = app->StartTimer(16, true, [this](TimerId) { DragSelectionTick(); });
        }
    }

    void UltraCanvasAlbum::ExtendDragSelection(int toItem) {
        if (!dragSelecting || toItem < 0 || toItem == dragSelectTo) return;
        dragSelectTo = toItem;
        // Measured from what was selected when the drag began, so that going
        // back leaves the tiles as they were.
        const size_t first = static_cast<size_t>(std::min(dragSelectFrom, toItem));
        const size_t last  = static_cast<size_t>(std::max(dragSelectFrom, toItem));
        std::vector<size_t> now;
        for (size_t i : dragSelectBase) {
            if (dragSelectAdds || i < first || i > last) now.push_back(i);
        }
        if (dragSelectAdds) {
            std::vector<bool> had(items.size(), false);
            for (size_t i : dragSelectBase) if (i < had.size()) had[i] = true;
            for (size_t i = first; i <= last && i < had.size(); ++i) if (!had[i]) now.push_back(i);
        }
        if (now == selection) return;
        selection = std::move(now);
        RequestRedraw();
        if (onSelectionChanged) onSelectionChanged(selection);
    }

    void UltraCanvasAlbum::DragSelectionTick() {
        auto* app = UltraCanvasApplication::GetInstance();
        // The finger may have lifted outside the album, which hears nothing.
        if (!app || !app->IsTouchHeld()) {
            StopDragSelection();
            return;
        }
        // Near an edge the album scrolls on under the finger, faster the
        // nearer it is.
        constexpr int kEdge = 56;
        constexpr int kFastest = 14;   // px per tick
        const auto b = GetLocalBounds();
        const bool across = IsHorizontal();
        const int from = static_cast<int>(across ? b.x : b.y);
        const int to = from + static_cast<int>(across ? b.width : b.height);
        const int at = across ? dragSelectPoint.x : dragSelectPoint.y;
        int step = 0;
        if (at < from + kEdge)    step = -std::min(kEdge, from + kEdge - at);
        else if (at > to - kEdge) step = std::min(kEdge, at - (to - kEdge));
        if (step == 0) return;
        const int move = step * kFastest / kEdge;
        if (!ScrollByTouch(across ? -move : 0, across ? 0 : -move)) return;
        ExtendDragSelection(NearestItemTo(ToContentPoint(dragSelectPoint)));
    }

    void UltraCanvasAlbum::StopDragSelection() {
        dragSelecting = false;
        dragSelectBase.clear();
        if (dragSelectTimerId == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(dragSelectTimerId);
        dragSelectTimerId = InvalidTimerId;
    }

    bool UltraCanvasAlbum::ActionVisibleInMode(const AlbumAction& a) const {
        switch (config.mode) {
            case AlbumMode::Display:  return a.inDisplay;
            case AlbumMode::UserEdit: return a.inUserEdit;
            case AlbumMode::Admin:    return a.inAdmin;
        }
        return false;
    }

    std::vector<int> UltraCanvasAlbum::VisibleActionIndices(size_t itemIndex) const {
        std::vector<int> out;
        const AlbumMediaType type = (itemIndex < items.size())
                ? items[itemIndex].mediaType : AlbumMediaType::Photo;
        for (int i = 0; i < static_cast<int>(actions.size()); ++i) {
            const AlbumAction& a = actions[i];
            if (!ActionVisibleInMode(a)) continue;
            if (!a.mediaTypes.empty() &&
                std::find(a.mediaTypes.begin(), a.mediaTypes.end(), type) == a.mediaTypes.end()) {
                continue;  // action filtered out for this item's media type
            }
            out.push_back(i);
        }
        return out;
    }

    // ===== LAYOUT BOOKKEEPING =====
    void UltraCanvasAlbum::InvalidateAlbumLayout() { layoutValid = false; }

    void UltraCanvasAlbum::EnsureLayout() {
        // Reflow when the content area changed size (e.g. the window resized or
        // the album was grown by a flex parent) — the album has no child
        // elements, so nothing else invalidates the tile layout on resize.
        Rect2Di area = ContentBounds();
        if (area.width != lastAreaW || area.height != lastAreaH) {
            lastAreaW = area.width;
            lastAreaH = area.height;
            layoutValid = false;
        }
        if (!layoutValid) RecomputeLayout();
    }

    Rect2Di UltraCanvasAlbum::ContentBounds() const {
        auto b = GetLocalBounds();
        int p = config.outerPadding;
        return Rect2Di(static_cast<int>(b.x) + p, static_cast<int>(b.y) + p,
                       std::max(0, static_cast<int>(b.width)  - 2 * p),
                       std::max(0, static_cast<int>(b.height) - 2 * p));
    }

    int UltraCanvasAlbum::ResolveColumnCount(int availWidth) const {
        if (config.sizingMode == AlbumSizingMode::ItemsPerRow) {
            return std::max(1, config.itemsPerRow);
        }
        int unit = config.targetImageWidth + config.gap;
        if (unit <= 0) return 1;
        int cols = (availWidth + config.gap) / unit;
        return std::max(1, cols);
    }

    double UltraCanvasAlbum::ItemAspect(const AlbumItem& item) const {
        if (item.aspectRatio > 0.0) return item.aspectRatio;
        auto img = UCImage::Get(ThumbPathFor(item));
        if (img && img->GetHeight() > 0 && img->GetWidth() > 0) {
            return static_cast<double>(img->GetWidth()) / img->GetHeight();
        }
        // A Video tile covered by an extracted poster frame is shaped by that
        // frame (lookup only — the layout pass never starts a decode; the
        // visible tiles queue their own, and a landed poster reflows us).
        int pw = 0, ph = 0;
        if (PeekVideoPosterSize(item, pw, ph)) {
            return static_cast<double>(pw) / ph;
        }
        // Sensible defaults per media type when nothing decodes.
        if (item.mediaType == AlbumMediaType::Music) return 1.0;   // square cover
        if (config.targetImageHeight > 0) {
            return static_cast<double>(config.targetImageWidth) / config.targetImageHeight;
        }
        return 4.0 / 3.0;
    }

    std::string UltraCanvasAlbum::ThumbPathFor(const AlbumItem& item) const {
        if (!item.thumbnailPath.empty()) return item.thumbnailPath;
        if (onThumbnailNeeded) return std::string();   // being made: not the full-size file
        if (item.mediaType == AlbumMediaType::Photo) return item.mediaPath;
        // Video: a poster frame is extracted from the clip itself (see
        // AcquireVideoPoster). Music: cover art must be supplied.
        return std::string();  // no still image -> poster frame / placeholder
    }

    // ===== VIDEO POSTER FRAMES =====
    // A Video tile with no usable still cover shows a frame of its own clip.
    // Both entry points are only reached once ThumbPathFor's image failed to
    // decode, so an explicit thumbnailPath still wins whenever it works — and a
    // cover that is missing or unreadable falls through to extraction rather
    // than to the placeholder. The decode is far too slow for the UI thread (a
    // cold file can take seconds), so the draw path only queues the request and
    // paints the placeholder until the worker reports back.

    bool UltraCanvasAlbum::PeekVideoPosterSize(const AlbumItem& item,
                                               int& outWidth, int& outHeight) const {
        outWidth = outHeight = 0;
        if (!config.videoPosterFrames || onThumbnailNeeded) return false;
        if (item.mediaType != AlbumMediaType::Video) return false;
        if (item.mediaPath.empty()) return false;

        std::lock_guard<std::mutex> lk(posterMutex);
        auto it = posterSlots.find(item.mediaPath);
        if (it == posterSlots.end() || it->second.state != PosterState::Ready) return false;
        outWidth  = it->second.width;
        outHeight = it->second.height;
        return outWidth > 0 && outHeight > 0;
    }

    std::shared_ptr<UCPixmap> UltraCanvasAlbum::AcquireVideoPoster(const AlbumItem& item,
                                                                   int& outWidth,
                                                                   int& outHeight) const {
        outWidth = outHeight = 0;
        if (!config.videoPosterFrames) return nullptr;
        if (item.mediaType != AlbumMediaType::Video) return nullptr;
        if (item.mediaPath.empty()) return nullptr;   // no clip to extract from

        // Snapshot the config here, on the UI thread: the worker must never read
        // `config`, which SetConfig can replace under it.
        PosterRequest req;
        req.path    = item.mediaPath;
        req.maxSize = std::max(16, config.videoPosterMaxSize);
        req.timeSec = config.videoPosterTimeSec;

        std::lock_guard<std::mutex> lk(posterMutex);
        auto it = posterSlots.find(req.path);
        if (it != posterSlots.end()) {
            // Pending (queued / being decoded) or Failed (undecodable clip, or no
            // video backend at all): the caller draws the placeholder. A Failed
            // slot is never retried, so a broken file cannot spin the worker.
            if (it->second.state != PosterState::Ready) return nullptr;
            outWidth  = it->second.width;
            outHeight = it->second.height;
            return it->second.pixmap;
        }

        posterSlots[req.path].state = PosterState::Pending;
        posterQueue.push_back(std::move(req));
        StartPosterWorkerLocked();
        posterCond.notify_one();
        return nullptr;
    }

    void UltraCanvasAlbum::StartPosterWorkerLocked() const {
        // One worker, started on the first tile that actually needs a poster —
        // an album of photos never creates a thread.
        if (posterShutdown || posterWorker.joinable()) return;
        posterWorker = std::thread([this]() { PosterWorkerMain(); });
    }

    void UltraCanvasAlbum::StopPosterWorker() {
        {
            std::lock_guard<std::mutex> lk(posterMutex);
            posterShutdown = true;
        }
        posterCond.notify_all();
        if (posterWorker.joinable()) posterWorker.join();
    }

    void UltraCanvasAlbum::PosterWorkerMain() const {
        for (;;) {
            PosterRequest req;
            {
                std::unique_lock<std::mutex> lk(posterMutex);
                posterCond.wait(lk, [this]() {
                    return posterShutdown || !posterQueue.empty();
                });
                if (posterShutdown) return;
                req = std::move(posterQueue.front());
                posterQueue.pop_front();
            }

            // The expensive part, outside the lock. Returns null with the null
            // video backend (ULTRACANVAS_ENABLE_VIDEO=OFF) or an undecodable
            // source — recorded as Failed so it is asked for only once.
            VideoThumbnailRequest vreq;
            vreq.maxWidth    = req.maxSize;
            vreq.maxHeight   = req.maxSize;
            vreq.timeSeconds = req.timeSec;
            std::shared_ptr<UCPixmap> pm = CaptureVideoThumbnailPixmap(req.path, vreq);
            const bool ready = pm && pm->IsValid() &&
                               pm->GetWidth() > 0 && pm->GetHeight() > 0;

            {
                std::lock_guard<std::mutex> lk(posterMutex);
                if (posterShutdown) return;
                PosterSlot& slot = posterSlots[req.path];
                slot.state = ready ? PosterState::Ready : PosterState::Failed;
                if (ready) {
                    slot.pixmap = pm;
                    slot.width  = pm->GetWidth();
                    slot.height = pm->GetHeight();
                }
            }
            if (ready) PostPosterRedraw();
        }
    }

    void UltraCanvasAlbum::DropVideoPosters() {
        // Called when the item list is replaced wholesale, so cached frames for
        // clips that are gone do not hold memory for the album's lifetime. A
        // decode already in flight simply re-adds its own entry — harmless, and
        // cheaper than making the worker interruptible.
        std::lock_guard<std::mutex> lk(posterMutex);
        posterQueue.clear();
        posterSlots.clear();
    }

    void UltraCanvasAlbum::PostPosterRedraw() const {
        // Coalesced: one queued UI task picks up however many posters landed
        // before it ran.
        if (posterRedrawPosted.exchange(true)) return;
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) {
            posterRedrawPosted.store(false);
            return;
        }
        auto alive = posterAlive;
        auto* self = const_cast<UltraCanvasAlbum*>(this);
        app->PostToUIThread([self, alive]() {
            if (!alive->load()) return;   // album destroyed meanwhile
            self->posterRedrawPosted.store(false);
            // A poster gives the tile a real aspect ratio, so the aspect-driven
            // layouts (Justified / Masonry) must reflow around it.
            self->InvalidateAlbumLayout();
            self->RequestRedraw();
        });
    }

    void UltraCanvasAlbum::RecomputeLayout() {
        tiles.clear();
        sections.clear();
        contentWidth = contentHeight = 0;
        layoutValid = true;

        Rect2Di area = ContentBounds();
        if (area.width <= 0 || area.height <= 0 || items.empty()) return;

        switch (config.layout) {
            case AlbumLayout::UniformGrid:
            case AlbumLayout::Cards:
            case AlbumLayout::Justified:
            case AlbumLayout::Masonry:     LayoutSections(area);  break;
            case AlbumLayout::Mosaic:      LayoutMosaic(area);    break;
            case AlbumLayout::Filmstrip:   LayoutFilmstrip(area); break;
        }
        ClampScroll();
    }

    namespace {
        // Height of the caption-below strip for a given config (0 if not Below).
        // Generous enough that the title + subtitle block can sit vertically
        // centred inside the strip (DrawCaption centres it, so the strip must be
        // at least as tall as the real line heights plus top/bottom padding).
        constexpr int kCaptionVPad   = 6;   // padding above and below the block
        constexpr int kCaptionLineGap = 3;  // gap between the title and subtitle
        int CaptionBelowHeight(const AlbumConfig& c) {
            if (c.captionPlacement != AlbumCaptionPlacement::BelowImage) return 0;
            int h = 2 * kCaptionVPad;
            h += static_cast<int>(std::lround(c.titleFontSize * 1.3));
            h += kCaptionLineGap;
            h += static_cast<int>(std::lround(c.subtitleFontSize * 1.3));
            return h;
        }
    }

    void UltraCanvasAlbum::LayoutSections(const Rect2Di& area) {
        const bool grouped = std::any_of(items.begin(), items.end(),
                [](const AlbumItem& item) { return !item.section.empty(); });
        const auto b = GetLocalBounds();
        int y = area.y;
        for (size_t first = 0; first < items.size();) {
            size_t last = items.size();
            if (grouped) {
                last = first + 1;
                while (last < items.size() && items[last].section == items[first].section) ++last;
                if (first > 0) y += config.sectionSpacing;
                SectionLayout section;
                // The whole width, so that a pinned one covers the tiles.
                section.header = Rect2Di(static_cast<int>(b.x), y, static_cast<int>(b.width),
                                         items[first].section.empty() ? 0 : config.sectionHeaderHeight);
                section.firstItem = first;
                sections.push_back(section);
                y += section.header.height;
            }
            const Rect2Di below(area.x, y, area.width, area.height);
            switch (config.layout) {
                case AlbumLayout::Justified: y = LayoutJustified(below, first, last); break;
                case AlbumLayout::Masonry:   y = LayoutMasonry(below, first, last);   break;
                default:
                    y = LayoutUniformGrid(below, config.layout == AlbumLayout::Cards, first, last);
                    break;
            }
            first = last;
        }
        contentHeight = (y - area.y) + 2 * config.outerPadding;
    }

    int UltraCanvasAlbum::LayoutUniformGrid(const Rect2Di& area, bool cards, size_t first, size_t last) {
        int cols = ResolveColumnCount(area.width);
        int gap = config.gap;
        int capH = CaptionBelowHeight(config);

        int cellW = (area.width - (cols - 1) * gap) / std::max(1, cols);
        if (cellW < 1) cellW = 1;

        // Image area aspect: fixed-aspect cells. Default to the target image
        // ratio (ImageSize mode) or a 4:3-ish cell.
        double aspect = (config.targetImageHeight > 0)
                ? static_cast<double>(config.targetImageWidth) / config.targetImageHeight
                : 4.0 / 3.0;
        if (cards) aspect = 1.0;  // cards read best as squares
        int imgH = static_cast<int>(cellW / std::max(0.1, aspect));
        int cellH = imgH + capH;

        int x0 = area.x, y0 = area.y;
        if (cols == 1 && config.wholeAtOnePerRow && !cards) {
            int y = y0;
            for (size_t i = first; i < last; ++i) {
                const int wholeH = std::clamp(static_cast<int>(std::lround(cellW / std::max(0.05, ItemAspect(items[i])))),
                                              1, std::max(1, ContentBounds().height));
                TileLayout t;
                t.rect = Rect2Di(x0, y, cellW, wholeH + capH);
                t.imageRect = Rect2Di(x0, y, cellW, wholeH);
                t.itemIndex = i;
                tiles.push_back(t);
                y += wholeH + capH + gap;
            }
            return last > first ? y - gap : y;
        }
        // Where a column begins, the division's rest spread over them all:
        // rounded down each, seven columns left a strip of up to six pixels
        // at the right edge.
        const auto columnStart = [&](int col) {
            return static_cast<int>(static_cast<int64_t>(col) * (area.width + gap) / cols);
        };
        for (size_t i = first; i < last; ++i) {
            int col = static_cast<int>(i - first) % cols;
            int row = static_cast<int>(i - first) / cols;
            int x = x0 + columnStart(col);
            int w = std::max(1, columnStart(col + 1) - gap - columnStart(col));
            int y = y0 + row * (cellH + gap);
            TileLayout t;
            t.rect = Rect2Di(x, y, w, cellH);
            t.imageRect = Rect2Di(x, y, w, imgH);
            t.itemIndex = i;
            tiles.push_back(t);
        }
        int rows = (static_cast<int>(last - first) + cols - 1) / cols;
        return y0 + rows * cellH + (rows - 1) * gap;
    }

    int UltraCanvasAlbum::LayoutJustified(const Rect2Di& area, size_t first, size_t last) {
        int gap = config.gap;
        int capH = CaptionBelowHeight(config);
        int targetH = std::max(60, config.targetRowHeight);
        int y = area.y;
        size_t i = first;

        while (i < last) {
            // Greedily collect items until the natural row width exceeds area.width.
            std::vector<size_t> row;
            double sumAspect = 0.0;
            size_t j = i;
            while (j < last) {
                double a = std::max(0.2, ItemAspect(items[j]));
                double naturalW = sumAspect * targetH + a * targetH
                                  + static_cast<double>(row.size()) * gap;
                row.push_back(j);
                sumAspect += a;
                ++j;
                if (naturalW >= area.width) break;
            }

            bool lastRow = (j >= last);
            int rowGaps = (static_cast<int>(row.size()) - 1) * gap;
            int rowH;
            if (lastRow && (sumAspect * targetH + rowGaps) < area.width) {
                // Don't stretch a short final row to full width.
                rowH = targetH;
            } else {
                double scale = (area.width - rowGaps) / (sumAspect * targetH);
                rowH = static_cast<int>(targetH * std::max(0.1, scale));
            }

            int x = area.x;
            for (size_t k = 0; k < row.size(); ++k) {
                double a = std::max(0.2, ItemAspect(items[row[k]]));
                int w = static_cast<int>(a * rowH);
                if (k == row.size() - 1 && !lastRow) {
                    w = area.x + area.width - x;  // flush the row's right edge
                }
                TileLayout t;
                t.rect = Rect2Di(x, y, w, rowH + capH);
                t.imageRect = Rect2Di(x, y, w, rowH);
                t.itemIndex = row[k];
                tiles.push_back(t);
                x += w + gap;
            }
            y += rowH + capH + gap;
            i = j;
        }
        return y - gap;
    }

    int UltraCanvasAlbum::LayoutMasonry(const Rect2Di& area, size_t first, size_t last) {
        int cols = ResolveColumnCount(area.width);
        int gap = config.gap;
        int capH = CaptionBelowHeight(config);
        int colW = (area.width - (cols - 1) * gap) / std::max(1, cols);
        if (colW < 1) colW = 1;

        std::vector<int> colHeights(cols, 0);  // running height per column

        for (size_t i = first; i < last; ++i) {
            // Pick the shortest column.
            int c = 0;
            for (int k = 1; k < cols; ++k) if (colHeights[k] < colHeights[c]) c = k;

            double a = std::max(0.2, ItemAspect(items[i]));
            int imgH = static_cast<int>(colW / a);
            int x = area.x + c * (colW + gap);
            int y = area.y + colHeights[c];

            TileLayout t;
            t.rect = Rect2Di(x, y, colW, imgH + capH);
            t.imageRect = Rect2Di(x, y, colW, imgH);
            t.itemIndex = i;
            tiles.push_back(t);

            colHeights[c] += imgH + capH + gap;
        }
        int tallest = 0;
        for (int h : colHeights) tallest = std::max(tallest, h);
        return area.y + tallest - gap;
    }

    void UltraCanvasAlbum::LayoutMosaic(const Rect2Di& area) {
        int cols = std::max(2, ResolveColumnCount(area.width));
        int gap = config.gap;
        int capH = CaptionBelowHeight(config);
        int cellW = (area.width - (cols - 1) * gap) / cols;
        if (cellW < 1) cellW = 1;
        int cellH = static_cast<int>(cellW / std::max(0.1,
                (config.targetImageHeight > 0
                    ? static_cast<double>(config.targetImageWidth) / config.targetImageHeight
                    : 1.0)));

        // Find the featured item (first flagged, else item 0).
        size_t featured = 0;
        for (size_t i = 0; i < items.size(); ++i) if (items[i].featured) { featured = i; break; }

        // Occupancy grid grown on demand.
        std::vector<std::vector<bool>> occ;
        auto ensureRows = [&](int rows) {
            while (static_cast<int>(occ.size()) < rows) occ.emplace_back(cols, false);
        };
        auto place = [&](int r, int c, int span) {
            ensureRows(r + span);
            for (int dr = 0; dr < span; ++dr)
                for (int dc = 0; dc < span; ++dc) occ[r + dr][c + dc] = true;
        };
        auto freeAt = [&](int r, int c, int span) {
            ensureRows(r + span);
            if (c + span > cols) return false;
            for (int dr = 0; dr < span; ++dr)
                for (int dc = 0; dc < span; ++dc) if (occ[r + dr][c + dc]) return false;
            return true;
        };

        // Featured spans 2x2 at the first free 2x2 slot (top-left in practice).
        int fr = 0, fc = 0;
        bool placedFeatured = false;
        for (int r = 0; r < 64 && !placedFeatured; ++r) {
            for (int c = 0; c + 2 <= cols; ++c) {
                if (freeAt(r, c, 2)) { fr = r; fc = c; placedFeatured = true; break; }
            }
        }
        place(fr, fc, 2);
        auto cellRect = [&](int r, int c, int span) {
            int x = area.x + c * (cellW + gap);
            int y = area.y + r * (cellH + gap);
            int w = span * cellW + (span - 1) * gap;
            int h = span * cellH + (span - 1) * gap;
            return Rect2Di(x, y, w, h);
        };
        {
            Rect2Di r = cellRect(fr, fc, 2);
            TileLayout t;
            t.rect = Rect2Di(r.x, r.y, r.width, r.height + capH);
            t.imageRect = r;
            t.itemIndex = featured;
            tiles.push_back(t);
        }

        // Lay the rest into 1x1 cells, scanning row-major and skipping occupied.
        int scanR = 0, scanC = 0;
        auto nextFree = [&]() {
            for (int r = scanR; r < 256; ++r) {
                for (int c = (r == scanR ? scanC : 0); c < cols; ++c) {
                    ensureRows(r + 1);
                    if (!occ[r][c]) { scanR = r; scanC = c; return; }
                }
            }
        };
        for (size_t i = 0; i < items.size(); ++i) {
            if (i == featured) continue;
            nextFree();
            place(scanR, scanC, 1);
            Rect2Di r = cellRect(scanR, scanC, 1);
            TileLayout t;
            t.rect = Rect2Di(r.x, r.y, r.width, r.height + capH);
            t.imageRect = r;
            t.itemIndex = i;
            tiles.push_back(t);
            scanC += 1;
        }

        int rowsUsed = static_cast<int>(occ.size());
        contentHeight = rowsUsed * (cellH + gap) + capH + 2 * config.outerPadding - gap;
    }

    void UltraCanvasAlbum::LayoutFilmstrip(const Rect2Di& area) {
        int gap = config.gap;
        int capH = CaptionBelowHeight(config);
        int stripH = std::min(area.height, std::max(80, config.targetRowHeight) + capH);
        int imgH = stripH - capH;

        int x = area.x;
        int y = area.y;
        for (size_t i = 0; i < items.size(); ++i) {
            double a = std::max(0.2, ItemAspect(items[i]));
            int w = (config.sizingMode == AlbumSizingMode::ImageSize)
                    ? config.targetImageWidth
                    : static_cast<int>(a * imgH);
            TileLayout t;
            t.rect = Rect2Di(x, y, w, stripH);
            t.imageRect = Rect2Di(x, y, w, imgH);
            t.itemIndex = i;
            tiles.push_back(t);
            x += w + gap;
        }
        contentWidth = (x - area.x) + 2 * config.outerPadding - gap;
        contentHeight = stripH + 2 * config.outerPadding;
    }

    int UltraCanvasAlbum::MaxScrollY() const {
        auto b = GetLocalBounds();
        return std::max(0, contentHeight - static_cast<int>(b.height));
    }

    int UltraCanvasAlbum::MaxScrollX() const {
        auto b = GetLocalBounds();
        return std::max(0, contentWidth - static_cast<int>(b.width));
    }

    void UltraCanvasAlbum::ClampScroll() {
        scrollOffsetY = clampi(scrollOffsetY, 0, MaxScrollY());
        scrollOffsetX = clampi(scrollOffsetX, 0, MaxScrollX());
    }

    // Each eased step of a glide is written here, so it goes through the same
    // clamp and repaint an instant scroll would.
    void UltraCanvasAlbum::BindScrollAnimators() {
        scrollAnimX.Bind([this] { return static_cast<double>(scrollOffsetX); },
                         [this](double v) {
                             scrollOffsetX = static_cast<int>(std::lround(v));
                             ClampScroll();
                             RequestRedraw();
                         });
        scrollAnimY.Bind([this] { return static_cast<double>(scrollOffsetY); },
                         [this](double v) {
                             scrollOffsetY = static_cast<int>(std::lround(v));
                             ClampScroll();
                             NoteScrolled();
                             RequestRedraw();
                         });
    }

    void UltraCanvasAlbum::CancelScrollAnimations() {
        scrollAnimX.Cancel();
        scrollAnimY.Cancel();
    }

    UltraCanvasAlbum::ScrollbarGeom UltraCanvasAlbum::ScrollbarGeometry() const {
        ScrollbarGeom g;
        auto b = GetLocalBounds();
        constexpr int kBarThickness = 6;
        constexpr int kMinThumb     = 30;
        // Of a pixel position times a scroll range: a library of 100,000
        // photos is millions of pixels tall.
        auto scaled = [](int travel, int offset, int range) {
            return range > 0 ? static_cast<int>(static_cast<int64_t>(travel) * offset / range) : 0;
        };
        if (IsHorizontal()) {
            int maxX = MaxScrollX();
            if (maxX <= 0) return g;
            int y = static_cast<int>(b.y + b.height) - kBarThickness - 2;
            double frac = static_cast<double>(b.width) / std::max(1, contentWidth);
            int thumbW = std::max(kMinThumb, static_cast<int>(b.width * frac));
            int travel = std::max(0, static_cast<int>(b.width) - thumbW);
            int tx = static_cast<int>(b.x) + scaled(travel, scrollOffsetX, maxX);
            g.active = true; g.horizontal = true; g.travel = travel; g.maxScroll = maxX;
            g.track = Rect2Di(static_cast<int>(b.x), y, static_cast<int>(b.width), kBarThickness);
            g.thumb = Rect2Di(tx, y, thumbW, kBarThickness);
        } else {
            int maxY = MaxScrollY();
            if (maxY <= 0) return g;
            // A handle in a view hardly taller than itself is the thin bar.
            if (config.fastScrollHandle && b.height >= 3 * kHandleHeight) {
                const int travel = static_cast<int>(b.height) - kHandleHeight;
                const int hx = static_cast<int>(b.x + b.width) - kHandleWidth - 4;
                g.active = g.handle = true;
                g.shown = config.fastScrollHideMs <= 0 || fastScrollShown || draggingScrollbar;
                g.travel = travel;
                g.maxScroll = maxY;
                g.track = Rect2Di(hx, static_cast<int>(b.y), kHandleWidth, static_cast<int>(b.height));
                g.thumb = Rect2Di(hx, static_cast<int>(b.y) + scaled(travel, scrollOffsetY, maxY),
                                  kHandleWidth, kHandleHeight);
                return g;
            }
            int x = static_cast<int>(b.x + b.width) - kBarThickness - 2;
            double frac = static_cast<double>(b.height) / std::max(1, contentHeight);
            int thumbH = std::max(kMinThumb, static_cast<int>(b.height * frac));
            int travel = std::max(0, static_cast<int>(b.height) - thumbH);
            int ty = static_cast<int>(b.y) + scaled(travel, scrollOffsetY, maxY);
            g.active = true; g.horizontal = false; g.travel = travel; g.maxScroll = maxY;
            g.track = Rect2Di(x, static_cast<int>(b.y), kBarThickness, static_cast<int>(b.height));
            g.thumb = Rect2Di(x, ty, kBarThickness, thumbH);
        }
        return g;
    }

    Rect2Di UltraCanvasAlbum::ScrollbarHitRect(const ScrollbarGeom& g) {
        // The handle alone, a little larger than drawn: the tiles above and
        // below it stay theirs.
        if (g.handle) {
            return g.shown ? Rect2Di(g.thumb.x - 12, g.thumb.y - 4, g.thumb.width + 16, g.thumb.height + 8)
                           : Rect2Di(0, 0, 0, 0);
        }
        // Expand the thin visual track into a comfortable target.
        Rect2Di hit = g.track;
        if (g.horizontal) { hit.y -= 6; hit.height += 8; }
        else              { hit.x -= 6; hit.width  += 8; }
        return hit;
    }

    // ===== A FINGER'S DRAG =====
    // dx, dy are the finger's movement on the screen: dy < 0 is a finger
    // moving up, which pulls the content up and shows what is below it.
    bool UltraCanvasAlbum::CanScrollByTouch(int dx, int dy) const {
        // Only along the album's one scrolling axis, and only when that is
        // the axis the finger mostly moves on: a sideways drag over a grid is
        // left to an outer view that scrolls sideways.
        if (IsHorizontal()) {
            if (std::abs(dx) <= std::abs(dy)) return false;
            return dx < 0 ? scrollOffsetX < MaxScrollX() : scrollOffsetX > 0;
        }
        if (std::abs(dy) < std::abs(dx)) return false;
        return dy < 0 ? scrollOffsetY < MaxScrollY() : scrollOffsetY > 0;
    }

    bool UltraCanvasAlbum::ScrollByTouch(int dx, int dy) {
        // The finger holds the content: a wheel's glide still running would
        // pull it away from under the finger.
        CancelScrollAnimations();
        const int oldX = scrollOffsetX;
        const int oldY = scrollOffsetY;
        if (IsHorizontal()) scrollOffsetX -= dx;
        else                scrollOffsetY -= dy;
        ClampScroll();
        if (scrollOffsetX == oldX && scrollOffsetY == oldY) return false;
        NoteScrolled();
        RequestRedraw();
        return true;
    }

    bool UltraCanvasAlbum::ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const {
        (void)dx;
        (void)dy;
        const Point2Df origin = GetPositionInWindow();
        const Point2Di local(pressInWindow.x - static_cast<int>(std::lround(origin.x)),
                             pressInWindow.y - static_cast<int>(std::lround(origin.y)));
        // The scrollbar's thumb follows the finger itself, as it follows the
        // mouse (MouseDown grabs it on the same widened target).
        const ScrollbarGeom g = ScrollbarGeometry();
        if (g.active && ScrollbarHitRect(g).Contains(local)) return true;
        // In the edit modes a drag that starts on a tile reorders it.
        // While selecting it scrolls: a drag that selects begins with a hold.
        return config.mode != AlbumMode::Display && !selecting && ItemAt(local) >= 0;
    }

    // ===== A PINCH =====
    const UltraCanvasAlbum::TileLayout* UltraCanvasAlbum::TileOfItem(int itemIndex) const {
        for (const auto& t : tiles) {
            if (static_cast<int>(t.itemIndex) == itemIndex) return &t;
        }
        return nullptr;
    }

    int UltraCanvasAlbum::NearestItemTo(const Point2Di& contentPoint) const {
        int nearest = -1;
        double nearestDistance = 0.0;
        for (const auto& t : tiles) {
            // How far the point is outside the tile, on each axis.
            const double dx = std::max({t.rect.x - contentPoint.x, 0,
                                        contentPoint.x - (t.rect.x + t.rect.width)});
            const double dy = std::max({t.rect.y - contentPoint.y, 0,
                                        contentPoint.y - (t.rect.y + t.rect.height)});
            const double distance = dx * dx + dy * dy;
            if (nearest < 0 || distance < nearestDistance) {
                nearest = static_cast<int>(t.itemIndex);
                nearestDistance = distance;
            }
        }
        return nearest;
    }

    bool UltraCanvasAlbum::HandlePinch(const UCEvent& event) {
        if (!config.pinchItemsPerRow || !UsesColumns() || event.scale <= 0.0f) return false;
        EnsureLayout();
        if (tiles.empty()) return false;

        const Point2Di local(event.pointer.x, event.pointer.y);
        int current = ResolveColumnCount(ContentBounds().width);
        if (config.layout == AlbumLayout::Mosaic) current = std::max(2, current);

        if (!pinching) {
            pinching = true;
            // The fingers may have begun elsewhere and moved over the album:
            // the pinch counts from here.
            pinchBaseScale = event.scale;
            pinchBaseColumns = current;
            const Point2Di at = ToContentPoint(local);
            pinchAnchorItem = NearestItemTo(at);
            pinchAnchorFraction = 0.0;
            if (const TileLayout* tile = TileOfItem(pinchAnchorItem)) {
                pinchAnchorFraction = std::clamp(
                        static_cast<double>(at.y - tile->rect.y) / std::max(1, tile->rect.height), 0.0, 1.0);
            }
            return true;
        }

        // Fingers twice as far apart make tiles twice as wide: half the columns.
        const double wanted = pinchBaseColumns * pinchBaseScale / event.scale;
        // A little past the half-way point, so that fingers resting there do
        // not flip the grid back and forth.
        constexpr double kSwitchDistance = 0.6;
        if (std::abs(wanted - current) <= kSwitchDistance) return true;
        // An app's own count may lie outside the limits: a pinch then moves
        // toward them, never the wrong way.
        const int least = std::max(1, std::min(config.pinchMinItemsPerRow, pinchBaseColumns));
        const int most  = std::max(config.pinchMaxItemsPerRow, pinchBaseColumns);
        const int target = static_cast<int>(std::lround(
                std::clamp(wanted, static_cast<double>(least), static_cast<double>(most))));
        if (target == current) return true;

        // A wheel's glide or a fling was aimed at the old grid.
        CancelScrollAnimations();
        SetItemsPerRow(target);
        EnsureLayout();
        if (const TileLayout* tile = TileOfItem(pinchAnchorItem)) {
            scrollOffsetY = tile->rect.y
                    + static_cast<int>(std::lround(pinchAnchorFraction * tile->rect.height)) - local.y;
            ClampScroll();
        }
        if (onItemsPerRowPinched) onItemsPerRowPinched(target);
        return true;
    }

    void UltraCanvasAlbum::ScrollThumbTo(int thumbLeadPx) {
        // The view follows the grabbed thumb exactly; a glide would trail it.
        CancelScrollAnimations();
        ScrollbarGeom g = ScrollbarGeometry();
        if (!g.active || g.travel <= 0) return;
        auto b = GetLocalBounds();
        if (g.horizontal) {
            int rel = clampi(thumbLeadPx - static_cast<int>(b.x), 0, g.travel);
            scrollOffsetX = static_cast<int>(static_cast<int64_t>(rel) * g.maxScroll / g.travel);
        } else {
            int rel = clampi(thumbLeadPx - static_cast<int>(b.y), 0, g.travel);
            scrollOffsetY = static_cast<int>(static_cast<int64_t>(rel) * g.maxScroll / g.travel);
        }
        ClampScroll();
    }

    void UltraCanvasAlbum::NoteScrolled() {
        if (!config.fastScrollHandle || config.fastScrollHideMs <= 0) return;
        fastScrollShown = true;
        CancelFastScrollTimer();
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        fastScrollHideTimerId = app->StartTimer(
                static_cast<unsigned int>(config.fastScrollHideMs), false, [this](TimerId) {
                    fastScrollHideTimerId = InvalidTimerId;
                    fastScrollShown = false;   // a drag keeps it up by itself
                    RequestRedraw();
                });
    }

    void UltraCanvasAlbum::CancelFastScrollTimer() {
        if (fastScrollHideTimerId == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(fastScrollHideTimerId);
        fastScrollHideTimerId = InvalidTimerId;
    }

    // ===== SECTION HEADERS =====
    bool UltraCanvasAlbum::PinnedHeader(size_t& outSection, Rect2Di& outRect) const {
        if (!config.stickySectionHeaders || sections.empty()) return false;
        const int top = static_cast<int>(GetLocalBounds().y);
        // The last header that has reached the top.
        auto next = std::upper_bound(sections.begin(), sections.end(), top + scrollOffsetY,
                [](int y, const SectionLayout& section) { return y < section.header.y; });
        if (next == sections.begin()) return false;
        const SectionLayout& current = *(next - 1);
        if (current.header.height <= 0) return false;
        outSection = static_cast<size_t>(next - 1 - sections.begin());
        outRect = current.header;
        outRect.y = top;
        if (next != sections.end()) {
            outRect.y = std::min(top, next->header.y - scrollOffsetY - outRect.height);
        }
        return true;
    }

    int UltraCanvasAlbum::TopItem() const {
        int top = static_cast<int>(GetLocalBounds().y) + scrollOffsetY;
        size_t section = 0;
        Rect2Di pinned;
        if (PinnedHeader(section, pinned)) top = pinned.y + pinned.height + scrollOffsetY;
        for (const auto& t : tiles) {
            if (t.rect.y + t.rect.height > top) return static_cast<int>(t.itemIndex);
        }
        return tiles.empty() ? -1 : static_cast<int>(tiles.back().itemIndex);
    }

    std::string UltraCanvasAlbum::FastScrollLabelText() const {
        const int top = TopItem();
        if (top < 0) return std::string();
        if (fastScrollLabel) return fastScrollLabel(static_cast<size_t>(top));
        return items[static_cast<size_t>(top)].section;
    }

    void UltraCanvasAlbum::DrawSectionHeader(IRenderContext* ctx, const SectionLayout& section,
                                             const Rect2Di& at) {
        if (section.firstItem >= items.size()) return;
        const AlbumItem& item = items[section.firstItem];
        const Rect2Di area = ContentBounds();
        const int left = area.x + config.sectionInset;
        const int right = area.x + area.width - config.sectionInset;

        ctx->SetFillPaint(config.backgroundColor);
        ctx->FillRectangle(Rect2Dd(at));

        FontStyle title;
        title.fontFamily = config.fontFamily;
        title.fontSize   = config.sectionFontSize;
        title.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(title);
        const Size2Di titleSize = ctx->GetTextLineDimensions(item.section);

        int titleRight = right;
        if (!item.sectionDetail.empty()) {
            FontStyle detail = title;
            detail.fontSize   = std::max(1.0f, config.sectionFontSize - 2.0f);
            detail.fontWeight = FontWeight::Normal;
            ctx->SetFontStyle(detail);
            const Size2Di detailSize = ctx->GetTextLineDimensions(item.sectionDetail);
            // The date matters more: no detail where both do not fit.
            if (left + titleSize.width + 12 + detailSize.width <= right) {
                ctx->SetTextPaint(config.subtitleColor);
                ctx->DrawText(item.sectionDetail,
                              Point2Dd(right - detailSize.width, at.y + (at.height - detailSize.height) / 2));
                titleRight = right - detailSize.width - 12;
            }
        }
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(left, at.y, std::max(0, titleRight - left), at.height));
        ctx->SetFontStyle(title);
        ctx->SetTextPaint(config.captionColor);
        ctx->DrawText(item.section, Point2Dd(left, at.y + (at.height - titleSize.height) / 2));
        ctx->PopState();
    }

    void UltraCanvasAlbum::DrawSectionHeaders(IRenderContext* ctx, const Rect2Di& bounds) {
        size_t pinnedSection = 0;
        Rect2Di pinned;
        const bool hasPinned = PinnedHeader(pinnedSection, pinned);
        for (size_t i = 0; i < sections.size(); ++i) {
            Rect2Di at = sections[i].header;
            at.y -= scrollOffsetY;
            if (at.y > bounds.y + bounds.height) break;
            if (at.height <= 0 || at.y + at.height < bounds.y) continue;
            if (hasPinned && i == pinnedSection) continue;
            DrawSectionHeader(ctx, sections[i], at);
        }
        if (hasPinned) DrawSectionHeader(ctx, sections[pinnedSection], pinned);
    }

    // ===== RENDER =====
    void UltraCanvasAlbum::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Container background + borders.
        UltraCanvasUIElement::Render(ctx, dirtyRect);

        EnsureLayout();

        Rect2Di bounds(static_cast<int>(GetLocalBounds().x),
                       static_cast<int>(GetLocalBounds().y),
                       static_cast<int>(GetLocalBounds().width),
                       static_cast<int>(GetLocalBounds().height));

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(bounds));
        // The element has painted it already, unless its colour was set apart.
        if (config.backgroundColor.a != 255 || GetBackgroundColor() != config.backgroundColor) {
            ctx->SetFillPaint(config.backgroundColor);
            ctx->FillRectangle(Rect2Dd(bounds));
        }

        if (items.empty()) {
            ctx->SetTextPaint(Color(150, 150, 150));
            ctx->SetFontSize(14.0f);
            ctx->DrawTextInRect("(empty album)", Rect2Dd(bounds));
            ctx->PopState();
            imageFileWatch.SetDrawnImages({});
            return;
        }

        actionHits.clear();
        linkHits.clear();
        drawnImages.clear();
        wantedPictures.clear();

        // Translate the whole content by the scroll offset.
        ctx->PushState();
        double shiftX = -scrollOffsetX, shiftY = -scrollOffsetY;
        pixelScale = config.decodeInBackground ? ctx->GetDeviceScale() : 0.0;
        if (pixelScale > 0.0) {
            // To whole pixels of the screen: the pictures are copied then,
            // not resampled, which is both faster and sharper.
            const Point2Dd origin = ctx->UserToDevice(Point2Dd(0, 0));
            shiftX = std::round((origin.x + shiftX) * pixelScale) / pixelScale - origin.x;
            shiftY = std::round((origin.y + shiftY) * pixelScale) / pixelScale - origin.y;
            if (!decoder) decoder = std::make_unique<UltraCanvasPictureDecodeQueue>([this]() { RequestRedraw(); });
            // The view, the ones beside it and what was seen before them; a
            // very large window still gets the first three.
            const size_t view = static_cast<size_t>(bounds.width * pixelScale) *
                                static_cast<size_t>(bounds.height * pixelScale) * 4;
            constexpr size_t kMiB = 1024 * 1024;
            decoder->SetBudget(std::max(std::clamp(view * 8, 32 * kMiB, 128 * kMiB), view * 4));
        } else {
            decoder.reset();
        }
        ctx->Translate(shiftX, shiftY);
        for (const auto& tile : tiles) {
            // Cull tiles fully outside the viewport.
            int top = tile.rect.y - scrollOffsetY;
            int bottom = top + tile.rect.height;
            int left = tile.rect.x - scrollOffsetX;
            int right = left + tile.rect.width;
            if (bottom < bounds.y || top > bounds.y + bounds.height) continue;
            if (right < bounds.x || left > bounds.x + bounds.width) continue;
            bool hov = (static_cast<int>(tile.itemIndex) == hoveredItem);
            DrawTile(ctx, tile, hov);
        }
        ctx->PopState();
        AskForThumbnailsNearby(bounds);
        if (decoder) decoder->Want(wantedPictures);
        pixelScale = 0.0;

        DrawSectionHeaders(ctx, bounds);
        DrawScrollbar(ctx);
        if (dragging) DrawDragGhost(ctx);
        ctx->PopState();
        // What this paint drew is what is watched for being saved over.
        imageFileWatch.SetDrawnImages(drawnImages);
    }

    void UltraCanvasAlbum::AskForThumbnailsNearby(const Rect2Di& bounds) {
        if (!onThumbnailNeeded && !decoder) return;
        // A view further each way, along the way the layout scrolls: what a
        // finger reaches next. By the path alone, no file is looked at.
        const bool across = config.layout == AlbumLayout::Filmstrip;
        const int view = across ? bounds.width : bounds.height;
        const int offset = across ? scrollOffsetX : scrollOffsetY;
        if (offset != lastPaintedOffset) scrolledBack = offset < lastPaintedOffset;
        lastPaintedOffset = offset;
        // The nearest first, and those the scroll is heading for before those
        // it came from.
        std::vector<std::pair<int, const TileLayout*>> around;
        for (const auto& tile : tiles) {
            const int start = (across ? tile.rect.x : tile.rect.y) - offset;
            const int end = start + (across ? tile.rect.width : tile.rect.height);
            const bool inView = end >= 0 && start <= view;   // asked for as it was drawn
            if (inView || end < -view || start > 2 * view || tile.itemIndex >= items.size()) continue;
            const bool before = end < 0;
            around.emplace_back((before ? -end : start - view) + (before == scrolledBack ? 0 : view), &tile);
        }
        std::stable_sort(around.begin(), around.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [distance, tile] : around) {
            const AlbumItem& item = items[tile->itemIndex];
            if (onThumbnailNeeded && item.thumbnailPath.empty()) {
                onThumbnailNeeded(tile->itemIndex);
                continue;
            }
            const std::string path = decoder ? ThumbPathFor(item) : std::string();
            if (!path.empty()) wantedPictures.push_back(PictureRequest(item, path, tile->imageRect, PictureZoom()));
        }
    }

    // ===== PICTURES DECODED IN THE BACKGROUND =====

    Rect2Dd UltraCanvasAlbum::OnPixels(const Rect2Di& rect) const {
        if (!(pixelScale > 0.0)) return Rect2Dd(rect);
        const double left = std::round(rect.x * pixelScale), top = std::round(rect.y * pixelScale);
        return Rect2Dd(left / pixelScale, top / pixelScale,
                       (std::round((rect.x + rect.width) * pixelScale) - left) / pixelScale,
                       (std::round((rect.y + rect.height) * pixelScale) - top) / pixelScale);
    }

    float UltraCanvasAlbum::PictureZoom() const {
        return config.imageDisplay == AlbumImageDisplay::Zoom ? config.zoomFactor : 1.0f;
    }

    UltraCanvasPictureDecodeQueue::Request UltraCanvasAlbum::PictureRequest(
            const AlbumItem& item, const std::string& path, const Rect2Di& rect, float zoom) const {
        const Rect2Dd box = OnPixels(rect);
        UltraCanvasPictureDecodeQueue::Request request;
        request.path = path;
        request.width = static_cast<int>(std::lround(box.width * pixelScale));
        request.height = static_cast<int>(std::lround(box.height * pixelScale));
        if (config.imageDisplay == AlbumImageDisplay::Stretch) {
            request.fit = ImageFitMode::Fill;
        } else if (config.imageDisplay == AlbumImageDisplay::Fit) {
            request.fit = ImageFitMode::Contain;
        } else {
            request.zoom = zoom;
            request.focusX = static_cast<float>(item.focusPoint.x);
            request.focusY = static_cast<float>(item.focusPoint.y);
        }
        return request;
    }

    void UltraCanvasAlbum::DrawQuietTile(IRenderContext* ctx, const Rect2Di& rect) {
        ctx->SetFillPaint(config.borderColor.WithAlpha(110));
        ctx->FillRectangle(OnPixels(rect));
    }

    void UltraCanvasAlbum::AskForSharperThumbnail(const AlbumItem& item, const Rect2Di& rect) {
        if (!onSharperThumbnailNeeded || item.thumbnailSide <= 0) return;
        // A little enlargement is not seen, and costs no second thumbnail.
        constexpr double kSeen = 1.25;
        const UltraCanvasWindowBase* window = GetWindow();
        const double drawn = std::min(rect.width, rect.height) * (window ? window->GetDeviceScale() : 1.0f);
        const size_t index = static_cast<size_t>(&item - items.data());
        if (drawn > item.thumbnailSide * kSeen && index < items.size())
            onSharperThumbnailNeeded(index, static_cast<int>(std::lround(drawn)));
    }

    bool UltraCanvasAlbum::DrawDecodedPicture(IRenderContext* ctx, const AlbumItem& item, const std::string& path,
                                              const Rect2Di& rect, float zoom) {
        const auto request = PictureRequest(item, path, rect, zoom);
        UltraCanvasPictureDecodeQueue::Picture picture;
        const bool found = decoder->Find(request, picture);
        if (!found || picture.pixmap) AskForSharperThumbnail(item, rect);
        if (!found || !picture.pixmap || !picture.pixmap->IsOpaque() || request.fit == ImageFitMode::Contain) {
            ctx->SetFillPaint(config.itemBackgroundColor);
            ctx->FillRectangle(OnPixels(rect));
        }
        if (!found) {
            wantedPictures.push_back(request);
            DrawQuietTile(ctx, rect);
            return true;
        }
        drawnImages.push_back({path, picture.stamp});
        if (!picture.pixmap) return false;
        const Rect2Dd box = OnPixels(rect);
        if (!picture.exact) {
            // The tile has just changed its size: what is there, enlarged or
            // reduced, until the right one comes.
            wantedPictures.push_back(request);
            ctx->DrawPixmap(*picture.pixmap, box,
                            request.fit == ImageFitMode::Contain ? ImageFitMode::Contain : ImageFitMode::Cover);
        } else {
            const double width = picture.pixmap->GetRawWidth(), height = picture.pixmap->GetRawHeight();
            // Smaller than the box only where it is shown whole.
            const double left = std::floor((request.width - width) / 2.0) / pixelScale;
            const double top = std::floor((request.height - height) / 2.0) / pixelScale;
            const bool smooth = ctx->GetImageSmoothing();
            ctx->SetImageSmoothing(false);   // pixel for pixel
            ctx->DrawPartOfPixmap(*picture.pixmap, Rect2Dd(0, 0, width, height),
                                  Rect2Dd(box.x + left, box.y + top, width / pixelScale, height / pixelScale));
            ctx->SetImageSmoothing(smooth);
        }
        return true;
    }

    void UltraCanvasAlbum::DrawTile(IRenderContext* ctx, const TileLayout& tile, bool hovered) {
        if (tile.itemIndex >= items.size()) return;
        const AlbumItem& item = items[tile.itemIndex];
        const Rect2Dd rect = OnPixels(tile.rect);
        double radius = config.cornerRadius;

        // Drop shadow (offset filled rounded rect behind the tile).
        if (config.dropShadow) {
            Rect2Dd sh(rect.x + 2, rect.y + 3, rect.width, rect.height);
            ctx->SetFillPaint(config.shadowColor);
            ctx->FillRoundedRectangle(sh, radius);
        }

        // Tile background: not where a decoded picture covers it whole anyway
        // (DrawDecodedPicture paints it where one does not).
        if (!decoder || radius > 0.0 || tile.imageRect != tile.rect || ThumbPathFor(item).empty()) {
            ctx->SetFillPaint(config.itemBackgroundColor);
            ctx->FillRoundedRectangle(rect, radius);
        }

        // Master clip: keeps every painted part within the tile silhouette so a
        // square image can never spill past a rounded frame.
        ctx->PushState();
        ctx->ClipRoundedRectangle(rect, radius, radius, radius, radius);

        // The image gets its own rounded clip nested inside the master one, so
        // its corners can be rounded more than the tile frame (or, with a square
        // image radius and a square frame, left square). Only the corners that
        // touch the tile edge are rounded; when a caption strip sits below the
        // image, the image's lower corners stay square so the rounding is not cut
        // into the middle of the tile.
        bool overlay    = (config.captionPlacement == AlbumCaptionPlacement::OverlayBottom);
        bool belowStrip = (config.captionPlacement == AlbumCaptionPlacement::BelowImage);
        double imgR  = ResolveImageRadius();
        double imgBR = belowStrip ? 0.0 : imgR;   // bottom corners square under a strip

        ctx->PushState();
        ctx->ClipRoundedRectangle(OnPixels(tile.imageRect), imgR, imgR, imgBR, imgBR);

        // Image (or placeholder for video/music with no thumbnail).
        float zoomExtra = PictureZoom();
        if (config.hoverZoom && hovered &&
            (config.imageDisplay == AlbumImageDisplay::Crop ||
             config.imageDisplay == AlbumImageDisplay::Zoom)) {
            zoomExtra *= 1.06f;
        }
        // A live hover preview frame (video clip or animated image) replaces
        // the static thumbnail; until the first frame arrives (dwell delay /
        // preroll) the thumbnail stays.
        bool previewShown = false;
        if (hoverPreview && hoverPreviewItem == static_cast<int>(tile.itemIndex)) {
            previewShown = DrawHoverPreviewFrame(ctx, item, tile.imageRect, zoomExtra);
        }
        if (!previewShown && animPreviewPlaying && animPreview &&
            animPreviewItem == static_cast<int>(tile.itemIndex)) {
            if (auto pm = animPreview->GetCurrentFramePixmap()) {
                if (pm->IsValid() && pm->GetWidth() > 0 && pm->GetHeight() > 0) {
                    DrawPreviewPixmap(ctx, item, tile.imageRect, zoomExtra,
                                      *pm, pm->GetWidth(), pm->GetHeight());
                    previewShown = true;
                }
            }
        }
        if (!previewShown) DrawImageInRect(ctx, item, tile.imageRect, zoomExtra);

        // Hover scrim across the image (skipped while a preview plays so the
        // video is shown unobstructed).
        if (config.hoverScrim && hovered && !previewShown) {
            ctx->SetFillPaint(Color(0, 0, 0, 36));
            ctx->FillRectangle(OnPixels(tile.imageRect));
        }

        DrawMediaBadge(ctx, item, tile.imageRect);
        // An overlay caption is painted on the image, so it belongs inside the
        // image clip; a below-image strip is drawn after, outside it.
        if (overlay) DrawCaption(ctx, item, tile);
        ctx->PopState();   // image clip

        if (!overlay) DrawCaption(ctx, item, tile);  // BelowImage / Hidden (no-op)
        ctx->PopState();   // master clip

        // Border frame on top (outside the clip so it isn't cut).
        if (config.showBorder && config.borderWidth > 0) {
            ctx->SetStrokePaint(config.borderColor);
            ctx->SetStrokeWidth(config.borderWidth);
            ctx->DrawRoundedRectangle(rect, radius);
        }

        // Selection highlight.
        if (IsSelected(tile.itemIndex)) {
            ctx->SetStrokePaint(config.selectionColor);
            ctx->SetStrokeWidth(std::max(2.0f, config.borderWidth + 1.0f));
            ctx->DrawRoundedRectangle(rect, radius);
        }

        // Selecting, a tap is the check mark's: no icons to hit.
        if (selecting) {
            DrawCheckMark(ctx, tile);
            return;
        }

        // Action icons last so they sit above the image / scrim.
        DrawActionIcons(ctx, tile, hovered);
    }

    void UltraCanvasAlbum::DrawCheckMark(IRenderContext* ctx, const TileLayout& tile) {
        const Rect2Di& image = tile.imageRect;
        const double radius = std::min(11.0, std::min(image.width, image.height) / 4.0);
        const Point2Dd centre(image.x + image.width - radius - 6.0, image.y + image.height - radius - 6.0);
        const bool selected = IsSelected(tile.itemIndex);
        if (selected) {
            // Lighter, so that a glance tells what is taken.
            ctx->SetFillPaint(Color(255, 255, 255, 80));
            ctx->FillRoundedRectangle(OnPixels(image), ResolveImageRadius());
        }
        ctx->SetFillPaint(selected ? config.selectionColor : Color(0, 0, 0, 60));
        ctx->FillCircle(centre, radius);
        ctx->SetStrokePaint(Color(255, 255, 255, 255));
        ctx->SetStrokeWidth(2.0f);
        ctx->DrawCircle(centre, radius);
        if (selected) {
            ctx->DrawLinePath({Point2Dd(centre.x - radius * 0.42, centre.y + radius * 0.02),
                               Point2Dd(centre.x - radius * 0.10, centre.y + radius * 0.34),
                               Point2Dd(centre.x + radius * 0.44, centre.y - radius * 0.30)}, false);
        }
    }

    void UltraCanvasAlbum::DrawImageInRect(IRenderContext* ctx, const AlbumItem& item,
                                           const Rect2Di& rect, float zoomExtra) {
        std::string path = ThumbPathFor(item);
        if (decoder && !path.empty()) {
            if (DrawDecodedPicture(ctx, item, path, rect, zoomExtra)) return;
            path.clear();   // not to be read
        }
        std::shared_ptr<UCImage> img = path.empty() ? nullptr : UCImage::Get(path);
        if (!path.empty())
            drawnImages.push_back({path, img ? img->GetSourceStamp() : FileStamp{}});
        if (!img || img->GetWidth() <= 0 || img->GetHeight() <= 0) {
            if (onThumbnailNeeded) {
                // Asked for by its index; a quiet tile until it comes.
                const size_t index = static_cast<size_t>(&item - items.data());
                if (index < items.size()) onThumbnailNeeded(index);
                DrawQuietTile(ctx, rect);
                return;
            }
            // No still cover: a Video tile falls back to a frame of its own clip
            // (queued here, decoded on a worker, cached). Drawn through the
            // preview path so it lands exactly like a thumbnail would.
            int pw = 0, ph = 0;
            if (auto poster = AcquireVideoPoster(item, pw, ph)) {
                DrawPreviewPixmap(ctx, item, rect, zoomExtra, *poster, pw, ph);
                return;
            }
            DrawPlaceholder(ctx, item, rect);
            return;
        }

        AskForSharperThumbnail(item, rect);

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(rect));

        const double rw = rect.width, rh = rect.height;
        const double iw = img->GetWidth(), ih = img->GetHeight();

        switch (config.imageDisplay) {
            case AlbumImageDisplay::Stretch:
                ctx->DrawImage(*img, Rect2Dd(rect), ImageFitMode::Fill);
                break;
            case AlbumImageDisplay::Fit: {
                // Letterbox onto the tile background.
                ctx->SetFillPaint(config.itemBackgroundColor);
                ctx->FillRectangle(Rect2Dd(rect));
                ctx->DrawImage(*img, Rect2Dd(rect), ImageFitMode::Contain);
                break;
            }
            case AlbumImageDisplay::Crop:
            case AlbumImageDisplay::Zoom:
            default: {
                // Cover the cell (optionally zoomed), placing by the focus point.
                double s = std::max(rw / iw, rh / ih) * std::max(1.0f, zoomExtra);
                double dstW = iw * s, dstH = ih * s;
                double fx = std::max(0.0f, std::min(1.0f, item.focusPoint.x));
                double fy = std::max(0.0f, std::min(1.0f, item.focusPoint.y));
                double dstX = rect.x + (rw - dstW) * fx;
                double dstY = rect.y + (rh - dstH) * fy;
                ctx->DrawImage(*img, Rect2Dd(dstX, dstY, dstW, dstH), ImageFitMode::Fill);
                break;
            }
        }
        ctx->PopState();
    }

    bool UltraCanvasAlbum::DrawHoverPreviewFrame(IRenderContext* ctx, const AlbumItem& item,
                                                 const Rect2Di& rect, float zoomExtra) {
        std::shared_ptr<UCPixmap> pm = hoverPreview->GetFramePixmap();
        const int fw = hoverPreview->GetFrameWidth();
        const int fh = hoverPreview->GetFrameHeight();
        if (!pm || !pm->IsValid() || fw <= 0 || fh <= 0) return false;
        DrawPreviewPixmap(ctx, item, rect, zoomExtra, *pm, fw, fh);
        return true;
    }

    void UltraCanvasAlbum::DrawPreviewPixmap(IRenderContext* ctx, const AlbumItem& item,
                                             const Rect2Di& rect, float zoomExtra,
                                             UCPixmap& pm, int fw, int fh) {
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(rect));

        // Mirror DrawImageInRect's fitting so the frame lands exactly where the
        // thumbnail was and nothing jumps when the preview starts or ends.
        switch (config.imageDisplay) {
            case AlbumImageDisplay::Stretch:
                ctx->DrawPixmap(pm, Rect2Dd(rect), ImageFitMode::Fill);
                break;
            case AlbumImageDisplay::Fit: {
                ctx->SetFillPaint(config.itemBackgroundColor);
                ctx->FillRectangle(Rect2Dd(rect));
                ctx->DrawPixmap(pm, Rect2Dd(rect), ImageFitMode::Contain);
                break;
            }
            case AlbumImageDisplay::Crop:
            case AlbumImageDisplay::Zoom:
            default: {
                const double rw = rect.width, rh = rect.height;
                double s = std::max(rw / fw, rh / fh) * std::max(1.0f, zoomExtra);
                double dstW = fw * s, dstH = fh * s;
                double fx = std::max(0.0f, std::min(1.0f, item.focusPoint.x));
                double fy = std::max(0.0f, std::min(1.0f, item.focusPoint.y));
                double dstX = rect.x + (rw - dstW) * fx;
                double dstY = rect.y + (rh - dstH) * fy;
                ctx->DrawPixmap(pm, Rect2Dd(dstX, dstY, dstW, dstH), ImageFitMode::Fill);
                break;
            }
        }
        ctx->PopState();
    }

    void UltraCanvasAlbum::DrawPlaceholder(IRenderContext* ctx, const AlbumItem& item,
                                           const Rect2Di& rect) {
        // Neutral panel with a large media glyph for video / music covers.
        Color bg = (item.mediaType == AlbumMediaType::Music)
                ? Color(58, 52, 74, 255) : Color(40, 42, 48, 255);
        ctx->SetFillPaint(bg);
        ctx->FillRectangle(Rect2Dd(rect));

        Point2Dd c(rect.x + rect.width / 2.0, rect.y + rect.height / 2.0);
        double r = std::min(rect.width, rect.height) * 0.18;
        ctx->DrawFilledCircle(c, static_cast<float>(r), Color(255, 255, 255, 40));

        ctx->SetFillPaint(Color(255, 255, 255, 200));
        if (item.mediaType == AlbumMediaType::Music) {
            // Eighth note: head + stem.
            double hr = r * 0.42;
            Point2Dd head(c.x - r * 0.18, c.y + r * 0.28);
            ctx->DrawFilledCircle(head, static_cast<float>(hr), Color(255, 255, 255, 220));
            ctx->FillRectangle(Rect2Dd(head.x + hr * 0.7, c.y - r * 0.55,
                                       std::max(2.0, r * 0.14), r * 0.85));
        } else {
            // Play triangle.
            std::vector<Point2Dd> tri = {
                Point2Dd(c.x - r * 0.4, c.y - r * 0.55),
                Point2Dd(c.x - r * 0.4, c.y + r * 0.55),
                Point2Dd(c.x + r * 0.6, c.y)
            };
            ctx->FillLinePath(tri);
        }
    }

    void UltraCanvasAlbum::DrawMediaBadge(IRenderContext* ctx, const AlbumItem& item,
                                          const Rect2Di& imageRect) {
        if (item.favourite) {
            // A heart: two arcs and a point, in a 24-unit square of 16 px.
            const double u = 16.0 / 24.0;
            const double x = imageRect.x + 6.0, y = imageRect.y + imageRect.height - 22.0;
            ctx->ClearPath();
            ctx->MoveTo(x + 12.0 * u, y + 20.5 * u);
            ctx->BezierCurveTo(x + 12.0 * u, y + 20.5 * u, x + 4.5 * u, y + 15.9 * u, x + 4.5 * u, y + 10.3 * u);
            ctx->BezierCurveTo(x + 4.5 * u, y + 5.9 * u, x + 9.6 * u, y + 4.4 * u, x + 12.0 * u, y + 7.6 * u);
            ctx->BezierCurveTo(x + 14.4 * u, y + 4.4 * u, x + 19.5 * u, y + 5.9 * u, x + 19.5 * u, y + 10.3 * u);
            ctx->BezierCurveTo(x + 19.5 * u, y + 15.9 * u, x + 12.0 * u, y + 20.5 * u, x + 12.0 * u, y + 20.5 * u);
            ctx->ClosePath();
            ctx->SetFillPaint(config.badgeIconColor);
            ctx->Fill();
        }
        if (!item.badgeText.empty()) {
            // Not under the check mark a tile shows while selecting.
            if (selecting) return;
            ctx->SetFontSize(11.0f);
            ctx->SetFontWeight(FontWeight::Bold);
            const auto size = ctx->GetTextLineDimensions(item.badgeText);
            const double w = size.width + 12.0, h = size.height + 4.0;
            if (w + 10.0 > imageRect.width) return;   // a tile too small for it
            const Rect2Dd pill(imageRect.x + imageRect.width - w - 5.0,
                               imageRect.y + imageRect.height - h - 5.0, w, h);
            ctx->SetFillPaint(config.badgeColor);
            ctx->FillRoundedRectangle(pill, 6.0);
            ctx->SetTextPaint(config.badgeIconColor);
            ctx->DrawText(item.badgeText, Point2Dd(pill.x + 6.0, pill.y + 2.0));
            ctx->SetFontWeight(FontWeight::Normal);
            return;
        }
        if (!config.showMediaBadges) return;
        if (item.mediaType == AlbumMediaType::Photo) return;

        int sz = 22;
        int pad = 6;
        Rect2Di b(imageRect.x + pad, imageRect.y + imageRect.height - pad - sz, sz, sz);
        Point2Dd c(b.x + sz / 2.0, b.y + sz / 2.0);
        ctx->DrawFilledCircle(c, sz / 2.0f, config.badgeColor);

        ctx->SetFillPaint(config.badgeIconColor);
        double r = sz * 0.5;
        if (item.mediaType == AlbumMediaType::Music) {
            double hr = r * 0.30;
            Point2Dd head(c.x - r * 0.18, c.y + r * 0.30);
            ctx->DrawFilledCircle(head, static_cast<float>(hr), config.badgeIconColor);
            ctx->FillRectangle(Rect2Dd(head.x + hr * 0.7, c.y - r * 0.55,
                                       std::max(1.5, r * 0.16), r * 0.9));
        } else {
            std::vector<Point2Dd> tri = {
                Point2Dd(c.x - r * 0.32, c.y - r * 0.42),
                Point2Dd(c.x - r * 0.32, c.y + r * 0.42),
                Point2Dd(c.x + r * 0.46, c.y)
            };
            ctx->FillLinePath(tri);
        }
    }

    void UltraCanvasAlbum::DrawCaption(IRenderContext* ctx, const AlbumItem& item,
                                       const TileLayout& tile) {
        if (config.captionPlacement == AlbumCaptionPlacement::Hidden) return;
        if (item.title.empty() && item.subtitle.empty()) return;

        bool overlay = (config.captionPlacement == AlbumCaptionPlacement::OverlayBottom);

        // Measure the real line heights so the title + subtitle block can be
        // centred vertically inside the caption strip (previously the text was
        // pinned to the top, leaving it visually off-centre / partly clipped).
        FontStyle titleFs;
        titleFs.fontFamily = config.fontFamily;
        titleFs.fontSize   = config.titleFontSize;
        titleFs.fontWeight = FontWeight::Bold;
        FontStyle subFs;
        subFs.fontFamily = config.fontFamily;
        subFs.fontSize   = config.subtitleFontSize;

        int titleH = 0, subH = 0;
        if (!item.title.empty()) {
            ctx->SetFontStyle(titleFs);
            titleH = ctx->GetTextLineDimensions(item.title).height;
        }
        if (!item.subtitle.empty()) {
            ctx->SetFontStyle(subFs);
            subH = ctx->GetTextLineDimensions(item.subtitle).height;
        }
        int innerGap = (titleH > 0 && subH > 0) ? kCaptionLineGap : 0;
        int blockH = titleH + subH + innerGap;

        Rect2Di area;
        if (overlay) {
            int h = blockH + 2 * kCaptionVPad;
            area = Rect2Di(tile.imageRect.x, tile.imageRect.y + tile.imageRect.height - h,
                           tile.imageRect.width, h);
            ctx->SetFillPaint(config.overlayScrimColor);
            ctx->FillRectangle(Rect2Dd(area));
        } else {
            // Below: the strip beneath the image.
            area = Rect2Di(tile.rect.x, tile.imageRect.y + tile.imageRect.height,
                           tile.rect.width, tile.rect.height -
                                   (tile.imageRect.y + tile.imageRect.height - tile.rect.y));
        }

        int pad = 8;
        int tx = area.x + pad;
        int ty = area.y + std::max(0, (area.height - blockH) / 2);

        if (!item.title.empty()) {
            ctx->SetFontStyle(titleFs);
            ctx->SetTextPaint(overlay ? Color(255, 255, 255, 255) : config.captionColor);
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(area));
            ctx->DrawText(item.title, Point2Dd(tx, ty));
            ctx->PopState();
            ty += titleH + innerGap;
        }
        if (!item.subtitle.empty()) {
            bool isLink = !item.link.empty();
            ctx->SetFontStyle(subFs);
            Color subColor = isLink ? config.linkColor
                                    : (overlay ? Color(230, 230, 230, 255)
                                               : config.subtitleColor);
            ctx->SetTextPaint(subColor);
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(area));

            // Optional link icon (e.g. a YouTube badge) before the link text.
            int textX = tx;
            int iconW = 0;
            if (isLink && !item.linkIconPath.empty()) {
                auto icon = UCImage::Get(item.linkIconPath);
                if (icon && icon->GetWidth() > 0) {
                    int isz = std::max(1, subH);   // square, matched to the line height
                    ctx->DrawImage(*icon, Rect2Dd(tx, ty, isz, isz), ImageFitMode::Contain);
                    iconW = isz + 4;               // icon + gap before the text
                    textX = tx + iconW;
                }
            }

            ctx->DrawText(item.subtitle, Point2Dd(textX, ty));
            if (isLink) {
                int tw = ctx->GetTextLineWidth(item.subtitle);
                int maxW = area.width - 2 * pad - iconW;
                if (maxW > 0 && tw > maxW) tw = maxW;
                if (config.linkUnderline) {
                    double uy = ty + subH - 1.0;
                    ctx->SetStrokePaint(config.linkColor);
                    ctx->SetStrokeWidth(1.0f);
                    ctx->DrawLine(Point2Dd(textX, uy), Point2Dd(textX + tw, uy));
                }
                // Hit rect (icon + text) recorded in content space (matched against
                // scrolled local coordinates by LinkAt, like the action-icon hits).
                linkHits.push_back({ Rect2Di(tx, ty, iconW + std::max(1, tw),
                                             std::max(1, subH)), tile.itemIndex });
            }
            ctx->PopState();
        }
    }

    float UltraCanvasAlbum::ResolveImageRadius() const {
        return config.imageCornerRadius < 0.0f ? config.cornerRadius
                                               : config.imageCornerRadius;
    }

    Rect2Di UltraCanvasAlbum::TextBlockRect(const TileLayout& tile) const {
        if (config.captionPlacement == AlbumCaptionPlacement::BelowImage) {
            int y = tile.imageRect.y + tile.imageRect.height;
            int h = (tile.rect.y + tile.rect.height) - y;
            if (h > 0) return Rect2Di(tile.rect.x, y, tile.rect.width, h);
        }
        // No below-image strip (overlay / hidden captions): fall back to the image.
        return tile.imageRect;
    }

    Rect2Di UltraCanvasAlbum::ActionAnchorRect(const TileLayout& tile,
                                               bool& fromLeft, bool& fromTop) const {
        bool textBlock = false;
        switch (config.actionAnchor) {
            case AlbumActionAnchor::TopLeftImage:         fromLeft = true;  fromTop = true;  break;
            case AlbumActionAnchor::TopRightImage:        fromLeft = false; fromTop = true;  break;
            case AlbumActionAnchor::BottomLeftImage:      fromLeft = true;  fromTop = false; break;
            case AlbumActionAnchor::BottomRightImage:     fromLeft = false; fromTop = false; break;
            case AlbumActionAnchor::TopLeftTextBlock:     fromLeft = true;  fromTop = true;  textBlock = true; break;
            case AlbumActionAnchor::TopRightTextBlock:    fromLeft = false; fromTop = true;  textBlock = true; break;
            case AlbumActionAnchor::BottomLeftTextBlock:  fromLeft = true;  fromTop = false; textBlock = true; break;
            case AlbumActionAnchor::BottomRightTextBlock: fromLeft = false; fromTop = false; textBlock = true; break;
        }
        return textBlock ? TextBlockRect(tile) : tile.imageRect;
    }

    void UltraCanvasAlbum::DrawActionButtonBg(IRenderContext* ctx, const Rect2Di& button) {
        switch (config.actionIconBackground) {
            case AlbumActionIconBackground::Square:
                ctx->SetFillPaint(config.actionIconBgColor);
                ctx->FillRectangle(Rect2Dd(button));
                break;
            case AlbumActionIconBackground::RoundedSquare: {
                double r = std::min(button.width, button.height) * 0.28;
                ctx->SetFillPaint(config.actionIconBgColor);
                ctx->FillRoundedRectangle(Rect2Dd(button), r);
                break;
            }
            case AlbumActionIconBackground::Round:
            default: {
                Point2Dd c(button.x + button.width / 2.0, button.y + button.height / 2.0);
                ctx->DrawFilledCircle(c, button.width / 2.0f, config.actionIconBgColor);
                break;
            }
        }
    }

    void UltraCanvasAlbum::DrawActionIcons(IRenderContext* ctx, const TileLayout& tile,
                                           bool hovered) {
        if (config.actionDisplay == AlbumActionDisplay::Hidden) return;

        std::vector<int> vis = VisibleActionIndices(tile.itemIndex);

        // Resolve the corner the icons hug, and the rect they anchor inside.
        bool fromLeft = false, fromTop = true;
        Rect2Di anchor = ActionAnchorRect(tile, fromLeft, fromTop);
        int sz  = static_cast<int>(config.actionButtonSize);
        int pad = 6;
        int bx  = fromLeft ? anchor.x + pad
                           : anchor.x + anchor.width - pad - sz;
        int by  = fromTop  ? anchor.y + pad
                           : anchor.y + anchor.height - pad - sz;

        // ContextMenu mode: optionally a single kebab icon; the menu itself opens
        // on right-click or when the kebab is clicked.
        if (config.actionDisplay == AlbumActionDisplay::ContextMenu) {
            if (!config.showMenuIcon || vis.empty()) return;
            Rect2Di btn(bx, by, sz, sz);
            DrawActionButtonBg(ctx, btn);
            Point2Dd c(btn.x + sz / 2.0, btn.y + sz / 2.0);
            // Three vertical dots.
            ctx->SetFillPaint(Color(255, 255, 255, 230));
            double dot = sz * 0.09;
            for (int k = -1; k <= 1; ++k) {
                ctx->DrawFilledCircle(Point2Dd(c.x, c.y + k * sz * 0.22),
                                      static_cast<float>(dot), Color(255, 255, 255, 230));
            }
            actionHits.push_back({btn, tile.itemIndex, -1});
            return;
        }

        // Always / OnHover: a row of icon buttons growing away from the corner.
        if (config.actionDisplay == AlbumActionDisplay::OnHover && !hovered) return;
        if (vis.empty()) return;

        int gap  = 4;
        int step = sz + gap;
        int x = bx;
        for (int idx : vis) {
            Rect2Di btn(x, by, sz, sz);
            // Stop once a button would spill past the far edge of the anchor rect.
            if (fromLeft) { if (btn.x + sz > anchor.x + anchor.width) break; }
            else          { if (btn.x < anchor.x) break; }
            DrawActionButtonBg(ctx, btn);
            DrawIconGlyph(ctx, &actions[idx], btn);
            actionHits.push_back({btn, tile.itemIndex, idx});
            x += fromLeft ? step : -step;
        }
    }

    void UltraCanvasAlbum::DrawIconGlyph(IRenderContext* ctx, const AlbumAction* action,
                                         const Rect2Di& button) {
        // Prefer a supplied icon image; otherwise fall back to the first letter.
        if (action && !action->iconPath.empty()) {
            auto img = UCImage::Get(action->iconPath);
            if (img && img->GetWidth() > 0) {
                int inset = std::max(4, button.width / 5);
                Rect2Di ir(button.x + inset, button.y + inset,
                           button.width - 2 * inset, button.height - 2 * inset);
                ctx->DrawImage(*img, Rect2Dd(ir), ImageFitMode::Contain);
                return;
            }
        }
        std::string glyph = (action && !action->label.empty())
                ? std::string(1, action->label[0]) : "•";
        FontStyle fs;
        fs.fontFamily = config.fontFamily;
        fs.fontSize = button.height * 0.5;
        fs.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(fs);
        ctx->SetTextPaint(Color(255, 255, 255, 235));
        Size2Di ts = ctx->GetTextLineDimensions(glyph);
        ctx->DrawText(glyph, Point2Dd(button.x + (button.width - ts.width) / 2.0,
                                      button.y + (button.height - ts.height) / 2.0));
    }

    void UltraCanvasAlbum::DrawScrollbar(IRenderContext* ctx) {
        ScrollbarGeom g = ScrollbarGeometry();
        if (!g.active) return;
        if (g.handle) {
            if (g.shown) DrawFastScrollHandle(ctx, g);
            return;
        }
        // The thumb brightens while it is being dragged so the grab is visible.
        Color thumbColor = draggingScrollbar ? Color(70, 70, 78, 220)
                                             : Color(90, 90, 96, 180);
        if (g.horizontal) {
            ctx->SetFillPaint(Color(0, 0, 0, 30));
            ctx->FillRoundedRectangle(Rect2Dd(g.track.x + 2, g.track.y,
                                              g.track.width - 4, g.track.height), 3);
        } else {
            ctx->SetFillPaint(Color(0, 0, 0, 30));
            ctx->FillRoundedRectangle(Rect2Dd(g.track.x, g.track.y + 2,
                                              g.track.width, g.track.height - 4), 3);
        }
        ctx->SetFillPaint(thumbColor);
        ctx->FillRoundedRectangle(Rect2Dd(g.thumb), 3);
    }

    void UltraCanvasAlbum::DrawFastScrollHandle(IRenderContext* ctx, const ScrollbarGeom& g) {
        const double round = g.thumb.width / 2.0;
        ctx->SetFillPaint(Color(0, 0, 0, 40));
        ctx->FillRoundedRectangle(Rect2Dd(g.thumb.x, g.thumb.y + 2, g.thumb.width, g.thumb.height), round);
        ctx->SetFillPaint(config.itemBackgroundColor);
        ctx->FillRoundedRectangle(Rect2Dd(g.thumb), round);
        ctx->SetStrokePaint(config.borderColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(g.thumb), round);
        // An arrow up and one down.
        const double cx = g.thumb.x + g.thumb.width / 2.0;
        const double cy = g.thumb.y + g.thumb.height / 2.0;
        ctx->SetStrokePaint(config.subtitleColor);
        ctx->SetStrokeWidth(2.0f);
        for (double way : {-1.0, 1.0}) {
            ctx->DrawLinePath({Point2Dd(cx - 4, cy + way * 5), Point2Dd(cx, cy + way * 9),
                               Point2Dd(cx + 4, cy + way * 5)}, false);
        }

        if (!draggingScrollbar) return;
        const std::string text = FastScrollLabelText();
        if (text.empty()) return;
        FontStyle font;
        font.fontFamily = config.fontFamily;
        font.fontSize   = config.sectionFontSize;
        font.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(font);
        const Size2Di size = ctx->GetTextLineDimensions(text);
        const auto b = GetLocalBounds();
        const double height = size.height + 12;
        const double width = size.width + 20;
        // Clear of the finger that holds the handle.
        const double x = std::max(static_cast<double>(b.x) + 4, g.thumb.x - 28 - width);
        const Rect2Dd label(x, cy - height / 2, width, height);
        ctx->SetFillPaint(config.captionColor);
        ctx->FillRoundedRectangle(label, 10);
        ctx->SetTextPaint(config.backgroundColor);
        ctx->DrawText(text, Point2Dd(label.x + 10, label.y + 6));
    }

    void UltraCanvasAlbum::DrawDragGhost(IRenderContext* ctx) {
        if (dragItem < 0 || dragItem >= static_cast<int>(items.size())) return;
        // A small translucent marker following the cursor during a reorder.
        int sz = 54;
        Rect2Di g(dragCurrent.x - sz / 2, dragCurrent.y - sz / 2, sz, sz);
        ctx->PushState();
        ctx->SetAlpha(0.8);
        ctx->SetFillPaint(Color(255, 255, 255, 255));
        ctx->FillRoundedRectangle(Rect2Dd(g), 6);
        ctx->ClipRoundedRectangle(Rect2Dd(g), 6, 6, 6, 6);
        DrawImageInRect(ctx, items[dragItem], g, 1.0f);
        ctx->PopState();
        ctx->SetStrokePaint(config.selectionColor);
        ctx->SetStrokeWidth(2.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(g), 6);
    }

    // ===== HIT TESTING =====
    Point2Di UltraCanvasAlbum::ToContentPoint(const Point2Di& localPoint) const {
        return Point2Di(localPoint.x + scrollOffsetX, localPoint.y + scrollOffsetY);
    }

    int UltraCanvasAlbum::TileAt(const Point2Di& contentPoint) const {
        for (const auto& t : tiles) {
            if (t.rect.Contains(contentPoint)) return static_cast<int>(t.itemIndex);
        }
        return -1;
    }

    int UltraCanvasAlbum::ItemAt(const Point2Di& localPoint) const {
        size_t section = 0;
        Rect2Di pinned;
        if (PinnedHeader(section, pinned) && pinned.Contains(localPoint)) return -1;
        return TileAt(ToContentPoint(localPoint));
    }

    int UltraCanvasAlbum::ActionAt(const Point2Di& localPoint, size_t& outItem,
                                   bool& outIsMenu) const {
        if (ItemAt(localPoint) < 0) return -2;   // under the pinned header
        // actionHits were recorded in content space minus scroll (i.e. screen-local
        // after the Translate), so compare against local coordinates directly.
        Point2Di p(localPoint.x, localPoint.y);
        for (const auto& h : actionHits) {
            Rect2Di screenRect(h.rect.x - scrollOffsetX, h.rect.y - scrollOffsetY,
                               h.rect.width, h.rect.height);
            if (screenRect.Contains(p)) {
                outItem = h.itemIndex;
                outIsMenu = (h.actionIndex < 0);
                return h.actionIndex;
            }
        }
        return -2;  // -2 = nothing; -1 is reserved for the kebab/menu hit
    }

    int UltraCanvasAlbum::LinkAt(const Point2Di& localPoint) const {
        if (selecting || ItemAt(localPoint) < 0) return -1;
        // linkHits are in content space; compare against scrolled local coords,
        // matching ActionAt's convention.
        for (const auto& h : linkHits) {
            Rect2Di screenRect(h.rect.x - scrollOffsetX, h.rect.y - scrollOffsetY,
                               h.rect.width, h.rect.height);
            if (screenRect.Contains(localPoint)) return static_cast<int>(h.itemIndex);
        }
        return -1;
    }

    void UltraCanvasAlbum::TriggerAction(int actionIndex, size_t itemIndex) {
        if (actionIndex < 0 || actionIndex >= static_cast<int>(actions.size())) return;
        // The action typically opens the item elsewhere (e.g. the video in its
        // own player window) while the cursor stays on the tile — end the
        // inline preview before handing over so both never play at once.
        StopHoverPreview();
        if (actions[actionIndex].onTrigger) actions[actionIndex].onTrigger(itemIndex);
    }

    void UltraCanvasAlbum::OpenItemContextMenu(size_t itemIndex, const Point2Di& localPoint) {
        std::vector<int> vis = VisibleActionIndices(itemIndex);
        if (vis.empty()) return;
        auto win = GetWindow();
        if (!win) return;

        activePopupMenu = std::make_shared<UltraCanvasMenu>(
                GetIdentifier() + "_ctx", 0, 0, 200, 0);
        activePopupMenu->SetMenuType(MenuType::PopupMenu);
        for (int idx : vis) {
            const AlbumAction& a = actions[idx];
            size_t captured = itemIndex;
            int actionIdx = idx;
            if (!a.iconPath.empty()) {
                activePopupMenu->AddItem(MenuItemData::Action(
                        a.label, a.iconPath,
                        [this, actionIdx, captured]() { TriggerAction(actionIdx, captured); }));
            } else {
                activePopupMenu->AddItem(MenuItemData::Action(
                        a.label,
                        [this, actionIdx, captured]() { TriggerAction(actionIdx, captured); }));
            }
        }

        Point2Di winPos(static_cast<int>(GetXInWindow()) + localPoint.x,
                        static_cast<int>(GetYInWindow()) + localPoint.y);
        PopupElementSettings settings;
        settings.popupOwner = weak_from_this();
        activePopupMenu->OpenMenu(winPos, *win, settings);
    }

    // The owner carries the pressed tile itself (its drag, armed from
    // onItemPressed, has started): the press is forgotten here, so neither
    // a click nor a reorder follows it
    void UltraCanvasAlbum::ReleaseDrag() {
        if (!dragArmed && !dragging && dragItem < 0) return;
        dragging = false;
        dragArmed = false;
        dragItem = -1;
        RequestRedraw();
    }

    void UltraCanvasAlbum::FinishDrag() {
        if (dragItem >= 0 && dragItem < static_cast<int>(items.size())) {
            int target = ItemAt(dragCurrent);
            if (target >= 0 && target != dragItem) {
                MoveItem(static_cast<size_t>(dragItem), static_cast<size_t>(target));
            }
        }
        dragging = false;
        dragArmed = false;
        dragItem = -1;
        RequestRedraw();
    }

    // ===== HOVER PREVIEWS (video + animated image) =====
    bool UltraCanvasAlbum::IsWindowFocused() const {
        UltraCanvasWindowBase* win = GetWindow();
        if (!win) return false;
        auto* app = UltraCanvasApplication::GetInstance();
        return app && app->GetFocusedWindow() == win;
    }

    void UltraCanvasAlbum::UpdateHoverPreview() {
        if (!config.videoHoverPreview && !config.animationHoverPreview) return;

        // Previews only run while our window is the focused window. When a
        // tile opens the full video in its own window the cursor usually
        // still rests on the tile, and our window never gets a MouseLeave —
        // without this guard the inline preview would re-arm on the next
        // mouse move over the (now background) album and play alongside the
        // real player.
        if (!IsWindowFocused()) {
            StopHoverPreview();
            return;
        }

        // What the hovered tile is eligible for: Video tiles get the video
        // preview; any other tile whose bitmap is animated (GIF / animated
        // WebP) gets the animation preview. Get() only touches the (cached)
        // image header — the tile's thumbnail is already loaded to draw the
        // grid — so this per-move check stays cheap.
        int videoTarget = -1;
        int animTarget  = -1;
        if (!dragging && hoveredItem >= 0 &&
            hoveredItem < static_cast<int>(items.size())) {
            const AlbumItem& it = items[hoveredItem];
            if (it.mediaType == AlbumMediaType::Video) {
                if (config.videoHoverPreview && !it.mediaPath.empty()) {
                    videoTarget = hoveredItem;
                }
            } else if (config.animationHoverPreview) {
                const std::string path = ThumbPathFor(it);
                std::shared_ptr<UCImage> img =
                        path.empty() ? nullptr : UCImage::Get(path);
                if (img && img->IsAnimated()) animTarget = hoveredItem;
            }
        }

        // Same tile as before (armed, playing or already finished): leave it be,
        // so the dwell delay isn't reset by in-tile motion and a finished
        // preview doesn't restart until the cursor leaves and comes back.
        if (videoTarget != hoverPreviewItem) {
            StopVideoHoverPreview();
            if (videoTarget >= 0) {
                if (!hoverPreview) {
                    hoverPreview = std::make_unique<UltraCanvasVideoHoverPreview>();
                    // The focus check stops a playing preview once another
                    // window (e.g. a full video player opened from this tile)
                    // takes the focus — no further mouse move is needed.
                    hoverPreview->onFrame = [this]() {
                        if (IsVisible() && IsWindowFocused()) RequestRedraw();
                        else StopHoverPreview();
                    };
                    hoverPreview->onStopped = [this]() { RequestRedraw(); };
                }
                VideoHoverPreviewConfig pc;
                pc.startDelayMs   = config.hoverPreviewDelayMs;
                pc.durationSec    = config.hoverPreviewDurationSec;
                pc.loop           = config.hoverPreviewLoop;
                pc.startOffsetSec = config.hoverPreviewStartOffsetSec;
                pc.muted          = config.hoverPreviewMuted;
                pc.targetFps      = config.hoverPreviewFps;
                hoverPreview->SetConfig(pc);

                hoverPreviewItem = videoTarget;
                hoverPreview->Begin(items[videoTarget].mediaPath);
            }
        }

        if (animTarget != animPreviewItem) {
            StopAnimationHoverPreview();
            if (animTarget >= 0) {
                animPreviewItem = animTarget;
                if (config.hoverPreviewDelayMs <= 0) {
                    StartAnimationPreviewPlayback();
                } else if (auto* app = UltraCanvasApplication::GetInstance()) {
                    animPreviewDelayTimerId = app->StartTimer(
                            static_cast<unsigned int>(config.hoverPreviewDelayMs),
                            false, [this](TimerId) {
                                animPreviewDelayTimerId = InvalidTimerId;
                                StartAnimationPreviewPlayback();
                            });
                } else {
                    animPreviewItem = -1;   // no app timer — no preview
                }
            }
        }
    }

    // Dwell elapsed with the cursor still on the tile: decode the frames (the
    // full decode is deferred to here so a cursor merely crossing the grid
    // never pays for it; GetAnimation caches, so repeats are cheap) and play.
    void UltraCanvasAlbum::StartAnimationPreviewPlayback() {
        if (animPreviewItem < 0 ||
            animPreviewItem >= static_cast<int>(items.size())) {
            StopAnimationHoverPreview();
            return;
        }
        const std::string path = ThumbPathFor(items[animPreviewItem]);
        std::shared_ptr<UCImage> img = path.empty() ? nullptr : UCImage::Get(path);
        std::shared_ptr<UCImageAnimation> anim =
                (img && img->IsAnimated()) ? img->GetAnimation() : nullptr;
        if (!anim || anim->GetFrameCount() < 2) {
            // Decode failed / sequence too large: the static thumbnail stays.
            // The item stays marked so this isn't retried until the cursor
            // leaves the tile.
            return;
        }

        if (!animPreview) {
            animPreview = std::make_unique<UCImageAnimationController>();
            // Same focus check as the video preview's onFrame: stop once
            // another window takes the focus.
            animPreview->onFrameChanged = [this]() {
                if (IsVisible() && IsWindowFocused()) RequestRedraw();
                else StopHoverPreview();
            };
            animPreview->onEnded = [this]() { FinishAnimationPreview(); };
        }
        animPreview->SetAnimation(anim);
        // hoverPreviewLoop overrides a finite file loop count, matching the
        // video preview's "restart clips shorter than the duration".
        animPreview->SetLoopForever(config.hoverPreviewLoop);
        animPreview->Play();
        animPreviewPlaying = true;

        if (config.hoverPreviewDurationSec > 0.0f) {
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                animPreviewStopTimerId = app->StartTimer(
                        static_cast<unsigned int>(config.hoverPreviewDurationSec * 1000.0f),
                        false, [this](TimerId) {
                            animPreviewStopTimerId = InvalidTimerId;
                            FinishAnimationPreview();
                        });
            }
        }
        RequestRedraw();
    }

    // Self-initiated end (duration elapsed, or a finite-loop file finished):
    // the static thumbnail returns, but the item stays marked so the preview
    // does not immediately re-arm while the cursor rests on the tile.
    void UltraCanvasAlbum::FinishAnimationPreview() {
        CancelAnimationPreviewTimers();
        if (animPreview) {
            animPreview->Stop();
            animPreview->SetAnimation(nullptr);   // drop the decoded frames
        }
        animPreviewPlaying = false;
        RequestRedraw();
    }

    void UltraCanvasAlbum::StopHoverPreview() {
        StopVideoHoverPreview();
        StopAnimationHoverPreview();
    }

    void UltraCanvasAlbum::StopVideoHoverPreview() {
        if (hoverPreviewItem == -1) return;
        hoverPreviewItem = -1;
        if (hoverPreview) hoverPreview->End();
        RequestRedraw();
    }

    void UltraCanvasAlbum::StopAnimationHoverPreview() {
        if (animPreviewItem == -1) return;
        animPreviewItem = -1;
        CancelAnimationPreviewTimers();
        if (animPreview) {
            animPreview->Stop();
            animPreview->SetAnimation(nullptr);
        }
        animPreviewPlaying = false;
        RequestRedraw();
    }

    void UltraCanvasAlbum::CancelAnimationPreviewTimers() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (animPreviewDelayTimerId != InvalidTimerId) {
            if (app) app->StopTimer(animPreviewDelayTimerId);
            animPreviewDelayTimerId = InvalidTimerId;
        }
        if (animPreviewStopTimerId != InvalidTimerId) {
            if (app) app->StopTimer(animPreviewStopTimerId);
            animPreviewStopTimerId = InvalidTimerId;
        }
    }

    // ===== EVENTS =====
    bool UltraCanvasAlbum::OnWheelTravel(const UCEvent& event) {
        // The pictures follow a touchpad's travel as it comes; a notch of a
        // wheel glides its kWheelStep as in OnEvent.
        if (IsDisabled() || !IsVisible()) return false;
        const double travel = static_cast<double>(event.WheelTravel());
        if (IsHorizontal()) {
            if (MaxScrollX() <= 0) return false;
            scrollAnimX.MoveByTravel(-travel, kWheelStep, 0, MaxScrollX());
        } else {
            if (MaxScrollY() <= 0) return false;
            scrollAnimY.MoveByTravel(-travel, kWheelStep, 0, MaxScrollY());
        }
        return true;
    }

    bool UltraCanvasAlbum::OnEvent(const UCEvent& event) {
        if (IsDisabled() || !IsVisible()) return false;

        switch (event.type) {
            case UCEventType::MouseLeave: {
                if (hoveredItem != -1) { hoveredItem = -1; RequestRedraw(); }
                StopHoverPreview();
                if (hoveredActionIndex != -2) {
                    hoveredActionIndex = -2;
                    UltraCanvasTooltipManager::HideTooltip();
                }
                dragArmed = false;
                if (draggingScrollbar) {
                    draggingScrollbar = false;
                    if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
                }
                return true;
            }
            case UCEventType::MouseWheel: {
                // Glide to the new position instead of jumping; each eased
                // step repaints (see UltraCanvasSmoothScroll.h).
                if (IsHorizontal()) {
                    if (MaxScrollX() <= 0) return false;
                    scrollAnimX.AnimateBy(-event.wheelDelta * kWheelStep,
                                          0, MaxScrollX());
                } else {
                    if (MaxScrollY() <= 0) return false;
                    scrollAnimY.AnimateBy(-event.wheelDelta * kWheelStep,
                                          0, MaxScrollY());
                }
                return true;
            }
            case UCEventType::MouseMove: {
                Point2Di local(event.pointer.x, event.pointer.y);
                dragCurrent = local;

                // Dragging the scrollbar thumb tracks the cursor.
                if (draggingScrollbar) {
                    ScrollThumbTo((IsHorizontal() ? local.x : local.y)
                                  - scrollbarGrabOffset);
                    RequestRedraw();
                    return true;
                }

                if (dragArmed && !dragging) {
                    int dx = local.x - dragStart.x;
                    int dy = local.y - dragStart.y;
                    if (dx * dx + dy * dy >= kDragThreshold * kDragThreshold) {
                        dragging = true;
                    }
                }
                int newHover = ItemAt(local);
                if (dragging || newHover != hoveredItem) {
                    hoveredItem = newHover;
                    RequestRedraw();
                }
                UpdateHoverPreview();

                // Hand cursor while hovering a clickable subtitle link.
                int linkHover = LinkAt(local);
                if (linkHover != hoveredLinkItem) {
                    hoveredLinkItem = linkHover;
                    SetMouseCursor(linkHover >= 0 ? UCMouseCursor::Hand
                                                  : UCMouseCursor::Default);
                }

                // Tooltip for the action icon under the cursor (Delete / Edit /
                // Add comment / ...). Show it once when the cursor enters an icon.
                size_t tipItem = 0;
                bool   tipIsMenu = false;
                int    tipAction = ActionAt(local, tipItem, tipIsMenu);
                if (tipAction != hoveredActionIndex || tipItem != hoveredActionItem) {
                    hoveredActionIndex = tipAction;
                    hoveredActionItem  = tipItem;
                    auto win = GetWindow();
                    if (win && tipAction >= 0 &&
                        tipAction < static_cast<int>(actions.size()) &&
                        !actions[tipAction].label.empty()) {
                        UltraCanvasTooltipManager::UpdateAndShowTooltip(
                                win, actions[tipAction].label,
                                Point2Di(event.pointerWindow.x, event.pointerWindow.y));
                    } else {
                        UltraCanvasTooltipManager::HideTooltip();
                    }
                }
                return false;
            }
            case UCEventType::MouseDown: {
                Point2Di local(event.pointer.x, event.pointer.y);

                if (event.button == UCMouseButton::Right) {
                    // A finger resting on the scrollbar holds the bar, not
                    // the tile behind it.
                    if (event.fromTouch && draggingScrollbar) return false;
                    int item = ItemAt(local);
                    // A finger's hold arrives as a right press.
                    if (config.holdToSelect && event.fromTouch) {
                        if (item >= 0) StartDragSelection(item, local);
                        return item >= 0;
                    }
                    if (item >= 0) {
                        OpenItemContextMenu(static_cast<size_t>(item), local);
                        return true;
                    }
                    return false;
                }
                if (event.button != UCMouseButton::Left) return false;

                // Scrollbar interaction takes precedence over the tiles beneath it.
                {
                    ScrollbarGeom g = ScrollbarGeometry();
                    if (g.active) {
                        if (ScrollbarHitRect(g).Contains(local)) {
                            if (g.handle || g.thumb.Contains(local)) {
                                scrollbarGrabOffset = g.horizontal ? (local.x - g.thumb.x)
                                                                   : (local.y - g.thumb.y);
                            } else {
                                // Clicked the track: centre the thumb on the
                                // cursor, then keep dragging from there.
                                scrollbarGrabOffset =
                                        (g.horizontal ? g.thumb.width : g.thumb.height) / 2;
                                ScrollThumbTo((g.horizontal ? local.x : local.y)
                                              - scrollbarGrabOffset);
                            }
                            draggingScrollbar = true;
                            // The drag goes on where the pointer leaves the album.
                            if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                            RequestRedraw();
                            return true;
                        }
                    }
                }

                if (selecting) {
                    dragItem = ItemAt(local);   // its release checks or unchecks it
                    dragArmed = false;
                    return dragItem >= 0;
                }

                // Action buttons take precedence over the tile.
                size_t hitItem = 0;
                bool isMenu = false;
                int act = ActionAt(local, hitItem, isMenu);
                if (act != -2) {
                    if (isMenu) OpenItemContextMenu(hitItem, local);
                    else        TriggerAction(act, hitItem);
                    return true;
                }

                // Subtitle link row: takes precedence over a plain tile click.
                int linkItem = LinkAt(local);
                if (linkItem >= 0) {
                    if (onLinkClicked) onLinkClicked(static_cast<size_t>(linkItem));
                    return true;
                }

                int item = ItemAt(local);
                if (item >= 0) {
                    dragItem = item;
                    dragStart = local;
                    dragCurrent = local;
                    // Reordering only in edit / admin modes.
                    dragArmed = (config.mode != AlbumMode::Display);
                    if (onItemPressed) onItemPressed(static_cast<size_t>(item));
                    return true;
                }
                return false;
            }
            case UCEventType::MouseUp: {
                if (event.button != UCMouseButton::Left) return false;
                if (draggingScrollbar) {
                    draggingScrollbar = false;
                    if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
                    NoteScrolled();
                    RequestRedraw();
                    return true;
                }
                if (dragging) { FinishDrag(); return true; }

                // A second finger landed, which ends the first one's press
                // where that finger is in the edit modes (ClaimsTouchDrag): a
                // pinch begins, and nothing was clicked.
                if (event.fromTouch && event.touchPointCount >= 2) {
                    dragArmed = false;
                    dragItem = -1;
                    return true;
                }

                if (dragItem >= 0) {
                    Point2Di local(event.pointer.x, event.pointer.y);
                    int upItem = ItemAt(local);
                    if (upItem == dragItem && selecting) {
                        ToggleSelection(static_cast<size_t>(dragItem));
                    } else if (upItem == dragItem) {
                        if (config.allowSelection && config.mode != AlbumMode::Display) {
                            ToggleSelection(static_cast<size_t>(dragItem));
                        }
                        // A click usually opens the item in a viewer / player
                        // window while the cursor stays on the tile: end the
                        // inline preview before the callback so it never plays
                        // alongside the opened video.
                        StopHoverPreview();
                        if (onItemClicked) onItemClicked(static_cast<size_t>(dragItem));
                    }
                }
                dragArmed = false;
                dragItem = -1;
                return true;
            }
            case UCEventType::MouseDoubleClick: {
                Point2Di local(event.pointer.x, event.pointer.y);
                int item = ItemAt(local);
                if (selecting) {   // two quick taps are two taps
                    dragItem = item;
                    return item >= 0;
                }
                if (item >= 0 && onItemActivated) {
                    StopHoverPreview();   // same reason as onItemClicked
                    onItemActivated(static_cast<size_t>(item));
                    return true;
                }
                return false;
            }
            case UCEventType::TouchStart:
            case UCEventType::TouchEnd:
                // A finger landing or leaving starts the application's
                // measurement again at 1.0: what follows is a new pinch.
                pinching = false;
                StopDragSelection();
                break;
            case UCEventType::TouchMove:
                // A hold's finger moving on: the mouse path hears nothing of it.
                if (dragSelecting) {
                    auto* app = UltraCanvasApplication::GetInstance();
                    if (!app || !app->IsTouchHeld()) {
                        StopDragSelection();
                        break;
                    }
                    dragSelectPoint = Point2Di(event.pointer.x, event.pointer.y);
                    ExtendDragSelection(NearestItemTo(ToContentPoint(dragSelectPoint)));
                    return true;
                }
                break;
            case UCEventType::PinchZoom:
                if (HandlePinch(event)) return true;
                break;
            default:
                break;
        }
        return UltraCanvasContainer::OnEvent(event);
    }


    AlbumConfig AlbumConfig::FromTheme(const UltraCanvasTheme& theme, const AlbumConfig& base) {
        AlbumConfig c = base;
        const ThemeRoles& r = theme.roles;
        // the interface font; the caption sizes are the config's own
        c.fontFamily = theme.fonts.ui.fontFamily;
        c.backgroundColor = r.panel;
        c.itemBackgroundColor = r.raised;
        c.borderColor = r.line;
        c.captionColor = r.ink;
        c.subtitleColor = r.inkMuted;
        c.linkColor = r.accent;
        c.selectionColor = r.accent;
        return c;
    }

    UCElementDescriptor MakeAlbumDescriptor() {
        UCElementDescriptor descriptor;
        descriptor.typeName = "album";
        descriptor.category = UCPluginCategory::Widget;
        descriptor.displayName = "Album";
        descriptor.description = "Pictures and videos as tiles in a grid, list or strip";
        descriptor.docPath = "Docs/UltraCanvas/UltraCanvasAlbumExamples.md";
        descriptor.create = [](const std::string& id, int x, int y, int w, int h) {
            return std::static_pointer_cast<UltraCanvasUIElement>(
                std::make_shared<UltraCanvasAlbum>(id, x, y, w, h));
        };
        return descriptor;
    }

    void RegisterAlbumElement() {
        UltraCanvasElementRegistry::Register(MakeAlbumDescriptor());
    }

} // namespace UltraCanvas
