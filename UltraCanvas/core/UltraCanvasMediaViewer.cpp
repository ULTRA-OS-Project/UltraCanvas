// core/UltraCanvasMediaViewer.cpp
// Implementation of the comprehensive media / photo / document viewer widget.
// See UltraCanvasMediaViewer.h for the feature overview.
// Version: 1.48.0 - the corners are the theme's
// Version: 1.47.0 - a folder's files iCloud has not put on the device are in the list too, as
//                  the files they stand for, and each is downloaded under the loading ring when
//                  it is reached (DownloadCurrent); its neighbours are not fetched ahead, and a
//                  slide show waits for it (iOS)
// Version: 1.46.2 - Space scrolls an HTML page; Space with Ctrl, Alt or Super is a shortcut (the next keyboard
//                   layout), not the slideshow or the next slide
// Version: 1.46.1 - the picture adjustments' sliders are reached by Tab; after a drag Left / Right still browse
// Version: 1.46.0 - the Details panel's text and the note view keep their dark colours under a light
//                   theme (they followed it and turned into a white page inside the dark frame);
//                   the picture takes a wheel event's measured travel (OnWheelTravel), on Wayland
//                   and the web too
// Version: 1.45.2 - the phone's menu offers "Fit to screen" only where it changes something (IsZoomedToFit)
// Version: 1.45.1 - the phone layout's texts in the theme's sizes (PhoneText), a third smaller than before
// Version: 1.45.0 - every text the viewer shows goes through Tr: the toolbar's tooltips, the zoom and
//                   transition boxes (their callbacks look the chosen text up in the list the box was filled
//                   from), the adjustment captions, the Details pane (labels, headings and values; sizes
//                   through FormatFileSize as in the bar), the UCD summary, the mail view's own words and
//                   its attachment dialogs, and the error and status notes
// Version: 1.44.1 - the information bar reads in the person's language: what the file is (VIDEO, FONT,
//                   DRAWING ...), password-protected / unlocked, page n / m, fps, bit depth, channels, a
//                   damaged clip's reason, a picture that cannot be decoded; sizes as the language writes them
// Version: 1.44.0 - right-click on the path bar: Open folder (in the file manager, with the file
//                   on show selected), Copy path
// Version: 1.43.0 - Save as for every kind of file, as a similar type: documents, pages, text, decks,
//                   sheets, e-books, 3D models and .ucd through FileLoader's ConvertFile; always on
//                   the toolbar beside Print (greyed with nothing to save), in both menus, and Ctrl+S
// Version: 1.42.0 - the phone layout (SetPhoneLayout): header, touch-sized bar, a menu of one list
// Version: 1.41.0 - a finger's swipe turns to the next or previous file: the picture follows it
//                   with its neighbour, decoded on a thread, beside it (ScrollByTouch,
//                   EndScrollByTouch); SetFilesOnRequest fetches a list's files when reached;
//                   a finger's tap turns no page and a fitted picture is not dragged off its place
// Version: 1.40.0 - Save image as and Save drawing as give the picture to the dialog's Settings for their
//                  preview; GetProcessedPixels draws a drawing for a size, as SaveProcessed does
// Version: 1.39.2 - the Curves dialog opens over the viewer's window, on its monitor (it had no
//                   parent, so the window system placed it, often on another screen)
// Version: 1.39.1 - a font's information line counts its glyphs and names its face in the person's
//                   language (TrN / TrF), as the font viewer's own line does
// Version: 1.39.0 - the info bar, the adjustment captions and the palette caption keep the dark look
//                   in either theme (KeepDarkChrome): following a light theme, the info text was
//                   dark on the dark bar; the zoom is a label of its own (MV_InfoZoom) that does
//                   not shrink; the wheel zooms the picture by the travel the event measured
// Version: 1.38.0 - ZoomIn / ZoomOut / ZoomToFit are public (were the toolbar's ZoomInAction ...);
//                   a touchpad's stream of wheel events zooms the picture by a third of a notch each
// Version: 1.37.0 - full screen (SetFullScreen; the toolbar's button, F11, Display > Full screen in the
//                   right-click menu ShowContextMenu; Escape ends it, its release swallowed); the
//                   slideshow button shows pause while it plays; a click on the picture pauses it
// Version: 1.36.0 - a damaged MP4 / MOV: what is wrong in the Details (File structure: the boxes,
//                   the damage in plain words) and on the info bar; Repair (info bar, toolbar)
//                   writes a copy that plays through FileLoader's RepairVideoFile, on the Save
//                   as job's thread behind its progress window (RepairVideo)
// Version: 1.35.0 - audio: ReadAudioFileInfo (ShownAudioInfo) - length, sample rate, channels, bit
//                   depth, bit rate, encoder and the tags (title, artist, album, track, cover ...) in
//                   the Details panel; artist, title, codec and length on the info bar
// Version: 1.34.0 - Details say only what is true of the file: an SVG by its own size, view box and
//                   markup metadata (UltraCanvasSvgFileInfo); no Metadata section without any; a GIF
//                   indexed with its transparency; the file's bit depth; a resolution only when set
// Version: 1.33.0 - Auto-replay: the repeat toggle; a clip or sound that ends moves on, the slideshow
//                   waits for it, and the list starts again at the front (off: the slideshow stops
//                   on the last entry)
// Version: 1.32.0 - the folder path bar in UltraFiler's design: arrow segments, #0078D7 for the folder shown
// Version: 1.31.0 - a PowerPoint 97-2003 deck (.ppt, .pps, .pot) is a presentation too
// Version: 1.30.0 - a word-processing document (.odt, .docx, .doc) opens in the document view as its
//                   pages: read by UCWordDocumentIO, laid out by UltraCanvasRichTextEdit as its print
//                   and PDF export are, shown by the PDF view (zoom, page strip, search); a protected
//                   .docx / .odt waits for Unlock (MediaLock::WordDocument)
// Version: 1.29.0 - a presentation opens as its slides in the document view (UltraCanvasPresentationPages):
//                  zoom, thumbnails, page keys, search, its speaker notes on the info bar; the O key
//                  toggles the outline; F5 / Shift+F5 start the slide show (whole screen, Escape ends it)
// Version: 1.28.1 - the Unlock dialog shows the Unlock button's lock, centred above the password field
// Version: 1.28.0 - a presentation (.pptx and kin, .odp / .otp / .fodp) opens in the text view as
//                  the outline of its slides, rendered as Markdown, as a LaTeX file does
// Version: 1.27.1 - an empty video is left to the player, which refuses it now
// Version: 1.27.0 - Save as for a video the player opened: every type FileLoader's
//                  ConvertVideoFile writes, converted on a worker thread behind a progress
//                  ring with Cancel (ShowVideoSaveDialog, VideoSaveJob)
// Version: 1.26.0 - Save as for a drawing (every vector and bitmap type, the vector view
//                  too - an SVG had no Save where the image pipeline cannot read SVG)
//                  and for a recording (every audio type this build encodes)
// Version: 1.25.0 - MakeMediaViewerDescriptor / RegisterMediaViewerElement: "media-viewer" in the element
//                  registry, compiled in or as the ultracanvas-widget-media-viewer runtime module
// Version: 1.24.0 - video: ShownVideoInfo reads the clip's headers once per file
//                   (ReadVideoFileInfo) and fills the gaps from the backend's stream
//                   info; the info bar and the Details panel are built from it
// Version: 1.23.1 - the Curves dialog's histogram is counted by UltraCanvasHistogramModel, as
//                   UltraPaint's is; transparent pixels are left out
// Version: 1.23.0 - copying text: a press in the text view or the Details panel focuses
//                   the widget; Ctrl+C / Ctrl+Insert copy the selection (by key code, not
//                   the character Ctrl turns into a control code), Ctrl+A selects all
// Version: 1.22.0 - OpenFileWhenShown and its kin: a turning ring and the file's name
//                   while a file is on its way, opened after a frame of that is drawn;
//                   "No media" only when nothing was asked for; onCurrentFileChanged
// Version: 1.21.0 - the Details panel is a group box (the title as its caption, a close
//                   button), its text a size smaller, and a GIF's colour table under it
// Version: 1.20.1 - an opened attachment is kept in the per-user cache (opened-attachments),
//                   not the shared temporary folder, and its folder is swept a day later
//                   (DiskCache::SweepFolders, once a process)
// Version: 1.20.0 - Outlook messages (.msg) shown as messages; a message's attachments
//                   open (in a viewer window, else the system's application - never a
//                   program or script) and save from their links
// Version: 1.19.0 - saved web pages (.mht / .mhtml) shown as the page, from their own
//                   parts; Apple Mail messages (.emlx) as messages
// Version: 1.18.0 - e-mail messages (.eml) are shown as the message: its header, its
//                   body rendered (embedded pictures shown, remote ones never fetched)
//                   and its attachments listed
// Version: 1.17.0 - HTML / XHTML files, and XML that holds XHTML, are shown rendered
//                   in a web view (local files only, web links to the browser), not
//                   as their source - the Texter shows the source
// Version: 1.16.0 - TransparentImageBackground::Auto (the default): a backdrop picked per
//                   file from its pixels, under a picture and behind a drawing in the
//                   vector view, which the backdrop strip now serves too; the zoom box
//                   shows the zoom on show
// Version: 1.15.1 - a drawing in the vector view or a plugin's element (CorelDRAW) is
//                   named in the info bar and Details, not reported as "No media"
// Version: 1.15.0 - SetSettingsAction: a gear in the info bar for the host's settings
// Version: 1.14.0 - Unlock's passwords are forgotten, and an unlocked file locked again,
//                   when the session locks or the window has been idle (ten minutes by
//                   default); an unlocked file says "unlocked" in the info bar and Details
// Version: 1.13.0 - Unlock's passwords are kept for the folder being browsed and tried,
//                   without asking, on each protected file shown there
// Version: 1.12.1 - the viewer's notes - a *.ucd summary, a locked PDF's - are in its dark
//                   colours, laid out like Details (noteView), not on a white text page
// Version: 1.12.0 - password-protected files: a layered *.ucd image or a PDF that needs
//                   its password shows an Unlock button (info bar and toolbar, Enter)
//                   that asks for it - again when it is not right - and then shows it
//                   whole; a PDF that fails to open no longer leaves the last one shown;
//                   a PDF opens in the PDF view again, not as a vector drawing (ClassifyFile)
// Version: 1.11.0 - a layered *.ucd image (UCBitmap) is shown whole: its layers composited at
//                   full size (UCRasterDocument::LoadUCD), not the 256 px thumbnail; a
//                   password-protected one shows its thumbnail and the details say why
// Version: 1.10.0 - one compact toolbar row: flat buttons, 16 px icons, scrolls
//                   when the window is too narrow; the Details button lives in
//                   the info bar only
// Version: 1.9.1 - *.ucd: header and thumbnail through the UCD container engine; the
//                  encryption line names the key source the spec defines
// Version: 1.9.0
// Last Modified: 2026-12-31
// V1.9.0: Save image as offers FileLoader's types - every bitmap type this
//   build writes - instead of six of its own; and another size in a bitmap
//   type's Settings - the
//   picture's own, or for an SVG the size it is drawn at, a drawing having no
//   pixels of its own - and writes with the type's save settings at the size
//   chosen; a drawing is drawn again at that size, so it stays sharp.
// V1.8.0: IsPlayingMedia; images are read with UCImage::GetFresh, so a
//   picture saved over since it was last shown opens as it is now.
// V1.7.1: Save image as offers a name it can write - an SVG's stem as a PNG
//   instead of "<name>.svg", which libvips has no writer for - gives a typed
//   name without a written format ".png", and reports a failed save in a
//   message rather than only in the info bar.
// V1.6.0: Vector documents no renderer here can rasterize (Xara, CorelDRAW,
//   EPS/PostScript) are shown from the preview bitmap they carry inside
//   themselves, the way a *.ucd container is - so a file manager's detail pane
//   shows the drawing instead of folding away.
// V1.5.0: CloseFile() shows nothing and lets go of the file - playback stops and
//   every display backend releases its document, so a host preview pane can move,
//   rename or delete the file it was just showing. StopPlayback() alone never
//   released it, which made a move of the previewed file fail on Windows.
// V1.4.1: The PreviewClip ("5 s clip") video preview is silent for real. The
//   mute is applied before the source is opened (so the engine builds a muted
//   session instead of muting one that may already be wired for sound), and the
//   clip now stays muted when it pauses — the sound returns on the user's own
//   resume, not at a pause the backend may still be deferring.
// Author: UltraCanvas Framework

#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasElementPlugins.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraCanvasFolderAccess.h"   // files iCloud has not put on the device
#include "UltraCanvasMediaPrint.h"  // Print: a picture on its page, a PDF's pages
#include "UltraCanvasPresentationPrint.h"   // a deck's slides for the printer
#include "UltraCanvasRasterLayer.h"     // the picture as shown, as RGBA, for Print
#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"   // PrintDocumentWith...
#include "UltraCanvasFontViewer.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasMenu.h"            // the right-click menu (ShowContextMenu)
#include "UltraCanvasBreadcrumb.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSlider.h"
#include "../dialogs/UltraCanvasCurvesDialog.h"  // Curves (tone curve) editing window
#include "UltraCanvasColorSwatchBar.h"  // backdrop palette under transparent images
#include "UltraCanvasBusyIndicator.h"   // the ring while a file is on its way
#include "UltraCanvasProgressDialog.h"  // a video being saved: its progress and Cancel
#include "UltraCanvasGroupBox.h"        // the Details panel's frame, caption and close button
#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"     // GetResourcesDir, for the toolbar icons
#include "UltraCanvasFileLoader.h"   // FileDialogOptions, DialogResult, FileFilter
#include "UltraCanvasSvgFileInfo.h"
#include "UltraCanvasSpreadsheet.h"  // ODS / CSV / TSV (always built into the core lib)
#include "Models/STL/UltraCanvasSTLElement.h"  // STL 3D viewer (GL or 2D fallback)
#include "UltraCanvasModelPreview.h"    // which 3D formats this build reads
#include "UltraCanvasTextArea.h"      // text / source / markdown view
#include "UltraCanvasWebView.h"       // HTML pages, rendered
#include "UltraCanvasUtils.h"         // OpenURL, for a page's web links
#include "UltraCanvasOutlookMessage.h" // an Outlook .msg read as a message
#include "UltraCanvasCompoundFile.h"   // ... which is a compound file
#include "UltraCanvasMediaViewerWindow.h" // an attachment opened in a window of its own
#include "UltraCanvasFileAssociations.h"  // ... or in the application the system opens it with
#include "UltraCanvasAlert.h"
#include "UltraCanvasDiskCache.h"     // where an opened attachment is kept, and swept
#include "UltraCanvasTextUtils.h"     // Base64Encode, for a message's pictures
#ifdef ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetMime.h"    // an .eml read as a message
#endif
#include "UltraCanvasLanguageDetect.h" // the language of a .txt
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h" // .tex → rich document → markdown
#include "UltraCanvasPresentationPptx.h"   // IsPptxExtension: a deck → its outline → markdown
#include "UltraCanvasPresentationOdp.h"    // IsOdpExtension
#include "UltraCanvasPresentationPpt.h"    // IsPptExtension
#include "UltraCanvasPresentationPages.h"  // a deck's slides as the document view's pages
#include "UltraCanvasRichTextEdit.h"        // a word-processing document laid out as its printed pages
#include "UltraCanvasOfficeEncryption.h"   // CheckOfficePassword: a protected deck waits for Unlock
#include "UltraCanvasSyntaxTokenizer.h" // resolve source language from extension
#include "UltraCanvasEBookViewer.h"   // EPUB / FB2 / MOBI e-book view
#include "UltraCanvasEmbeddedPreview.h" // preview bitmap inside a vector document
#include "UltraCanvasUCDContainer.h"   // a *.ucd's header and thumbnail
#include "UltraCanvasRasterDocument.h"  // ... and a layered image's layers
#include "UltraCrypt/UltraCryptCore.h"   // Unlock's passwords, kept zeroed-on-free
#include "miniz.h"                      // which reach the image surface as a PNG
#include "UltraCanvasSupportedFormats.h" // what the image pipeline can rasterize
#include "UltraCanvasVectorPreview.h"   // the readers a registered plugin lends core
#include "UltraCanvasVectorElement.h"   // the view a drawing is shown in
#include "UltraCanvasVectorRaster.h"     // what a registered plugin can draw
#include "UltraCanvasGraphicsPluginSystem.h" // LoadGraphicsFile, for a plugin view
#include "Documents/eBook/TXTEngine.h" // RegisterBuiltinEBookEngines (idempotent)
#ifdef ULTRACANVAS_PLUGIN_PDF
#include "Plugins/Documents/UltraCanvasPDFView.h"
#endif
#ifdef ULTRACANVAS_ENABLE_VIDEO
#include "UltraCanvasVideoPlayerElement.h"
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
#include "UltraCanvasAudioPlayerElement.h"
#endif
// Always: file classification asks the codec registry what this build can
// play, and with neither backend compiled in it correctly answers "nothing".
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <mutex>
#include <thread>
#include <sstream>

namespace fs = std::filesystem;

namespace UltraCanvas {

static constexpr double kHalfPi = 1.5707963267948966;

// ===========================================================================
// FILE-LOCAL HELPERS
// ===========================================================================

static std::string LowerExt(const std::string& path) {
    auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return "";
    std::string ext = path.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    return ext;
}

static std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    return text;
}

static std::string BaseName(const std::string& path) {
    std::error_code ec;
    fs::path p(UltraCanvas::PathFromUtf8(path));
    return PathToUtf8(p.filename());
}

// ----- Save as -----
// The formats Save writes are FileLoader's: every bitmap type this build
// writes (UltraCanvasFileLoader::AddImageSaveTypes / CanSaveImage), PNG
// first - not a list of the viewer's own. The image writer picks the format
// from the name's extension.
static bool HasSaveExtension(const std::string& path) {
    const std::string ext = LowerExt(BaseName(path));
    return !ext.empty() && UltraCanvasFileLoader::CanSaveImage(ext);
}

// The name Save offers for the file being shown: its own name when that is a
// format Save writes, else its stem as a PNG. An SVG is rasterized for display
// and cannot be written back as one - libvips has no SVG writer - so offering
// "drawing.svg" made Save fail on the name it suggested.
static std::string SaveNameFor(const std::string& path) {
    if (path.empty()) return "image.png";
    if (HasSaveExtension(path)) return BaseName(path);
    const std::string stem = PathToUtf8(PathFromUtf8(path).stem());
    return (stem.empty() ? std::string("image") : stem) + ".png";
}

// `path` named so Save can write it: kept when its extension is a format Save
// writes, else given ".png". Added rather than swapped in, because what follows
// the last dot is not always a format ("notes.v2"), and a name the user typed
// is not shortened behind their back.
static std::string WithSaveExtension(const std::string& path) {
    if (HasSaveExtension(path)) return path;
    std::string named = path;
    if (!named.empty() && named.back() == '.') named.pop_back();
    return named + ".png";
}

// ----- Toolbar icons -----
// The toolbars are icons rather than captions: an icon-only row fits the
// narrow pane UltraFiler gives the viewer, and a picture is read before a word.
// The caption moves to the tooltip, so what a button does is still one hover
// away. Icons come from the framework's own set under media/icons/; the
// toolbar draws them as masks, so they take the toolbar's foreground colour
// and grey out with the button.
static std::string ViewerIconPath(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/" + name);
}

// Finish an icon-only toolbar button: no text, so no gap reserved for one,
// and the caption as the tooltip.
static std::shared_ptr<UltraCanvasButton> IconOnly(std::shared_ptr<UltraCanvasButton> b,
                                            const std::string& tooltip) {
    if (b) {
        b->SetIconSpacing(0);
        b->SetTooltip(tooltip);
    }
    return b;
}

// The look of the viewer's dark chrome (the path bar, the info bar, the
// Details panel): the dark look's colours in either theme, the desktop's font.
static UltraCanvasTheme DarkChromeLook() {
    UltraCanvasTheme look = UltraCanvasTheme::Current();
    look.dark = true;
    look.roles = UltraCanvasTheme::Dark().roles;
    return look;
}

// An element of that chrome takes the dark look and keeps it: applied by
// hand, so the element stops following the application's theme. Left
// following, a label on the dark info bar took a light theme's dark ink and
// could not be read, and a button there stood white on the bar.
static void KeepDarkChrome(UltraCanvasUIElement& element) {
    element.ApplyTheme(DarkChromeLook());
    element.SetFollowTheme(false);
}

// The grounds of the viewer, and of the phone layout, where the bars and the
// picture stand on one.
static constexpr Color kViewerGround(24, 24, 28, 255);
static constexpr Color kInfoBarGround(18, 18, 22, 255);
static constexpr Color kPhoneGround(14, 14, 16, 255);
static constexpr float kPhoneButton = 44.0f;   // the least a finger hits surely
static constexpr float kPhoneBar = 52.0f;      // both bars: the picture's middle stays when they go
static constexpr float kPhoneInset = 4.0f;

// The phone layout's text sizes are the theme's, so the phone's own text size
// is in them. In a bar of fixed height only up to a third larger: beyond that
// its two lines would no longer fit.
static float PhoneText(ThemeTextRole role, bool inBar = true) {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    const double size = theme.FontSize(role);
    if (!inBar || theme.fonts.scale <= 1.3) return static_cast<float>(size);
    return static_cast<float>(size * 1.3 / theme.fonts.scale);
}

// A button of the phone layout: nothing but its icon until it is pressed.
static void MakePhoneButton(UltraCanvasButton& button) {
    KeepDarkChrome(button);
    button.SetElementSize(Size2Df(kPhoneButton, kPhoneButton));
    button.SetIconSize(20, 20);
    button.SetIconPosition(ButtonIconPosition::Center);
    button.SetIconSpacing(0);
    button.SetUseIconAsMask(true);
    button.SetIconMaskColor(Color(242, 242, 244, 255));
    button.SetColors(Colors::Transparent, Color(255, 255, 255, 20), Color(255, 255, 255, 40),
                     Colors::Transparent);
    button.SetBorder(0.0f, Colors::Transparent);
    button.SetCornerRadius(kPhoneButton / 2);
    button.SetAcceptsFocus(false);   // no ring round it after each tap
    button.layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

// The image's error message, cut to what a person can use: libvips reports a
// decode failure as several lines ("<file>: bad seek to 25996", then
// "heif: Unsupported feature: Unsupported codec"), behind the framework's own
// prefixes. The last line names the actual cause.
static std::string DecodeFailureReason(const std::string& error) {
    std::string reason;
    size_t start = 0;
    while (start < error.size()) {
        size_t end = error.find('\n', start);
        if (end == std::string::npos) end = error.size();
        std::string line = error.substr(start, end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) reason = line;
        start = end + 1;
    }
    for (const char* prefix : { "Failed to make pixmap Err:", "Failed to decode image pixels: " }) {
        if (reason.rfind(prefix, 0) == 0) reason.erase(0, std::strlen(prefix));
    }
    return reason.empty() ? Tr("unknown error") : reason;
}

// A size as the person's language writes it - its decimal separator and unit
// names ("7,5 Mo") - in the information bar, the Details pane and the mail view.
static std::string BarSize(uintmax_t bytes) {
    return UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(bytes));
}

// "95.9866" -> "95.99", "300.0" -> "300".
static std::string ShortNumber(double v) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%.2f", v);
    std::string s(buf);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}

// The image's resolution for the Details panel: "300 dpi", "72 x 96 dpi".
// Empty when the file stores none: libvips then reports 1 pixel per mm,
// which comes out as 25.4 dpi and describes nothing.
static std::string ResolutionText(double dpiX, double dpiY) {
    if (dpiX <= 0 && dpiY <= 0) return "";
    // libvips keeps pixels per millimetre, so a file's whole 72 dpi comes
    // back as 71.98; a value that close to a whole number is that number.
    auto snap = [](double v) { const double r = std::round(v); return std::fabs(v - r) < 0.05 ? r : v; };
    dpiX = snap(dpiX);
    dpiY = snap(dpiY);
    if (std::fabs(dpiX - 25.4) < 0.001 && std::fabs(dpiY - 25.4) < 0.001) return "";
    const std::string x = ShortNumber(dpiX), y = ShortNumber(dpiY);
    return (x == y ? x : x + " x " + y) + " dpi";
}

// Read a text file into `out`, capped at maxBytes so a huge/binary file can't
// stall the viewer. Returns false if the file can't be opened.
static bool ReadTextFile(const std::string& path, std::string& out,
                         size_t maxBytes = 16u * 1024u * 1024u) {
    std::ifstream f(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    if (out.size() > maxBytes) {
        out.resize(maxBytes);
        out += "\n\n" + Tr("[... truncated ...]");
    }
    return true;
}

// ----- HTML PAGES (the web view's local-file services) -----
// The viewer renders an HTML page from disk through UltraCanvasWebView, which
// reads pages by URL. These turn a path into a file:// URL and back, read a
// link against the page it is on, and answer the view's fetches from the
// disk - local files only: the viewer has no network, and a web link goes to
// the browser instead.

// A path as a file:// URL: absolute, '/' separated, every byte but the
// unreserved ones percent-escaped (so any file name survives the trip).
static std::string FileUrlFromPath(const std::string& path) {
    std::error_code ec;
    std::filesystem::path p = std::filesystem::absolute(UltraCanvas::PathFromUtf8(path), ec);
    if (ec) p = UltraCanvas::PathFromUtf8(path);
    std::string text = UltraCanvas::PathToUtf8(p.lexically_normal());
#ifdef _WIN32
    std::replace(text.begin(), text.end(), '\\', '/');
#endif
    if (text.empty() || text[0] != '/') text = "/" + text;        // C:/x -> /C:/x
    std::string url = "file://";
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~' || c == ':') {
            url += static_cast<char>(c);
        } else {
            char escaped[4];
            std::snprintf(escaped, sizeof(escaped), "%%%02X", c);
            url += escaped;
        }
    }
    return url;
}

// %XX escapes undone (a URL's path, a cid: reference).
static std::string PercentDecode(const std::string& text) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() && hex(text[i + 1]) >= 0 && hex(text[i + 2]) >= 0) {
            out += static_cast<char>(hex(text[i + 1]) * 16 + hex(text[i + 2]));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

// A file:// URL's path: query and fragment cut, percent-escapes undone.
static std::string PathFromFileUrl(const std::string& url) {
    std::string raw = url.substr(7);
    const size_t cut = raw.find_first_of("?#");
    if (cut != std::string::npos) raw.resize(cut);
    // file://host/path: the host part is not a folder.
    if (!raw.empty() && raw[0] != '/') {
        const size_t slash = raw.find('/');
        raw = slash == std::string::npos ? std::string("/") : raw.substr(slash);
    }
    std::string path = PercentDecode(raw);
#ifdef _WIN32
    if (path.size() >= 3 && path[0] == '/' && path[2] == ':') path.erase(0, 1);   // /C:/x -> C:/x
#endif
    return path;
}

// `ref` read against `base` (RFC 3986 reference resolution) - a file://
// URL, or the web address a saved page (.mht) came from. A reference with a
// scheme of its own stands as it is.
static bool ResolveUrl(const std::string& base, const std::string& ref, std::string& out) {
    const size_t colon = ref.find(':');
    if (colon != std::string::npos && colon > 1 && std::isalpha(static_cast<unsigned char>(ref[0])) &&
        std::all_of(ref.begin(), ref.begin() + static_cast<std::ptrdiff_t>(colon), [](char c) {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '+' || c == '-' || c == '.';
        })) {
        out = ref;
        return true;
    }
    const size_t schemeEnd = base.find("://");
    if (schemeEnd == std::string::npos) return false;
    const std::string document = base.substr(0, base.find('#'));
    if (ref.empty()) { out = document; return true; }
    if (ref[0] == '#') { out = document + ref; return true; }
    if (ref.size() > 1 && ref[0] == '/' && ref[1] == '/') { out = base.substr(0, schemeEnd + 1) + ref; return true; }
    // "file://" or "https://host", then the path ("/" when there is none).
    const std::string withoutQuery = document.substr(0, document.find('?'));
    const size_t pathAt = withoutQuery.find('/', schemeEnd + 3);
    const std::string origin = withoutQuery.substr(0, pathAt);
    const std::string basePath = pathAt == std::string::npos ? std::string("/") : withoutQuery.substr(pathAt);
    if (ref[0] == '?') { out = origin + basePath + ref; return true; }

    const size_t tailAt = ref.find_first_of("?#");
    const std::string refPath = ref.substr(0, tailAt);
    const std::string tail = tailAt == std::string::npos ? std::string() : ref.substr(tailAt);
    std::string merged = refPath[0] == '/' ? refPath
                                           : basePath.substr(0, basePath.rfind('/') + 1) + refPath;
    if (merged[0] != '/') merged.insert(merged.begin(), '/');
    // The dot segments removed: "a/./b" is "a/b", "a/b/../c" is "a/c".
    std::vector<std::string> segments;
    size_t start = 1;
    bool trailingSlash = false;
    while (start <= merged.size()) {
        size_t end = merged.find('/', start);
        if (end == std::string::npos) end = merged.size();
        const std::string segment = merged.substr(start, end - start);
        const bool last = end == merged.size();
        if (segment == "..") {
            if (!segments.empty()) segments.pop_back();
            trailingSlash = last;
        } else if (segment == ".") {
            trailingSlash = last;
        } else {
            segments.push_back(segment);
            trailingSlash = false;
        }
        start = end + 1;
    }
    std::string path;
    for (const auto& segment : segments) path += "/" + segment;
    if (path.empty() || trailingSlash) path += "/";
    out = origin + path + tail;
    return true;
}

// Whether the text starts as an XHTML document does: past the XML
// declaration, processing instructions and comments, an HTML DOCTYPE or an
// <html> root element (with or without a namespace prefix).
static bool LooksLikeXhtml(const std::string& text) {
    const std::string lower = LowerAscii(text);
    size_t i = 0;
    if (lower.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;    // UTF-8 BOM
    while (i < lower.size()) {
        while (i < lower.size() && std::isspace(static_cast<unsigned char>(lower[i]))) ++i;
        if (i >= lower.size() || lower[i] != '<') return false;
        if (lower.compare(i, 2, "<?") == 0) {
            const size_t end = lower.find("?>", i + 2);
            if (end == std::string::npos) return false;
            i = end + 2;
        } else if (lower.compare(i, 4, "<!--") == 0) {
            const size_t end = lower.find("-->", i + 4);
            if (end == std::string::npos) return false;
            i = end + 3;
        } else if (lower.compare(i, 9, "<!doctype") == 0) {
            const size_t end = lower.find('>', i);
            const std::string doctype = lower.substr(i + 9, end == std::string::npos ? std::string::npos
                                                                                      : end - i - 9);
            // "<!DOCTYPE html ..." - HTML5 or the XHTML 1.x DTDs.
            size_t n = 0;
            while (n < doctype.size() && std::isspace(static_cast<unsigned char>(doctype[n]))) ++n;
            return doctype.compare(n, 4, "html") == 0 &&
                   (n + 4 == doctype.size() || !std::isalnum(static_cast<unsigned char>(doctype[n + 4])));
        } else {
            size_t end = i + 1;
            while (end < lower.size() && !std::isspace(static_cast<unsigned char>(lower[end])) &&
                   lower[end] != '>' && lower[end] != '/') ++end;
            std::string name = lower.substr(i + 1, end - i - 1);
            const size_t prefix = name.find(':');
            if (prefix != std::string::npos) name.erase(0, prefix + 1);
            return name == "html";
        }
    }
    return false;
}

// The first `maxBytes` of a file ("" when it cannot be read).
static std::string ReadFileHead(const std::string& path, size_t maxBytes) {
    std::ifstream f(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!f) return std::string();
    std::string head(maxBytes, '\0');
    f.read(&head[0], static_cast<std::streamsize>(maxBytes));
    head.resize(static_cast<size_t>(f.gcount()));
    return head;
}

// ----- E-MAIL MESSAGES -----
// A message is shown as a mail program shows it: one page with its header
// (subject, from, to, cc, date), its body - the HTML one rendered, else the
// text - and its attachments listed, each with Open and Save links
// (ucattachment:open/N, ucattachment:save/N - the viewer's OpenAttachment /
// SaveAttachment). Pictures the message carries (cid: references) are put in
// as data: URLs; a remote picture is never fetched (the preview reads local
// files only), so opening a message tells its sender nothing. An .eml / .emlx
// is read by UltraNet's MIME reader, an Outlook .msg by UCOutlookMessage.

// One part a message carries: an attachment, or a picture its body shows.
struct MailPart {
    std::string filename;
    std::string mediaType;
    std::string contentId;
    bool isInline = false;          // shown in the body, not sent as a file
    bool embeddedMessage = false;   // an attached message: listed, nothing to open
    std::vector<uint8_t> data;
};

// What a message shows, whatever file it came from.
struct MailPage {
    std::string subject, from, date;
    std::vector<std::string> to, cc;
    std::string body;
    bool isHtml = false;
    std::vector<MailPart> parts;
};

static std::string DataUrl(const MailPart& part) {
    return "data:" + (part.mediaType.empty() ? std::string("application/octet-stream") : part.mediaType) +
           ";base64," + Base64Encode(part.data, false);
}

// The body's cid: references replaced by the parts they name (RFC 2392: a
// Content-ID, percent-escaped). `used` collects the Content-IDs shown.
static std::string InlineContentIds(const std::string& html, const std::vector<MailPart>& parts,
                                    std::set<std::string>& used) {
    const std::string lower = LowerAscii(html);
    std::string out;
    out.reserve(html.size());
    size_t i = 0;
    for (size_t at = lower.find("cid:"); at != std::string::npos; at = lower.find("cid:", i)) {
        size_t end = at + 4;
        while (end < html.size() && html[end] != '"' && html[end] != '\'' && html[end] != ')' &&
               html[end] != '>' && !std::isspace(static_cast<unsigned char>(html[end]))) ++end;
        const std::string id = LowerAscii(PercentDecode(html.substr(at + 4, end - at - 4)));
        out.append(html, i, at - i);
        const MailPart* named = nullptr;
        for (const auto& part : parts) {
            if (!part.contentId.empty() && LowerAscii(part.contentId) == id) { named = &part; break; }
        }
        if (named) {
            out += DataUrl(*named);
            used.insert(id);
        } else {
            out.append(html, at, end - at);
        }
        i = end;
    }
    out.append(html, i, std::string::npos);
    return out;
}

// A file that is not what its name says, shown as its text.
static std::string RawTextPage(const std::string& raw, const std::string& title) {
    return "<!DOCTYPE html><html><head><title>" + HTML::EscapeText(title) + "</title></head><body>"
           "<pre style=\"white-space:pre-wrap\">" + HTML::EscapeText(raw) + "</pre></body></html>";
}

// The page a message is shown as. The attachments it lists are appended to
// `attachments`; their links name them by position there.
static std::string MailPageAsHtml(const MailPage& message, std::vector<MailPart>& attachments) {
    auto join = [](const std::vector<std::string>& list) {
        std::string text;
        for (const auto& item : list) text += (text.empty() ? "" : ", ") + item;
        return text;
    };
    auto row = [](const std::string& label, const std::string& value) {
        if (value.empty()) return std::string();
        return "<tr><td style=\"color:#666;padding:1px 12px 1px 0;vertical-align:top\">" + HTML::EscapeText(label) +
               "</td><td style=\"padding:1px 0\">" + HTML::EscapeText(value) + "</td></tr>";
    };
    const std::string subject = message.subject.empty() ? Tr("(no subject)") : message.subject;

    std::string body = message.body;
    std::set<std::string> used;
    if (message.isHtml) body = InlineContentIds(body, message.parts, used);
    else if (!body.empty())
        body = "<pre style=\"white-space:pre-wrap;font-family:sans-serif;margin:0\">" +
               HTML::EscapeText(body) + "</pre>";

    // What the body did not show: pictures sent along inline (Apple Mail
    // puts them after the text), then everything else, listed.
    std::string pictures, listed;
    for (const auto& part : message.parts) {
        if (!part.contentId.empty() && used.count(LowerAscii(part.contentId))) continue;
        if (part.isInline && part.mediaType.rfind("image/", 0) == 0 && !part.data.empty()) {
            pictures += "<p><img src=\"" + DataUrl(part) + "\" style=\"max-width:100%\"></p>";
            continue;
        }
        const std::string name = HTML::EscapeText(part.filename.empty() ? Tr("(unnamed)") : part.filename);
        if (part.embeddedMessage || part.data.empty()) {
            listed += "<li>" + name + " <span style=\"color:#666\">(" +
                      HTML::EscapeText(part.embeddedMessage ? Tr("attached message") : TrC("attachment", "empty")) +
                      ")</span></li>";
            continue;
        }
        const std::string n = std::to_string(attachments.size());
        attachments.push_back(part);
        listed += "<li><a href=\"ucattachment:open/" + n + "\">" + name + "</a> <span style=\"color:#666\">(" +
                  HTML::EscapeText(BarSize(part.data.size())) + ")</span> &middot; "
                  "<a href=\"ucattachment:save/" + n + "\">" + HTML::EscapeText(Tr("Save")) + "</a></li>";
    }

    std::string html =
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>" + HTML::EscapeText(subject) +
        "</title></head><body style=\"margin:0\">"
        "<div style=\"background:#f3f4f6;border-bottom:1px solid #d0d4da;padding:12px 16px;"
        "font-family:sans-serif;font-size:13px;color:#222\">"
        "<div style=\"font-size:17px;font-weight:bold;margin-bottom:6px\">" + HTML::EscapeText(subject) + "</div>"
        "<table style=\"border-collapse:collapse\">" +
        row(TrC("mail header", "From"), message.from) + row(TrC("mail header", "To"), join(message.to)) +
        row(TrC("mail header", "Cc"), join(message.cc)) + row(TrC("mail header", "Date"), message.date) + "</table>";
    if (!listed.empty()) {
        html += "<div style=\"margin-top:6px;color:#666\">" + HTML::EscapeText(Tr("Attachments")) + "</div>"
                "<ul style=\"margin:2px 0 0 0\">" + listed + "</ul>";
    }
    // The message's own HTML follows as it is: the parser takes a second
    // <html> / <body> inside this one, and its <style> rules still apply.
    html += "</div><div style=\"padding:12px 16px\">" + body + pictures + "</div></body></html>";
    return html;
}

// An Outlook .msg's message.
static MailPage MailPageFromOutlook(const UCOutlookMessage& msg) {
    MailPage page;
    page.subject = msg.subject;
    page.from = msg.from;
    page.to = msg.to;
    page.cc = msg.cc;
    page.date = msg.date;
    page.isHtml = !msg.bodyHtml.empty();
    page.body = page.isHtml ? msg.bodyHtml : msg.bodyText;
    for (const auto& attachment : msg.attachments) {
        MailPart part;
        part.filename = attachment.filename;
        part.mediaType = attachment.mediaType;
        part.contentId = attachment.contentId;
        part.isInline = attachment.hidden;
        part.embeddedMessage = attachment.embeddedMessage;
        part.data = attachment.data;
        page.parts.push_back(std::move(part));
    }
    return page;
}

#ifdef ULTRACANVAS_HAS_NET
// An .eml's message, read by UltraNet's MIME reader; false when it has no
// header and body to tell apart.
static bool MailPageFromMime(const std::string& raw, MailPage& page) {
    UltraNetMimeMessage message;
    if (!UltraNet_MimeParse(raw, message)) return false;
    page.subject = message.subject;
    page.from = message.from;
    page.to = message.to;
    page.cc = message.cc;
    page.date = message.date;
    UltraNet_MimeGetDisplayBody(message, page.body, page.isHtml);
    std::vector<UltraNetMimeAttachmentView> views;
    UltraNet_MimeCollectAttachments(message, views, /*includeInline=*/true);
    for (auto& view : views) {
        MailPart part;
        part.filename = view.filename;
        part.mediaType = view.mediaType;
        part.contentId = view.contentId;
        part.isInline = view.isInline;
        part.data = std::move(view.data);
        page.parts.push_back(std::move(part));
    }
    return true;
}

// An Apple Mail .emlx: a line with the message's length in bytes, the
// message, then Mail's own property list - the message is what is shown.
static std::string MessageOfEmlx(const std::string& raw) {
    const size_t lineEnd = raw.find('\n');
    if (lineEnd == std::string::npos) return raw;
    const std::string count = raw.substr(0, lineEnd);
    size_t length = 0;
    bool digits = false;
    for (char c : count) {
        if (std::isdigit(static_cast<unsigned char>(c))) { length = length * 10 + static_cast<size_t>(c - '0'); digits = true; }
        else if (!std::isspace(static_cast<unsigned char>(c))) return raw;   // not an .emlx after all
        if (length > raw.size()) break;
    }
    if (!digits) return raw;
    return raw.substr(lineEnd + 1, length);
}

// ----- SAVED WEB PAGES (.mht / .mhtml) -----
// A web page saved with everything it shows: its HTML, style sheets and
// pictures as the parts of one MIME message, each under the address it was
// saved from (Content-Location) or a Content-ID. The page is shown as it
// was: its links read against the address it came from, and what it asks
// for answered from those parts - the network is never asked.
static std::string HeaderOf(const UltraNetMimePart& part, const std::string& name) {
    for (const auto& [key, value] : part.headers) {
        if (LowerAscii(key) != LowerAscii(name)) continue;
        size_t b = 0, e = value.size();
        while (b < e && std::isspace(static_cast<unsigned char>(value[b]))) ++b;
        while (e > b && std::isspace(static_cast<unsigned char>(value[e - 1]))) --e;
        return value.substr(b, e - b);
    }
    return std::string();
}

static void CollectLeaves(const UltraNetMimePart& part, std::vector<const UltraNetMimePart*>& out) {
    if (!part.isMultipart) { out.push_back(&part); return; }
    for (const auto& child : part.children) CollectLeaves(child, out);
}

// The page a saved web page is shown as; `parts` gets what it refers to, by
// absolute address without a fragment.
static std::string WebArchiveAsHtml(const std::string& raw, const std::string& fileUrl,
                                    std::map<std::string, HTML::FetchResult>& parts,
                                    std::vector<MailPart>& attachments) {
    UltraNetMimeMessage message;
    if (!UltraNet_MimeParse(raw, message)) return RawTextPage(raw, Tr("Web archive"));
    std::vector<const UltraNetMimePart*> leaves;
    CollectLeaves(message.root, leaves);
    // The page: the first HTML part (the archive's start). An archive with
    // none is shown as the message it also is.
    const UltraNetMimePart* page = nullptr;
    for (const auto* leaf : leaves) {
        if (leaf->mediaType == "text/html") { page = leaf; break; }
    }
    if (!page) {
        MailPage mail;
        MailPageFromMime(raw, mail);
        return MailPageAsHtml(mail, attachments);
    }

    std::string html = UltraNet_ConvertToUtf8(std::string(page->body.begin(), page->body.end()), page->charset);
    std::string location = HeaderOf(*page, "Content-Location");
    if (location.empty()) location = HeaderOf(message.root, "Content-Location");
    std::string base = fileUrl;
    if (!location.empty()) ResolveUrl(fileUrl, location, base);

    std::vector<MailPart> byContentId;
    for (const auto* leaf : leaves) {
        if (leaf == page) continue;
        if (!leaf->contentId.empty()) {
            MailPart part;
            part.mediaType = leaf->mediaType;
            part.contentId = leaf->contentId;
            part.data = leaf->body;
            byContentId.push_back(std::move(part));
        }
        const std::string saved = HeaderOf(*leaf, "Content-Location");
        std::string address;
        if (saved.empty() || !ResolveUrl(base, saved, address)) continue;
        HTML::FetchResult part;
        part.ok = true;
        part.status = 200;
        part.finalUrl = address;
        part.contentType = leaf->mediaType + (leaf->charset.empty() ? std::string() : "; charset=" + leaf->charset);
        part.body = leaf->body;
        parts[address.substr(0, address.find('#'))] = std::move(part);
    }
    std::set<std::string> used;
    html = InlineContentIds(html, byContentId, used);
    // Its links and pictures read against where it was saved from (a
    // <base> of the page's own comes first and wins).
    if (base != fileUrl) html = "<base href=\"" + HTML::EscapeText(base) + "\">" + html;
    return html;
}
#endif

// The largest page or resource the preview reads (PageLoaderLimits'
// maxDocumentBytes): a bigger file is refused before it is read. A message
// or a saved web page may be larger - attachments are listed, not put in
// the page, and a saved page's pictures are served on their own.
static constexpr uintmax_t kMaxPageFileBytes = 16u * 1024u * 1024u;
static constexpr uintmax_t kMaxMailFileBytes = 64u * 1024u * 1024u;

// The parts of the saved web page on show (.mht), by the address each was
// saved from: what its style sheets and pictures are answered with.
// And the message on show's attachments, which its Open and Save links name.
struct MediaViewerWebArchive {
    std::map<std::string, HTML::FetchResult> parts;
    std::vector<MailPart> attachments;
    void Clear() { parts.clear(); attachments.clear(); }
};

// Files read as messages: e-mail (MIME or Outlook's) and saved web pages.
static bool IsMessageFileExtension(const std::string& ext) {
    return ext == "eml" || ext == "emlx" || ext == "msg" || ext == "mht" || ext == "mhtml";
}

// The attachments the viewer opens are files of its own: one folder each
// (so the program that opens one shows its own name) in the per-user cache,
// not the shared temporary folder. A folder goes a day after it was made -
// by then the program that opened it has long read it; one still held open
// (Windows will not delete it) goes on a later sweep.
static constexpr const char* kOpenedAttachmentsCache = "opened-attachments";
static constexpr auto kOpenedAttachmentMaxAge = std::chrono::hours(24);

// Once per process: what earlier sessions opened and is a day old is swept.
// A cache never used is not made just to be looked at.
static void SweepOpenedAttachmentsOnce() {
    static std::once_flag once;
    std::call_once(once, [] {
        const std::string root = DiskCache::Root();
        if (root.empty()) return;
        const fs::path cachePath = PathFromUtf8(root) / PathFromUtf8(kOpenedAttachmentsCache);
        std::error_code ec;
        if (!fs::is_directory(cachePath, ec)) return;
        DiskCache::SweepFolders(PathToUtf8(cachePath),
                                std::chrono::duration_cast<std::chrono::seconds>(kOpenedAttachmentMaxAge));
    });
}

// What the web view asks the viewer for: a page, or one of its style sheets
// or pictures - read from the disk, file:// only. A saved web page's parts
// go to `archive`.
static HTML::FetchResult FetchLocalFile(const std::string& url, MediaViewerWebArchive* archive) {
    HTML::FetchResult result;
    if (url.size() < 7 || LowerAscii(url.substr(0, 7)) != "file://") {
        result.error = Tr("The viewer shows local files only.");
        return result;
    }
    const std::string path = PathFromFileUrl(url);
    std::error_code ec;
    const auto fsPath = UltraCanvas::PathFromUtf8(path);
    if (!std::filesystem::is_regular_file(fsPath, ec)) {
        result.error = TrF("There is no file {0}.", path);
        return result;
    }
    const std::string ext = LowerExt(path);
    const uintmax_t size = std::filesystem::file_size(fsPath, ec);
    if (!ec && size > (IsMessageFileExtension(ext) ? kMaxMailFileBytes : kMaxPageFileBytes)) {
        result.tooLarge = true;
        result.error = TrF("The file {0} is too large to show.", path);
        return result;
    }
    std::ifstream f(fsPath, std::ios::binary);
    if (!f) {
        result.error = TrF("The file {0} could not be read.", path);
        return result;
    }
    result.body.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    result.ok = true;
    result.status = 200;
    // The loader tells a page by its name or its first bytes; an .xml says
    // which it is by its content: XHTML a page, anything else its text.
    // A message, or a saved web page: the page it is shown as.
    MediaViewerWebArchive none;
    MediaViewerWebArchive& into = archive ? *archive : none;
    std::string page;
    if (ext == "msg") {
        UCOutlookMessage msg;
        std::string why;
        page = msg.LoadFromMemory(result.body, why)
                   ? MailPageAsHtml(MailPageFromOutlook(msg), into.attachments)
                   : RawTextPage(TrF("This file is not an Outlook message ({0}).", why), TrC("mail", "Message"));
    }
#ifdef ULTRACANVAS_HAS_NET
    else if (ext == "mht" || ext == "mhtml") {
        page = WebArchiveAsHtml(std::string(result.body.begin(), result.body.end()), url, into.parts,
                                into.attachments);
    } else if (ext == "eml" || ext == "emlx") {
        const std::string raw(result.body.begin(), result.body.end());
        MailPage mail;
        page = MailPageFromMime(ext == "emlx" ? MessageOfEmlx(raw) : raw, mail)
                   ? MailPageAsHtml(mail, into.attachments)
                   : RawTextPage(raw, TrC("mail", "Message"));
    }
#endif
    if (!page.empty()) {
        result.body.assign(page.begin(), page.end());
        result.contentType = "text/html; charset=utf-8";
        return result;
    }
    if (ext == "xml" || ext == "xht" || ext == "xhtml") {
        const std::string head(result.body.begin(),
                               result.body.begin() + static_cast<std::ptrdiff_t>(
                                   std::min<size_t>(result.body.size(), 4096)));
        result.contentType = (ext != "xml" || LooksLikeXhtml(head)) ? "application/xhtml+xml" : "text/plain";
    } else if (ext == "html" || ext == "htm" || ext == "shtml") {
        result.contentType = "text/html";
    }
    return result;
}

// ----- UCD v2 CONTAINER -----
// The fixed header of an UltraCanvas Document container and the raw HEIC/PNG
// preview thumbnail after it (Docs/UltraCanvas/UCD-FileFormat-v2.md), read
// by the container engine without touching the body: neither is ever
// compressed or encrypted, so a viewer can identify the file and show a
// preview of any content type.
struct UCDPreview {
    bool                 valid = false;   // a UCD v2 header was read
    std::string          problem;         // why not, or why the thumbnail is missing
    UCD::Header          header;
    std::vector<uint8_t> thumbnail;       // raw HEIC / PNG; empty without one
    // A layered image (UCBitmap) read whole - see ReadUCDPicture.
    std::shared_ptr<UCImage> picture;     // its layers composited; null when not shown
    int                  layers = 0;
    std::string          pictureProblem;  // why it is not shown, when it is a UCBitmap
    bool                 lockedByPassword = false;   // it opens with its password: Unlock
    bool                 wrongPassword = false;      // the password given is not right
};

static UCDPreview ReadUCDPreview(const std::string& path) {
    UCDPreview p;
    const bool whole = UCD::ReadHeaderAndThumbnail(path, p.header, p.thumbnail, p.problem);
    // The header parsed even when the thumbnail could not be read.
    p.valid = whole || !p.header.descriptor.empty();
    // A private document shows no preview, even one stored against the rule.
    if (p.header.IsPrivate()) p.thumbnail.clear();
    return p;
}

// A layered image is more than its thumbnail: the picture it holds, its
// layers composited at full size, is what the viewer shows. A
// password-protected one only with its `password` (Unlock asks for it) - it
// is marked lockedByPassword until then; no other content type.
// `pictureProblem` says why it is not shown, for the details.
static void ReadUCDPicture(const std::string& path, UCDPreview& p,
                           const std::string& password = std::string()) {
    if (!p.valid || p.header.descriptor != "UCBitmap") return;
    if (p.header.IsEncrypted() && password.empty()) {
        // A password opens key source 1; SuperVault (2) is not this program's.
        p.lockedByPassword = p.header.keySource == 1;
        p.pictureProblem = p.lockedByPassword ? Tr("password-protected") : Tr("protected by SuperVault");
        return;
    }
    UCRasterDocument doc;
    std::string error;
    if (!doc.LoadUCD(path, error, password)) {
        p.pictureProblem = error;
        p.wrongPassword = error == UCD::kWrongPassword;
        p.lockedByPassword = p.wrongPassword;
        return;
    }
    auto flat = doc.Flatten();
    if (!flat || !flat->IsValid()) {
        p.pictureProblem = Tr("its layers could not be composited");
        return;
    }
    // The surface takes encoded images, so the composite goes there as a
    // PNG - at miniz's fastest level, since it is read straight back.
    size_t length = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(flat->Data(), flat->GetWidth(), flat->GetHeight(),
                                                           4, &length, 1, MZ_FALSE);
    if (!png) {
        p.pictureProblem = Tr("its picture could not be encoded");
        return;
    }
    auto picture = UCImage::LoadFromMemory(static_cast<const uint8_t*>(png), length);
    mz_free(png);
    if (!picture || !picture->IsValid()) {
        p.pictureProblem = Tr("its picture could not be decoded");
        return;
    }
    p.picture = picture;
    p.layers = doc.GetLayerCount();
}

// Friendly name of the primary content type a UCD descriptor announces.
static std::string UCDDescriptorName(const std::string& descriptor) {
    if (descriptor == "UCDoc")    return Tr("multi-page document");
    if (descriptor == "UCForm")   return Tr("saveable / fillable form");
    if (descriptor == "UCVector") return Tr("vector graphics");
    if (descriptor == "UCWindow") return Tr("window / UI description");
    if (descriptor == "UCBitmap") return Tr("bitmap graphics, layered");
    if (descriptor == "UCVideo")  return TrC("content type", "video");
    if (descriptor == "UCAudio")  return TrC("content type", "audio");
    if (descriptor == "UC3D")     return Tr("3D scene / model");
    return Tr("unknown content type");
}

// Human-readable summary of a *.ucd file for the details popup (and the text
// view when the container carries no preview thumbnail).
static std::string BuildUCDDetailsText(const std::string& path,
                                       const UCDPreview& ucd, bool thumbShown) {
    const UCD::Header& hdr = ucd.header;
    std::ostringstream os;
    os << Tr("UltraCanvas Document (UCD)") << "\n\n";
    os << Tr("File") << ": " << BaseName(path) << "\n";
    os << Tr("Path") << ": " << path << "\n";
    std::error_code ec;
    auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (!ec) os << Tr("Size") << ": " << BarSize(sz) << "\n";
    if (!ucd.valid) {
        os << "\n" << TrF("Not a UCD v2 container: {0}.", ucd.problem) << "\n";
        return os.str();
    }
    os << Tr("Container") << ": UCD v" << static_cast<int>(hdr.versionMajor) << "."
       << static_cast<int>(hdr.versionMinor)
       << " (" << hdr.descriptor << " \xE2\x80\x94 "
       << UCDDescriptorName(hdr.descriptor) << ")\n";
    os << Tr("Body encoding") << ": "
       << (hdr.bodyEncoding == 0 ? TrC("encoding", "binary") :
           hdr.bodyEncoding == 1 ? Tr("XML text (debug)") :
           hdr.bodyEncoding == 2 ? Tr("JSON text (debug)") : TrC("encoding", "unknown")) << "\n";
    const uint8_t compression = static_cast<uint8_t>(hdr.defaultCompression);
    os << Tr("Compression") << ": "
       << (compression == 0 ? TrC("compression", "none") :
           compression == 1 ? std::string("deflate") :
           compression == 2 ? std::string("gzip") :
           compression == 3 ? std::string("LZMA") : TrC("compression", "unknown")) << "\n";
    // The cipher is always XChaCha20-Poly1305; byte 16 says where its key
    // comes from (spec 2.3).
    os << Tr("Encryption") << ": "
       << (!hdr.IsEncrypted() ? TrC("encryption", "none") :
           hdr.keySource == 1 ? TrF("{0}, key from a password (Argon2id)", "XChaCha20-Poly1305") :
           hdr.keySource == 2 ? TrF("{0}, key from SuperVault remote authorization", "XChaCha20-Poly1305") :
                                std::string("XChaCha20-Poly1305"))
       << (hdr.IsPrivate() ? " " + Tr("(private)") : std::string()) << "\n";
    if (ucd.picture) {
        os << Tr("Image") << ": " << ucd.picture->GetWidth() << " x " << ucd.picture->GetHeight() << " px, "
           << TrN("{n} layer", "{n} layers", ucd.layers) << "\n";
    }
    if (hdr.HasThumbnail()) {
        os << Tr("Thumbnail") << ": " << (hdr.ThumbnailIsPng() ? "PNG" : "HEIC") << ", "
           << BarSize(hdr.thumbnailLength)
           << (ucd.picture ? std::string() : " " + (thumbShown ? Tr("(shown)") : Tr("(could not be decoded)"))) << "\n";
    } else {
        os << Tr("Thumbnail") << ": " << TrC("thumbnail", "none") << "\n";
    }
    // What the pane shows, as a row of its own (a line with a colon is one).
    if (ucd.picture) {
        os << Tr("Shown") << ": " << Tr("the image at full size, its layers composited")
           << (hdr.IsEncrypted() ? " " + Tr("(unlocked with its password)") : std::string()) << "\n";
    } else if (ucd.lockedByPassword) {
        os << Tr("Shown") << ": "
           << (thumbShown ? Tr("the thumbnail - Unlock (in the bar below, or Enter) shows the image itself")
                          : Tr("nothing until it is unlocked - Unlock (in the bar below, or Enter) shows the image"))
           << "\n";
    } else if (!ucd.pictureProblem.empty()) {
        os << Tr("Shown") << ": "
           << (thumbShown ? TrF("the thumbnail - the image itself is not ({0})", ucd.pictureProblem)
                          : TrF("nothing - the image is not ({0}) and there is no thumbnail", ucd.pictureProblem))
           << "\n";
    } else {
        os << "\n" << Tr("Preview only \xE2\x80\x94 the viewer shows the thumbnail the document carries.") << "\n";
    }
    return os.str();
}

#ifdef HAS_LIBVIPS
// Apply the tone/colour adjustments to a PixelFX image. Pure colour work — no
// geometry. Wrapped per-op in try/catch so an unsupported colourspace for one
// operation (e.g. sharpen on an exotic format) doesn't abort the whole chain.
static PixelFX::PFXImage ApplyColourAdjustments(PixelFX::PFXImage p,
                                                const MediaAdjustments& a) {
    // Tone curves run first: they are a per-channel remap of the original
    // tones, so the sliders below act on the curve's result, exactly as an
    // image editor stacks a Curves layer under its brightness controls.
    if (!a.curves.IsIdentity()) {
        try {
            std::array<std::array<uint8_t, 256>, 3> luts = a.curves.BuildChannelLuts();
            std::vector<std::vector<uint8_t>> tables;
            tables.reserve(3);
            for (const auto& lut : luts) tables.emplace_back(lut.begin(), lut.end());
            p = PixelFX::Colour::MapLut(p, tables);
        } catch (...) {}
    }
    if (a.autoOptimize) {
        try { p = PixelFX::Colour::HistEqual(p); } catch (...) {}
    }
    if (a.gamma != 1.0) {
        try { p = PixelFX::Colour::Gamma(p, a.gamma); } catch (...) {}
    }
    if (a.brightness != 1.0) {
        try { p = PixelFX::Colour::Brightness(p, a.brightness); } catch (...) {}
    }
    if (a.red != 1.0 || a.green != 1.0 || a.blue != 1.0) {
        try {
            int bands = p.bands();
            std::vector<double> m;
            if (bands >= 3) {
                m = { a.red, a.green, a.blue };
                while (static_cast<int>(m.size()) < bands) m.push_back(1.0);
            } else {
                double avg = (a.red + a.green + a.blue) / 3.0;
                m.assign(bands > 0 ? bands : 1, avg);
            }
            p = PixelFX::Arithmetic::Multiply(p, m);
        } catch (...) {}
    }
    if (a.sharpen > 0.0) {
        try { p = PixelFX::Convolution::Sharpen(p, a.sharpen); } catch (...) {}
    }
    return p;
}
#endif // HAS_LIBVIPS

// ===========================================================================
// MEDIA SURFACE
// ===========================================================================

UltraCanvasMediaSurface::UltraCanvasMediaSurface(const std::string& elemId)
    : UltraCanvasUIElement(elemId, 0.0f, 0.0f, 0.0f, 0.0f) {
    SetMouseCursor(UCMouseCursor::Default);
    animator.onFrameChanged = [this]() { if (IsVisible()) RequestRedraw(); };
}

UltraCanvasMediaSurface::~UltraCanvasMediaSurface() {
    StopTransitionTimer();
}

double UltraCanvasMediaSurface::FitScale(double iw, double ih, int rotQ) const {
    Rect2Df b = GetLocalBounds();
    if (b.width <= 0 || b.height <= 0 || iw <= 0 || ih <= 0) return 0.0;
    bool swap = ((((rotQ % 4) + 4) % 4) % 2) == 1;   // 90° / 270° swap the box
    double effW = swap ? ih : iw;
    double effH = swap ? iw : ih;
    const double fit = std::min(b.width / effW, b.height / effH);
    return fitEnlarges ? fit : std::min(1.0, fit);
}

Point2Di UltraCanvasMediaSurface::FittedPixels(int imageWidth, int imageHeight, const Size2Df& bounds,
                                               bool enlarges) {
    if (imageWidth <= 0 || imageHeight <= 0 || bounds.width <= 0 || bounds.height <= 0) return Point2Di(0, 0);
    double fit = std::min(bounds.width / static_cast<double>(imageWidth),
                          bounds.height / static_cast<double>(imageHeight));
    if (!enlarges) fit = std::min(1.0, fit);
    // Cut as DrawImage cuts, so it finds the same pixmap in the cache.
    return Point2Di(static_cast<int>(imageWidth * fit), static_cast<int>(imageHeight * fit));
}

void UltraCanvasMediaSurface::SetSlide(double offset, std::shared_ptr<UCImage> neighbour,
                                       std::shared_ptr<UCPixmap> neighbourPixmap) {
    // A change still fading or sliding in is over: the finger has it now.
    if (transitionActive) {
        StopTransitionTimer();
        transitionActive = false;
        prevImage.reset();
        prevProcessed.reset();
    }
    slideOffset = offset;
    slideNeighbour = std::move(neighbour);
    slideNeighbourPixmap = std::move(neighbourPixmap);
    RequestRedraw();
}

void UltraCanvasMediaSurface::SetFitEnlarges(bool enlarges) {
    if (fitEnlarges == enlarges) return;
    fitEnlarges = enlarges;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::RebuildProcessed() {
    processed.reset();
    if (!image || !image->IsValid()) return;
    if (adjust.IsIdentity()) return;   // nothing to do — draw the source directly
#ifdef HAS_LIBVIPS
    try {
        vips::VImage v = image->GetVImage();
        PixelFX::PFXImage p(v);
        p = ApplyColourAdjustments(p, adjust);
        processed = CreatePixmapFromVImage(p);
    } catch (...) {
        processed.reset();
    }
#endif
}

void UltraCanvasMediaSurface::SetAdjustments(const MediaAdjustments& adj) {
    adjust = adj;
    RebuildProcessed();
    // Adjustments are baked into one composited pixmap, so they freeze an
    // animated image on its current frame; identity resumes playback.
    if (!adjust.IsIdentity()) animator.Pause();
    else if (animator.GetAnimation()) animator.Play();
    RequestRedraw();
}

void UltraCanvasMediaSurface::ShowImage(std::shared_ptr<UCImage> img,
                                        MediaTransition transition,
                                        int durationMs, bool animated) {
    // A copy: the call below replaces `adjust` with what it is handed.
    const MediaAdjustments keep = adjust;
    ShowImage(std::move(img), transition, durationMs, animated, keep);
}

void UltraCanvasMediaSurface::ShowImage(std::shared_ptr<UCImage> img,
                                        MediaTransition transition,
                                        int durationMs, bool animated,
                                        const MediaAdjustments& adj) {
    bool animate = animated && transition != MediaTransition::NoTransition &&
                   durationMs > 0 && image && image->IsValid();
    if (animate) {
        prevImage = image;
        prevProcessed = processed;
        prevRotQ = rotationQuarters;
        prevFlipH = flipH;
        prevFlipV = flipV;
        transitionStyle = transition;
        StartTransitionTimer(durationMs);
    } else {
        StopTransitionTimer();
        transitionActive = false;
        prevImage.reset();
        prevProcessed.reset();
    }

    image = std::move(img);
    adjust = adj;
    decodeFailureReported = false;
    // Each new image starts fit-to-window with no rotation/mirror.
    zoom = 1.0;
    panX = panY = 0.0;
    slideOffset = 0.0;
    slideNeighbour.reset();
    slideNeighbourPixmap.reset();
    rotationQuarters = 0;
    flipH = flipV = false;
    RebuildProcessed();
    // Animated images (GIF / animated WebP) start playing right away unless
    // colour adjustments are active (those bake a single frame).
    animator.SetAnimation((image && image->IsValid() && image->IsAnimated())
                              ? image->GetAnimation() : nullptr);
    if (animator.GetAnimation() && adjust.IsIdentity()) animator.Play();
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::ResetView() {
    zoom = 1.0;
    panX = panY = 0.0;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

double UltraCanvasMediaSurface::GetZoomPercent() const {
    if (!image || !image->IsValid()) return 100.0;
    double fit = FitScale(image->GetWidth(), image->GetHeight(), rotationQuarters);
    return fit * zoom * 100.0;
}

bool UltraCanvasMediaSurface::IsAutoFit() const {
    return std::fabs(zoom - 1.0) < 0.001;
}

void UltraCanvasMediaSurface::SetZoomPercent(double percent) {
    if (!image || !image->IsValid()) return;
    double fit = FitScale(image->GetWidth(), image->GetHeight(), rotationQuarters);
    if (fit <= 0.0) return;
    zoom = std::max(0.02, std::min((percent / 100.0) / fit, 64.0));
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::ZoomBy(double factor) {
    zoom = std::max(0.02, std::min(zoom * factor, 64.0));
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::RotateBy(int quarters) {
    rotationQuarters = (((rotationQuarters + quarters) % 4) + 4) % 4;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::SetRotationQuarters(int q) {
    rotationQuarters = ((q % 4) + 4) % 4;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::ToggleFlipHorizontal() {
    flipH = !flipH;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::ToggleFlipVertical() {
    flipV = !flipV;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::ResetTransforms() {
    rotationQuarters = 0;
    flipH = flipV = false;
    RequestRedraw();
    if (onViewChanged) onViewChanged();
}

void UltraCanvasMediaSurface::StartTransitionTimer(int durationMs) {
    StopTransitionTimer();
    transitionActive = true;
    transitionProgress = 0.0;
    transitionDurationMs = std::max(1, durationMs);
    transitionStart = std::chrono::steady_clock::now();
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) { transitionActive = false; return; }
    transitionTimer = app->StartTimer(16, true, [this](TimerId) {
        auto now = std::chrono::steady_clock::now();
        double el = std::chrono::duration<double, std::milli>(now - transitionStart).count();
        transitionProgress = el / static_cast<double>(transitionDurationMs);
        if (transitionProgress >= 1.0) {
            transitionProgress = 1.0;
            transitionActive = false;
            prevImage.reset();
            prevProcessed.reset();
            StopTransitionTimer();
        }
        RequestRedraw();
    });
}

void UltraCanvasMediaSurface::StopTransitionTimer() {
    if (transitionTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(transitionTimer);
        transitionTimer = 0;
    }
}

void UltraCanvasMediaSurface::Blit(IRenderContext* ctx,
                                   const std::shared_ptr<UCImage>& img,
                                   const std::shared_ptr<UCPixmap>& pm,
                                   double iw, double ih, double scale,
                                   double cx, double cy, int rotQ,
                                   bool fH, bool fV, double alpha) {
    if (iw <= 0 || ih <= 0 || scale <= 0) return;
    double dispW = iw * scale;
    double dispH = ih * scale;
    ctx->PushState();
    if (alpha < 0.999) ctx->SetAlpha(alpha < 0.0 ? 0.0 : alpha);
    ctx->Translate(cx, cy);
    int q = ((rotQ % 4) + 4) % 4;
    if (q != 0) ctx->Rotate(q * kHalfPi);
    if (fH || fV) ctx->Scale(fH ? -1.0 : 1.0, fV ? -1.0 : 1.0);
    Rect2Dd dst(-dispW / 2.0, -dispH / 2.0, dispW, dispH);
    if (pm) {
        ctx->DrawPixmap(*pm, dst, ImageFitMode::Fill);
    } else if (img) {
        ctx->DrawImage(*img, dst, ImageFitMode::Fill);
    }
    ctx->PopState();
}

void UltraCanvasMediaSurface::DrawBackdrop(IRenderContext* ctx, const Rect2Df& b,
                                           double iw, double ih, double scale,
                                           double cx, double cy, int rotQ,
                                           double alpha) {
    if (iw <= 0 || ih <= 0 || scale <= 0 || alpha <= 0.001) return;
    // Displayed rectangle of the image in widget coordinates: rotation is in
    // 90° steps, so it stays axis-aligned (odd quarters swap the sides).
    bool swap = ((((rotQ % 4) + 4) % 4) % 2) == 1;
    double dispW = (swap ? ih : iw) * scale;
    double dispH = (swap ? iw : ih) * scale;
    double left = cx - dispW / 2.0;
    double top  = cy - dispH / 2.0;
    // Visible part only — at high zoom the image rectangle is far larger than
    // the widget, and the checkerboard cost scales with the area drawn.
    double x0 = std::max(left, static_cast<double>(b.x));
    double y0 = std::max(top,  static_cast<double>(b.y));
    double x1 = std::min(left + dispW, static_cast<double>(b.x) + b.width);
    double y1 = std::min(top  + dispH, static_cast<double>(b.y) + b.height);
    if (x1 <= x0 || y1 <= y0) return;

    ctx->PushState();
    if (alpha < 0.999) ctx->SetAlpha(alpha);
    if (transparentBackground != TransparentImageBackground::Checkered) {
        ctx->DrawFilledRectangle(Rect2Dd(x0, y0, x1 - x0, y1 - y0),
                                 transparentBackground == TransparentImageBackground::Auto
                                         ? autoBackdropColor : transparentColor,
                                 0.0f);
    } else {
        constexpr double kCell = 12.0;                   // square size (px)
        const Color light(255, 255, 255, 255);
        const Color dark(203, 203, 203, 255);
        ctx->DrawFilledRectangle(Rect2Dd(x0, y0, x1 - x0, y1 - y0), light, 0.0f);
        // Pattern anchored to the image rectangle so it pans with the image.
        int c0 = static_cast<int>(std::floor((x0 - left) / kCell));
        int r0 = static_cast<int>(std::floor((y0 - top)  / kCell));
        for (int r = r0; top + r * kCell < y1; ++r) {
            double cy0 = std::max(top + r * kCell, y0);
            double cy1 = std::min(top + (r + 1) * kCell, y1);
            for (int c = c0 + ((c0 + r) % 2 == 0 ? 1 : 0); left + c * kCell < x1; c += 2) {
                double cx0 = std::max(left + c * kCell, x0);
                double cx1 = std::min(left + (c + 1) * kCell, x1);
                if (cx1 > cx0 && cy1 > cy0)
                    ctx->DrawFilledRectangle(Rect2Dd(cx0, cy0, cx1 - cx0, cy1 - cy0),
                                             dark, 0.0f);
            }
        }
    }
    ctx->PopState();
}

bool UltraCanvasMediaSurface::HasDecodeFailure() const {
    return image && !image->errorMessage.empty();
}

void UltraCanvasMediaSurface::ReportDecodeFailure() {
    if (decodeFailureReported || !HasDecodeFailure()) return;
    decodeFailureReported = true;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app || !onDecodeFailed) return;
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    app->StartTimer(0, false, [self, this](TimerId) {
        if (self.expired()) return;
        if (onDecodeFailed) onDecodeFailed();
    });
}

void UltraCanvasMediaSurface::DrawCurrent(IRenderContext* ctx, const Rect2Df& b) {
    if (slideOffset != 0.0 && slideNeighbour && slideNeighbour->IsValid()) {
        const double iw = slideNeighbour->GetWidth();
        const double ih = slideNeighbour->GetHeight();
        const double s = FitScale(iw, ih, 0);
        const double cx = b.width * 0.5 + slideOffset + (slideOffset < 0.0 ? 1.0 : -1.0) * (b.width + kSlideGap);
        DrawBackdrop(ctx, b, iw, ih, s, cx, b.height * 0.5, 0, 1.0);
        Blit(ctx, slideNeighbour, slideNeighbourPixmap, iw, ih, s, cx, b.height * 0.5, 0, false, false, 1.0);
    }
    if (!image || !image->IsValid()) {
        // A picture whose pixels would not decode says so; the reason is in
        // the info bar and the Details panel.
        const std::string text = HasDecodeFailure() ? Tr("Cannot decode this picture") : emptyText;
        if (text.empty()) return;
        ctx->SetFontSize(16);
        ctx->SetTextPaint(Color(130, 130, 140, 255));
        Point2Dd p = ctx->CalculateCenteredTextPosition(
                text, Rect2Dd(b.x, b.y, b.width, b.height));
        ctx->DrawText(text, p);
        return;
    }
    double iw = image->GetWidth();
    double ih = image->GetHeight();
    double fit = FitScale(iw, ih, rotationQuarters);
    double s = fit * zoom;
    double cx = b.width * 0.5 + panX + slideOffset;
    double cy = b.height * 0.5 + panY;
    // Colour-adjusted pixmap wins; otherwise an animated image draws its
    // current frame; a plain still falls through to the image itself.
    std::shared_ptr<UCPixmap> pm = processed ? processed : animator.GetCurrentFramePixmap();
    DrawBackdrop(ctx, b, iw, ih, s, cx, cy, rotationQuarters, 1.0);
    Blit(ctx, image, pm, iw, ih, s, cx, cy, rotationQuarters, flipH, flipV, 1.0);
}

void UltraCanvasMediaSurface::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    if (!IsVisible()) return;
    Rect2Df b = GetLocalBounds();
    if (b.width <= 0 || b.height <= 0) return;

    ctx->PushState();
    ctx->ClipRect(Rect2Dd(b.x, b.y, b.width, b.height));
    ctx->DrawFilledRectangle(Rect2Dd(b.x, b.y, b.width, b.height), canvasColor, 0.0f);

    if (transitionActive && (prevImage || image)) {
        double t = std::max(0.0, std::min(transitionProgress, 1.0));
        double cx = b.width * 0.5;
        double cy = b.height * 0.5;

        double iwC = image ? image->GetWidth() : 0;
        double ihC = image ? image->GetHeight() : 0;
        double fitC = FitScale(iwC, ihC, rotationQuarters);

        double iwP = prevImage ? prevImage->GetWidth() : 0;
        double ihP = prevImage ? prevImage->GetHeight() : 0;
        double fitP = prevImage ? FitScale(iwP, ihP, prevRotQ) : 0;

        // Per-style opacity / offset / scale for the outgoing (prev) and
        // incoming (current) layers.
        double prevAlpha = 1.0 - t, curAlpha = t;
        double prevOffX = 0, prevOffY = 0, curOffX = 0, curOffY = 0;
        double prevScaleMul = 1.0, curScaleMul = 1.0;

        switch (transitionStyle) {
            case MediaTransition::CrossFade:
                break;
            case MediaTransition::FadeOutIn:
                if (t < 0.5) { prevAlpha = 1.0 - 2.0 * t; curAlpha = 0.0; }
                else         { prevAlpha = 0.0; curAlpha = 2.0 * t - 1.0; }
                break;
            case MediaTransition::SlideHorizontal:
                prevAlpha = curAlpha = 1.0;
                prevOffX = -b.width * t;
                curOffX  =  b.width * (1.0 - t);
                break;
            case MediaTransition::SlideVertical:
                prevAlpha = curAlpha = 1.0;
                prevOffY = -b.height * t;
                curOffY  =  b.height * (1.0 - t);
                break;
            case MediaTransition::ZoomFade:
                curScaleMul = 1.18 - 0.18 * t;   // settle from 1.18x to 1.0x
                break;
            default:
                prevAlpha = 0.0; curAlpha = 1.0;
                break;
        }

        if (prevImage && prevAlpha > 0.001) {
            DrawBackdrop(ctx, b, iwP, ihP, fitP * prevScaleMul,
                         cx + prevOffX, cy + prevOffY, prevRotQ, prevAlpha);
            Blit(ctx, prevImage, prevProcessed, iwP, ihP, fitP * prevScaleMul,
                 cx + prevOffX, cy + prevOffY, prevRotQ, prevFlipH, prevFlipV, prevAlpha);
        }
        if (image && curAlpha > 0.001) {
            std::shared_ptr<UCPixmap> curPm =
                    processed ? processed : animator.GetCurrentFramePixmap();
            DrawBackdrop(ctx, b, iwC, ihC, fitC * curScaleMul,
                         cx + curOffX, cy + curOffY, rotationQuarters, curAlpha);
            Blit(ctx, image, curPm, iwC, ihC, fitC * curScaleMul,
                 cx + curOffX, cy + curOffY, rotationQuarters, flipH, flipV, curAlpha);
        }
    } else {
        DrawCurrent(ctx, b);
    }

    ctx->PopState();

    // Only drawing decodes the pixels, so only now is a failure known. The
    // first frame of a broken picture is empty; the next one carries the
    // message above.
    if (HasDecodeFailure() && !decodeFailureReported) {
        ReportDecodeFailure();
        RequestRedraw();
    }
}

bool UltraCanvasMediaSurface::HandleWheelZoom(const UCEvent& event) {
    if (!image || !image->IsValid()) return false;
    if (!zoomAnim.IsBound()) {
        zoomAnim.Bind([this](double f) { ApplyZoomFactorAtCursor(f, zoomCursor); },
                      [this] {
                          RequestRedraw();
                          if (onViewChanged) onViewChanged();
                      });
    }
    zoomCursor = Point2Di(event.pointer.x, event.pointer.y);
    // A notch of a wheel is one step; a touchpad's stream of events is a
    // share of one each - the travel the event measured, or its timing's
    // share (UltraCanvasWheelZoomStep).
    const double step = wheelZoomStep.Factor(1.15, event);
    zoomAnim.ZoomBy(UltraCanvasWheelZoomStep::ZoomsIn(event) ? step : (1.0 / step), zoom, 0.05, 64.0);
    return true;
}

// One zoom step about the cursor. A wheel notch is eased in as a run of these
// (UltraCanvasSmoothZoom), and applying them in a row about the same cursor is
// exactly applying their product once.
void UltraCanvasMediaSurface::ApplyZoomFactorAtCursor(double factor,
                                                      const Point2Di& cursor) {
    if (!image || !image->IsValid()) return;
    Rect2Df b = GetLocalBounds();
    double iw = std::max(1, image->GetWidth());
    double ih = std::max(1, image->GetHeight());
    double fit = FitScale(iw, ih, rotationQuarters);
    if (fit <= 0.0) return;

    double newZoom = std::max(0.05, std::min(zoom * factor, 64.0));
    if (newZoom == zoom) return;

    // Anchor the zoom under the cursor only when the image is un-rotated /
    // un-mirrored (the simple screen<->image mapping holds). Otherwise zoom
    // about the centre.
    if (rotationQuarters == 0 && !flipH && !flipV) {
        double sOld = fit * zoom;
        double leftOld = b.width * 0.5 + panX - iw * sOld * 0.5;
        double topOld  = b.height * 0.5 + panY - ih * sOld * 0.5;
        double imgX = (cursor.x - leftOld) / sOld;
        double imgY = (cursor.y - topOld)  / sOld;
        zoom = newZoom;
        double sNew = fit * zoom;
        double cxNew = cursor.x - imgX * sNew + iw * sNew * 0.5;
        double cyNew = cursor.y - imgY * sNew + ih * sNew * 0.5;
        panX = cxNew - b.width * 0.5;
        panY = cyNew - b.height * 0.5;
    } else {
        zoom = newZoom;
    }
}

bool UltraCanvasMediaSurface::OnWheelTravel(const UCEvent& event) {
    // The picture zooms by the travel as it comes (HandleWheelZoom).
    return HandleWheelZoom(event);
}

bool UltraCanvasMediaSurface::OnEvent(const UCEvent& event) {
    auto* app = UltraCanvasApplication::GetInstance();
    switch (event.type) {
        case UCEventType::MouseWheel:
            return HandleWheelZoom(event);

        case UCEventType::MouseDown:
            if (Contains(event.pointer)) {
                pressing = true;
                dragging = false;
                pressX = lastX = event.pointer.x;
                pressY = lastY = event.pointer.y;
                pressButton = event.button;
                SetFocus(true);
                if (app) app->CaptureMouse(this);
                return true;
            }
            return false;

        case UCEventType::MouseMove:
            if (pressing) {
                double dx = event.pointer.x - pressX;
                double dy = event.pointer.y - pressY;
                if (!dragging && (dx * dx + dy * dy) > 16) dragging = true;
                // A fitted picture has nothing to bring into view: a finger
                // that strays up or down does not drag it off its place.
                if (dragging && !(event.fromTouch && IsAutoFit())) {
                    panX += event.pointer.x - lastX;
                    panY += event.pointer.y - lastY;
                    lastX = event.pointer.x;
                    lastY = event.pointer.y;
                    RequestRedraw();
                }
                return true;
            }
            return false;

        case UCEventType::MouseUp:
            if (pressing) {
                pressing = false;
                if (app) app->ReleaseMouse();
                bool wasDrag = dragging;
                dragging = false;
                // A click (no drag) navigates: left = next, right = previous —
                // works whether or not the image is zoomed in. A finger
                // swipes to the next one instead, and its press may end
                // without a click (a second finger landing).
                if (!wasDrag && onNavigate && !event.fromTouch) {
                    if (pressButton == UCMouseButton::Left)       onNavigate(1);
                    else if (pressButton == UCMouseButton::Right)  onNavigate(-1);
                }
                // The release of a press that a swipe took over is outside.
                if (!wasDrag && onTap && event.fromTouch && event.touchPointCount < 2 && Contains(event.pointer))
                    onTap();
                return true;
            }
            return false;

        case UCEventType::MouseDoubleClick:
            ResetView();   // back to fit-to-window
            if (event.fromTouch && onTap) onTap();   // takes the first tap's back
            return true;

        case UCEventType::Drop:
            if (onFilesDropped && !event.droppedFiles.empty()) {
                onFilesDropped(event.droppedFiles);
                return true;
            }
            return false;

        case UCEventType::KeyDown: {
            UCKeys k = event.virtualKey;
            if (k == UCKeys::Left)  { if (onNavigate) onNavigate(-1); return true; }
            if (k == UCKeys::Right) { if (onNavigate) onNavigate(1);  return true; }
            if (k == UCKeys::Up)    { ZoomBy(1.15);       return true; }
            if (k == UCKeys::Down)  { ZoomBy(1.0 / 1.15); return true; }
            if (event.character == '+' || event.character == '=') { ZoomBy(1.15); return true; }
            if (event.character == '-') { ZoomBy(1.0 / 1.15); return true; }
            if (event.character == '0') { ResetView(); return true; }
            if (event.character == 'r' || event.character == 'R') { RotateBy(1); return true; }
            return false;
        }

        default:
            return false;
    }
}

#ifdef HAS_LIBVIPS
// An SVG the image pipeline rasterized: a drawing, which its loader draws
// again at any scale. Only one read from a file can be drawn again.
static bool IsRedrawableDrawing(const vips::VImage& v) {
    if (vips_image_get_typeof(v.get_image(), "vips-loader") == 0) return false;
    const char* loader = nullptr;
    if (vips_image_get_string(v.get_image(), "vips-loader", &loader) != 0 || !loader) return false;
    const char* file = v.filename();
    return std::strncmp(loader, "svgload", 7) == 0 && file && *file;
}
#endif

#ifdef HAS_LIBVIPS
// A drawing has no pixels of its own: drawn again at the size chosen
// it stays sharp, where stretching the picture read at its page size
// would blur it. The size is the one shown, so a quarter turn (`q`) swaps
// the sides back; drawn at the larger of the two scales, the writer
// then only ever shrinks the other side to fit. Anything else as it is.
static vips::VImage DrawnForSize(const vips::VImage& v, const FileSaveImageSize& size, int q) {
    if (size.IsOriginal() || v.width() <= 0 || v.height() <= 0 || !IsRedrawableDrawing(v)) return v;
    const int w = (q % 2 == 1) ? size.height : size.width;
    const int h = (q % 2 == 1) ? size.width : size.height;
    const double scale = std::max(static_cast<double>(w) / v.width(),
                                  static_cast<double>(h) / v.height());
    return vips::VImage::new_from_file(v.filename(), vips::VImage::option()->set("scale", scale));
}
#endif

FileSavePicture UltraCanvasMediaSurface::GetSavePicture() const {
    FileSavePicture picture;
    if (!image || !image->IsValid()) return picture;
    int w = image->GetWidth();
    int h = image->GetHeight();
#ifdef HAS_LIBVIPS
    // What Save starts from: the size the pipeline reads the file at (an
    // SVG's is its own size on the page), not the size it is shown at.
    try {
        vips::VImage v = image->GetVImage();
        w = v.width();
        h = v.height();
        picture.drawing = IsRedrawableDrawing(v);
    } catch (...) {
        // The header did not read: the size the image reported.
    }
#endif
    if ((((rotationQuarters % 4) + 4) % 4) % 2 == 1) std::swap(w, h);
    picture.width = w;
    picture.height = h;
    return picture;
}

bool UltraCanvasMediaSurface::SaveProcessed(const std::string& path, std::string& error) {
    return SaveProcessed(path, FileSaveImageSize(), error);
}

bool UltraCanvasMediaSurface::SaveProcessed(const std::string& path, const FileSaveImageSize& size,
                                            std::string& error) {
    if (!image || !image->IsValid()) { error = Tr("No image to save"); return false; }
#ifdef HAS_LIBVIPS
    try {
        vips::VImage v = image->GetVImage();
        int q = ((rotationQuarters % 4) + 4) % 4;
        v = DrawnForSize(v, size, q);
        PixelFX::PFXImage p(v);
        p = ApplyColourAdjustments(p, adjust);
        if      (q == 1) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D90);
        else if (q == 2) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D180);
        else if (q == 3) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D270);
        if (flipH) p = PixelFX::Resample::FlipHorizontal(p);
        if (flipV) p = PixelFX::Resample::FlipVertical(p);
        // At another size, or once the user has stored settings for the
        // format (the Save dialog's Settings): the image writer's options -
        // the settings, and the size. Otherwise the writer's own defaults,
        // as before.
        UCImageSave::ImageExportOptions options;
        if ((!size.IsOriginal() || UltraCanvasFileLoader::HasStoredSaveSettings(path)) &&
            UltraCanvasFileLoader::GetImageExportOptions(path, size, options)) {
            const std::string err = ExportVImage(p, path, options);
            if (!err.empty()) { error = err; return false; }
            return true;
        }
        if (!PixelFX::FileIO::Save(p, path)) {
            error = PixelFX::GetLastError();
            if (error.empty()) error = Tr("Save failed");
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    } catch (...) {
        error = Tr("Unknown error during save");
        return false;
    }
#else
    (void)size;
    error = Tr("Saving requires libvips support");
    return false;
#endif
}

bool UltraCanvasMediaSurface::GetProcessedPixels(std::vector<uint8_t>& rgba, int& width, int& height,
                                                 std::string& error, int maxEdge,
                                                 const FileSaveImageSize& size) const {
    if (!image || !image->IsValid()) { error = Tr("No image to print"); return false; }
#ifdef HAS_LIBVIPS
    try {
        // What SaveProcessed writes at the picture's own size: the colour
        // adjustments, then the turn, then the mirror.
        const int q = ((rotationQuarters % 4) + 4) % 4;
        PixelFX::PFXImage p(DrawnForSize(image->GetVImage(), size, q));
        p = ApplyColourAdjustments(p, adjust);
        if      (q == 1) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D90);
        else if (q == 2) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D180);
        else if (q == 3) p = PixelFX::Resample::Rot(p, PixelFX::Angle::D270);
        if (flipH) p = PixelFX::Resample::FlipHorizontal(p);
        if (flipV) p = PixelFX::Resample::FlipVertical(p);
        const int longEdge = std::max(p.Width(), p.Height());
        if (maxEdge > 0 && longEdge > maxEdge)
            p = PixelFX::Resample::Resize(p, static_cast<double>(maxEdge) / longEdge);
        UCRasterLayer layer;
        if (!layer.FromPixelFX(p) || !layer.IsValid()) {
            error = Tr("The picture could not be read for printing");
            return false;
        }
        width = layer.GetWidth();
        height = layer.GetHeight();
        rgba.assign(layer.Data(), layer.Data() + static_cast<size_t>(width) * height * 4);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    } catch (...) {
        error = Tr("Unknown error while preparing the picture");
        return false;
    }
#else
    (void)rgba; (void)width; (void)height; (void)maxEdge; (void)size;
    error = Tr("Printing a picture requires libvips support");
    return false;
#endif
}

// ===========================================================================
// MEDIA VIEWER
// ===========================================================================

UltraCanvasMediaViewer::UltraCanvasMediaViewer(const std::string& identifier,
                                               float x, float y, float w, float h)
    : UltraCanvasContainer(identifier, x, y, w, h) {
    BuildUI(w, h);
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
    neighboursWanted = true;   // a phone: there is only the finger
#endif
    // The attachments an earlier session opened, a day old, go now - not
    // only when this session opens one too.
    SweepOpenedAttachmentsOnce();
}

UltraCanvasMediaViewer::~UltraCanvasMediaViewer() {
    // The key filter captures `this`; it must not outlive the widget.
    RemoveKeyFilter();
    // So do the session-lock listener and the idle timer.
    if (sessionLockListener) RemoveSessionLockListener(sessionLockListener);
    if (idleTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(idleTimer);
        idleTimer = 0;
    }
    // The timer and the thread of a swipe call back into this viewer too.
    if (settleTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(settleTimer);
        settleTimer = 0;
    }
    if (neighbourWorker.joinable()) neighbourWorker.join();
    // Same for the Curves dialog: it lives in the application's window list and
    // would call back into a destroyed viewer.
    if (auto dlg = curvesDialog.lock()) {
        dlg->onCurvesChanged = nullptr;
        dlg->onAccept = nullptr;
        dlg->onCancel = nullptr;
        dlg->Close();
    }
    if (slideshowTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(slideshowTimer);
        slideshowTimer = 0;
    }
    StopVideoClipTimer();
    // A video still being saved is stopped - what it wrote goes - and its
    // thread is waited for: it reports to this viewer.
    StopVideoSave();
}

std::shared_ptr<UltraCanvasUIElement> UltraCanvasMediaViewer::BuildAdjustSlider(
        const std::string& id, const std::string& caption,
        float minV, float maxV, float value, std::function<void(float)> onChange) {
    auto box = std::make_shared<UltraCanvasContainer>(id + "_box", 0, 0, 124, 64);
    box->layout.SetFlexColumn().SetFlexGap(2)
               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);

    auto lbl = std::make_shared<UltraCanvasLabel>(id + "_lbl", 0, 0, 124, 16, caption);
    lbl->SetFontSize(11);
    KeepDarkChrome(*lbl);
    lbl->SetTextColor(Color(210, 210, 216, 255));
    lbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    box->AddChild(lbl);

    // "Gamma  1.00" — the caption carries the live value, so a photo edit can
    // be repeated instead of being dialled in by eye.
    auto caption_text = [caption](float v) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s  %.2f", caption.c_str(), v);
        return std::string(buf);
    };
    lbl->SetText(caption_text(value));

    auto sld = std::make_shared<UltraCanvasSlider>(id, 0, 0, 124, 22);
    sld->SetRange(minV, maxV);
    // Continuous: these are fractional ranges (gamma 0.2..3.0, a channel gain
    // 0..2), where any snapping increment would cost most of the scale.
    sld->SetStep(0.0f);
    sld->SetFocusOnClick(false);   // Left / Right go on browsing the files
    sld->SetValue(value);
    sld->onValueChanged = [this, onChange, lbl, caption_text](float v) {
        lbl->SetText(caption_text(v));
        if (suppressAdjustCallbacks) return;
        if (onChange) onChange(v);
    };
    sld->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    box->AddChild(sld);

    // Reset puts the control back where it was built.
    adjustResetters.push_back([sld, value]() { sld->SetValue(value); });

    return box;
}

void UltraCanvasMediaViewer::BuildUI(float w, float h) {
    SetBackgroundColor(kViewerGround);
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    BuildPhoneHeader();

    // ----- FOLDER BREADCRUMB (top, UltraFiler's path bar) -----
    // Built by BuildFolderBreadcrumb, the shared folder path mechanism (see
    // UpdateBreadcrumb): "Computer" + drive + one node per folder. Each segment
    // navigates to that folder; its dropdown lists the folders inside that
    // segment so the path can be extended one level. Long paths collapse their
    // middle segments into a "..." overflow menu, keeping the root and the last
    // two folders visible.
    // The look is UltraFiler's path bar as it stands on a dark row - the
    // viewer's chrome is dark in either theme: arrow segments, the folders on
    // the way in the dark look's raised grey, the folder shown in #0078D7
    // with white on it, and the bar's own colour as the seam between two.
    breadcrumb = std::make_shared<UltraCanvasBreadcrumb>("MV_Breadcrumb", 0, 0, 0, 30);
    {
        const Color barColor(30, 30, 36, 255);
        BreadcrumbStyle bs = BreadcrumbStyle::FromTheme(DarkChromeLook(), BreadcrumbStyle::Arrow());
        bs.currentItemBackgroundColor = Color(0, 120, 215, 255);   // #0078D7, UltraFiler's default
        bs.currentItemTextColor = Colors::White;
        bs.separatorColor = barColor;
        bs.overflowMode = BreadcrumbOverflowMode::Collapse;  // collapse middle into "..."
        bs.keepFirstItemOnCollapse = true;
        bs.minVisibleAfterCollapse = 2;
        // Compact segment metrics (as on the filer's path row) so a deep path
        // keeps as many folders as possible before collapsing.
        bs.arrowSize = 8;
        bs.itemPaddingHorizontal = 9;
        bs.itemPaddingVertical = 3;
        bs.fontStyle.fontSize = 11.0f;
        bs.backgroundColor = barColor;
        breadcrumb->SetStyle(bs);
    }
    breadcrumb->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    breadcrumb->SetVisible(false);   // shown once a folder is known
    AddChild(breadcrumb);

    // ----- TOP TOOLBAR: navigation + slideshow, then view + edit -----
    // One compact row: flat buttons with small icons. A window too narrow for
    // every control scrolls the row (mouse wheel, edge chevron) instead of
    // clipping it. Details is not on it - the info bar under the picture
    // carries that button.
    toolbar = std::make_shared<UltraCanvasToolbar>("MV_Toolbar", 0, 0, 0, 30);
    toolbar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    {
        ToolbarAppearance app = toolbar->GetAppearance();
        app.style = ToolbarStyle::Flat;
        app.showIconLabels = false;
        app.hasShadow = false;
        app.iconSize = ToolbarIconSize::Small;
        toolbar->SetAppearance(app);
    }
    toolbar->SetOverflowMode(ToolbarOverflowMode::Scroll);

    IconOnly(toolbar->AddButton("mv_open", "", ViewerIconPath("folder-open.svg"),
                                [this] { ShowOpenDialog(); }),
             Tr("Open a file or folder"));
    // Save as and Print are always on the row, greyed where the file on show
    // has nothing to save or does not print (ApplyToolAvailability).
    IconOnly(toolbar->AddButton("mv_save", "", ViewerIconPath("save.svg"),
                                [this] { ShowSaveDialog(); }),
             Tr("Save as") + "\xE2\x80\xA6 (Ctrl+S)");
    IconOnly(toolbar->AddButton("mv_print", "", ViewerIconPath("print.svg"),
                                [this] { Print(); }),
             Tr("Print") + " (Ctrl+P)");
    toolbar->AddSeparator("mv_sep0");
    IconOnly(toolbar->AddButton("mv_prev", "", ViewerIconPath("angle-left.svg"),
                                [this] { Previous(); }),
             Tr("Previous file (Left)"));
    IconOnly(toolbar->AddButton("mv_next", "", ViewerIconPath("angle-right.svg"),
                                [this] { Next(); }),
             Tr("Next file (Right)"));
    toolbar->AddSeparator("mv_sep1");
    // The icon and tooltip follow the slideshow: play, then pause while it
    // runs (SyncPlayButton).
    playButton = IconOnly(toolbar->AddToggleButton("mv_play", "", ViewerIconPath("slideshow.svg"),
            [this](bool on) { if (on) StartSlideshowByUser(); else PauseSlideshow(); }),
            Tr("Start the slideshow") + " (Space)");
    replayButton = IconOnly(toolbar->AddToggleButton("mv_replay", "", ViewerIconPath("repeat.svg"),
            [this](bool on) { SetAutoReplay(on); }),
            Tr("Auto-replay: play every entry, then start the list again"));
    // The two dropdowns show their current value - "5 s", "Cross fade" - which
    // is what a value picker is for; the tooltip says which value it is.
    {
        auto dd = toolbar->AddDropdownButton("mv_interval", "",
                { "3 s", "5 s", "7 s", "10 s" },
                [this](const std::string& s) {
                    double sec = std::atof(s.c_str());
                    if (sec > 0) SetSlideshowIntervalSeconds(sec);
                });
        dd->SetTooltip(Tr("Slideshow interval"));
        dd->SetSelectedIndex(1, false);      // 5 s, the default
    }
    {
        // The names as the person reads them, in the order of `kinds`: the
        // callback is handed the chosen text, so it is looked up in the very
        // list the box was filled from, whatever the language.
        const std::vector<std::string> names = {
            TrC("transition", "None"), TrC("transition", "Cross fade"), TrC("transition", "Fade out/in"),
            TrC("transition", "Slide H"), TrC("transition", "Slide V"), TrC("transition", "Zoom") };
        static const MediaTransition kinds[] = {
            MediaTransition::NoTransition, MediaTransition::CrossFade, MediaTransition::FadeOutIn,
            MediaTransition::SlideHorizontal, MediaTransition::SlideVertical, MediaTransition::ZoomFade };
        auto dd = toolbar->AddDropdownButton("mv_trans", "", names,
                [this, names](const std::string& s) {
                    MediaTransition t = MediaTransition::CrossFade;
                    for (size_t i = 0; i < names.size(); ++i)
                        if (s == names[i]) t = kinds[i];
                    SetTransition(t);
                });
        dd->SetTooltip(Tr("Slideshow transition"));
        dd->SetSelectedIndex(1, false);      // Cross fade, the default
    }
    // In the group that is always on the row: every kind of file goes full
    // screen, the ones without a zoom too.
    IconOnly(toolbar->AddButton("mv_fullscreen", "", ViewerIconPath("fullscreen.svg"),
                                [this] { ToggleFullScreen(); }),
             Tr("Full screen") + " (F11)");
    toolbar->AddSeparator("mv_sep2");

    IconOnly(toolbar->AddButton("mv_zoomout", "", ViewerIconPath("zoom-out.svg"),
                                 [this] { ZoomOut(); }),
             Tr("Zoom out (-)"));
    {
        // "Fit" in the person's language is the box's first item, and what the
        // callback is handed when it is chosen.
        const std::string fitText = Tr("Fit");
        toolbar->AddDropdownButton("mv_zoom", "",
                { fitText, "25%", "50%", "75%", "100%", "150%", "200%", "400%" },
                [this, fitText](const std::string& s) {
                    if (s == fitText) ZoomToFit();
                    else              ZoomPercentAction(std::atof(s.c_str()));
                })->SetTooltip(Tr("Zoom level"));
    }
    IconOnly(toolbar->AddButton("mv_zoomin", "", ViewerIconPath("zoom-in.svg"),
                                 [this] { ZoomIn(); }),
             Tr("Zoom in (+)"));
    IconOnly(toolbar->AddButton("mv_fit", "", ViewerIconPath("zoom-fit.svg"),
                                 [this] { ZoomToFit(); }),
             Tr("Fit to window"));
    toolbar->AddSeparator("mv_sep3");
    IconOnly(toolbar->AddButton("mv_rotl", "", ViewerIconPath("rotate-left.svg"),
                                 [this] { if (surface) surface->RotateBy(-1); }),
             Tr("Rotate left"));
    IconOnly(toolbar->AddButton("mv_rotr", "", ViewerIconPath("rotate-right.svg"),
                                 [this] { if (surface) surface->RotateBy(1); }),
             Tr("Rotate right"));
    IconOnly(toolbar->AddButton("mv_mirh", "", ViewerIconPath("mirror-h.svg"),
                                 [this] { if (surface) surface->ToggleFlipHorizontal(); }),
             Tr("Mirror horizontally"));
    IconOnly(toolbar->AddButton("mv_mirv", "", ViewerIconPath("mirror-v.svg"),
                                 [this] { if (surface) surface->ToggleFlipVertical(); }),
             Tr("Mirror vertically"));
    toolbar->AddSeparator("mv_sep4");
    // The panel follows the toggle only while the shown file takes colour
    // adjustments (ApplyToolAvailability); the toggle remembers it meanwhile.
    IconOnly(toolbar->AddToggleButton("mv_adjust", "", ViewerIconPath("settings-sliders.svg"),
            [this](bool on) { adjustPanelOpen = on; ApplyToolAvailability(); }),
            Tr("Adjustments: gamma, brightness, colour, sharpen"));
    IconOnly(toolbar->AddButton("mv_curves", "", ViewerIconPath("curves.svg"),
                                 [this] { ShowCurvesDialog(); }),
             Tr("Curves"));
    IconOnly(toolbar->AddButton("mv_unlock", "", ViewerIconPath("unlock.svg"),
                                 [this] { Unlock(); }),
             Tr("Unlock: show this password-protected file (Enter)"));
    IconOnly(toolbar->AddButton("mv_repair", "", ViewerIconPath("repair.svg"),
                                 [this] { RepairVideo(); }),
             Tr("Repair: write a copy of this damaged video that plays"));
    AddChild(toolbar);

    // ----- ADJUSTMENTS PANEL (hidden until "Adjust" is toggled) -----
    adjustPanel = std::make_shared<UltraCanvasContainer>("MV_Adjust", 0, 0, 0, 84);
    adjustPanel->SetBackgroundColor(Color(34, 34, 40, 255));
    adjustPanel->layout.SetFlexRow().SetFlexGap(10)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    adjustPanel->SetPadding(8, 12, 8, 12);
    adjustPanel->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    adjustPanel->SetVisible(false);

    adjustPanel->AddChild(BuildAdjustSlider("adj_gamma", Tr("Gamma"), 0.2f, 3.0f, 1.0f,
            [this](float v) { adjustments.gamma = v; ApplyAdjustments(); }));
    adjustPanel->AddChild(BuildAdjustSlider("adj_bright", Tr("Brightness"), 0.2f, 2.5f, 1.0f,
            [this](float v) { adjustments.brightness = v; ApplyAdjustments(); }));
    adjustPanel->AddChild(BuildAdjustSlider("adj_red", Tr("Red"), 0.0f, 2.0f, 1.0f,
            [this](float v) { adjustments.red = v; ApplyAdjustments(); }));
    adjustPanel->AddChild(BuildAdjustSlider("adj_green", Tr("Green"), 0.0f, 2.0f, 1.0f,
            [this](float v) { adjustments.green = v; ApplyAdjustments(); }));
    adjustPanel->AddChild(BuildAdjustSlider("adj_blue", Tr("Blue"), 0.0f, 2.0f, 1.0f,
            [this](float v) { adjustments.blue = v; ApplyAdjustments(); }));
    adjustPanel->AddChild(BuildAdjustSlider("adj_sharp", Tr("Sharpen"), 0.0f, 3.0f, 0.0f,
            [this](float v) { adjustments.sharpen = v; ApplyAdjustments(); }));

    // Auto-optimise latches (it is a state of the adjustments, not an action),
    // so it is a toggle whose pressed look says whether it is on; Reset is a
    // plain click. Both are icons with the caption as tooltip, like the toolbar.
    auto makeAdjustButton = [](const std::string& id, const std::string& icon,
                               const std::string& tooltip) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, 34, 28, "");
        b->SetIcon(ViewerIconPath(icon));
        b->SetIconSize(18, 18);
        b->SetIconPosition(ButtonIconPosition::Center);
        b->SetIconSpacing(0);
        b->SetUseIconAsMask(true);
        b->SetTooltip(tooltip);
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return b;
    };
    auto autoBtn = makeAdjustButton("adj_auto", "wand.svg", Tr("Auto-optimise"));
    autoBtn->SetCanToggled(true);
    autoBtn->onToggle = [this](bool on) {
        adjustments.autoOptimize = on;
        ApplyAdjustments();
    };
    adjustResetters.push_back([b = autoBtn.get()] { b->SetPressed(false); });
    adjustPanel->AddChild(autoBtn);

    auto resetBtn = makeAdjustButton("adj_reset", "reload.svg", Tr("Reset adjustments"));
    resetBtn->onClick = [this] { ResetAdjustments(); };
    adjustPanel->AddChild(resetBtn);
    AddChild(adjustPanel);

    // ----- CENTRAL IMAGE SURFACE -----
    surface = std::make_shared<UltraCanvasMediaSurface>("MV_Surface");
    surface->SetEmptyText(Tr("No media"));
    surface->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    surface->onNavigate = [this](int d) { if (d < 0) Previous(); else Next(); };
    surface->onViewChanged = [this] { UpdateInfoBar(); };
    surface->onTap = [this] { if (phoneLayout) SetPhoneBarsHidden(!phoneBarsHidden); };
    surface->onDecodeFailed = [this] {
        // Nothing to zoom, turn or recolour once the pixels did not decode.
        UpdateToolAvailability();
        UpdateInfoBar();
        if (IsDetailsVisible()) UpdateDetailedInfo();
    };
    surface->onFilesDropped = [this](const std::vector<std::string>& files) {
        HandleDroppedFiles(files);
    };
    surface->SetAdjustments(adjustments);
    // Every file gets a backdrop that suits it until the user (or the host)
    // picks one.
    surface->SetTransparentBackground(TransparentImageBackground::Auto);
    AddChild(surface);

#ifdef ULTRACANVAS_PLUGIN_PDF
    // ----- PDF DOCUMENT VIEW (shown instead of the image surface for PDFs) -----
    // Built with a zero size so the flex layout (not a fixed CSS size) drives it.
    {
        auto pv = std::make_shared<UltraCanvasPDFView>("MV_PDFView", 0, 0, 0, 0);
        pv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        pv->onPageChanged = [this](int, int) { UpdateInfoBar(); };
        // The page zooms with the wheel and the keyboard, so the info bar
        // reports the zoom the way it does for images.
        pv->onZoomChanged = [this](float) { UpdateInfoBar(); };
        // Page numbers drawn over the thumbnail pages (not captions beneath).
        pv->SetThumbnailNumberStyle(
            UltraCanvasPDFView::ThumbnailNumberStyle::Overlay);
        pv->SetVisible(false);
        pdfView = pv;
        AddChild(pdfView);
        // Page-inventory width and wheel zoom as configured on the viewer.
        ApplyPDFViewSettings();
    }
#endif

    // ----- SPREADSHEET VIEW (shown for ODS / CSV / TSV) -----
    {
        auto sv = std::make_shared<UltraCanvasSpreadsheet>("MV_Sheet", 0, 0, 0, 0);
        sv->onUndoStackChange = [this] { sheetEdited = true; };   // Save as writes the sheet, not the file
        sv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        sv->SetVisible(false);
        sheetView = sv;
        AddChild(sheetView);
    }

    // ----- 3D MODEL VIEW (shown for STL files) -----
    {
        auto mv = std::make_shared<UltraCanvasSTLElement>("MV_Model", 0, 0, 0, 0);
        mv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        mv->onLoadError = [this](const std::string& err) {
            if (infoLabel) infoLabel->SetText(TrF("Failed to open 3D model: {0}", err));
        };
        mv->SetVisible(false);
        modelView = mv;
        AddChild(modelView);
    }

    // ----- TEXT / SOURCE / MARKDOWN VIEW (display only) -----
    // Display-only, not merely read-only: the area stays out of the focus chain,
    // so it shows no caret and never captures Left/Right — those keep browsing
    // the folder. The viewer scrolls it from HandleViewerKey() instead.
    {
        auto tv = std::make_shared<UltraCanvasTextArea>("MV_Text", 0, 0, 0, 0);
        tv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        tv->SetDisplayOnly(true);
        tv->SetVisible(false);
        textView = tv;
        AddChild(textView);
    }

    // ----- HTML PAGE VIEW (rendered, display only) -----
    // An HTML page - or XML that holds XHTML - is shown as a browser shows
    // it, in the text view's place. Local files only: its style sheets and
    // pictures are read from the disk beside it, a link to another local
    // page opens here, and a web link opens in the browser. A preview sends
    // no forms and plays nothing.
    {
        auto wv = std::make_shared<UltraCanvasWebView>("MV_Web", 0, 0);
        wv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        HTML::PageLoaderServices services;
        // A page replaces the saved web page's parts; what a page asks for
        // is answered from them first, else from the disk.
        auto archive = webArchive = std::make_shared<MediaViewerWebArchive>();
        services.fetch = [archive](const std::string& url, std::function<void(HTML::FetchResult)> done) {
            archive->Clear();
            done(FetchLocalFile(url, archive.get()));
        };
        services.fetchResource = [archive](const std::string& url, const std::string& /*pageUrl*/,
                                           std::function<void(HTML::FetchResult)> done) {
            auto saved = archive->parts.find(url.substr(0, url.find('#')));
            if (saved != archive->parts.end()) { done(saved->second); return; }
            done(FetchLocalFile(url, nullptr));
        };
        services.resolve = ResolveUrl;
        wv->SetServices(std::move(services));
        wv->SetInteractiveForms(false);
        wv->SetMediaPlayback(false);
        wv->SetOpensWebLinks(false);
        // A link that leaves for the web or mail opens in the system's
        // program - but one to a place in the page on show (a saved page's
        // #fragment reads against the address it was saved from) scrolls,
        // and a message's attachment links open or save it.
        UltraCanvasWebView* view = wv.get();
        wv->onExternalLink = [this, view](const std::string& url) {
            if (LowerAscii(url.substr(0, 13)) == "ucattachment:") {
                const std::string what = url.substr(13);
                const size_t slash = what.find('/');
                const std::string action = what.substr(0, slash);
                const size_t index = slash == std::string::npos
                                         ? std::string::npos
                                         : static_cast<size_t>(std::strtoul(what.c_str() + slash + 1, nullptr, 10));
                if (action == "open") OpenAttachment(index);
                else if (action == "save") SaveAttachment(index);
                return;
            }
            const HTML::LoadedPage* shown = view->GetPage();
            const size_t hash = url.find('#');
            if (shown && hash != std::string::npos && !shown->baseUrl.empty() &&
                url.compare(0, hash, shown->baseUrl.substr(0, shown->baseUrl.find('#'))) == 0) {
                view->ScrollToFragment(url.substr(hash + 1));
                return;
            }
            OpenURL(url);
        };
        wv->SetVisible(false);
        webView = wv;
        AddChild(webView);
    }

    // ----- NOTE VIEW (the viewer's own words about a file) -----
    // A *.ucd without a picture to show, a PDF that needs its password: what
    // the viewer says about them reads in its own dark colours, laid out as
    // the Details panel lays out its facts - not on the white page a text
    // file is shown on.
    {
        auto nv = std::make_shared<UltraCanvasTextArea>("MV_Note", 0, 0, 0, 0);
        nv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // Its own dark colours in either theme: left following, a light
        // theme coming round again turned it into a white page.
        nv->SetFollowTheme(false);
        nv->ApplyDarkTheme();
        nv->SetBackgroundColor(Color(24, 24, 28, 255));
        nv->SetFontSize(12);
        nv->SetWordWrap(true);
        nv->SetShowLineNumbers(false);
        nv->SetHighlightSyntax(false);
        nv->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        nv->SetDisplayOnly(true);
        nv->SetVisible(false);
        noteView = nv;
        AddChild(noteView);
    }

    // ----- EBOOK VIEW (EPUB / FB2 / MOBI / AZW) -----
    // Complete reading widget: chapter toolbar, table of contents and reflowing
    // chapter content. Engines come from the eBook registry; registering the
    // built-ins here is idempotent, so the viewer works standalone too.
    {
        RegisterBuiltinEBookEngines();
        auto bv = std::make_shared<UltraCanvasEBookViewer>("MV_Book", 0.f, 0.f);
        bv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bv->SetVisible(false);
        bookView = bv;
        AddChild(bookView);
    }

    // ----- FONT BROWSER (shown for font files) -----
    // Every glyph in the file, in a scrolling grid, with a picker for the
    // ranges it covers. Rasterized straight from the file, so a font that is
    // not installed previews exactly like one that is.
    {
        auto fv = std::make_shared<UltraCanvasFontViewer>("MV_Font", 0.f, 0.f, 0.f, 0.f);
        fv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        fv->SetVisible(false);
        fontView = fv;
        AddChild(fontView);
    }

    // ----- VECTOR DRAWING (shown for drawings this build can read) -----
    // The drawing itself, not a picture of it: the document is rendered at
    // the pane's size and stays sharp at any zoom. Which formats arrive here
    // is the Vector plugin's business (UltraCanvasVectorPreview.h) - core
    // owns the document model and this element, but no reader.
    {
        auto vv = CreateVectorElement("MV_Vector", 0, 0, 0, 0);
        vv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        vv->SetVisible(false);
        // The status bar and the zoom box carry the drawing's zoom, as they do
        // a picture's. The fit the view makes once it has its size is made
        // from its Render(), after the toolbar above it was painted in that
        // frame - so the refresh waits for the next turn of the loop, or the
        // zoom box would keep showing the zoom from before the fit.
        vv->SetOnZoomChangeCallback([this](float) {
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (!app) { UpdateInfoBar(); return; }
            std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
            app->PostToUIThread([this, self]() { if (!self.expired()) UpdateInfoBar(); });
        });
        vectorView = vv;
        AddChild(vectorView);
    }

#ifdef ULTRACANVAS_ENABLE_VIDEO
    // ----- VIDEO PLAYER (shown for video files) -----
    {
        auto vp = std::make_shared<UltraCanvasVideoPlayerElement>("MV_Video", 0, 0, 0, 0);
        vp->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // Move on when a clip ends (during a slideshow, or with Auto-replay).
        vp->onEnded = [this] { AdvanceAfterEntryFinished(true); };
        // A finished PreviewClip is left paused *and muted*; the sound comes
        // back the moment the user resumes it from the transport bar, which is
        // the only point where the pipeline is certain to be playing again.
        vp->onPlay = [this] {
            if (!videoClipUnmutePending) return;
            videoClipUnmutePending = false;
            if (!videoPlayer) return;
            auto* v = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
            if (auto p = v->GetPlayer()) p->SetMute(false);
        };
        vp->SetVisible(false);
        videoPlayer = vp;
        AddChild(videoPlayer);
    }
#endif

#ifdef ULTRACANVAS_ENABLE_AUDIO
    // ----- AUDIO PLAYER (shown for audio files) -----
    {
        auto ap = std::make_shared<UltraCanvasAudioPlayerElement>("MV_Audio", 0, 0, 0, 0);
        ap->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        ap->onEnded = [this] { AdvanceAfterEntryFinished(true); };
        ap->SetVisible(false);
        audioPlayer = ap;
        AddChild(audioPlayer);
    }
#endif

    // ----- BACKDROP PALETTE (directly under the picture) -----
    // Only up for a file that really has transparency (see
    // UpdateTransparencyPalette): the checkered swatch first, then greys and
    // colours. The strip sizes its own swatches to the width it gets, so it
    // fits a narrow preview pane as well as a full window.
    backdropBar = CreateBackdropSwatchBar("MV_Backdrop", 0, 0, 0, 28);
    backdropBar->SetShowAutoEntry(true);
    {
        ColorSwatchBarStyle bs = backdropBar->GetStyle();
        bs.background     = Color(30, 30, 36, 255);
        bs.border         = Color(70, 70, 78, 255);
        bs.hoverBorder    = Color(210, 210, 218, 255);
        bs.selectedBorder = Color(90, 160, 240, 255);
        backdropBar->SetStyle(bs);
    }
    backdropBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    backdropBar->SetVisible(false);
    backdropBar->onColorSelected = [this](const Color& c) {
        SetTransparentBackground(TransparentImageBackground::SolidColor);
        SetTransparentColor(c);
        if (onTransparentBackgroundChanged) {
            onTransparentBackgroundChanged(TransparentImageBackground::SolidColor, c);
        }
    };
    backdropBar->onAutoSelected = [this]() {
        SetTransparentBackground(TransparentImageBackground::Auto);
        if (onTransparentBackgroundChanged) {
            onTransparentBackgroundChanged(TransparentImageBackground::Auto,
                                           GetAutoBackdropColor());
        }
    };
    backdropBar->onCheckeredSelected = [this]() {
        SetTransparentBackground(TransparentImageBackground::Checkered);
        if (onTransparentBackgroundChanged) {
            onTransparentBackgroundChanged(TransparentImageBackground::Checkered,
                                           GetTransparentColor());
        }
    };
    AddChild(backdropBar);

    // ----- BOTTOM INFO BAR -----
    bottomBar = std::make_shared<UltraCanvasContainer>("MV_Bottom", 0, 0, 0, 26);
    bottomBar->SetBackgroundColor(kInfoBarGround);
    bottomBar->layout.SetFlexRow().SetFlexGap(8)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bottomBar->SetPadding(2, 10, 2, 10);
    bottomBar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    infoLabel = std::make_shared<UltraCanvasLabel>("MV_InfoLabel", 0, 0, 0, 20, Tr("No media"));
    infoLabel->SetFontSize(11);
    KeepDarkChrome(*infoLabel);
    infoLabel->SetTextColor(Color(200, 200, 206, 255));
    infoLabel->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bottomBar->AddChild(infoLabel);

    // The zoom, a label of its own that does not shrink: at the end of the
    // info text it was the first thing a narrow pane (UltraFiler's preview)
    // cut off, and it is the one figure there that changes under the hand.
    // Up only while what is shown has a zoom (UpdateInfoBar).
    zoomLabel = std::make_shared<UltraCanvasLabel>("MV_InfoZoom", 0, 0, 0, 20, "");
    zoomLabel->SetFontSize(11);
    KeepDarkChrome(*zoomLabel);
    zoomLabel->SetTextColor(Color(200, 200, 206, 255));
    zoomLabel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    zoomLabel->SetVisible(false);
    bottomBar->AddChild(zoomLabel);

    // Up only while the shown file is password-protected and not unlocked:
    // in the info bar, so a host that hides the top bars (a preview pane)
    // still offers it.
    unlockButton = std::make_shared<UltraCanvasButton>("MV_Unlock", 0, 0, 78, 20, Tr("Unlock"));
    unlockButton->SetIcon(ViewerIconPath("unlock.svg"));
    unlockButton->SetIconSize(14, 14);
    unlockButton->SetIconPosition(ButtonIconPosition::Left);
    unlockButton->SetUseIconAsMask(true);
    unlockButton->SetFontSize(11);
    unlockButton->SetTooltip(Tr("Unlock: show this password-protected file (Enter)"));
    unlockButton->onClick = [this] { Unlock(); };
    unlockButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    unlockButton->SetVisible(false);
    KeepDarkChrome(*unlockButton);
    bottomBar->AddChild(unlockButton);

    // Up only while the shown video is damaged in a way Repair can put right:
    // in the info bar too, for the same reason as Unlock.
    repairButton = std::make_shared<UltraCanvasButton>("MV_Repair", 0, 0, 78, 20, Tr("Repair"));
    repairButton->SetIcon(ViewerIconPath("repair.svg"));
    repairButton->SetIconSize(14, 14);
    repairButton->SetIconPosition(ButtonIconPosition::Left);
    repairButton->SetUseIconAsMask(true);
    repairButton->SetFontSize(11);
    repairButton->SetTooltip(Tr("Repair: write a copy of this damaged video that plays"));
    repairButton->onClick = [this] { RepairVideo(); };
    repairButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    repairButton->SetVisible(false);
    KeepDarkChrome(*repairButton);
    bottomBar->AddChild(repairButton);

    detailsButton = std::make_shared<UltraCanvasButton>("MV_Details", 0, 0, 28, 20, "");
    detailsButton->SetIcon(ViewerIconPath("file-info.svg"));
    detailsButton->SetIconSize(14, 14);
    detailsButton->SetIconPosition(ButtonIconPosition::Center);
    detailsButton->SetIconSpacing(0);
    detailsButton->SetUseIconAsMask(true);
    detailsButton->SetTooltip(Tr("Details"));
    detailsButton->onClick = [this] { ToggleDetails(); };
    detailsButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    KeepDarkChrome(*detailsButton);
    bottomBar->AddChild(detailsButton);

    // The host's settings (SetSettingsAction); up only once there are some.
    settingsButton = std::make_shared<UltraCanvasButton>("MV_Settings", 0, 0, 28, 20, "");
    settingsButton->SetIcon(ViewerIconPath("settings.svg"));
    settingsButton->SetIconSize(14, 14);
    settingsButton->SetIconPosition(ButtonIconPosition::Center);
    settingsButton->SetIconSpacing(0);
    settingsButton->SetUseIconAsMask(true);
    settingsButton->SetTooltip(Tr("Settings"));
    settingsButton->onClick = [this] { if (settingsAction) settingsAction(); };
    settingsButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    settingsButton->SetVisible(false);
    KeepDarkChrome(*settingsButton);
    bottomBar->AddChild(settingsButton);
    AddChild(bottomBar);

    // ----- DETAILS PANEL (over the display area) -----
    // A group box out of the flex flow (absolute) and above every view;
    // Arrange() fits it over whichever view is active. Its caption is the
    // title of what is shown ("Image information"), its close button hides
    // it. Inside: the facts as Markdown in a text area, display-only like the
    // text view so it never takes the keyboard from the browsing keys (the
    // wheel scrolls it and HandleViewerKey() gives it Up / Down / PageUp /
    // PageDown while open), and under it a GIF's palette.
    {
        const Color panelBg(22, 22, 28, 255);
        auto panel = std::make_shared<UltraCanvasGroupBox>("MV_Details_Panel", 0, 0, 0, 0, "");
        panel->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
        panel->SetZIndex(OverlayZOrder::Overlays);
        panel->SetFrameStyle(GroupBoxFrameStyle::Header);
        GroupBoxVisualStyle look = GroupBoxVisualStyle::Default();
        look.backgroundColor       = panelBg;
        look.headerBackgroundColor = Color(34, 34, 42, 255);
        look.borderColor           = Color(255, 255, 255, 50);
        look.cornerRadius          = ThemeRadius::Surface;
        look.titleFont.fontSize    = 12.0f;
        look.titleFont.fontWeight  = FontWeight::Bold;
        look.titleColor            = Color(232, 232, 238, 255);
        look.titleVerticalPadding  = 5.0f;
        look.contentPadding        = 4.0f;
        look.closeIconColor            = Color(170, 170, 182, 255);
        look.closeIconHoverColor       = Color(255, 255, 255, 255);
        look.closeHoverBackgroundColor = Color(255, 255, 255, 36);
        panel->SetVisualStyle(look);
        panel->SetCloseButton(true);
        panel->SetCloseButtonTooltip(Tr("Close (Esc)"));
        panel->onCloseClicked = [this] { SetDetailsVisible(false); };
        panel->layout.SetFlexColumn().SetFlexGap(4);
        panel->SetVisible(false);

        auto dv = std::make_shared<UltraCanvasTextArea>("MV_Details_Text", 0, 0, 0, 0);
        dv->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // Dark as the panel around it, in either theme: left following, a
        // light theme coming round again showed the facts black on white
        // inside the dark frame.
        dv->SetFollowTheme(false);
        dv->ApplyDarkTheme();
        dv->SetBackgroundColor(panelBg);
        dv->SetBorders(0.0f, Colors::Transparent);
        dv->SetFontSize(11);
        dv->SetWordWrap(true);
        dv->SetShowLineNumbers(false);
        dv->SetHighlightSyntax(false);
        dv->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        dv->SetDisplayOnly(true);
        {
            // The section headings ("Metadata", "EXIF") a step above the text,
            // not the document-sized ones a Markdown page has.
            MarkdownHybridStyle md = dv->GetMarkdownStyle();
            md.headerSizeMultipliers = {1.35f, 1.2f, 1.1f, 1.05f, 1.0f, 1.0f};
            md.tableHeaderBackground = Color(44, 44, 54, 255);
            md.tableBorderColor      = Color(78, 78, 90, 255);
            dv->SetMarkdownStyle(md);
        }
        detailsText = dv;
        panel->AddChild(detailsText);
        // The caption and the swatches line up with the tables' text: the text
        // area's padding plus a table cell's.
        const float textInset = dv->GetStyle().textPadding + dv->GetMarkdownStyle().tableCellPadding;

        auto caption = std::make_shared<UltraCanvasLabel>("MV_Details_PaletteCaption", 0, 0, 0, 18, "");
        caption->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        caption->SetFontSize(11);
        caption->SetFontWeight(FontWeight::Bold);
        KeepDarkChrome(*caption);
        caption->SetTextColor(Color(220, 220, 228, 255));
        caption->SetMargin(0, textInset, 0, textInset);
        caption->SetVisible(false);
        detailsPaletteCaption = caption;
        panel->AddChild(detailsPaletteCaption);

        auto swatches = std::make_shared<UltraCanvasColorSwatchBar>("MV_Details_Palette", 0, 0, 0, 10);
        swatches->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        swatches->SetWrap(true);
        ColorSwatchBarStyle sw = swatches->GetStyle();
        sw.swatchSize    = 14.0f;
        sw.minSwatchSize = 10.0f;
        sw.spacing       = 2.0f;
        sw.padding       = 2.0f;
        sw.cornerRadius  = 1.0f;
        sw.border        = Color(255, 255, 255, 40);
        swatches->SetStyle(sw);
        swatches->SetMargin(0, textInset - sw.padding, 0, textInset - sw.padding);
        // The entry under the pointer (or the one clicked) is named in the
        // caption: its index and its value.
        auto describe = [this](int index) {
            auto* cap = static_cast<UltraCanvasLabel*>(detailsPaletteCaption.get());
            auto* bar = static_cast<UltraCanvasColorSwatchBar*>(detailsPalette.get());
            if (!cap || !bar) return;
            if (index < 0 || index >= bar->GetColorCount()) {
                cap->SetText(detailsPaletteText);
                return;
            }
            const Color& c = bar->GetColors()[static_cast<size_t>(index)];
            char buf[96];
            snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
            cap->SetText(TrF("Entry {0}:  {1}   (R {2}, G {3}, B {4})", index, std::string(buf),
                             int(c.r), int(c.g), int(c.b)));
        };
        swatches->onColorHovered = describe;
        swatches->onColorSelected = [this, describe](const Color&) {
            auto* bar = static_cast<UltraCanvasColorSwatchBar*>(detailsPalette.get());
            if (bar) describe(bar->GetSelectedIndex());
        };
        swatches->SetVisible(false);
        detailsPalette = swatches;
        panel->AddChild(detailsPalette);

        detailsView = panel;
        AddChild(detailsView);
    }

    // ----- LOADING RING (OpenFileWhenShown) -----
    // Over the middle of the display while a file is on its way; Arrange()
    // centres it.
    {
        auto ring = CreateBusyIndicator("MV_Loading", 0, 0, 44, 44, BusyIndicatorKind::Ring);
        BusyIndicatorStyle ringStyle = ring->GetStyle();
        ringStyle.arcColor   = Color(200, 200, 212, 255);
        ringStyle.trackColor = Color(255, 255, 255, 28);
        ring->SetStyle(ringStyle);
        ring->SetAccessibleName(Tr("Loading"));
        ring->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
        ring->SetZIndex(OverlayZOrder::Controls);
        ring->SetVisible(false);
        loadingIndicator = ring;
        AddChild(loadingIndicator);
    }

    // Nothing is on show yet, so no view / edit tool applies until a file loads.
    UpdateToolAvailability();

    (void)w; (void)h;
}

bool UltraCanvasMediaViewer::IsDocumentFile(const std::string& path) {
    // Documents rendered through a dedicated document element rather than the
    // image pipeline. PDF is handled by UltraCanvasPDFView (MuPDF) and is only
    // advertised as supported when that plugin is compiled in.
#ifdef ULTRACANVAS_PLUGIN_PDF
    return LowerExt(path) == "pdf";
#else
    (void)path;
    return false;
#endif
}

bool UltraCanvasMediaViewer::IsWordProcessingFile(const std::string& path) {
    // Shown through the PDF view, so only where it is built in. The .tex the
    // same reader takes stays a text file: it is shown as the document it
    // describes, in the text view's Markdown mode.
#ifdef ULTRACANVAS_PLUGIN_PDF
    const std::string e = LowerExt(path);
    return e == "odt" || e == "docx" || e == "doc";
#else
    (void)path;
    return false;
#endif
}

#ifdef ULTRACANVAS_PLUGIN_PDF
namespace {
    // A word-processing document as the pages its print would be: read by
    // UCWordDocumentIO, laid out by the rich-text element - the document's
    // page size and margins, fonts, pictures, tables, header and footer, on
    // white paper in either theme - exported as a PDF in memory and opened
    // by the PDF engine, so the document view shows it as it shows any PDF:
    // zoom, the page strip, page keys, search over its real text.
    enum class WordPagesResult { Opened, NeedsPassword, WrongPassword, Failed };

    WordPagesResult OpenWordDocumentPages(const std::string& path, const std::string& password,
                                          std::unique_ptr<IPDFDocument>& out, std::vector<uint8_t>& pdf,
                                          std::string& error) {
        auto document = std::make_shared<UCRichDocument>();
        if (!UCWordDocumentIO::Load(path, *document, error, password)) {
            // A protected .docx or .odt says so, so the viewer asks for
            // (another) password rather than showing the reader's words.
            std::string unused;
            switch (CheckOfficePassword(path, password, unused)) {
                case OfficeDecryptStatus::PasswordRequired:
                case OfficeDecryptStatus::WrongPassword:
                    return password.empty() ? WordPagesResult::NeedsPassword : WordPagesResult::WrongPassword;
                default:
                    return WordPagesResult::Failed;
            }
        }
        auto layout = std::make_shared<UltraCanvasRichTextEdit>("MV_WordPages", 0, 0, 1, 1);
        layout->SetShowFontNotice(false);
        layout->SetDocument(document);
        std::vector<uint8_t> bytes;
        if (!layout->ExportToPdf(bytes, error)) return WordPagesResult::Failed;
        auto pages = PDFEngineFactory::Create();
        if (!pages || !pages->OpenFromBytes(bytes)) {
            error = Tr("its pages could not be shown");
            return WordPagesResult::Failed;
        }
        out = std::move(pages);
        pdf = std::move(bytes);   // what Print sends
        return WordPagesResult::Opened;
    }
}
#endif

namespace {
    // What the details panel calls a file the document view shows.
    std::string DocumentTypeName(const std::string& path) {
        if (!UltraCanvasMediaViewer::IsWordProcessingFile(path)) return Tr("PDF document");
        std::string ext = LowerExt(path);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return TrF("Word-processing document ({0})", ext);
    }
}

bool UltraCanvasMediaViewer::IsSpreadsheetFile(const std::string& path) {
    // Spreadsheets open in UltraCanvasSpreadsheet (ODS / XLSX / XLS / CSV / TSV)
    // - every format its LoadFromFile reads. The engine is always compiled into
    // the core library, so no backend guard is needed. (ODT is an OpenDocument
    // *text* document, not a spreadsheet — not handled.)
    std::string e = LowerExt(path);
    return e == "ods" || e == "xlsx" || e == "xls" || e == "csv" || e == "tsv";
}

bool UltraCanvasMediaViewer::GetModelViewPose(ModelViewPose& out) const {
    if (activeKind != MediaKind::Model || !modelView) return false;
    out = static_cast<const UltraCanvasSTLElement*>(modelView.get())->GetViewPose();
    return true;
}

bool UltraCanvasMediaViewer::SetModelViewPose(const ModelViewPose& pose) {
    if (activeKind != MediaKind::Model || !modelView) return false;
    static_cast<UltraCanvasSTLElement*>(modelView.get())->SetViewPose(pose);
    return true;
}

const Mesh3D* UltraCanvasMediaViewer::GetModelMesh() const {
    if (activeKind != MediaKind::Model || !modelView) return nullptr;
    return &static_cast<const UltraCanvasSTLElement*>(modelView.get())->GetMesh();
}

bool UltraCanvasMediaViewer::IsModelFile(const std::string& path) {
    // 3D models open in UltraCanvasSTLElement (OpenGL viewer, or a 2D info
    // placeholder when GL is disabled). The element is always built into the
    // core library, so no backend guard is needed.
    //
    // Which *formats* reach it is not core's to decide: .stl is core's own,
    // and everything else - OBJ, COLLADA, FBX, X3D/VRML, Alembic, MilkShape,
    // .blend, STEP - arrives when the application has registered the Models
    // plugin. Asking the seam rather than naming an extension is what stops
    // this test going stale every time a reader lands, which is exactly what
    // it did: it still said "stl" after nine other formats had readers.
    return CanPreviewModelExtension(path);
}

bool UltraCanvasMediaViewer::IsFontFile(const std::string& path) {
    // The same gate the filer's thumbnails use, so a file that previews as a
    // font in the display also opens as one in the detail pane.
    return IsFontFileExtension(path);
}

// The e-book container formats IsEBookFile claims, also offered by the Open
// dialog's "All supported media" filter.
static const std::vector<std::string>& EBookExtensions() {
    static const std::vector<std::string> exts = {
        "epub", "fb2", "mobi", "prc", "azw", "azw3"
    };
    return exts;
}

bool UltraCanvasMediaViewer::IsEBookFile(const std::string& path) {
    // e-books open in UltraCanvasEBookViewer through the engine registry
    // (EPUB / FB2 / MOBI and Kindle variants). Plain text stays in the text
    // view even though a TXT e-book engine exists, so only the dedicated
    // e-book container formats are claimed here.
    const auto& b = EBookExtensions();
    std::string e = LowerExt(path);
    return !e.empty() && std::find(b.begin(), b.end(), e) != b.end();
}

bool UltraCanvasMediaViewer::IsUCDFile(const std::string& path) {
    // UltraCanvas Document containers. Shown as the embedded preview thumbnail
    // plus header details until the UCD v2 engine lands (see LoadCurrent).
    return LowerExt(path) == "ucd";
}

bool UltraCanvasMediaViewer::IsVectorDocumentFile(const std::string& path) {
    // Three ways a vector document can be shown, in the order LoadCurrent
    // tries them: the image pipeline rasterizes it (SVG, and EPS on a libvips
    // build with a PostScript loader - those arrive here as images); a reader
    // registered through the vector preview seam turns it into a document
    // this draws itself (DXF, DWG and the rest of the Vector plugin's matrix,
    // once the application has called RegisterVectorFormatsPlugin); or the
    // file carries a preview bitmap of the drawing inside itself, which is
    // the display exactly as for a *.ucd container.
    //
    // Only the last of the three used to count, so a DXF or a DWG was not a
    // previewable file at all and the pane stayed empty for it - even in a
    // build whose Vector plugin had just read the same drawing for the
    // FileLoader.
    return CanPreviewVectorExtension(path) || IsVectorGraphicsPath(path) ||
           FormatCarriesEmbeddedPreview(path);
}

// Image / vector formats the image pipeline can rasterize. Kept in one place
// because both ClassifyFile() and IsSupportedMedia() need the same list.
static const std::vector<std::string>& ImageExtensions() {
    static const std::vector<std::string> exts = {
        "jpg", "jpeg", "jpe", "png", "gif", "bmp", "webp", "tif", "tiff",
        "svg", "svgz", "ico", "cur", "heic", "heif", "avif", "jxl", "jp2", "j2k",
        "ppm", "pgm", "pbm", "pnm", "pfm", "tga", "psd", "qoi", "hdr", "exr",
        "xpm", "xbm", "pcx", "sgi", "dds", "fits"
    };
    return exts;
}

bool UltraCanvasMediaViewer::IsImageFile(const std::string& path) {
    std::string e = LowerExt(path);
    if (e.empty()) return false;
    const auto& exts = ImageExtensions();
    return std::find(exts.begin(), exts.end(), e) != exts.end();
}

// Plain-text and markup extensions IsTextFile claims besides the syntax
// tokenizer's source languages.
static const std::vector<std::string>& PlainTextExtensions() {
    static const std::vector<std::string> exts = {
        "txt", "text", "log", "md", "markdown", "rst", "json", "xml",
        "yaml", "yml", "ini", "cfg", "conf", "toml", "html", "htm", "xhtml",
        "xht", "shtml", "eml", "emlx", "msg", "mht", "mhtml", "css",
        "tex", "srt", "vtt", "diff", "patch"
    };
    return exts;
}

bool UltraCanvasMediaViewer::IsTextFile(const std::string& path) {
    // Text / markup / source files open in a read-only UltraCanvasTextArea. A
    // curated set of plain-text & markup extensions, plus any source language
    // the syntax tokenizer recognises (so highlighting matches the editor).
    std::string e = LowerExt(path);
    if (e.empty()) return false;
    const auto& textExts = PlainTextExtensions();
    if (std::find(textExts.begin(), textExts.end(), e) != textExts.end()) return true;
    // Reuse the syntax tokenizer's language registry for source code (cpp, py,
    // js, java, …). Constructed once; mutation of its current-language state is
    // harmless here since we only need the match result.
    static SyntaxTokenizer tokenizer;
    return tokenizer.SetLanguageByExtension(e);
}

bool UltraCanvasMediaViewer::IsPresentationFile(const std::string& path) {
    const std::string e = LowerExt(path);
    return !e.empty() && (IsPptxExtension(e) || IsOdpExtension(e) || IsPptExtension(e));
}

bool UltraCanvasMediaViewer::IsHtmlFile(const std::string& path) {
    const std::string e = LowerExt(path);
    if (e == "html" || e == "htm" || e == "xhtml" || e == "xht" || e == "shtml") return true;
    if (e != "xml") return false;
    // An .xml is a page when its content is XHTML; data XML is shown as text.
    return LooksLikeXhtml(ReadFileHead(path, 4096));
}

// ----- A MESSAGE'S ATTACHMENTS -----

// A name an attachment can be written under: its own, without folders or
// characters a file system refuses ("attachment" when it has none).
static std::string AttachmentFileName(const std::string& name) {
    std::string safe;
    for (unsigned char c : name) {
        if (c < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' ||
            c == '<' || c == '>' || c == '|') safe.push_back('_');
        else safe.push_back(static_cast<char>(c));
    }
    while (!safe.empty() && (safe.back() == '.' || safe.back() == ' ')) safe.pop_back();
    while (!safe.empty() && (safe.front() == '.' || safe.front() == ' ')) safe.erase(0, 1);
    return safe.empty() ? std::string("attachment") : safe;
}

void UltraCanvasMediaViewer::OpenAttachment(size_t index) {
    if (!webArchive || index >= webArchive->attachments.size()) return;
    const MailPart part = webArchive->attachments[index];
    const std::string name = AttachmentFileName(part.filename);
    // A program or script would run if it were opened (FileAssociations).
    if (FileAssociations::RunsCodeWhenOpened(name)) {
        UltraCanvasAlert::Confirm(
            TrF("\"{0}\" is a program or a script, which would run if it were opened. "
                "The preview does not open it.\n\nWould you like to save it instead?", name),
            Tr("Open attachment"), [this, index](bool save) { if (save) SaveAttachment(index); }, GetWindow());
        return;
    }
    // Written to a folder of its own in the viewer's cache (a file of the
    // viewer's own, not one the user saves), under its own name, so the
    // program that opens it shows that name. Swept a day later.
    SweepOpenedAttachmentsOnce();
    const std::string cache = DiskCache::Directory(kOpenedAttachmentsCache);
    if (cache.empty()) {
        UltraCanvasAlert::Error(TrF("There is no folder to open \"{0}\" from: the cache folder cannot be made.", name),
                                Tr("Open attachment"), nullptr, GetWindow());
        return;
    }
    std::error_code ec;
    const fs::path folder = PathFromUtf8(cache) / PathFromUtf8(
        std::to_string(std::chrono::system_clock::now().time_since_epoch().count()));
    fs::create_directories(folder, ec);
    const fs::path file = folder / PathFromUtf8(name);
    {
        std::ofstream out(file, std::ios::binary);
        out.write(reinterpret_cast<const char*>(part.data.data()), static_cast<std::streamsize>(part.data.size()));
        if (!out) {
            UltraCanvasAlert::Error(TrF("\"{0}\" could not be written to {1}.", name, PathToUtf8(folder)),
                                    Tr("Open attachment"), nullptr, GetWindow());
            return;
        }
    }
    const std::string path = PathToUtf8(file);
    // What the viewer shows itself opens in a window of its own; anything
    // else in the application the system opens it with.
    if (IsSupportedMedia(path)) {
        if (!attachmentWindow) attachmentWindow = std::make_shared<UltraCanvasMediaViewerWindow>();
        MediaViewerWindowOptions options;
        options.title = name;
        options.browseFolder = false;
        if (attachmentWindow->Show(path, GetWindow(), options)) return;
    }
    if (FileAssociations::HasDefaultApplication(path)) {
        std::string error;
        if (!FileAssociations::OpenWithDefaultApplication({ path }, error)) {
            UltraCanvasAlert::Error(error.empty() ? TrF("The system could not open \"{0}\".", name) : error,
                                    Tr("Open attachment"), nullptr, GetWindow());
        }
        return;
    }
    UltraCanvasAlert::Confirm(TrF("No application opens \"{0}\".\n\nWould you like to save it instead?", name),
                              Tr("Open attachment"), [this, index](bool save) { if (save) SaveAttachment(index); },
                              GetWindow());
}

void UltraCanvasMediaViewer::SaveAttachment(size_t index) {
    if (!webArchive || index >= webArchive->attachments.size()) return;
    const MailPart part = webArchive->attachments[index];
    const std::string name = AttachmentFileName(part.filename);
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save attachment")).SetDefaultFileName(name).SetParentWindow(GetWindow());
    for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
        if (folder.kind == UserFolderKind::Downloads) { opts.SetInitialDirectory(folder.path); break; }
    }
    // Its own type first, then any name.
    const std::string ext = LowerExt(name);
    if (!ext.empty() && ext.find('/') == std::string::npos)
        opts.AddFilter(part.mediaType.empty() ? "*." + ext : part.mediaType, ext);
    opts.AddFilter(Tr("All files"), "*");
    opts.saveSettingsButton = false;   // written as it is, not by a format's writer
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, part, name](DialogResult result, const std::string& chosen) {
        if (result != DialogResult::OK || chosen.empty()) return;
        std::string error;
        if (!UltraCanvasFileLoader::SaveFile(chosen, part.data, error)) {
            UltraCanvasAlert::Error(error.empty() ? TrF("\"{0}\" could not be written to {1}.", name, chosen)
                                                  : TrF("\"{0}\" could not be written to {1}: {2}", name, chosen, error),
                                    Tr("Save attachment"), nullptr, GetWindow());
            return;
        }
        UltraCanvasFileLoader::NotifyRecentFile(chosen);
        if (infoLabel) infoLabel->SetText(TrF("Saved: {0}", BaseName(chosen)));
    });
}

bool UltraCanvasMediaViewer::IsMailMessageFile(const std::string& path) {
    const std::string e = LowerExt(path);
    // An Outlook message is a compound file; another program's .msg (a
    // message catalogue, say) is text and is shown as text.
    if (e == "msg") return UCCompoundFileReader::HasSignature(path);
#ifdef ULTRACANVAS_HAS_NET
    return e == "eml" || e == "emlx";
#else
    return false;   // no MIME reader in this build: an .eml is shown as its text
#endif
}

bool UltraCanvasMediaViewer::IsWebArchiveFile(const std::string& path) {
#ifdef ULTRACANVAS_HAS_NET
    const std::string e = LowerExt(path);
    return e == "mht" || e == "mhtml";
#else
    (void)path;
    return false;
#endif
}

bool UltraCanvasMediaViewer::IsVideoFile(const std::string& path) {
    // The codec registry is the single source of truth: it knows which
    // containers the platform video backend was built with, honours the
    // content probe for an extension shared with another kind of file (".ts"
    // is TypeScript far more often than a transport stream), and returns true
    // for a format that is recognised but has no decoder — so the viewer can
    // show a player and the reason it is empty rather than mistaking the file
    // for a picture. With no video backend compiled in nothing is registered,
    // and this is false for everything.
    return IsMediaFileOfKind(MediaCodecKind::Video, path);
}

bool UltraCanvasMediaViewer::IsAudioFile(const std::string& path) {
    return IsMediaFileOfKind(MediaCodecKind::Audio, path);
}

MediaKind UltraCanvasMediaViewer::ClassifyFile(const std::string& path) {
    if (IsUCDFile(path))         return MediaKind::UCDoc;
    // Before the vector check: a libvips with a PDF loader counts a PDF as a
    // drawing it can rasterize, which showed its first page as a flat
    // picture - no pages, no page inventory, no password - where the PDF view
    // (built in) shows the document.
    if (IsDocumentFile(path))    return MediaKind::Document;
    // A word-processing document: its pages, in the same view.
    if (IsWordProcessingFile(path)) return MediaKind::Document;
    // Before the text check: an EPS is PostScript source, and its own drawing
    // is the more useful answer to "what is in this file".
    if (IsVectorDocumentFile(path)) return MediaKind::Vector;
    // A deck is shown as its slides' outline in the text view - before the
    // text check, which would take a flat .fodp for XML source.
    if (IsPresentationFile(path)) return MediaKind::Text;
    if (IsSpreadsheetFile(path)) return MediaKind::Sheet;
    if (IsModelFile(path))       return MediaKind::Model;
    if (IsEBookFile(path))       return MediaKind::Book;
    // Before the text check: a Type 1 .pfa is ASCII the tokenizer would take
    // for source code, and its glyphs are the more useful answer.
    if (IsFontFile(path))        return MediaKind::Font;
    if (IsVideoFile(path))       return MediaKind::Video;
    if (IsAudioFile(path))       return MediaKind::Audio;
    // Images before text: SVG (and XPM / XBM) are markup the syntax tokenizer
    // recognises, so classifying by text first would preview their source code
    // instead of the picture they describe.
    if (IsImageFile(path))       return MediaKind::Image;
    if (IsTextFile(path))        return MediaKind::Text;
    return MediaKind::Image;
}

bool UltraCanvasMediaViewer::IsSupportedMedia(const std::string& path) {
    std::string e = LowerExt(path);
    if (e.empty()) return false;
    if (IsImageFile(path)) return true;
    // Documents / spreadsheets / 3D models / e-books / UCD containers / text /
    // video / audio (video & audio gated by their backend being present).
    return IsDocumentFile(path) || IsWordProcessingFile(path) || IsSpreadsheetFile(path) || IsModelFile(path) ||
           IsEBookFile(path) || IsUCDFile(path) || IsVectorDocumentFile(path) ||
           IsFontFile(path) || IsPresentationFile(path) ||
           IsVideoFile(path) || IsAudioFile(path) || IsTextFile(path);
}

std::vector<std::string> UltraCanvasMediaViewer::EnumerateFolder(const std::string& folder) {
    std::vector<std::string> out;
    std::error_code ec;
    if (!fs::is_directory(UltraCanvas::PathFromUtf8(folder), ec)) return out;
    for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(folder), ec), end; it != end && !ec; it.increment(ec)) {
        std::error_code fec;
        if (it->is_regular_file(fec)) {
            std::string p = PathToUtf8(it->path());
            if (IsSupportedMedia(p)) {
                out.push_back(p);
                continue;
            }
#ifdef ULTRACANVAS_IOS
            // iCloud keeps a file it has not put on the device as a hidden
            // stand-in, ".Name.ext.icloud": listed as the file it stands for,
            // which is downloaded when it is reached (DownloadCurrent). Only
            // here, where it can be: as a file display lists it.
            std::string name;
            uint64_t size = 0;
            if (FolderAccess::ReadCloudPlaceholder(p, name, size)) {
                const fs::path real = it->path().parent_path() / UltraCanvas::PathFromUtf8(name);
                const std::string realPath = PathToUtf8(real);
                std::error_code rec;
                if (!fs::exists(real, rec) && IsSupportedMedia(realPath)) out.push_back(realPath);
            }
#endif
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string UltraCanvasMediaViewer::GetCurrentPath() const {
    if (currentIndex < playlist.size()) return playlist[currentIndex];
    return "";
}

void UltraCanvasMediaViewer::OpenFolder(const std::string& folderPath,
                                        const std::string& selectFile) {
    KeepPasswordsOnlyFor(folderPath);
    ForgetFileList();
    playlist = EnumerateFolder(folderPath);
    currentIndex = 0;
    if (!selectFile.empty()) {
        std::string target = BaseName(selectFile);
        for (size_t i = 0; i < playlist.size(); ++i) {
            if (playlist[i] == selectFile || BaseName(playlist[i]) == target) {
                currentIndex = i;
                break;
            }
        }
    }
    currentFolder = folderPath;
    UpdateBreadcrumb();
    LoadCurrent(false);
    if (slideshowPlaying) { PauseSlideshow(); PlaySlideshow(); }
}

void UltraCanvasMediaViewer::SetFiles(const std::vector<std::string>& files, size_t startIndex) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& f : files) {
        if (fs::is_directory(f, ec)) {
            auto sub = EnumerateFolder(f);
            out.insert(out.end(), sub.begin(), sub.end());
        } else if (IsSupportedMedia(f)) {
            out.push_back(f);
        }
    }
    if (out.empty()) {
        // Nothing here to show: a loading ring for it would turn forever.
        EndLoading();
        if (playlist.empty()) ReportCurrentFile(std::string());
        return;
    }
    KeepPasswordsOnlyFor(PathToUtf8(UltraCanvas::PathFromUtf8(out.front()).parent_path()));
    ForgetFileList();
    playlist = std::move(out);
    currentIndex = std::min(startIndex, playlist.size() - 1);
    // Reflect the folder the (first) file lives in.
    {
        fs::path p(playlist.front());
        currentFolder = PathToUtf8(p.parent_path());
    }
    UpdateBreadcrumb();
    LoadCurrent(false);
    if (slideshowPlaying) { PauseSlideshow(); PlaySlideshow(); }
}

// ===== OPENING ONCE THE WINDOW SHOWS =====

void UltraCanvasMediaViewer::OpenFileWhenShown(const std::string& filePath) {
    BeginLoading(filePath, [this, filePath] { OpenFile(filePath); });
}

void UltraCanvasMediaViewer::OpenFolderWhenShown(const std::string& folderPath,
                                                 const std::string& selectFile) {
    BeginLoading(selectFile.empty() ? folderPath : selectFile,
                 [this, folderPath, selectFile] { OpenFolder(folderPath, selectFile); });
}

void UltraCanvasMediaViewer::SetFilesWhenShown(const std::vector<std::string>& files,
                                               size_t startIndex) {
    if (files.empty()) return;
    const std::string& shown = files[std::min(startIndex, files.size() - 1)];
    BeginLoading(shown, [this, files, startIndex] { SetFiles(files, startIndex); });
}

void UltraCanvasMediaViewer::ShowLoadingRing(bool on) {
    if (!loadingIndicator) return;
    auto* ring = static_cast<UltraCanvasBusyIndicator*>(loadingIndicator.get());
    if (on) {
        loadingIndicator->SetVisible(true);
        ring->Start();
    } else {
        ring->Stop();
        loadingIndicator->SetVisible(false);
    }
}

// ===== FILES ON REQUEST =====

void UltraCanvasMediaViewer::ForgetFileList() {
    CancelSwipe();
    neighbours.clear();
    fileRequest = nullptr;
    requestedFiles.clear();
    missingFiles.clear();
    downloadedFiles.clear();
    ++listGeneration;
}

void UltraCanvasMediaViewer::SetFilesOnRequest(size_t count, size_t startIndex, FileRequest request,
                                               const std::string& startPath) {
    if (count == 0 || !request) return;
    ForgetFileList();
    playlist.assign(count, std::string());
    currentIndex = std::min(startIndex, count - 1);
    playlist[currentIndex] = startPath;
    fileRequest = std::move(request);
    currentFolder.clear();   // the files are a list's, not a folder's
    UpdateBreadcrumb();
    LoadCurrent(false);
    if (slideshowPlaying) { PauseSlideshow(); PlaySlideshow(); }
}

void UltraCanvasMediaViewer::SetFilesOnRequestWhenShown(size_t count, size_t startIndex, FileRequest request,
                                                        const std::string& startPath) {
    if (count == 0 || !request) return;
    BeginLoading(startPath, [this, count, startIndex, request = std::move(request), startPath] {
        SetFilesOnRequest(count, startIndex, request, startPath);
    });
}

void UltraCanvasMediaViewer::RequestListFile(size_t index) {
    if (!fileRequest || index >= playlist.size() || !requestedFiles.insert(index).second) return;
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    // A copy: an answer that comes at once may lead to another list.
    const FileRequest ask = fileRequest;
    ask(index, [self, this, index, generation = listGeneration](const std::string& path) {
        if (self.expired() || generation != listGeneration) return;
        requestedFiles.erase(index);
        if (path.empty()) missingFiles.insert(index);
        else playlist[index] = path;
        if (index != currentIndex || !fetchingCurrent) {
            PrepareNeighbours();
        } else if (!path.empty()) {
            LoadCurrent(false);
        } else {
            EndLoading();
            if (surface) surface->SetEmptyText(Tr("This file cannot be opened. It may be gone."));
            UpdateInfoBar();
            PrepareNeighbours();
        }
    });
}

void UltraCanvasMediaViewer::FetchCurrent() {
    // Nothing of the previous file stays on show under the ring.
    ReleaseViewBackends();
    ShowView(MediaKind::Image);
    fetchingCurrent = true;
    missingFiles.erase(currentIndex);   // asked again: it may be back
    if (surface) surface->SetEmptyText("");
    ShowLoadingRing(true);
    UpdateToolAvailability();
    UpdateTransparencyPalette();
    UpdateInfoBar();
    if (IsDetailsVisible()) UpdateDetailedInfo();
    UpdateAbsenceWatch();
    InvalidateLayout();
    RequestRedraw();
    RequestListFile(currentIndex);
}

bool UltraCanvasMediaViewer::NeedsDownloading(const std::string& path) const {
    return !path.empty() && !downloadedFiles.count(path) && FolderAccess::NeedsDownload(path);
}

void UltraCanvasMediaViewer::DownloadCurrent() {
    const std::string path = playlist[currentIndex];
    // Nothing of the previous file stays on show under the ring - and the
    // name above it, the position and "loading" below it, are this one's.
    ReleaseViewBackends();
    ShowView(MediaKind::Image);
    ucdDetails.clear();
    shownDocumentPdf.clear();
    locked = MediaLock::NotLocked;
    unlocked = false;
    fetchingCurrent = true;
    downloadingPath = path;
    if (surface) surface->SetEmptyText("");
    ShowLoadingRing(true);
    UpdateToolAvailability();
    UpdateTransparencyPalette();
    UpdateInfoBar();
    if (IsDetailsVisible()) UpdateDetailedInfo();
    UpdateAbsenceWatch();
    ReportCurrentFile(path);
    InvalidateLayout();
    RequestRedraw();
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    FolderAccess::Download(path, [self, this, path, generation = listGeneration](
                                         bool ok, const std::string& why) {
        // On the UI thread, as every answer is.
        if (self.expired()) return;
        if (ok && onFileDownloaded) onFileDownloaded(path);
        // Another list took over, or the browsing moved on: the file is on
        // the device for when it is reached again.
        if (generation != listGeneration || downloadingPath != path) return;
        if (ok) {
            downloadedFiles.insert(path);
            LoadCurrent(false);
            return;
        }
        EndLoading();
        if (surface) surface->SetEmptyText(TrF("\"{0}\" could not be downloaded: {1}", BaseName(path), why));
        UpdateInfoBar();
        if (IsDetailsVisible()) UpdateDetailedInfo();
        RequestRedraw();
        PrepareNeighbours();
    });
}

// ===== THE SWIPE =====

namespace {
constexpr int    kSettleMs = 200;
constexpr double kSwipeShare = 0.3;        // of the width: let go beyond it, the file turns
constexpr double kSwipeFlickSpeed = 300.0; // points per second: a flick turns from anywhere
constexpr double kSwipeFlickMin = 12.0;    // ... that is more than a twitch
constexpr double kSwipeEndGive = 0.3;      // how far the first and the last file follow the finger
}

bool UltraCanvasMediaViewer::HasStep(int step) const {
    return step < 0 ? currentIndex >= static_cast<size_t>(-step)
                    : currentIndex + static_cast<size_t>(step) < playlist.size();
}

bool UltraCanvasMediaViewer::CanSwipe() const {
    if (playlist.size() < 2 || presenting || !loadingPath.empty()) return false;
    if (activeKind == MediaKind::Image) return surface && surface->IsAutoFit();
    return activeKind == MediaKind::Video || activeKind == MediaKind::Audio;
}

const UltraCanvasMediaViewer::Neighbour* UltraCanvasMediaViewer::FindNeighbour(size_t index) const {
    for (const Neighbour& n : neighbours)
        if (n.index == index && n.path == playlist[index]) return &n;
    return nullptr;
}

bool UltraCanvasMediaViewer::IsNeighbourReady(int step) const {
    if (step == 0 || !HasStep(step)) return false;
    const Neighbour* n = FindNeighbour(currentIndex + step);
    return n && n->pixmap;
}

void UltraCanvasMediaViewer::PrepareNeighbours() {
    if (!neighboursWanted || playlist.size() < 2 || fetchingCurrent || !surface) return;
    std::erase_if(neighbours, [this](const Neighbour& n) {
        return n.index + 1 != currentIndex && n.index != currentIndex + 1;
    });
    const Rect2Df area = surface->GetLocalBounds();
    const Size2Df bounds(area.width, area.height);
    for (const int step : {1, -1}) {
        if (!HasStep(step)) continue;
        const size_t index = currentIndex + step;
        if (playlist[index].empty()) {
            if (!missingFiles.count(index)) RequestListFile(index);   // its answer comes back here
            if (index >= playlist.size() || playlist[index].empty()) continue;
        }
        if (neighbourWorking || bounds.width <= 0 || bounds.height <= 0) continue;
        if (ClassifyFile(playlist[index]) != MediaKind::Image) continue;
        // Not on the device: downloaded when it is reached, not ahead of it.
        if (NeedsDownloading(playlist[index])) continue;
        const Neighbour* have = FindNeighbour(index);
        if (have && have->bounds.width == bounds.width && have->bounds.height == bounds.height) continue;

        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        Neighbour job;
        job.index = index;
        job.path = playlist[index];
        job.bounds = bounds;
        const bool enlarges = surface->GetFitEnlarges();
        const float scale = GetWindow() ? static_cast<UltraCanvasWindow*>(GetWindow())->GetDeviceScale() : 1.0f;
        std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
        auto decode = [self, this, app, job, enlarges, scale, generation = listGeneration]() mutable {
            // The image caches take any thread; the picture is drawn from
            // them once it is the one on show.
            try {
                auto image = UCImage::GetFresh(job.path);
                if (image && image->IsValid()) {
                    const Point2Di size = UltraCanvasMediaSurface::FittedPixels(
                            image->GetWidth(), image->GetHeight(), job.bounds, enlarges);
                    if (size.x > 0 && size.y > 0)
                        job.pixmap = image->GetPixmap(size.x, size.y, ImageFitMode::Fill, scale);
                    if (job.pixmap) job.image = image;
                }
            } catch (...) {
                job.image.reset();   // a picture that does not decode is shown as such when reached
                job.pixmap.reset();
            }
            app->PostToUIThread([self, this, generation, job = std::move(job)]() mutable {
                if (!self.expired()) NeighbourDone(generation, std::move(job));
            });
        };
        if (neighbourWorker.joinable()) neighbourWorker.join();   // it has posted its result
        neighbourWorking = true;
        try {
            neighbourWorker = std::thread(decode);
        } catch (const std::system_error&) {
            decode();   // no threads here (a single-threaded browser build)
        }
    }
}

void UltraCanvasMediaViewer::NeighbourDone(unsigned generation, Neighbour done) {
    neighbourWorking = false;
    if (generation == listGeneration && done.index < playlist.size()) {
        std::erase_if(neighbours, [&done](const Neighbour& n) { return n.index == done.index; });
        neighbours.push_back(std::move(done));
        // It may be the one the finger is pulling in.
        if (surface && surface->GetSlideOffset() != 0.0) ShowSwipe(surface->GetSlideOffset());
    }
    PrepareNeighbours();
}

void UltraCanvasMediaViewer::ShowSwipe(double offset) {
    if (!surface || activeKind != MediaKind::Image) return;
    const int step = offset < 0.0 ? 1 : -1;
    const Neighbour* n = offset != 0.0 && HasStep(step) ? FindNeighbour(currentIndex + step) : nullptr;
    surface->SetSlide(offset, n ? n->image : nullptr, n ? n->pixmap : nullptr);
}

bool UltraCanvasMediaViewer::CanScrollByTouch(int dx, int dy) const {
    if (std::abs(dx) > std::abs(dy) && CanSwipe()) return true;
    return UltraCanvasContainer::CanScrollByTouch(dx, dy);
}

bool UltraCanvasMediaViewer::ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const {
    // Along the bars and on the Details panel a finger turns no file.
    if (std::abs(dx) > std::abs(dy) && CanSwipe() && !IsOnDisplayArea(pressInWindow)) return true;
    return UltraCanvasContainer::ClaimsTouchDrag(pressInWindow, dx, dy);
}

bool UltraCanvasMediaViewer::ScrollByTouch(int dx, int dy) {
    // The next finger is faster than the last file's slide: that one is there.
    if (!swiping && settleTimer) FinishSettling();
    if (!swiping) {
        if (!CanSwipe()) return UltraCanvasContainer::ScrollByTouch(dx, dy);
        swiping = true;
        swipeDistance = 0.0;
    }
    swipeDistance += dx;
    const bool more = HasStep(swipeDistance < 0.0 ? 1 : -1);
    ShowSwipe(more ? swipeDistance : swipeDistance * kSwipeEndGive);
    return true;
}

bool UltraCanvasMediaViewer::EndScrollByTouch(float vx, float vy) {
    if (!swiping) return UltraCanvasContainer::EndScrollByTouch(vx, vy);
    swiping = false;
    const double width = surface && activeKind == MediaKind::Image ? surface->GetLocalBounds().width
                                                                   : GetLocalBounds().width;
    const int step = swipeDistance < 0.0 ? 1 : -1;
    // Along the swipe: a flick back takes it back, however far it went.
    const double speed = swipeDistance < 0.0 ? -vx : vx;
    const double went = std::abs(swipeDistance);
    const bool turns = speed > -kSwipeFlickSpeed &&
                       (went >= width * kSwipeShare || (speed >= kSwipeFlickSpeed && went >= kSwipeFlickMin));
    SettleSwipe(turns && HasStep(step) ? step : 0);
    return true;
}

void UltraCanvasMediaViewer::SettleSwipe(int step) {
    settleStep = step;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app || !surface || activeKind != MediaKind::Image) {
        FinishSettling();   // a video does not slide: it is there, or the next one is
        return;
    }
    settleFrom = surface->GetSlideOffset();
    settleTo = -step * (surface->GetLocalBounds().width + UltraCanvasMediaSurface::kSlideGap);
    settleStart = std::chrono::steady_clock::now();
    if (settleTimer) app->StopTimer(settleTimer);
    settleTimer = app->StartTimer(16, true, [this](TimerId) {
        const double t = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - settleStart).count() / kSettleMs;
        if (t >= 1.0) {
            FinishSettling();
            return;
        }
        const double left = (1.0 - t) * (1.0 - t) * (1.0 - t);
        ShowSwipe(settleTo + (settleFrom - settleTo) * left);
    });
}

void UltraCanvasMediaViewer::FinishSettling() {
    const int step = settleStep;
    CancelSwipe();
    if (step != 0 && HasStep(step)) GoTo(currentIndex + step, false);
}

void UltraCanvasMediaViewer::CancelSwipe() {
    if (settleTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(settleTimer);
        settleTimer = 0;
    }
    settleStep = 0;
    swiping = false;
    if (surface && surface->GetSlideOffset() != 0.0) surface->SetSlide(0.0);
}

void UltraCanvasMediaViewer::BeginLoading(const std::string& path, std::function<void()> open) {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) {
        // No application, so no event loop to come back from (a test, a
        // tool): open now. One that is not running yet - a window set up
        // before Run() - opens on its first turn.
        EndLoading();
        open();
        return;
    }
    // Nothing of the previous file stays on show under the ring.
    StopPlayback();
    ReleaseViewBackends();
    ForgetFileList();
    playlist.clear();
    currentIndex = 0;
    ShowView(MediaKind::Image);
    loadingPath = path;
    pendingOpen = std::move(open);
    pendingOpenScheduled = false;
    const unsigned generation = ++openGeneration;
    if (surface) surface->SetEmptyText("");
    ShowLoadingRing(true);
    UpdateToolAvailability();
    UpdateTransparencyPalette();
    UpdateInfoBar();
    if (IsDetailsVisible()) UpdateDetailedInfo();
    ReportCurrentFile(path);
    InvalidateLayout();
    RequestRedraw();
    // Render() opens it after the first frame; this is for a viewer that is
    // not drawn (hidden, or its window not up yet), which still gets its file.
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    app->StartTimer(400, false, [self, this, generation](TimerId) {
        if (self.expired()) return;
        RunPendingOpen(generation);
    });
}

void UltraCanvasMediaViewer::SchedulePendingOpen(unsigned delayMs) {
    if (!pendingOpen || pendingOpenScheduled) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    pendingOpenScheduled = true;
    const unsigned generation = openGeneration;
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    app->StartTimer(delayMs, false, [self, this, generation](TimerId) {
        if (self.expired()) return;
        RunPendingOpen(generation);
    });
}

void UltraCanvasMediaViewer::RunPendingOpen(unsigned generation) {
    // Replaced or already opened meanwhile.
    if (generation != openGeneration || !pendingOpen) return;
    auto open = std::move(pendingOpen);
    pendingOpen = nullptr;
    open();          // its LoadCurrent ends the loading state
    EndLoading();    // ... and so does a list with nothing in it to show
}

void UltraCanvasMediaViewer::EndLoading() {
    pendingOpen = nullptr;
    pendingOpenScheduled = false;
    if (!IsLoading()) return;
    loadingPath.clear();
    fetchingCurrent = false;
    downloadingPath.clear();
    if (surface) surface->SetEmptyText(Tr("No media"));
    ShowLoadingRing(false);
    UpdateInfoBar();
    RequestRedraw();
}

void UltraCanvasMediaViewer::ReportCurrentFile(const std::string& path) {
    if (path == lastReportedFile) return;
    lastReportedFile = path;
    if (onCurrentFileChanged) onCurrentFileChanged(path);
}

void UltraCanvasMediaViewer::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasContainer::Render(ctx, dirtyRect);
    // A frame of the loading state is on screen: now the file can be opened
    // (on the next turn of the event loop, not inside the paint).
    if (pendingOpen && !pendingOpenScheduled) SchedulePendingOpen(0);
}

void UltraCanvasMediaViewer::OpenFile(const std::string& filePath) {
    std::error_code ec;
    fs::path p(UltraCanvas::PathFromUtf8(filePath));
    std::string folder = PathToUtf8(p.parent_path());
    if (folder.empty()) folder = ".";
    OpenFolder(folder, filePath);
}

// Show nothing and let go of the file. Every backend that can keep an operating
// system handle on the shown file is released here: on Windows a document engine
// that still has the file open makes a move / rename of it fail, which is exactly
// what a preview pane hosting this viewer runs into.
void UltraCanvasMediaViewer::CloseFile() {
    StopPresenting();
    StopPlayback();
    ReleaseViewBackends();
    ForgetFileList();
    playlist.clear();
    currentIndex = 0;
    currentFolder.clear();
    UpdateBreadcrumb();
    LoadCurrent(false);   // empty playlist: clears the surface and the info bar
}

void UltraCanvasMediaViewer::ReleaseViewBackends() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    // MuPDF keeps the PDF open for as long as the document object lives.
    if (pdfView) static_cast<UltraCanvasPDFView*>(pdfView.get())->SetDocument(nullptr);
#endif
    if (bookView) static_cast<UltraCanvasEBookViewer*>(bookView.get())->CloseDocument();
    if (fontView) static_cast<UltraCanvasFontViewer*>(fontView.get())->CloseFont();
    if (textView) static_cast<UltraCanvasTextArea*>(textView.get())->SetText("");
    if (noteView) static_cast<UltraCanvasTextArea*>(noteView.get())->SetText("");
    if (webView) static_cast<UltraCanvasWebView*>(webView.get())->Clear();
    // The document can be a large drawing; a closed preview must not keep it.
    if (vectorView) static_cast<UltraCanvasVectorElement*>(vectorView.get())->ClearDocument();
    DropPluginView();
    if (surface) surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
    ucdDetails.clear();
    fileOpened = false;
    locked = MediaLock::NotLocked;
    unlocked = false;   // what a password opened is closed with the rest
    // A stopped clip is still an OPEN clip: the decoder keeps the file until
    // it is unloaded, and on Windows that handle is what makes the file
    // impossible to rename, replace or delete - the very operations a file
    // manager offers next to the preview it just closed.
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (videoPlayer) static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get())->Unload();
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (audioPlayer) static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get())->Unload();
#endif
    // Spreadsheets and 3D models are parsed into memory by their loaders, so
    // they hold nothing open once loaded.
}

// Every extension the viewer opens, for the Open dialog's type toggles.
// Several kinds are decided at run time (the codec registry, the model and
// vector readers a plugin registered, the tokenizer's languages), so the
// candidates are gathered from every list those checks use and each is kept
// only when IsSupportedMedia accepts it: the toggles then offer exactly what
// browsing a folder would show. Lowercase, undotted, sorted, unique.
static std::vector<std::string> SupportedOpenExtensions() {
    std::vector<std::string> candidates = ImageExtensions();
    auto add = [&candidates](const std::vector<std::string>& exts) {
        candidates.insert(candidates.end(), exts.begin(), exts.end());
    };
    add(PlainTextExtensions());
    add(EBookExtensions());
    add({ "pdf", "ods", "xlsx", "xls", "csv", "tsv", "ucd" });
    add({ "pptx", "pptm", "ppsx", "ppsm", "potx", "potm", "odp", "otp", "fodp" });
    add({ "ttf", "otf", "ttc", "otc", "pfa", "pfb", "woff", "woff2",
          "pcf", "bdf", "fon", "fnt" });
    add(PreviewableModelExtensions());
    add(PreviewableVectorExtensions());
    for (MediaCodecKind kind : { MediaCodecKind::Video, MediaCodecKind::Audio }) {
        for (const auto& codec : GetRegisteredMediaCodecs(kind)) {
            candidates.push_back(codec.extension);
            add(codec.aliases);
        }
    }
    for (MediaFormatCategory category : {
             MediaFormatCategory::Bitmap, MediaFormatCategory::Vector,
             MediaFormatCategory::Model3D, MediaFormatCategory::Document,
             MediaFormatCategory::Spreadsheet, MediaFormatCategory::Audio,
             MediaFormatCategory::Video, MediaFormatCategory::Font }) {
        add(UltraCanvasSupportedFormats::GetLoadExtensions(category));
    }
    static SyntaxTokenizer tokenizer;
    for (const auto& language : tokenizer.GetLanguageExtensions()) add(language.second);

    std::vector<std::string> out;
    for (std::string e : candidates) {
        if (!e.empty() && e.front() == '.') e.erase(0, 1);
        std::transform(e.begin(), e.end(), e.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        if (e.empty() || e == "*") continue;
        if (UltraCanvasMediaViewer::IsSupportedMedia("file." + e)) out.push_back(e);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void UltraCanvasMediaViewer::ShowOpenDialog() {
    // One toggle button per kind of file rather than a list of extensions:
    // each supported extension goes to the kind the viewer would show it as.
    enum Group { Images, Audio, Video, Documents, Text, GroupCount };
    const std::string groupNames[GroupCount] = {
        Tr("Images"), Tr("Audio"), Tr("Video"), Tr("Documents"), TrC("file type", "Text") };
    std::vector<std::string> groups[GroupCount];
    for (const std::string& e : SupportedOpenExtensions()) {
        switch (ClassifyFile("file." + e)) {
            case MediaKind::Image:
            case MediaKind::Vector:
            case MediaKind::Model:    groups[Images].push_back(e);    break;
            case MediaKind::Audio:    groups[Audio].push_back(e);     break;
            case MediaKind::Video:    groups[Video].push_back(e);     break;
            case MediaKind::Text:     groups[Text].push_back(e);      break;
            default:                  groups[Documents].push_back(e); break;
        }
    }

    FileDialogOptions opts;
    opts.SetTitle(Tr("Open media")).SetFilterToggles(true);
    // A kind this build cannot show at all (no video backend) gets no button.
    for (int g = 0; g < GroupCount; ++g) {
        if (!groups[g].empty()) opts.AddFilter(groupNames[g], groups[g]);
    }
    opts.AddFilter(Tr("All files"), std::vector<std::string>{ "*" })
        .SetParentWindow(GetWindow());
    UltraCanvasFileLoader::OpenMultipleFilesDialog(opts,
            [this](DialogResult r, const std::vector<std::string>& files) {
                if (r != DialogResult::OK || files.empty()) return;
                // One picked file browses its whole folder (arrow keys / slideshow
                // then have the siblings); a multi-selection is the playlist.
                if (files.size() == 1) OpenFile(files[0]);
                else                   SetFiles(files, 0);
            });
}

// A kept password as text, for the call that takes it.
static std::string BufferText(const UltraCryptSecureBuffer& buffer) {
    return buffer.IsEmpty() ? std::string()
                            : std::string(reinterpret_cast<const char*>(buffer.Data()), buffer.GetSize());
}

// ----- Save as -----
// What Save writes follows what is on show. A drawing stays a drawing: every
// vector type this build writes, and every bitmap type drawn sharp at the
// size the Settings give (SaveVectorDocument) - an SVG used to be offered as
// a PNG only, and not at all where the vector view showed it (a build whose
// image pipeline has no SVG loader, Windows among them). A recording is
// offered every audio type this build encodes. A picture - or a drawing
// turned or mirrored here - is written with the edits baked in. Everything
// else - a document, a page, text, a deck, a PDF, a sheet, an e-book, a 3D
// model, a .ucd, a font - is offered its own type and the ones like it that
// FileLoader converts it to (ConvertFile).

void UltraCanvasMediaViewer::ShowSaveDialog() {
    if (!tools.save) return;
    if (activeKind == MediaKind::Audio) { ShowAudioSaveDialog(); return; }
    if (activeKind == MediaKind::Video) { ShowVideoSaveDialog(); return; }
    const bool ownView = (activeKind != MediaKind::Image && activeKind != MediaKind::Vector) || pluginView;
    if (ownView || ClassifyFile(GetCurrentPath()) == MediaKind::UCDoc) { ShowConvertedSaveDialog(); return; }
    if (auto drawing = DrawingToSave()) { ShowDrawingSaveDialog(drawing); return; }
    ShowImageSaveDialog();
}

std::shared_ptr<VectorStorage::VectorDocument> UltraCanvasMediaViewer::DrawingToSave() const {
    if (auto* vv = ActiveVectorView()) return vv->GetDocument();
    // An SVG the image pipeline rasterized onto the surface: the drawing is
    // read from the file - unless it was turned or mirrored here, which only
    // the picture carries.
    const std::string path = GetCurrentPath();
    if (activeKind != MediaKind::Image || !surface || surface->HasGeometryEdits() || path.empty() ||
        ClassifyFile(path) != MediaKind::Vector || !UltraCanvasFileLoader::CanLoadVectorDocument(path))
        return nullptr;
    std::string error;
    return UltraCanvasFileLoader::LoadVectorDocument(path, error);
}

bool UltraCanvasMediaViewer::CanSaveAudioFile(const std::string& path) {
    return !path.empty() && CanDecodeMediaFile(MediaCodecKind::Audio, path) &&
           !UltraCanvasFileLoader::GetSupportedSaveExtensions(MediaFormatCategory::Audio).empty();
}

bool UltraCanvasMediaViewer::CanSaveVideoFile(const std::string& path) {
    return !path.empty() && CanDecodeMediaFile(MediaCodecKind::Video, path) &&
           !UltraCanvasFileLoader::GetVideoSaveExtensions().empty();
}

// The player taking a file does not make it a film. It refuses an empty or
// missing one itself, but a damaged file is handed to the backend, which opens
// it asynchronously and fails later. What the headers say settles it for the
// containers ReadVideoFileInfo reads; for any other the player's word stands.
static bool ShownVideoHasTracks(const std::string& path) {
    VideoFileInfo info;
    if (ReadVideoFileInfo(path, info)) return info.hasVideo || info.hasAudio;
    static const char* const readByHeaders[] = { "mp4", "m4v", "mov", "3gp", "3g2", "mkv", "webm", "avi" };
    const std::string ext = LowerExt(path);
    for (const char* known : readByHeaders)
        if (ext == known) return false;   // one of them, and not readable: damaged
    return true;
}

// The file Save wrote, or why it did not: a failed save says so in a message,
// not only in the info bar - the line at the bottom is easily missed, and
// then the save looks as if it did nothing at all.
static void ReportSave(UltraCanvasLabel* infoLabel, UltraCanvasWindowBase* window, const std::string& path,
                       bool ok, const std::string& error, const std::string& title) {
    if (ok) {
        if (infoLabel) infoLabel->SetText(TrF("Saved: {0}", BaseName(path)));
        return;
    }
    if (infoLabel) infoLabel->SetText(TrF("Save failed: {0}", error));
    UltraCanvasDialogManager::ShowError(TrF("Could not save \"{0}\".", BaseName(path)) + "\n" + error,
                                        title, nullptr, window);
}

// The same type as the file on show is the file itself, copied as it is:
// written again it could only lose what the writer does not carry over.
static bool CopyShownFile(const std::string& source, const std::string& target, std::string& error) {
    if (source == target) return true;
    FileBytesResult read = UltraCanvasFileLoader::LoadFile(source, false);
    if (!read.success) { error = read.error.empty() ? TrF("Cannot read {0}", BaseName(source)) : read.error; return false; }
    return UltraCanvasFileLoader::SaveFile(target, read.bytes, error);
}

void UltraCanvasMediaViewer::ShowDrawingSaveDialog(std::shared_ptr<VectorStorage::VectorDocument> drawing) {
    if (!drawing) return;
    const std::string source = GetCurrentPath();
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetDefaultFileName(BaseName(source))
        .SetParentWindow(GetWindow());
    // Vector types first, then every bitmap type with the drawing's size, so
    // a bitmap type's Settings offer any size - drawn again, sharp.
    UltraCanvasFileLoader::AddVectorDocumentSaveTypes(opts, *drawing);
    opts.SetPicturePixels(UltraCanvasFileLoader::DrawingPixels(drawing));
    UltraCanvasFileLoader::SaveFileDialog(opts,
            [this, drawing, source](DialogResult r, const std::string& chosen, const FileSaveImageSize& size) {
                if (r != DialogResult::OK || chosen.empty()) return;
                std::string err;
                const bool ok = LowerExt(chosen) == LowerExt(source)
                        ? CopyShownFile(source, chosen, err)
                        : UltraCanvasFileLoader::SaveVectorDocument(*drawing, chosen, size, err);
                ReportSave(infoLabel.get(), GetWindow(), chosen, ok, err, Tr("Save"));
                if (ok && infoLabel && !size.IsOriginal() && UltraCanvasFileLoader::CanSaveImage(chosen))
                    infoLabel->SetText(TrF("Saved: {0} at {1} x {2} px", BaseName(chosen), size.width, size.height));
            });
}

void UltraCanvasMediaViewer::ShowConvertedSaveDialog() {
    const std::string source = GetCurrentPath();
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetDefaultFileName(BaseName(source))
        .SetDefaultExtension(LowerExt(source))
        .SetParentWindow(GetWindow());
    // Settings only where the writer reads them: a layered image flattened
    // into a bitmap type.
    opts.saveSettingsButton = ClassifyFile(source) == MediaKind::UCDoc;
    UltraCanvasFileLoader::AddConversionSaveTypes(opts, source);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, source](DialogResult r, const std::string& chosen) {
        // (Browsed on meanwhile: the file asked about is the one saved.)
        if (r == DialogResult::OK && !chosen.empty()) SaveConverted(source, chosen);
    });
}

void UltraCanvasMediaViewer::SaveConverted(const std::string& source, const std::string& target) {
    // A sheet changed here is saved as it is now, not as its file is; and one
    // written as a single sheet (.csv, .pdf) is the sheet on show.
    if (activeKind == MediaKind::Sheet && sheetView && fileOpened && GetCurrentPath() == source &&
        (sheetEdited || LowerExt(target) != LowerExt(source))) {
        std::string err;
        const bool ok = UltraCanvasFileLoader::SaveSpreadsheet(
                *static_cast<UltraCanvasSpreadsheet*>(sheetView.get()), target, err);
        ReportSave(infoLabel.get(), GetWindow(), target, ok, err, Tr("Save"));
        return;
    }
    auto save = [this, source, target](const std::string& password) {
        if (infoLabel) infoLabel->SetText(Tr("Saving\xE2\x80\xA6") + " " + BaseName(target));
        std::string err;
        const bool ok = UltraCanvasFileLoader::ConvertFile(source, target, err, password);
        ReportSave(infoLabel.get(), GetWindow(), target, ok, err, Tr("Save"));
    };
    // The same type is the file copied, protection and all.
    if (!unlocked || GetCurrentPath() != source || LowerExt(target) == LowerExt(source)) {
        save(std::string());
        return;
    }
    const auto kept = passwordForFile.find(source);
    const std::string password = kept != passwordForFile.end() ? BufferText(*kept->second) : std::string();
    if (UltraCanvasFileLoader::CanSaveWithPassword(target)) {
        save(password);
        return;
    }
    // What a password protects would lie open in the copy: asked first.
    UltraCanvasDialogManager::ShowConfirmation(
            TrF("\"{0}\" is password-protected, and a .{1} file is saved without a password: anyone can "
                "open it. Save it anyway?", BaseName(source), LowerExt(target)),
            Tr("Save as"), [save, password](bool anyway) { if (anyway) save(password); }, GetWindow());
}

void UltraCanvasMediaViewer::ShowAudioSaveDialog() {
    const std::string source = GetCurrentPath();
    if (!CanSaveAudioFile(source)) return;
    // Its own name where this build writes its type, else the name as WAV,
    // which is always written.
    const std::string ext = LowerExt(source);
    const std::string stem = PathToUtf8(PathFromUtf8(BaseName(source)).stem());
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetDefaultFileName(CanEncodeMediaExtension(MediaCodecKind::Audio, ext) ? BaseName(source)
                                                                                 : stem + ".wav")
        .SetDefaultExtension("wav")
        .SetParentWindow(GetWindow());
    opts.saveSettingsButton = false;   // the audio encoders take no save settings
    UltraCanvasFileLoader::AddSaveTypes(opts, MediaFormatCategory::Audio);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, source](DialogResult r, const std::string& chosen) {
        if (r != DialogResult::OK || chosen.empty()) return;
        if (infoLabel) infoLabel->SetText(TrF("Saving {0}\xE2\x80\xA6", BaseName(chosen)));
        std::string err;
        const bool ok = source == chosen || UltraCanvasFileLoader::ConvertAudioFile(source, chosen, err);
        ReportSave(infoLabel.get(), GetWindow(), chosen, ok, err, Tr("Save"));
    });
}

// ----- a video saved in another type -----
// ConvertVideoFile encodes the whole film again - minutes for a long one - so
// it runs on a thread of its own: the progress window shows how far it has
// got and stops it on Cancel, and the poll timer reports the outcome on the
// UI thread. The same type is the file copied as it is.

struct UltraCanvasMediaViewer::VideoSaveJob {
    std::string source;
    std::string target;
    bool repair = false;   // RepairVideoFile, not ConvertVideoFile
    std::thread worker;
    std::atomic<double> progress{0.0};
    std::atomic<bool> cancelRequested{false};
    std::atomic<bool> finished{false};
    // Written by the worker before `finished`, read after it.
    bool ok = false;
    std::string error;
    std::shared_ptr<UltraCanvasProgressDialog> dialog;
    TimerId timer = InvalidTimerId;
};

void UltraCanvasMediaViewer::ShowVideoSaveDialog() {
    const std::string source = GetCurrentPath();
    if (videoSaveJob || !CanSaveVideoFile(source)) return;
    const std::vector<std::string> types = UltraCanvasFileLoader::GetVideoSaveExtensions();
    auto writes = [&types](const std::string& ext) {
        return std::find(types.begin(), types.end(), ext) != types.end();
    };
    // Its own name where its type is written, else the name as MP4 - or
    // whatever is written first, where MP4 is not.
    const std::string ext = LowerExt(source);
    const std::string fallback = writes("mp4") ? std::string("mp4") : types.front();
    const std::string stem = PathToUtf8(PathFromUtf8(BaseName(source)).stem());
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetDefaultFileName(writes(ext) ? BaseName(source) : stem + "." + fallback)
        .SetDefaultExtension(fallback)
        .SetParentWindow(GetWindow());
    opts.saveSettingsButton = false;   // the converter takes no save settings
    UltraCanvasFileLoader::AddVideoSaveTypes(opts);
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, source](DialogResult r, const std::string& chosen) {
        if (r != DialogResult::OK || chosen.empty()) return;
        if (chosen == source) {   // saved over itself: it is there as it is
            ReportSave(infoLabel.get(), GetWindow(), chosen, true, std::string(), Tr("Save"));
            return;
        }
        StartVideoSave(source, chosen);
    });
}

void UltraCanvasMediaViewer::StartVideoSave(const std::string& source, const std::string& target, bool repair) {
    if (videoSaveJob) return;   // one at a time
    auto job = std::make_shared<VideoSaveJob>();
    job->source = source;
    job->target = target;
    job->repair = repair;
    // Cancel asks the conversion to stop; the poll then reports it. Without
    // a window (dialogs off, headless) the save still runs, unannounced.
    std::weak_ptr<VideoSaveJob> weak = job;
    const std::string doing = repair ? Tr("Repairing\xE2\x80\xA6") : Tr("Saving\xE2\x80\xA6");
    job->dialog = UltraCanvasProgressDialog::Show(
            GetWindow(), repair ? Tr("Repair video") : Tr("Save as"), doing,
            [weak]() { if (auto j = weak.lock()) j->cancelRequested.store(true); });
    if (job->dialog) job->dialog->SetDetail(BaseName(target));
    if (infoLabel) infoLabel->SetText(doing + " " + BaseName(target));

    // The worker reaches the job by a plain pointer: the viewer keeps the job
    // and joins the thread before it lets go of it (FinishVideoSave,
    // StopVideoSave), so the thread never holds the last reference.
    VideoSaveJob* running = job.get();
    job->worker = std::thread([running]() {
        std::string error;
        bool ok = false;
        try {
            auto report = [running](double fraction) {
                running->progress.store(fraction);
                return !running->cancelRequested.load();
            };
            ok = running->repair
                    ? UltraCanvasFileLoader::RepairVideoFile(running->source, running->target, error, report)
                    : UltraCanvasFileLoader::ConvertVideoFile(running->source, running->target, error, report);
        } catch (const std::exception& e) {
            ok = false;   // a throwing converter must not take the program down
            error = e.what();
        } catch (...) {
            ok = false;
            error = Tr("the converter failed");
        }
        running->ok = ok;
        running->error = error;
        running->finished.store(true);
    });
    videoSaveJob = job;
    if (auto* app = UltraCanvasApplication::GetInstance())
        job->timer = app->StartTimer(100, true, [this](TimerId) { PollVideoSave(); });
}

void UltraCanvasMediaViewer::PollVideoSave() {
    if (!videoSaveJob) return;
    if (videoSaveJob->dialog) videoSaveJob->dialog->SetProgress(videoSaveJob->progress.load());
    if (videoSaveJob->finished.load()) FinishVideoSave();
}

void UltraCanvasMediaViewer::FinishVideoSave() {
    if (!videoSaveJob) return;
    std::shared_ptr<VideoSaveJob> job = std::move(videoSaveJob);
    if (job->timer != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(job->timer);
        job->timer = InvalidTimerId;
    }
    if (job->worker.joinable()) job->worker.join();
    if (job->dialog) { job->dialog->Close(); job->dialog.reset(); }
    // Stopped on request is no failure to report: the file is simply not
    // there, and the one it was to replace still is.
    if (job->cancelRequested.load() && !job->ok) {
        if (infoLabel) infoLabel->SetText(TrF("Not saved: {0}", BaseName(job->target)));
        return;
    }
    if (job->repair) {
        // A repair is worth a word either way: the copy is a new file the
        // person has to go and find, and a failure says what is wrong.
        if (job->ok) {
            if (infoLabel) infoLabel->SetText(TrF("Repaired: {0}", BaseName(job->target)));
            UltraCanvasDialogManager::ShowInformation(
                    TrF("The repaired copy is saved as \"{0}\". The original file is unchanged.",
                        BaseName(job->target)),
                    Tr("Repair video"), nullptr, GetWindow());
        } else {
            if (infoLabel) infoLabel->SetText(TrF("Not repaired: {0}", BaseName(job->source)));
            UltraCanvasDialogManager::ShowError(
                    TrF("\"{0}\" could not be repaired.", BaseName(job->source)) + "\n\n" + job->error,
                    Tr("Repair video"), nullptr, GetWindow());
        }
        return;
    }
    ReportSave(infoLabel.get(), GetWindow(), job->target, job->ok, job->error, Tr("Save"));
}

// ----- a damaged video repaired -----
// Offered only where the damage leaves something to work from: a movie header
// out of reach (put right in place, any build), or one that is there with a
// rewrapper registered (VideoFX's FFmpeg). A file with no movie header at all
// gets no button - the Details say why nothing repairs it.

bool UltraCanvasMediaViewer::CanRepairShownVideo() {
    if (activeKind != MediaKind::Video) return false;
    const std::string path = GetCurrentPath();
    if (path.empty()) return false;
    const VideoFileInfo& vi = ShownVideoInfo(path);
    if (vi.damage == VideoFileDamage::Intact || !vi.hasMovieHeader) return false;
    if (CanRepairVideoFileStructure(vi)) return true;   // no need to read the file again
    return UltraCanvasFileLoader::CanRepairVideoFile(path);
}

void UltraCanvasMediaViewer::RepairVideo() {
    const std::string source = GetCurrentPath();
    if (videoSaveJob || !CanRepairShownVideo()) return;
    // Beside the original, under a name of its own: the original is kept.
    const std::string ext = LowerExt(source);
    const fs::path sourcePath = PathFromUtf8(source);
    const std::string stem = PathToUtf8(sourcePath.stem());
    std::string upper = ext;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char c) { return (char)std::toupper(c); });
    FileDialogOptions opts;
    opts.SetTitle(Tr("Repair video"))
        .SetInitialDirectory(PathToUtf8(sourcePath.parent_path()))
        .SetDefaultFileName(stem + " " + Tr("(repaired)") + "." + ext)
        .SetDefaultExtension(ext)
        .SetParentWindow(GetWindow());
    opts.saveSettingsButton = false;   // a repair takes no save settings
    opts.AddFilter(TrF("{0} Video", upper), std::vector<std::string>{ext});
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, source](DialogResult r, const std::string& chosen) {
        if (r != DialogResult::OK || chosen.empty()) return;
        if (chosen == source) {
            UltraCanvasDialogManager::ShowError(
                    Tr("The repaired copy needs a name of its own - the original is kept as it is."),
                    Tr("Repair video"), nullptr, GetWindow());
            return;
        }
        StartVideoSave(source, chosen, true);
    });
}

void UltraCanvasMediaViewer::StopVideoSave() {
    if (!videoSaveJob) return;
    std::shared_ptr<VideoSaveJob> job = std::move(videoSaveJob);
    job->cancelRequested.store(true);
    if (job->timer != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(job->timer);
        job->timer = InvalidTimerId;
    }
    if (job->worker.joinable()) job->worker.join();
    if (job->dialog) { job->dialog->Close(); job->dialog.reset(); }
}

void UltraCanvasMediaViewer::ShowImageSaveDialog() {
    if (!tools.save || !surface || !surface->GetImage() || !surface->GetImage()->IsValid()) return;

    FileDialogOptions opts;
    opts.SetTitle(Tr("Save image as"))
        .SetDefaultFileName(SaveNameFor(GetCurrentPath()))
        .SetParentWindow(GetWindow());
    UltraCanvasFileLoader::AddImageSaveTypes(opts);
    // The picture's size - or the drawing's, which has none in pixels - so a
    // bitmap type's Settings offer to write it at another.
    const FileSavePicture picture = surface->GetSavePicture();
    if (picture.drawing) opts.SetDrawingSize(picture.width, picture.height);
    else                 opts.SetImageSize(picture.width, picture.height);
    // ... and the picture as it is saved, for the preview in those Settings.
    opts.SetPicturePixels([surface = std::weak_ptr(surface)](int width, int height, FileSavePixels& out) {
        const auto shown = surface.lock();
        std::string error;
        FileSaveImageSize size;
        size.width = width;
        size.height = height;
        return shown && shown->GetProcessedPixels(out.rgba, out.width, out.height, error, 0, size);
    });
    UltraCanvasFileLoader::SaveFileDialog(opts,
            [this](DialogResult r, const std::string& chosen, const FileSaveImageSize& size) {
                if (r != DialogResult::OK || chosen.empty() || !surface) return;
                // A failed save says so in a message, not only in the info
                // bar: the line at the bottom is easily missed, and then the
                // save looks as if it did nothing at all.
                auto save = [this, size](const std::string& path) {
                    std::string err;
                    if (surface && surface->SaveProcessed(path, size, err)) {
                        if (infoLabel) {
                            infoLabel->SetText(size.IsOriginal()
                                    ? TrF("Saved: {0}", BaseName(path))
                                    : TrF("Saved: {0} at {1} x {2} px", BaseName(path), size.width, size.height));
                        }
                        return;
                    }
                    if (infoLabel) infoLabel->SetText(TrF("Save failed: {0}", err));
                    UltraCanvasDialogManager::ShowError(
                            TrF("Could not save \"{0}\".", BaseName(path)) + "\n" + err,
                            Tr("Save image"), nullptr, GetWindow());
                };
                // The dialog asked before replacing `chosen`; a name given its
                // extension here is another file, so that one is asked about.
                const std::string path = WithSaveExtension(chosen);
                std::error_code ec;
                if (path != chosen && fs::exists(PathFromUtf8(path), ec)) {
                    UltraCanvasDialogManager::ShowConfirmation(
                            TrF("\"{0}\" already exists.\nDo you want to replace it?", BaseName(path)),
                            Tr("Replace File"),
                            [save, path](bool replace) { if (replace) save(path); },
                            GetWindow());
                    return;
                }
                save(path);
            });
}

// ===== PRINTING =====

// The whole of a file, or nothing.
static bool ReadWholeFile(const std::string& path, std::vector<uint8_t>& bytes) {
    std::FILE* file = OpenFileUtf8(path, "rb");
    if (!file) return false;
    bytes.clear();
    uint8_t buffer[64 * 1024];
    size_t got = 0;
    while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) bytes.insert(bytes.end(), buffer, buffer + got);
    const bool ok = !std::ferror(file);
    std::fclose(file);
    return ok && !bytes.empty();
}

// A photo's long side on paper: A3 at 300 dpi is 4961 pixels. A 50-megapixel
// picture handed over whole is 200 MB of pixels and a PDF to match, for
// detail no printer puts on the sheet.
static constexpr int kMaxPrintEdge = 6000;

void UltraCanvasMediaViewer::Print() {
    if (!tools.print) return;
    const std::string path = GetCurrentPath();
    const std::string name = BaseName(path);
    UltraCanvasWindowBase* parent = GetWindow();
    // A failure says so in a message, not only in the info bar, which is
    // easily missed; a cancelled dialog is the user's answer and says nothing.
    auto fail = [this, name, parent](const std::string& why) {
        if (infoLabel) infoLabel->SetText(TrF("Not printed: {0}", why));
        UltraCanvasDialogManager::ShowError(TrF("Not printed: {0}", name) + "\n" + why,
                                            Tr("Print"), nullptr, parent);
    };
    auto report = [this, name, fail](const IODeviceResult& printed) {
        if (printed.success) {
            if (infoLabel) infoLabel->SetText(TrF("Sent to the printer: {0}", name));
        } else if (printed.code != IODeviceResultCode::Cancelled) {
            fail(printed.message);
        }
    };

    std::string error;
#ifdef ULTRACANVAS_PLUGIN_PDF
    IPDFDocument* shown = (activeKind == MediaKind::Document && pdfView)
            ? static_cast<UltraCanvasPDFView*>(pdfView.get())->GetDocument() : nullptr;
    if (shown && IsPresentationFile(path)) {
        // A deck as its slides, drawn as the show draws them - into the PDF
        // and, for the printers that draw, onto their pages.
        auto* deck = dynamic_cast<UltraCanvasPresentationPages*>(shown);
        if (!deck) {
            fail(Tr("The file could not be read."));
            return;
        }
        auto pages = std::make_shared<PresentationPrintPages>(deck->GetPresentation());
        std::vector<uint8_t> pdf;
        if (!pages->ExportPdf(pdf, error)) {
            fail(error);
            return;
        }
        report(PrintDocumentWithDialog(name, pdf, "application/pdf", parent, pages));
        return;
    }
    if (shown && unlocked && !IsWordProcessingFile(path)) {
        // A PDF opened with its password: its bytes stay encrypted, so the
        // printer gets the pages it was unlocked to show, drawn into a PDF
        // of their own - which carries no password - and as pages to draw.
        std::vector<uint8_t> pdf;
        if (!MakeDrawnPagesPdf(*shown, pdf, error)) {
            fail(error);
            return;
        }
        IPrintPageSourcePtr pages = CreatePdfPrintPages(pdf, error);
        report(PrintDocumentWithDialog(name, pdf, "application/pdf", parent, pages));
        return;
    }
#endif
    if (activeKind == MediaKind::Document) {
        // A PDF as it is, a word-processing document as the PDF it is shown
        // as; and the same as pages to draw, for the printers that cannot
        // read one (without them those printers only refuse the job).
        std::vector<uint8_t> pdf = shownDocumentPdf;
        if (pdf.empty() && !ReadWholeFile(path, pdf)) {
            fail(Tr("The file could not be read."));
            return;
        }
        IPrintPageSourcePtr pages = CreatePdfPrintPages(pdf, error);
        report(PrintDocumentWithDialog(name, pdf, "application/pdf", parent, pages));
        return;
    }

    // A picture as it is shown, or a drawing as vectors, on the page that
    // fits it - which is made at the paper the dialog chose, so it asks first.
    PrintablePicture picture;
    if (auto drawing = DrawingToSave()) {
        picture.drawing = drawing;
    } else if (!surface || !surface->GetProcessedPixels(picture.rgba, picture.width, picture.height, error,
                                                        kMaxPrintEdge)) {
        fail(error);   // GetProcessedPixels says why
        return;
    }
    report(PrintPictureWithDialog(picture, name, parent));
}

void UltraCanvasMediaViewer::Next() {
    if (playlist.empty()) return;
    currentIndex = (currentIndex + 1) % playlist.size();
    LoadCurrent(true);
}

void UltraCanvasMediaViewer::Previous() {
    if (playlist.empty()) return;
    currentIndex = (currentIndex + playlist.size() - 1) % playlist.size();
    LoadCurrent(true);
}

void UltraCanvasMediaViewer::GoTo(size_t index, bool animated) {
    if (index >= playlist.size()) return;
    currentIndex = index;
    LoadCurrent(animated);
}

void UltraCanvasMediaViewer::DropPluginView() {
    if (!pluginView) return;
    // Detached before the reference goes, so the element is not destroyed
    // while it is still a child being laid out.
    auto element = pluginView;
    pluginView.reset();
    element->SetVisible(false);
    RemoveChild(element);
}

void UltraCanvasMediaViewer::ShowView(MediaKind kind) {
    activeKind = kind;
    if (surface)     surface->SetVisible(kind == MediaKind::Image);
    if (pdfView)     pdfView->SetVisible(kind == MediaKind::Document);
    if (sheetView)   sheetView->SetVisible(kind == MediaKind::Sheet);
    if (modelView)   modelView->SetVisible(kind == MediaKind::Model);
    if (textView)    textView->SetVisible(kind == MediaKind::Text);
    noteShown = false;   // ShowNote puts it up in the text view's place
    if (noteView)    noteView->SetVisible(false);
    // An HTML page is shown there too; whatever comes next, it is let go.
    if (webView && webShown) static_cast<UltraCanvasWebView*>(webView.get())->Clear();
    if (webArchive) webArchive->Clear();
    webShown = false;
    if (webView)     webView->SetVisible(false);
    if (bookView)    bookView->SetVisible(kind == MediaKind::Book);
    if (fontView)    fontView->SetVisible(kind == MediaKind::Font);
    if (vectorView)  vectorView->SetVisible(kind == MediaKind::Vector && !pluginView);
    if (pluginView)  pluginView->SetVisible(kind == MediaKind::Vector);
    if (videoPlayer) videoPlayer->SetVisible(kind == MediaKind::Video);
    if (audioPlayer) audioPlayer->SetVisible(kind == MediaKind::Audio);
    // A tap here is the player's or the document's, not the bars': they are
    // not left hidden over it. A slide show's tap pauses it whatever it shows.
    if (kind != MediaKind::Image && !slideshowPlaying) SetPhoneBarsHidden(false);
}

void UltraCanvasMediaViewer::SetInfoBarVisible(bool visible) {
    if (infoBarVisible == visible) return;
    infoBarVisible = visible;
    if (bottomBar) bottomBar->SetVisible(visible);
    RequestRedraw();
}

void UltraCanvasMediaViewer::SetTopBarsVisible(bool visible) {
    if (topBarsVisible == visible) return;
    topBarsVisible = visible;
    if (toolbar) toolbar->SetVisible(visible && !phoneLayout);
    if (phoneHeader) phoneHeader->SetVisible(visible && phoneLayout);
    // The adjustments panel opens through its toolbar toggle; it never stays
    // open while the bars are hidden, and comes back with them if the toggle
    // is still on.
    ApplyToolAvailability();
    UpdateBreadcrumb();
    RequestRedraw();
}

// ===== PHONE LAYOUT =====

void UltraCanvasMediaViewer::BuildPhoneHeader() {
    phoneHeader = std::make_shared<UltraCanvasContainer>("MV_PhoneHeader", 0, 0, 0, kPhoneBar);
    phoneHeader->SetBackgroundColor(kPhoneGround);
    phoneHeader->layout.SetFlexRow().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    phoneHeader->SetPadding(kPhoneInset, kPhoneInset, kPhoneInset, kPhoneInset);
    phoneHeader->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    backButton = std::make_shared<UltraCanvasButton>("MV_Back", 0, 0, kPhoneButton, kPhoneButton, "");
    backButton->SetIcon(ViewerIconPath("angle-left.svg"));
    MakePhoneButton(*backButton);
    backButton->SetTooltip(Tr("Back"));
    backButton->onClick = [this] { if (backAction) backAction(); };
    backButton->SetVisible(false);
    phoneHeader->AddChild(backButton);

    auto lines = std::make_shared<UltraCanvasContainer>("MV_Caption", 0, 0, 0, kPhoneButton);
    lines->SetBackgroundColor(Colors::Transparent);
    lines->layout.SetFlexColumn()
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch)
                 .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    lines->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    const auto line = [&lines](const char* id, float height, float size, const Color& color) {
        auto label = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, height, "");
        KeepDarkChrome(*label);
        label->SetFontSize(size);
        label->SetTextColor(color);
        label->SetAlignment(TextAlignment::Center);
        label->SetWrap(TextWrap::WrapNone);
        label->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        lines->AddChild(label);
        return label;
    };
    captionTitle = line("MV_CaptionTitle", 22, PhoneText(ThemeTextRole::Caption), Color(242, 242, 244, 255));
    captionTitle->SetFontWeight(FontWeight::Bold);
    captionDetail = line("MV_CaptionDetail", 20, PhoneText(ThemeTextRole::Small), Color(163, 163, 173, 255));
    phoneHeader->AddChild(lines);

    moreButton = std::make_shared<UltraCanvasButton>("MV_More", 0, 0, kPhoneButton, kPhoneButton, "");
    moreButton->SetIcon(ViewerIconPath("more.svg"));
    MakePhoneButton(*moreButton);
    moreButton->SetTooltip(Tr("More options"));
    moreButton->onClick = [this] { OpenMoreMenu(); };
    phoneHeader->AddChild(moreButton);

    phoneHeader->SetVisible(false);
    AddChild(phoneHeader);
}

void UltraCanvasMediaViewer::SetPhoneLayout(bool on) {
    if (phoneLayout == on) return;
    SetPhoneBarsHidden(false);
    phoneLayout = on;
    SetBackgroundColor(on ? kPhoneGround : kViewerGround);
    surface->SetCanvasColor(on ? kPhoneGround : kViewerGround);

    // The bar below is the same one, at a finger's size.
    bottomBar->SetBackgroundColor(on ? kPhoneGround : kInfoBarGround);
    bottomBar->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(on ? kPhoneBar : 26.0f));
    if (on) bottomBar->SetPadding(kPhoneInset, kPhoneInset, kPhoneInset, 16);
    else bottomBar->SetPadding(2, 10, 2, 10);
    infoLabel->SetFontSize(on ? PhoneText(ThemeTextRole::Small) : 11.0f);
    captionTitle->SetFontSize(PhoneText(ThemeTextRole::Caption));
    captionDetail->SetFontSize(PhoneText(ThemeTextRole::Small));
    for (UltraCanvasButton* button : { unlockButton.get(), repairButton.get() }) {
        button->SetElementSize(on ? Size2Df(104, kPhoneButton) : Size2Df(78, 20));
        button->SetFontSize(on ? PhoneText(ThemeTextRole::Caption) : 11.0f);
    }
    for (UltraCanvasButton* button : { detailsButton.get(), settingsButton.get() }) {
        if (on) {
            if (!desktopBarButton) desktopBarButton = std::make_shared<ButtonStyle>(button->GetStyle());
            MakePhoneButton(*button);
        } else {
            button->SetStyle(*desktopBarButton);
            button->SetElementSize(Size2Df(28, 20));
            button->SetAcceptsFocus(true);
        }
    }
    if (detailsText) static_cast<UltraCanvasTextArea*>(detailsText.get())->SetFontSize(on ? PhoneText(ThemeTextRole::Caption, false) : 11.0f);

    if (toolbar) toolbar->SetVisible(topBarsVisible && !on);
    phoneHeader->SetVisible(topBarsVisible && on);
    ApplyToolAvailability();
    UpdateBreadcrumb();
    UpdateTransparencyPalette();
    UpdateInfoBar();
    InvalidateLayout();
    RequestRedraw();
}

void UltraCanvasMediaViewer::SetBackAction(std::function<void()> action) {
    backAction = std::move(action);
    backButton->SetVisible(static_cast<bool>(backAction));
}

void UltraCanvasMediaViewer::SetCaptionProvider(CaptionProvider provider) {
    captionProvider = std::move(provider);
    UpdatePhoneHeader();
}

void UltraCanvasMediaViewer::UpdatePhoneHeader() {
    if (!phoneLayout || !captionTitle) return;
    Caption caption;
    if (playlist.empty()) {
        if (!captionProvider) caption.title = BaseName(loadingPath);
    } else if (captionProvider) {
        caption = captionProvider(currentIndex);
    } else {
        caption.title = BaseName(playlist[currentIndex]);
        if (playlist.size() > 1)
            caption.detail = std::to_string(currentIndex + 1) + " / " + std::to_string(playlist.size());
    }
    captionTitle->SetText(caption.title);
    captionDetail->SetText(caption.detail);
    captionDetail->SetVisible(!caption.detail.empty());
}

void UltraCanvasMediaViewer::SetPhoneBarsHidden(bool hidden) {
    if (!phoneLayout || phoneBarsHidden == hidden) return;
    phoneBarsHidden = hidden;
    // A tap in full screen brings the bars back, so it ends that.
    if (!hidden && fullScreen) SetFullScreen(false);
    SetTopBarsVisible(!hidden);
    SetInfoBarVisible(!hidden);
}

void UltraCanvasMediaViewer::AddPhoneMenuItems(UltraCanvasMenu& menu) {
    MenuStyle style = MenuStyle::Dark();
    style.itemHeight = static_cast<int>(kPhoneButton);
    style.paddingLeft = style.paddingRight = 16;
    style.minWidth = 220;
    style.font.fontSize = PhoneText(ThemeTextRole::Body);
    menu.SetStyle(style);

    // No key names: there are no keys.
    if (playlist.size() > 1) {
        menu.AddItem(MenuItemData::Action(Tr("Previous"), [this] { Previous(); }));
        menu.AddItem(MenuItemData::Action(Tr("Next"), [this] { Next(); }));
    }
    menu.AddItem(MenuItemData::Action(slideshowPlaying ? Tr("Pause the slideshow") : Tr("Start the slideshow"),
                                      [this] {
                                          ToggleSlideshow();
                                          // Nothing but the pictures; the tap that pauses it brings
                                          // the bars back.
                                          SetPhoneBarsHidden(slideshowPlaying);
                                      }));
    if (tools.save) {
        menu.AddItem(MenuItemData::Separator());
        menu.AddItem(MenuItemData::Action(Tr("Save as") + "\xE2\x80\xA6", [this] { ShowSaveDialog(); }));
    }
    if (tools.zoom) {
        menu.AddItem(MenuItemData::Separator());
        menu.AddItem(MenuItemData::Action(Tr("Zoom In"), [this] { ZoomIn(); }));
        menu.AddItem(MenuItemData::Action(Tr("Zoom Out"), [this] { ZoomOut(); }));
        // Fitted already, it would do nothing.
        if (!IsZoomedToFit()) menu.AddItem(MenuItemData::Action(Tr("Fit to screen"), [this] { ZoomToFit(); }));
    }
}

void UltraCanvasMediaViewer::OpenMoreMenu() {
    auto* win = GetWindow();
    if (!win) return;
    contextMenu = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_ContextMenu", 0, 0, 200, 0);
    contextMenu->SetMenuType(MenuType::PopupMenu);
    AddPhoneMenuItems(*contextMenu);
    PopupElementSettings settings;
    settings.popupOwner = weak_from_this();
    const Rect2Df b = moreButton->GetBoundsInWindow();
    contextMenu->OpenMenuAnchored(Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y), static_cast<int>(b.width),
                                          static_cast<int>(b.height)),
                                  *win, settings, 2, MenuAnchorAlign::Right);
}

void UltraCanvasMediaViewer::SetTransparentBackground(TransparentImageBackground mode) {
    if (surface) surface->SetTransparentBackground(mode);
    // Auto is worked out only while it is in force: chosen now, it is
    // worked out for the file already on show.
    RefreshAutoBackdrop();
    SyncBackdropSelection();
}

TransparentImageBackground UltraCanvasMediaViewer::GetTransparentBackground() const {
    return surface ? surface->GetTransparentBackground()
                   : TransparentImageBackground::SolidColor;
}

void UltraCanvasMediaViewer::SetTransparentColor(const Color& c) {
    if (surface) surface->SetTransparentColor(c);
    ApplyDrawingBackdrop();
    SyncBackdropSelection();
}

Color UltraCanvasMediaViewer::GetAutoBackdropColor() const {
    return surface ? surface->GetAutoBackdropColor() : Color(255, 255, 255, 255);
}

void UltraCanvasMediaViewer::SetTransparencyPaletteVisible(bool visible) {
    transparencyPaletteEnabled = visible;
    UpdateTransparencyPalette();
}

// ===== BACKDROP PALETTE =====
// The strip is only up while it means something: the shown file is an image
// (the PDF, sheet, text, … views paint their own background) and that image
// really has transparency — an alpha channel that is used, or a vector
// document. Everything else would be a row of colours changing nothing.

void UltraCanvasMediaViewer::SyncBackdropSelection() {
    if (!backdropBar || !surface) return;
    const TransparentImageBackground mode = surface->GetTransparentBackground();
    if (mode == TransparentImageBackground::Auto) {
        backdropBar->SelectAuto();
    } else if (mode == TransparentImageBackground::Checkered) {
        // The drawing view has no checkered swatch to mark (it shows the
        // Auto colour meanwhile).
        if (backdropBar->GetShowCheckeredEntry()) backdropBar->SelectCheckered();
        else backdropBar->ClearSelection();
    } else {
        // A colour the palette does not hold (one picked in a settings dialog)
        // simply leaves no swatch marked.
        backdropBar->SelectColor(surface->GetTransparentColor());
    }
}

void UltraCanvasMediaViewer::UpdateTransparencyPalette() {
    if (!backdropBar) return;
    // A drawing in the vector view has nothing behind it but the backdrop,
    // so it always takes one - but not the checkerboard, which that view
    // cannot draw.
    const UltraCanvasVectorElement* vv = ActiveVectorView();
    const bool drawing = vv && vv->GetDocument();
    bool show = transparencyPaletteEnabled && !phoneLayout && surface != nullptr &&
                (drawing || activeKind == MediaKind::Image);
    if (show && !drawing) {
        auto img = surface->GetImage();
        show = img && img->IsValid() && img->HasTransparency();
    }
    backdropBar->SetShowCheckeredEntry(!drawing);
    if (show != backdropBar->IsVisible()) {
        backdropBar->SetVisible(show);
        RequestRedraw();
    }
    if (show) SyncBackdropSelection();
}

Color UltraCanvasMediaViewer::GetTransparentColor() const {
    return surface ? surface->GetTransparentColor() : Color(255, 255, 255, 255);
}

void UltraCanvasMediaViewer::SetFitEnlarges(bool enlarges) {
    if (surface) surface->SetFitEnlarges(enlarges);
}

bool UltraCanvasMediaViewer::GetFitEnlarges() const {
    return surface ? surface->GetFitEnlarges() : true;
}

void UltraCanvasMediaViewer::UpdateBreadcrumb() {
    if (!breadcrumb) return;
    if (currentFolder.empty() || !topBarsVisible || phoneLayout) {
        breadcrumb->Clear();
        breadcrumb->SetVisible(false);
        return;
    }

    // Same path mechanism the Filer uses: a leading "Computer" node listing the
    // drives / volumes, the drive (or root) node, then one node per folder — the
    // path separator never becomes a node of its own. Clicking a node (or an
    // entry of its sub-folder dropdown) browses that folder here.
    // A right-click offers Open folder (in the file manager) and Copy path.
    // The file on show is selected in the folder it lies in.
    FolderBreadcrumbOptions options;
    options.folderMenu = [this](const std::string& folder) {
        const std::string file = GetCurrentPath();
        const bool here = !file.empty() && PathFromUtf8(file).parent_path().lexically_normal() ==
                                           (PathFromUtf8(folder) / "").lexically_normal().parent_path();
        return FolderPathMenu(folder, breadcrumb.get(), here ? file : std::string());
    };
    BuildFolderBreadcrumb(breadcrumb.get(), currentFolder,
                          [this](const std::string& folder) { OpenFolder(folder); }, options);
    breadcrumb->SetVisible(true);
}

void UltraCanvasMediaViewer::LoadCurrent(bool animated) {
    if (!surface) return;
    CancelSwipe();
    // The slide show is of the deck it started on.
    if (presenting) StopPresenting();
    // Whatever was on its way is here now - or was replaced by this.
    EndLoading();

    // Stop any media that was playing before we switch away from it.
    StopVideoClipTimer();
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (videoPlayer) static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get())->Stop();
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (audioPlayer) static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get())->Stop();
#endif
    fileOpened = false;   // until its view has read it

    if (playlist.empty()) {
        ShowView(MediaKind::Image);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        ucdDetails.clear();
        shownDocumentPdf.clear();
        locked = MediaLock::NotLocked;
        unlocked = false;
        UpdateTransparencyPalette();   // nothing shown - the strip goes away
        UpdateToolAvailability();      // and no tool has anything to act on
        UpdateInfoBar();
        if (IsDetailsVisible()) UpdateDetailedInfo();
        UpdateAbsenceWatch();          // kept passwords may still be held
        ReportCurrentFile(std::string());
        return;
    }
    if (currentIndex >= playlist.size()) currentIndex = playlist.size() - 1;
    if (playlist[currentIndex].empty()) {
        FetchCurrent();
        return;
    }
    // A file iCloud has not put on the device: downloaded first, and opened
    // when it is here (DownloadCurrent comes back here).
    if (NeedsDownloading(playlist[currentIndex])) {
        DownloadCurrent();
        return;
    }
    const std::string& path = playlist[currentIndex];

    MediaKind kind = ClassifyFile(path);
    (void)kind;
    bool handled = false;
    ucdDetails.clear();   // only set while a *.ucd container is showing
    shownDocumentPdf.clear();   // only set while a word-processing document is showing
    locked = MediaLock::NotLocked;
    unlocked = false;

#ifdef ULTRACANVAS_PLUGIN_PDF
    if (kind == MediaKind::Document && pdfView && !IsWordProcessingFile(path)) {
        // Render the document through the dedicated PDF element (MuPDF), not the
        // image/libvips path. Drop the now-hidden image so it frees memory.
        ShowView(MediaKind::Document);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        if (!pv->LoadFromPath(path)) {
            // A failed load leaves the last document in the view: not on show
            // under this file's name.
            pv->SetDocument(nullptr);
            if (pv->GetLastOpenError() == PDFOpenError::NeedsPassword) {
                locked = MediaLock::PDF;
                ShowLockedPDFNote(path);
            } else if (infoLabel) {
                infoLabel->SetText(TrF("Failed to open document: {0}", BaseName(path)));
            }
        }
        handled = true;
    }
#endif
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (!handled && IsWordProcessingFile(path) && pdfView) {
        // A .odt / .docx / .doc: its pages as print lays them out, page width
        // filling the view (a preview pane is narrow). A protected one waits
        // for Unlock; a damaged one says why.
        ShowView(MediaKind::Document);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        std::unique_ptr<IPDFDocument> pages;
        std::string error;
        switch (OpenWordDocumentPages(path, std::string(), pages, shownDocumentPdf, error)) {
            case WordPagesResult::Opened:
                pv->SetDocument(std::move(pages));
                pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitWidth);
                break;
            case WordPagesResult::NeedsPassword:
            case WordPagesResult::WrongPassword:
                pv->SetDocument(nullptr);
                locked = MediaLock::WordDocument;
                ShowLockedPDFNote(path);
                break;
            case WordPagesResult::Failed:
                pv->SetDocument(nullptr);
                if (infoLabel) infoLabel->SetText(TrF("Failed to open document: {0} ({1})", BaseName(path), error));
                break;
        }
        handled = true;
    }
    if (!handled && IsPresentationFile(path) && pdfView && !presentationOutline) {
        // A deck: its slides as pages, shown as a PDF's are - zoom, the
        // thumbnail strip, the page keys, search. A protected one waits for
        // Unlock; a damaged one says why rather than showing its bytes.
        ShowView(MediaKind::Document);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        auto pages = std::make_unique<UltraCanvasPresentationPages>();
        if (pages->Open(path)) {
            pv->SetDocument(std::move(pages));
            pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitPage);
        } else {
            pv->SetDocument(nullptr);
            if (pages->GetLastOpenError() == PDFOpenError::NeedsPassword) {
                locked = MediaLock::Presentation;
                ShowLockedPDFNote(path);
            } else if (infoLabel) {
                infoLabel->SetText(TrF("Failed to open presentation: {0} ({1})", BaseName(path),
                                       pages->GetLastErrorText()));
            }
        }
        handled = true;
    }
#endif
    if (!handled && kind == MediaKind::Sheet && sheetView) {
        // Spreadsheets (ODS / XLSX / XLS / CSV / TSV) open in the spreadsheet engine.
        ShowView(MediaKind::Sheet);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* sv = static_cast<UltraCanvasSpreadsheet*>(sheetView.get());
        fileOpened = sv->LoadFromFile(path);
        sheetEdited = false;
        if (!fileOpened && infoLabel)
            infoLabel->SetText(TrF("Failed to open spreadsheet: {0} ({1})", BaseName(path), sv->GetLastError()));
        handled = true;
    }
    if (!handled && kind == MediaKind::Model && modelView) {
        // 3D models load into the STL element (OpenGL viewer / 2D fallback).
        ShowView(MediaKind::Model);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* mv = static_cast<UltraCanvasSTLElement*>(modelView.get());
        fileOpened = mv->LoadFromFile(path);
        if (!fileOpened && infoLabel)
            infoLabel->SetText(TrF("Failed to open 3D model: {0}", BaseName(path)));
        handled = true;
    }
    if (!handled && kind == MediaKind::Text && webView && (IsHtmlFile(path) || IsMailMessageFile(path) ||
                                                        IsWebArchiveFile(path))) {
        // An HTML page - and XML that holds XHTML - is shown rendered, as a
        // browser shows it; its source is what the Texter is for. An e-mail
        // message is shown as the message, a saved web page (.mht) as the
        // page it saved (FetchLocalFile builds both).
        ShowView(MediaKind::Text);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        if (textView) textView->SetVisible(false);
        auto* wv = static_cast<UltraCanvasWebView*>(webView.get());
        wv->SetVisible(true);
        webShown = true;
        wv->Navigate(FileUrlFromPath(path));
        std::error_code ec;
        fileOpened = fs::is_regular_file(PathFromUtf8(path), ec);
        handled = true;
    }
    if (!handled && kind == MediaKind::Text && textView) {
        // Text / source / markdown open read-only in the text area.
        ShowView(MediaKind::Text);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* ta = static_cast<UltraCanvasTextArea*>(textView.get());
        std::string content;
        std::string ext = LowerExt(path);
        bool importedDocument = false;
        if (ext == "tex" || ext == "latex" || ext == "ltx") {
            // A LaTeX file is shown as the document it describes: the reader
            // maps the article subset onto the rich-document model, which the
            // Markdown mode renders with its formulas typeset. When the file
            // is not a document (a bare formula fragment, an unreadable file)
            // the source is shown instead.
            UCRichDocument document;
            std::string error;
            if (UCWordDocumentIO::LoadLaTeX(path, document, error)) {
                RichDocumentMarkdownOptions options;
                if (!document.media.empty()) {
                    options.imageDirectory = PathToUtf8(std::filesystem::temp_directory_path()
                        / ("UltraCanvas-media-" + std::to_string(
                               std::chrono::steady_clock::now().time_since_epoch().count())));
                }
                content = document.ToMarkdown(options);
                importedDocument = true;
            }
        }
        // A deck: the outline of its slides, rendered the same way. A
        // password-protected one waits for Unlock, as a protected PDF does;
        // a damaged one says why rather than showing its bytes.
        bool deckFailed = false;
        if (IsPresentationFile(path)) {
            std::string error;
            if (auto deck = UltraCanvasFileLoader::LoadTextDocument(path, error)) {
                content = deck->ToMarkdown();
                importedDocument = true;
            } else {
                deckFailed = true;
                ta->SetText("");
                std::string unused;
                if (CheckOfficePassword(path, std::string(), unused) == OfficeDecryptStatus::PasswordRequired) {
                    locked = MediaLock::Presentation;
                    ShowLockedPDFNote(path);
                } else if (infoLabel) {
                    infoLabel->SetText(TrF("Failed to open presentation: {0} ({1})", BaseName(path), error));
                }
            }
        }
        if (deckFailed) {
            // the reason is on the info line
        } else if (!importedDocument && !ReadTextFile(path, content)) {
            if (infoLabel) infoLabel->SetText(TrF("Failed to open text file: {0}", BaseName(path)));
        } else {
            // A .txt names no language, so the text is asked: a snippet of
            // Python saved as notes.txt is shown as Python, a Markdown
            // README.txt rendered. Prose stays plain.
            const std::string detected =
                    (ext == "txt" || ext == "text") ? DetectLanguageFromContent(content) : std::string();
            if (ext == "md" || ext == "markdown" || importedDocument || detected == "Markdown") {
                ta->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
                ta->SetHighlightSyntax(false);
            } else {
                ta->SetEditingMode(TextAreaEditingMode::PlainText);
                static SyntaxTokenizer tk;
                // A shared extension (.cls, .m) is settled by the text: a
                // LaTeX .cls is not coloured as VBA.
                const std::string sniffed = !detected.empty() ? detected
                                                              : SyntaxTokenizer::LanguageFromContent(ext, content);
                if (sniffed.empty() ? (!ext.empty() && tk.SetLanguageByExtension(ext))
                                    : tk.SetLanguage(sniffed)) {
                    ta->SetHighlightSyntax(true);
                    ta->SetProgrammingLanguage(tk.GetCurrentProgrammingLanguage());
                } else {
                    ta->SetHighlightSyntax(false);
                }
            }
            ta->SetDisplayOnly(true);   // viewer, not editor (also implies read-only)
            ta->SetText(content);
            fileOpened = true;
        }
        handled = true;
    }
    if (!handled && kind == MediaKind::Book && bookView) {
        // e-books open in the reading widget (chapter toolbar + TOC + content).
        ShowView(MediaKind::Book);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* bv = static_cast<UltraCanvasEBookViewer*>(bookView.get());
        fileOpened = bv->LoadDocument(path);
        if (!fileOpened && infoLabel)
            infoLabel->SetText(TrF("Failed to open e-book: {0} ({1})", BaseName(path), bv->GetLastError()));
        handled = true;
    }
    if (!handled && kind == MediaKind::Font && fontView) {
        // Font files open in the glyph browser. Nothing is installed or
        // registered to show one - the grid rasterizes from the file itself.
        ShowView(MediaKind::Font);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* fv = static_cast<UltraCanvasFontViewer*>(fontView.get());
        fileOpened = fv->LoadFont(path);
        if (!fileOpened && infoLabel)
            infoLabel->SetText(TrF("Failed to open font: {0}", BaseName(path)));
        handled = true;
    }
    if (!handled && kind == MediaKind::UCDoc) {
        // UltraCanvas Document container: a layered image's own picture,
        // its layers composited at full size; else the embedded preview
        // thumbnail - stored raw right after the fixed header exactly so
        // viewers can preview without parsing the body - or, without one, a
        // header summary in the text view. The details popup gets the
        // container information either way.
        UCDPreview ucd = ReadUCDPreview(path);
        ReadUCDPicture(path, ucd);
        if (ucd.lockedByPassword) locked = MediaLock::UCDImage;
        fileOpened = ucd.valid;
        std::shared_ptr<UCImage> thumb = ucd.picture;
        if (!thumb && !ucd.thumbnail.empty()) thumb = UCImage::LoadFromMemory(ucd.thumbnail);
        const bool thumbShown = !ucd.picture && thumb && thumb->IsValid();
        ucdDetails = BuildUCDDetailsText(path, ucd, thumbShown);
        if (thumb && thumb->IsValid()) {
            ShowView(MediaKind::Image);
            surface->ShowImage(thumb, transition, transitionDurationMs, animated,
                               SurfaceAdjustmentsFor(path));
        } else {
            surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
            ShowNote(ucdDetails);
        }
        handled = true;
    }
    if (!handled && kind == MediaKind::Vector) {
        // Best picture of the drawing this build can produce, in order:
        //   1. the image pipeline, where it rasterizes the format at the size
        //      asked for (svg/svgz, and eps/ps on a libvips build with a
        //      PostScript loader);
        //   2. the drawing itself, read through the vector preview seam and
        //      rendered here - DXF, DWG and everything else a registered
        //      Vector plugin reads;
        //   3. the preview bitmap the file carries inside itself (Xara,
        //      CorelDRAW, an EPS written with one), shown the way a *.ucd
        //      container is.
        // (2) is above (3) because it is the drawing rather than a picture of
        // it taken at whatever size the authoring program chose.
        const std::string ext = LowerExt(path);
        // (1) The image pipeline, where it rasterizes the format at the size
        // asked for. That is the best picture for svg/svgz and for eps/ps on
        // a build with a PostScript loader, and it comes back as an image.
        // GetFresh: a drawing saved over since it was last shown is read
        // again, not served from the path-keyed image cache as it was.
        std::shared_ptr<UCImage> img;
        if (UltraCanvasSupportedFormats::CanImagePipelineLoad(ext))
            img = UCImage::GetFresh(path);

        // (2) The drawing itself. A reader registered through the vector
        // preview seam turns the file into a VectorDocument, which the vector
        // view draws at whatever size the pane is and keeps sharp at any
        // zoom - so this is a view of its own, not a bitmap on the image
        // surface.
        std::shared_ptr<VectorStorage::VectorDocument> drawing;
        if ((!img || !img->IsValid()) && vectorView &&
            CanPreviewVectorExtension(path)) {
            drawing = LoadVectorPreviewDocument(path);
        }
        // The previous file's plugin element, if there was one, goes now -
        // whatever this file turns out to need, it is not that.
        DropPluginView();

        // (2b) A drawing no reader turns into a document, but a registered
        // graphics plugin draws: CorelDRAW through libcdr, and anything else
        // a plugin claims. The plugin's own element is the best view of it
        // there is, so it is hosted rather than rasterized - the same choice
        // the 3D and PDF views make.
        if (!img || !img->IsValid()) {
            if (!drawing && IsVectorGraphicsPath(path)) {
                if (auto element = LoadGraphicsFile(path)) {
                    element->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                    pluginView = element;
                    AddChild(pluginView);
                }
            }
        }
        if (pluginView) {
            fileOpened = true;
            ShowView(MediaKind::Vector);
            surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
            handled = true;
        } else if (drawing) {
            ShowView(MediaKind::Vector);
            surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
            auto* vv = static_cast<UltraCanvasVectorElement*>(vectorView.get());
            vv->SetDocument(drawing);
            vv->ResetView();
            handled = true;
        } else {
            ShowView(MediaKind::Image);
            // (3) The preview bitmap the file carries inside itself (Xara,
            // CorelDRAW, an EPS written with one), shown the way a *.ucd
            // container is - the only picture of a drawing this build has no
            // reader for.
            if (!img || !img->IsValid()) {
                std::vector<uint8_t> bytes = ExtractEmbeddedPreviewBytes(path);
                if (!bytes.empty()) img = UCImage::LoadFromMemory(bytes);
            }
            if (img && img->IsValid()) {
                surface->ShowImage(img, transition, transitionDurationMs, animated,
                                   SurfaceAdjustmentsFor(path));
            } else {
                // No reader for the drawing and no preview stored: say so
                // rather than leaving an empty pane the user has to interpret.
                surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
                if (infoLabel)
                    infoLabel->SetText(TrF("{0} - no preview stored in this vector document", BaseName(path)));
            }
            handled = true;
        }
    }
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (!handled && kind == MediaKind::Video && videoPlayer) {
        ShowView(MediaKind::Video);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* vp = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
        // Decide the mute *before* the source is opened, so the engine bakes it
        // into the session it builds. Muting only afterwards leaves a window in
        // which a backend that has not finished wiring its audio renderer drops
        // the request and plays the clip aloud (Media Foundation did exactly
        // that) — the whole point of the muted preview clip.
        if (auto p = vp->GetPlayer())
            p->SetMute(videoPreviewMode == VideoPreviewMode::PreviewClip);
        videoOpened = vp->LoadFromFile(path);
        if (!videoOpened) {
            if (infoLabel) infoLabel->SetText(TrF("Failed to open video: {0}", BaseName(path)));
        } else {
            ApplyVideoPreviewToCurrent();
        }
        handled = true;
    }
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (!handled && kind == MediaKind::Audio && audioPlayer) {
        ShowView(MediaKind::Audio);
        surface->ShowImage(nullptr, MediaTransition::NoTransition, 0, false);
        auto* ap = static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get());
        audioOpened = ap->LoadFromFile(path);
        if (!audioOpened) {
            // The player's reason names the codec and what would decode it,
            // which is the difference between a silent dead transport and an
            // answer the user can act on.
            const std::string& why = ap->GetLastError();
            if (infoLabel) {
                infoLabel->SetText(why.empty()
                                       ? TrF("Failed to open audio: {0}", BaseName(path))
                                       : BaseName(path) + " - " + why);
            }
        } else {
            ap->Play();
        }
        handled = true;
    }
#endif

    if (!handled) {
        // Image — or a kind whose backend is unavailable, shown best-effort.
        ShowView(MediaKind::Image);
        // GetFresh: the image cache is keyed by path, and a picture edited
        // and saved since it was last shown must open as it is now - a file
        // manager's preview pane shows the same file again after every save.
        auto img = UCImage::GetFresh(path);
        // The adjustments (curves included) carry over to the next bitmap;
        // a drawing shown here (an SVG) takes none of them.
        surface->ShowImage(img, transition, transitionDurationMs, animated,
                           SurfaceAdjustmentsFor(path));
    }
    // The toolbar offers what this file takes - and nothing it does not.
    UpdateToolAvailability();
    // An open Curves dialog shows the new picture's histogram (none at all
    // for a file the curves do not apply to).
    if (auto dlg = curvesDialog.lock()) FillCurveHistograms(*dlg);
    // The strip of backdrop colours belongs to the file just loaded: up for a
    // transparent image or a drawing, gone for everything else - and Auto
    // picks its colour for this file.
    RefreshAutoBackdrop();
    UpdateTransparencyPalette();
    UpdateInfoBar();
    // The Details text costs a metadata read of the file; it is built only
    // while the panel is open, and SetDetailsVisible() builds it on opening.
    if (IsDetailsVisible()) UpdateDetailedInfo();
    // A protected file whose password was given in this folder - its own,
    // or one that opened another file here - shows without asking again.
    if (IsLocked()) UnlockFromRememberedPasswords();
    UpdateAbsenceWatch();
    ReportCurrentFile(GetCurrentPath());
    PrepareNeighbours();
}

void UltraCanvasMediaViewer::ApplyAdjustments() {
    // A file the adjustments do not apply to keeps showing unaltered, even
    // while an open Curves dialog is still being dragged.
    if (surface) surface->SetAdjustments(tools.colour ? adjustments : MediaAdjustments());
}

// ===== TOOLS FOR THE SHOWN FILE =====

bool UltraCanvasMediaViewer::TakesColourAdjustments(const std::string& path) {
    if (ClassifyFile(path) != MediaKind::Image) return false;
    // SVG is markup the image pipeline rasterizes - a drawing, not pixels, so
    // a gamma curve or a sharpen would be edits of a throwaway rendering.
    const std::string ext = LowerExt(path);
    return ext != "svg" && ext != "svgz";
}

MediaAdjustments UltraCanvasMediaViewer::SurfaceAdjustmentsFor(const std::string& path) const {
    return TakesColourAdjustments(path) ? adjustments : MediaAdjustments();
}

// Whether the document view holds an open document.
static bool DocumentViewIsOpen(const std::shared_ptr<UltraCanvasUIElement>& view) {
#ifdef ULTRACANVAS_PLUGIN_PDF
    return view && static_cast<UltraCanvasPDFView*>(view.get())->GetDocument() != nullptr;
#else
    (void)view;
    return false;
#endif
}

void UltraCanvasMediaViewer::UpdateToolAvailability() {
    SyncPlayButton();   // whether Space is the slideshow's depends on the file
    MediaViewerTools t;
    const std::string path = GetCurrentPath();
    // A view of its own that has read the file: it saves as itself, or as a
    // similar type (ShowConvertedSaveDialog). Not while it waits for Unlock.
    t.save = fileOpened && !IsLocked() && !path.empty();
    switch (activeKind) {
        case MediaKind::Image: {
            // Only what actually shows: an empty surface, or a file whose
            // pixels did not decode, has nothing to act on.
            auto img = surface ? surface->GetImage() : nullptr;
            if (path.empty() || !img || !img->IsValid() || surface->HasDecodeFailure()) break;
            t.zoom = true;
            // A *.ucd stands in for a document - its thumbnail, or a layered
            // image's layers composited: it can be looked at more closely and
            // saved as the document it is, but it is not an image to turn.
            if (ClassifyFile(path) == MediaKind::UCDoc) break;
            t.transform = true;
            t.save = true;
            t.print = true;
            t.colour = TakesColourAdjustments(path);
            break;
        }
        case MediaKind::Document:   // PDF page zoom
            t.zoom = true;
            // A PDF prints as it is (one opened with its password as the
            // pages it shows), a word-processing document and a deck as the
            // pages they are shown as. Nothing while it waits for Unlock.
            if (IsWordProcessingFile(path)) t.print = !shownDocumentPdf.empty() && !IsLocked();
            else t.print = !IsLocked() && DocumentViewIsOpen(pdfView);
            t.save = t.print;
            break;
        case MediaKind::Book:       // reading text scale
            t.zoom = true;
            break;
        case MediaKind::Vector:
            // The vector view zooms, and saves the drawing it shows in any
            // vector or bitmap type; a graphics plugin's own element is
            // hosted as it is and brings whatever controls it has.
            t.zoom = !pluginView && vectorView != nullptr;
            t.print = t.zoom && static_cast<UltraCanvasVectorElement*>(vectorView.get())->GetDocument() != nullptr;
            t.save = t.save || t.print;
            break;
        case MediaKind::Audio:
            // The player brings its transport; Save as writes the recording
            // in another audio type - one the player opened, so one that
            // decodes.
            t.save = audioOpened && CanSaveAudioFile(path);
            break;
        case MediaKind::Video:
            // The player brings its transport; Save as writes the film in
            // another type - one the player opened and whose headers show a
            // track, and only where a converter is registered (VideoFX's):
            // without one, nothing.
            t.save = videoOpened && CanSaveVideoFile(path) && ShownVideoHasTracks(path);
            // A damaged MP4 / MOV that a repair can put right.
            t.repair = CanRepairShownVideo();
            break;
        default:
            // Text, spreadsheet, font, 3D model: their views carry their own
            // controls (or need none from this row).
            break;
    }
    t.unlock = IsLocked();
    tools = t;
    // (The surface already holds the right adjustments: every load that puts
    // a picture on it passes SurfaceAdjustmentsFor() along.)
    ApplyToolAvailability();
}

void UltraCanvasMediaViewer::ApplyToolAvailability() {
    if (toolbar) {
        auto show = [this](const char* id, bool on) {
            if (auto item = toolbar->GetWidget(id)) item->SetVisible(on);
        };
        for (const char* id : { "mv_zoomout", "mv_zoom", "mv_zoomin", "mv_fit" }) show(id, tools.zoom);
        for (const char* id : { "mv_rotl", "mv_rotr", "mv_mirh", "mv_mirv" })   show(id, tools.transform);
        show("mv_adjust", tools.colour);
        show("mv_curves", tools.colour);
        show("mv_unlock", tools.unlock);
        show("mv_repair", tools.repair);
        if (auto item = toolbar->GetWidget("mv_save")) item->SetDisabled(!tools.save);
        if (auto item = toolbar->GetWidget("mv_print")) item->SetDisabled(!tools.print);
        // A separator only between two groups that are both up: the file and
        // the navigation / slideshow group are always there, the view and edit
        // groups (Unlock and Repair among the latter) only for a file that
        // takes them.
        const bool edit = tools.colour || tools.unlock || tools.repair;
        show("mv_sep2", tools.zoom || tools.transform || edit);
        show("mv_sep3", tools.zoom && tools.transform);
        show("mv_sep4", (tools.zoom || tools.transform) && edit);
    }
    if (adjustPanel) adjustPanel->SetVisible(adjustPanelOpen && tools.colour && topBarsVisible && !phoneLayout);
    if (unlockButton) unlockButton->SetVisible(tools.unlock);
    if (repairButton) repairButton->SetVisible(tools.repair);
    RequestRedraw();
}

// ===== PASSWORD-PROTECTED FILES =====

void UltraCanvasMediaViewer::ShowLockedPDFNote(const std::string& path) {
    if (!noteView && infoLabel) infoLabel->SetText(TrF("{0} is password-protected", BaseName(path)));
    ShowNote(TrF("{0} is password-protected", BaseName(path)) + "\n\n" +
             Tr("Unlock, in the bar below (or Enter), asks for its password and opens it.") + "\n");
}

void UltraCanvasMediaViewer::ShowOutlineInTextView(const std::string& markdown) {
    if (!textView) return;
    auto* ta = static_cast<UltraCanvasTextArea*>(textView.get());
    ta->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    ta->SetHighlightSyntax(false);
    ta->SetDisplayOnly(true);
    ta->SetText(markdown);
}

void UltraCanvasMediaViewer::Unlock() {
    AskForPassword(std::string());
}

void UltraCanvasMediaViewer::AskForPassword(const std::string& note) {
    // One question at a time: a second click on Unlock while it is up asks nothing.
    if (!IsLocked() || askingForPassword) return;
    const std::string path = GetCurrentPath();
    const std::string prompt = (note.empty() ? std::string() : note + "\n") +
                               TrF("Password for {0}:", BaseName(path));
    std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
    askingForPassword = true;
    InputDialogConfig unlock;
    unlock.title = TrF("Unlock {0}", BaseName(path));
    unlock.inputLabel = prompt;
    unlock.inputType = InputType::Password;
    unlock.iconAboveInput = ViewerIconPath("unlock.svg");   // the Unlock button's lock, centred above the field
    UltraCanvasDialogManager::ShowInputDialog(unlock,
        [this, self, path](DialogResult r, const std::string& password) {
            if (self.expired()) return;
            askingForPassword = false;
            if (r != DialogResult::OK) return;
            // Typed in the dialog's window, which the activity watch does not see.
            lastActivity = std::chrono::steady_clock::now();
            // Browsed on while the question was up: the answer was for another file.
            if (GetCurrentPath() != path || !IsLocked()) return;
            std::string error;
            const MediaUnlockResult result = UnlockWithPassword(password, error);
            if (result == MediaUnlockResult::WrongPassword) {
                // Asked again on the next turn of the loop, once the dialog
                // that answered has closed.
                auto* app = UltraCanvasApplicationBase::GetCurrent();
                if (!app) return;
                app->PostToUIThread([this, self, path, error]() {
                    if (!self.expired() && GetCurrentPath() == path) AskForPassword(error);
                });
            } else if (result == MediaUnlockResult::Failed) {
                UltraCanvasDialogManager::ShowError(TrF("Could not open {0}", BaseName(path)) + "\n" + error,
                                                    Tr("Unlock"), nullptr, GetWindow());
            }
        }, GetWindow());
}

MediaUnlockResult UltraCanvasMediaViewer::UnlockWithPassword(const std::string& password,
                                                             std::string& error) {
    const std::string path = GetCurrentPath();
    if (!IsLocked() || path.empty()) {
        error = Tr("The file is not locked");
        return MediaUnlockResult::NotLocked;
    }
    if (password.empty()) {
        error = Tr("Type the password.");
        return MediaUnlockResult::WrongPassword;
    }

    if (locked == MediaLock::UCDImage) {
        UCDPreview ucd = ReadUCDPreview(path);
        ReadUCDPicture(path, ucd, password);
        if (ucd.wrongPassword) {
            error = Tr("That password is not right.");
            return MediaUnlockResult::WrongPassword;
        }
        if (!ucd.picture) {
            error = ucd.pictureProblem.empty() ? Tr("it holds no picture") : ucd.pictureProblem;
            return MediaUnlockResult::Failed;
        }
        locked = MediaLock::NotLocked;
        ucdDetails = BuildUCDDetailsText(path, ucd, false);
        ShowView(MediaKind::Image);
        surface->ShowImage(ucd.picture, MediaTransition::NoTransition, 0, false,
                           SurfaceAdjustmentsFor(path));
    }
#ifdef ULTRACANVAS_PLUGIN_PDF
    else if (locked == MediaLock::Presentation && pdfView && !presentationOutline) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        auto pages = std::make_unique<UltraCanvasPresentationPages>();
        if (!pages->Open(path, password)) {
            if (pages->GetLastOpenError() == PDFOpenError::WrongPassword ||
                pages->GetLastOpenError() == PDFOpenError::NeedsPassword) {
                error = Tr("That password is not right.");
                return MediaUnlockResult::WrongPassword;
            }
            error = pages->GetLastErrorText().empty() ? Tr("the presentation would not open") : pages->GetLastErrorText();
            return MediaUnlockResult::Failed;
        }
        locked = MediaLock::NotLocked;
        if (noteView) {
            static_cast<UltraCanvasTextArea*>(noteView.get())->SetText("");
            noteView->SetVisible(false);
        }
        noteShown = false;
        pv->SetDocument(std::move(pages));
        pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitPage);
        ShowView(MediaKind::Document);
    }
#endif
    else if (locked == MediaLock::Presentation && textView) {
        // The password checked first (one key derivation), so a wrong one is
        // told from a deck that would not open with the right one.
        std::string checkError;
        const OfficeDecryptStatus check = CheckOfficePassword(path, password, checkError);
        if (check == OfficeDecryptStatus::WrongPassword || check == OfficeDecryptStatus::PasswordRequired) {
            error = Tr("That password is not right.");
            return MediaUnlockResult::WrongPassword;
        }
        auto deck = UltraCanvasFileLoader::LoadTextDocument(path, error, password);
        if (!deck) return MediaUnlockResult::Failed;
        locked = MediaLock::NotLocked;
        if (noteView) {
            static_cast<UltraCanvasTextArea*>(noteView.get())->SetText("");
            noteView->SetVisible(false);
        }
        noteShown = false;
        ShowView(MediaKind::Text);
        textView->SetVisible(true);
        ShowOutlineInTextView(deck->ToMarkdown());
    }
#ifdef ULTRACANVAS_PLUGIN_PDF
    else if (locked == MediaLock::WordDocument && pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        std::unique_ptr<IPDFDocument> pages;
        switch (OpenWordDocumentPages(path, password, pages, shownDocumentPdf, error)) {
            case WordPagesResult::Opened: break;
            case WordPagesResult::NeedsPassword:
            case WordPagesResult::WrongPassword:
                error = Tr("That password is not right.");
                return MediaUnlockResult::WrongPassword;
            case WordPagesResult::Failed:
                if (error.empty()) error = Tr("the document would not open");
                return MediaUnlockResult::Failed;
        }
        locked = MediaLock::NotLocked;
        if (noteView) {
            static_cast<UltraCanvasTextArea*>(noteView.get())->SetText("");
            noteView->SetVisible(false);
        }
        noteShown = false;
        pv->SetDocument(std::move(pages));
        pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitWidth);
        ShowView(MediaKind::Document);
    }
    else if (locked == MediaLock::PDF && pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        if (!pv->LoadFromPath(path, password)) {
            if (pv->GetLastOpenError() == PDFOpenError::WrongPassword) {
                error = Tr("That password is not right.");
                return MediaUnlockResult::WrongPassword;
            }
            error = Tr("the document would not open");
            return MediaUnlockResult::Failed;
        }
        locked = MediaLock::NotLocked;
        if (noteView) static_cast<UltraCanvasTextArea*>(noteView.get())->SetText("");
        ShowView(MediaKind::Document);
    }
#endif
    else {
        error = Tr("this build cannot open it");
        return MediaUnlockResult::Failed;
    }

    unlocked = true;
    fileOpened = true;
    // A password given - typed, or passed in by the host - is the user's
    // doing; the kept ones tried as a file is shown are not, or an unattended
    // slideshow through protected files would never be idle.
    if (!tryingKeptPasswords) lastActivity = std::chrono::steady_clock::now();
    RememberPassword(path, password);
    UpdateAbsenceWatch();
    UpdateToolAvailability();
    UpdateInfoBar();
    if (IsDetailsVisible()) UpdateDetailedInfo();
    RequestRedraw();
    return MediaUnlockResult::Unlocked;
}

namespace {
    // The same folder however it was written: "a/b", "a/b/", "a/./b".
    bool SameFolder(const std::string& a, const std::string& b) {
        auto normal = [](const std::string& s) {
            fs::path p = UltraCanvas::PathFromUtf8(s).lexically_normal();
            if (!p.has_filename() && p.has_parent_path() && p != p.root_path()) p = p.parent_path();
            return p;
        };
        return normal(a) == normal(b);
    }
}

void UltraCanvasMediaViewer::DropKeptPasswords() {
    rememberedPasswords.clear();
    passwordForFile.clear();
    noRememberedPasswordFits.clear();
    passwordFolder.clear();
}

void UltraCanvasMediaViewer::ForgetPasswords() {
    DropKeptPasswords();
    // What a password opened goes back behind its Unlock: loaded again, with
    // nothing kept to open it.
    if (unlocked) LoadCurrent(false);
    UpdateAbsenceWatch();
}

void UltraCanvasMediaViewer::SetRememberPasswords(bool remember) {
    rememberPasswords = remember;
    if (!remember) DropKeptPasswords();
    UpdateAbsenceWatch();
}

void UltraCanvasMediaViewer::KeepPasswordsOnlyFor(const std::string& folder) {
    if (!passwordFolder.empty() && !SameFolder(folder, passwordFolder)) DropKeptPasswords();
}

void UltraCanvasMediaViewer::SetForgetPasswordsAfterIdle(std::chrono::seconds idle) {
    forgetAfterIdle = std::max(idle, std::chrono::seconds(0));
    // The timer's period follows the setting: started again at the new one.
    if (idleTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(idleTimer);
        idleTimer = 0;
    }
    UpdateAbsenceWatch();
}

bool UltraCanvasMediaViewer::ForgetPasswordsIfIdle() {
    if (forgetAfterIdle.count() == 0 || (!unlocked && rememberedPasswords.empty())) return false;
    if (std::chrono::steady_clock::now() - lastActivity < forgetAfterIdle) return false;
    ForgetPasswords();
    return true;
}

void UltraCanvasMediaViewer::SetSettingsAction(std::function<void()> action, const std::string& tooltip) {
    settingsAction = std::move(action);
    if (!settingsButton) return;
    settingsButton->SetTooltip(tooltip);
    settingsButton->SetVisible(static_cast<bool>(settingsAction));
    RequestRedraw();
}

void UltraCanvasMediaViewer::UpdateAbsenceWatch() {
    const bool holding = unlocked || !rememberedPasswords.empty();
    if (holding && !sessionLockListener) {
        // Called on the UI thread; the destructor removes it before `this` goes.
        sessionLockListener = AddSessionLockListener([this](bool sessionLocked) {
            if (sessionLocked) ForgetPasswords();
        });
    } else if (!holding && sessionLockListener) {
        RemoveSessionLockListener(sessionLockListener);
        sessionLockListener = 0;
    }

    auto* app = UltraCanvasApplication::GetInstance();
    const bool timed = holding && forgetAfterIdle.count() > 0;
    if (timed && !idleTimer && app) {
        // Looked at a few times per idle period - at most every 15 s - so a
        // password goes within a quarter of the period after it is due.
        const auto period = std::clamp<std::chrono::milliseconds>(
                std::chrono::duration_cast<std::chrono::milliseconds>(forgetAfterIdle) / 4,
                std::chrono::seconds(1), std::chrono::seconds(15));
        idleTimer = app->StartTimer(static_cast<unsigned int>(period.count()), true,
                                    [this](TimerId) { ForgetPasswordsIfIdle(); });
    } else if (!timed && idleTimer) {
        if (app) app->StopTimer(idleTimer);
        idleTimer = 0;
    }
}

void UltraCanvasMediaViewer::RememberPassword(const std::string& path, const std::string& password) {
    if (!rememberPasswords || password.empty()) return;
    const std::string folder = PathToUtf8(UltraCanvas::PathFromUtf8(path).parent_path());
    KeepPasswordsOnlyFor(folder);
    passwordFolder = folder;
    // One buffer per distinct password, the newest first.
    std::shared_ptr<UltraCryptSecureBuffer> kept;
    for (auto it = rememberedPasswords.begin(); it != rememberedPasswords.end(); ++it) {
        if ((*it)->GetSize() == password.size() &&
            std::memcmp((*it)->Data(), password.data(), password.size()) == 0) {
            kept = *it;
            rememberedPasswords.erase(it);
            break;
        }
    }
    if (!kept) {
        kept = std::make_shared<UltraCryptSecureBuffer>(password.data(), password.size());
        // A password not held before may open files none of the others did.
        noRememberedPasswordFits.clear();
    }
    rememberedPasswords.insert(rememberedPasswords.begin(), kept);
    if (rememberedPasswords.size() > kMaxRememberedPasswords) {
        const auto dropped = rememberedPasswords.back();
        rememberedPasswords.pop_back();
        for (auto it = passwordForFile.begin(); it != passwordForFile.end();) {
            it = it->second == dropped ? passwordForFile.erase(it) : std::next(it);
        }
    }
    passwordForFile[path] = kept;
    noRememberedPasswordFits.erase(path);
}

void UltraCanvasMediaViewer::UnlockFromRememberedPasswords() {
    const std::string path = GetCurrentPath();
    if (!IsLocked() || path.empty() || rememberedPasswords.empty()) return;
    if (!SameFolder(PathToUtf8(UltraCanvas::PathFromUtf8(path).parent_path()), passwordFolder)) return;
    // The one that opened this file before, else - once - every one kept.
    std::vector<std::shared_ptr<UltraCryptSecureBuffer>> order;
    if (auto it = passwordForFile.find(path); it != passwordForFile.end()) order.push_back(it->second);
    else if (noRememberedPasswordFits.count(path)) return;
    else order = rememberedPasswords;
    tryingKeptPasswords = true;
    MediaUnlockResult result = MediaUnlockResult::WrongPassword;
    for (const auto& candidate : order) {
        std::string error;
        result = UnlockWithPassword(BufferText(*candidate), error);
        // Opened - or right, but it would not open: Unlock says so.
        if (result != MediaUnlockResult::WrongPassword) break;
    }
    tryingKeptPasswords = false;
    if (result != MediaUnlockResult::WrongPassword) return;
    // None fits (the file may have been given another password since): not
    // tried again until another password is kept.
    passwordForFile.erase(path);
    noRememberedPasswordFits.insert(path);
}

void UltraCanvasMediaViewer::ResetAdjustments() {
    // Move the controls first (silently — one re-render, not one per slider),
    // then drop the values themselves, curves included.
    suppressAdjustCallbacks = true;
    for (auto& reset : adjustResetters) reset();
    suppressAdjustCallbacks = false;

    adjustments = MediaAdjustments();
    if (auto dlg = curvesDialog.lock()) dlg->SetCurves(adjustments.curves);
    ApplyAdjustments();
}

// ===== CURVES DIALOG =====

void UltraCanvasMediaViewer::FillCurveHistograms(UltraCanvasCurvesDialog& dialog) const {
    // The previous picture's histogram goes first: a file the curves do not
    // apply to (a drawing, a video, a PDF) gets none rather than a stale one.
    dialog.SetHistograms(ImageHistogram());
    if (!tools.colour) return;
#ifdef HAS_LIBVIPS
    if (!surface) return;
    auto img = surface->GetImage();
    if (!img || !img->IsValid()) return;
    try {
        vips::VImage v = img->GetVImage();
        PixelFX::PFXImage p(v);
        // Histograms describe the tones the curve maps, so they are taken in
        // sRGB, 8 bits a channel - the space and the levels the lookup tables
        // are applied in.
        p = PixelFX::Conversion::CastUchar(PixelFX::Colour::ToSrgb(p));
        HistogramPixelFormat format;
        if (p.Bands() >= 4) {
            p = PixelFX::Colour::ExtractBand(p, 0, 4);       // red, green, blue, alpha
            format = HistogramPixelFormat::RGBA8;
        } else if (p.Bands() == 3) {
            format = HistogramPixelFormat::RGB8;
        } else {
            return;
        }
        // Counted by UltraCanvasHistogramModel - the counting UltraPaint's
        // Curves dialog uses too - a strip of rows at a time, so a large
        // photograph is never copied out whole.
        const int width = p.Width(), height = p.Height(), bytesPerPixel = p.Bands();
        constexpr int kStripRows = 256;
        ImageHistogram histogram;
        for (int top = 0; top < height; top += kStripRows) {
            const int rows = std::min(kStripRows, height - top);
            const std::vector<uint8_t> strip =
                PixelFX::Conversion::ToMemory(PixelFX::Conversion::ExtractArea(p, 0, top, width, rows));
            histogram.Add(ComputeImageHistogram(strip.data(), width, rows, width * bytesPerPixel, format));
        }
        dialog.SetHistograms(histogram);
    } catch (...) {
        // A colourspace the histogram pass cannot handle simply leaves the
        // curve grid without its backdrop.
    }
#else
    (void)dialog;
#endif
}

void UltraCanvasMediaViewer::ShowCurvesDialog() {
    // Curves work on the bitmap pipeline; other views have no pixels to map,
    // and a drawing's pixels are only a rendering of it. The toolbar hides
    // the button then; this guards any other way in.
    if (!tools.colour) {
        if (infoLabel) infoLabel->SetText(Tr("Curves apply to bitmap images only"));
        return;
    }

    // A dialog that is still open comes back to the front with the current
    // curves; one that was closed a moment ago (it is dropped from the
    // application's window list on the next loop pass) is replaced.
    if (auto existing = curvesDialog.lock()) {
        if (existing->GetState() != WindowState::Closed &&
            existing->GetState() != WindowState::Closing) {
            existing->SetCurves(adjustments.curves);
            existing->Show();
            return;
        }
        curvesDialog.reset();
    }

    curvesBeforeDialog = adjustments.curves;
    auto dlg = std::make_shared<UltraCanvasCurvesDialog>(adjustments.curves);
    FillCurveHistograms(*dlg);

    // Live preview on the image itself — the surface is already showing it at
    // full size, so the dialog needs no thumbnail of its own.
    dlg->onCurvesChanged = [this](const ToneCurveSet& set) {
        adjustments.curves = set;
        ApplyAdjustments();
    };
    dlg->onAccept = [this](const ToneCurveSet& set) {
        adjustments.curves = set;
        ApplyAdjustments();
        UpdateInfoBar();
    };
    dlg->onCancel = [this]() {
        adjustments.curves = curvesBeforeDialog;
        ApplyAdjustments();
    };

    curvesDialog = dlg;
    dlg->Create();      // hands ownership to the application window list
    // Over the viewer's own window, on its monitor - with no parent the
    // window system put it wherever it liked, often on another screen - and
    // kept above the viewer only (a full-screen viewer included).
    if (auto* parent = GetWindow()) {
        dlg->SetTransientParent(parent);
        dlg->CenterOnParent(parent);
    }
    dlg->Show();
}

// ===== PDF DISPLAY SETTINGS =====
// The viewer, not the PDF view, is the host's point of contact: it remembers
// the choice and re-applies it, so a host can set it once and every document
// opened later follows.

void UltraCanvasMediaViewer::ApplyPDFViewSettings() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (!pdfView) return;
    auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
    if (pdfThumbAbsolute) pv->SetThumbnailWidth(pdfThumbWidthPx);
    else                  pv->SetThumbnailWidthFraction(pdfThumbWidthFraction);
    pv->SetWheelAction(documentWheelZoom
            ? UltraCanvasPDFView::WheelAction::Zoom
            : UltraCanvasPDFView::WheelAction::Scroll);
#endif
}

void UltraCanvasMediaViewer::SetPDFThumbnailWidth(int pixels) {
    pdfThumbAbsolute = true;
    pdfThumbWidthPx  = std::max(16, pixels);
    ApplyPDFViewSettings();
}

void UltraCanvasMediaViewer::SetPDFThumbnailWidthFraction(float share) {
    pdfThumbAbsolute      = false;
    pdfThumbWidthFraction = std::clamp(share, 0.05f, 0.5f);
    ApplyPDFViewSettings();
}

void UltraCanvasMediaViewer::SetDocumentWheelZoom(bool zoom) {
    documentWheelZoom = zoom;
    ApplyPDFViewSettings();
}

// ===== ZOOM ACTIONS (routed to whichever view is live) =====

UltraCanvasVectorElement* UltraCanvasMediaViewer::ActiveVectorView() const {
    // The drawing view, while it is the one showing. A plugin-built element
    // in its place is not a vector element.
    if (activeKind != MediaKind::Vector || pluginView || !vectorView) return nullptr;
    return static_cast<UltraCanvasVectorElement*>(vectorView.get());
}

void UltraCanvasMediaViewer::ZoomIn() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (activeKind == MediaKind::Document && pdfView) {
        static_cast<UltraCanvasPDFView*>(pdfView.get())->ZoomIn();
        return;
    }
#endif
    if (activeKind == MediaKind::Book && bookView) {
        static_cast<UltraCanvasEBookViewer*>(bookView.get())->ZoomIn();
        return;
    }
    if (auto* vv = ActiveVectorView()) { vv->SetZoom(vv->GetZoom() * 1.25f); return; }
    if (activeKind == MediaKind::Image && surface) surface->ZoomBy(1.25);
}

void UltraCanvasMediaViewer::ZoomOut() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (activeKind == MediaKind::Document && pdfView) {
        static_cast<UltraCanvasPDFView*>(pdfView.get())->ZoomOut();
        return;
    }
#endif
    if (activeKind == MediaKind::Book && bookView) {
        static_cast<UltraCanvasEBookViewer*>(bookView.get())->ZoomOut();
        return;
    }
    if (auto* vv = ActiveVectorView()) { vv->SetZoom(vv->GetZoom() / 1.25f); return; }
    if (activeKind == MediaKind::Image && surface) surface->ZoomBy(1.0 / 1.25);
}

bool UltraCanvasMediaViewer::IsZoomedToFit() const {
    if (const auto* drawing = ActiveVectorView()) return drawing->IsAtFit();
    return activeKind == MediaKind::Image && surface && surface->IsAutoFit();
}

void UltraCanvasMediaViewer::ZoomToFit() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (activeKind == MediaKind::Document && pdfView) {
        static_cast<UltraCanvasPDFView*>(pdfView.get())->ZoomToFit();
        return;
    }
#endif
    if (activeKind == MediaKind::Book && bookView) {
        // Books reflow, so "fit" means a comfortable line measure across the pane.
        static_cast<UltraCanvasEBookViewer*>(bookView.get())->ZoomToWidth();
        return;
    }
    if (auto* vv = ActiveVectorView()) { vv->ZoomToFit(); return; }
    if (activeKind == MediaKind::Image && surface) surface->ResetView();
}

void UltraCanvasMediaViewer::ZoomPercentAction(double percent) {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (activeKind == MediaKind::Document && pdfView) {
        static_cast<UltraCanvasPDFView*>(pdfView.get())->SetZoom(static_cast<float>(percent / 100.0));
        return;
    }
#endif
    if (activeKind == MediaKind::Book && bookView) {
        static_cast<UltraCanvasEBookViewer*>(bookView.get())
                ->SetZoom(static_cast<float>(percent / 100.0));
        return;
    }
    if (auto* vv = ActiveVectorView()) { vv->SetZoom(static_cast<float>(percent / 100.0)); return; }
    if (activeKind == MediaKind::Image && surface) surface->SetZoomPercent(percent);
}

// ===== AUTOMATIC BACKDROP =====

namespace {
    // WCAG relative luminance of an sRGB colour, 0 (black) .. 1 (white).
    double RelativeLuminance(const Color& c) {
        static const auto linear = [] {
            std::array<double, 256> t{};
            for (int i = 0; i < 256; ++i) {
                const double v = i / 255.0;
                t[static_cast<size_t>(i)] = v <= 0.04045 ? v / 12.92
                                                         : std::pow((v + 0.055) / 1.055, 2.4);
            }
            return t;
        }();
        return 0.2126 * linear[c.r] + 0.7152 * linear[c.g] + 0.0722 * linear[c.b];
    }
}

Color UltraCanvasMediaViewer::ContrastingBackdropFor(const std::vector<Color>& pixels) {
    // In the order a tie goes: the brighter backdrop first.
    static const Color candidates[] = {
        Color(255, 255, 255, 255), Color(153, 153, 153, 255), Color(51, 51, 51, 255)
    };
    constexpr int kCount = 3;
    // A contrast of 4.5:1 reads clearly (the WCAG text threshold); more than
    // that buys nothing, so a backdrop is judged by how much of the artwork
    // reaches it - which is what makes artwork in black AND white land on mid
    // grey rather than on white with its white half lost. The mean log
    // contrast only breaks a tie (black line art reads on white and on mid
    // grey alike; white shows it best).
    constexpr double kEnough = 4.5;
    double backdropL[kCount];
    for (int i = 0; i < kCount; ++i) backdropL[i] = RelativeLuminance(candidates[i]);
    double reached[kCount] = {0.0, 0.0, 0.0};
    double logContrast[kCount] = {0.0, 0.0, 0.0};
    double weight = 0.0;
    for (const Color& p : pixels) {
        if (p.a == 0) continue;
        const double w = p.a / 255.0;
        const double l = RelativeLuminance(p);
        weight += w;
        for (int i = 0; i < kCount; ++i) {
            const double contrast = (std::max(l, backdropL[i]) + 0.05) /
                                    (std::min(l, backdropL[i]) + 0.05);
            reached[i] += w * std::min(contrast, kEnough) / kEnough;
            logContrast[i] += w * std::log(contrast);
        }
    }
    if (weight < 1.0) return candidates[0];
    int best = 0;
    for (int i = 1; i < kCount; ++i) {
        const double a = reached[i] / weight, b = reached[best] / weight;
        if (a > b + 1e-9 || (std::fabs(a - b) <= 1e-9 && logContrast[i] > logContrast[best]))
            best = i;
    }
    return candidates[best];
}

void UltraCanvasMediaViewer::RefreshAutoBackdrop() {
    if (!surface) return;
    if (surface->GetTransparentBackground() == TransparentImageBackground::Auto) {
        // A small copy of what is on show is enough to judge it by.
        constexpr int kSample = 64;
        std::vector<Color> pixels;
        if (const UltraCanvasVectorElement* vv = ActiveVectorView()) {
            if (auto doc = vv->GetDocument()) {
                const Size2Dd page = vv->GetDocumentSize();
                VectorRasterOptions opts;
                if (page.width > 0 && page.height > 0) {
                    const double s = kSample / std::max(page.width, page.height);
                    opts.width  = std::max(1, static_cast<int>(std::lround(page.width * s)));
                    opts.height = std::max(1, static_cast<int>(std::lround(page.height * s)));
                } else {
                    opts.width = opts.height = kSample;
                }
                std::string error;
                if (auto layer = RasterizeVectorDocument(*doc, opts, error)) {
                    pixels.reserve(static_cast<size_t>(layer->GetWidth()) * layer->GetHeight());
                    for (int y = 0; y < layer->GetHeight(); ++y)
                        for (int x = 0; x < layer->GetWidth(); ++x)
                            pixels.push_back(layer->GetPixel(x, y).ToColor());
                }
            }
        } else if (activeKind == MediaKind::Image) {
            // An opaque picture covers its backdrop: nothing to judge.
            auto img = surface->GetImage();
            if (img && img->IsValid() && !surface->HasDecodeFailure() && img->HasTransparency()) {
                if (auto pm = img->GetPixmap(kSample, kSample, ImageFitMode::Contain)) {
                    const int w = pm->GetRawWidth(), h = pm->GetRawHeight();
                    pixels.reserve(static_cast<size_t>(w) * h);
                    for (int y = 0; y < h; ++y) {
                        for (int x = 0; x < w; ++x) {
                            // Cairo's premultiplied ARGB32, straightened.
                            const uint32_t v = pm->GetPixel(x, y);
                            const int a = static_cast<int>(v >> 24);
                            if (a == 0) continue;
                            auto un = [a](uint32_t c) {
                                return static_cast<uint8_t>(std::min(255u, (c * 255u + a / 2) / a));
                            };
                            pixels.emplace_back(un((v >> 16) & 0xFF), un((v >> 8) & 0xFF),
                                                un(v & 0xFF), static_cast<uint8_t>(a));
                        }
                    }
                }
            }
        }
        surface->SetAutoBackdropColor(ContrastingBackdropFor(pixels));
    }
    ApplyDrawingBackdrop();
}

void UltraCanvasMediaViewer::ApplyDrawingBackdrop() {
    if (!vectorView || !surface) return;
    auto* vv = static_cast<UltraCanvasVectorElement*>(vectorView.get());
    // A solid colour picked in the strip is the user's; Auto, and the
    // checkerboard the vector view cannot draw, take the Auto colour.
    vv->SetBackgroundColor(
            surface->GetTransparentBackground() == TransparentImageBackground::SolidColor
                    ? surface->GetTransparentColor() : surface->GetAutoBackdropColor());
}

void UltraCanvasMediaViewer::UpdateZoomBox() {
    if (!toolbar) return;
    auto box = std::dynamic_pointer_cast<UltraCanvasDropdown>(toolbar->GetWidget("mv_zoom"));
    if (!box) return;
    double percent = -1.0;
    bool fit = false;
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (activeKind == MediaKind::Document && pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        if (pv->HasDocument()) percent = pv->GetZoomPercent();
    }
#endif
    if (activeKind == MediaKind::Book && bookView) {
        auto* bv = static_cast<UltraCanvasEBookViewer*>(bookView.get());
        if (bv->IsDocumentLoaded()) percent = bv->GetZoomPercent();
    }
    if (const UltraCanvasVectorElement* vv = ActiveVectorView()) {
        if (vv->GetDocument()) {
            percent = vv->GetZoom() * 100.0;
            fit = vv->IsAtFit();
        }
    }
    if (activeKind == MediaKind::Image && surface && tools.zoom) {
        percent = surface->GetZoomPercent();
        fit = surface->IsAutoFit();
    }
    // The box's items are "Fit" and whole percentages ("25%" ...).
    int index = -1;
    if (fit) {
        index = 0;
    } else if (percent > 0.0) {
        const long rounded = std::lround(percent);
        for (int i = 1; i < box->GetItemCount(); ++i)
            if (std::lround(std::atof(box->GetItem(i)->text.c_str())) == rounded) index = i;
    }
    box->SetSelectedIndex(index, false);
    char text[32] = "";
    if (index < 0 && percent > 0.0) snprintf(text, sizeof(text), "%.0f%%", percent);
    box->SetPlaceholderText(text);
}

const AudioFileInfo& UltraCanvasMediaViewer::ShownAudioInfo(const std::string& path) {
    // The headers are read once per file; a file rewritten in place (same
    // path, new size - a tag editor saving) is read again.
    std::error_code ec;
    const uintmax_t size = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (path != audioFileInfoPath || (!ec && size != audioFileInfoSize)) {
        audioFileInfoPath = path;
        audioFileInfoSize = ec ? 0 : size;
        audioFileInfoRead = ReadAudioFileInfo(path, audioFileInfo);
    }
    shownAudioInfo = audioFileInfo;
#ifdef ULTRACANVAS_ENABLE_AUDIO
    // A format the reader does not know: at least the length the player found.
    if (shownAudioInfo.duration <= 0 && audioPlayer && audioOpened) {
        auto* ap = static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get());
        if (auto p = ap->GetPlayer()) {
            const double d = p->GetDuration();
            if (d > 0) shownAudioInfo.duration = d;
        }
    }
#endif
    return shownAudioInfo;
}

const VideoFileInfo& UltraCanvasMediaViewer::ShownVideoInfo(const std::string& path) {
    // The headers are read once per file; a file rewritten in place (same
    // path, new size) is read again.
    std::error_code ec;
    const uintmax_t size = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (path != videoFileInfoPath || (!ec && size != videoFileInfoSize)) {
        videoFileInfoPath = path;
        videoFileInfoSize = ec ? 0 : size;
        if (!ReadVideoFileInfo(path, videoFileInfo)) videoFileInfo = VideoFileInfo{};
    }
    shownVideoInfo = videoFileInfo;
#ifdef ULTRACANVAS_ENABLE_VIDEO
    // A container the reader does not know (WMV, MPEG-TS, ...), or a fact its
    // header leaves out: what the playback backend found, once it has the file.
    if (videoPlayer) {
        auto* vp = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
        if (auto p = vp->GetPlayer()) {
            const VideoStreamInfo& si = p->GetStreamInfo();
            VideoFileInfo& vi = shownVideoInfo;
            if (vi.width <= 0 && si.width > 0 && si.height > 0) {
                vi.width = vi.displayWidth = si.width;
                vi.height = vi.displayHeight = si.height;
                vi.hasVideo = true;
            }
            if (vi.frameRate <= 0 && si.frameRate > 0) vi.frameRate = si.frameRate;
            if (vi.duration <= 0 && si.duration > 0) vi.duration = si.duration;
            if (vi.container.empty() && si.hasAudio) vi.hasAudio = true;
            if (vi.videoCodec.empty()) {
                switch (si.codec) {
                    case VideoCodec::H264:  vi.videoCodec = "H.264"; break;
                    case VideoCodec::H265:  vi.videoCodec = "H.265"; break;
                    case VideoCodec::VP8:   vi.videoCodec = "VP8"; break;
                    case VideoCodec::VP9:   vi.videoCodec = "VP9"; break;
                    case VideoCodec::AV1:   vi.videoCodec = "AV1"; break;
                    case VideoCodec::MJPEG: vi.videoCodec = "Motion JPEG"; break;
                    default: break;
                }
            }
            if (vi.overallBitRate <= 0 && vi.duration > 0 && !ec)
                vi.overallBitRate = int64_t(double(size) * 8.0 / vi.duration);
        }
    }
#endif
    return shownVideoInfo;
}

void UltraCanvasMediaViewer::SetInfoZoom(double percent) {
    if (!zoomLabel) return;
    std::string text;
    if (percent > 0.0) {
        char zbuf[32];
        snprintf(zbuf, sizeof(zbuf), "%.0f%%", percent);
        text = zbuf;
    }
    // A phone's line has no room for it.
    const bool show = !text.empty() && !phoneLayout;
    if (zoomLabel->GetText() == text && zoomLabel->IsVisible() == show) return;
    zoomLabel->SetText(text);
    zoomLabel->SetVisible(show);
    if (bottomBar) bottomBar->InvalidateLayout();
}

// The information bar and the Details pane speak the person's language; the
// helpers other code shares (DescribeAudioChannels, VideoFileDamageLabel) stay
// English, so the viewer has its own for the two.
// "Mono", "Stereo", "5.1", "4 channels".
static std::string BarChannels(int channels) {
    switch (channels) {
        case 0: return {};
        case 1: return TrC("sound channels", "Mono");     // not the demo's one-colour palette
        case 2: return TrC("sound channels", "Stereo");
        case 3: return "2.1";
        case 6: return "5.1";
        case 8: return "7.1";
        default: return TrN("{n} channel", "{n} channels", channels);
    }
}

// What is wrong with a clip, after "DAMAGED:".
static std::string BarDamage(VideoFileDamage damage) {
    switch (damage) {
        case VideoFileDamage::Intact:                 return {};
        case VideoFileDamage::NoMovieHeader:          return TrC("video damage", "no movie header");
        case VideoFileDamage::CutShort:               return TrC("video damage", "cut short");
        case VideoFileDamage::UnfinishedRecording:    return TrC("video damage", "unfinished recording");
        case VideoFileDamage::MovieHeaderUnreachable: return TrC("video damage", "index out of reach");
    }
    return {};
}

void UltraCanvasMediaViewer::UpdateInfoBar() {
    UpdateZoomBox();
    UpdatePhoneHeader();
    if (!infoLabel) return;
    // Whichever branch below shows something that zooms says how far; the
    // rest leave the zoom label down.
    double zoomPercent = 0.0;
    struct ZoomAtExit {
        UltraCanvasMediaViewer* viewer;
        double& percent;
        ~ZoomAtExit() { viewer->SetInfoZoom(percent); }
    } zoomAtExit{this, zoomPercent};
    if (playlist.empty()) {
        // "No media" is for a viewer that was asked for nothing; one with a
        // file on its way names it.
        infoLabel->SetText(loadingPath.empty()
                ? Tr("No media")
                : BaseName(loadingPath) + "   \xC2\xB7   " + Tr("loading"));
        return;
    }
    const std::string& path = playlist[currentIndex];
    if (path.empty()) {   // being fetched, or it could not be
        std::string text = std::to_string(currentIndex + 1) + " / " + std::to_string(playlist.size());
        if (fetchingCurrent) text += "   \xC2\xB7   " + Tr("loading");
        infoLabel->SetText(text);
        return;
    }
    if (path == downloadingPath) {   // not on the device yet: nothing to read about it
        infoLabel->SetText(std::to_string(currentIndex + 1) + " / " + std::to_string(playlist.size()) +
                           "   \xC2\xB7   " + BaseName(path) + "   \xC2\xB7   " + Tr("loading"));
        return;
    }

    if (!ucdDetails.empty()) {
        // A *.ucd container is showing (as its preview thumbnail or its header
        // summary) — label it as a UCD regardless of which view carries it.
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << TrC("file kind", "UC DOCUMENT");
        if (locked != MediaLock::NotLocked) os << "   \xC2\xB7   " << Tr("password-protected");
        else if (unlocked) os << "   \xC2\xB7   " << Tr("unlocked");
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }

    if ((activeKind == MediaKind::Text || activeKind == MediaKind::Document) && IsPresentationFile(path)) {
        // A deck - its slides or its outline: what it is, whether it is
        // protected (locked, or opened with its password), the slide shown
        // and its speaker notes.
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << TrC("file kind", "PRESENTATION");
        if (locked != MediaLock::NotLocked) os << "   \xC2\xB7   " << Tr("password-protected");
        else if (unlocked) os << "   \xC2\xB7   " << Tr("unlocked");
        std::string notes;
#ifdef ULTRACANVAS_PLUGIN_PDF
        if (activeKind == MediaKind::Document && pdfView && locked == MediaLock::NotLocked) {
            auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
            if (pv->HasDocument()) {
                os << "   \xC2\xB7   " << TrF("slide {0} / {1}", pv->GetCurrentPage(), pv->GetPageCount());
                if (auto* pages = dynamic_cast<UltraCanvasPresentationPages*>(pv->GetDocument()))
                    notes = pages->GetNotes(pv->GetCurrentPage());
            }
        }
#endif
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        if (!notes.empty()) {
            // The speaker notes, on one line.
            for (char& c : notes)
                if (c == '\n') c = ' ';
            os << "   \xC2\xB7   " << TrF("Notes: {0}", notes);
        }
        infoLabel->SetText(os.str());
        return;
    }

#ifdef ULTRACANVAS_PLUGIN_PDF
    if (locked == MediaLock::PDF) {
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   PDF   \xC2\xB7   " << Tr("password-protected");
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }
    if (activeKind == MediaKind::Document && pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << (IsWordProcessingFile(path) ? TrC("file kind", "DOCUMENT") : std::string("PDF"));
        // Opened with its password: protected, though it looks like any other.
        if (unlocked) os << "   \xC2\xB7   " << Tr("unlocked");
        if (pv->HasDocument()) {
            os << "   \xC2\xB7   " << TrF("page {0} / {1}", pv->GetCurrentPage(), pv->GetPageCount());
        }
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        if (pv->HasDocument()) zoomPercent = pv->GetZoomPercent();
        infoLabel->SetText(os.str());
        return;
    }
#endif

    if (activeKind == MediaKind::Font && fontView) {
        // A font says what it is and how much of it there is - the glyph count
        // is the number you compare two downloads by, the way a PDF's page
        // count is.
        auto* fv = static_cast<UltraCanvasFontViewer*>(fontView.get());
        const UltraCanvasFontFace& face = fv->GetFace();
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << TrC("file kind", "FONT");
        if (face.IsOpen()) {
            const FontFaceInfo& info = face.Info();
            if (!info.family.empty()) os << "   \xC2\xB7   " << info.family;
            os << "   \xC2\xB7   " << TrN("{n} glyph", "{n} glyphs", static_cast<long long>(face.Glyphs().size()));
            if (fv->GetFaceCount() > 1)
                os << "   \xC2\xB7   " << TrF("face {0} / {1}", fv->GetFaceIndex() + 1, fv->GetFaceCount());
        }
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }

    if (activeKind == MediaKind::Video) {
        // What a clip is at a glance: its picture size, frame rate, codec and
        // sound - the numbers two copies of a film are told apart by.
        const VideoFileInfo& vi = ShownVideoInfo(path);
        const char* sep = "   \xC2\xB7   ";
        std::ostringstream os;
        os << BaseName(path) << sep << TrC("file kind", "VIDEO");
        if (vi.width > 0 && vi.height > 0) {
            os << sep << vi.width << " x " << vi.height;
            if (vi.displayWidth > 0 && vi.displayHeight > 0 &&
                (vi.displayWidth != vi.width || vi.displayHeight != vi.height))
                os << " (" << vi.displayWidth << " x " << vi.displayHeight << ")";
        }
        if (vi.frameRate > 0) os << sep << TrF("{0} fps", FormatFrameRate(vi.frameRate));
        if (!vi.videoCodec.empty()) os << sep << vi.videoCodec;
        if (vi.hasAudio) {
            std::string audio = vi.audioCodec.empty() ? TrC("sound track", "audio") : vi.audioCodec;
            if (vi.sampleRate > 0) audio += " " + FormatSampleRate(vi.sampleRate);
            const std::string channels = BarChannels(vi.channels);
            if (!channels.empty()) audio += " " + channels;
            os << sep << audio;
        } else if (!vi.container.empty() && vi.hasMovieHeader) {
            os << sep << Tr("no audio");   // the header was read and has no sound track
        }
        // A damaged file says so first thing: without it a clip that will
        // not play looks merely silent.
        if (vi.damage != VideoFileDamage::Intact)
            os << sep << TrF("DAMAGED: {0}", BarDamage(vi.damage));
        if (vi.duration > 0) os << sep << FormatMediaDuration(vi.duration);
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << sep << BarSize(sz);
        if (vi.rotation) os << sep << vi.rotation << "\xC2\xB0";
        os << sep << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }

    if (activeKind == MediaKind::Audio) {
        // What is playing: who and what (from the tags), the codec, and the
        // length - "song.mp3 · AUDIO · Artist - Title · MP3 192 kb/s 44.1 kHz
        // Stereo · 3:45 · 7.5 MB · 2 / 5".
        const AudioFileInfo& ai = ShownAudioInfo(path);
        const char* sep = "   \xC2\xB7   ";
        std::ostringstream os;
        os << BaseName(path) << sep << TrC("file kind", "AUDIO");
        const std::string artist = ai.Tag("Artist"), title = ai.Tag("Title");
        if (!artist.empty() && !title.empty()) os << sep << artist << " - " << title;
        else if (!title.empty())               os << sep << title;
        std::string sound = ai.codec;
        if (sound == "MPEG-1 Layer III" || sound == "MPEG-2 Layer III" || sound == "MPEG-2.5 Layer III") sound = "MP3";
        if (ai.bitRate > 0 && ai.bitsPerSample == 0) sound += (sound.empty() ? "" : " ") + FormatBitRate(ai.bitRate);
        if (ai.bitsPerSample > 0) sound += (sound.empty() ? "" : " ") + TrF("{0}-bit", ai.bitsPerSample);
        if (ai.sampleRate > 0) sound += (sound.empty() ? "" : " ") + FormatSampleRate(ai.sampleRate);
        const std::string channels = BarChannels(ai.channels);
        if (!channels.empty()) sound += (sound.empty() ? "" : " ") + channels;
        if (!sound.empty()) os << sep << sound;
        if (ai.duration > 0) os << sep << FormatMediaDuration(ai.duration);
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << sep << BarSize(sz);
        os << sep << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }

    if (activeKind == MediaKind::Sheet || activeKind == MediaKind::Model ||
        activeKind == MediaKind::Text || activeKind == MediaKind::Book) {
        std::string kindLabel = activeKind == MediaKind::Audio ? TrC("file kind", "AUDIO")
                              : activeKind == MediaKind::Model ? TrC("file kind", "3D MODEL")
                              : activeKind == MediaKind::Book  ? TrC("file kind", "EBOOK")
                              : activeKind == MediaKind::Text  ? (!webShown ? TrC("file kind", "TEXT")
                                                                  : IsMailMessageFile(path) ? TrC("file kind", "EMAIL")
                                                                  : IsWebArchiveFile(path) ? TrC("file kind", "WEB ARCHIVE")
                                                                                           : std::string("HTML"))
                                                               : TrC("file kind", "SHEET");
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << kindLabel;
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }

    if (activeKind == MediaKind::Vector) {
        // A drawing shown by the vector view or by a plugin's own element
        // (CorelDRAW through libcdr): there is no bitmap on the image surface,
        // so the branch below would call it "No media".
        std::ostringstream os;
        os << BaseName(path) << "   \xC2\xB7   " << TrC("file kind", "DRAWING");
        std::string ext = LowerExt(path);
        if (!ext.empty()) {
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return (char)std::toupper(c); });
            os << " (" << ext << ")";
        }
        auto* vv = ActiveVectorView();
        if (vv && vv->GetDocument()) {
            const Size2Dd ds = vv->GetDocumentSize();
            if (ds.width > 0 && ds.height > 0)
                os << "   \xC2\xB7   " << static_cast<long>(std::lround(ds.width))
                   << " x " << static_cast<long>(std::lround(ds.height));
        }
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        if (vv && vv->GetDocument()) zoomPercent = vv->GetZoom() * 100.0;
        infoLabel->SetText(os.str());
        return;
    }

    if (surface && surface->HasDecodeFailure()) {
        // The header read (so the size is known) but the pixels did not.
        auto img = surface->GetImage();
        std::ostringstream os;
        os << BaseName(path)
           << "   \xC2\xB7   " << img->GetWidth() << " x " << img->GetHeight();
        std::error_code ec;
        auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
        if (!ec) os << "   \xC2\xB7   " << BarSize(sz);
        // The decoder's own words stay as they are.
        os << "   \xC2\xB7   " << TrF("cannot decode - {0}", DecodeFailureReason(img->errorMessage))
           << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();
        infoLabel->SetText(os.str());
        return;
    }
    if (!surface || !surface->GetImage() || !surface->GetImage()->IsValid()) {
        // A drawing this build has no reader for and that stores no preview
        // is a file that is there, not an absence of media.
        infoLabel->SetText(IsVectorDocumentFile(path)
                ? TrF("{0} - no preview stored in this vector document", BaseName(path))
                : Tr("No media"));
        return;
    }
    auto img = surface->GetImage();
    std::ostringstream os;
    os << BaseName(path)
       << "   \xC2\xB7   " << img->GetWidth() << " x " << img->GetHeight();

    std::error_code ec;
    auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (!ec) os << "   \xC2\xB7   " << BarSize(sz);

    std::string ext = LowerExt(path);
    if (!ext.empty()) {
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        os << "   \xC2\xB7   " << ext;
    }

    os << "   \xC2\xB7   " << (currentIndex + 1) << " / " << playlist.size();

    zoomPercent = surface->GetZoomPercent();

    int rot = surface->GetRotationQuarters();
    if (rot != 0) os << "   \xC2\xB7   " << (rot * 90) << "\xC2\xB0";

    infoLabel->SetText(os.str());
}

namespace {
// The colour table of a GIF: the global one, or - for a file that has none -
// the first image's local one; `isGlobal` says which. Empty for a file that
// is not a GIF or has neither. Read from the file's own bytes: the 13-byte
// header and the table after it, or the extension blocks before the first
// image when the table is a local one.
std::vector<Color> ReadGifPalette(const std::string& path, bool& isGlobal) {
    std::vector<Color> out;
    isGlobal = false;
    std::FILE* f = OpenFileUtf8(path, "rb");
    if (!f) return out;
    struct Closer { std::FILE* f; ~Closer() { std::fclose(f); } } closer{f};
    unsigned char header[13];
    if (std::fread(header, 1, sizeof(header), f) != sizeof(header)) return out;
    if (std::memcmp(header, "GIF87a", 6) != 0 && std::memcmp(header, "GIF89a", 6) != 0) return out;
    auto readTable = [&](unsigned char packed) {
        const size_t n = size_t(1) << ((packed & 7) + 1);
        std::vector<unsigned char> rgb(n * 3);
        if (std::fread(rgb.data(), 1, rgb.size(), f) != rgb.size()) return;
        out.reserve(n);
        for (size_t i = 0; i < n; ++i) out.emplace_back(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 255);
    };
    if (header[10] & 0x80) {
        isGlobal = true;
        readTable(header[10]);
        return out;
    }
    // No global table: past the extensions (comments, the animation's loop
    // and frame controls) to the first image descriptor and its local table.
    for (int blocks = 0; blocks < 1024; ++blocks) {
        const int introducer = std::fgetc(f);
        if (introducer == 0x2C) {
            unsigned char descriptor[9];
            if (std::fread(descriptor, 1, sizeof(descriptor), f) != sizeof(descriptor)) return out;
            if (descriptor[8] & 0x80) readTable(descriptor[8]);
            return out;
        }
        if (introducer != 0x21 || std::fgetc(f) == EOF) return out;   // the trailer, or not a GIF
        for (;;) {   // the extension's data sub-blocks, up to the empty one
            const int length = std::fgetc(f);
            if (length == EOF) return out;
            if (length == 0) break;
            if (std::fseek(f, length, SEEK_CUR) != 0) return out;
        }
    }
    return out;
}

// Whether a GIF marks a colour transparent: a Graphic Control Extension
// (0x21 0xF9) with its transparency flag set, in any frame. libvips always
// decodes a GIF to four bands, so its alpha band says nothing about the file.
bool GifHasTransparency(const std::string& path) {
    std::FILE* f = OpenFileUtf8(path, "rb");
    if (!f) return false;
    struct Closer { std::FILE* f; ~Closer() { std::fclose(f); } } closer{f};
    unsigned char header[13];
    if (std::fread(header, 1, sizeof(header), f) != sizeof(header)) return false;
    if (std::memcmp(header, "GIF87a", 6) != 0 && std::memcmp(header, "GIF89a", 6) != 0) return false;
    auto skipTable = [&](unsigned char packed) {
        return std::fseek(f, long(3) << ((packed & 7) + 1), SEEK_CUR) == 0;
    };
    auto skipSubBlocks = [&]() {
        for (;;) {
            const int length = std::fgetc(f);
            if (length == EOF) return false;
            if (length == 0) return true;
            if (std::fseek(f, length, SEEK_CUR) != 0) return false;
        }
    };
    if ((header[10] & 0x80) && !skipTable(header[10])) return false;
    for (int blocks = 0; blocks < 100000; ++blocks) {
        const int introducer = std::fgetc(f);
        if (introducer == 0x2C) {   // an image: its descriptor, table and data
            unsigned char descriptor[9];
            if (std::fread(descriptor, 1, sizeof(descriptor), f) != sizeof(descriptor)) return false;
            if ((descriptor[8] & 0x80) && !skipTable(descriptor[8])) return false;
            if (std::fgetc(f) == EOF || !skipSubBlocks()) return false;   // LZW size, data
            continue;
        }
        if (introducer != 0x21) return false;   // the trailer, or not a GIF
        const int label = std::fgetc(f);
        if (label == 0xF9) {
            unsigned char gce[5];   // size 4, packed, delay x2, index
            if (std::fread(gce, 1, sizeof(gce), f) != sizeof(gce)) return false;
            if (gce[1] & 0x01) return true;
            if (!skipSubBlocks()) return false;
            continue;
        }
        if (label == EOF || !skipSubBlocks()) return false;
    }
    return false;
}
} // namespace

void UltraCanvasMediaViewer::UpdateDetailedInfo() {
    if (!surface) return;
    if (playlist.empty()) {
        ShowDetailsText(loadingPath.empty()
                ? Tr("No media") + "\n"
                : Tr("Loading") + "\n\n" + Tr("File") + ": " + BaseName(loadingPath) + "\n" +
                  Tr("Path") + ": " + loadingPath + "\n");
        return;
    }
    const std::string& path = playlist[currentIndex];
    if (path.empty()) {
        ShowDetailsText((fetchingCurrent ? Tr("Loading") : Tr("No media")) + "\n");
        return;
    }
    if (path == downloadingPath) {
        ShowDetailsText(Tr("Loading") + "\n\n" + Tr("File") + ": " + BaseName(path) + "\n" +
                        Tr("Path") + ": " + path + "\n");
        return;
    }

    if (!ucdDetails.empty()) {
        // The UCD container summary was built while loading the file.
        ShowDetailsText(ucdDetails);
        return;
    }

    if (activeKind == MediaKind::Book && bookView) {
        auto* bv = static_cast<UltraCanvasEBookViewer*>(bookView.get());
        std::ostringstream bos;
        bos << Tr("eBook information") << "\n\n";
        bos << Tr("File") << ": " << BaseName(path) << "\n";
        bos << Tr("Path") << ": " << path << "\n";
        std::error_code bec;
        auto bsz = fs::file_size(UltraCanvas::PathFromUtf8(path), bec);
        if (!bec) bos << Tr("Size") << ": " << BarSize(bsz) << "\n";
        std::string ext = LowerExt(path);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        bos << Tr("Type") << ": " << TrF("eBook ({0})", ext) << "\n";
        if (const EBookMetadata* md = bv->GetMetadata()) {
            if (!md->title.empty()) bos << TrC("work", "Title") << ": " << md->title << "\n";
            if (!md->authors.empty()) {
                bos << Tr("Author") << ": ";
                for (size_t i = 0; i < md->authors.size(); ++i) {
                    if (i) bos << ", ";
                    bos << md->authors[i];
                }
                bos << "\n";
            }
            if (!md->publisher.empty()) bos << TrC("book", "Publisher") << ": " << md->publisher << "\n";
            if (!md->language.empty())  bos << Tr("Language") << ": " << md->language << "\n";
        }
        if (bv->IsDocumentLoaded())
            bos << Tr("Chapters") << ": " << bv->GetChapterCount() << "\n";
        ShowDetailsText(bos.str());
        return;
    }

#ifdef ULTRACANVAS_PLUGIN_PDF
    if (locked == MediaLock::PDF || locked == MediaLock::WordDocument) {
        std::ostringstream dos;
        dos << Tr("Document information") << "\n\n";
        dos << Tr("File") << ": " << BaseName(path) << "\n";
        dos << Tr("Path") << ": " << path << "\n";
        std::error_code dec;
        auto dsz = fs::file_size(UltraCanvas::PathFromUtf8(path), dec);
        if (!dec) dos << Tr("Size") << ": " << BarSize(dsz) << "\n";
        dos << Tr("Type") << ": " << DocumentTypeName(path) << "\n";
        dos << Tr("Encryption") << ": " << Tr("password-protected") << "\n";
        dos << Tr("Shown") << ": " << Tr("nothing until it is unlocked - Unlock (in the bar below, or Enter) opens it") << "\n";
        ShowDetailsText(dos.str());
        return;
    }
    if (activeKind == MediaKind::Document && pdfView) {
        // Document metadata comes from the PDF element, never from libvips.
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        std::ostringstream dos;
        dos << Tr("Document information") << "\n\n";
        dos << Tr("File") << ": " << BaseName(path) << "\n";
        dos << Tr("Path") << ": " << path << "\n";
        std::error_code dec;
        auto dsz = fs::file_size(UltraCanvas::PathFromUtf8(path), dec);
        if (!dec) dos << Tr("Size") << ": " << BarSize(dsz) << "\n";
        dos << Tr("Type") << ": " << DocumentTypeName(path) << "\n";
        if (unlocked) dos << Tr("Encryption") << ": " << Tr("password-protected - unlocked with its password") << "\n";
        if (pv->HasDocument()) dos << Tr("Pages") << ": " << pv->GetPageCount() << "\n";
        ShowDetailsText(dos.str());
        return;
    }
#endif

    if (activeKind == MediaKind::Video) {
        // A copy: CanRepairShownVideo, below, reads the shown info again.
        const VideoFileInfo vi = ShownVideoInfo(path);
        std::ostringstream vos;
        vos << Tr("Video information") << "\n\n";
        vos << Tr("File") << ": " << BaseName(path) << "\n";
        vos << Tr("Path") << ": " << path << "\n";
        std::error_code vec;
        auto vsz = fs::file_size(UltraCanvas::PathFromUtf8(path), vec);
        if (!vec) vos << Tr("Size") << ": " << BarSize(vsz) << "\n";
        std::string ext = LowerExt(path);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        vos << Tr("Type") << ": " << TrF("Video ({0})", ext) << "\n";
        if (!vi.container.empty()) {
            vos << Tr("Container") << ": " << vi.container;
            if (!vi.brand.empty()) vos << " " << TrF("(brand {0})", vi.brand);
            vos << "\n";
        }
        if (vi.duration > 0) vos << Tr("Duration") << ": " << FormatMediaDuration(vi.duration, true) << "\n";
        if (vi.overallBitRate > 0) vos << Tr("Overall bit rate") << ": " << FormatBitRate(vi.overallBitRate) << "\n";
        if (!vi.title.empty()) vos << TrC("work", "Title") << ": " << vi.title << "\n";
        if (!vi.encoder.empty()) vos << Tr("Encoder") << ": " << vi.encoder << "\n";
        if (!vi.creationTime.empty()) vos << Tr("Created") << ": " << vi.creationTime << " UTC\n";

        // A damaged MP4 / MOV says what is wrong before anything else: the
        // damage in plain words, whether Repair can help, and the boxes as
        // the file lays them out.
        if (vi.damage != VideoFileDamage::Intact) {
            vos << "\n## " << Tr("File structure") << "\n";
            vos << Tr("State") << ": " << TrF("damaged - {0}", BarDamage(vi.damage)) << "\n";
            vos << Tr("Movie header") << ": " << (vi.hasMovieHeader ? TrF("found at byte {0}", vi.movieHeaderOffset)
                                                         : Tr("missing")) << "\n";
            if (vi.missingBytes > 0)
                vos << Tr("Missing") << ": "
                    // its own entry: "1,2 MB of 3 MB" is a part of a size, where FontFinder's and
                    // the admin tools' "{0} of {1}" count things
                    << LocalisationDetail::Substitute(TrC("size", "{0} of {1}"),
                               {BarSize(vi.missingBytes), BarSize(vi.fileSize + vi.missingBytes)}) << "\n";
            vos << TrC("details", "Repair") << ": "
                << (CanRepairShownVideo() ? Tr("possible - Repair, in the bar below, writes a copy that plays")
                                          : vi.hasMovieHeader ? Tr("not in this build (it needs VideoFX, on FFmpeg)")
                                                              : Tr("not possible from this file alone"))
                << "\n";
            for (size_t i = 0; i < vi.boxes.size(); ++i) {
                const VideoFileBox& b = vi.boxes[i];
                vos << TrF("Box {0}", i + 1) << ": ";
                if (b.type == "????") {
                    vos << TrF("unreadable bytes from {0} to the end", b.offset);
                } else {
                    vos << TrF("{0} at {1}, {2}", b.type, b.offset,
                               b.toEnd ? Tr("size 0 (to the end of the file)") : BarSize(b.size));
                    if (b.offset + b.size > vi.fileSize)
                        vos << " - " << TrF("{0} past the end", BarSize(b.offset + b.size - vi.fileSize));
                }
                vos << "\n";
            }
            vos << "\n" << DescribeVideoFileDamage(vi) << "\n";
        }

        // A file whose header was not read (no container known) gets no
        // Video / Audio sections rather than two that say "not known" - nor
        // does one without a movie header, which lists no tracks to read.
        const bool headerRead = (!vi.container.empty() || vi.hasVideo || vi.width > 0 || vi.hasAudio) &&
                                !(vi.damage != VideoFileDamage::Intact && !vi.hasMovieHeader);
        if (headerRead) {
            vos << "\n## " << Tr("Video") << "\n";
            if (!vi.hasVideo && vi.width <= 0) {
                vos << Tr("No picture track was found in the file's header.") << "\n";
            } else {
                if (!vi.videoCodec.empty()) vos << Tr("Codec") << ": " << vi.videoCodec << "\n";
                if (!vi.videoProfile.empty()) vos << TrC("codec", "Profile") << ": " << vi.videoProfile << "\n";
                if (vi.width > 0 && vi.height > 0) {
                    vos << TrC("picture", "Dimensions") << ": " << vi.width << " x " << vi.height << " px\n";
                    if (vi.displayWidth > 0 && vi.displayHeight > 0 &&
                        (vi.displayWidth != vi.width || vi.displayHeight != vi.height))
                        vos << Tr("Display size") << ": " << vi.displayWidth << " x " << vi.displayHeight << " px\n";
                    const std::string aspect = DescribeAspectRatio(
                            vi.displayWidth > 0 ? vi.displayWidth : vi.width,
                            vi.displayHeight > 0 ? vi.displayHeight : vi.height);
                    if (!aspect.empty()) vos << Tr("Aspect ratio") << ": " << aspect << "\n";
                }
                if (vi.frameRate > 0) vos << Tr("Frame rate") << ": " << TrF("{0} fps", FormatFrameRate(vi.frameRate)) << "\n";
                if (vi.frameCount > 0) vos << Tr("Frames") << ": " << vi.frameCount << "\n";
                if (vi.videoBitRate > 0) vos << Tr("Bit rate") << ": " << FormatBitRate(vi.videoBitRate) << "\n";
                if (vi.bitDepth > 0) vos << Tr("Bit depth") << ": " << TrF("{0} bits", vi.bitDepth) << "\n";
                if (vi.rotation) vos << Tr("Rotation") << ": " << TrF("{0}\xC2\xB0 clockwise", vi.rotation) << "\n";
            }

            vos << "\n## " << Tr("Audio") << "\n";
            if (!vi.hasAudio) {
                vos << Tr("No sound track.") << "\n";
            } else {
                if (!vi.audioCodec.empty()) vos << Tr("Codec") << ": " << vi.audioCodec << "\n";
                if (vi.sampleRate > 0) vos << Tr("Sample rate") << ": " << FormatSampleRate(vi.sampleRate) << "\n";
                if (vi.channels > 0) {
                    vos << Tr("Channels") << ": " << vi.channels;
                    if (vi.channels <= 2 || vi.channels == 6 || vi.channels == 8)
                        vos << " (" << BarChannels(vi.channels) << ")";
                    vos << "\n";
                }
                if (vi.bitsPerSample > 0) vos << Tr("Bit depth") << ": " << TrF("{0} bits", vi.bitsPerSample) << "\n";
                if (vi.audioBitRate > 0) vos << Tr("Bit rate") << ": " << FormatBitRate(vi.audioBitRate) << "\n";
                if (!vi.audioLanguage.empty()) vos << Tr("Language") << ": " << vi.audioLanguage << "\n";
            }
        }

        if (vi.videoTracks > 1 || vi.audioTracks > 1 || vi.subtitleTracks > 0) {
            vos << "\n## " << Tr("Tracks") << "\n";
            vos << Tr("Video tracks") << ": " << vi.videoTracks << "\n";
            vos << Tr("Audio tracks") << ": " << vi.audioTracks << "\n";
            vos << Tr("Subtitle tracks") << ": " << vi.subtitleTracks << "\n";
        }
        ShowDetailsText(vos.str());
        return;
    }

    if (activeKind == MediaKind::Audio) {
        const AudioFileInfo& ai = ShownAudioInfo(path);
        std::ostringstream aos;
        aos << Tr("Audio information") << "\n\n";
        aos << Tr("File") << ": " << BaseName(path) << "\n";
        aos << Tr("Path") << ": " << path << "\n";
        std::error_code aec;
        auto asz = fs::file_size(UltraCanvas::PathFromUtf8(path), aec);
        if (!aec) aos << Tr("Size") << ": " << BarSize(asz) << "\n";
        std::string ext = LowerExt(path);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        aos << Tr("Type") << ": " << TrF("Audio ({0})", ext) << "\n";
        // The container, when it says more than the extension and the codec
        // do (MPEG-4 for an .m4a, ASF for a .wma - not "MP3" for an .mp3).
        auto same = [](std::string a, std::string b) {
            for (auto& c : a) c = char(std::toupper(static_cast<unsigned char>(c)));
            for (auto& c : b) c = char(std::toupper(static_cast<unsigned char>(c)));
            return a == b;
        };
        if (!ai.format.empty() && !same(ai.format, ext) && !same(ai.format, ai.codec))
            aos << Tr("Format") << ": " << ai.format << "\n";
        if (!ai.codec.empty()) aos << Tr("Codec") << ": " << ai.codec << "\n";
        if (ai.duration > 0) aos << Tr("Duration") << ": " << FormatMediaDuration(ai.duration, true) << "\n";
        if (ai.sampleRate > 0) aos << Tr("Sample rate") << ": " << FormatSampleRate(ai.sampleRate) << "\n";
        if (ai.channels > 0) {
            aos << Tr("Channels") << ": " << ai.channels;
            // The file's own word for its channel mode as it is; otherwise the
            // name of the count ("Stereo"), which a bare count would only repeat.
            const std::string named = !ai.channelMode.empty() ? ai.channelMode : DescribeAudioChannels(ai.channels);
            if (!named.empty() && named != std::to_string(ai.channels) + " channels")
                aos << " (" << (!ai.channelMode.empty() ? ai.channelMode : BarChannels(ai.channels)) << ")";
            aos << "\n";
        }
        if (ai.bitsPerSample > 0) aos << Tr("Bit depth") << ": " << TrF("{0} bits", ai.bitsPerSample) << "\n";
        if (ai.bitRate > 0)
            aos << Tr("Bit rate") << ": " << FormatBitRate(ai.bitRate) << (ai.variableBitRate ? " " + Tr("(variable)") : std::string()) << "\n";
        if (!ai.encoder.empty()) aos << Tr("Encoder") << ": " << ai.encoder << "\n";

        // The tags, only when the file has some.
        if (!ai.tags.empty() || !ai.coverArtType.empty()) {
            aos << "\n## " << Tr("Tags") << "\n";
            for (const auto& [key, value] : ai.tags) {
                // Lyrics run to pages: their first line says they are there.
                if (key == "Lyrics") {
                    const size_t nl = value.find_first_of("\r\n");
                    aos << key << ": " << (nl == std::string::npos ? value : value.substr(0, nl) + " ...") << "\n";
                    continue;
                }
                aos << key << ": " << value << "\n";
            }
            if (!ai.coverArtType.empty()) {
                aos << Tr("Cover art") << ": " << ai.coverArtType;
                if (ai.coverArtWidth > 0 && ai.coverArtHeight > 0)
                    aos << ", " << ai.coverArtWidth << " x " << ai.coverArtHeight << " px";
                if (ai.coverArtBytes > 0) aos << ", " << BarSize(ai.coverArtBytes);
                aos << "\n";
            }
            if (!ai.tagFormat.empty()) aos << Tr("Tag format") << ": " << ai.tagFormat << "\n";
        }
        ShowDetailsText(aos.str());
        return;
    }

    if (activeKind == MediaKind::Sheet || activeKind == MediaKind::Model ||
        activeKind == MediaKind::Text || activeKind == MediaKind::Vector) {
        const std::string heading = activeKind == MediaKind::Vector ? Tr("Drawing information")
                                  : activeKind == MediaKind::Model ? Tr("3D model information")
                                  : activeKind == MediaKind::Text  ? (!webShown ? Tr("Text information")
                                                                      : IsMailMessageFile(path) ? Tr("Message information")
                                                                      : Tr("Page information"))
                                                                   : Tr("Spreadsheet information");
        const std::string typeName = activeKind == MediaKind::Vector ? Tr("Vector drawing")
                                   : activeKind == MediaKind::Model ? Tr("3D model")
                                   : activeKind == MediaKind::Text  ? (!webShown ? TrC("file type", "Text")
                                                                     : IsMailMessageFile(path) ? Tr("E-mail message")
                                                                     : IsWebArchiveFile(path) ? Tr("Saved web page")
                                                                                              : Tr("HTML page"))
                                                                    : Tr("Spreadsheet");
        std::ostringstream mos;
        mos << heading << "\n\n";
        mos << Tr("File") << ": " << BaseName(path) << "\n";
        mos << Tr("Path") << ": " << path << "\n";
        std::error_code mec;
        auto msz = fs::file_size(UltraCanvas::PathFromUtf8(path), mec);
        if (!mec) mos << Tr("Size") << ": " << BarSize(msz) << "\n";
        std::string ext = LowerExt(path);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        mos << Tr("Type") << ": " << typeName << " (" << ext << ")\n";
        ShowDetailsText(mos.str());
        return;
    }

    std::ostringstream os;
    // An SVG reaches here as a picture: the image pipeline rasterizes it.
    // What that rendering is - its pixels, four channels, 72 dpi, the loader
    // - is no fact about the file, so a drawing is described by what its
    // markup says (size with units, view box, metadata) and the size it is
    // shown at.
    const std::string lowerExt = LowerExt(path);
    const bool drawing = lowerExt == "svg" || lowerExt == "svgz";
    os << (drawing ? Tr("Drawing information") : Tr("Image information")) << "\n\n";
    os << Tr("File") << ": " << BaseName(path) << "\n";
    os << Tr("Path") << ": " << path << "\n";

    std::error_code ec;
    auto sz = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (!ec) os << Tr("Size") << ": " << BarSize(sz) << "\n";

    // The section under the facts, written only when the file has some.
    std::ostringstream meta;
    size_t metaShown = 0, metaTotal = 0;

    if (drawing) {
        const SvgFileInfo si = ReadSvgFileInfo(path);
        os << Tr("Type") << ": " << Tr("Vector drawing") << " (" << (lowerExt == "svgz" ? "SVGZ" : "SVG") << ")\n";
        if (si.valid) {
            os << Tr("Drawing size") << ": " << DescribeSvgSize(si) << "\n";
            const std::string viewBox = DescribeSvgViewBox(si);
            if (!viewBox.empty()) os << Tr("View box") << ": " << viewBox << "\n";
        }
        if (auto img = surface->GetImage()) {
            if (img->GetWidth() > 0 && img->GetHeight() > 0)
                os << Tr("Shown at") << ": " << img->GetWidth() << " x " << img->GetHeight() << " px\n";
            if (surface->HasDecodeFailure())
                os << Tr("Decoding") << ": " << TrF("failed - {0}", DecodeFailureReason(img->errorMessage)) << "\n";
        }
        if (!si.generator.empty()) os << Tr("Created with") << ": " << si.generator << "\n";
        for (const auto& [key, value] : si.metadata) {
            meta << key << ": " << value << "\n";
            ++metaShown;
            ++metaTotal;
        }
        if (metaTotal > 0) os << "\n## " << Tr("Metadata") << "\n" << meta.str();
        ShowDetailsText(os.str());
        return;
    }

    bool animated = false;
    if (auto img = surface->GetImage()) {
        animated = img->IsAnimated();
        os << TrC("picture", "Dimensions") << ": " << img->GetWidth() << " x " << img->GetHeight() << " px\n";
        if (surface->HasDecodeFailure())
            os << Tr("Decoding") << ": " << TrF("failed - {0}", DecodeFailureReason(img->errorMessage)) << "\n";
        if (img->IsAnimated()) {
            os << Tr("Animation") << ": " << TrN("{n} frame", "{n} frames", img->GetFrameCount()) << "\n";
        }
    }

    // A GIF's colour table, shown as swatches under the text.
    bool paletteGlobal = false;
    const std::vector<Color> palette = ReadGifPalette(path, paletteGlobal);
    if (!palette.empty())
        os << Tr("Palette") << ": " << TrN("{n} colour", "{n} colours", static_cast<long long>(palette.size()))
           << " " << (paletteGlobal ? Tr("(global colour table)") : Tr("(first frame's colour table)")) << "\n";

#ifdef HAS_LIBVIPS
    try {
        PixelFX::PXImageFileInfo fi = PixelFX::ExtractImageInfo(path);
        // What libvips decoded is not always what the file holds: an indexed
        // image (a GIF, a palette PNG) has no channels of its own, only
        // colours from its table, and a GIF always decodes with an alpha band.
        const bool gif = lowerExt == "gif";
        const bool indexed = gif || fi.paletteBitDepth > 0;
        if (indexed) {
            os << Tr("Colour type") << ": " << TrC("colour type", "indexed");
            if (fi.paletteBitDepth > 0) os << " " << TrF("({0} bits per pixel)", fi.paletteBitDepth);
            os << "\n";
        } else {
            os << Tr("Channels") << ": " << fi.channels << "\n";
            os << Tr("Bits/channel") << ": "
               << (fi.fileBitsPerSample > 0 ? fi.fileBitsPerSample : fi.bitsPerChannel) << "\n";
        }
        if (!fi.colorSpace.empty() && !gif)
            os << Tr("Colour space") << ": "
               << (fi.colorSpace == "Black and White" ? Tr("Greyscale")
                   : fi.colorSpace == "Grey16"        ? Tr("Greyscale")
                                                      : fi.colorSpace) << "\n";
        if (gif) os << Tr("Transparency") << ": " << (GifHasTransparency(path) ? Tr("yes") : Tr("no")) << "\n";
        else     os << Tr("Alpha") << ": " << (fi.hasAlpha ? Tr("yes") : Tr("no")) << "\n";
        // Only a resolution the file sets: libvips makes one up otherwise.
        const std::string resolution = fi.resolutionFromFile ? ResolutionText(fi.dpiX, fi.dpiY) : "";
        if (!resolution.empty()) os << Tr("Resolution") << ": " << resolution << "\n";
        if (!fi.loader.empty()) os << Tr("Loader") << ": " << fi.loader << "\n";
    } catch (...) {
        // Metadata extraction is best-effort.
    }

    // The file's own metadata blocks (EXIF, IPTC, XMP, ICC, PNG text chunks),
    // one sub-heading per block. The "Image" group repeats the facts above.
    // A file without any gets no Metadata section at all.
    try {
        PixelFX::PFXImage header = PixelFX::PFXImage::FromFile(path);
        const auto entries = PixelFX::Header::ReadMetadata(header);
        constexpr size_t kMaxEntries = 400;   // the panel scrolls; this only bounds a runaway file
        std::string group;
        for (const auto& e : entries) {
            if (e.group == "Image") continue;
            // The Palette row above, and the swatches, already say it.
            if (!palette.empty() && e.key == "GIF palette") continue;
            // What the loader says of the decoding - the rows above have it;
            // it is nothing the file carries as metadata.
            if (e.group == "Other" && (e.key == "Bits per sample" || e.key == "Palette")) continue;
            // An animation's frames are its pages; the Animation row has them.
            if (animated && e.group == "Other" && e.key == "Pages") continue;
            ++metaTotal;
            if (metaShown >= kMaxEntries) continue;
            if (e.group != group) {
                group = e.group;
                meta << "\n### " << group << "\n";
            }
            meta << e.key << ": " << e.value << "\n";
            ++metaShown;
        }
        if (metaTotal > metaShown)
            meta << "\n" << TrN("{n} more entry not shown.", "{n} more entries not shown.",
                                static_cast<long long>(metaTotal - metaShown)) << "\n";
    } catch (...) {
        // Metadata extraction is best-effort.
    }
#endif
    if (metaTotal > 0) os << "\n## " << Tr("Metadata") << "\n" << meta.str();

    ShowDetailsText(os.str());
    if (!palette.empty())
        ShowDetailsPalette(palette, TrN("Palette - {n} colour", "Palette - {n} colours",
                                        static_cast<long long>(palette.size())));
}

// ===== DETAILS PANEL =====

namespace {
// A Markdown table cell must not hold a bare pipe, and the characters Markdown
// reads as emphasis or links are escaped so a Windows path or an EXIF value
// like "VIPS_CODING_NONE" is shown as written. Parentheses are left alone:
// with the brackets escaped they cannot form a link, and the text area does
// not unescape inside bold, where the tag names are ("Time zone (taken)").
std::string EscapeDetailsCell(const std::string& text) {
    static const std::string specials = "\\`*_[]#<>$~=^";
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        if (c == '|') { out += "\\|"; continue; }
        if (c == '\n' || c == '\r') { out += ' '; continue; }
        if (specials.find(c) != std::string::npos) out += '\\';
        out += c;
    }
    return out;
}

// The details builders write "Title\n\nKey: value" lines, the form the text
// view and a log read well. The panel shows them as Markdown: the title as a
// heading, each run of "Key: value" lines as a two-column table, "## " /
// "### " lines as section headings and anything else as a paragraph. With
// `title` given, the title is handed back there instead of becoming a
// heading (the Details panel shows it as its caption).
std::string DetailsToMarkdown(const std::string& plain, std::string* title = nullptr) {
    std::istringstream in(plain);
    std::ostringstream md;
    std::string line;
    bool first = true, inTable = false;
    auto endTable = [&] { if (inTable) { md << "\n"; inTable = false; } };
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            if (line.empty()) continue;
            if (title) *title = line;
            else md << "## " << EscapeDetailsCell(line) << "\n\n";
            first = false;
            continue;
        }
        if (line.empty()) { endTable(); continue; }
        if (line.rfind("## ", 0) == 0 || line.rfind("### ", 0) == 0) {
            endTable();
            // A section heading with its title as the caption is one level
            // down, so "Metadata" stays above "EXIF" but below nothing big.
            if (title) md << "\n#" << line << "\n\n";
            else       md << "\n" << line << "\n\n";
            continue;
        }
        const size_t colon = line.find(": ");
        if (colon != std::string::npos && colon > 0 && colon < 48) {
            if (!inTable) {
                md << "| " << Tr("Property") << " | " << Tr("Value") << " |\n| --- | --- |\n";
                inTable = true;
            }
            md << "| **" << EscapeDetailsCell(line.substr(0, colon)) << "** | "
               << EscapeDetailsCell(line.substr(colon + 2)) << " |\n";
            continue;
        }
        endTable();
        md << EscapeDetailsCell(line) << "\n\n";
    }
    return md.str();
}
} // namespace

void UltraCanvasMediaViewer::ShowDetailsText(const std::string& plain) {
    std::string title;
    detailsMarkdown = DetailsToMarkdown(plain, &title);
    ShowDetailsPalette({}, "");
    if (!detailsView || !detailsText) return;
    static_cast<UltraCanvasGroupBox*>(detailsView.get())->SetTitle(title.empty() ? Tr("Details") : title);
    auto* dv = static_cast<UltraCanvasTextArea*>(detailsText.get());
    dv->SetText(detailsMarkdown);
    dv->ScrollTo(0);
}

void UltraCanvasMediaViewer::ShowDetailsPalette(const std::vector<Color>& colours,
                                                const std::string& caption) {
    if (!detailsPalette || !detailsPaletteCaption) return;
    auto* bar = static_cast<UltraCanvasColorSwatchBar*>(detailsPalette.get());
    auto* cap = static_cast<UltraCanvasLabel*>(detailsPaletteCaption.get());
    const bool show = !colours.empty();
    bar->SetColors(colours);
    bar->ClearSelection();
    bar->SetVisible(show);
    detailsPaletteText = caption;
    cap->SetText(caption);
    cap->SetVisible(show);
    InvalidateLayout();
    RequestRedraw();
}

void UltraCanvasMediaViewer::ShowNote(const std::string& plain) {
    ShowView(MediaKind::Text);
    if (!noteView) return;
    if (textView) textView->SetVisible(false);
    auto* nv = static_cast<UltraCanvasTextArea*>(noteView.get());
    nv->SetText(DetailsToMarkdown(plain));
    nv->ScrollTo(0);
    nv->SetVisible(true);
    noteShown = true;
}

bool UltraCanvasMediaViewer::IsDetailsVisible() const {
    return detailsView && detailsView->IsVisible();
}

void UltraCanvasMediaViewer::SetDetailsVisible(bool visible) {
    if (!detailsView || detailsView->IsVisible() == visible) return;
    // Filled for the file showing now (UpdateDetailedInfo scrolls to the top).
    if (visible) UpdateDetailedInfo();
    detailsView->SetVisible(visible);
    InvalidateLayout();
    RequestRedraw();
}

void UltraCanvasMediaViewer::Arrange(const Rect2Df& finalRect,
                                     const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    // The zoom the info bar shows is the fit, which the surface's size sets:
    // after a resize - or the first layout of a viewer that loaded its file
    // while hidden, a hover preview - it is reported again.
    if (surface && surface->IsVisible()) {
        const Size2Df now(surface->GetWidth(), surface->GetHeight());
        if (now.width != infoBarSurfaceSize.width || now.height != infoBarSurfaceSize.height) {
            infoBarSurfaceSize = now;
            UpdateInfoBar();
        }
    }
    if (loadingIndicator && loadingIndicator->IsVisible() && surface) {
        const Rect2Df s = surface->GetBounds();
        constexpr float kRing = 44.0f;
        loadingIndicator->Arrange(Rect2Df(s.x + std::max(0.0f, (s.width - kRing) * 0.5f),
                                          s.y + std::max(0.0f, (s.height - kRing) * 0.5f),
                                          kRing, kRing), ctx);
    }
    if (!IsDetailsVisible()) return;
    // Over the active view, inset a little, and no wider than a table of
    // tags and values reads comfortably.
    UltraCanvasUIElement* view = ActiveViewElement();
    Rect2Df area = view && view->IsVisible() ? view->GetBounds()
                                             : Rect2Df(0, 0, finalRect.width, finalRect.height);
    constexpr float kInset = 10.0f, kMaxWidth = 640.0f;
    float w = std::min(kMaxWidth, area.width - 2 * kInset);
    float h = area.height - 2 * kInset;
    if (w < 60.0f || h < 60.0f) return;
    // A palette takes the height its swatches need at the panel's inner
    // width, but never more than half the panel: the text keeps the rest.
    if (detailsPalette && detailsPalette->IsVisible()) {
        auto* panel = static_cast<UltraCanvasGroupBox*>(detailsView.get());
        const GroupBoxVisualStyle& look = panel->GetVisualStyle();
        auto* bar = static_cast<UltraCanvasColorSwatchBar*>(detailsPalette.get());
        auto* text = static_cast<UltraCanvasTextArea*>(detailsText.get());
        const float margin = text->GetStyle().textPadding + text->GetMarkdownStyle().tableCellPadding -
                             bar->GetStyle().padding;
        const float inner = std::max(10.0f, w - 2.0f * (look.borderWidth + look.contentPadding + margin));
        const float barH = std::min(bar->HeightForWidth(inner), h * 0.5f);
        bar->SetElementSize(Size2Df(inner, barH));
    }
    detailsView->Arrange(Rect2Df(area.x + kInset, area.y + kInset, w, h), ctx);
}

// ===== SLIDESHOW =====

void UltraCanvasMediaViewer::PlaySlideshow() {
    slideshowPlaying = true;
    // Space and the API reach here too; the toolbar toggle shows the state.
    SyncPlayButton();
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (slideshowTimer) app->StopTimer(slideshowTimer);
    unsigned ms = static_cast<unsigned>(std::max(0.5, slideshowIntervalSec) * 1000.0);
    slideshowTimer = app->StartTimer(ms, true, [this](TimerId) { AdvanceAfterEntryFinished(false); });
}

void UltraCanvasMediaViewer::PauseSlideshow() {
    slideshowPlaying = false;
    SyncPlayButton();
    if (slideshowTimer) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(slideshowTimer);
        slideshowTimer = 0;
    }
}

void UltraCanvasMediaViewer::SyncPlayButton() {
    if (!playButton) return;
    if (playButton->IsPressed() != slideshowPlaying) playButton->SetPressed(slideshowPlaying);
    std::string tooltip = slideshowPlaying ? Tr("Pause the slideshow") : Tr("Start the slideshow");
    if (SpaceTogglesSlideshow()) tooltip += " (Space)";
    if (playButton->GetTooltip() != tooltip) playButton->SetTooltip(tooltip);
    // Loaded once per change of state, not on every tick of the slideshow.
    if (playButtonShowsPause == slideshowPlaying) return;
    playButtonShowsPause = slideshowPlaying;
    playButton->SetIcon(ViewerIconPath(slideshowPlaying ? "slideshow-pause.svg" : "slideshow.svg"));
    playButton->RequestRedraw();
}

void UltraCanvasMediaViewer::ToggleSlideshow() {
    if (slideshowPlaying) PauseSlideshow();
    else                  StartSlideshowByUser();
}

void UltraCanvasMediaViewer::StartSlideshowByUser() {
    // Without Auto-replay the slideshow stops on the last entry; started
    // again from there it begins at the first, rather than stopping again
    // after one interval with nothing shown to move.
    if (!autoReplay && playlist.size() > 1 && currentIndex + 1 >= playlist.size())
        GoTo(0, true);
    PlaySlideshow();
}

// ===== AUTO-REPLAY =====

void UltraCanvasMediaViewer::SetAutoReplay(bool on) {
    if (replayButton && replayButton->IsPressed() != on) replayButton->SetPressed(on);
    if (autoReplay == on) return;
    autoReplay = on;
    if (onAutoReplayChanged) onAutoReplayChanged(on);
}

bool UltraCanvasMediaViewer::AdvanceAfterEntryFinished(bool mediaEnded) {
    if (playlist.empty()) return false;
    if (mediaEnded) {
        // A clip or a sound ran out: it moves on during a slideshow, and
        // with Auto-replay whether a slideshow plays or not.
        if (!slideshowPlaying && !autoReplay) return false;
    } else {
        // The slideshow interval passed. A clip or a sound still playing is
        // left to finish - with Auto-replay its end moves the list on.
        if (!slideshowPlaying) return false;
        if (autoReplay && IsPlayingMedia()) return false;
        // A file being downloaded is waited for, not passed by unseen.
        if (!downloadingPath.empty()) return false;
    }
    const bool atLast = currentIndex + 1 >= playlist.size();
    if (atLast && !autoReplay) {
        // The end of the list: the slideshow stops there rather than going round.
        if (slideshowPlaying) PauseSlideshow();
        return false;
    }
    // Next() goes round to the front; a list of one shows its file again,
    // which plays a clip or a sound from the start.
    Next();
    return true;
}

bool UltraCanvasMediaViewer::ShowingSlides() const {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (!pdfView || presentationOutline || locked != MediaLock::NotLocked) return false;
    if (activeKind != MediaKind::Document || !IsPresentationFile(GetCurrentPath())) return false;
    return static_cast<UltraCanvasPDFView*>(pdfView.get())->HasDocument();
#else
    return false;
#endif
}

void UltraCanvasMediaViewer::SetPresentationOutline(bool outline) {
    if (presentationOutline == outline) return;
    if (outline && presenting) StopPresenting();
    presentationOutline = outline;
    // The deck on show is shown again the other way.
    if (!playlist.empty() && IsPresentationFile(GetCurrentPath())) LoadCurrent(false);
}

bool UltraCanvasMediaViewer::StartPresenting(bool fromCurrentSlide) {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (presenting) return true;
    if (!ShowingSlides()) return false;
    auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
    if (IsSlideshowPlaying()) PauseSlideshow();
    presenting = true;
    presentingRestoreTopBars = topBarsVisible;
    presentingRestoreInfoBar = infoBarVisible;
    presentingRestoreThumbs = pv->GetShowThumbnailStrip();
    SetTopBarsVisible(false);
    SetInfoBarVisible(false);
    pv->SetShowThumbnailStrip(false);
    pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitPage);
    if (!fromCurrentSlide) pv->GoToFirstPage();
    if (auto* win = GetWindow()) {
        presentingRestoreFullscreen = win->IsFullscreen();
        if (!presentingRestoreFullscreen) win->SetFullscreen(true);
    }
    FocusForKeyboard();
    RequestRedraw();
    return true;
#else
    (void)fromCurrentSlide;
    return false;
#endif
}

void UltraCanvasMediaViewer::StopPresenting() {
#ifdef ULTRACANVAS_PLUGIN_PDF
    if (!presenting) return;
    presenting = false;
    if (pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        pv->SetShowThumbnailStrip(presentingRestoreThumbs);
        pv->SetZoomMode(UltraCanvasPDFView::ZoomMode::FitPage);
    }
    SetTopBarsVisible(presentingRestoreTopBars);
    SetInfoBarVisible(presentingRestoreInfoBar);
    if (auto* win = GetWindow())
        if (!presentingRestoreFullscreen && win->IsFullscreen()) win->SetFullscreen(false);
    UpdateInfoBar();
    RequestRedraw();
#endif
}

// ===== FULL SCREEN =====

void UltraCanvasMediaViewer::SetFullScreen(bool on) {
    if (fullScreen == on) return;
    // The slide show fills the screen already, and ends on Escape first.
    if (on && presenting) return;
    if (!on && presenting) StopPresenting();
    fullScreen = on;
    auto* win = GetWindow();
    if (on) {
        fullScreenRestoreTopBars = topBarsVisible;
        fullScreenRestoreInfoBar = infoBarVisible;
        SetTopBarsVisible(false);
        SetInfoBarVisible(false);
        if (win) {
            fullScreenRestoreWindow = win->IsFullscreen();
            if (!fullScreenRestoreWindow) win->SetFullscreen(true);
        }
        // The full-screen button that was clicked goes with the toolbar:
        // the keys (Escape, F11, the arrows) come here.
        FocusForKeyboard();
    } else {
        SetTopBarsVisible(fullScreenRestoreTopBars);
        SetInfoBarVisible(fullScreenRestoreInfoBar);
        if (win && !fullScreenRestoreWindow && win->IsFullscreen()) win->SetFullscreen(false);
    }
    UpdateInfoBar();
    RequestRedraw();
    if (onFullScreenChanged) onFullScreenChanged(on);
}

bool UltraCanvasMediaViewer::IsOnDisplayArea(const Point2Di& windowPoint) const {
    const Point2Df p(static_cast<float>(windowPoint.x), static_cast<float>(windowPoint.y));
    if (!GetBoundsInWindow().Contains(p)) return false;
    // The bars around the display, and the Details panel floating over it.
    const UltraCanvasUIElement* around[] = { phoneHeader.get(), breadcrumb.get(), toolbar.get(), adjustPanel.get(),
                                             backdropBar.get(), bottomBar.get(), detailsView.get() };
    for (const UltraCanvasUIElement* e : around)
        if (e && e->IsVisible() && e->GetBoundsInWindow().Contains(p)) return false;
    return true;
}

void UltraCanvasMediaViewer::ShowContextMenu(const Point2Di& windowPoint) {
    auto* win = GetWindow();
    if (!win) return;
    contextMenu = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_ContextMenu", 0, 0, 200, 0);
    contextMenu->SetMenuType(MenuType::PopupMenu);
    PopupElementSettings settings;
    settings.popupOwner = weak_from_this();
    if (phoneLayout) {
        AddPhoneMenuItems(*contextMenu);
        contextMenu->OpenMenu(windowPoint, *win, settings);
        return;
    }

    // Key names as the toolbar's tooltips give them.
    const bool several = playlist.size() > 1;
    MenuItemData previous = MenuItemData::ActionWithShortcut(Tr("Previous"), "Left", [this] { Previous(); });
    previous.enabled = several;
    contextMenu->AddItem(previous);
    MenuItemData next = MenuItemData::ActionWithShortcut(Tr("Next"), "Right", [this] { Next(); });
    next.enabled = several;
    contextMenu->AddItem(next);
    contextMenu->AddItem(MenuItemData::Separator());
    contextMenu->AddItem(MenuItemData::ActionWithShortcut(
            slideshowPlaying ? Tr("Pause the slideshow") : Tr("Start the slideshow"),
            SpaceTogglesSlideshow() ? "Space" : "",
            [this] { ToggleSlideshow(); }));
    contextMenu->AddItem(MenuItemData::Separator());
    MenuItemData saveAs = MenuItemData::ActionWithShortcut(Tr("Save as") + "\xE2\x80\xA6", "Ctrl+S",
                                                           [this] { ShowSaveDialog(); });
    saveAs.enabled = tools.save;
    contextMenu->AddItem(saveAs);

    std::vector<MenuItemData> display;
    MenuItemData full = MenuItemData::Checkbox(Tr("Full screen"), fullScreen,
                                               [this](bool on) { SetFullScreen(on); });
    full.shortcut = "F11";
    full.closesMenu = true;   // the screen changes under it
    display.push_back(full);
    if (tools.zoom) {
        display.push_back(MenuItemData::Separator());
        display.push_back(MenuItemData::ActionWithShortcut(Tr("Zoom In"), "+", [this] { ZoomIn(); }));
        display.push_back(MenuItemData::ActionWithShortcut(Tr("Zoom Out"), "-", [this] { ZoomOut(); }));
        display.push_back(MenuItemData::Action(Tr("Fit"), [this] { ZoomToFit(); }));
    }
    contextMenu->AddItem(MenuItemData::Submenu(Tr("Display"), display));

    contextMenu->OpenMenu(windowPoint, *win, settings);
}

void UltraCanvasMediaViewer::SetSlideshowIntervalSeconds(double sec) {
    slideshowIntervalSec = std::max(0.5, sec);
    if (slideshowPlaying) { PauseSlideshow(); slideshowPlaying = true; PlaySlideshow(); }
}

// ===== VIDEO PREVIEW =====

void UltraCanvasMediaViewer::StopVideoClipTimer() {
    // Whoever stops the clip decides the mute state itself (a new file, a mode
    // change, StopPlayback), so a finished clip's deferred un-mute is dropped
    // here rather than firing into the next source.
    videoClipUnmutePending = false;
    if (!videoClipTimer) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(videoClipTimer);
    videoClipTimer = 0;
}

void UltraCanvasMediaViewer::ApplyVideoPreviewToCurrent() {
    StopVideoClipTimer();
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (!videoPlayer) return;
    auto* vp = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
    auto player = vp->GetPlayer();
    if (!player || !player->IsLoaded()) return;
    switch (videoPreviewMode) {
        case VideoPreviewMode::Autoplay:
            player->SetMute(false);
            vp->Play();
            break;
        case VideoPreviewMode::PreviewClip: {
            // Album hover-preview style: a few seconds of muted playback,
            // then pause on the current frame (the transport bar stays live
            // for the user to continue watching).
            player->SetMute(true);
            vp->Seek(0.0);
            vp->Play();
            auto* app = UltraCanvasApplication::GetInstance();
            if (app) {
                unsigned ms = static_cast<unsigned>(
                        std::max(0.5f, videoPreviewClipSec) * 1000.0f);
                videoClipTimer = app->StartTimer(ms, false, [this](TimerId) {
                    videoClipTimer = 0;
#ifdef ULTRACANVAS_ENABLE_VIDEO
                    if (!videoPlayer) return;
                    auto* v = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
                    v->Pause();
                    // Stay muted, and un-mute on the user's own resume instead
                    // (see the onPlay hook). Un-muting here would let the sound
                    // out whenever the pause is deferred — a backend that is
                    // still settling a flushing seek applies the pause after
                    // the fact, and the clip would keep playing, now audibly.
                    videoClipUnmutePending = true;
#endif
                });
            }
            break;
        }
        case VideoPreviewMode::Still:
            // Stay paused and show the first frame. The load-time preroll is
            // not a reliable frame source on its own (its one emission can be
            // lost while the pipeline is still settling), so when no frame of
            // this source has been shown yet, request one explicitly: a paused
            // seek to 0 makes the sink re-preroll and deliver the frame — the
            // same mechanism that refreshes the surface on a paused scrub.
            player->SetMute(false);
            if (!vp->HasVideoFrame()) vp->Seek(0.0);
            break;
    }
#endif
}

void UltraCanvasMediaViewer::SetVideoPreviewMode(VideoPreviewMode mode) {
    if (mode == videoPreviewMode) return;
    videoPreviewMode = mode;
    // Apply to a currently shown video so the change is immediately visible.
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (videoPlayer && videoPlayer->IsVisible()) {
        if (mode == VideoPreviewMode::Still) {
            StopVideoClipTimer();
            auto* vp = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get());
            vp->Pause();
            if (auto p = vp->GetPlayer()) p->SetMute(false);
            // No frame shown yet (e.g. the mode changed right after a load):
            // a paused seek re-prerolls and delivers the still frame.
            if (!vp->HasVideoFrame()) vp->Seek(0.0);
        } else {
            ApplyVideoPreviewToCurrent();
        }
    }
#endif
}

void UltraCanvasMediaViewer::SetVideoPreviewClipSeconds(float seconds) {
    videoPreviewClipSec = std::max(0.5f, seconds);
}

void UltraCanvasMediaViewer::StopPlayback() {
    StopVideoClipTimer();
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (videoPlayer) static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get())->Stop();
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (audioPlayer) static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get())->Stop();
#endif
}

bool UltraCanvasMediaViewer::IsPlayingMedia() const {
#ifdef ULTRACANVAS_ENABLE_VIDEO
    if (activeKind == MediaKind::Video && videoPlayer) {
        auto player = static_cast<UltraCanvasVideoPlayerElement*>(videoPlayer.get())->GetPlayer();
        if (player && player->IsPlaying()) return true;
    }
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (activeKind == MediaKind::Audio && audioPlayer) {
        auto player = static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get())->GetPlayer();
        if (player && player->IsPlaying()) return true;
    }
#endif
    return false;
}

double UltraCanvasMediaViewer::GetSoundDuration() const {
#ifdef ULTRACANVAS_ENABLE_AUDIO
    if (activeKind == MediaKind::Audio && audioPlayer && audioOpened) {
        auto player = static_cast<UltraCanvasAudioPlayerElement*>(audioPlayer.get())->GetPlayer();
        if (player) return player->GetDuration();
    }
#endif
    return 0.0;
}

// ===== EVENTS =====

void UltraCanvasMediaViewer::HandleDroppedFiles(const std::vector<std::string>& files) {
    if (files.empty()) return;
    std::error_code ec;
    // A single dropped folder browses that folder; a single dropped file browses
    // the folder it lives in (so the arrow keys have somewhere to go) with that
    // file shown first. Several files are an explicit list (folders expanded).
    if (files.size() == 1 && fs::is_directory(files[0], ec)) {
        OpenFolder(files[0]);
        return;
    }
    if (files.size() == 1 && IsSupportedMedia(files[0])) {
        OpenFile(files[0]);
        return;
    }
    SetFiles(files, 0);
}

// ===========================================================================
// KEYBOARD
// ===========================================================================
// Two paths lead here. When the widget (or one of its toolbar controls) holds
// the focus the key event bubbles into OnEvent(). When the focus is nowhere —
// the common case right after the widget appears — or sits on a display view
// that ignores or swallows the browsing keys, the window key filter catches it
// before normal dispatch. Both end in HandleViewerKey().

std::string UltraCanvasMediaViewer::KeyFilterId() const {
    return GetIdentifier() + "_MediaViewerKeys";
}

bool UltraCanvasMediaViewer::IsEffectivelyVisible() const {
    if (!IsVisible()) return false;
    for (const UltraCanvasUIElement* e = GetParentContainer(); e; e = e->GetParentContainer()) {
        if (!e->IsVisible()) return false;
    }
    return true;
}

UltraCanvasUIElement* UltraCanvasMediaViewer::ActiveViewElement() const {
    switch (activeKind) {
        case MediaKind::Document: return pdfView.get();
        case MediaKind::Sheet:    return sheetView.get();
        case MediaKind::Model:    return modelView.get();
        case MediaKind::Text:     return noteShown ? noteView.get()
                                       : webShown  ? webView.get() : textView.get();
        case MediaKind::Book:     return bookView.get();
        case MediaKind::Font:     return fontView.get();
        case MediaKind::Vector:   return pluginView ? pluginView.get()
                                                    : vectorView.get();
        case MediaKind::Video:    return videoPlayer.get();
        case MediaKind::Audio:    return audioPlayer.get();
        case MediaKind::Image:
        default:                  return surface.get();
    }
}

bool UltraCanvasMediaViewer::IsInWebView(const UltraCanvasUIElement* element) const {
    // The page is built of many elements (labels, pictures, tables), any of
    // which a click can focus; they are all part of the one display view.
    for (const UltraCanvasUIElement* e = element; e && webView; e = e->GetParentContainer()) {
        if (e == webView.get()) return true;
    }
    return false;
}

bool UltraCanvasMediaViewer::IsDisplayView(const UltraCanvasUIElement* element) const {
    if (!element) return false;
    return element == surface.get()     || element == pdfView.get() ||
           element == sheetView.get()   || element == modelView.get() ||
           element == textView.get()    || element == bookView.get() ||
           element == noteView.get()    || IsInWebView(element) ||
           element == vectorView.get()  || element == pluginView.get() ||
           element == videoPlayer.get() || element == audioPlayer.get();
}

bool UltraCanvasMediaViewer::FocusForKeyboard() {
    return SetFocus(true);
}

void UltraCanvasMediaViewer::InstallKeyFilter() {
    auto* win = GetWindow();
    if (!win || keyFilterInstalled) return;
    keyFilterInstalled = true;
    // The same filter notes the user's input, for the idle forgetting of
    // Unlock's passwords; only keys are ever handled here.
    win->InstallEventFilter(KeyFilterId(),
            [this](const UCEvent& e) -> bool {
                lastActivity = std::chrono::steady_clock::now();
                return HandleFilteredKey(e);
            },
            { UCEventType::KeyDown, UCEventType::KeyUp, UCEventType::MouseDown, UCEventType::MouseMove,
              UCEventType::MouseWheel });
}

void UltraCanvasMediaViewer::RemoveKeyFilter() {
    if (!keyFilterInstalled) return;
    keyFilterInstalled = false;
    if (auto* win = GetWindow()) win->UnInstallWindowEventFilter(KeyFilterId());
}

void UltraCanvasMediaViewer::SetWindow(UltraCanvasWindowBase* win) {
    if (GetWindow() && GetWindow() != win) RemoveKeyFilter();
    UltraCanvasContainer::SetWindow(win);
    if (!win) return;
    InstallKeyFilter();
    // Claim the keyboard so the arrow keys browse straight away instead of only
    // after a click into the picture.
    if (grabFocusOnAttach) FocusForKeyboard();
}

UltraCanvasTextArea* UltraCanvasMediaViewer::SelectableTextAt(const Point2Di& windowPoint) const {
    const Point2Df p(static_cast<float>(windowPoint.x), static_cast<float>(windowPoint.y));
    auto under = [&](const std::shared_ptr<UltraCanvasUIElement>& e) -> UltraCanvasTextArea* {
        if (!e || !e->IsVisible()) return nullptr;
        for (const UltraCanvasUIElement* a = e->GetParentContainer(); a; a = a->GetParentContainer())
            if (!a->IsVisible()) return nullptr;
        return e->GetBoundsInWindow().Contains(p) ? static_cast<UltraCanvasTextArea*>(e.get()) : nullptr;
    };
    // The Details panel floats over the view, so it is asked first.
    if (IsDetailsVisible())
        if (auto* ta = under(detailsText)) return ta;
    if (activeKind != MediaKind::Text || webShown) return nullptr;
    return under(noteShown ? noteView : textView);
}

bool UltraCanvasMediaViewer::HandleTextCopyKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown || event.alt || event.shift) return false;
    const bool command = event.ctrl || event.meta;
    if (!command) return false;
    const bool copy = event.virtualKey == UCKeys::C ||
                      (event.ctrl && event.virtualKey == UCKeys::Insert);
    const bool all  = event.virtualKey == UCKeys::A;
    if (!copy && !all) return false;

    auto* details = IsDetailsVisible() && detailsText
        ? static_cast<UltraCanvasTextArea*>(detailsText.get()) : nullptr;
    UltraCanvasTextArea* shown = nullptr;
    if (activeKind == MediaKind::Text && !webShown) {
        UltraCanvasUIElement* e = noteShown ? noteView.get() : textView.get();
        if (e && e->IsVisible()) shown = static_cast<UltraCanvasTextArea*>(e);
    }

    if (copy) {
        for (UltraCanvasTextArea* ta : {details, shown}) {
            if (ta && ta->HasSelection()) {
                ta->CopySelection();
                return true;
            }
        }
        return false;
    }
    // Select All acts on the area the user last worked in, when it is still
    // on show; otherwise on the open Details panel, then the text view.
    UltraCanvasTextArea* target = nullptr;
    if (lastPressedText && (lastPressedText == details || lastPressedText == shown))
        target = lastPressedText;
    if (!target) target = details ? details : shown;
    if (!target) return false;
    target->SelectAll();
    return true;
}

bool UltraCanvasMediaViewer::HandleFilteredKey(const UCEvent& event) {
    if (event.type == UCEventType::MouseDown) {
        // A finger may be about to swipe: its neighbours are made ready, and
        // from now on with each file shown.
        if (event.fromTouch && !neighboursWanted) {
            neighboursWanted = true;
            PrepareNeighbours();
        }
        // A press in a display-only text area (to select, or to open its
        // Copy menu) brings the keyboard here, so the copy keys reach
        // HandleTextCopyKey. The press itself goes on to the area.
        if (!IsEffectivelyVisible()) return false;
        auto* win = GetWindow();
        if (!win || win->GetActivePopupElement()) return false;
        if (event.button != UCMouseButton::Left && event.button != UCMouseButton::Right) return false;
        UltraCanvasTextArea* text = SelectableTextAt(event.pointerWindow);
        if (text) {
            lastPressedText = text;
            if (!IsFocused()) FocusForKeyboard();
        }
        if (!IsOnDisplayArea(event.pointerWindow)) return false;
        // A click on the picture pauses a running slideshow, and that is all
        // it does: the image surface would otherwise take it for Next.
        if (event.button == UCMouseButton::Left) {
            if (!slideshowPlaying) return false;
            PauseSlideshow();
            SetPhoneBarsHidden(false);
            return true;
        }
        // The right button opens the viewer's menu, where the viewer has its
        // own controls (not in a host's preview pane) and the view under the
        // pointer has no menu of its own: the document view, the spreadsheet
        // and the text views keep theirs.
        if (!topBarsVisible && !fullScreen && !phoneBarsHidden) return false;
        if (text || activeKind == MediaKind::Document || activeKind == MediaKind::Sheet) return false;
        if (activeKind == MediaKind::Text && !webShown) return false;
        ShowContextMenu(event.pointerWindow);
        return true;
    }
    // The release of an Escape the viewer took on its way down.
    if (event.type == UCEventType::KeyUp)
        return event.virtualKey == UCKeys::Escape && HandleViewerKey(event);
    if (event.type != UCEventType::KeyDown) return false;
    if (!IsEffectivelyVisible()) return false;
    auto* win = GetWindow();
    if (!win) return false;
    // An open dropdown / menu owns the keyboard while it is up.
    if (win->GetActivePopupElement()) return false;

    UltraCanvasUIElement* focused = win->GetFocusedElement();
    // Step in only when the keyboard is unowned or held by one of the display
    // views. Toolbar buttons, sliders and the breadcrumb keep their own key
    // handling — their events bubble into OnEvent() instead.
    if (focused && focused != this && !IsDisplayView(focused)) return false;

    return HandleViewerKey(event);
}

bool UltraCanvasMediaViewer::HandleViewerKey(const UCEvent& event) {
    // Escape ends full screen, the slide show or the Details on its way
    // down; its release is the viewer's too, or a window that closes on
    // Escape (UltraCanvasMediaViewerWindow) would close as well.
    if (event.type == UCEventType::KeyUp) {
        if (event.virtualKey != UCKeys::Escape || !swallowEscapeRelease) return false;
        swallowEscapeRelease = false;
        return true;
    }
    const bool escape = event.type == UCEventType::KeyDown && event.virtualKey == UCKeys::Escape;
    // Only the viewer's own uses of Escape: a view that takes the key for
    // itself leaves the release to the host, as before.
    const bool ownEscape = escape && (presenting || fullScreen || IsDetailsVisible());
    const bool taken = HandleViewerKeyDown(event);
    if (escape) swallowEscapeRelease = ownEscape && taken;
    return taken;
}

bool UltraCanvasMediaViewer::HandleViewerKeyDown(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown) return false;

#ifdef ULTRACANVAS_PLUGIN_PDF
    // The slide show owns the keyboard: forward, back, first, last, out.
    if (presenting && pdfView) {
        auto* pv = static_cast<UltraCanvasPDFView*>(pdfView.get());
        switch (event.virtualKey) {
            case UCKeys::Escape: StopPresenting(); return true;
            case UCKeys::Space:
                // With a modifier it is somebody's shortcut (Super+Space is
                // the next keyboard layout), not the next slide.
                if (!event.ctrl && !event.alt && !event.meta) pv->GoToNextPage();
                return true;
            case UCKeys::Right: case UCKeys::Down: case UCKeys::PageDown:
            case UCKeys::Return: case UCKeys::N:
                pv->GoToNextPage();
                return true;
            case UCKeys::Left: case UCKeys::Up: case UCKeys::PageUp: case UCKeys::Backspace: case UCKeys::P:
                pv->GoToPrevPage();
                return true;
            case UCKeys::Home: pv->GoToFirstPage(); return true;
            case UCKeys::End: pv->GoToLastPage(); return true;
            default: return true;   // nothing else while presenting
        }
    }
    if (event.virtualKey == UCKeys::F5 && !event.ctrl && !event.alt && ShowingSlides()) {
        StartPresenting(event.shift);
        return true;
    }
#endif
    // F11: full screen, and back - while the viewer shows its own toolbar; a
    // host that hides it (a preview pane) keeps the key.
    if (event.virtualKey == UCKeys::F11 && !event.ctrl && !event.alt && !event.meta && !event.shift &&
        (topBarsVisible || fullScreen)) {
        ToggleFullScreen();
        return true;
    }
    // Ctrl+P (Cmd+P): Print - while the viewer shows its own toolbar; a host
    // that hides it (a preview pane) keeps the key for its own Print.
    if (event.virtualKey == UCKeys::P && (event.ctrl || event.meta) && !event.alt && !event.shift &&
        topBarsVisible) {
        Print();
        return true;
    }
    // Ctrl+S (Cmd+S): Save as, by the same rule.
    if (event.virtualKey == UCKeys::S && (event.ctrl || event.meta) && !event.alt && !event.shift &&
        topBarsVisible) {
        ShowSaveDialog();
        return true;
    }
    // O: a deck as its outline, or as its slides.
    if (event.virtualKey == UCKeys::O && !event.ctrl && !event.alt && !event.meta && !event.shift &&
        IsPresentationFile(GetCurrentPath()) && locked == MediaLock::NotLocked) {
        SetPresentationOutline(!presentationOutline);
        return true;
    }

    // Copy / Select All in the text the viewer shows.
    if (HandleTextCopyKey(event)) return true;

    // The open Details panel takes Escape and the scrolling keys; Left / Right
    // keep browsing, and the panel follows the file.
    if (IsDetailsVisible() && detailsText) {
        auto* dv = static_cast<UltraCanvasTextArea*>(detailsText.get());
        switch (event.virtualKey) {
            case UCKeys::Escape:   SetDetailsVisible(false); return true;
            case UCKeys::Up:       dv->ScrollUp(1);          return true;
            case UCKeys::Down:     dv->ScrollDown(1);        return true;
            case UCKeys::PageUp:   dv->ScrollUp(10);         return true;
            case UCKeys::PageDown: dv->ScrollDown(10);       return true;
            default: break;
        }
    }

    // Escape ends full screen (the Details, when open, close first).
    if (fullScreen && event.virtualKey == UCKeys::Escape) {
        SetFullScreen(false);
        return true;
    }

    // File browsing. Alt+Left / Alt+Right browse even while the active view
    // claims the bare arrows for itself (spreadsheet cell movement).
    const bool viewOwnsArrows = ActiveViewUsesArrowKeys();
    switch (event.virtualKey) {
        case UCKeys::Left:
            if (viewOwnsArrows && !event.alt) return false;
            Previous();
            return true;
        case UCKeys::Right:
            if (viewOwnsArrows && !event.alt) return false;
            Next();
            return true;
        case UCKeys::Space:
            // With a modifier it is somebody's shortcut (Super+Space is the
            // next keyboard layout).
            if (viewOwnsArrows || event.ctrl || event.alt || event.meta) return false;
            if (!SpaceTogglesSlideshow()) break;   // scrolls the page, below
            ToggleSlideshow();
            return true;
        default:
            break;
    }

    // A locked file: Enter does what the Unlock button does.
    if (IsLocked() && event.virtualKey == UCKeys::Return && !event.ctrl && !event.alt) {
        Unlock();
        return true;
    }

    // A rendered page scrolls by the same keys: the viewer keeps the
    // keyboard, so Left / Right still browse.
    if (activeKind == MediaKind::Text && webShown && webView) {
        auto* wv = static_cast<UltraCanvasWebView*>(webView.get());
        const int line = 40;
        const int page = std::max(line, static_cast<int>(wv->GetHeight()) - line);
        switch (event.virtualKey) {
            case UCKeys::Up:       wv->ScrollBy(-line);   return true;
            case UCKeys::Down:     wv->ScrollBy(line);    return true;
            case UCKeys::PageUp:   wv->ScrollBy(-page);   return true;
            case UCKeys::PageDown: wv->ScrollBy(page);    return true;
            case UCKeys::Space:    wv->ScrollBy(event.shift ? -page : page); return true;
            default: break;
        }
        return false;
    }

    // The text view (or a note in its place) is display-only, so scrolling
    // it is the widget's job.
    UltraCanvasUIElement* shownText = noteShown ? noteView.get() : textView.get();
    if (activeKind == MediaKind::Text && shownText) {
        auto* ta = static_cast<UltraCanvasTextArea*>(shownText);
        switch (event.virtualKey) {
            case UCKeys::Up:       ta->ScrollUp(1);     return true;
            case UCKeys::Down:     ta->ScrollDown(1);   return true;
            case UCKeys::PageUp:   ta->ScrollUp(10);    return true;
            case UCKeys::PageDown: ta->ScrollDown(10);  return true;
            default: break;
        }
        return false;
    }

    // Everything else belongs to the active view: image zoom / rotate on the
    // surface, page keys in the PDF view, cell movement in the spreadsheet. The
    // view handles those itself while it holds the focus; while the widget holds
    // it (the usual case now) they are forwarded.
    if (UltraCanvasUIElement* view = ActiveViewElement()) {
        if (!view->IsFocused()) return view->OnEvent(event);
    }
    return false;
}

bool UltraCanvasMediaViewer::OnEvent(const UCEvent& event) {
    if (event.type == UCEventType::Drop) {
        HandleDroppedFiles(event.droppedFiles);
        return true;
    }
    if (UltraCanvasContainer::OnEvent(event)) return true;

    return HandleViewerKey(event);
}

UCElementDescriptor MakeMediaViewerDescriptor() {
    UCElementDescriptor descriptor;
    descriptor.typeName = "media-viewer";
    descriptor.category = UCPluginCategory::Widget;
    descriptor.displayName = "Media Viewer";
    descriptor.description = "Pictures, video, audio, PDF, e-books, spreadsheets, 3D models, text, "
                             "web pages, mail and fonts, browsed in one view";
    descriptor.docPath = "Docs/UltraCanvas/UltraCanvasMediaViewer.md";
    descriptor.create = [](const std::string& id, int x, int y, int w, int h) {
        return std::static_pointer_cast<UltraCanvasUIElement>(CreateMediaViewer(id, x, y, w, h));
    };
    return descriptor;
}

void RegisterMediaViewerElement() {
    UltraCanvasElementRegistry::Register(MakeMediaViewerDescriptor());
}

} // namespace UltraCanvas
