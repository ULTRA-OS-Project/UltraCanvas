// Apps/UltraVideo/UltraVideoWindow.h
// The editor window (Docs/Research/UltraVideoDesignProposal.md §6.1): the
// app bar with the project's name and state, undo, redo and Export; the
// media bin, the viewer and the inspector in two split panes; under them the
// timeline dock with its toolbar and the UltraCanvasVideoTimeline element.
// The window owns the document, its undo history and the engine's worker:
// every edit - from the timeline, the inspector or the bin - goes through
// Edit(), which snapshots the document, applies the change, records it and
// shows the document again everywhere (the timeline model, the preview, the
// inspector, the app bar).
// Version: 0.12.0 - ShowThemeMenu: the eye's System / Light / Dark choice
// Version: 0.11.0 - DocumentFonts: the project's title fonts for the text bar's font list
// Version: 0.7.0 - the theme under the Own policy: the palette from the project's look or the desktop, the host's fonts
// Version: 0.10.0 - ColourTitle: the Clip panel's colour for the selected words of a title being typed
// Version: 0.9.0 - titles typed on the frame with the text bar (BeginTitleEdit ... CommitTitleEdit)
// Version: 0.8.1 - WrapToWidth for the bin notes; BeginBinDrag gone, a tile's press arms the drag
// Version: 0.8.0 - one carried drag for files, effect presets and title styles; a title dragged onto its lane
// Version: 0.7.0 - presets on overlay clips; Edit's merge key for a slider's drag
// Version: 0.6.0 - an effect preset dragged from its bin button onto a clip
// Version: 0.5.0 - OpenFiles: files handed over by a second start
// Version: 0.4.0
// Last Modified: 2026-11-11
// Author: UltraCanvas Framework
#pragma once

#include "UltraVideoDialogs.h"
#include "UltraVideoDocument.h"
#include "UltraVideoHistory.h"
#include "UltraVideoInspector.h"
#include "UltraVideoPreview.h"
#include "UltraVideoProxies.h"
#include "UltraVideoStory.h"
#include "UltraVideoTheme.h"
#include "UltraVideoViewer.h"

#include "UltraCanvasAlbum.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasProgressDialog.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasTextFormatBar.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimecodeField.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasVideoTimeline.h"
#include "UltraCanvasWindow.h"
#include "VideoFX/VideoFX.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraVideo {

class UltraVideoWindow {
public:
    explicit UltraVideoWindow(UltraCanvas::UltraCanvasApplication& app);
    ~UltraVideoWindow();

    // `paths`: a .ultravideo project to open, or media files to import into
    // a new project
    bool Create(const std::vector<std::string>& paths);
    void Show();
    // Files handed to the running window (a second start of UltraVideo): a
    // .ultravideo project among them is opened - after asking to save the
    // current project when it has changes - and the media files are imported
    // into the project that is open then, as dropping them on the window does
    void OpenFiles(const std::vector<std::string>& paths);

private:
    using Button = UltraCanvas::UltraCanvasButton;
    using Container = UltraCanvas::UltraCanvasContainer;
    using Label = UltraCanvas::UltraCanvasLabel;

    // building
    std::shared_ptr<Container> BuildAppBar();
    std::shared_ptr<UltraCanvas::UltraCanvasTabbedContainer> BuildMediaBin();
    std::shared_ptr<Container> BuildTimelineDock();
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> BuildTimelineToolbar();
    void ApplyPalette();        // the policy's theme again (the provider picks the palette), then the app's own looks
    void ApplyOwnLooks();       // the window's own surfaces and styles from the current palette

    // the document
    // `mergeKey`: a slider being dragged, whose edits fold into one undo step
    void Edit(const std::string& label, const std::function<void(Document&)>& edit, const std::string& mergeKey = "");
    void RefreshAll();                 // after any change of the document
    void RefreshAppBar();
    void RefreshBin();
    // The segments the viewer and the draft play: the engine's segments,
    // through the proxies when the project says so (the export never is)
    std::vector<VideoFX::VideoFXSegment> SegmentsToPlay() const;
    void ProxyDone(const std::string& clip, ProxyMaker::State state);
    void SetUseProxies(bool on);
    void RefreshTimeline();
    void RefreshInspector();
    void RefreshPreview();             // plan the timeline again in the engine
    void SetDocument(Document document);

