// Apps/DemoApp/UltraCanvasAlbumExamples.cpp
// Demonstration of UltraCanvasAlbum: layout designs, image-fit modes, action-icon
// display options and visitor / user-edit / admin modes for a mixed photo / video
// / music album.
// Version: 2.20.0 - "Phone view": photos, videos and music under headers, the
//                  fast-scroll handle, hold and drag to select
// Version: 2.19.1 - the video, audio and media windows open over the demo's window, on its monitor
// Version: 2.19.0 - the shared page look (UltraCanvasDemoPageKit): the album and
//                  its status in a card that fills the area, the options in a card
//                  below; option rows wrap, labels and buttons grow with their text
// Version: 2.18.0
// Last Modified: 2026-12-22
// V2.18.0: Video tile covers now come from the album widget itself
//   (AlbumConfig::videoPosterFrames, on by default), which extracts a poster
//   frame in the background and caches it in memory. The example no longer
//   writes a .qoi poster next to the clip: that cannot work when the media is
//   read-only, which is exactly the case inside a code-signed macOS .app
//   bundle — the reason video tiles showed only the placeholder there. It also
//   no longer blocks building the page on a synchronous decode per clip.
// V2.17.0: Selectable viewer for opening tiles — a "Viewer" option row picks
//   between the Mini viewer (the compact per-kind windows implemented here:
//   photo lightbox, video window with info bar, small audio transport window)
//   and the comprehensive UltraCanvasMediaViewer widget in its own window
//   (toolbar, folder navigation, slideshow, zoom / rotate / adjust, info bar),
//   which classifies the file kind itself. Mini stays the default.
// V2.16.0: Hover animation preview enabled (AlbumConfig::animationHoverPreview)
//   — resting the cursor on the "Charlie Chaplin run" GIF tile for ~0.4s plays
//   the animation in place of its static first frame (same dwell / duration
//   knobs as the video hover preview), reverting when it ends or the cursor
//   leaves.
// V2.15.1: Fixed a crash opening the Album demo — the first seed (Charlie
//   Chaplin GIF) omits the link field, so it was value-initialized to nullptr
//   and assigning it into AlbumItem::link (std::string) called strlen(nullptr).
//   The seed loop now null-guards the const char* -> std::string assignments.
// V2.15.0: The video player window now shows an info bar under the video
//   surface with the clip's title and its source link (clickable — opens in the
//   system browser), and the Lola Lexy tile's link line reads
//   "youtube.com/LolaLexy".
// V2.14.0: Reworked the seed media list — the album now leads with an animated
//   GIF tile ("Charlie Chaplin run", media/images/charlie-chaplin-run.gif) that
//   plays in the photo lightbox, and the placeholder tiles "Brand Reel",
//   "Chill Beats" and "Roadtrip" were removed.
// V2.13.0: Hover video preview enabled (AlbumConfig::videoHoverPreview) —
//   resting the cursor on a video tile for ~0.4s plays a ~6s muted inline
//   preview of the clip in place of its poster frame.
// V2.12.1: Media-window close fixes — the video / audio player windows now stop
//   playback via onWindowClosed however they are closed (title-bar close button
//   included; previously only ESC was handled, so the viewer's retained
//   shared_ptr kept the closed window's pipeline playing audio forever) and the
//   viewer's window reference is released so the window is actually destroyed.
// V2.12.0: Album-page polish — Masonry is now the default layout (its button
//   starts highlighted); a single click on a tile opens it (photo lightbox /
//   video / audio player) instead of needing a double-click; and clicking a
//   tile's subtitle link now opens it in the system browser (OpenURL) rather
//   than only reporting it in the status line.
// V2.11.0: Music tiles now play — a double-click (or the Play icon, now also
//   drawn on music tiles) opens a small window with audio transport controls
//   (UltraCanvasAudioPlayerElement: play / pause / stop, seek bar, volume).
// V2.10.0: Tile 5 is now a real bundled audio track
//   (media/audios/the_mountain-cinematic-489998.mp3) with a Pixabay artist
//   credit on its caption link; the required Pixabay attribution is kept as a
//   "Media credits" comment by the seed table. The seed table gained an
//   isAudioFile flag (mediaPath under media/audios/, music-placeholder cover).
// V2.9.0: Refreshed the sample media — tile 3 is now a real bundled clip
//   (media/videos/Video A more competition.mp4), tile 6 is the YouTube clip
//   (moved inline from the old trailing entry), and tiles 7 / 11 use new images.
//   The seed table can now carry a real video file (poster extracted) and a link
//   icon, so every tile — including the videos — is built in one ordered loop.
// V2.8.0: Video tiles now play in their own window — a "Play" action icon (video
//   only) and a double-click both open the clip in a UltraCanvasVideoPlayerElement
//   window. Control buttons are more compact and the header is shorter so the
//   album gets enough vertical room to show two full grid rows.
// V2.7.0: The video tile now extracts a poster frame via SaveVideoThumbnail
//   (cached as a QOI) for its cover when the UltraCanvasVideoThumbnail module is
//   present; otherwise it falls back to the video placeholder.
// V2.6.0: Added a YouTube video tile (media/videos/Lola Lexy - No kings.mp4)
//   whose second row links to YouTube, preceded by a YouTube icon
//   (AlbumItem::linkIconPath + media/icons/youtube.svg).
// V2.5.0: Compact action icons (actionButtonSize 20) and an "Icon bg" option
//   row (round / square / rounded-square) exercising AlbumActionIconBackground.
// V2.4.0: Photo tiles now show their source on the second caption row as a
//   clickable link (blue + underline); clicking it fires onLinkClicked rather
//   than selecting the tile. Added "Icon corner" (8 image / text-block anchors)
//   and "Image corners" (square / rounded) option rows to exercise the new
//   AlbumActionAnchor and imageCornerRadius config.
// V2.3.0: Option buttons are now radio groups that highlight the active choice
//   (gold border + warm fill), matching the slideshow example, so the page
//   always shows which album options are currently selected.
// V2.2.0: Added a photo-only "View full size" action (and double-click) that
//   opens the image in a lightbox window with a related-text panel (title,
//   subtitle and a longer per-photo description).
// V2.1.0: Action icons use SVG art (edit / add_text / delete) with hover
//   tooltips; option labels dropped the trailing ":" and are vertically
//   centred; the image-fit "Crop" button is plain and a "Crop focus" row was
//   added that activates only under the Crop / Zoom fits.
// V2.0.0: Rebuilt with a Flex-column layout (per the project layout guideline)
//   instead of a fixed 1000x990 absolutely-positioned root. The header and the
//   control rows are pinned; the album grows to fill the remaining space and
//   scrolls its own tiles internally. This removes the spurious horizontal
//   scrollbar and stops the whole example scrolling as one block.
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasAlbum.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasAudioPlayerElement.h"
#include "UltraCanvasImageViewer.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasUtils.h"     // OpenURL — open a subtitle link in the browser
#include <algorithm>
#include <sstream>
#include <vector>

