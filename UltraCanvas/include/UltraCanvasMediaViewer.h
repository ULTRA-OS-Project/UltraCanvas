// include/UltraCanvasMediaViewer.h
// Comprehensive media / photo / document viewer widget for UltraCanvas.
// Designed to be embedded (e.g. inside the future UltraFiler) as a single
// reusable widget. Provides folder/selection browsing, next/previous
// navigation (arrow keys or left/right mouse click — even while zoomed; the
// right click opens the viewer's menu where it shows its own toolbar),
// a timed slideshow with selectable transitions, full screen, manual + automatic zoom,
// rotation, horizontal/vertical mirroring, gamma / brightness / per-channel
// colour correction, auto-optimisation, sharpening, save-as in many formats,
// a bottom information bar and a detailed info popup. Images are loaded and
// saved through the framework's file loader (UCImage / UltraCanvasFileLoader)
// and pixel manipulation is performed with PixelFX (libvips).
//
// Beyond images it also opens documents, spreadsheets, 3D models, e-books,
// audio and video: PDFs render through UltraCanvasPDFView (MuPDF),
// spreadsheets (ODS / CSV / TSV) through UltraCanvasSpreadsheet, STL 3D models
// through the OpenGL model viewer (UltraCanvasSTLElement), text / source /
// markdown files through a read-only UltraCanvasTextArea (syntax highlighting
// + markdown rendering), HTML / XHTML pages - and XML files that hold XHTML -
// rendered as a browser shows them through UltraCanvasWebView (their source
// is the Texter's to show, not the viewer's), e-mail messages (.eml, .emlx) as
// the message - header, body, attachments - and saved web pages (.mht /
// .mhtml) as the page, from their own parts, in the same view, e-books (EPUB / FB2 / MOBI / AZW) through
// UltraCanvasEBookViewer (engine registry), vector drawings through
// UltraCanvasVectorElement (SVG, XAR, EMF, WMF, DXF and the DWG family, read
// by whichever Vector plugin the application registered - see
// UltraCanvasVectorPreview.h), and audio / video through the
// framework's UltraCanvasAudioPlayerElement / UltraCanvasVideoPlayerElement.
// UltraCanvas Document containers (*.ucd) are recognised too: a layered image
// shows whole, its layers composited at full size; other content types show
// the container's embedded preview thumbnail (readable without parsing the
// body — the format is designed for that, UltraCanvasUCDContainer.h) plus the
// header details; files without a thumbnail get a header summary. A
// password-protected layered image or PDF shows an Unlock button that asks for
// its password (IsLocked / Unlock / UnlockWithPassword); opened, the info bar
// says "unlocked" beside its kind (IsUnlocked). The passwords are kept for the
// folder until the desktop session locks or the window has been left alone
// for a while (ForgetPasswords, SetForgetPasswordsAfterIdle). The
// right view is chosen automatically from the file kind, and the toolbar
// offers only the tools that kind takes (GetAvailableTools): colour
// adjustments and Curves for bitmaps, rotate / mirror / save for anything on
// the image surface, zoom for images, drawings, PDFs and e-books - and none of
// them for text, spreadsheets, fonts, 3D models, video or audio, whose views
// bring their own controls. The displayed page zooms with the mouse wheel and with
// the keyboard (+ / - to step, 0 to fit, 1 for 100 %) in both the image surface
// and the PDF view; the PDF page inventory's thumbnails take either an absolute
// pixel width or a share of the viewer's width (SetPDFThumbnailWidth /
// SetPDFThumbnailWidthFraction).
// (ODT is an OpenDocument *text* document, not a spreadsheet, so it is not
// handled by the spreadsheet engine.)
//
// A folder breadcrumb (Parallelogram style) sits at the top, built with the
// same path mechanism the filer uses (BuildFolderBreadcrumb): a leading
// "Computer" node whose dropdown lists every drive / mounted volume, the drive
// (or root) node, then one node per folder — the path separator itself is never
// a node. Each segment opens that folder, and its dropdown lists the folders
// inside that segment so the path can be extended one level; long paths
// collapse their middle into a "..." overflow menu.
//
// A finger swipes to the next file (to the left) or the previous one: the
// picture follows it with its neighbour beside it, and turns or springs back
// when let go. A zoomed-in picture is moved by the finger instead, and the
// first and the last file do not go round. With a mouse, a click turns to the
// next file; a finger's tap does not.
//
// Drag a folder onto the widget to browse it; drag a single file to browse the
// folder that file lives in (it is shown first), or several files to view just
// those. The Open dialog follows the same rule.
//
// Keyboard: the widget claims the window keyboard focus when it is attached to
// a window (SetGrabFocusOnAttach(false) opts out), so Left / Right browse the
// folder without clicking the picture first. It also filters the window's key
// events, which keeps browsing alive while one of the display views holds the
// focus — text files are shown display-only for exactly that reason. Where a
// view owns the bare arrows itself (spreadsheet cell movement) Alt+Left /
// Alt+Right still browse.
//
// Transparent images and drawings draw over a configurable backdrop: by
// default one chosen for each file so that what it shows stands out (Auto -
// white under dark artwork, dark grey under light artwork, mid grey under
// both), or a preset solid colour, or the checkered pattern familiar from
// image editors (SetTransparentBackground / SetTransparentColor). A file that
// really has transparency — an alpha channel that is used, or a vector
// document — also gets a palette strip directly under the picture: the auto
// swatch, greys and colours to click, plus the checkered swatch for a picture
// (SetTransparencyPaletteVisible turns it off, onTransparentBackgroundChanged
// reports what was picked).
//
// On a phone the bars are others (SetPhoneLayout): above the picture Back, what
// is shown and a menu, below it the information line and Details, all of a
// size for a finger; a tap on the picture hides them.
//
// IsPlayingMedia says whether a shown video or sound is playing, so a host
// that reopens a file which changed on disk can leave one being played alone.
//
// Save image as tells the Save dialog the picture's size - or, for an SVG, the
// size the drawing is drawn at - so a bitmap type's Settings offer another
// size, and writes with the type's save settings at the size chosen; a drawing
// is drawn again at that size, sharp, rather than stretched.
//
// Version: 1.47.0 - a folder's files iCloud has not put on the device are browsed too, each
//                  downloaded when it is reached (iOS); onFileDownloaded
// Version: 1.46.2 - Space scrolls an HTML page (SpaceTogglesSlideshow says whose key it is)
// Version: 1.46.0 - GetSoundDuration: whether the sound on show was opened, and its length
// Version: 1.45.0 - the Details panel's text and the note view stay dark under a light theme; the
//                   picture surface takes a wheel event's measured travel (OnWheelTravel)
// Version: 1.44.0 - right-click on the path bar: Open folder (in the file manager), Copy path
// Version: 1.43.0 - Save as for every kind of file, as itself or as a similar type
//                   (UltraCanvasFileLoader::ConvertFile): a document, a page, text, a deck, a PDF, a
//                   sheet, an e-book, a 3D model, a .ucd, a font; on the toolbar for every file beside
//                   Print, in the right-click and the phone menu, and Ctrl+S
// Version: 1.42.0 - the phone layout (SetPhoneLayout): a header with Back (SetBackAction), the
//                   file's caption (SetCaptionProvider) and a menu, a touch-sized bar below, and a
//                   finger's tap on the picture that hides both and brings them back
// Version: 1.41.0 - a finger's swipe turns to the next or previous file (CanSwipe), its picture beside
//                   the one on show; SetFilesOnRequest: a list whose files are fetched when reached;
//                   a finger's tap no longer turns to the next file
// Version: 1.40.0 - GetProcessedPixels takes the size a drawing is to be drawn for
// Version: 1.39.0 - the info bar keeps the dark look under a light theme (its text was dark on the
//                   dark bar) and shows the zoom in a label of its own, which a narrow pane no
//                   longer cuts off; the wheel zooms a picture by the travel the event measured
//                   (UCEvent::wheelNotches)
// Version: 1.38.0 - ZoomIn / ZoomOut / ZoomToFit are public, for a host with its own zoom keys
//                   (UltraFiler's preview pane); Ctrl+wheel zooms a PDF page whatever the plain
//                   wheel does, and Shift+wheel scrolls it while the plain wheel zooms; a
//                   touchpad's stream of wheel events zooms a picture and a PDF page by a third
//                   of a notch each (UltraCanvasWheelZoomStep)
// Version: 1.37.0 - full screen (SetFullScreen / IsFullScreen / ToggleFullScreen, onFullScreenChanged):
//                  the toolbar's button, F11 and Display > Full screen in the new right-click menu
//                  (ShowContextMenu), Escape ends it; the slideshow button shows pause while it
//                  plays, and a click on the picture pauses it
// Version: 1.36.0 - a damaged MP4 / MOV says how in the Details (File structure) and the info bar;
//                  Repair (RepairVideo, info bar and toolbar) writes a copy that plays, through
//                  FileLoader's RepairVideoFile, where the damage leaves something to repair
// Version: 1.35.0 - a sound file's facts and tags (ShownAudioInfo, ReadAudioFileInfo) in the Details
//                  panel and the info bar
// Version: 1.34.0 - Auto-replay (SetAutoReplay, the repeat toggle): the list plays through,
//                  clips and sounds moving on by themselves, and starts again at the front
// Version: 1.33.0 - a PowerPoint 97-2003 deck (.ppt, .pps, .pot) is a presentation (IsPresentationFile)
// Version: 1.32.0 - a word-processing document (.odt, .docx, .doc) opens in the document view as its
//                   pages, laid out as print lays them out (IsWordProcessingFile); a password-protected
//                   one waits for Unlock
// Version: 1.31.0 - a presentation opens as its slides in the document view (UltraCanvasPresentationPages),
//                   the info bar naming the slide and its speaker notes; SetPresentationOutline (O);
//                   StartPresenting / StopPresenting (F5 / Shift+F5, Escape): the slide show
// Version: 1.30.0 - a presentation (.pptx and kin, .odp / .otp / .fodp) opens in the text view as the
//                   outline of its slides (IsPresentationFile); a password-protected one shows
//                   the Unlock note and opens with its password, as a protected PDF does
// Version: 1.29.0 - Save as for a video the player opened: another type FileLoader's
//                   ConvertVideoFile writes (VideoFX's converter, where the application
//                   registered it), on a thread of its own with a progress ring and Cancel
//                   (ShowVideoSaveDialog)
// Version: 1.28.0 - Save as for a drawing in the vector view and for a recording
//                   (ShowDrawingSaveDialog, ShowAudioSaveDialog); UltraCanvasMediaSurface::
//                   HasGeometryEdits
// Version: 1.27.0 - MakeMediaViewerDescriptor / RegisterMediaViewerElement: "media-viewer" in the element
//                  registry, compiled in or as the ultracanvas-widget-media-viewer runtime module
// Version: 1.26.0 - a video's Details panel and info bar carry its technical facts, read
//                   from the file's headers by ReadVideoFileInfo (ShownVideoInfo): size,
//                   frame rate, codec and profile, bit rates, the sound's codec, rate and
//                   channels, rotation, track counts and the file's own tags
// Version: 1.25.0 - text shown in the text view or the Details panel can be copied: a press
//                   there gives the widget the keyboard, and Ctrl+C / Ctrl+Insert copy the
//                   selection, Ctrl+A selects all; a right-click opens Copy / Select All
//
// Version: 1.24.0 - OpenFileWhenShown / OpenFolderWhenShown / SetFilesWhenShown: a turning
//                   ring and the file's name while a file is on its way, never "No media";
//                   onCurrentFileChanged; MediaSurface::SetEmptyText
// Version: 1.23.0 - the Details panel is a group box: its title in the caption, a close
//                   button, smaller text, and a GIF's colour table as swatches
// Version: 1.22.0 - Outlook .msg messages; a message's attachments open and save
// Version: 1.21.0 - saved web pages (.mht / .mhtml, IsWebArchiveFile) and Apple Mail .emlx
// Version: 1.20.0 - e-mail messages (.eml) shown as the message (IsMailMessageFile)
// Version: 1.19.0 - HTML / XHTML files, and XML that holds XHTML, are shown rendered
//                   (webView, IsHtmlFile) instead of as source text
// Version: 1.18.0 - TransparentImageBackground::Auto, the default: a backdrop picked per
//                   file to contrast with its content, under a transparent picture and
//                   behind a drawing in the vector view (which takes the strip's colours
//                   now too); the zoom box shows the zoom; a drawing in the info bar
// Version: 1.17.0 - SetSettingsAction: a host's settings, behind a gear at the right
//                   end of the info bar
// Version: 1.17.0 - Print... (Ctrl+P) on the toolbar: a picture as shown, a drawing, a PDF
//                   (one opened with its password as the pages it shows), a
//                   word-processing document or a deck through the print dialog
//                   (MediaViewerTools::print, Print, UltraCanvasMediaPrint.h); greyed for
//                   anything else - video, audio, 3D models among them
// Version: 1.16.0 - Unlock's passwords are forgotten - and an unlocked file shown locked
//                   again - when the desktop session locks or the window has had no
//                   input for a while (SetForgetPasswordsAfterIdle); IsUnlocked, and
//                   "unlocked" beside the kind in the info bar
// Version: 1.15.0 - Unlock's passwords are kept for the folder being browsed: a file
//                   unlocked there, or another with the same password, shows without
//                   asking again (ForgetPasswords, SetRememberPasswords)
// Version: 1.14.1 - noteView: the viewer's notes (a *.ucd summary, a locked PDF) are dark
// Version: 1.14.0 - password-protected files: IsLocked / Unlock / UnlockWithPassword,
//                   MediaViewerTools::unlock, MediaUnlockResult
// Version: 1.13.0 - one compact toolbar row (flat, 16 px icons, scrolls when
//                   narrow); Details only in the info bar
// Version: 1.12.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasFileSaveSettings.h"   // FileSavePicture, FileSaveImageSize
#include "UltraCanvasImageAnimation.h"
#include "UltraCanvasToneCurve.h"     // ToneCurveSet used by MediaAdjustments
#include "Models/STL/UltraCanvas3DTypes.h"  // Mesh3D / ModelViewPose for the 3D pane
#include "UltraCanvasTimer.h"
#include "UltraCanvasVideoFileInfo.h"  // VideoFileInfo for the Details panel / status bar
#include "UltraCanvasAudioFileInfo.h"  // AudioFileInfo: a sound's facts and tags, likewise
#include "UltraCanvasSessionLock.h"   // ForgetPasswords when the session locks
#include <string>
#include <thread>
#include <vector>
#include <memory>
#include <functional>
#include <chrono>
#include <map>
#include <set>