    // files
    void NewProject();
    void OpenProject();
    bool OpenProjectFile(const std::string& path);   // false: not opened (the error was shown)
    bool SaveProject();
    bool SaveProjectAs();
    bool SaveTo(const std::string& path);
    void ImportMedia();
    void MakeStory();                  // the wizard, then the plan on the worker, then a new project
    void ImportFiles(const std::vector<std::string>& files, double at = -1.0);
    void AddMediaToTimeline(const std::string& path, double at = -1.0);
    // A drag the window carries from the bin to the timeline, one at a
    // time: a file from a tile (handed to the element's own drop path, so
    // its insertion marker, lane and time are the element's), an effect
    // preset from its button (onto a clip, ringed as the target) or a title
    // style from its button (onto the title lane, the element's marker
    // showing where). A tile's or a button's press arms its drag and the
    // pointer moving away starts it
    enum class DragKind { Nothing, File, Effect, Title };
    static void WrapToWidth(const std::shared_ptr<UltraCanvas::UltraCanvasLabel>& label);   // a bin note: wrapped, as tall as its text
    void ArmDrag(DragKind kind, const std::string& key);
    void StartDrag(DragKind kind, std::string key);
    void CarryDrag(const UltraCanvas::UCEvent& event, bool drop);
    void CancelDrag();
    void ConfirmThen(std::function<void()> then);   // asks to save first when dirty

    // playback and the playhead
    void SetPlayhead(double seconds, bool fromTimeline);
    void RequestFrame();
    void TogglePlay();
    void StopPlayback();
    // Playback with sound: a draft render of the whole timeline
    // (VideoFXExportSettings::Draft) in a temporary file, played by the
    // viewer's player element; rendered on the first Play after an edit,
    // frame by frame until it is ready
    void RenderDraft();
    void PollDraft();
    void StartDraftPlayback();
    void InvalidateDraft();
    void RemoveDraftFile(const std::string& path);
    void StepFrames(long long frames);
    void Tick();

    // the timeline toolbar
    void SetTool(UltraCanvas::TimelineTool tool);
    void RefreshToolbarLooks();
    void SplitAtPlayhead();
    void DeleteSelection();
    void AddMarker();
    void AddTitle(const std::string& styleKey, double at);
    void ApplyEffect(const std::string& presetKey);         // a bin preset on the selected main-track clip
    void ApplyEffectTo(const std::string& presetKey, const std::string& clipId);
    // Whose effects a clip id names - a main-track segment or an overlay clip - and its name
    EffectTarget EffectTargetOf(const std::string& clipId) const;
    std::string EffectClipName(EffectTarget target) const;
    std::string TitleLabel(const std::string& styleKey) const;   // a style's label, its key when unknown
    void AddOverlay(const std::string& path, double at);     // a file over the picture, on V2
    void ChooseOverlay(double at);                           // ... from a file dialog
    void AddSound(const std::string& path, double at, bool voiceOver);   // a file's sound on A2
    void ChooseSound(double at, bool voiceOver);             // ... from a file dialog
    // The export's audio clips for the document's sound lane, the draft's too
    void PutSounds(const Document& document, VideoFX::VideoFXExportSettings& settings) const;
    void RequestBeats();               // detect the first song's beats on the worker, once per song
    void ShowTimelineMenu(const std::string& trackId, double seconds, const std::string& clipId, int x, int y);
    void ShowThemeMenu();   // the eye: System, Light or Dark for UltraVideo alone
    void ShowBinMenu(size_t index, int x, int y);

    // export
    void Export();
    void StartExport(const ExportChoice& choice);
    void PollExport();

    bool OnKey(const UltraCanvas::UCEvent& event);
    bool TextHasFocus() const;

    // ----- titles typed on the frame -----
    // A double-click on a title in the viewer lays an UltraCanvasRichTextEdit
    // over it, at the picture's scale, in the title's font, colour, alignment
    // and spacing - drawn by the engine that draws the title itself
    // (UltraVideoTitles.h), so what is typed is what the video shows. The
    // title is left out of the frame meanwhile. The text bar over the viewer
    // (the framework's UltraCanvasTextFormatBar, as in ArtCreator and
    // UltraPaint) sets the font, size, bold, italic, underline,
    // strikethrough, alignment, line and letter spacing: of the selected
    // words, else of the whole title; with no title being typed, of the
    // selected title. Escape, Ctrl+Enter or a click outside puts the words in
    // the title as one undo step.
    void BuildTextBar();
    void ShowTextBar();          // while a title is selected or typed
    void SyncTextBar();
    // The fonts the project's titles use - the one being typed, every
    // title's and its words' own - for the font list's "In this document".
    std::vector<std::string> DocumentFonts() const;
    int TitleAtViewerPoint(const UltraCanvas::Point2Df& surfacePoint) const;
    void BeginTitleEdit(int titleIndex);
    void PlaceTitleEditor();
    void CommitTitleEdit();
    void RestyleTitleEditor();   // after the bar changed the title's base
    void ApplyTitleAttribute(UltraCanvas::TextFormatAttribute attribute, const UltraCanvas::TextFormat& format);
    // The Clip panel's colour for a title: the words selected in the title
    // being typed, or the whole title (its words' own colours go).
    bool ColourTitle(int title, uint32_t rgb);
    void Message(const std::string& text);