namespace UltraCanvas {

    namespace {
        // A plain flex layout wrapper that must never scroll itself (the video
        // window's info bar). Disabling scrollbars keeps it from ever showing a
        // (spurious) scrollbar of its own.
        std::shared_ptr<UltraCanvasContainer> MakeLayoutBox(const std::string& id) {
            auto c = std::make_shared<UltraCanvasContainer>(id);
            ContainerStyle st;
            st.autoShowScrollbars           = false;
            st.forceShowVerticalScrollbar   = false;
            st.forceShowHorizontalScrollbar = false;
            c->SetContainerStyle(st);
            return c;
        }

        // A horizontal control line that wraps when the window is narrow or
        // the texts are long.
        std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id) {
            auto row = DemoKit::CreateRow(id, 6);
            row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
            return row;
        }

        // A floor, not a size: the element keeps at least `width` (so the
        // option rows line up) and grows when its text needs more.
        void SetMinWidth(UltraCanvasUIElement& element, int width) {
            CSSLayout::BoxConstraints limits = element.boxConstraints.value_or(CSSLayout::BoxConstraints{});
            limits.minWidth = CSSLayout::Dimension::Px(static_cast<float>(width));
            element.boxConstraints = limits;
        }

        // Paint an option button in its normal or selected state. Mirrors the
        // slideshow example: the active choice gets a gold border + warm fill so
        // the page always shows which option is currently applied.
        inline void StyleOptionButton(UltraCanvasButton* b, bool selected) {
            const Color baseBg(255, 255, 255, 255);
            const Color selBg(246, 214, 158, 255);     // warm highlight
            const Color baseBorder(0, 0, 0, 77);
            const Color selBorder(201, 143, 46, 255);  // #C98F2E gold
            const Color text(40, 40, 40, 255);
            b->SetColors(selected ? selBg : baseBg, selBg);
            b->SetTextColors(text);
            b->SetBorder(selected ? 2.0f : 1.0f, selected ? selBorder : baseBorder);
        }

        // Append a bold label followed by a radio row of buttons into
        // `row`. onPick(i) fires for button i; clicking a button highlights it and
        // clears its siblings, so the row always reflects the current selection.
        // `selectedIndex` marks the initially-active button (-1 = none). Returns
        // the created buttons so callers can enable / disable them.
        template <typename Fn>
        std::vector<std::shared_ptr<UltraCanvasButton>> AppendLabeledButtons(
                                  const std::shared_ptr<UltraCanvasContainer>& row,
                                  const std::string& idPrefix, const std::string& labelText,
                                  int labelW, int btnW, int btnH,
                                  const std::vector<std::string>& labels, Fn onPick,
                                  int selectedIndex = -1) {
            auto lbl = DemoKit::CreateText(idPrefix + "lbl", labelText);
            lbl->SetFontWeight(FontWeight::Bold);
            SetMinWidth(*lbl, labelW);
            DemoKit::Add(row, lbl);

            // Shared list of the row's buttons so a click can restyle siblings.
            auto group = std::make_shared<std::vector<UltraCanvasButton*>>();
            std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
            for (size_t i = 0; i < labels.size(); ++i) {
                auto b = std::make_shared<UltraCanvasButton>(
                        idPrefix + std::to_string(i), 0, 0, btnW, btnH, labels[i]);
                b->SetFontSize(11);
                b->SetCornerRadius(4.0f);
                b->size.width = CSSLayout::Dimension::Auto();
                SetMinWidth(*b, btnW);
                StyleOptionButton(b.get(), static_cast<int>(i) == selectedIndex);
                int idx = static_cast<int>(i);
                auto* raw = b.get();
                b->SetOnClick([idx, onPick, group, raw]() {
                    for (auto* gb : *group) StyleOptionButton(gb, gb == raw);
                    onPick(idx);
                });
                DemoKit::Add(row, b);
                group->push_back(raw);
                buttons.push_back(b);
            }
            return buttons;
        }

        // A lightbox-style viewer: opens the photo at full size in its own window
        // with a related-text panel (title, subtitle and the longer description),
        // zoomable with the wheel and pannable by dragging. Backed by the shared
        // UltraCanvasImageViewer so the Album and the markdown renderer use one
        // implementation. One instance reuses its window across opens.
        class AlbumPhotoViewer {
        public:
            // Which viewer implementation opens a clicked tile:
            //   Mini  — the compact per-kind windows implemented below (photo
            //           lightbox, video window with info bar, small audio
            //           transport window).
            //   Media — the comprehensive UltraCanvasMediaViewer widget in its
            //           own window (toolbar, folder navigation, slideshow,
            //           zoom / rotate / adjust, info bar); it classifies the
            //           file kind itself, so all three media types route to it.
            enum class ViewerKind { Mini, Media };
            void SetViewerKind(ViewerKind k) { viewerKind = k; }
            ViewerKind GetViewerKind() const { return viewerKind; }