class UltraCryptSecureBuffer;   // UltraCrypt/UltraCryptCore.h - Unlock's passwords, zeroed when freed

namespace UltraCanvas {

// Forward declarations of widgets we compose with.
class UltraCanvasToolbar;
class UltraCanvasMenu;               // the right-click menu
class UltraCanvasButton;
struct ButtonStyle;
class UltraCanvasDropdown;
class UltraCanvasLabel;
class UltraCanvasSlider;
class UltraCanvasBreadcrumb;   // folder path strip at the top (Parallelogram style)
class UltraCanvasPDFView;             // PDF documents (MuPDF), not the raster path
class UltraCanvasVideoPlayerElement; // video playback (platform media backend)
class UltraCanvasAudioPlayerElement; // audio playback (audio backend)
class UltraCanvasSpreadsheet;        // ODS / CSV / TSV spreadsheets
class UltraCanvasSTLElement;         // STL 3D models (OpenGL viewer, 2D fallback)
class UltraCanvasTextArea;           // text / source / markdown (read-only)
class UltraCanvasEBookViewer;        // EPUB / FB2 / MOBI e-books (engine registry)
class UltraCanvasCurvesDialog;       // tone curve editor window (dialogs/)
class UltraCanvasColorSwatchBar;     // backdrop palette under transparent images
class UltraCanvasVectorElement;      // drawings read through the vector preview seam
namespace VectorStorage { class VectorDocument; }   // a drawing Save writes

// ===== WHAT KIND OF MEDIA A FILE IS =====
// Chooses which child element renders it: images go through the image surface,
// documents through the PDF view, spreadsheets (ODS/CSV/TSV) through the
// spreadsheet element, 3D models (STL) through the OpenGL model viewer, text /
// source / markdown files through a read-only text area, e-books through the
// eBook viewer, and audio/video through their player elements. UCDoc marks an
// UltraCanvas Document container (*.ucd) and Vector a vector document no
// renderer here can rasterize (Xara, CorelDRAW, EPS/PostScript); both are
// displayed through the image surface (the preview bitmap the file carries)
// or the text area (a summary), so neither becomes the active view kind
// itself.
enum class MediaKind {
    Image, Document, Sheet, Model, Text, Book, UCDoc, Vector, Video, Audio, Font
};

// ===== TRANSITION STYLES BETWEEN IMAGES =====
// (Suffixed names avoid clashing with X11 macros such as None.)
enum class MediaTransition {
    NoTransition,      // Instant swap
    CrossFade,         // Both layers visible, sums to 1.0
    FadeOutIn,         // Old fades fully out, then new fades in
    SlideHorizontal,   // Old slides left while new slides in from the right
    SlideVertical,     // Old slides up while new slides in from the bottom
    ZoomFade           // New image zooms in from slightly enlarged while cross-fading
};

// ===== BACKDROP BEHIND TRANSPARENT IMAGES =====
// What is drawn directly behind the image, visible wherever the image has
// transparent pixels. Independent of the surrounding canvas colour.
enum class TransparentImageBackground {
    SolidColor,   // flat preset colour (default white)
    Checkered,    // light/dark checkerboard, as used by image editors
    // A flat colour chosen for each file from its own pixels: white, mid grey
    // or dark grey, whichever leaves the most of the artwork clearly visible
    // (UltraCanvasMediaViewer::ContrastingBackdropFor). The media viewer's
    // default; a bare surface shows its SetAutoBackdropColor().
    Auto
};

// ===== TONE / COLOUR ADJUSTMENTS =====
// Applied through PixelFX to produce the displayed (and saved) pixels.
// Identity values leave the source untouched (and skip processing entirely).
struct MediaAdjustments {
    double gamma      = 1.0;   // 1.0 = no change (PixelFX::Colour::Gamma)
    double brightness = 1.0;   // multiplicative, 1.0 = no change
    double red        = 1.0;   // per-channel multipliers, 1.0 = no change
    double green      = 1.0;
    double blue       = 1.0;
    double sharpen    = 0.0;   // libvips sharpen sigma, 0 = off
    bool   autoOptimize = false; // histogram equalisation
    // Tone curves (the Curves dialog): master plus per-channel mappings,
    // applied as a lookup table before the other colour work. This is what
    // reaches highlights, midtones and shadows separately — the sliders move
    // the whole tone range at once.
    ToneCurveSet curves;

    bool IsIdentity() const {
        return gamma == 1.0 && brightness == 1.0 &&
               red == 1.0 && green == 1.0 && blue == 1.0 &&
               sharpen <= 0.0 && !autoOptimize && curves.IsIdentity();
    }
};

// ===== WHICH VIEW / EDIT TOOLS APPLY =====
// The view / edit groups of the toolbar that mean something for the file on
// show. The viewer offers only these, so a video, a PDF or a 3D model is not
// given colour sliders it cannot apply. Details (in the info bar) is always
// available.
//   bitmap image          zoom, transform, colour, save (with its edits, in
//                         any bitmap type)
//   SVG / vector drawing  zoom, transform, save - on the image surface; the
//                         vector view zooms and saves. Save writes the
//                         drawing in any vector or bitmap type, or, turned
//                         or mirrored here, the picture
//   *.ucd preview         zoom (it is a picture of a document, not an
//                         image), save
//   PDF, e-book           zoom, save
//   audio                 save (in any audio type this build encodes)
//   video                 save (in any type FileLoader's ConvertVideoFile
//                         writes - none unless a converter is registered,
//                         VideoFX's: VideoFX_RegisterWithFileLoader); repair,
//                         for a damaged MP4 / MOV that can be put right
//                         (UltraCanvasFileLoader::CanRepairVideoFile)
//   everything else       save: text, spreadsheet, font and 3D model views
//                         bring their own controls
// Save as and Print stay on the toolbar for every file, greyed where they do
// not apply. Save as is there for every file that opened (not while it waits
// for Unlock): where nothing above says otherwise, as itself - a copy - or as
// a similar type (UltraCanvasFileLoader::AddConversionSaveTypes): a document,
// page, text or e-book as .odt, .docx, .pdf, .html, .md or .txt, a deck, a
// spreadsheet, a 3D model or a layered image as another of its kind. Print is
// for a bitmap or a drawing, a PDF, a word-processing document and a deck
// shown as its slides - not a video, a sound, a 3D model, or anything else yet.
struct MediaViewerTools {
    bool zoom      = false;   // zoom out / zoom level / zoom in / fit
    bool transform = false;   // rotate left / right, mirror horizontally / vertically
    bool colour    = false;   // adjustments panel and Curves (with its histogram)
    bool save      = false;   // Save as... (what is on show, as its own or a similar type)
    bool unlock    = false;   // Unlock... (a password-protected file not unlocked yet)
    bool repair    = false;   // Repair... (a damaged video whose damage leaves something to repair)
    bool print     = false;   // Print... (a picture as shown, a drawing, a PDF, a word-processing document, a deck)
};

// What UltraCanvasMediaViewer::UnlockWithPassword made of a password.
enum class MediaUnlockResult {
    Unlocked,        // the file is shown whole
    WrongPassword,   // not its password (or none was typed): still locked
    Failed,          // the password was right, or could not be checked, but
                     // the file would not open (damaged, no libsodium ...)
    NotLocked        // the shown file is not a locked one
};

// ===== CENTRAL DISPLAY SURFACE =====
// Owns the currently displayed image plus its view geometry (zoom about the
// fit scale, pan, rotation in 90° steps, horizontal/vertical mirror) and the
// colour-processed pixmap. Re-rasterises the image at the displayed size each
// frame so it stays crisp at any zoom. Geometry (rotation / mirror / zoom /
// pan) is applied with the render-context transform, so it needs no
// re-processing; only the tone/colour adjustments go through PixelFX.
class UltraCanvasMediaSurface : public UltraCanvasUIElement {
public:
    explicit UltraCanvasMediaSurface(const std::string& elemId = "MediaSurface");
    ~UltraCanvasMediaSurface() override;