    UltraCanvas::UltraCanvasApplication& app_;
    Document document_;
    History history_;
    Preview preview_;
    ProxyMaker proxies_;               // the bin's videos as small stand-ins, made on the graphics hardware
    int proxiesMade_ = 0;              // since the queue last ran dry: for one message, not one per clip
    bool dark_ = true;
    const Palette* palette_ = &Tokens::Dark;
    bool built_ = false;                  // Create finished: the theme handler may restyle
    int themeHandler_ = 0;                // UltraCanvasTheme change handler

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    // app bar
    std::shared_ptr<Container> appBar_;
    std::shared_ptr<Label> title_, status_;
    std::shared_ptr<Button> undo_, redo_, open_, save_, import_, story_, theme_, export_;
    // panes
    std::shared_ptr<UltraCanvas::UltraCanvasSplitPane> columns_, rows_;
    std::shared_ptr<Container> binPanel_, viewerPane_, inspectorPane_, dock_;
    std::shared_ptr<UltraCanvas::UltraCanvasTabbedContainer> binTabs_, inspectorTabs_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> binSearch_;
    std::shared_ptr<UltraCanvas::UltraCanvasAlbum> binAlbum_, musicAlbum_;
    std::shared_ptr<Label> binEmpty_, titlesNote_, effectsNote_;
    std::vector<std::shared_ptr<Button>> titleButtons_, effectButtons_;
    std::vector<size_t> binRows_;      // album row -> media index
    std::vector<size_t> musicRows_;
    Viewer viewer_;
    Inspector inspector_;
    // dock
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> timelineBar_;
    std::shared_ptr<Button> toolSelect_, toolBlade_, toolTrim_, toolSlip_, split_, delete_, marker_, magnet_, snap_, beats_,
        zoomOut_, zoomIn_, zoomFit_;
    std::shared_ptr<UltraCanvas::UltraCanvasTimecodeField> playheadField_;
    std::shared_ptr<Label> lengthLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasSlider> zoom_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoTimeline> timeline_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;

    // playback
    UltraCanvas::TimerId timer_ = 0;
    bool playing_ = false;
    std::chrono::steady_clock::time_point playStarted_;
    double playFrom_ = 0.0;
    double lastRequested_ = -1.0;
    bool frameWanted_ = false;
    unsigned documentRevision_ = 1;    // bumped by every edit; a draft is for one revision
    std::unique_ptr<VideoFX::VideoFXExportJob> draftJob_;
    std::string draftPending_;         // the file the job writes
    std::string draftPath_;            // the finished draft, "" when none
    unsigned draftRevision_ = 0;       // the revision draftPath_ (or the job) renders
    bool draftPlaying_ = false;        // the player carries the playhead
    bool draftStarting_ = false;       // loaded, waiting for the player to be ready
    int draftStartTicks_ = 0;          // ticks waited for the player so far
    bool draftUnavailable_ = false;    // the player could not open a draft: no more are rendered
    int draftFiles_ = 0;
    void SweepOldDrafts();             // drafts of earlier runs left in the temp folder
    int messageTicks_ = 0;
    std::string selectedClip_;
    std::string editingTitle_;                 // the title typed on the frame; empty when none
    TitleSpan editingSpan_;                    // its look as the text bar sets it meanwhile
    std::shared_ptr<UltraCanvas::UltraCanvasTextFormatBar> textBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> titleHost_;      // over the frame surface
    std::shared_ptr<UltraCanvas::UltraCanvasRichTextEdit> titleEditor_;
    std::unique_ptr<UltraCanvas::IRenderContext> titleMeasure_;          // the lines' widths
    DragKind dragKind_ = DragKind::Nothing;   // the drag in flight
    std::string dragKey_;              // its file, preset key or style key
    std::string dragHover_;            // what it is over, so the status line changes only with it
    bool pointerDown_ = false;         // the mouse button is held (a keyboard press arms no drag)
    DragKind armedKind_ = DragKind::Nothing;   // the button held down, until the pointer moves away
    std::string armedKey_;
    UltraCanvas::Point2Di armedAt_;    // where it was pressed, window coordinates
    bool snapping_ = true;
    bool showBeats_ = false;
    std::map<std::string, std::vector<double>> songBeats_;   // per song path; empty = none found
    std::string beatsPending_;

    // export
    std::unique_ptr<VideoFX::VideoFXExportJob> job_;
    std::shared_ptr<UltraCanvas::UltraCanvasProgressDialog> progress_;
    std::string exportPath_;
};

} // namespace UltraVideo