            void Show(const AlbumItem& item, UltraCanvasWindowBase* host = nullptr) {
                if (viewerKind == ViewerKind::Media) { ShowInMediaViewer(item); return; }
                ImageViewerInfo info;
                info.title       = item.title;
                info.subtitle    = item.subtitle;
                info.description = item.description.empty()
                        ? Tr("No additional description for this photo.")
                        : item.description;
                // A dark canvas keeps the gallery look for opaque photos (matches
                // the window chrome); the markdown viewer uses a white canvas for
                // diagrams that rely on transparency.
                viewer.Show(item.mediaPath.empty() ? item.thumbnailPath : item.mediaPath,
                            info, host, Color(22, 22, 26, 255));
            }

            // Play a video item in its own window: a video-player element fills
            // the window and starts playing immediately. Reuses the single shared
            // window (closing any open photo / video view first).
            void ShowVideo(const AlbumItem& item) {
                if (viewerKind == ViewerKind::Media) { ShowInMediaViewer(item); return; }
                if (window) {
                    window->Close();
                    window.reset();
                }

                WindowConfig cfg;
                cfg.title     = item.title.empty() ? Tr("Video") : item.title;
                cfg.width     = 960;
                cfg.height    = 648;   // 600px video surface + the info bar below
                cfg.type      = WindowType::Standard;
                cfg.resizable = true;
                window = CreateWindow(cfg);
                if (!window) return;
                window->CenterOnActiveWindow();   // over the demo's window, on its monitor
                window->SetBackgroundColor(Color(0, 0, 0, 255));
                window->layout.SetFlexColumn()
                              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

                auto player = CreateVideoPlayer("AlbumVideoPlayer", 0, 0, 0, 0);
                player->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                                  .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                const std::string path =
                        item.mediaPath.empty() ? item.thumbnailPath : item.mediaPath;
                player->LoadFromFile(path);
                window->AddChild(player);

                // Info bar under the video surface (YouTube-style): the clip's
                // title and, when the item carries one, its source link —
                // clicking the link opens it in the system browser.
                auto infoBar = MakeLayoutBox("VideoInfoBar");
                infoBar->layout.SetFlexColumn().SetFlexGap(2)
                               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
                infoBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                                   .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                infoBar->SetPadding(8, 14, 10, 14);

                auto titleLbl = std::make_shared<UltraCanvasLabel>("VideoTitle", 0, 0, 0, 22);
                titleLbl->SetText(item.title.empty() ? Tr("Video") : item.title);
                titleLbl->SetFontSize(15);
                titleLbl->SetFontWeight(FontWeight::Bold);
                titleLbl->SetTextColor(Color(235, 235, 235, 255));
                titleLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                infoBar->AddChild(titleLbl);

                if (!item.link.empty()) {
                    auto linkLbl = std::make_shared<UltraCanvasLabel>("VideoLink", 0, 0, 0, 16);
                    linkLbl->SetText(item.link);
                    linkLbl->SetFontSize(11);
                    linkLbl->SetTextColor(Color(102, 178, 255, 255));  // link blue on black
                    linkLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                    const std::string url = item.link;
                    linkLbl->onClick = [url]() { OpenURL(url); };   // hand cursor comes with onClick
                    infoBar->AddChild(linkLbl);
                }
                window->AddChild(infoBar);

                // ESC closes the viewer.
                window->eventCallback = [this](const UCEvent& event) {
                    if (event.type == UCEventType::KeyUp &&
                        event.virtualKey == UCKeys::Escape) {
                        if (window) window->Close();
                        return true;
                    }
                    return false;
                };

                // Stop playback whenever the window closes — the title-bar
                // close button included, which never runs our ESC handler.
                // Without this the shared_ptr held here keeps the closed
                // window (and the player in it) alive, so the decode pipeline
                // keeps playing audio with no window on screen. Dropping our
                // reference lets the application destroy the window and tear
                // the pipeline down.
                std::weak_ptr<UltraCanvasVideoPlayerElement> weakPlayer = player;
                window->onWindowClosed = [this, weakPlayer]() {
                    if (auto p = weakPlayer.lock()) p->Stop();
                    window.reset();
                };

                window->Show();
                // Start playback once the window is realized so the player's
                // frame timer runs against a live window.
                player->Play();
            }

            // Play a music item in a small window with transport controls (an
            // UltraCanvasAudioPlayerElement: play / pause / stop, a seek bar with
            // time labels and a volume slider). Reuses the single shared window.
            void ShowAudio(const AlbumItem& item) {
                if (viewerKind == ViewerKind::Media) { ShowInMediaViewer(item); return; }
                if (window) {
                    window->Close();
                    window.reset();
                }

                WindowConfig cfg;
                cfg.title     = item.title.empty() ? Tr("Audio") : item.title;
                cfg.width     = 460;
                cfg.height    = 168;
                cfg.type      = WindowType::Standard;
                cfg.resizable = true;
                window = CreateWindow(cfg);
                if (!window) return;
                window->CenterOnActiveWindow();   // over the demo's window, on its monitor
                window->SetBackgroundColor(DemoKit::Themed(Color(245, 245, 247, 255)));
                window->layout.SetFlexColumn().SetFlexGap(8)
                              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
                window->SetPadding(16, 18, 16, 18);

                auto titleLbl = std::make_shared<UltraCanvasLabel>("AudioTitle", 0, 0, 0, 24);
                titleLbl->SetText(item.title.empty() ? Tr("Audio") : item.title);
                titleLbl->SetFontSize(16);
                titleLbl->SetFontWeight(FontWeight::Bold);
                titleLbl->SetTextColor(DemoKit::Themed(Color(30, 30, 40, 255)));
                titleLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                window->AddChild(titleLbl);

                if (!item.subtitle.empty()) {
                    auto subLbl = std::make_shared<UltraCanvasLabel>("AudioSubtitle", 0, 0, 0, 16);
                    subLbl->SetText(item.subtitle);
                    subLbl->SetFontSize(11);
                    subLbl->SetTextColor(DemoKit::Themed(Color(110, 110, 110, 255)));
                    subLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                    window->AddChild(subLbl);
                }

                auto player = CreateAudioPlayer("AlbumAudioPlayer", 0, 0, 0, 56);
                player->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                                  .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                const std::string path =
                        item.mediaPath.empty() ? item.thumbnailPath : item.mediaPath;
                player->LoadFromFile(path);
                player->SetTrackTitle(item.title);
                window->AddChild(player);

                // ESC closes the viewer.
                window->eventCallback = [this](const UCEvent& event) {
                    if (event.type == UCEventType::KeyUp &&
                        event.virtualKey == UCKeys::Escape) {
                        if (window) window->Close();
                        return true;
                    }
                    return false;
                };

                // Same close-time cleanup as the video window: stop playback
                // and release our reference however the window was closed.
                std::weak_ptr<UltraCanvasAudioPlayerElement> weakPlayer = player;
                window->onWindowClosed = [this, weakPlayer]() {
                    if (auto p = weakPlayer.lock()) p->Stop();
                    window.reset();
                };

                window->Show();
                player->Play();
            }