    // Show a new image, optionally animating the swap with `transition`. The
    // current adjustments carry over to it; the second form replaces them in
    // the same step, so the new image is colour-processed once, not twice
    // (and the outgoing one keeps its look for the transition).
    void ShowImage(std::shared_ptr<UCImage> img, MediaTransition transition,
                   int durationMs, bool animated);
    void ShowImage(std::shared_ptr<UCImage> img, MediaTransition transition,
                   int durationMs, bool animated, const MediaAdjustments& adj);
    std::shared_ptr<UCImage> GetImage() const { return image; }

    // Tone / colour adjustments (rebuilds the processed pixmap).
    void SetAdjustments(const MediaAdjustments& adj);
    const MediaAdjustments& GetAdjustments() const { return adjust; }

    // ===== VIEW GEOMETRY =====
    void ResetView();                       // back to fit-to-window, centred
    void SetZoomPercent(double percent);    // 100 == native pixels
    void ZoomBy(double factor);             // multiply the current zoom
    double GetZoomPercent() const;
    bool IsAutoFit() const;                 // true when zoom == fit
    void RotateBy(int quarters);            // +1 == 90° clockwise
    void SetRotationQuarters(int q);
    int  GetRotationQuarters() const { return rotationQuarters; }
    void ToggleFlipHorizontal();
    void ToggleFlipVertical();
    void ResetTransforms();                 // rotation + mirror only
    // Turned or mirrored: what is shown is no longer the file as it is.
    bool HasGeometryEdits() const { return (rotationQuarters % 4) != 0 || flipH || flipV; }

    // What Save writes, as the Save dialog is told it (FileDialogOptions::
    // SetImageSize / SetDrawingSize): the picture turned as shown - a quarter
    // turn swaps its sides - and whether it is a drawing, an SVG, which has
    // no pixels of its own and is drawn sharp at any size. No size without
    // an image.
    FileSavePicture GetSavePicture() const;
    // Bake the current adjustments + geometry into a file (PixelFX), with the
    // format's save settings once the user has stored any, at `size`
    // (IsOriginal: as GetSavePicture says). A drawing is drawn again at that
    // size rather than its picture stretched. Returns false and fills `error`
    // on failure.
    bool SaveProcessed(const std::string& path, const FileSaveImageSize& size, std::string& error);
    bool SaveProcessed(const std::string& path, std::string& error);
    // The same picture in memory - what Print puts on paper: 8-bit RGBA, not
    // premultiplied, top-down, width * 4 bytes per row; shrunk to `maxEdge`
    // pixels on its long side when that is given and it is larger. False,
    // with `error`, without an image (or without libvips). `size`: a drawing
    // is drawn again for that size, as SaveProcessed draws it (at least as
    // large; the writer shrinks it to fit); a picture ignores it.
    bool GetProcessedPixels(std::vector<uint8_t>& rgba, int& width, int& height, std::string& error,
                            int maxEdge = 0, const FileSaveImageSize& size = FileSaveImageSize()) const;

    void SetCanvasColor(const Color& c) { canvasColor = c; RequestRedraw(); }

    // ===== SLIDING ASIDE (a finger's swipe) =====
    // The picture drawn `offset` points aside, and in the space it leaves its
    // neighbour, fitted to the surface: the next one for a negative offset,
    // the previous one for a positive. Null while the neighbour is not ready.
    // 0 puts the picture back; showing another one does too.
    void SetSlide(double offset, std::shared_ptr<UCImage> neighbour = nullptr,
                  std::shared_ptr<UCPixmap> neighbourPixmap = nullptr);
    double GetSlideOffset() const { return slideOffset; }
    static constexpr double kSlideGap = 16.0;   // between the two pictures
    // The size a picture is drawn at when fitted, as DrawImage asks for it.
    // Any thread: `bounds` is the surface's size.
    static Point2Di FittedPixels(int imageWidth, int imageHeight, const Size2Df& bounds, bool enlarges);

    // Whether fit-to-window enlarges a picture smaller than the surface (the
    // default: the picture fills the pane) or shows it at its own size,
    // centred, and only shrinks what does not fit. A hover preview turns it
    // off, so an icon stays an icon instead of a blur the size of the pane;
    // the wheel still zooms in from there.
    void SetFitEnlarges(bool enlarges);
    bool GetFitEnlarges() const { return fitEnlarges; }

    // ===== BACKDROP BEHIND TRANSPARENT IMAGES =====
    // Drawn under the image (matching its displayed rectangle) so transparent
    // pixels read against a defined background instead of the canvas colour.
    void SetTransparentBackground(TransparentImageBackground mode) {
        transparentBackground = mode; RequestRedraw();
    }
    TransparentImageBackground GetTransparentBackground() const { return transparentBackground; }
    // The preset colour used by TransparentImageBackground::SolidColor.
    void SetTransparentColor(const Color& c) { transparentColor = c; RequestRedraw(); }
    const Color& GetTransparentColor() const { return transparentColor; }
    // The colour TransparentImageBackground::Auto draws: the viewer works it
    // out for each picture and sets it here (white until it does).
    void SetAutoBackdropColor(const Color& c) { autoBackdropColor = c; RequestRedraw(); }
    const Color& GetAutoBackdropColor() const { return autoBackdropColor; }

    // Called when the user navigates by click / arrow (delta -1 == previous,
    // +1 == next) and when the view geometry changes (to refresh the info bar).
    std::function<void(int)> onNavigate;
    std::function<void()>    onViewChanged;
    // A finger's tap on the picture; a double tap (which fits it again)
    // reports a second one.
    std::function<void()>    onTap;
    // Called when files are dropped onto the surface (so the host viewer can
    // load them). Lets the drop work whether the event lands on the surface or
    // bubbles up to the viewer.
    std::function<void(const std::vector<std::string>&)> onFilesDropped;
    // Called once per shown image when drawing finds its pixels do not decode
    // (the header read, so it was shown; the reason is in the image's
    // errorMessage). Runs after the frame, not inside Render, so the handler
    // may relabel and re-lay out freely.
    std::function<void()> onDecodeFailed;

    // True when the shown image's header read but its pixels did not decode.
    bool HasDecodeFailure() const;

    // What the surface says when it has no picture ("No media"); empty draws
    // nothing - the viewer clears it while a file is loading.
    void SetEmptyText(const std::string& text) { emptyText = text; RequestRedraw(); }
    const std::string& GetEmptyText() const { return emptyText; }

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;
    // A wheel event's measured travel zooms the picture by its share of a
    // notch (UltraCanvasUIElement)
    bool OnWheelTravel(const UCEvent& event) override;
    bool AcceptsFocus() const override { return true; }

private:
    double FitScale(double iw, double ih, int rotQ) const;  // uses current bounds
    void   RebuildProcessed();
    bool   HandleWheelZoom(const UCEvent& event);
    void   ApplyZoomFactorAtCursor(double factor, const Point2Di& cursor);

    // Draw `img` (or its colour-processed `pm`) into local bounds `b` with the
    // given orientation, scale, centre offset and opacity.
    void Blit(IRenderContext* ctx, const std::shared_ptr<UCImage>& img,
              const std::shared_ptr<UCPixmap>& pm, double iw, double ih,
              double scale, double cx, double cy, int rotQ, bool fH, bool fV,
              double alpha);

    // Draw the transparency backdrop (solid colour or checkerboard) under the
    // image's displayed rectangle, clipped to the widget bounds `b`. Rotation
    // is in 90° steps, so the rectangle stays axis-aligned; `alpha` matches
    // the image layer's opacity during transitions.
    void DrawBackdrop(IRenderContext* ctx, const Rect2Df& b, double iw, double ih,
                      double scale, double cx, double cy, int rotQ, double alpha);

    void DrawCurrent(IRenderContext* ctx, const Rect2Df& b);
    // Tell onDecodeFailed, once per shown image, after this frame.
    void ReportDecodeFailure();
    void StartTransitionTimer(int durationMs);
    void StopTransitionTimer();

    std::shared_ptr<UCImage>  image;
    std::shared_ptr<UCPixmap> processed;     // colour-adjusted full-res pixmap (or null)
    bool decodeFailureReported = false;      // onDecodeFailed already told for `image`
    std::string emptyText = "No media";      // drawn with no picture (SetEmptyText)
    MediaAdjustments adjust;

    // Frame stepping for animated images (GIF, animated WebP). Plays while
    // the tone/colour adjustments are identity; a non-identity adjustment
    // freezes playback on the current frame (adjustments are baked into a
    // single composited pixmap).
    UCImageAnimationController animator;

    Color canvasColor = Color(24, 24, 28, 255);
    bool fitEnlarges = true;

    // Backdrop under transparent images (see SetTransparentBackground).
    TransparentImageBackground transparentBackground = TransparentImageBackground::SolidColor;
    Color transparentColor = Color(255, 255, 255, 255);
    Color autoBackdropColor = Color(255, 255, 255, 255);

    // View geometry for the current image.
    double zoom = 1.0;        // multiple of the fit scale (1.0 == fit)
    // Wheel zoom eases in instead of stepping: the animator hands out a series
    // of small factors which ApplyZoomFactorAtCursor() applies with the same
    // maths a single one used (see UltraCanvasSmoothScroll.h).
    UltraCanvasSmoothZoom zoomAnim;
    Point2Di zoomCursor;
    // A touchpad's stream of wheel events zooms by a share of a notch each.
    UltraCanvasWheelZoomStep wheelZoomStep;
    double panX = 0.0, panY = 0.0;
    double slideOffset = 0.0;                       // SetSlide
    std::shared_ptr<UCImage>  slideNeighbour;
    std::shared_ptr<UCPixmap> slideNeighbourPixmap;
    int    rotationQuarters = 0;
    bool   flipH = false, flipV = false;

    // Pointer interaction (click vs drag arbitration).
    bool pressing = false, dragging = false;
    double pressX = 0, pressY = 0, lastX = 0, lastY = 0;
    UCMouseButton pressButton = UCMouseButton::NoneButton;

    // Transition animation.
    bool transitionActive = false;
    MediaTransition transitionStyle = MediaTransition::NoTransition;
    int  transitionDurationMs = 400;
    double transitionProgress = 0.0;
    std::chrono::steady_clock::time_point transitionStart;
    TimerId transitionTimer = 0;
    std::shared_ptr<UCImage>  prevImage;
    std::shared_ptr<UCPixmap> prevProcessed;
    int  prevRotQ = 0;
    bool prevFlipH = false, prevFlipV = false;

};

// How the viewer behaves when a video file becomes the shown item.
enum class VideoPreviewMode {
    Autoplay,      // start full playback with sound (default)
    PreviewClip,   // play the first few seconds muted, then pause
                   // (the UltraCanvasAlbum hover-preview style)
    Still          // show the prerolled first frame, paused
};

// ===== THE MEDIA VIEWER WIDGET =====
// A self-contained column of [toolbar][adjustments panel][image surface]
// [info bar]. Manages the playlist of files, slideshow timing and the
// transition selection; the surface handles the actual display and editing.
class UltraCanvasMediaViewer : public UltraCanvasContainer {
public:
    UltraCanvasMediaViewer(const std::string& identifier,
                           float x, float y, float w, float h);
    ~UltraCanvasMediaViewer() override;

