// include/UltraCanvasAlbum.h
// Photo / video / music album widget: a self-rendered media grid with selectable
// layout designs, per-item crop / zoom / stretch fitting, action icons and
// visitor / user-edit / admin modes. A companion to UltraCanvasSlideshow.
// Version: 1.21.0 - the scrollbar is the theme's (AlbumConfig::scrollbarStyle) and no tile lies under it
// Version: 1.20.0 - OnWheelTravel: a wheel event's measured travel scrolls the pictures
// Version: 1.19.0 - AlbumConfig::decodeInBackground: a scroll that never waits for a picture
// Version: 1.18.0 - one item per row can show each picture whole (AlbumConfig::wholeAtOnePerRow); a
//                  thumbnail drawn larger than it is asks for a sharper one (AlbumItem::thumbnailSide,
//                  onSharperThumbnailNeeded); the grid's columns fill the width to the last pixel
// Version: 1.17.0 - for libraries whose thumbnails are made on demand: onThumbnailNeeded asks for the ones
//                  coming into view, SetItemThumbnail brings one; a video's length and a heart on a tile
//                  (AlbumItem::badgeText, favourite)
// Version: 1.16.0 - for phones: items grouped under section headers, the current one pinned at the top
//                  (AlbumItem::section, SetItemSections); a finger-sized scroll handle naming where it
//                  is (fastScrollHandle, fastScrollLabel); hold a tile, then drag, to select
//                  (holdToSelect, BeginSelecting / EndSelecting / SelectAll, onSelectingChanged)
// Version: 1.15.0 - a two-finger pinch changes the items per row (AlbumConfig::pinchItemsPerRow, off by
//                  default; onItemsPerRowPinched), the photo between the fingers staying there; a
//                  second finger landing ends the first one's press without a click
// Version: 1.14.0 - a finger's drag scrolls the album and flings it on (CanScrollByTouch / ScrollByTouch);
//                  a drag that starts on its scrollbar, or on a tile in an edit mode, keeps its own meaning
//                  (ClaimsTouchDrag); GetScrollPosition
// Version: 1.13.0 - FromTheme sets the interface font's family; the SetConfig rule and the constructor tail
// Version: 1.12.0 - Make/Register descriptor: "album" in the element registry, bundled or as a runtime module
// Version: 1.11.0 - onItemPressed and ReleaseDrag: an owner carrying a tile's drag itself; onItemDraggedOut (1.9.0) gone
// Version: 1.10.0 - AlbumConfig::FromTheme, ApplyTheme
// Version: 1.9.0
// Last Modified: 2026-12-30
// V1.7.0: Automatic video poster frames (AlbumConfig::videoPosterFrames, on by
//   default) — a Video item with no thumbnailPath now has its cover extracted
//   from the clip itself on a background thread and cached in memory, so video
//   tiles show a real frame without the app pre-generating poster files (which
//   is impossible where the media sits in a read-only, code-signed bundle such
//   as a macOS .app, and where video tiles therefore only ever showed the
//   placeholder).
// V1.6.1: Hover previews stop when a tile is activated (click / double-click /
//   action) and only run while the album's window is the focused window, so
//   they never play alongside a full player opened in another window.
// V1.6.0: Hover animation preview (AlbumConfig::animationHoverPreview) —
//   resting the cursor on a tile whose bitmap is an animated image (GIF,
//   animated WebP) plays the animation in place of its static first frame,
//   sharing the video preview's dwell delay / duration / loop knobs (backed
//   by UCImageAnimationController).
// V1.5.0: Hover video preview (AlbumConfig::videoHoverPreview) — resting the
//   cursor on a Video tile plays a short muted preview of the clip in place of
//   its static thumbnail (dwell delay, duration, loop, start offset and mute
//   are configurable; backed by UltraCanvasVideoHoverPreview).
// V1.4.0: The self-rendered scrollbar is now interactive — its thumb can be
//   dragged and a click on the track jumps the thumb to the cursor (previously
//   only the mouse wheel scrolled the album).
// V1.3.0: AlbumItem::linkIconPath draws an icon (e.g. a YouTube badge) before
//   the subtitle link text.
// V1.2.0: AlbumActionIconBackground (round / square / rounded-square) plus
//   actionIconBgColor for the action-icon backing.
// V1.1.0: AlbumActionAnchor (8 image / text-block corners) for action-icon
//   placement; AlbumConfig::imageCornerRadius for square / rounded image
//   corners independent of the tile frame; AlbumItem::link + onLinkClicked for
//   a clickable subtitle (link-styled) row.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasImageFileWatch.h"
#include "UltraCanvasPictureDecodeQueue.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasMenu;
    class UltraCanvasVideoHoverPreview;
    class UCImageAnimationController;

    // ===== KIND OF MEDIA AN ITEM REPRESENTS =====
    // Photos draw their own bitmap; video / music draw a thumbnail (cover art /
    // poster frame) plus a type badge so the album can mix all three.
    enum class AlbumMediaType {
        Photo,
        Video,
        Music
    };

    // ===== WHO IS LOOKING AT THE ALBUM =====
    // The mode gates which actions are offered and whether items can be
    // reordered / removed. The same album instance can be flipped between modes
    // at runtime (e.g. an owner toggling an "Edit" button).
    enum class AlbumMode {
        Display,   // visitor — view only, click opens / plays an item
        UserEdit,  // owner   — reorder, remove, set focus point, owner actions
        Admin      // admin   — everything in UserEdit plus moderation actions
    };

    // ===== ALBUM LAYOUT DESIGNS =====
    // The catalogue surveyed for common photo-album / gallery products:
    //   UniformGrid — fixed columns of equal cells (Google Photos squares,
    //                 classic CMS galleries). Cheapest, most predictable.
    //   Justified   — rows of a common height, each item keeps its aspect ratio
    //                 so widths vary and the row edge stays flush (Flickr,
    //                 Google Photos "comfortable", Lightroom).
    //   Masonry     — fixed column width, items flow into the shortest column so
    //                 heights vary and there are no gaps (Pinterest, Unsplash).
    //   Mosaic      — a featured hero spans a 2x2 block, the rest fill a grid
    //                 around it (magazine / "featured cover" album front pages).
    //   Filmstrip   — a single horizontally-scrolling row (music cover shelves,
    //                 story reels, "more like this" strips).
    //   Cards       — a uniform grid where every tile is a captioned card with a
    //                 frame and shadow (album/playlist browsers, store fronts).
    enum class AlbumLayout {
        UniformGrid,
        Justified,
        Masonry,
        Mosaic,
        Filmstrip,
        Cards
    };

    // ===== HOW ITEM SIZE IS DRIVEN =====
    enum class AlbumSizingMode {
        ItemsPerRow,  // caller fixes the column count; cell size is derived
        ImageSize     // caller fixes a target image size; column count is derived
    };

    // ===== HOW A SINGLE IMAGE IS FITTED INTO ITS CELL =====
    // Crop / Zoom keep the aspect ratio; Stretch distorts; Fit letterboxes.
    enum class AlbumImageDisplay {
        Crop,     // cover the cell and crop the overflow around the focus point
        Zoom,     // like Crop but zoomed in further (config.zoomFactor) on focus
        Stretch,  // stretch to the exact cell, distorting aspect ratio
        Fit       // contain the whole image, letterboxing the remainder
    };

    // ===== WHEN / HOW PER-ITEM ACTION ICONS APPEAR =====
    // (AlwaysVisible rather than "Always" because X11/Xlib.h #defines Always.)
    enum class AlbumActionDisplay {
        AlwaysVisible,  // action buttons are always painted on the tile
        OnHover,        // action buttons fade in only while the tile is hovered
        ContextMenu,    // actions live in a right-click popup (optionally a kebab icon)
        Hidden          // no actions surfaced
    };

    // ===== WHICH CORNER THE ACTION ICON(S) ANCHOR TO =====
    // The kebab / action buttons sit in one corner of either the image area or
    // the caption "text block" beneath it. A row of buttons grows horizontally
    // away from the anchored corner (rightward from a *Left corner, leftward
    // from a *Right one). The TextBlock anchors fall back to the image area when
    // there is no below-image caption strip (overlay / hidden captions).
    enum class AlbumActionAnchor {
        TopLeftImage,
        TopRightImage,
        BottomLeftImage,
        BottomRightImage,
        TopLeftTextBlock,
        TopRightTextBlock,
        BottomLeftTextBlock,
        BottomRightTextBlock
    };

    // ===== SHAPE OF THE ACTION-ICON BACKGROUND =====
    // The translucent backing drawn behind each kebab / action glyph.
    enum class AlbumActionIconBackground {
        Round,         // a circle (the classic overlay look)
        Square,        // a plain square
        RoundedSquare  // a square with rounded corners
    };

    // ===== WHERE THE TITLE / SUBTITLE STRIP SITS =====
    // (BelowImage rather than "Below" because X11/X.h #defines Below.)
    enum class AlbumCaptionPlacement {
        BelowImage,     // a strip beneath the image (cards / store look)
        OverlayBottom,  // floated over the bottom of the image on a scrim
        Hidden
    };

    // ===== ONE ENTRY IN THE ALBUM =====
    struct AlbumItem {
        std::string mediaPath;      // photo file, or the video / music file itself
        std::string thumbnailPath;  // explicit cover/poster; falls back to mediaPath
                                    // (a Video item without one gets a poster frame
                                    // extracted from mediaPath — see
                                    // AlbumConfig::videoPosterFrames)
        std::string title;          // primary caption line
        std::string subtitle;       // secondary line (artist, date, duration, ...)
        std::string description;    // longer related text (shown in a full-size view)
        std::string link;           // optional link target for the subtitle row; when
                                    // set, the subtitle is drawn as a clickable link
                                    // and onLinkClicked fires instead of a tile click
        std::string linkIconPath;   // optional icon drawn before the link text (e.g.
                                    // a YouTube badge); only used when `link` is set
        std::string id;             // optional stable id passed back to callbacks

        // Items next to each other with the same `section` stand together
        // under a header that reads it ("Sunday 14 December"); empty = no
        // header. sectionDetail is the header's quieter text at the right end
        // (a place), taken from the section's first item. Not in the Mosaic
        // and Filmstrip layouts. See also SetItemSections.
        std::string section;
        std::string sectionDetail;

        AlbumMediaType mediaType = AlbumMediaType::Photo;

        // A short text on the tile's lower right corner, in place of the media
        // badge: a video's length ("0:24").
        std::string badgeText;
        // A heart on the tile's lower left corner.
        bool favourite = false;

        // Focus point (0..1) used when the image is cropped / zoomed. (0,0) keeps
        // the top-left, (0.5,0.5) centers, (1,1) keeps the bottom-right.
        Point2Df focusPoint{0.5f, 0.5f};

        // Known aspect ratio (width / height). 0 = derive from the bitmap; used by
        // Justified / Masonry so the layout can run without decoding every image.
        double aspectRatio = 0.0;

        // What the thumbnail's shorter side was made for, in pixels, where the
        // app makes thumbnails in several sizes (onSharperThumbnailNeeded).
        // 0 = the only size there is.
        int thumbnailSide = 0;

        // Promote this item in the Mosaic layout (spans a 2x2 block). The first
        // featured item wins; if none is flagged, item 0 is treated as featured.
        bool featured = false;
    };

    // The section an item belongs to (SetItemSections).
    struct AlbumSection {
        std::string title;
        std::string detail;
    };

    // ===== A USER-DEFINED PER-ITEM ACTION =====
    // Rendered as an overlay icon button and/or a context-menu row depending on
    // config.actionDisplay. Availability is gated per mode so a "Delete" action
    // can be hidden from visitors while an "Open" action is shown to everyone.
    struct AlbumAction {
        std::string id;
        std::string label;      // tooltip / context-menu text
        std::string iconPath;   // overlay button + menu icon (optional)

        bool inDisplay  = true;
        bool inUserEdit = true;
        bool inAdmin    = true;

        // Restrict the action to specific media types (e.g. a "View full size"
        // action that only applies to photos). Empty = available for every type.
        std::vector<AlbumMediaType> mediaTypes;

        // index is the position of the item in the album's item vector.
        std::function<void(size_t /*index*/)> onTrigger;
    };

    // ===== TOP-LEVEL CONFIGURATION =====
    struct AlbumConfig {
        AlbumLayout layout = AlbumLayout::UniformGrid;
        AlbumMode   mode   = AlbumMode::Display;

        // ----- Sizing: by items-per-row OR by a target image size -----
        AlbumSizingMode sizingMode = AlbumSizingMode::ItemsPerRow;
        int   itemsPerRow      = 4;     // used when sizingMode == ItemsPerRow
        int   targetImageWidth = 220;   // used when sizingMode == ImageSize (px)
        int   targetImageHeight= 165;   // target cell height for fixed-aspect grids
        int   targetRowHeight  = 200;   // Justified row height / Filmstrip height (px)

        // Two fingers pinched on a touch screen change the items per row:
        // apart for fewer, larger tiles, together for more, smaller ones,
        // within these limits. For the layouts built from columns (Uniform
        // Grid, Cards, Masonry, Mosaic); in the ImageSize mode a pinch goes on
        // from the columns that size gives, and sets ItemsPerRow. Opt-in, as
        // it changes a setting an app may show or store (onItemsPerRowPinched
        // says when).
        bool  pinchItemsPerRow    = false;
        int   pinchMinItemsPerRow = 3;
        int   pinchMaxItemsPerRow = 7;

        // The Uniform Grid with one item per row, as a pinch can leave it:
        // each picture in its own proportions (its aspectRatio, no taller than
        // the view), in place of the grid's cell. Opt-in.
        bool  wholeAtOnePerRow    = false;

        // Pictures are decoded on worker threads, to the screen's own pixels,
        // the ones a scroll reaches next beforehand; a tile stays quiet until
        // its picture is there. Without it each is decoded in the paint that
        // first draws it, which a scroll through many shows as a stutter.
        // Give the items their aspectRatio: a layout that has to ask the
        // files still reads them where it stands. Opt-in.
        bool  decodeInBackground  = false;

        int   gap          = 8;         // spacing between tiles (px)
        int   outerPadding = 12;        // padding around the whole album (px)

        // ----- Image fitting -----
        AlbumImageDisplay imageDisplay = AlbumImageDisplay::Crop;
        float zoomFactor = 1.25f;       // extra magnification for Zoom display
        Point2Df defaultFocus{0.5f, 0.5f};

        // ----- Actions -----
        AlbumActionDisplay actionDisplay = AlbumActionDisplay::OnHover;
        AlbumActionAnchor  actionAnchor  = AlbumActionAnchor::TopRightImage;
        bool showMenuIcon = true;       // ContextMenu mode: draw a kebab (⋮) icon
        float actionButtonSize = 28.0f; // diameter / side of each action button (px)
        // Background drawn behind each action glyph (shape + colour).
        AlbumActionIconBackground actionIconBackground = AlbumActionIconBackground::Round;
        Color actionIconBgColor = Color(0, 0, 0, 120);

        // ----- Appearance -----
        Color backgroundColor     = Color(245, 245, 247, 255);
        Color itemBackgroundColor = Color(255, 255, 255, 255);
        bool  showBorder   = true;
        Color borderColor  = Color(208, 208, 214, 255);
        float borderWidth  = 1.0f;
        float cornerRadius = 6.0f;        // of a tile (own corners: a picture's frame)
        // Image corner rounding, independent of the tile frame:
        //   < 0  -> follow cornerRadius (the image inherits the tile rounding)
        //   == 0 -> square image corners
        //   > 0  -> an explicit image corner radius
        // Only the corners that meet the tile edge are rounded; when a caption
        // strip sits below the image, the image's lower corners stay square so
        // the rounding is not cut into the middle of the tile.
        float imageCornerRadius = -1.0f;
        bool  dropShadow   = false;
        Color shadowColor  = Color(0, 0, 0, 40);

        // ----- Captions -----
        AlbumCaptionPlacement captionPlacement = AlbumCaptionPlacement::BelowImage;
        Color captionColor   = Color(30, 30, 30, 255);
        Color subtitleColor  = Color(120, 120, 120, 255);
        Color overlayScrimColor = Color(0, 0, 0, 130);  // caption / hover scrim
        float titleFontSize    = 14.0f;
        float subtitleFontSize = 11.0f;
        std::string fontFamily;            // empty = system default

        // Subtitle-as-link styling. When an item has a non-empty `link`, its
        // subtitle row is drawn in linkColor (and optionally underlined); a
        // click on that row fires onLinkClicked instead of selecting the tile.
        Color linkColor     = Color(26, 115, 232, 255);  // #1A73E8
        bool  linkUnderline = true;

        // ----- Media-type badges -----
        bool  showMediaBadges = true;      // play icon (video) / note icon (music)
        Color badgeColor      = Color(0, 0, 0, 150);
        Color badgeIconColor  = Color(255, 255, 255, 255);

        // ----- Selection (edit / admin) -----
        bool  allowSelection = false;
        Color selectionColor = Color(0, 122, 224, 255);

        // A finger resting on a tile selects it and starts the selecting
        // state (BeginSelecting) in every mode, and dragged on from there
        // selects every tile between - in place of the item menu a hold
        // opens otherwise. Opt-in.
        bool  holdToSelect = false;

        // ----- Section headers (AlbumItem::section) -----
        int   sectionHeaderHeight  = 40;    // px
        float sectionFontSize      = 15.0f; // title; the detail is two points smaller
        int   sectionInset         = 4;     // px from the tiles' edges to the texts
        int   sectionSpacing       = 8;     // px between a section and the next header
        bool  stickySectionHeaders = true;  // the current one stays at the top while scrolling

        // ----- Scrolling -----
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        // ----- Fast scrolling -----
        // In place of the scrollbar, a handle a finger can take hold of
        // (the layouts that scroll down). It shows while the album scrolls and
        // for fastScrollHideMs after (0 = always), and while it is dragged a
        // label beside it says where: what fastScrollLabel answers, or the
        // section's title. Opt-in.
        bool  fastScrollHandle = false;
        int   fastScrollHideMs = 1500;

        // The theme's roles over a config's own layout (the sizes, the mode,
        // the gaps stay): the panel behind the grid, the raised surface for a
        // tile, hairlines, ink and muted ink for the captions, the accent for
        // links and the selection, the scrollbar's own
        static AlbumConfig FromTheme(const UltraCanvasTheme& theme, const AlbumConfig& base);
        static AlbumConfig FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, AlbumConfig()); }
        static AlbumConfig FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // ----- Hover -----
        bool  hoverScrim   = true;         // darken a tile slightly on hover
        bool  hoverZoom    = false;        // subtle image zoom on hover (Crop/Zoom)

        // ----- Video hover preview -----
        // While the cursor rests on a Video tile, play a short muted preview of
        // the clip in place of its static thumbnail (YouTube / file-browser
        // style). Playback starts after a dwell delay so a cursor merely
        // crossing the grid never spins up a decoder, and stops by itself after
        // hoverPreviewDurationSec (reverting to the thumbnail). Requires a real
        // video backend (ULTRACANVAS_ENABLE_VIDEO); with the null backend the
        // static thumbnail simply stays.
        bool  videoHoverPreview          = false;  // opt-in
        int   hoverPreviewDelayMs        = 400;    // dwell before playback starts
        float hoverPreviewDurationSec    = 5.0f;   // preview length; 0 = while hovered
        bool  hoverPreviewLoop           = false;  // restart clips shorter than that
        float hoverPreviewStartOffsetSec = 0.0f;   // skip into the clip (intro black)
        bool  hoverPreviewMuted          = true;   // previews are silent by default
        int   hoverPreviewFps            = 24;     // frame-poll / repaint cadence

        // ----- Animated-image hover preview -----
        // While the cursor rests on a tile whose bitmap is an animated image
        // (GIF, animated WebP), play the animation in place of its static
        // first frame — the same interaction as the video hover preview,
        // sharing its dwell / duration / loop knobs (hoverPreviewDelayMs,
        // hoverPreviewDurationSec, hoverPreviewLoop). Frame timing comes from
        // the file itself; still images are unaffected. Unlike the video
        // preview no extra backend is required — any build that decodes the
        // image format can play it.
        bool  animationHoverPreview      = false;  // opt-in

        // ----- Automatic video poster frames -----
        // A Video item with no thumbnailPath has its cover extracted from the
        // clip itself: one representative frame is decoded on a background
        // thread (never on the UI thread — a cold clip can take seconds) and
        // cached in memory for the widget's lifetime, then the tile repaints
        // with the real frame. Until it lands — and when no video backend is
        // available (ULTRACANVAS_ENABLE_VIDEO=OFF) or the clip cannot be
        // decoded — the built-in video placeholder is drawn.
        //
        // This is what makes video covers work when the media is read-only:
        // an app cannot cache poster files next to clips that live inside a
        // code-signed macOS .app bundle, an AppImage or any read-only install.
        // A thumbnailPath that decodes always wins, so a hand-picked cover is
        // never overridden; one that is missing or unreadable falls through to
        // extraction instead of to the placeholder.
        bool  videoPosterFrames  = true;
        int   videoPosterMaxSize = 640;    // longest edge of the cached frame, px
        float videoPosterTimeSec = -1.0f;  // where to grab; <0 = auto (~10% in,
                                           // capped at 1s, to skip a black intro)
    };

    // ===== THE ALBUM ELEMENT =====
    // Self-rendered like the slideshow: tiles, captions, badges and action icons
    // are all painted inside Render() rather than as child elements, so a large
    // album stays cheap and the layout can be swapped by a single enum.
    class UltraCanvasAlbum : public UltraCanvasContainer {
    public:
        UltraCanvasAlbum(const std::string& identifier,
                         float x, float y, float w, float h);

        UltraCanvasAlbum(const std::string& identifier, float w, float h)
            : UltraCanvasAlbum(identifier, -1, -1, w, h) {}

        explicit UltraCanvasAlbum(const std::string& identifier)
            : UltraCanvasAlbum(identifier, -1, -1, -1, -1) {}

        ~UltraCanvasAlbum() override;

        // ===== CONFIGURATION =====
        void SetConfig(const AlbumConfig& cfg);
        const AlbumConfig& GetConfig() const { return config; }

        void SetLayout(AlbumLayout layout);
        AlbumLayout GetLayout() const { return config.layout; }

        void SetMode(AlbumMode mode);
        AlbumMode GetMode() const { return config.mode; }

        void SetImageDisplay(AlbumImageDisplay d);
        void SetActionDisplay(AlbumActionDisplay d);

        // Set the crop / zoom focus point (0..1) on every item at once. Used by
        // the "Crop focus" control: it only has a visible effect under the Crop /
        // Zoom image-fit modes, which place the image by each item's focus point.
        void SetAllItemsFocus(const Point2Df& focus);

        // Sizing helpers
        void SetItemsPerRow(int count);
        void SetTargetImageSize(int width, int height);

        // ===== ITEM MANAGEMENT =====
        void AddItem(const AlbumItem& item);
        void SetItems(const std::vector<AlbumItem>& items);
        void ClearItems();
        size_t GetItemCount() const { return items.size(); }
        const std::vector<AlbumItem>& GetItems() const { return items; }
        AlbumItem* GetItem(size_t index);

        bool RemoveItem(size_t index);
        bool MoveItem(size_t from, size_t to);

        // The thumbnail asked for by onThumbnailNeeded is there: the tile draws
        // `path` from now on. The layout stays as it is, so set the item's
        // aspectRatio beforehand for a layout that follows it.
        // `side`: see AlbumItem::thumbnailSide.
        void SetItemThumbnail(size_t index, const std::string& path, int side = 0);

        // Groups the items anew (days, months, years) without replacing them:
        // `sectionOf` is asked once for each, and what is selected stays so.
        // The item at the top of the view stays there.
        void SetItemSections(const std::function<AlbumSection(const AlbumItem&)>& sectionOf);

        // ===== ACTIONS =====
        void AddAction(const AlbumAction& action);
        void ClearActions();
        const std::vector<AlbumAction>& GetActions() const { return actions; }

        // ===== SELECTION =====
        const std::vector<size_t>& GetSelectedIndices() const { return selection; }
        void ClearSelection();
        bool IsSelected(size_t index) const;
        void SelectAll();

        // The selecting state of a phone's gallery: every tile shows a check
        // mark, and a tap selects or deselects instead of clicking. Begun by
        // the app (a Select button) or by a hold (config.holdToSelect); it
        // lasts until EndSelecting, which clears the selection.
        void BeginSelecting();
        void EndSelecting();
        bool IsSelecting() const { return selecting; }

        // The owner carries the pressed tile itself (its drag, armed from
        // onItemPressed, has started): the press is forgotten, so no click
        // and no reorder follows it.
        void ReleaseDrag();

        // ===== THUMBNAILS ON DEMAND =====
        // For a library too large to make every thumbnail beforehand. While
        // it is set, an item without a thumbnailPath - or with one that can
        // no longer be read - draws as a quiet empty tile, never from its own
        // full-size file, and its index is handed over here: the ones in
        // view, then those within a view's height above and below. Asked
        // at every paint until SetItemThumbnail answers, from inside the
        // paint: note the index and return, change nothing in the album.
        std::function<void(size_t)> onThumbnailNeeded;

        // A tile in view is drawn a good deal larger than its thumbnail was
        // made for (AlbumItem::thumbnailSide, where that is set): its index,
        // and the shorter side it is drawn at in the screen's pixels. The
        // thumbnail it has stays until SetItemThumbnail brings another. Asked
        // at every paint, from inside it, as onThumbnailNeeded is.
        std::function<void(size_t, int side)> onSharperThumbnailNeeded;

        // ===== EVENTS =====
        std::function<void(size_t)> onItemClicked;        // single click / tap
        // The left button pressed on a tile, before anything is decided:
        // an app that carries the tile's drag itself arms it here and,
        // once its drag starts, calls ReleaseDrag() so the album's own
        // reorder (edit modes) does not follow the same press.
        std::function<void(size_t)> onItemPressed;
        std::function<void(size_t)> onLinkClicked;        // subtitle link row clicked
        std::function<void(size_t)> onItemActivated;      // double-click: open / play
        std::function<void(size_t, size_t)> onItemsReordered;  // (from, to) — edit modes
        std::function<void(size_t)> onItemRemoved;        // after RemoveItem
        std::function<void(const std::vector<size_t>&)> onSelectionChanged;
        std::function<void(bool)> onSelectingChanged;     // the selecting state began / ended
        // What the fast-scroll handle's label reads for the item at the top
        // of the view ("December 2026"); asked while the handle is dragged.
        std::function<std::string(size_t)> fastScrollLabel;
        // A pinch changed the items per row to this many (config.pinchItemsPerRow);
        // SetItemsPerRow, the app's own change, does not call it.
        std::function<void(int)> onItemsPerRowPinched;

        // ===== OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        // A wheel event's measured travel scrolls the pictures, a touchpad's
        // fraction as it comes (UltraCanvasUIElement)
        bool OnWheelTravel(const UCEvent& event) override;
        // The theme's colours over the album's own layout: the panel and raised surfaces, hairlines, ink, the accent
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetConfig(AlbumConfig::FromTheme(theme, GetConfig())); }

        // ===== A FINGER'S DRAG (touch screens) =====
        // The album keeps its own scroll position, so it answers the
        // application's finger-drag scrolling itself: a drag along its
        // scrolling axis (down for the grids, across for the Filmstrip) moves
        // the content with the finger, and a fast release flings it on. A
        // drag that starts on the album's scrollbar is the bar's, and in the
        // edit modes a drag that starts on a tile reorders it, as a mouse's
        // drag does - neither is taken for scrolling.
        bool CanScrollByTouch(int dx, int dy) const override;
        bool ScrollByTouch(int dx, int dy) override;
        bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;

        // How far the content is scrolled, in pixels: x for the Filmstrip,
        // y for the other layouts.
        Point2Di GetScrollPosition() const { return Point2Di(scrollOffsetX, scrollOffsetY); }

        // What the last paint showed: the pictures drawn, and with
        // decodeInBackground those still being decoded (the view's and the
        // ones prepared around it).
        size_t GetDrawnImageCount() const { return drawnImages.size(); }
        size_t GetPicturesWaiting() const { return decoder ? decoder->Waiting() : 0; }

    private:
        // ===== STATE =====
        AlbumConfig config;
        std::vector<AlbumItem> items;
        std::vector<AlbumAction> actions;
        std::vector<size_t> selection;

        // Computed tile geometry (in content space — before scroll offset).
        struct TileLayout {
            Rect2Di rect;       // the whole tile (image + caption-below strip)
            Rect2Di imageRect;  // image sub-region of the tile
            size_t  itemIndex;
        };
        std::vector<TileLayout> tiles;
        // The headers, from top to bottom; empty when no item has a section.
        struct SectionLayout {
            Rect2Di header;       // content space; no height for untitled items
            size_t  firstItem;
        };
        std::vector<SectionLayout> sections;
        bool layoutValid = false;
        int  contentWidth  = 0;   // used by Filmstrip (horizontal scroll)
        int  contentHeight = 0;   // used by the vertical layouts

        // Content-area size the tiles were last laid out for. The album has no
        // child elements (it self-renders), so it has no Arrange override to
        // react to resize; instead EnsureLayout() reflows when this changes.
        int  lastAreaW = -1;
        int  lastAreaH = -1;
        // The scrollbar's room that was left free, where the album scrolls and
        // its padding is narrower; and the gutter the tiles were laid out for.
        int  scrollbarRoom = 0;
        int  lastGutter = -1;

        // Scrolling — handled manually so the self-render is independent of the
        // container's child-driven scrollbars (the album has no child elements).
        int  scrollOffsetX = 0;
        int  scrollOffsetY = 0;
        // Wheel notches glide to their target instead of jumping (see
        // UltraCanvasSmoothScroll.h). Dragging the thumb and switching layout
        // or album cancel the glide and position the view directly.
        UltraCanvasSmoothScroll scrollAnimX;
        UltraCanvasSmoothScroll scrollAnimY;

        PaintedScrollbar scrollbar;

        // The fast-scroll handle (config.fastScrollHandle): held or not, the
        // distance from the pointer to its top then, and whether it shows -
        // until this one-shot fires.
        bool draggingHandle = false;
        int  handleGrabOffset = 0;
        bool    fastScrollShown = false;
        TimerId fastScrollHideTimerId = InvalidTimerId;

        // The selecting state, and in it a hold's drag across the tiles: what
        // was selected when it began, and whether it selects or deselects.
        bool selecting = false;
        bool dragSelecting = false;
        bool dragSelectAdds = true;
        int  dragSelectFrom = -1;
        int  dragSelectTo = -1;
        std::vector<size_t> dragSelectBase;
        Point2Di dragSelectPoint;                        // the finger, local
        TimerId  dragSelectTimerId = InvalidTimerId;     // scrolls on at the edges

        // Hover / interaction
        int  hoveredItem = -1;

        // Hover video preview (config.videoHoverPreview). Created lazily on the
        // first hovered Video tile; hoverPreviewItem is the item it is armed /
        // playing for (-1 = none). It stays set while the cursor rests on the
        // tile even after the preview finished, so a finished preview does not
        // immediately re-arm.
        std::unique_ptr<UltraCanvasVideoHoverPreview> hoverPreview;
        int  hoverPreviewItem = -1;

        // Hover animation preview (config.animationHoverPreview). Mirrors the
        // video preview's lifecycle: armed for the hovered animated tile, the
        // dwell one-shot starts playback, the duration one-shot (0 = never)
        // ends it. animPreviewItem stays set after a finished preview (with
        // animPreviewPlaying false) so it does not re-arm until the cursor
        // leaves the tile and comes back.
        std::unique_ptr<UCImageAnimationController> animPreview;
        int  animPreviewItem = -1;
        bool animPreviewPlaying = false;
        TimerId animPreviewDelayTimerId = InvalidTimerId;   // dwell one-shot
        TimerId animPreviewStopTimerId  = InvalidTimerId;   // duration one-shot

        // A pinch in progress (config.pinchItemsPerRow): what it began from,
        // and the item between the fingers then, which stays between them.
        bool   pinching = false;
        double pinchBaseScale = 1.0;       // the event's scale when the album joined in
        int    pinchBaseColumns = 1;
        int    pinchAnchorItem = -1;
        double pinchAnchorFraction = 0.0;  // how far down that tile the fingers were (0..1)

        // ===== VIDEO POSTER FRAMES (config.videoPosterFrames) =====
        // Cover frames extracted from Video items that carry no thumbnailPath.
        // Keyed by media path, so several items sharing a clip share one decode
        // and a re-layout / repaint never re-decodes. Work is queued by the
        // draw path (visible tiles only) and done on one lazily-started worker;
        // the members are mutable because the const draw/layout helpers consult
        // and fill the cache.
        enum class PosterState { Pending, Ready, Failed };
        struct PosterSlot {
            PosterState state = PosterState::Pending;
            std::shared_ptr<UCPixmap> pixmap;
            int width = 0;
            int height = 0;
        };
        struct PosterRequest {
            std::string path;
            int   maxSize = 640;    // config snapshot: the worker must not read
            float timeSec = -1.0f;  // config, which the UI thread may replace
        };
        mutable std::unordered_map<std::string, PosterSlot> posterSlots;
        mutable std::deque<PosterRequest> posterQueue;
        mutable std::mutex posterMutex;             // guards slots + queue + flags
        mutable std::condition_variable posterCond;
        mutable std::thread posterWorker;
        mutable bool posterShutdown = false;
        mutable std::atomic<bool> posterRedrawPosted{false};
        // The destructor flips this so a queued PostToUIThread repaint that
        // outlives the widget becomes a no-op instead of a dangling call.
        std::shared_ptr<std::atomic<bool>> posterAlive =
                std::make_shared<std::atomic<bool>>(true);

        // Ready poster for an item, or null after queueing an extraction / while
        // one runs / when the clip yielded no frame. Only called for a Video item
        // whose still cover (thumbnailPath) is absent or failed to decode, so an
        // explicit cover that works is never replaced.
        std::shared_ptr<UCPixmap> AcquireVideoPoster(const AlbumItem& item,
                                                     int& outWidth, int& outHeight) const;
        // Lookup-only variant for the layout pass: never queues work, so laying
        // out a large album does not kick off a decode per clip (the visible
        // tiles queue their own as they draw).
        bool PeekVideoPosterSize(const AlbumItem& item, int& outWidth, int& outHeight) const;
        void StartPosterWorkerLocked() const;   // call with posterMutex held
        void StopPosterWorker();
        void DropVideoPosters();                // on a wholesale item change
        void PosterWorkerMain() const;
        void PostPosterRedraw() const;          // coalesced reflow + repaint

        // Which action icon the cursor currently sits on, so a tooltip is shown
        // once on enter rather than re-issued on every mouse move. Mirrors the
        // ActionAt() return convention: -2 = none, -1 = the kebab/menu icon.
        int    hoveredActionIndex = -2;
        size_t hoveredActionItem  = 0;

        // Action-button hit rects recomputed each frame.
        struct ActionHit {
            Rect2Di rect;
            size_t  itemIndex;
            int     actionIndex;  // index into `actions`, or -1 for the kebab/menu icon
        };
        std::vector<ActionHit> actionHits;

        // Subtitle-link hit rects recomputed each frame (items with a `link`).
        struct LinkHit {
            Rect2Di rect;
            size_t  itemIndex;
        };
        std::vector<LinkHit> linkHits;
        int hoveredLinkItem = -1;   // item whose link the cursor is over, or -1

        // Drag-reorder state (UserEdit / Admin).
        bool   dragging = false;
        bool   dragArmed = false;
        int    dragItem = -1;
        Point2Di dragStart;
        Point2Di dragCurrent;

        std::shared_ptr<UltraCanvasMenu> activePopupMenu;

        // ===== LAYOUT =====
        void InvalidateAlbumLayout();
        void EnsureLayout();
        void RecomputeLayout();
        void LayoutTiles();           // for the room as it is
        Rect2Di ContentBounds() const;     // inner rect (local) minus outer padding
        int  ResolveColumnCount(int availWidth) const;
        // Layouts whose tile size follows from a number of columns.
        bool UsesColumns() const {
            return config.layout != AlbumLayout::Justified && config.layout != AlbumLayout::Filmstrip;
        }

        // The sections one below the other, each header over its items.
        void LayoutSections(const Rect2Di& area);
        // Items [first, last) from area.y down; the bottom of what they fill.
        int  LayoutUniformGrid(const Rect2Di& area, bool cards, size_t first, size_t last);
        int  LayoutJustified(const Rect2Di& area, size_t first, size_t last);
        int  LayoutMasonry(const Rect2Di& area, size_t first, size_t last);
        void LayoutMosaic(const Rect2Di& area);
        void LayoutFilmstrip(const Rect2Di& area);

        // ===== HELPERS =====
        bool   IsHorizontal() const { return config.layout == AlbumLayout::Filmstrip; }
        double ItemAspect(const AlbumItem& item) const;   // width / height
        std::string ThumbPathFor(const AlbumItem& item) const;
        bool   ActionVisibleInMode(const AlbumAction& a) const;
        // Action indices offered for a given item: gated by the current mode and
        // by the action's optional media-type filter.
        std::vector<int> VisibleActionIndices(size_t itemIndex) const;
        // The caption / text-block rect beneath the image (falls back to the
        // image rect when there is no below-image caption strip).
        Rect2Di TextBlockRect(const TileLayout& tile) const;
        // The rect the action icons anchor inside, plus which corner they hug.
        Rect2Di ActionAnchorRect(const TileLayout& tile,
                                 bool& fromLeft, bool& fromTop) const;
        // Effective image corner radius for a tile (resolves imageCornerRadius).
        float   ResolveImageRadius() const;
        int    MaxScrollY() const;
        int    MaxScrollX() const;
        void   ClampScroll();
        void   BindScrollAnimators();
        void   CancelScrollAnimations();

        // The scrollbar: down the right side for the scrolling layouts, along
        // the bottom for the filmstrip; none where the handle stands for it.
        void   LayoutScrollbar();
        bool   HoldsScrollbar() const { return draggingHandle || scrollbar.IsHeld(); }
        // The finger-sized handle in its place.
        struct FastScrollHandle {
            bool    active = false;   // the album has one now
            bool    shown = false;    // it hides while nothing scrolls
            Rect2Di rect;
            int     travel = 0;       // pixels it can move
            int     maxScroll = 0;
            // A little larger than drawn: the tiles above and below stay theirs.
            bool Hit(const Point2Di& p) const {
                return active && shown && Rect2Di(rect.x - 12, rect.y - 4, rect.width + 16, rect.height + 8).Contains(p);
            }
        };
        bool   UsesFastScrollHandle() const;
        FastScrollHandle FastScrollHandleNow() const;
        // Keeps the fast-scroll handle up for a while after a scroll.
        void   NoteScrolled();
        void   CancelFastScrollTimer();
        std::string FastScrollLabelText() const;
        // A press on the scrollbar or the handle: the thumb is held, the track
        // turns a page. False where the press is on neither.
        bool   PressScrollbar(const Point2Di& local);
        // The view where the held thumb or handle is, at this point.
        void   ScrollToPointer(const Point2Di& local);

        // ===== HOVER PREVIEWS (video + animated image) =====
        // React to a hovered-item change: arm the matching preview for a newly
        // hovered tile (video preview for Video tiles, animation preview for
        // animated bitmaps), end the one whose tile the cursor left.
        void UpdateHoverPreview();
        // Previews only run while our window is the application's focused
        // window (see UpdateHoverPreview for why).
        bool IsWindowFocused() const;
        void StopHoverPreview();               // both kinds (leave / teardown)
        void StopVideoHoverPreview();
        void StopAnimationHoverPreview();
        void StartAnimationPreviewPlayback();  // dwell elapsed — decode + play
        void FinishAnimationPreview();         // self-ended — thumbnail returns
        void CancelAnimationPreviewTimers();

        // ===== DRAWING =====
        void DrawTile(IRenderContext* ctx, const TileLayout& tile, bool hovered);
        // The empty tiles just out of view, handed to onThumbnailNeeded.
        void AskForThumbnailsNearby(const Rect2Di& bounds);
        // Draw the live preview frame with the configured image fitting; returns
        // false while there is no frame yet (caller draws the static thumbnail).
        bool DrawHoverPreviewFrame(IRenderContext* ctx, const AlbumItem& item,
                                   const Rect2Di& rect, float zoomExtra);
        // Shared by the video and animation previews: draw a preview pixmap
        // with the configured image fitting, exactly where the thumbnail lands.
        void DrawPreviewPixmap(IRenderContext* ctx, const AlbumItem& item,
                               const Rect2Di& rect, float zoomExtra,
                               UCPixmap& pm, int fw, int fh);
        void DrawImageInRect(IRenderContext* ctx, const AlbumItem& item,
                             const Rect2Di& rect, float zoomExtra);
        void DrawPlaceholder(IRenderContext* ctx, const AlbumItem& item,
                             const Rect2Di& rect);
        void DrawMediaBadge(IRenderContext* ctx, const AlbumItem& item,
                            const Rect2Di& imageRect);
        void DrawCaption(IRenderContext* ctx, const AlbumItem& item,
                         const TileLayout& tile);
        void DrawActionIcons(IRenderContext* ctx, const TileLayout& tile, bool hovered);
        // The translucent backing behind an action glyph (round / square / rounded).
        void DrawActionButtonBg(IRenderContext* ctx, const Rect2Di& button);
        void DrawIconGlyph(IRenderContext* ctx, const AlbumAction* action,
                           const Rect2Di& button);
        void DrawScrollbar(IRenderContext* ctx);
        void DrawFastScrollHandle(IRenderContext* ctx, const FastScrollHandle& handle);
        void DrawSectionHeaders(IRenderContext* ctx, const Rect2Di& bounds);
        void DrawSectionHeader(IRenderContext* ctx, const SectionLayout& section, const Rect2Di& at);
        void DrawCheckMark(IRenderContext* ctx, const TileLayout& tile);
        void DrawDragGhost(IRenderContext* ctx);

        // ===== HIT TESTING =====
        // localPoint is element-local (already scroll-compensated by the caller).
        int  TileAt(const Point2Di& contentPoint) const;       // -> item index or -1
        // The item seen at a local point: -1 also where the pinned header is.
        int  ItemAt(const Point2Di& localPoint) const;
        // The header pinned at the top now: its section and where it is drawn
        // (local; the next header pushes it up). False for none.
        bool PinnedHeader(size_t& outSection, Rect2Di& outRect) const;
        // The first item below the pinned header, or -1.
        int  TopItem() const;
        int  ActionAt(const Point2Di& localPoint, size_t& outItem, bool& outIsMenu) const;
        int  LinkAt(const Point2Di& localPoint) const;         // -> item index or -1
        Point2Di ToContentPoint(const Point2Di& localPoint) const;

        // A PinchZoom event over the album; false where a pinch changes nothing
        // (switched off, or a layout without columns), so it goes to the parent.
        bool HandlePinch(const UCEvent& event);
        // The item whose tile is at, or nearest to, a content point; -1 for none.
        int  NearestItemTo(const Point2Di& contentPoint) const;
        const TileLayout* TileOfItem(int itemIndex) const;

        void OpenItemContextMenu(size_t itemIndex, const Point2Di& localPoint);
        void TriggerAction(int actionIndex, size_t itemIndex);
        void ToggleSelection(size_t itemIndex);
        void FinishDrag();
        void StartDragSelection(int item, const Point2Di& localPoint);
        void ExtendDragSelection(int toItem);
        void DragSelectionTick();
        void StopDragSelection();

        // ===== PICTURES SAVED OVER =====
        // The still images the paint in progress drew (DrawImageInRect) and
        // the version of each file drawn, handed to imageFileWatch when it
        // ends: a worker checks those files, and a picture saved over is
        // dropped from the image cache and the album repaints with what the
        // file holds now. Never a stat here on the paint path. Declared last
        // so it is destroyed first: its worker is joined before any other
        // member goes.
        std::vector<UltraCanvasImageFileWatch::DrawnImage> drawnImages;

        // ===== PICTURES DECODED IN THE BACKGROUND =====
        // config.decodeInBackground. What the paint in progress misses is
        // collected and handed over when it ends.
        std::unique_ptr<UltraCanvasPictureDecodeQueue> decoder;
        std::vector<UltraCanvasPictureDecodeQueue::Request> wantedPictures;
        double pixelScale = 0.0;       // while painting so: the screen's pixels in a unit; else 0
        int lastPaintedOffset = 0;     // which way the album was scrolled last
        bool scrolledBack = false;
        // On whole pixels of the screen while pixelScale is set, else as it is.
        Rect2Dd OnPixels(const Rect2Di& rect) const;
        float PictureZoom() const;
        UltraCanvasPictureDecodeQueue::Request PictureRequest(const AlbumItem& item, const std::string& path,
                                                              const Rect2Di& rect, float zoom) const;
        // True when the tile is painted, false where its file cannot be read.
        bool DrawDecodedPicture(IRenderContext* ctx, const AlbumItem& item, const std::string& path,
                                const Rect2Di& rect, float zoom);
        void DrawQuietTile(IRenderContext* ctx, const Rect2Di& rect);
        void AskForSharperThumbnail(const AlbumItem& item, const Rect2Di& rect);
        UltraCanvasImageFileWatch imageFileWatch{[this]() {
            // A new picture can have a new shape, which the aspect-driven
            // layouts (Justified / Masonry) are built from.
            if (decoder) decoder->Clear();
            InvalidateAlbumLayout();
            RequestRedraw();
        }};
    };

    // ===== FACTORY =====
    inline std::shared_ptr<UltraCanvasAlbum> CreateAlbum(
            const std::string& identifier, float x, float y, float w, float h) {
        return std::make_shared<UltraCanvasAlbum>(identifier, x, y, w, h);
    }


    // The element in the element registry (UltraCanvasElementPlugins.h) as
    // "album" (category Widget): compiled into the core by default, or the
    // ultracanvas-widget-album runtime module when ULTRACANVAS_WIDGETS leaves
    // Album out.
    struct UCElementDescriptor;
    UCElementDescriptor MakeAlbumDescriptor();
    void RegisterAlbumElement();

} // namespace UltraCanvas