            // Open the item in the full UltraCanvasMediaViewer in its own
            // window: toolbar, next/previous over the rest of the file's
            // folder, slideshow, zoom / rotate / mirror / colour adjustments
            // and the info bar. The viewer classifies the file itself, so
            // photos, videos and music all route through here when the Media
            // viewer is selected. Reuses the single shared window.
            void ShowInMediaViewer(const AlbumItem& item) {
                if (window) {
                    window->Close();
                    window.reset();
                }

                const std::string path =
                        item.mediaPath.empty() ? item.thumbnailPath : item.mediaPath;
                if (path.empty()) return;

                WindowConfig cfg;
                cfg.title     = item.title.empty() ? Tr("Media viewer") : item.title;
                cfg.width     = 960;
                cfg.height    = 720;
                cfg.type      = WindowType::Standard;
                cfg.resizable = true;
                window = CreateWindow(cfg);
                if (!window) return;
                window->CenterOnActiveWindow();   // over the demo's window, on its monitor
                window->SetBackgroundColor(Color(24, 24, 28, 255));
                window->layout.SetFlexColumn()
                              .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

                auto mv = CreateMediaViewer("AlbumMediaViewer", 0, 0, 0, 0);
                mv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                mv->OpenFile(path);   // shows the file, browses its folder
                window->AddChild(mv);

                // ESC closes the viewer (matching the mini viewer windows).
                window->eventCallback = [this](const UCEvent& event) {
                    if (event.type == UCEventType::KeyUp &&
                        event.virtualKey == UCKeys::Escape) {
                        if (window) window->Close();
                        return true;
                    }
                    return false;
                };

                // Release our reference however the window is closed so the
                // application can destroy it; destroying the media viewer
                // tears its audio / video pipeline down with it.
                window->onWindowClosed = [this]() { window.reset(); };

                window->Show();
            }