    // ===== CONTENT =====
    // Browse every supported media file in a folder. If `selectFile` names a
    // file inside the folder it becomes the first shown.
    void OpenFolder(const std::string& folderPath, const std::string& selectFile = "");
    // Show an explicit list of files (directories in the list are expanded).
    void SetFiles(const std::vector<std::string>& files, size_t startIndex = 0);
    // Open a single file and browse the rest of its folder.
    void OpenFile(const std::string& filePath);
    // Native open dialog (multi-select) through UltraCanvasFileLoader. Picking a
    // single file browses its folder (OpenFile); picking several sets them as
    // the playlist (SetFiles).
    void ShowOpenDialog();
    // Show nothing and let go of the file that was showing: playback stops and
    // every display backend releases its document, so the file can be moved,
    // renamed or deleted right after. Hosts that keep the viewer alive as a
    // preview pane (the UltraFiler preview) must call this before touching the
    // previewed file - a document engine that still holds the file open makes
    // the move fail on Windows, where an open handle blocks the rename.
    void CloseFile();

    // ===== OPENING ONCE THE WINDOW SHOWS =====
    // For a host that shows its window and then opens a file - a viewer
    // window, an application started with a file. The viewer shows at once
    // that a file is on its way: a turning ring where the file will show and
    // the file's name in the info bar (never "No media", which means nothing
    // was asked for), and onCurrentFileChanged names it so a window title can
    // follow. The file is opened once a frame of that has been drawn, so the
    // window appears straight away rather than after the folder has been read
    // and the file decoded. Any other OpenFolder / OpenFile / SetFiles /
    // CloseFile before then replaces it. Without a running application (a
    // test, a tool) they open at once.
    void OpenFileWhenShown(const std::string& filePath);
    void OpenFolderWhenShown(const std::string& folderPath, const std::string& selectFile = "");
    void SetFilesWhenShown(const std::vector<std::string>& files, size_t startIndex = 0);

    // A list whose files are not at hand: a photo library's items, which the
    // system hands out one by one. `request` is asked for a file when it is
    // reached (and for its neighbours before that, once a finger is in use)
    // and answers with its path, or "" when it cannot be read - now or later,
    // on the UI thread. The viewer keeps `request` until another list
    // replaces it. The entries are shown in the caller's order, whatever they
    // are; nothing is left out. `startPath`: the first file, when known.
    using FileRequest = std::function<void(size_t index, std::function<void(const std::string& path)> onReady)>;
    void SetFilesOnRequest(size_t count, size_t startIndex, FileRequest request,
                           const std::string& startPath = "");
    // The same for a host that shows its window first (OpenFileWhenShown).
    void SetFilesOnRequestWhenShown(size_t count, size_t startIndex, FileRequest request,
                                    const std::string& startPath);

    // True from one of the WhenShown calls until its file is opened, and
    // while the current file is being fetched or downloaded; the path it
    // shows, if known.
    bool IsLoading() const { return !loadingPath.empty() || fetchingCurrent; }
    const std::string& GetLoadingPath() const {
        return loadingPath.empty() ? downloadingPath : loadingPath;
    }

    // A file iCloud (or another provider) had not put on the device came
    // while the viewer downloaded it to show it: its path, once it is here -
    // whether or not it is still the one on show. For a host whose list of
    // the folder marks such files (a file display to list it again).
    std::function<void(const std::string& path)> onFileDownloaded;

    // The file on show changed: the path now shown, the one being loaded
    // (see OpenFileWhenShown), or "" when nothing is. For a window title.
    std::function<void(const std::string& path)> onCurrentFileChanged;

    size_t GetCount() const { return playlist.size(); }
    size_t GetCurrentIndex() const { return currentIndex; }
    std::string GetCurrentPath() const;

    // ===== NAVIGATION =====
    void Next();
    void Previous();
    void GoTo(size_t index, bool animated);
    // Whether a finger's swipe turns to another file now: there is more than
    // one, and what is on show is a picture that fits, a video or a sound.
    bool CanSwipe() const;
    // Whether the file `step` away (-1, 1) is decoded and ready to slide in.
    bool IsNeighbourReady(int step) const;

    // ===== SLIDESHOW =====
    void PlaySlideshow();
    void PauseSlideshow();
    // Space and the toolbar toggle. Without Auto-replay, starting the
    // slideshow on the last entry begins it at the first. While it plays the
    // toolbar button shows a pause icon, and a click on the picture pauses it
    // (the click does nothing else).
    void ToggleSlideshow();
    bool IsSlideshowPlaying() const { return slideshowPlaying; }
    void SetSlideshowIntervalSeconds(double sec);
    double GetSlideshowIntervalSeconds() const { return slideshowIntervalSec; }

    // ===== AUTO-REPLAY =====
    // Play the whole list and start it again at the front (the repeat toggle
    // on the toolbar). On: a video or a sound that ends moves on to the next
    // entry by itself - slideshow or not - and the entry after the last is
    // the first, so the list plays round for as long as it is left (a list
    // of one replays that file). The slideshow does not cut a clip or a
    // sound short while it plays: the entry moves on when it has ended.
    // Off (the default): a clip or sound that ends stays on show unless the
    // slideshow plays, and the slideshow stops on the last entry instead of
    // going round. The arrows and Next / Previous go round either way.
    void SetAutoReplay(bool on);
    bool GetAutoReplay() const { return autoReplay; }
    // The toggle was flipped (by the user or SetAutoReplay) - for a host
    // that keeps the choice in its settings.
    std::function<void(bool on)> onAutoReplayChanged;
    // What the viewer does when the entry on show has finished - a clip or a
    // sound ended (`mediaEnded`), or the slideshow interval passed (false).
    // Returns true when it moved to another entry (or replayed the only
    // one). Called by the players and the slideshow timer; public so a host
    // with a player of its own, and a test, can drive it.
    bool AdvanceAfterEntryFinished(bool mediaEnded);

    // ===== PRESENTATIONS =====
    // A deck (.pptx, .odp ...) is shown as its slides, drawn as pages in the
    // document view - zoom, the thumbnail strip, the page keys, search - its
    // speaker notes on the info bar. With the outline chosen it is shown as
    // the outline of its slides in the text view instead (the O key toggles).
    // Builds without the PDF view always show the outline.
    void SetPresentationOutline(bool outline);
    bool GetPresentationOutline() const { return presentationOutline; }
    // The slide show: the deck's slides one at a time, the whole screen,
    // no bars (F5 from the first slide, Shift+F5 from the one shown). The
    // arrows, Space, Page Up / Down, Home and End move through the slides;
    // Escape (or StopPresenting) ends it and restores the window. False
    // when the shown file is no deck shown as its slides.
    bool StartPresenting(bool fromCurrentSlide = false);
    void StopPresenting();
    bool IsPresenting() const { return presenting; }

    // ===== FULL SCREEN =====
    // The file on show alone on the whole screen: the window goes full
    // screen and the bars above and below the picture are put aside. The
    // toolbar's full-screen button, F11 and Display > Full screen in the
    // context menu (a right-click on the picture) toggle it; Escape ends it
    // and restores the window as it was. Works for every kind of file; a
    // viewer in no window yet only puts its bars aside.
    void SetFullScreen(bool on);
    bool IsFullScreen() const { return fullScreen; }
    void ToggleFullScreen() { SetFullScreen(!fullScreen); }
    // Full screen began or ended (by the user or SetFullScreen).
    std::function<void(bool on)> onFullScreenChanged;

    // ===== CONTEXT MENU =====
    // A right-click on the picture (or the player, the drawing, the model...)
    // opens the viewer's menu: Previous, Next, the slideshow, and Display
    // with Full screen and the zoom - in the phone layout one list of rows
    // for a finger, without Full screen: a tap does that. The document view, the spreadsheet and
    // the text views keep the menus of their own. Public so a host and a
    // test can open it at a point in the window.
    void ShowContextMenu(const Point2Di& windowPoint);

    void SetTransition(MediaTransition t) { transition = t; }
    MediaTransition GetTransition() const { return transition; }

    // ===== VIDEO PREVIEW =====
    // Selects what happens when a video file is shown (see VideoPreviewMode).
    // Changing the mode also applies it to a currently shown video: Autoplay
    // resumes playback with sound, PreviewClip restarts the muted clip and
    // Still pauses.
    void SetVideoPreviewMode(VideoPreviewMode mode);
    VideoPreviewMode GetVideoPreviewMode() const { return videoPreviewMode; }
    // Length of the muted PreviewClip playback (default 5 s, like the
    // UltraCanvasAlbum hover preview).
    void SetVideoPreviewClipSeconds(float seconds);
    float GetVideoPreviewClipSeconds() const { return videoPreviewClipSec; }
    // Stop any running video / audio playback (and a pending PreviewClip
    // timer). For hosts that hide or detach the viewer: without this the
    // sound would keep playing while nothing is visible.
    void StopPlayback();
    // True while the shown file is a video or a sound that is playing (the
    // muted PreviewClip included); false when it is paused, stopped, ended
    // or not a video or sound at all. For a host deciding whether it may
    // reopen the shown file - reopening restarts playback from the start.
    bool IsPlayingMedia() const;
    // The length in seconds of the sound on show; 0 when what is shown is not
    // a sound, or is one no decoder here could open.
    double GetSoundDuration() const;

    UltraCanvasMediaSurface* GetSurface() const { return surface.get(); }

    // ===== BACKDROP BEHIND TRANSPARENT IMAGES =====
    // What transparent image pixels, and a drawing in the vector view, read
    // against — Auto (the default: a colour picked for each file, see
    // ContrastingBackdropFor), a preset solid colour or the checkered pattern
    // used by image editors. The vector view cannot draw the pattern: while
    // it is chosen a drawing gets the Auto colour, and the strip offers no
    // checkered swatch there.
    void SetTransparentBackground(TransparentImageBackground mode);
    TransparentImageBackground GetTransparentBackground() const;
    void SetTransparentColor(const Color& c);
    Color GetTransparentColor() const;
    // The colour Auto picked for the file on show (white when nothing shown
    // has transparency, or Auto is not in force).
    Color GetAutoBackdropColor() const;
    // The backdrop Auto would pick under `pixels` (straight, not
    // premultiplied, alpha; fully transparent ones count for nothing): white,
    // mid grey (153) or dark grey (51) - all in the strip's palette -
    // whichever gives the most of the artwork a contrast of 4.5:1 or better,
    // the brighter one on a tie. So black line art gets white, a white logo
    // dark grey, and artwork in both black and white mid grey. White when
    // there is nothing visible to judge.
    static Color ContrastingBackdropFor(const std::vector<Color>& pixels);
    // Forwarded to the display surface: whether fit-to-window enlarges a
    // picture smaller than the pane (the default) or shows it at its own
    // size. See UltraCanvasMediaSurface::SetFitEnlarges.
    void SetFitEnlarges(bool enlarges);
    bool GetFitEnlarges() const;
    // True while a picture or drawing is shown fitted, neither enlarged nor
    // reduced by hand. A document or book does not say: false.
    bool IsZoomedToFit() const;

    // ===== BACKDROP PALETTE (UNDER THE PICTURE) =====
    // A strip of colours (greys first, then colours) shown directly beneath the
    // image whenever the shown file actually has transparency — a PNG or WebP
    // with an alpha channel that is used, or a vector document (SVG), which
    // paints over whatever is behind it. Clicking a colour sets the backdrop to
    // it; the leading checkered swatch goes back to the transparency pattern.
    // Files without transparency never show the strip, so it costs no space
    // where it would mean nothing.
    void SetTransparencyPaletteVisible(bool visible);
    bool GetTransparencyPaletteVisible() const { return transparencyPaletteEnabled; }
    // The strip itself, for hosts that want their own colours or metrics
    // (SetColors / GetStyle). Null when the viewer has not built it yet.
    UltraCanvasColorSwatchBar* GetTransparencyPalette() const { return backdropBar.get(); }
    // Fired whenever the backdrop changes through the strip, so a host can
    // remember the choice (the UltraFiler saves it to its settings).
    std::function<void(TransparentImageBackground, const Color&)>
            onTransparentBackgroundChanged;

    // ===== PDF PAGE INVENTORY (THUMBNAIL STRIP) =====
    // How wide the thumbnails of the PDF view's page inventory are. Either an
    // absolute pixel width — the same strip whatever the viewer's size, which
    // is what the UltraFiler preview asks for (56 px) — or a share of the
    // viewer's own width, so the inventory grows with the window (the default,
    // a quarter of the width capped by the PDF view's style).
    // The setting is remembered by the viewer, so it also applies to documents
    // opened later.
    void SetPDFThumbnailWidth(int pixels);          // absolute mode
    void SetPDFThumbnailWidthFraction(float share); // relative mode
    bool  IsPDFThumbnailWidthAbsolute() const { return pdfThumbAbsolute; }
    int   GetPDFThumbnailWidth() const { return pdfThumbWidthPx; }
    float GetPDFThumbnailWidthFraction() const { return pdfThumbWidthFraction; }

    // ===== ZOOM =====
    // One step in, one step out, and back to the fit - what the toolbar's
    // zoom buttons and the + / - / 0 keys do, on whichever view is showing:
    // the image surface, the PDF view (a PDF, a word-processing document, a
    // deck's slides), the drawing view, or an e-book's text scale. For a host
    // that hides the toolbar and keeps the keyboard focus itself (a preview
    // pane beside a file list): it gives the zoom its own keys and calls
    // these. Nothing happens where the shown file does not zoom
    // (GetAvailableTools().zoom says whether it does).
    void ZoomIn();
    void ZoomOut();
    void ZoomToFit();

    // ===== DOCUMENT ZOOM =====
    // Whether the plain mouse wheel zooms the PDF page (the default, matching
    // the image surface, where the wheel has always zoomed) or scrolls it.
    // Ctrl+wheel zooms either way; while the plain wheel zooms, Shift+wheel
    // scrolls the page and turns pages at its edges.
    void SetDocumentWheelZoom(bool zoom);
    bool GetDocumentWheelZoom() const { return documentWheelZoom; }

    // ===== 3D MODELS =====
    // The view the user has orbited the model to, when a model is what is on
    // show. Hand it to RenderMeshPixmap() / RasterizeMesh()
    // (UltraCanvasModelRaster.h) and the still that comes back is this view -
    // which is how a host turns "the framing I set here" into a bitmap.
    // False when the current file is not a 3D model.
    bool GetModelViewPose(ModelViewPose& out) const;
    bool SetModelViewPose(const ModelViewPose& pose);
    // The mesh on show, so a host can rasterize it without reading the file a
    // second time. Null when the current file is not a 3D model.
    const Mesh3D* GetModelMesh() const;

    // ===== TOP BARS (EMBEDDED MODE) =====
    // Show/hide everything above the display surface: the folder breadcrumb,
    // the toolbar and the adjustments panel. Hosts that embed the viewer
    // as a plain preview pane (e.g. the UltraFiler preview) turn them off and
    // provide their own navigation. Default: visible.
    void SetTopBarsVisible(bool visible);
    bool GetTopBarsVisible() const { return topBarsVisible; }
    // Show/hide the info bar under the display surface (file name, size,
    // zoom, the Details button). A host that wants nothing but the picture -
    // UltraClipboard's classic hover preview - turns it off. Default: visible.
    void SetInfoBarVisible(bool visible);
    bool GetInfoBarVisible() const { return infoBarVisible; }

    // ===== PHONE LAYOUT =====
    // For a window the size of a phone, worked with a finger: in place of the
    // path bar and the toolbar a header with a Back button, what is shown
    // (two lines, see SetCaptionProvider) and a "more" button - the viewer's
    // menu - and under the picture the information line with Details, every
    // button 44 points high. A finger's tap on the picture hides both bars and
    // brings them back; so does what has no picture to tap, such as a video.
    // The palette for the backdrop of a transparent picture and the colour
    // adjustments are left out. SetTopBarsVisible is the header here, full
    // screen and the slide show put both bars aside as they do the others.
    void SetPhoneLayout(bool on);
    bool IsPhoneLayout() const { return phoneLayout; }
    // What the header's Back button does - leaving the viewer is the host's
    // to do, so without one there is no button. It runs inside the button's
    // click: a host that destroys the viewer posts that (PostToUIThread).
    // UltraCanvasMediaViewerWindow closes its window.
    void SetBackAction(std::function<void()> action);
    // What the header says of entry `index` of the list: a photo's day, say,
    // over its time and place. Without a provider the file's name over its
    // number. Asked again for each file shown, also while it is fetched.
    struct Caption {
        std::string title;
        std::string detail;   // the second line; "" leaves it out
    };
    using CaptionProvider = std::function<Caption(size_t index)>;
    void SetCaptionProvider(CaptionProvider provider);
    // The phone layout's bars, put aside by a tap or this.
    void SetPhoneBarsHidden(bool hidden);
    bool ArePhoneBarsHidden() const { return phoneBarsHidden; }

    // ===== TOOLS FOR THE SHOWN FILE =====
    // Which view / edit tools apply to what is on show (see MediaViewerTools),
    // decided on every load. The toolbar shows only these groups,
    // and the adjustments panel folds away while colour does not apply (it
    // comes back with the next bitmap if its toggle is still on). A host with
    // its own controls can ask the same question. Colour adjustments made on
    // one photo still carry over to the next, but never reach a file that
    // does not take them: a drawing or a document preview shows unaltered.
    MediaViewerTools GetAvailableTools() const { return tools; }

    // ===== PASSWORD-PROTECTED FILES =====
    // A password-protected file the viewer can open with its password - a
    // layered *.ucd image (UCD 2.2) or a PDF - first shows what it can
    // without it: the *.ucd's thumbnail (nothing when it is private), a note
    // for the PDF. An Unlock button comes up in the info bar and the
    // toolbar (Enter does the same), and the Details say why. Nothing
    // asks on its own: browsing a folder never pops up a password prompt.
    // The passwords Unlock is given are kept for the folder being browsed
    // (see ForgetPasswords), so going back to a file - or on to another file
    // there with the same password - shows it without asking again.
    bool IsLocked() const { return locked != MediaLock::NotLocked; }

    // ===== DAMAGED VIDEOS =====
    // A damaged MP4 / MOV (VideoFileInfo::damage) says what is wrong in the
    // Details - a File structure section - and on the info bar. Where the
    // damage leaves something to repair (UltraCanvasFileLoader::
    // CanRepairVideoFile: an index out of reach, or one that is there with a
    // rewrapper registered - VideoFX's), a Repair button comes up in the info
    // bar and the toolbar. RepairVideo asks where to write the repaired copy
    // ("<name> (repaired).mp4" beside it; the original is kept) and writes it
    // on a thread of its own behind a progress window with Cancel. A file with
    // no index at all gets no button: the Details say why nothing repairs it.
    void RepairVideo();
    // Whether the shown file is a video Repair can work on.
    bool CanRepairShownVideo();

    // ===== PRINTING =====
    // Print... on the toolbar (Ctrl+P while the viewer shows its toolbar):
    // the OS print dialog, then the printer it names. A picture prints as it
    // is shown - its adjustments, turn and mirror applied, as Save writes it -
    // and a drawing as vectors, each on the page that fits it: the paper
    // chosen, turned to the picture, the picture as large as the margins
    // allow (UltraCanvasMediaPrint.h). A PDF prints as it is - one opened
    // with its password as the pages it was unlocked to show, drawn into a
    // PDF without one (MakeDrawnPagesPdf) - a word-processing document as the
    // pages the viewer shows and a deck as its slides (PresentationPrintPages,
    // hidden slides left out). Each also goes
    // as pages to draw, for the printers that cannot read a PDF. Does nothing
    // where GetAvailableTools().print is false; a failure says why in a
    // message and on the info bar, a cancelled dialog says nothing.
    void Print();
    // Save as... (the toolbar's button, the menus, Ctrl+S): the Save dialog
    // for what is on show - a picture with its edits in any bitmap type, a
    // drawing in any vector or bitmap type, a recording or a video in the
    // types this build encodes, anything else as itself or as a similar type
    // (UltraCanvasFileLoader::AddConversionSaveTypes / ConvertFile). Does
    // nothing where GetAvailableTools().save is false; a failure says why in
    // a message and on the info bar.
    void ShowSaveDialog();
    // Asks for the password in a dialog over the viewer's window - again
    // when it is not right - and shows the file whole once it is.
    void Unlock();
    // Tries `password` on the shown file without asking: what Unlock does
    // with the answer. `error` says why when it is not Unlocked.
    MediaUnlockResult UnlockWithPassword(const std::string& password, std::string& error);
    // The passwords that unlocked files in the folder being browsed are
    // tried, without a word, on each protected file shown there - the one
    // that opened it first - before it is shown locked. They are held
    // zeroed-on-free, at most kMaxRememberedPasswords of them, and only for
    // that folder: opening another folder or a selection elsewhere forgets
    // them, and so does ForgetPasswords. SetRememberPasswords(false) keeps
    // none: every protected file asks each time it is shown.
    static constexpr size_t kMaxRememberedPasswords = 8;
    // Forgets the kept passwords, and shows a file showing unlocked locked
    // again. The viewer does this itself when the desktop session locks
    // (UltraCanvasSessionLock.h) and when its window has had no key or mouse
    // input for GetForgetPasswordsAfterIdle(), so neither a password nor an
    // opened document outlives the user stepping away.
    void ForgetPasswords();
    void SetRememberPasswords(bool remember);
    bool GetRememberPasswords() const { return rememberPasswords; }
    // How long the window may go without input before ForgetPasswords
    // (default ten minutes; zero never - the session lock still forgets).
    static constexpr std::chrono::seconds kDefaultForgetPasswordsAfterIdle{600};
    void SetForgetPasswordsAfterIdle(std::chrono::seconds idle);
    std::chrono::seconds GetForgetPasswordsAfterIdle() const { return forgetAfterIdle; }
    // What the viewer's idle timer runs: ForgetPasswords when there is
    // something to forget and the window has been idle that long. True when
    // it forgot. A host that measures idleness its own way calls
    // ForgetPasswords instead.
    bool ForgetPasswordsIfIdle();
    // The shown file is password-protected and showing whole: opened with
    // its password, typed or kept. The info bar says "unlocked" beside its
    // kind, and the Details say so.
    bool IsUnlocked() const { return unlocked; }