        private:
            ViewerKind viewerKind = ViewerKind::Mini;
            UltraCanvasImageViewer viewer;
            std::shared_ptr<UltraCanvasWindow> window;
        };
    } // namespace

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateAlbumExamples() {
        auto page = DemoKit::CreatePage("AlbumExamples",
                Tr("UltraCanvas Album — photo / video / music gallery with selectable designs"),
                Tr("Switch the design with the buttons below. Click a photo to view it "
                "full size, or a video / track to play it (or use the View / Play icon)."));
        // The album scrolls its own tiles: the page is the area's height, the
        // album card takes what the options leave.
        page->SetFillsArea(true);

        auto albumCard = DemoKit::CreateCard("AlbumCard");
        DemoKit::Add(page, albumCard, 1);

        // ===== The album itself (grows to fill, scrolls internally) =====
        // No explicit size — flex sizes it. An explicit w/h would override the
        // flex-grow / align-self: stretch the card gives it.
        auto album = CreateAlbum("media-album", 0, 0, 0, 0);

        AlbumConfig cfg;
        cfg.layout        = AlbumLayout::Masonry;
        cfg.mode          = AlbumMode::Display;
        cfg.sizingMode    = AlbumSizingMode::ItemsPerRow;
        cfg.itemsPerRow   = 4;
        // On a touch screen two fingers change it, over the counts the
        // "Per row" buttons offer.
        cfg.pinchItemsPerRow    = true;
        cfg.pinchMinItemsPerRow = 3;
        cfg.pinchMaxItemsPerRow = 6;
        cfg.gap           = 8;
        cfg.outerPadding  = 10;
        cfg.imageDisplay  = AlbumImageDisplay::Crop;
        cfg.actionDisplay = AlbumActionDisplay::OnHover;
        cfg.actionButtonSize = 20.0f;   // compact action icons (default is 28)
        cfg.actionIconBackground = AlbumActionIconBackground::Round;
        cfg.captionPlacement = AlbumCaptionPlacement::BelowImage;
        cfg.showMediaBadges  = true;
        cfg.dropShadow    = true;
        cfg.cornerRadius  = 6.0f;
        cfg.hoverZoom     = true;
        // Rest the cursor on a video tile for ~0.4s and a short muted preview
        // of the clip plays in place of its poster frame, then reverts. The
        // same dwell / duration applies to animated-image tiles (the Charlie
        // Chaplin GIF): hovering plays the animation in place of its first
        // frame.
        cfg.videoHoverPreview       = true;
        cfg.animationHoverPreview   = true;
        cfg.hoverPreviewDurationSec = 6.0f;
        album->SetConfig(cfg);

        // Build a mixed media list from images that ship in media/images.
        const std::string mediaRoot = NormalizePath(GetResourcesDir() + "media/images/");
        struct Seed {
            const char* file; std::string title; std::string subtitle;
            AlbumMediaType type; bool featured; std::string description;
            const char* link;      // when set, the subtitle row is a clickable link
            const char* linkIcon;  // optional icon (under media/icons/) before the link
            bool isVideoFile;      // true: `file` is a real clip under media/videos/
                                   // (its mediaPath plays, and a poster frame is
                                   // extracted for the tile cover)
            bool isAudioFile;      // true: `file` is a real track under media/audios/
                                   // (its mediaPath is the audio; the tile shows the
                                   // music placeholder as its cover)
        };
        // Media credits (Pixabay Content License — attribution kept here):
        //   Tile 5 audio — media/audios/the_mountain-cinematic-489998.mp3:
        //   Music by <a href="https://pixabay.com/users/the_mountain-3616498/?utm_source=link-attribution&utm_medium=referral&utm_campaign=music&utm_content=489998">Dmitrii Kolesnikov</a> from <a href="https://pixabay.com/music//?utm_source=link-attribution&utm_medium=referral&utm_campaign=music&utm_content=489998">Pixabay</a>
        // Photo tiles carry a source domain on the second row, shown as a link
        // (matching a search-results / gallery "image · source" layout); video /
        // music tiles keep a plain metadata subtitle with no link.
        const Seed seeds[] = {
            { "artist.jpg",    Tr("Artist"),  "portrait.example",  AlbumMediaType::Photo, true,
                    Tr("Artist"), "" },
            { "charlie-chaplin-run.gif", Tr("Charlie Chaplin run"),
              "Easy Street (1917) | Charlie Chaplin The Policeman [Original]",
              AlbumMediaType::Photo, false,
              Tr("Charlie Chaplin and a fellow citizen sprint down Easy Street with "
              "the law in pursuit \xE2\x80\x94 an animated GIF from the 1917 silent "
              "classic. Open the tile to watch it play in the lightbox.") },
            { "UOS phone.jpg",   Tr("UltraOS phone"),    "ultraos.eu",          AlbumMediaType::Photo, false,
              Tr("UltraOS running on a phone \xE2\x80\x94 the UltraCanvas UI stack on a "
              "handheld form factor."), "https://www.ultraos.eu" },
            { "portrait.jpg",    Tr("Studio Portrait"),  "studioshots.example", AlbumMediaType::Photo, false,
              Tr("A classic studio headshot taken with a fast 50mm lens and a single "
              "softbox to camera-left for soft, directional light."),
              "https://studioshots.example/portrait" },
            { "Video A more competition.mp4", Tr("Competition"), Tr("Video"), AlbumMediaType::Video, false,
              Tr("A short competition clip bundled in media/videos."), "", "", true },
            { "ship.jpg",        Tr("Harbour"),          "harbourlife.example", AlbumMediaType::Photo, false,
              Tr("Boats resting in the harbour during the golden hour, the warm light "
              "reflecting off the still water."), "https://harbourlife.example/golden-hour" },
            { "the_mountain-cinematic-489998.mp3", "The Mountain", TrF("Music by {0} · {1}", "Dmitrii Kolesnikov", "Pixabay"),
              AlbumMediaType::Music, false,
              TrF("Cinematic track \"{0}\". Music by {1} from {2}.", "The Mountain", "Dmitrii Kolesnikov", "Pixabay"),
              "https://pixabay.com/users/the_mountain-3616498/?utm_source=link-attribution&utm_medium=referral&utm_campaign=music&utm_content=489998",
              "", false, true },
            { "Lola Lexy - No kings.mp4", "Lola Lexy - No kings", "youtube.com/LolaLexy", AlbumMediaType::Video, false,
              Tr("Linked from YouTube."), "https://www.youtube.com/watch?v=Tl15Os47lG0", "youtube.svg", true },
            { "freepicOIP-3521821688.jpg", Tr("Game Night"),  "boardgames.example",  AlbumMediaType::Photo, false,
              Tr("Coloured dice mid-roll on game night — a quick macro grab to freeze "
              "the action on the table."), "https://boardgames.example/game-night" },
            { "3d-boxes.png",    Tr("Renders"),          "blenderhub.example",  AlbumMediaType::Photo, false,
              Tr("A set of stacked 3D boxes rendered in Blender to test material and "
              "lighting setups."), "https://blenderhub.example/renders" },
            { "fantasycutemonster.jpg",    Tr("Fantasy cute monster"),  "renders.example",          AlbumMediaType::Photo, false,
                    Tr("Fantasy cute monster"), "" },
            { "testcard_rgba.qoi", Tr("Field Notes"),    "filmdiary.example",   AlbumMediaType::Photo, false,
              Tr("Scanned 35mm film frame from a walk in the field — grainy, warm and "
              "full of character."), "https://filmdiary.example/field-notes" },
        };
        // Video tiles backed by a real clip (Seed::isVideoFile) just point
        // mediaPath at media/videos: the album extracts their cover from the clip
        // itself in the background (AlbumConfig::videoPosterFrames) and caches it
        // in memory, so nothing has to be written next to read-only media — the
        // tile shows the built-in video placeholder only until the frame lands,
        // or when no video backend is available. A double-click (or the Play
        // icon) plays them.
        for (const auto& s : seeds) {
            AlbumItem it;
            if (s.isVideoFile) {
                it.mediaPath = NormalizePath(GetResourcesDir() + "media/videos/" + s.file);
            } else if (s.isAudioFile) {
                it.mediaPath = NormalizePath(GetResourcesDir() + "media/audios/" + s.file);
            } else {
                it.mediaPath = mediaRoot + s.file;
            }
            // Seeds may omit any of these const char* fields; per aggregate
            // initialization the missing ones are value-initialized to nullptr,
            // and assigning a null const char* into a std::string would call
            // strlen(nullptr). Guard each one, leaving the member empty when null.
            it.title = s.title;
            it.subtitle = s.subtitle;
            it.description = s.description;
            it.mediaType = s.type;
            it.featured = s.featured;
            if (s.link)        it.link = s.link;
            if (s.linkIcon && *s.linkIcon) {
                it.linkIconPath = NormalizePath(GetResourcesDir() + "media/icons/" + s.linkIcon);
            }
            album->AddItem(it);
        }

        auto* albumPtr = album.get();
        DemoKit::Add(albumCard, album, 1);

        // ===== Status (pinned) =====
        auto status = DemoKit::AddCaption(albumCard, "AlbumStatus",
                Tr("Mode: Display · Layout: Masonry · click a tile to open, hover for actions"));
        auto* statusPtr = status.get();

        // ===== Actions (gated per mode) =====
        // Each action carries an SVG icon (drawn on the overlay button and in the
        // context menu) and a label that doubles as the icon's hover tooltip.
        const std::string iconRoot = NormalizePath(GetResourcesDir() + "media/icons/");

        // Shared media viewer used by the "View" / "Play" actions and double-click:
        // photos open full size in a lightbox, videos play in their own window and
        // music opens a small window with audio transport controls.
        auto viewer = std::make_shared<AlbumPhotoViewer>();
        auto openMedia = [albumPtr, statusPtr, viewer](size_t i) {
            const AlbumItem& it = albumPtr->GetItems()[i];
            if (it.mediaType == AlbumMediaType::Video) {
                statusPtr->SetText(TrF("Playing video: {0}", it.title));
                viewer->ShowVideo(it);
                return;
            }
            if (it.mediaType == AlbumMediaType::Music) {
                statusPtr->SetText(TrF("Playing audio: {0}", it.title));
                viewer->ShowAudio(it);
                return;
            }
            statusPtr->SetText(TrF("View full size: {0}", it.title));
            viewer->Show(it, albumPtr->GetWindow());
        };

        // "View full size" — photos only (gated by media type, so the icon is not
        // drawn on video / music tiles) and available in every mode.
        AlbumAction view;
        view.id = "view"; view.label = Tr("View full size");
        view.iconPath = iconRoot + "view.svg";
        view.mediaTypes = { AlbumMediaType::Photo };
        view.inDisplay = true; view.inUserEdit = true; view.inAdmin = true;
        view.onTrigger = openMedia;
        album->AddAction(view);

        // "Play" — video / music tiles (gated by media type, so the play icon is
        // not drawn on photos), available in every mode. Clicking it opens the clip
        // in its own player window — a video surface for video, a small transport
        // window for audio — the same path as a double-click on the tile.
        AlbumAction play;
        play.id = "play"; play.label = Tr("Play");
        play.iconPath = iconRoot + "play.svg";
        play.mediaTypes = { AlbumMediaType::Video, AlbumMediaType::Music };
        play.inDisplay = true; play.inUserEdit = true; play.inAdmin = true;
        play.onTrigger = openMedia;
        album->AddAction(play);

        AlbumAction comment;
        comment.id = "comment"; comment.label = Tr("Add comment");
        comment.iconPath = iconRoot + "add_text.svg";
        comment.inDisplay = true; comment.inUserEdit = true; comment.inAdmin = true;
        AlbumAction edit;
        edit.id = "edit"; edit.label = Tr("Edit");
        edit.iconPath = iconRoot + "edit.svg";
        edit.inDisplay = false; edit.inUserEdit = true; edit.inAdmin = true;  // hidden from visitors
        AlbumAction del;
        del.id = "delete"; del.label = Tr("Delete");
        del.iconPath = iconRoot + "delete.svg";
        del.inDisplay = false; del.inUserEdit = true; del.inAdmin = true;     // hidden from visitors

        comment.onTrigger = [albumPtr, statusPtr](size_t i) {
            statusPtr->SetText(TrF("Add comment: {0}", albumPtr->GetItems()[i].title));
        };
        edit.onTrigger = [albumPtr, statusPtr](size_t i) {
            statusPtr->SetText(TrF("Edit: {0}", albumPtr->GetItems()[i].title));
        };
        del.onTrigger = [albumPtr, statusPtr](size_t i) {
            statusPtr->SetText(TrF("Deleted: {0}", albumPtr->GetItems()[i].title));
            albumPtr->RemoveItem(i);
        };
        album->AddAction(comment);
        album->AddAction(edit);
        album->AddAction(del);

        // Clicking the second-row source link (blue, underlined) opens it in the
        // system browser rather than selecting / opening the tile.
        album->onLinkClicked = [albumPtr, statusPtr](size_t i) {
            const AlbumItem& it = albumPtr->GetItems()[i];
            if (it.link.empty()) return;
            statusPtr->SetText(TrF("Opening link: {0}", it.link));
            OpenURL(it.link);
        };

        // A single click on a tile opens the media viewer (photo lightbox / video
        // / audio player) — see openMedia. onItemActivated (double-click) is left
        // unset: the first click of a double-click already opens the item, so
        // wiring it too would needlessly tear down and re-open the popup window.
        album->onItemClicked = openMedia;
        album->onItemsReordered = [statusPtr](size_t from, size_t to) {
            statusPtr->SetText(TrF("Reordered item {0} -> {1}", from, to));
        };

        // ===== Controls (pinned) =====
        auto controls = DemoKit::AddCard(page, "AlbumControls");

        const int kLabelW = 85;
        // Compact control buttons so the album gets more vertical room (two full
        // rows of the default grid are visible without scrolling).
        const int kBtnH = 24;

        // ----- Layout picker -----
        const AlbumLayout layoutVals[] = {
            AlbumLayout::UniformGrid, AlbumLayout::Justified, AlbumLayout::Masonry,
            AlbumLayout::Mosaic, AlbumLayout::Filmstrip, AlbumLayout::Cards
        };
        auto layoutRow = MakeRow("album_layout_row");
        AppendLabeledButtons(layoutRow, "album_layout_", Tr("Layout"), kLabelW, 110, kBtnH,
                      {Tr("Uniform Grid"), Tr("Justified"), Tr("Masonry"), Tr("Mosaic"), Tr("Filmstrip"), Tr("Cards")},
                      [albumPtr, statusPtr, layoutVals](int i) {
                          albumPtr->SetLayout(layoutVals[i]);
                          const std::string names[] = {Tr("Uniform Grid"), Tr("Justified"), Tr("Masonry"),
                                                       Tr("Mosaic"), Tr("Filmstrip"), Tr("Cards")};
                          statusPtr->SetText(TrF("Layout: {0}", names[i]));
                      }, 2);  // Masonry is the default
        DemoKit::Add(controls, layoutRow);

        // ----- Crop-focus picker (built first so the image-fit callback can
        //       enable / disable it). The focus point only has a visible effect
        //       under the Crop / Zoom fits, so it is greyed out otherwise. -----
        auto focusRow = MakeRow("album_focus_row");
        auto focusBtns = AppendLabeledButtons(focusRow, "album_focus_", Tr("Crop focus"),
                      kLabelW, 110, kBtnH,
                      {Tr("Top-left"), Tr("Center"), Tr("Bottom-right")},
                      [albumPtr](int i) {
                          const Point2Df fv[] = {{0.0f, 0.0f}, {0.5f, 0.5f}, {1.0f, 1.0f}};
                          albumPtr->SetAllItemsFocus(fv[i]);
                      }, 1);  // Center is the default focus
        auto setFocusEnabled = [focusBtns](bool enabled) {
            for (auto& b : focusBtns) b->SetDisabled(!enabled);
        };

        // ----- Image-fit picker -----
        const AlbumImageDisplay fitVals[] = {
            AlbumImageDisplay::Crop, AlbumImageDisplay::Zoom,
            AlbumImageDisplay::Stretch, AlbumImageDisplay::Fit
        };
        auto fitRow = MakeRow("album_fit_row");
        AppendLabeledButtons(fitRow, "album_fit_", Tr("Image fit"), kLabelW, 110, kBtnH,
                      {Tr("Crop"), Tr("Zoom"), Tr("Stretch"), Tr("Fit")},
                      [albumPtr, fitVals, setFocusEnabled](int i) {
                          albumPtr->SetImageDisplay(fitVals[i]);
                          // Crop focus applies to the Crop (and Zoom) fits only.
                          setFocusEnabled(fitVals[i] == AlbumImageDisplay::Crop ||
                                          fitVals[i] == AlbumImageDisplay::Zoom);
                      }, 0);  // Crop is the default image fit
        DemoKit::Add(controls, fitRow);

        // Crop is the default image fit, so the focus picker starts enabled.
        setFocusEnabled(true);
        DemoKit::Add(controls, focusRow);

        // ----- Mode picker -----
        const AlbumMode modeVals[] = { AlbumMode::Display, AlbumMode::UserEdit, AlbumMode::Admin };
        auto modeRow = MakeRow("album_mode_row");
        AppendLabeledButtons(modeRow, "album_mode_", Tr("Mode"), kLabelW, 130, kBtnH,
                      {Tr("Visitor"), Tr("User"), Tr("Admin")},
                      [albumPtr, statusPtr, modeVals](int i) {
                          albumPtr->SetMode(modeVals[i]);
                          AlbumConfig c = albumPtr->GetConfig();
                          c.allowSelection = (modeVals[i] != AlbumMode::Display);
                          albumPtr->SetConfig(c);
                          const std::string names[] = {Tr("Display"), Tr("User edit"), Tr("Admin")};
                          statusPtr->SetText(i == 0
                                  ? TrF("Mode: {0} — view only", names[i])
                                  : TrF("Mode: {0} — drag to reorder, right-click for actions", names[i]));
                      }, 0);  // Display (visitor) is the default
        modeRow->AddSpacer(24);
        // Which viewer a clicked tile opens in: the compact per-kind Mini
        // viewer windows (photo lightbox / video window / audio transport) or
        // the comprehensive Media viewer widget (UltraCanvasMediaViewer).
        AppendLabeledButtons(modeRow, "album_viewer_", Tr("Viewer"), 56, 110, kBtnH,
                      {Tr("Mini viewer"), Tr("Media viewer")},
                      [viewer, statusPtr](int i) {
                          viewer->SetViewerKind(i == 0
                                  ? AlbumPhotoViewer::ViewerKind::Mini
                                  : AlbumPhotoViewer::ViewerKind::Media);
                          statusPtr->SetText(i == 0
                                  ? Tr("Viewer: Mini — photo lightbox, video window, audio transport")
                                  : Tr("Viewer: Media — full media viewer (browse folder, slideshow, "
                                    "zoom / rotate / adjust)"));
                      }, 0);  // Mini viewer is the default
        DemoKit::Add(controls, modeRow);

        // ----- Action-icon display picker -----
        auto actRow = MakeRow("album_act_row");
        AppendLabeledButtons(actRow, "album_act_", Tr("Show menu"), kLabelW, 130, kBtnH,
                      {Tr("Always"), Tr("On hover"), Tr("Menu (+icon)"), Tr("Menu (no icon)"), Tr("Hidden")},
                      [albumPtr](int i) {
                          AlbumConfig c = albumPtr->GetConfig();
                          switch (i) {
                              case 0: c.actionDisplay = AlbumActionDisplay::AlwaysVisible; break;
                              case 1: c.actionDisplay = AlbumActionDisplay::OnHover; break;
                              case 2: c.actionDisplay = AlbumActionDisplay::ContextMenu; c.showMenuIcon = true; break;
                              case 3: c.actionDisplay = AlbumActionDisplay::ContextMenu; c.showMenuIcon = false; break;
                              default: c.actionDisplay = AlbumActionDisplay::Hidden; break;
                          }
                          albumPtr->SetConfig(c);
                      }, 1);  // On hover is the default
        DemoKit::Add(controls, actRow);

        // ----- Action-icon corner picker (image vs caption text-block) -----
        const AlbumActionAnchor anchorVals[] = {
            AlbumActionAnchor::TopLeftImage,     AlbumActionAnchor::TopRightImage,
            AlbumActionAnchor::BottomLeftImage,  AlbumActionAnchor::BottomRightImage,
            AlbumActionAnchor::TopLeftTextBlock, AlbumActionAnchor::TopRightTextBlock,
            AlbumActionAnchor::BottomLeftTextBlock, AlbumActionAnchor::BottomRightTextBlock
        };
        auto anchorRow = MakeRow("album_anchor_row");
        AppendLabeledButtons(anchorRow, "album_anchor_", Tr("Icon corner"), kLabelW, 70, kBtnH,
                      {Tr("Img TL"), Tr("Img TR"), Tr("Img BL"), Tr("Img BR"),
                       Tr("Txt TL"), Tr("Txt TR"), Tr("Txt BL"), Tr("Txt BR")},
                      [albumPtr, anchorVals](int i) {
                          AlbumConfig c = albumPtr->GetConfig();
                          c.actionAnchor = anchorVals[i];
                          albumPtr->SetConfig(c);
                      }, 1);  // Top-right of the image is the default
        anchorRow->AddSpacer(24);
        const AlbumActionIconBackground iconBgVals[] = {
            AlbumActionIconBackground::Round,
            AlbumActionIconBackground::Square,
            AlbumActionIconBackground::RoundedSquare
        };
        AppendLabeledButtons(anchorRow, "album_iconbg_", Tr("Icon bg"), 56, 84, kBtnH,
                      {Tr("Round"), Tr("Square"), Tr("Rounded")},
                      [albumPtr, iconBgVals](int i) {
                          AlbumConfig c = albumPtr->GetConfig();
                          c.actionIconBackground = iconBgVals[i];
                          albumPtr->SetConfig(c);
                      }, 0);  // Round is the default
        DemoKit::Add(controls, anchorRow);

        // ----- Sizing + captions on one line -----
        auto sizeRow = MakeRow("album_size_row");
        auto perRowBtns = AppendLabeledButtons(sizeRow, "album_cols_", Tr("Per row"), kLabelW, 64, kBtnH,
                      {"3", "4", "5", "6"},
                      [albumPtr](int i) { albumPtr->SetItemsPerRow(3 + i); }, 1);  // 4 per row
        // A pinch on the album marks its count's button.
        std::vector<std::weak_ptr<UltraCanvasButton>> perRowMarks(perRowBtns.begin(), perRowBtns.end());
        albumPtr->onItemsPerRowPinched = [perRowMarks](int perRow) {
            for (size_t i = 0; i < perRowMarks.size(); ++i) {
                if (auto b = perRowMarks[i].lock()) StyleOptionButton(b.get(), static_cast<int>(i) + 3 == perRow);
            }
        };
        sizeRow->AddSpacer(24);
        AppendLabeledButtons(sizeRow, "album_cap_", Tr("Caption"), 70, 92, kBtnH,
                      {Tr("Below"), Tr("Overlay"), Tr("Hidden")},
                      [albumPtr](int i) {
                          AlbumConfig c = albumPtr->GetConfig();
                          c.captionPlacement = (i == 0) ? AlbumCaptionPlacement::BelowImage
                                             : (i == 1) ? AlbumCaptionPlacement::OverlayBottom
                                                        : AlbumCaptionPlacement::Hidden;
                          albumPtr->SetConfig(c);
                      }, 0);  // Below is the default
        sizeRow->AddSpacer(24);
        AppendLabeledButtons(sizeRow, "album_imgcorner_", Tr("Corners"), 64, 86, kBtnH,
                      {Tr("Square"), Tr("Rounded")},
                      [albumPtr](int i) {
                          AlbumConfig c = albumPtr->GetConfig();
                          // Square: flatten both the frame and the image corners.
                          // Rounded: a rounded frame with the image following it.
                          c.cornerRadius      = (i == 0) ? 0.0f : 6.0f;
                          c.imageCornerRadius = (i == 0) ? 0.0f : -1.0f;
                          albumPtr->SetConfig(c);
                      }, 1);  // Rounded is the default
        DemoKit::Add(controls, sizeRow);

        // ----- What a phone's gallery adds, in one switch -----
        // Off again, the items stay in the order the headers gave them.
        auto phoneRow = MakeRow("album_phone_row");
        AppendLabeledButtons(phoneRow, "album_phone_", Tr("Phone view"), kLabelW, 64, kBtnH,
                      {Tr("Off"), Tr("On")},
                      [albumPtr](int i) {
                          const bool on = (i == 1);
                          albumPtr->EndSelecting();
                          AlbumConfig c = albumPtr->GetConfig();
                          c.fastScrollHandle = on;
                          c.holdToSelect     = on;
                          albumPtr->SetConfig(c);
                          if (on) {
                              // One header for each kind: the kinds together.
                              std::vector<AlbumItem> byKind = albumPtr->GetItems();
                              std::stable_sort(byKind.begin(), byKind.end(),
                                      [](const AlbumItem& a, const AlbumItem& b) { return a.mediaType < b.mediaType; });
                              albumPtr->SetItems(byKind);
                          }
                          albumPtr->SetItemSections([on](const AlbumItem& item) {
                              if (!on) return AlbumSection{};
                              switch (item.mediaType) {
                                  case AlbumMediaType::Video: return AlbumSection{Tr("Videos"), ""};
                                  case AlbumMediaType::Music: return AlbumSection{Tr("Music"), ""};
                                  default:                    return AlbumSection{Tr("Photos"), ""};
                              }
                          });
                      }, 0);  // Off is the default
        // The last tile unchecked ends selecting, as in a phone's gallery.
        albumPtr->onSelectionChanged = [albumPtr](const std::vector<size_t>& selected) {
            if (selected.empty() && albumPtr->IsSelecting()) albumPtr->EndSelecting();
        };
        DemoKit::Add(controls, phoneRow);

        return page;
    }

} // namespace UltraCanvas