    // ===== HOST SETTINGS =====
    // A gear at the right end of the info bar, beside Details, that runs
    // `action` - the host's settings (UltraViewer's: how long before the
    // passwords are forgotten). Hidden while no action is set; an empty one
    // hides it again.
    void SetSettingsAction(std::function<void()> action, const std::string& tooltip = "Settings");

    // ===== KEYBOARD =====
    // Give the widget the window keyboard focus, so the browsing keys work
    // without clicking into it first.
    bool FocusForKeyboard();
    // Whether the widget takes the keyboard focus when it is added to a window
    // (default true). Turn it off when the host wants to place the initial
    // focus itself.
    void SetGrabFocusOnAttach(bool grab) { grabFocusOnAttach = grab; }
    bool GetGrabFocusOnAttach() const { return grabFocusOnAttach; }

    bool AcceptsFocus() const override { return true; }
    void SetWindow(UltraCanvasWindowBase* win) override;
    bool OnEvent(const UCEvent& event) override;
    // A finger's swipe to the next or the previous file (CanSwipe).
    bool CanScrollByTouch(int dx, int dy) const override;
    bool ScrollByTouch(int dx, int dy) override;
    bool EndScrollByTouch(float vx, float vy) override;
    bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;
    // Lays the children out, then fits the Details panel over the active view
    // (and the loading ring over the middle of the display).
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;
    // Draws the children; the first frame drawn while a file is loading
    // (OpenFileWhenShown) sends it on its way.
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    // Whether a path is a media file this viewer can display.
    static bool IsSupportedMedia(const std::string& path);
    // Which view a file opens in, from its name alone - nothing is read. An
    // unknown extension answers Image (what the viewer tries last), so ask
    // IsSupportedMedia first when that matters. A host uses it to decide
    // what is worth fetching before it can be shown: UltraFiler downloads a
    // picture, a vector drawing or a 3D model from a remote drive to preview
    // it, and not a two-hour video.
    static MediaKind ClassifyFile(const std::string& path);
    // Whether a file the viewer shows as Text is a page it renders rather
    // than its source: .html / .htm / .xhtml / .xht / .shtml, and an .xml
    // whose content is XHTML (an <html> root or the XHTML DOCTYPE - the
    // start of the file is read for that). Other XML stays source text.
    static bool IsHtmlFile(const std::string& path);
    // An e-mail message (.eml, Apple Mail's .emlx, an Outlook .msg) shown as
    // the message - header, body rendered, attachments listed with Open and
    // Save - in the same page view. A .msg must be a compound file (another
    // program's .msg is text). An .eml / .emlx needs UltraNet's MIME reader
    // (ULTRACANVAS_HAS_NET); without it they are text.
    static bool IsMailMessageFile(const std::string& path);
    // A saved web page (.mht / .mhtml) shown as the page it saved, its style
    // sheets and pictures read from the archive's own parts. False without
    // UltraNet's MIME reader, as IsMailMessageFile.
    static bool IsWebArchiveFile(const std::string& path);
    // PowerPoint (.pptx, .pptm, .ppsx, .ppsm, .potx, .potm; the 97-2003 .ppt,
    // .pps, .pot) and OpenDocument (.odp, .otp, .fodp) decks, by name. Shown
    // in the document view as their slides, or in the text view as the
    // outline of their slides - each slide's number and title, its bullets,
    // tables and notes - as UltraCanvasFileLoader::LoadTextDocument reads
    // them; a password-protected one is locked until Unlock, as a PDF is.
    static bool IsPresentationFile(const std::string& path);
    // Word-processing documents (.odt, .docx, .doc), by name. Shown in the
    // document view as their pages - laid out as print and PDF export lay
    // them out, on white paper, with headers, footers, pictures and tables -
    // with the PDF view's zoom, page strip and search. A password-protected
    // .docx or .odt is locked until Unlock, as a PDF is. False in a build
    // without the PDF view.
    static bool IsWordProcessingFile(const std::string& path);

    // ===== DETAILS PANEL =====
    // The panel the "Details" button opens over the display area: a group box
    // whose caption names what is shown ("Image information") and whose close
    // button (or Escape) closes it. Inside, file facts and, for images, the
    // file's own metadata (EXIF / IPTC / XMP / ICC / PNG text), laid out as
    // Markdown tables in a scrollable text area; for a GIF, its colour table
    // as a block of swatches under them. Works for every kind of file the
    // viewer shows. The text is built on opening and for each file loaded
    // while it is open.
    void SetDetailsVisible(bool visible);
    void ToggleDetails() { SetDetailsVisible(!IsDetailsVisible()); }
    bool IsDetailsVisible() const;

private:
    void BuildUI(float w, float h);
    // Push the PDF-specific display settings (page-inventory thumbnail width,
    // wheel zoom) onto the PDF view. No-op without the PDF backend.
    void ApplyPDFViewSettings();
    void LoadCurrent(bool animated);
    // Drop the document each display backend is holding (PDF engine, e-book
    // engine, text buffer, the shown bitmap). Playback is stopped separately by
    // StopPlayback(); the video / audio backends offer no stronger release.
    void ReleaseViewBackends();
    // Start playback of a freshly loaded (or already shown) video according
    // to videoPreviewMode; no-op when the video backend is unavailable.
    void ApplyVideoPreviewToCurrent();
    void StopVideoClipTimer();
    void UpdateBreadcrumb();          // rebuild the folder path strip from currentFolder
    // Show the backdrop palette for a transparent image (and hide it for
    // everything else), and mark the swatch the current backdrop uses.
    void UpdateTransparencyPalette();
    // Work out the Auto backdrop for what is on show now (a transparent
    // picture's pixels, or the drawing in the vector view rasterized small),
    // when Auto is in force, then ApplyDrawingBackdrop().
    void RefreshAutoBackdrop();
    // The vector view's background: the strip's colour, or the Auto one.
    void ApplyDrawingBackdrop();
    // The zoom box reads the zoom on show: Fit, the step it is at, or the
    // percentage between steps; blank where nothing zooms.
    void UpdateZoomBox();
    // Mark the swatch matching the backdrop the surface is using (none when it
    // is a colour the palette does not hold).
    void SyncBackdropSelection();
    // Decide `tools` from what the current load put on show, then apply it.
    void UpdateToolAvailability();
    // Show only the toolbar groups `tools` allows (separators included) and
    // the adjustments panel only while it is open and colour applies.
    void ApplyToolAvailability();
    // Whether a file's pixels take the colour adjustments: a bitmap image.
    // Not a drawing (SVG, the vector formats), whose picture is rasterized
    // at whatever size it is shown, and not a document preview.
    static bool TakesColourAdjustments(const std::string& path);
    // What the surface shows `path` with: the viewer's adjustments for a
    // bitmap, none for anything else.
    MediaAdjustments SurfaceAdjustmentsFor(const std::string& path) const;
    void UpdateInfoBar();
    // The info bar's zoom label: "128%", or down when percent is 0 (what is
    // shown does not zoom).
    void SetInfoZoom(double percent);
    // The shown video's technical facts: its headers read once per file
    // (ReadVideoFileInfo), with what the playback backend reports filling the
    // gaps of a container that reader does not know (WMV, MPEG-TS).
    const VideoFileInfo& ShownVideoInfo(const std::string& path);
    // The shown sound's facts and tags, read once per file
    // (ReadAudioFileInfo), the player's length filling in for a format that
    // reader does not know.
    const AudioFileInfo& ShownAudioInfo(const std::string& path);
    // Unlock's question; `note` heads it when it is asked again.
    void AskForPassword(const std::string& note);
    // What a locked PDF shows: a note in the text view.
    void ShowLockedPDFNote(const std::string& path);
    // A deck's outline (Markdown) in the read-only text view.
    void ShowOutlineInTextView(const std::string& markdown);
    // Shows `plain` - "Key: value" lines, as the Details panel takes them -
    // in noteView, in place of the text view.
    void ShowNote(const std::string& plain);
    void UpdateDetailedInfo();
    // Hand the Details panel its text: "Title\n\nKey: value" lines (plus any
    // "## " / "### " headings). The title becomes the panel's caption, the
    // rest Markdown tables. The palette block is cleared; UpdateDetailedInfo
    // fills it afterwards for a GIF.
    void ShowDetailsText(const std::string& plain);
    // The block of swatches under the Details text: `colours` with
    // `caption` above them, or hidden when `colours` is empty.
    void ShowDetailsPalette(const std::vector<Color>& colours, const std::string& caption);
    void ApplyAdjustments();          // push `adjustments` to the surface
    // Put every adjustment control back to its default without firing one
    // re-render per control (the callbacks are suppressed while they move).
    void ResetAdjustments();
    // Open the Curves dialog on the current image: live preview while the
    // curve is dragged, Cancel restores the curves the viewer had.
    void ShowCurvesDialog();
    // Histogram of the shown image for the Curves dialog backdrop, one bin per
    // 8-bit level per channel. Empty when there is no image (or no libvips).
    void FillCurveHistograms(UltraCanvasCurvesDialog& dialog) const;
    // The PDF of the word-processing document on show - the pages the
    // document view shows, kept for Print; empty for anything else.
    std::vector<uint8_t> shownDocumentPdf;
    void ShowImageSaveDialog();
    // Anything without a dialog of its own here: the file's own type and the
    // similar ones FileLoader converts it to (AddConversionSaveTypes).
    void ShowConvertedSaveDialog();
    // ... written: the file copied or converted, a sheet as it is on show;
    // asks before a password-protected file is saved without its password.
    void SaveConverted(const std::string& source, const std::string& target);
    void ShowDrawingSaveDialog(std::shared_ptr<VectorStorage::VectorDocument> drawing);
    void ShowAudioSaveDialog();
    void ShowVideoSaveDialog();
    // The drawing Save writes for the file on show: the vector view's, or -
    // an SVG the image pipeline rasterized, not turned or mirrored - the file
    // read through FileLoader. Null when Save writes the picture instead.
    std::shared_ptr<VectorStorage::VectorDocument> DrawingToSave() const;
    // Whether Save as... has something to write for a recording: it decodes
    // and this build encodes some audio type.
    static bool CanSaveAudioFile(const std::string& path);
    // ... and for a video: it decodes and a converter writes some video type
    // (UltraCanvasFileLoader::GetVideoSaveExtensions).
    static bool CanSaveVideoFile(const std::string& path);
    // A video saved in another type takes as long as encoding it does, so
    // ConvertVideoFile runs on a thread of its own (VideoSaveJob, in the
    // .cpp) while a progress window with Cancel follows it from a timer.
    struct VideoSaveJob;
    // `repair`: RepairVideoFile instead of ConvertVideoFile, same window.
    void StartVideoSave(const std::string& source, const std::string& target, bool repair = false);
    void PollVideoSave();
    void FinishVideoSave();
    void StopVideoSave();   // cancels and waits: the viewer is going away
    void HandleDroppedFiles(const std::vector<std::string>& files);
    // The zoom box's percentage, routed like ZoomIn / ZoomOut / ZoomToFit.
    void ZoomPercentAction(double percent);
    // The vector drawing view while it is the one showing, else null.
    UltraCanvasVectorElement* ActiveVectorView() const;
    void ShowView(MediaKind kind);    // toggle child visibility for the kind
    // Detach and forget the current plugin-built view, if any.
    void DropPluginView();
    static bool IsDocumentFile(const std::string& path);   // PDF (and other docs)
    static bool IsSpreadsheetFile(const std::string& path); // ODS / CSV / TSV
    static bool IsModelFile(const std::string& path);       // STL 3D models
    static bool IsEBookFile(const std::string& path);       // EPUB / FB2 / MOBI / AZW
    // ttf / otf / ttc / woff / Type 1 / bitmap fonts. Shown as a browsable
    // grid of the font's own glyphs; the file need not be installed.
    static bool IsFontFile(const std::string& path);
    static bool IsUCDFile(const std::string& path);         // UltraCanvas Document (*.ucd)
    // Vector documents shown through the preview bitmap they carry inside
    // themselves (Xara .xar/.web/.wix, CorelDRAW .cdr/.cdt, PostScript
    // .eps/.epsf/.epsi/.ps/.ai) - the formats with no renderer that works
    // without a window. SVG is NOT one of these: the image pipeline
    // rasterizes it, so it is an image file here.
    static bool IsVectorDocumentFile(const std::string& path);
    // Bitmaps and vector graphics the image pipeline rasterizes (SVG through
    // librsvg). Checked before IsTextFile so markup-based image formats show
    // their picture rather than their source code.
    static bool IsImageFile(const std::string& path);
    static bool IsTextFile(const std::string& path);        // text / source / markdown
    static bool IsVideoFile(const std::string& path);
    static bool IsAudioFile(const std::string& path);

    // ----- keyboard plumbing -----
    // Browsing / view keys, shared by OnEvent() (focus is on the widget or one
    // of its controls, so the event bubbles here) and by the window key filter
    // (focus is nowhere, or on a display view that would swallow the key).
    // An Escape it takes on the way down, it takes on the way up as well
    // (swallowEscapeRelease); the keys themselves are HandleViewerKeyDown's.
    bool HandleViewerKey(const UCEvent& event);
    bool HandleViewerKeyDown(const UCEvent& event);
    bool HandleFilteredKey(const UCEvent& event);
    // The display-only text area under a window point - the open Details
    // panel's text, else the shown text view or note - or null. A press there
    // gives the widget the keyboard focus (those areas never take it), so
    // Ctrl+C copies the text selected with the mouse instead of reaching
    // whatever held the focus before (in UltraFiler the file display, which
    // would copy the files).
    UltraCanvasTextArea* SelectableTextAt(const Point2Di& windowPoint) const;
    // Ctrl+C / Ctrl+Insert / Ctrl+A for the display-only text areas: copy the
    // selection (the Details panel's first, then the text view's) or select
    // all of the area last pressed in. False when the key is none of those or
    // there is nothing to copy, so the key goes on as before.
    bool HandleTextCopyKey(const UCEvent& event);
    void InstallKeyFilter();
    void RemoveKeyFilter();
    std::string KeyFilterId() const;
    // The child element showing the current file (surface, PDF view, …).
    UltraCanvasUIElement* ActiveViewElement() const;
    // True when `element` is one of the display views (not a toolbar control).
    bool IsDisplayView(const UltraCanvasUIElement* element) const;
    // The HTML page view, or any element of the page built inside it.
    bool IsInWebView(const UltraCanvasUIElement* element) const;
    // Visible with every ancestor visible (IsVisible() is per-element only).
    bool IsEffectivelyVisible() const;
    // The active view uses the bare arrow keys itself (spreadsheet cells), so
    // browsing needs the Alt modifier while it is showing.
    bool ActiveViewUsesArrowKeys() const { return activeKind == MediaKind::Sheet; }
    // Space starts and pauses the slideshow - but not on a spreadsheet, whose
    // key it is, nor on an HTML page, which it scrolls; there it only pauses
    // the slideshow that plays.
    bool SpaceTogglesSlideshow() const {
        if (ActiveViewUsesArrowKeys()) return false;
        return slideshowPlaying || activeKind != MediaKind::Text || !webShown;
    }
    // One labelled slider of the adjustments panel. The label carries the live
    // value, the slider is continuous over [minV, maxV], and the control
    // registers itself with `adjustResetters` so Reset puts it back.
    std::shared_ptr<UltraCanvasUIElement> BuildAdjustSlider(
            const std::string& id, const std::string& caption,
            float minV, float maxV, float value, std::function<void(float)> onChange);
    static std::vector<std::string> EnumerateFolder(const std::string& folder);

    std::vector<std::string> playlist;
    size_t currentIndex = 0;
    std::string currentFolder;     // folder the breadcrumb reflects
    bool presentationOutline = false;   // decks as their outline, not their slides
    // The slide show, and what it put aside to fill the screen.
    bool presenting = false;
    bool presentingRestoreTopBars = true, presentingRestoreInfoBar = true, presentingRestoreThumbs = true;
    bool presentingRestoreFullscreen = false;
    // Full screen, and what it put aside (SetFullScreen).
    bool fullScreen = false;
    bool fullScreenRestoreTopBars = true, fullScreenRestoreInfoBar = true;
    bool fullScreenRestoreWindow = false;   // the window was full screen already
    // An Escape the viewer took on its way down (out of full screen, the
    // slide show, the Details): its release is not passed on, or a host
    // that closes on Escape - UltraCanvasMediaViewerWindow - closes too.
    bool swallowEscapeRelease = false;
    // The viewer's right-click menu while it is up.
    std::shared_ptr<UltraCanvasMenu> contextMenu;
    // A press at `windowPoint` lands on the display itself - not on the bars,
    // the Details panel or a menu (the slideshow's click-to-pause, the
    // context menu).
    bool IsOnDisplayArea(const Point2Di& windowPoint) const;
    // The slideshow button's icon and tooltip follow the state: play, pause.
    void SyncPlayButton();
    bool playButtonShowsPause = false;
    // A deck shown as its slides (not locked, not as its outline).
    bool ShowingSlides() const;
    bool topBarsVisible = true;    // breadcrumb + toolbars, or the phone header, above the surface
    bool infoBarVisible = true;    // the info bar under it

    // ----- The phone layout (SetPhoneLayout) -----
    void BuildPhoneHeader();
    void UpdatePhoneHeader();           // the caption of the file on show
    void AddPhoneMenuItems(UltraCanvasMenu& menu);
    void OpenMoreMenu();                // under the header's button
    bool phoneLayout = false;
    bool phoneBarsHidden = false;
    std::function<void()> backAction;
    CaptionProvider captionProvider;
    std::shared_ptr<UltraCanvasContainer> phoneHeader;
    std::shared_ptr<UltraCanvasButton>    backButton;
    std::shared_ptr<UltraCanvasButton>    moreButton;
    std::shared_ptr<UltraCanvasLabel>     captionTitle, captionDetail;
    std::shared_ptr<ButtonStyle> desktopBarButton;   // the info bar's icon buttons outside it

    std::shared_ptr<UltraCanvasBreadcrumb>   breadcrumb;
    std::shared_ptr<UltraCanvasToolbar>      toolbar;   // browse / slideshow / view / edit
    std::shared_ptr<UltraCanvasContainer>    adjustPanel;
    std::shared_ptr<UltraCanvasMediaSurface> surface;
    std::shared_ptr<UltraCanvasColorSwatchBar> backdropBar;   // under the picture
    std::shared_ptr<UltraCanvasContainer>    bottomBar;
    std::shared_ptr<UltraCanvasLabel>        infoLabel;
    std::shared_ptr<UltraCanvasLabel>        zoomLabel;     // the zoom, right of the info text: never cut off
    bool fileOpened = false;    // the text, sheet, model, book, font ... view read the file on show (Save as)
    bool sheetEdited = false;   // the sheet on show was changed since it was opened
    bool audioOpened = false;   // the player opened the recording on show (Save as)
    bool videoOpened = false;   // ... and the video on show
    std::shared_ptr<VideoSaveJob> videoSaveJob;   // a video being saved (StartVideoSave)
    std::shared_ptr<UltraCanvasButton>       playButton;
    // Alternate views shown instead of the image surface, depending on the
    // current file's kind. Held as the base type so the public header need not
    // include the PDF / audio / video plugins; each is only constructed when its
    // backend is compiled in. `activeKind` marks which view is live.
    std::shared_ptr<UltraCanvasUIElement>    pdfView;       // UltraCanvasPDFView
    std::shared_ptr<UltraCanvasUIElement>    sheetView;     // UltraCanvasSpreadsheet
    std::shared_ptr<UltraCanvasUIElement>    modelView;     // UltraCanvasSTLElement (3D)
    std::shared_ptr<UltraCanvasUIElement>    textView;      // UltraCanvasTextArea (read-only)
    // The viewer's own note about a file it shows no picture of - a *.ucd's
    // header summary, a locked PDF's - in the viewer's dark colours, laid
    // out like the Details panel (UltraCanvasTextArea, Markdown). Shown in
    // the text view's place (activeKind Text) by ShowNote; `noteShown` says so.
    std::shared_ptr<UltraCanvasUIElement>    noteView;
    bool noteShown = false;
    // An HTML page (IsHtmlFile) rendered as a browser shows it, local files
    // only (UltraCanvasWebView). Shown in the text view's place (activeKind
    // Text); `webShown` says so.
    std::shared_ptr<UltraCanvasUIElement>    webView;
    bool webShown = false;
    // The parts of the saved web page (.mht) on show, which its style sheets
    // and pictures are answered from (cleared with the page).
    std::shared_ptr<struct MediaViewerWebArchive> webArchive;
    // A message's attachment links: Open writes it to a temporary folder and
    // shows it in attachmentWindow when the viewer shows its kind, else in
    // the system's application - never a program or script, which is only
    // offered to be saved; Save asks where (UltraCanvasFileLoader).
    void OpenAttachment(size_t index);
    void SaveAttachment(size_t index);
    std::shared_ptr<class UltraCanvasMediaViewerWindow> attachmentWindow;
    std::shared_ptr<UltraCanvasUIElement>    bookView;      // UltraCanvasEBookViewer
    std::shared_ptr<UltraCanvasUIElement>    fontView;      // UltraCanvasFontViewer
    std::shared_ptr<UltraCanvasUIElement>    vectorView;    // UltraCanvasVectorElement
    // Whatever element a registered graphics plugin builds for the current
    // file, for the drawings no reader turns into a VectorDocument (the
    // CorelDRAW files libcdr parses, and anything else a plugin claims).
    // Rebuilt per file, unlike the fixed views above, because the plugin
    // decides the type - so it is added as a child on load and dropped on
    // the next one.
    std::shared_ptr<UltraCanvasUIElement>    pluginView;
    std::shared_ptr<UltraCanvasUIElement>    videoPlayer;   // UltraCanvasVideoPlayerElement
    std::shared_ptr<UltraCanvasUIElement>    audioPlayer;   // UltraCanvasAudioPlayerElement
    // The Details panel (UltraCanvasGroupBox), positioned absolutely over the
    // display area; see SetDetailsVisible(). It holds the text
    // (UltraCanvasTextArea in MarkdownHybrid mode) and, for a GIF, a caption
    // and the palette (UltraCanvasColorSwatchBar).
    std::shared_ptr<UltraCanvasUIElement>    detailsView;
    std::shared_ptr<UltraCanvasUIElement>    detailsText;
    // The display-only text area the mouse last went down in (Ctrl+A target).
    UltraCanvasTextArea*                     lastPressedText = nullptr;
    std::shared_ptr<UltraCanvasUIElement>    detailsPaletteCaption;
    std::shared_ptr<UltraCanvasUIElement>    detailsPalette;
    std::string detailsMarkdown;   // what detailsText shows for the current file
    std::string detailsPaletteText; // the caption's text with no swatch under the pointer
    MediaKind activeKind = MediaKind::Image;

    // Details text for the current UCD container (empty when the current file
    // is not a *.ucd). Feeds the Details panel instead of the image/text details.
    std::string ucdDetails;

    // The shown file is password-protected and not unlocked: which kind,
    // so Unlock knows how to open it (see IsLocked()).
    enum class MediaLock { NotLocked, UCDImage, PDF, Presentation, WordDocument };
    MediaLock locked = MediaLock::NotLocked;
    bool unlocked = false;            // ... or it is, and was opened with its password (IsUnlocked)
    bool askingForPassword = false;   // Unlock's question is up
    // Unlock's passwords for the folder being browsed (see ForgetPasswords).
    bool rememberPasswords = true;
    std::string passwordFolder;                                          // where they belong
    std::vector<std::shared_ptr<UltraCryptSecureBuffer>> rememberedPasswords;   // newest first
    std::map<std::string, std::shared_ptr<UltraCryptSecureBuffer>> passwordForFile;   // the one that opened it
    std::set<std::string> noRememberedPasswordFits;   // tried with all of them; until another is kept
    // Keeps `password` for the folder `path` is in, as the one that opens it.
    void RememberPassword(const std::string& path, const std::string& password);
    // The shown file is locked: the kept passwords, tried without asking.
    void UnlockFromRememberedPasswords();
    // Forgets the passwords when `folder` is not the one they belong to.
    void KeepPasswordsOnlyFor(const std::string& folder);
    // The passwords go; what they opened stays shown (ForgetPasswords relocks it).
    void DropKeptPasswords();
    // Watched for the user's absence - the session lock, the idle timer -
    // exactly while a password is kept or a file is shown unlocked.
    void UpdateAbsenceWatch();

    // ----- Loading (OpenFileWhenShown) -----
    // Shows the loading state for `path` and keeps `open` until a frame of it
    // has been drawn (Render) - or a moment has passed without one.
    void BeginLoading(const std::string& path, std::function<void()> open);
    // The loading state goes (the ring stops, "No media" is back): the file
    // is being opened, or something else replaced it.
    void EndLoading();
    void SchedulePendingOpen(unsigned delayMs);
    void RunPendingOpen(unsigned generation);
    void ShowLoadingRing(bool on);
    std::string loadingPath;

    // ----- Files on request (SetFilesOnRequest) -----
    // An entry of `playlist` is "" until its file has been fetched.
    FileRequest fileRequest;
    unsigned listGeneration = 0;        // an answer for an earlier list is dropped
    std::set<size_t> requestedFiles;    // asked for, not answered
    std::set<size_t> missingFiles;      // answered with ""
    bool fetchingCurrent = false;       // the current one is on its way
    void RequestListFile(size_t index);
    void FetchCurrent();

    // ----- Files a cloud provider has not put on the device (iOS) -----
    // The folder lists them (EnumerateFolder), and the one reached is
    // downloaded under the loading ring before it is opened. Its neighbours
    // are not fetched ahead: only what is looked at is downloaded.
    std::string downloadingPath;            // the current one, on its way
    // Came while asked for: shown, even where the provider goes on calling
    // one out of date (an older copy is here and the newest could not be
    // had), which would otherwise download it again at every LoadCurrent.
    std::set<std::string> downloadedFiles;
    bool NeedsDownloading(const std::string& path) const;
    void DownloadCurrent();
    // Another list takes over: nothing of this one's is waited for.
    void ForgetFileList();

    // ----- The swipe -----
    struct Neighbour {
        size_t index = 0;
        std::string path;
        Size2Df bounds;                 // the surface it was fitted to
        std::shared_ptr<UCImage> image;
        std::shared_ptr<UCPixmap> pixmap;
    };
    std::vector<Neighbour> neighbours;  // the ready ones, at most two
    bool neighboursWanted = false;      // a finger is in use
    std::thread neighbourWorker;        // decodes one; joined before the next and at the end
    bool neighbourWorking = false;
    void PrepareNeighbours();
    void NeighbourDone(unsigned generation, Neighbour done);
    const Neighbour* FindNeighbour(size_t index) const;
    bool HasStep(int step) const;       // the file `step` away exists (no going round)
    void ShowSwipe(double offset);
    void SettleSwipe(int step);         // slide on to that file, or back (0)
    void FinishSettling();
    void CancelSwipe();
    bool swiping = false;               // a finger is on it
    double swipeDistance = 0.0;         // how far it went
    TimerId settleTimer = 0;
    int settleStep = 0;
    double settleFrom = 0.0, settleTo = 0.0;
    std::chrono::steady_clock::time_point settleStart;
    std::function<void()> pendingOpen;
    unsigned openGeneration = 0;        // which BeginLoading a scheduled open belongs to
    bool pendingOpenScheduled = false;  // the after-a-frame open is on its way
    std::shared_ptr<UltraCanvasUIElement> loadingIndicator;   // UltraCanvasBusyIndicator
    std::string lastReportedFile;       // what onCurrentFileChanged said last
    void ReportCurrentFile(const std::string& path);

    std::chrono::seconds forgetAfterIdle = kDefaultForgetPasswordsAfterIdle;
    std::chrono::steady_clock::time_point lastActivity = std::chrono::steady_clock::now();   // last key or mouse input
    bool tryingKeptPasswords = false;   // UnlockWithPassword is called by UnlockFromRememberedPasswords
    TimerId idleTimer = 0;
    SessionLockListenerId sessionLockListener = 0;
    std::shared_ptr<UltraCanvasButton> unlockButton;   // in the info bar
    std::shared_ptr<UltraCanvasButton> repairButton;   // in the info bar: a damaged video
    std::shared_ptr<UltraCanvasButton> detailsButton;  // ... the Details
    std::shared_ptr<UltraCanvasButton> settingsButton; // ... and the host's settings (SetSettingsAction)
    std::function<void()> settingsAction;

    MediaAdjustments adjustments;
    // The tools the shown file takes (see GetAvailableTools()).
    MediaViewerTools tools;
    // The adjustments toggle is on. The panel is visible only while colour
    // applies to the shown file, so this remembers it across a video or a PDF.
    bool adjustPanelOpen = false;
    // Puts each adjustment control back to the value it was built with.
    std::vector<std::function<void()>> adjustResetters;
    // True while ResetAdjustments() moves the controls: their callbacks must
    // not each trigger a re-render of the image.
    bool suppressAdjustCallbacks = false;
    // The open Curves dialog, if any (it deletes itself when closed).
    std::weak_ptr<UltraCanvasCurvesDialog> curvesDialog;
    // The curves in force when the Curves dialog opened, restored on Cancel.
    ToneCurveSet curvesBeforeDialog;

    bool   slideshowPlaying = false;
    double slideshowIntervalSec = 5.0;
    TimerId slideshowTimer = 0;
    bool   autoReplay = false;
    void StartSlideshowByUser();
    std::shared_ptr<UltraCanvasButton> replayButton;

    VideoPreviewMode videoPreviewMode = VideoPreviewMode::Autoplay;
    float videoPreviewClipSec = 5.0f;
    TimerId videoClipTimer = 0;        // ends the muted PreviewClip playback
    // A finished PreviewClip stays muted while it sits paused; the sound comes
    // back when the user resumes it themselves (the video element's onPlay).
    bool videoClipUnmutePending = false;
    // ShownVideoInfo's last read, and the file (path and size) it is for.
    VideoFileInfo videoFileInfo;
    std::string videoFileInfoPath;
    uintmax_t videoFileInfoSize = 0;
    VideoFileInfo shownVideoInfo;      // videoFileInfo plus the backend's facts
    // ShownAudioInfo's last read, and the file (path and size) it is for.
    AudioFileInfo audioFileInfo;
    std::string audioFileInfoPath;
    uintmax_t audioFileInfoSize = 0;
    bool audioFileInfoRead = false;    // the reader knew the format
    AudioFileInfo shownAudioInfo;      // audioFileInfo plus the player's length
    MediaTransition transition = MediaTransition::CrossFade;
    int transitionDurationMs = 450;

    // PDF page inventory: absolute pixel width or a share of the viewer width
    // (see SetPDFThumbnailWidth / SetPDFThumbnailWidthFraction).
    bool  pdfThumbAbsolute     = false;
    int   pdfThumbWidthPx      = 56;
    float pdfThumbWidthFraction = 0.25f;
    bool  documentWheelZoom    = true;   // plain wheel zooms the PDF page
    // The surface's size the info bar last reported for: a resize changes
    // the fit, so the zoom it shows (Arrange refreshes it).
    Size2Df infoBarSurfaceSize{0.0f, 0.0f};
    bool  transparencyPaletteEnabled = true;  // backdrop strip under the picture

    bool grabFocusOnAttach = true;   // claim the keyboard when attached to a window
    bool keyFilterInstalled = false; // window key filter (and input-activity watch) is live
};

// ===== FACTORY =====
inline std::shared_ptr<UltraCanvasMediaViewer> CreateMediaViewer(
        const std::string& identifier, float x, float y, float w, float h) {
    return std::make_shared<UltraCanvasMediaViewer>(identifier, x, y, w, h);
}

// The viewer in the element registry (UltraCanvasElementPlugins.h) as
// "media-viewer" (category Widget): compiled into the core by default, or the
// ultracanvas-widget-media-viewer runtime module when ULTRACANVAS_WIDGETS
// leaves MediaViewer out.
struct UCElementDescriptor;
UCElementDescriptor MakeMediaViewerDescriptor();
void RegisterMediaViewerElement();

} // namespace UltraCanvas
