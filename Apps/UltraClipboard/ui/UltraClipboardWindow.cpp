// Apps/UltraClipboard/ui/UltraClipboardWindow.cpp
// UltraClipboard's main window. See UltraClipboardWindow.h.
// Version: 0.2.11 - the corners are the theme's
// Version: 0.2.10 - Save image as: its Settings show a preview of the file
// Version: 0.2.9 - after a Copy from the list the window stays, minimizes or closes
//                  (Settings, "After copying an entry"; CopyFromList)
// Version: 0.2.8 - a copied PowerPoint deck previews its slides, drawn on a worker
//                  (UltraCanvasPptxSlideRender); PageUp / PageDown turn them
// Version: 0.2.7 - the preview shows a copied spreadsheet in the viewer and a copied
//                  word-processing document as its first page, drawn on a worker
// Version: 0.2.6 - while the preview is open, the selected and the previewed row show their
//                  icons just left of it, not under it (SetCoveredFrom)
// Version: 0.2.5 - the look from the theme (UltraCanvasTheme roles): the bars, the
//                  list and its rows, the icon buttons, the filter, the status line
//                  and the preview frame follow a dark look, and a change while it
//                  runs (ApplyLook)
// Version: 0.2.4 - ... or which one transcribed a recording
// Version: 0.2.3 - Extract text says which UltraAI provider read a picture
// Version: 0.2.2 - every text through Tr (UltraLocalisation)
// Version: 0.2.1 - Extract text
// Version: 0.2.0 - SetKeepRunning: the window hides on close, Present shows
//                  it again, Quit in the More menu
// Version: 0.1.5
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraClipboardWindow.h"
#include "ClipboardDialogs.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardHistory.h"
#include "UltraCanvasClipboardHistoryView.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFilePreviews.h"
#include "UltraCanvasPptxSlideRender.h"
#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasLanguageDetect.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRichDocument.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasSyntaxTokenizer.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasAppSettings.h"
#include "UltraCanvasDebug.h"   // debugOutput
#include "UltraCanvasUtils.h"   // NormalizePath
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRACLIPBOARD_HAS_ULTRAAI
#include "UltraAITextRecognition.h"   // LastTextRecognitionProvider
#include "UltraAISpeechTranscription.h"   // LastSpeechTranscriptionProvider
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <string_view>

#ifndef ULTRACLIPBOARD_VERSION
#error "ULTRACLIPBOARD_VERSION must come from Docs/UltraClipboard/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace UltraClipboard {
namespace {

constexpr int kTickMs = 250;
constexpr int kMessageTicks = 12;    // 3 s
constexpr int kGenerationTicks = 4;  // the history changed elsewhere? once a second
constexpr int kPagePollMs = 50;      // how often the first page drawn on a worker is looked for
constexpr int kPageWidth = 1000;     // the box a document's first page is drawn into, in pixels:
constexpr int kPageHeight = 1414;    // an A4 page's shape, large enough to zoom into
constexpr int kSlideWidth = 1280;    // a deck's slides, in pixels (720 high at 16:9)
constexpr size_t kMaxSlides = 100;   // a longer deck previews its first hundred
constexpr int kPreviewDelayMs = 150; // the pointer rests on a thumbnail this long before the preview opens
constexpr float kPreviewShare = 0.6f;  // of the list's width, at its right
constexpr float kPreviewFrame = 12;    // the frame around the picture

// The window's own colours are the current theme's roles (ApplyLook): the
// bars and the preview frame on the ground, hairlines, muted ink for the
// status line, the accent for Undo.
const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }

// The filter segments, in order.
enum Filter { All, Texts, Images, Files, Links, Pinned };

ClipboardHistoryQuery QueryFor(int filter, const std::string& text) {
    ClipboardHistoryQuery query;
    query.text = text;
    switch (filter) {
        case Texts:
            query.kinds = {ClipboardEntryKind::Text, ClipboardEntryKind::Code, ClipboardEntryKind::RichText,
                           ClipboardEntryKind::Colour};
            break;
        case Images: query.kinds = {ClipboardEntryKind::Image}; break;
        case Files: query.kinds = {ClipboardEntryKind::Files}; break;
        case Links: query.kinds = {ClipboardEntryKind::Link}; break;
        case Pinned: query.pinnedOnly = true; break;
        default: break;
    }
    return query;
}

// A quiet icon button in a bar: no fill at rest, the theme's hover and
// pressed fills; the icon a mask in muted ink, ink under the pointer.
void StyleIconButton(UltraCanvasButton& button) {
    const ThemeRoles& r = Roles();
    ButtonStyle style = button.GetStyle();
    style.normalColor = Colors::Transparent;
    style.hoverColor = r.hover;
    style.pressedColor = r.pressed;
    style.borderColor = Colors::Transparent;
    style.cornerRadius = ThemeRadius::Control;
    style.useIconAsMask = true;
    // A mask icon takes the text colour.
    style.normalTextColor = r.inkMuted;
    style.hoverTextColor = r.ink;
    style.pressedTextColor = r.ink;
    button.SetStyle(style);
}

// The filter: flat segments, ink at rest, the accent for the chosen one.
SegmentedControlStyle KindStyle() {
    const ThemeRoles& r = Roles();
    SegmentedControlStyle style = SegmentedControlStyle::Flat();
    style.normalTextColor = r.ink;
    style.hoverColor = r.hover;
    style.selectedColor = r.accent;
    style.selectedTextColor = r.onAccent;
    style.paddingHorizontal = 14;
    style.cornerRadius = 15;
    style.fontSize = 10;
    return style;
}

std::shared_ptr<UltraCanvasButton> IconButton(const std::string& id, const std::string& icon,
                                              const std::string& tooltip) {
    auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, 34, 34, "");
    StyleIconButton(*button);
    button->SetIcon(GetResourcesDir() + "media/icons/clipboard/" + icon);
    button->SetIconSize(18, 18);
    button->SetTooltip(tooltip);
    button->layoutItem.SetFlexShrink(0);
    return button;
}

std::string KeptFor(int days) {
    if (days % 365 == 0) return TrN("{n} year", "{n} years", days / 365);
    return TrN("{n} day", "{n} days", days);
}

// Where an image waits for UltraPaint: a folder only this user can enter -
// the session's runtime folder on Linux, the per-user temporary folder on
// Windows and macOS, and in a /tmp shared with other users a folder of a
// random name this process made itself.
std::filesystem::path ImageHandOffFolder() {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path folder;
    if (const std::string runtime = GetEnvUtf8("XDG_RUNTIME_DIR"); !runtime.empty()) {
        folder = PathFromUtf8(runtime) / "UltraClipboard";
        fs::create_directories(folder, ec);
    } else {
#if defined(_WIN32) || defined(__APPLE__)
        folder = fs::temp_directory_path(ec) / "UltraClipboard";
        fs::create_directories(folder, ec);
#else
        std::random_device random;
        char name[32];
        std::snprintf(name, sizeof(name), "UltraClipboard-%08x%08x", random(), random());
        folder = fs::temp_directory_path(ec) / PathFromUtf8(name);
        if (!fs::create_directory(folder, ec)) return {};
#endif
    }
    fs::permissions(folder, fs::perms::owner_all, fs::perm_options::replace, ec);
    return fs::is_directory(folder, ec) ? folder : fs::path();
}

#ifdef CAIRO_HAS_PNG_FUNCTIONS
cairo_status_t AppendPng(void* closure, const unsigned char* data, unsigned int length) {
    auto* out = static_cast<std::vector<uint8_t>*>(closure);
    out->insert(out->end(), data, data + length);
    return CAIRO_STATUS_SUCCESS;
}
#endif

// A word-processing document the preview shows as its first page, or a deck
// it shows as its slides: the viewer has no view of its own for either.
bool IsPageDocument(const std::string& path) {
    if (IsPptxExtension(path)) return true;
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return (extension == ".odt" || extension == ".docx" || extension == ".doc") && CanRenderFileThumbnail(path);
}

// A pixmap as a PNG file; false when it could not be written.
bool WritePng(const std::shared_ptr<UCPixmap>& pixmap, const std::filesystem::path& file) {
    if (!pixmap || !pixmap->GetSurface()) return false;
    std::vector<uint8_t> png;
#ifdef CAIRO_HAS_PNG_FUNCTIONS
    cairo_surface_flush(pixmap->GetSurface());
    if (cairo_surface_write_to_png_stream(pixmap->GetSurface(), AppendPng, &png) != CAIRO_STATUS_SUCCESS)
        return false;
#else
    return false;   // a cairo without PNG: no picture to show
#endif
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    out.close();
    return static_cast<bool>(out);
}


// On a worker: a word-processing document's first page, or a deck's slides,
// as PNGs in `folder`, under the document's name. The result names the
// document and its time, and no pictures when it could not be drawn.
UltraClipboardWindow::PagePicture DrawPages(UltraClipboardWindow::PagePicture job, std::filesystem::path folder) {
    namespace fs = std::filesystem;
    job.pictures.clear();
    const std::string name = PathToUtf8(PathFromUtf8(job.source).filename());
    if (IsPptxExtension(job.source)) {
        PptxPresentation deck;
        std::string error;
        if (!ReadPptxPresentation(job.source, deck, error, "", true)) return job;   // a protected deck too
        const size_t count = std::min(deck.slides.size(), kMaxSlides);
        for (size_t i = 0; i < count; ++i) {
            const std::shared_ptr<UCPixmap> slide = RenderPptxSlide(deck, i, kSlideWidth);
            const fs::path file = folder / PathFromUtf8(name + " - " + std::to_string(i + 1) + ".png");
            if (!WritePng(slide, file)) continue;
            if (job.pictures.empty()) {
                job.width = slide->GetRawWidth();
                job.height = slide->GetRawHeight();
            }
            job.pictures.push_back(file);
        }
        return job;
    }
    FileThumbnailRequest request;
    request.width = kPageWidth;
    request.height = kPageHeight;
    const std::shared_ptr<UCPixmap> page = RenderFileThumbnailFromProvider(job.source, request);
    const fs::path file = folder / PathFromUtf8(name + ".png");
    if (!WritePng(page, file)) return job;
    job.pictures.push_back(file);
    job.width = page->GetRawWidth();
    job.height = page->GetRawHeight();
    return job;
}

// A file name from an entry's title: its first line, without the characters
// a file name cannot hold on some system, at most 60 bytes (not cutting a
// character in two); `fallback` when nothing is left.
std::string FileNameFromTitle(const std::string& title, const std::string& fallback) {
    std::string name;
    for (const char c : title.substr(0, title.find('\n'))) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos) name += ' ';
        else name += c;
    }
    if (name.size() > 60) {
        size_t cut = 60;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name.resize(cut);
    }
    const size_t first = name.find_first_not_of(" .");
    if (first == std::string::npos) return fallback;
    name = name.substr(first, name.find_last_not_of(" .") - first + 1);
    return name.empty() ? fallback : name;
}

// The extension of a path, lower case, without the dot.
std::string LowerExtension(const std::string& path) {
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    if (!extension.empty() && extension[0] == '.') extension.erase(0, 1);
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

bool WriteWholeFile(const std::string& path, const void* data, size_t size) {
    std::FILE* file = OpenFileUtf8(path, "wb");
    if (!file) return false;
    const bool written = size == 0 || std::fwrite(data, 1, size, file) == size;
    return std::fclose(file) == 0 && written;
}

// The paths of a Files entry, from its files format ("copy" or "cut", then
// one path per line); `cut` says which.
std::vector<std::string> CopiedPaths(const ClipboardSnapshot& content, bool& cut) {
    std::vector<std::string> paths;
    cut = false;
    const ClipboardFormat* files = content.Find(ClipboardMime::Files);
    if (!files) return paths;
    const std::string text(files->data.begin(), files->data.end());
    size_t start = 0;
    bool first = true;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) cut = line == "cut";
        else if (!line.empty()) paths.push_back(line);
        first = false;
        start = end + 1;
    }
    return paths;
}

// The extension a file of `language` (a DetectLanguageFromContent name) is
// saved with - the first the syntax highlighter registers for it, "py" for
// Python, "md" for Markdown; "" for none.
std::string LanguageFileExtension(const std::string& language) {
    if (language.empty()) return "";
    static const SyntaxTokenizer tokenizer;
    for (const auto& [name, extensions] : tokenizer.GetLanguageExtensions()) {
        if (name != language || extensions.empty()) continue;
        std::string extension = extensions.front();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return extension;
    }
    return "";
}

} // namespace

UltraClipboardWindow::UltraClipboardWindow(UltraCanvasApplication& app) : app_(app) {}

UltraClipboardWindow::~UltraClipboardWindow() {
    tray_.Hide();   // its callbacks reach this window
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    if (timer_) app_.StopTimer(timer_);
    if (previewTimer_) app_.StopTimer(previewTimer_);
    if (previewViewer_) previewViewer_->CloseFile();
    // The images written for the viewer are this window's; the folder stays
    // (the UltraPaint hand-off shares it).
    std::error_code ec;
    for (const auto& [id, file] : previewFiles_) std::filesystem::remove(PathFromUtf8(file), ec);
    if (pageTimer_) app_.StopTimer(pageTimer_);
    if (pageRendering_.valid()) pageRendering_.wait();   // the worker writes into the folder below
    for (const auto& [id, page] : pagePictures_) {
        if (!page.pictures.empty()) std::filesystem::remove_all(page.pictures.front().parent_path(), ec);
    }
    if (recorder_) recorder_->Detach();
    // A removal not undone is final now.
    if (history_ && history_->IsOpen()) history_->Prune();
}

bool UltraClipboardWindow::Create(const std::string& search, int64_t editId) {
    history_ = std::make_unique<UltraCanvasClipboardHistory>();
    std::string openError;
    if (!history_->Open()) {
        openError = history_->GetLastError();
        history_.reset();
    }

    WindowConfig config;
    config.title = std::string("UltraClipboard ") + ULTRACLIPBOARD_VERSION;
    config.width = 1000;
    config.height = 720;
    config.minWidth = 640;
    config.minHeight = 400;
    config.backgroundColor = Roles().ground;
    window_ = CreateWindow(config);
    if (!window_) return false;

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(Roles().ground);
    window->AddChild(BuildToolbar());

    model_ = std::make_shared<ClipboardHistoryListModel>();
    list_ = std::make_shared<UltraCanvasListView>("ucb.list");
    list_->SetModel(model_);
    StyleList(history_ && history_->GetPolicy().iconSide == ClipboardIconSide::Left);
    list_->SetVariableRowHeights(true);
    list_->SetBorders(0);
    list_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    list_->onCellHovered = [this](int row, int, const Point2Di& at) {
        if (rows_->SetHover(row, at)) list_->RequestRedraw();
        OnCellHovered(row, at);
    };
    list_->onCellClicked = [this](int row, int, const Point2Di& at) {
        const ClipboardHistoryEntry* entry = model_->GetEntry(row);
        if (!entry) return;
        const int64_t id = entry->id;
        switch (rows_->ActionAt(row, at)) {
            case ClipboardRowAction::Copy: CopyFromList(id); break;
            case ClipboardRowAction::Edit: EditEntry(id); break;
            case ClipboardRowAction::SaveAs: SaveEntryAs(id); break;
            case ClipboardRowAction::Delete: DeleteEntry(id); break;
            default: break;
        }
    };
    list_->onItemDoubleClicked = [this](int row) {
        if (const ClipboardHistoryEntry* entry = model_->GetEntry(row)) CopyFromList(entry->id);
    };
    list_->onSelectionChanged = [this](const std::vector<int>& selected) {
        // A header is not something to choose: go to the entry under it.
        if (selected.size() == 1 && !model_->GetEntry(selected[0])) {
            const int next = model_->EntryRowFrom(selected[0], 1);
            if (next >= 0) SelectRow(next);
        }
    };
    list_->onContextMenu = [this](int row, const UCEvent& event) { ShowRowMenu(row, event); };
    // Over an action: its name and key; elsewhere the model's text of the entry.
    list_->tooltipProvider = [this](int row, int) -> std::string {
        return ClipboardHistoryRowDelegate::ActionTooltip(rows_->GetHoverAction(row));
    };
    window->AddChild(list_);
    window->AddChild(BuildStatusBar());
    // Last, so it is drawn over the list and takes the pointer before it.
    window->AddChild(BuildPreview());

    window->InstallEventFilter("ultraclipboard-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown});
    window->InstallEventFilter("ultraclipboard-pointer",
                               [this](const UCEvent& event) { return OnPointerMoved(event); },
                               {UCEventType::MouseMove});
    window->onWindowClosing = [this]() {
        if (keepRunning_) {
            // In the background: the window goes, the program and its
            // history stay for the next start.
            window_->Hide();
            shown_ = false;
            return false;
        }
        app_.RequestExit();
        return true;
    };

    // A dark look, or one chosen while the window is open: the colours set
    // here by hand follow it.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    ApplyTrayIcon();

    if (!history_) {
        // Shown, not hidden: an empty list would say "nothing copied".
        status_->SetText(TrF("The clipboard history could not be opened: {0}", openError));
        statusIsError_ = true;
        status_->SetTextColor(Roles().danger);
        search_->SetDisabled(true);
        kinds_->SetDisabled(true);
        recording_->SetDisabled(true);
        return true;
    }

    // Records while no desktop does (the desktop's recorder outranks this one).
    recorder_ = std::make_unique<UltraCanvasClipboardRecorder>();
    recorder_->onRecorded = [this](int64_t, ClipboardRecordResult result) {
        if (result == ClipboardRecordResult::Recorded || result == ClipboardRecordResult::MovedToTop) Reload();
    };
    if (auto* clipboard = GetClipboard()) recorder_->Attach(history_.get(), clipboard, "ultraclipboard", 0);

    generation_ = history_->GetGeneration();
    search_->SetText(search);
    pendingEdit_ = editId;
    Reload();
    timer_ = app_.StartTimer(kTickMs, true, [this](TimerId) { Tick(); });
    return true;
}

void UltraClipboardWindow::Show() {
    if (!window_) return;
    window_->Show();
    shown_ = true;
    search_->SetFocus(true);
    if (pendingEdit_ != 0) {
        // Once the window is on the screen, so the dialog has a parent to sit on.
        app_.StartTimer(100, false, [this](TimerId) {
            const int64_t id = pendingEdit_;
            pendingEdit_ = 0;
            SelectRow(model_->FindRow(id));
            EditEntry(id);
        });
    }
}

void UltraClipboardWindow::Present(const std::string& search, int64_t editId) {
    if (!window_) return;
    if (!shown_) {
        // Started in the background, or closed since: on the screen again,
        // with what the history holds now.
        Reload();
        Show();
    }
    if (window_->IsMinimized()) window_->Restore();
    // A dialog that is open keeps what is typed in it: it comes forward, and
    // the request waits for the user to finish there.
    const auto dialogs = UltraCanvasDialogManager::GetActiveDialogs();
    if (!dialogs.empty()) {
        // The window follows its dialog to the virtual desktop in view.
        window_->MoveToCurrentDesktop();
        dialogs.back()->RaiseAndFocus();
        return;
    }
    window_->RaiseAndFocus();
    if (!history_) return;
    if (!search.empty()) {
        // The panel searched every kind; setting the text from here does not
        // reach onTextChanged, so the list is filtered again here.
        kinds_->SetSelectedIndex(All);
        search_->SetText(search);
        search_->SetFocus(true);
        Reload();
    }
    if (editId != 0) {
        // The entry being edited is shown behind the dialog, whatever the
        // window was filtered by.
        if (model_->FindRow(editId) < 0) {
            kinds_->SetSelectedIndex(All);
            search_->SetText("");
            Reload();
        }
        SelectRow(model_->FindRow(editId));
        EditEntry(editId);
    }
}

std::shared_ptr<UltraCanvasContainer> UltraClipboardWindow::BuildToolbar() {
    auto toolbar = std::make_shared<UltraCanvasContainer>("ucb.toolbar");
    toolbar->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    toolbar->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    toolbar->SetPadding(12, 16, 10, 16);
    toolbar->SetBackgroundColor(Roles().ground);
    toolbar->SetBorderBottom(1, Roles().line);
    toolbar_ = toolbar;

    // The search, the recording switch, settings and the rest.
    auto top = std::make_shared<UltraCanvasContainer>("ucb.top");
    top->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    top->layoutItem.SetFlexShrink(0);
    search_ = CreateTextInput("ucb.search", 0, 0, 240, 34);
    search_->SetPlaceholder(Tr("Search clipboard history   (Ctrl+F)"));
    search_->SetShowPlaceholderAlways(true);
    TextInputStyle searchStyle = search_->GetStyle();
    searchStyle.borderRadius = static_cast<int>(ThemeRadius::Control);
    searchStyle.paddingLeft = 10;
    search_->SetStyle(searchStyle);
    search_->SetFollowTheme(true);   // the theme's colours over this shape, now and on a change
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    search_->onTextChanged = [this](const std::string&) { Reload(); };
    top->AddChild(search_);

    const bool paused = history_ ? history_->GetPolicy().recordingPaused : false;
    recording_ = UltraCanvasSwitch::Create("ucb.recording", 0, 0, Tr("Recording"), !paused);
    recording_->SetTooltip(Tr("Record what is copied. Off: copies are not kept until it is on again."));
    recording_->layoutItem.SetFlexShrink(0);
    recording_->onStateChanged = [this](CheckedState, CheckedState now) {
        if (!updatingRecording_) SetRecording(now == CheckedState::Checked);
    };
    top->AddChild(recording_);

    settingsButton_ = IconButton("ucb.settings", "settings.svg", Tr("Settings"));
    settingsButton_->SetOnClick([this]() { OpenSettings(); });
    top->AddChild(settingsButton_);
    // An icon, not a "⋯" glyph: the UI font (Ubuntu) has none, and the
    // fallback font left it as a missing-glyph box on Windows.
    moreButton_ = IconButton("ucb.more", "more.svg", Tr("More"));
    moreButton_->SetOnClick([this]() { ShowMoreMenu(); });
    top->AddChild(moreButton_);
    toolbar->AddChild(top);

    // What to list.
    kinds_ = CreateSegmentedControl("ucb.kinds", 0, 0, 420, 30);
    for (const std::string& name : {Tr("All"), Tr("Text"), Tr("Images"), Tr("Files"), Tr("Links"), Tr("Pinned")})
        kinds_->AddSegment(name);
    kinds_->SetWidthMode(SegmentWidthMode::FitContent);
    kinds_->SetStyle(KindStyle());
    kinds_->SetSelectedIndex(All);
    kinds_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
    kinds_->onSegmentSelected = [this](int) { Reload(); };
    toolbar->AddChild(kinds_);
    return toolbar;
}

// The list and its rows from the theme: the row delegate's colours are fixed
// when it is made, so a change of look makes a new one with the same shape.
void UltraClipboardWindow::StyleList(bool actionsLeftOfText) {
    ClipboardRowStyle rowStyle = ClipboardRowStyle::FromTheme(UltraCanvasTheme::Current(), ClipboardRowStyle::Light());
    rowStyle.saveAction = true;
    rowStyle.actionsLeftOfText = actionsLeftOfText;
    rows_ = std::make_shared<ClipboardHistoryRowDelegate>(rowStyle);
    ListViewStyle listStyle = ListViewStyle::FromTheme(UltraCanvasTheme::Current(), list_->GetStyle());
    listStyle.backgroundColor = rowStyle.listBackground;
    listStyle.selectionBackgroundColor = rowStyle.selectionBackground;
    listStyle.hoverBackgroundColor = rowStyle.hoverBackground;
    list_->SetStyle(listStyle);
    list_->SetDelegate(rows_);
}

// Undo: a text button in the accent, the soft accent under the pointer.
void UltraClipboardWindow::StyleUndo() {
    const ThemeRoles& r = Roles();
    ButtonStyle undoStyle = undo_->GetStyle();
    undoStyle.normalColor = Colors::Transparent;
    undoStyle.hoverColor = r.accentSoft;
    undoStyle.pressedColor = r.pressed;
    undoStyle.normalTextColor = r.accent;
    undoStyle.hoverTextColor = r.accent;
    undoStyle.pressedTextColor = r.accent;
    undoStyle.borderColor = Colors::Transparent;
    undoStyle.cornerRadius = ThemeRadius::Control;
    undoStyle.fontSize = 9;
    undo_->SetStyle(undoStyle);
}

// Every colour this window sets by hand, again from the current theme.
void UltraClipboardWindow::ApplyLook() {
    if (!window_) return;
    const ThemeRoles& r = Roles();
    window_->SetBackgroundColor(r.ground);
    for (auto* bar : {toolbar_.get(), statusBar_.get(), preview_.get()})
        if (bar) bar->SetBackgroundColor(r.ground);
    if (toolbar_) toolbar_->SetBorderBottom(1, r.line);
    if (statusBar_) statusBar_->SetBorderTop(1, r.line);
    if (preview_) preview_->SetBorders(1, r.line);
    if (settingsButton_) StyleIconButton(*settingsButton_);
    if (moreButton_) StyleIconButton(*moreButton_);
    if (kinds_) kinds_->SetStyle(KindStyle());
    if (status_) status_->SetTextColor(statusIsError_ ? r.danger : r.inkMuted);
    if (message_) message_->SetTextColor(r.ink);
    if (hint_) hint_->SetTextColor(r.inkMuted);
    if (undo_) StyleUndo();
    if (list_ && rows_) {
        // A fresh delegate: the "copied" check of the last copy starts over.
        StyleList(rows_->Style().actionsLeftOfText);
        list_->RequestRedraw();
    }
    window_->RequestRedraw();
}

std::shared_ptr<UltraCanvasContainer> UltraClipboardWindow::BuildStatusBar() {
    auto bar = std::make_shared<UltraCanvasContainer>("ucb.status");
    bar->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    bar->SetPadding(5, 16, 5, 16);
    bar->SetBackgroundColor(Roles().ground);
    bar->SetBorderTop(1, Roles().line);
    statusBar_ = bar;

    status_ = CreateLabel("ucb.stats", 0, 0, 200, 24, "");
    status_->SetFontSize(9);
    status_->SetTextColor(Roles().inkMuted);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bar->AddChild(status_);
    message_ = CreateLabel("ucb.message", 0, 0, 220, 24, "");
    message_->SetFontSize(9);
    message_->SetTextColor(Roles().ink);
    message_->SetAlignment(TextAlignment::Right);
    message_->layoutItem.SetFlexShrink(1);
    bar->AddChild(message_);
    undo_ = std::make_shared<UltraCanvasButton>("ucb.undo", 0, 0, 60, 24, Tr("Undo"));
    StyleUndo();
    undo_->SetTooltip(Tr("Undo  Ctrl+Z"));
    undo_->SetVisible(false);
    undo_->layoutItem.SetFlexShrink(0);
    undo_->SetOnClick([this]() { Undo(); });
    bar->AddChild(undo_);
    hint_ = CreateLabel("ucb.hint", 0, 0, 200, 24, Tr("Super+V opens the quick panel"));
    hint_->SetFontSize(9);
    hint_->SetTextColor(Roles().inkMuted);
    hint_->SetAlignment(TextAlignment::Right);
    hint_->layoutItem.SetFlexShrink(0);
    bar->AddChild(hint_);
    return bar;
}

void UltraClipboardWindow::Reload() {
    if (!history_ || !model_) return;
    // The rows are about to move; a preview belongs to the row under the pointer.
    HidePreview();
    const ClipboardHistoryEntry* before = SelectedEntry();
    const int64_t selected = before ? before->id : 0;
    const std::string text = search_->GetText();
    model_->SetEntries(history_->List(QueryFor(kinds_->GetSelectedIndex(), text)),
                       ClipboardHistoryListModel::Sections::ByDay);
    const ClipboardHistoryPolicy policy = history_->GetPolicy();
    updatingRecording_ = true;
    const bool recordingNow = !policy.recordingPaused;
    if (recording_->IsChecked() != recordingNow) recording_->SetChecked(recordingNow);
    updatingRecording_ = false;
    UpdateTrayIcon();   // the desktop may have paused it
    if (const bool left = policy.iconSide == ClipboardIconSide::Left; left != rows_->Style().actionsLeftOfText) {
        rows_->SetActionsLeftOfText(left);
        list_->RequestRedraw();
    }
    if (policy.previewStyle != previewStyle_) {
        previewStyle_ = policy.previewStyle;
        ApplyPreviewStyle();
    }
    UpdateStatus();
    if (model_->GetEntryCount() == 0) {
        list_->ResetSelection();
        list_->RequestRedraw();
        return;
    }
    // A copy made since the last reload (here, in another program, by the
    // desktop's recorder): chosen, and the list back at its top to show it.
    int64_t newestAt = 0, newestId = 0;
    for (int r = 0; r < model_->GetRowCount(); ++r) {
        if (const ClipboardHistoryEntry* entry = model_->GetEntry(r); entry && entry->lastUsedAt > newestAt) {
            newestAt = entry->lastUsedAt;
            newestId = entry->id;
        }
    }
    const bool newCopy = newestSeenAt_ != 0 && newestAt > newestSeenAt_;
    newestSeenAt_ = std::max(newestSeenAt_, newestAt);
    if (newCopy) {
        const int row = model_->FindRow(newestId);
        list_->GetSelection()->Select(row);
        list_->ScrollToRow(0);
        list_->EnsureRowVisible(row);   // below many pinned entries
        list_->RequestRedraw();
        return;
    }
    int row = selected ? model_->FindRow(selected) : -1;
    if (row < 0) row = model_->EntryRowFrom(0, 1);
    SelectRow(row);
}

// "126 entries · 18.2 MB · kept for 30 days · pinned entries never expire",
// or what the list is empty of.
void UltraClipboardWindow::UpdateStatus() {
    if (!history_ || !status_) return;
    const ClipboardHistoryStats stats = history_->GetStats();
    const ClipboardHistoryPolicy policy = history_->GetPolicy();
    std::string text;
    if (model_->GetEntryCount() == 0) {
        if (!search_->GetText().empty()) text = TrF("Nothing found for \xE2\x80\x9C{0}\xE2\x80\x9D", search_->GetText()) + " \xC2\xB7 ";
        else if (kinds_->GetSelectedIndex() != All && stats.entries > 0) text = Tr("None of these") + " \xC2\xB7 ";
        else if (stats.entries == 0) text = Tr("Nothing copied yet: what you copy appears here") + " \xC2\xB7 ";
    } else if (!search_->GetText().empty() || kinds_->GetSelectedIndex() != All) {
        text = TrN("{n} match", "{n} matches", static_cast<long long>(model_->GetEntryCount())) + " \xC2\xB7 ";
    }
    if (policy.recordingPaused) text += Tr("Recording is paused") + " \xC2\xB7 ";
    text += TrN("{n} entry", "{n} entries", static_cast<long long>(stats.entries)) + " \xC2\xB7 " +
            FormatClipboardSize(stats.bytes) + " \xC2\xB7 " + TrF("kept for {0}", KeptFor(policy.maxAgeDays)) + " \xC2\xB7 " +
            Tr("pinned entries never expire");
    status_->SetText(text);
}

void UltraClipboardWindow::Tick() {
    if (recorder_) recorder_->Tick();
    if (history_ && ++generationTicks_ >= kGenerationTicks) {
        generationTicks_ = 0;
        const uint64_t generation = history_->GetGeneration();
        if (generation != generation_) {
            generation_ = generation;
            Reload();
        }
    }
    // The Copy glyph's check, while it lasts.
    const bool copied = rows_ && rows_->IsShowingCopied();
    if (copied || copiedShowing_) list_->RequestRedraw();
    copiedShowing_ = copied;
    // The list lost the pointer and no move followed: it left the window.
    if (previewLeaveCheck_) {
        previewLeaveCheck_ = false;
        if (previewId_ != 0 && preview_ && !preview_->GetBoundsInWindow().Contains(pointer_)) HidePreview();
    }
    // The window was resized under an open preview: it keeps its share of the list.
    if (previewId_ != 0 && list_) {
        const Rect2Df bounds = list_->GetBoundsInWindow();
        if (bounds.x != previewListBounds_.x || bounds.y != previewListBounds_.y ||
            bounds.width != previewListBounds_.width || bounds.height != previewListBounds_.height) {
            PlacePreview();
        }
    }
    if (extracting_.valid() && extracting_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        FinishExtractText();
    if (messageTicks_ > 0 && --messageTicks_ == 0) message_->SetText("");
    if (undoTicks_ > 0 && --undoTicks_ == 0) {
        removedId_ = 0;
        undo_->SetVisible(false);
        message_->SetText("");
    }
}

bool UltraClipboardWindow::OnKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown || !history_) return false;
    // An open menu takes its own keys (a dialog is a window of its own).
    if (event.targetElement && event.targetElement->IsPopupElement()) return false;
    const bool searching = search_ && !search_->GetText().empty();
    auto chosen = [this]() -> int64_t {
        const ClipboardHistoryEntry* entry = SelectedEntry();
        return entry ? entry->id : 0;
    };
    auto letter = [&event](char c) {
        return event.ctrl && (event.character == c || event.character == c - 'a' + 'A' ||
                              event.virtualKey == static_cast<UCKeys>(UCKeys::A + (c - 'a')));
    };
    if (keepRunning_ && letter('q')) {
        app_.RequestExit();
        return true;
    }
    switch (event.virtualKey) {
        case UCKeys::Escape:
            if (previewId_ != 0) {
                HidePreview();
                return true;
            }
            if (!searching) return false;
            search_->SetText("");
            return true;
        case UCKeys::PageUp:
        case UCKeys::PageDown:
            // An open preview of several pictures (a deck's slides) turns them.
            if (previewId_ == 0 || !previewViewer_) return false;
            if (event.virtualKey == UCKeys::PageUp) previewViewer_->Previous();
            else previewViewer_->Next();
            return true;
        case UCKeys::Up: Move(-1); return true;
        case UCKeys::Down: Move(1); return true;
        case UCKeys::Return:
            if (const int64_t id = chosen()) CopyFromList(id);
            return true;
        case UCKeys::F2:
            if (const int64_t id = chosen()) EditEntry(id);
            return true;
        case UCKeys::Delete:
            // In a search field with text, Delete deletes a character.
            if (!event.ctrl && searching && search_->IsFocused()) return false;
            if (const int64_t id = chosen()) DeleteEntry(id);
            return true;
        default: break;
    }
    if (letter('f')) {
        search_->SetFocus(true);
        search_->SelectAll();
        return true;
    }
    if (letter('e')) {
        if (const int64_t id = chosen()) EditEntry(id);
        return true;
    }
    if (letter('s')) {
        if (const int64_t id = chosen()) SaveEntryAs(id);
        return true;
    }
    if (letter('p')) {
        if (const int64_t id = chosen()) TogglePin(id);
        return true;
    }
    if (letter('t')) {
        if (const int64_t id = chosen()) ExtractText(id);
        return true;
    }
    if (letter('z') && removedId_ != 0) {
        Undo();
        return true;
    }
    return false;
}

const ClipboardHistoryEntry* UltraClipboardWindow::SelectedEntry() const {
    if (!list_ || !model_ || !list_->GetSelection()) return nullptr;
    return model_->GetEntry(list_->GetSelection()->GetCurrentRow());
}

void UltraClipboardWindow::SelectRow(int row) {
    if (!list_ || row < 0) return;
    list_->GetSelection()->Select(row);
    list_->EnsureRowVisible(row);
    list_->RequestRedraw();
}

void UltraClipboardWindow::Move(int step) {
    if (!list_ || !model_) return;
    const int current = list_->GetSelection()->GetCurrentRow();
    int next = model_->EntryRowFrom(current < 0 ? 0 : current + step, step);
    if (next < 0) next = current;
    SelectRow(next);
}

bool UltraClipboardWindow::CopyEntry(int64_t id) {
    auto* clipboard = GetClipboard();
    if (!history_ || !clipboard) return false;
    std::vector<ClipboardFormat> formats;
    if (!history_->ReadFormats(id, formats) || !RestoreToClipboard(*clipboard, formats)) {
        UltraCanvasAlert::Error(Tr("This entry can no longer be read from the clipboard history."), Tr("Copy"), nullptr,
                                window_.get());
        return false;
    }
    // Counted as used, but it stays where it is in the list - and so does
    // the copy of it the recorder (this one or the desktop's) sees next.
    history_->MarkCopiedBack(id);
    if (recorder_) recorder_->Tick();   // what is on the clipboard now is this entry, not a new copy
    rows_->ShowCopied(id);
    Message(Tr("Copied to the clipboard"));
    Reload();
    SelectRow(model_->FindRow(id));
    return true;
}

void UltraClipboardWindow::CopyFromList(int64_t id) {
    if (!CopyEntry(id) || !history_ || !window_) return;
    switch (history_->GetPolicy().afterCopy) {
        case ClipboardAfterCopy::Minimize:
            HidePreview();
            window_->Minimize();
            break;
        case ClipboardAfterCopy::Close:
            // Hidden, not ended, whether or not it was started in the
            // background: on Linux the program that copied hands the copy
            // over when another one pastes, so it has to stay for the paste
            // to work. The next start shows it again at once (Present), Quit
            // in the More menu ends it.
            HidePreview();
            window_->Hide();
            shown_ = false;
            break;
        case ClipboardAfterCopy::KeepOpen: break;
    }
}

void UltraClipboardWindow::EditEntry(int64_t id) {
    if (!history_) return;
    const std::optional<ClipboardHistoryEntry> entry = history_->Get(id);
    if (!entry) return;
    if (entry->kind == ClipboardEntryKind::Image) {
        OpenInUltraPaint(id);
        return;
    }
    if (entry->kind == ClipboardEntryKind::Files) {
        Message(Tr("Files are edited where they are: open them in UltraFiler"));
        return;
    }
    ShowEditDialog(window_.get(), *history_, *entry, [this](int64_t newId, bool copyIt) {
        Reload();
        SelectRow(model_->FindRow(newId));
        if (copyIt) CopyEntry(newId);
        else Message(Tr("Saved"));
    });
}

void UltraClipboardWindow::DeleteEntry(int64_t id) {
    if (!history_ || !history_->Remove(id)) return;
    // Removing is soft until the undo time has passed; a new removal ends
    // the last one's chance.
    removedId_ = id;
    undoTicks_ = UltraCanvasClipboardHistory::kUndoSeconds * 1000 / kTickMs;
    messageTicks_ = 0;
    message_->SetText(Tr("Deleted"));
    undo_->SetVisible(true);
    // The row below takes the removed one's place.
    const int row = list_->GetSelection()->GetCurrentRow();
    Reload();
    int next = model_->EntryRowFrom(std::max(0, row), 1);
    if (next < 0) next = model_->EntryRowFrom(std::max(0, row), -1);
    SelectRow(next);
}

void UltraClipboardWindow::Undo() {
    if (!history_ || removedId_ == 0) return;
    const int64_t restored = removedId_;
    history_->Restore(restored);
    removedId_ = 0;
    undoTicks_ = 0;
    undo_->SetVisible(false);
    message_->SetText("");
    Reload();
    SelectRow(model_->FindRow(restored));
}

void UltraClipboardWindow::TogglePin(int64_t id) {
    if (!history_) return;
    const std::optional<ClipboardHistoryEntry> entry = history_->Get(id);
    if (!entry || !history_->SetPinned(id, !entry->pinned)) return;
    Message(entry->pinned ? Tr("Unpinned") : Tr("Pinned: kept whatever the limits say"));
    Reload();
    SelectRow(model_->FindRow(id));
}

// UltraPaint edits the image; a copy made there comes back as a new entry.
void UltraClipboardWindow::OpenInUltraPaint(int64_t id) {
    namespace fs = std::filesystem;
    std::vector<ClipboardFormat> formats;
    ClipboardSnapshot snapshot;
    if (!history_ || !history_->ReadFormats(id, formats)) return;
    snapshot.formats = std::move(formats);
    const ClipboardFormat* image = snapshot.FindImage();
    if (!image) return;
    std::string extension;
    const std::vector<uint8_t> bytes = ClipboardImageFile(*image, extension);
    const fs::path folder = ImageHandOffFolder();
    if (folder.empty()) {
        UltraCanvasAlert::Error(Tr("There is no folder to hand the image over in."), Tr("Edit"), nullptr, window_.get());
        return;
    }
    const fs::path file = folder / PathFromUtf8("clipboard-" + std::to_string(id) + "." + extension);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) {
        UltraCanvasAlert::Error(TrF("The image could not be written to {0}.", PathToUtf8(folder)), Tr("Edit"), nullptr,
                                window_.get());
        return;
    }
    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraPaint", {PathToUtf8(file)}, &error)) {
        UltraCanvasAlert::Error(TrF("UltraPaint could not be started: {0}", error), Tr("Edit"), nullptr, window_.get());
        return;
    }
    Message(Tr("Opened in UltraPaint: copy the result to add it here"));
}

// ===== SAVE AS =====

void UltraClipboardWindow::SaveEntryAs(int64_t id) {
    if (!history_ || !window_) return;
    HidePreview();
    const std::optional<ClipboardHistoryEntry> entry = history_->Get(id);
    if (!entry) return;
    ClipboardSnapshot content;
    if (!history_->ReadFormats(id, content.formats)) {
        UltraCanvasAlert::Error(Tr("This entry can no longer be read from the clipboard history."), Tr("Save as"), nullptr,
                                window_.get());
        return;
    }
    switch (entry->kind) {
        case ClipboardEntryKind::Image: SaveImageAs(*entry, content); break;
        case ClipboardEntryKind::Files: SaveFilesTo(*entry, content); break;
        default: SaveTextAs(*entry, content); break;
    }
}

// Text as a text file; formatted text as HTML (its own markup), ODT or DOCX
// (FileLoader's document writer) or its plain text.
void UltraClipboardWindow::SaveTextAs(const ClipboardHistoryEntry& entry, const ClipboardSnapshot& content) {
    const bool rich = entry.kind == ClipboardEntryKind::RichText && content.Find(ClipboardMime::Html);
    // Code is offered as the file of its language - a query as .sql, a
    // script as .py - and a Markdown note as .md; plain text stays .txt.
    const std::string language = rich ? std::string() : DetectLanguageFromContent(content.GetText());
    const std::string languageExtension = LanguageFileExtension(language);
    const std::string extension = rich ? "html" : !languageExtension.empty() ? languageExtension : "txt";
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save as"))
        .SetParentWindow(window_.get())
        .SetInitialDirectory(saveFolder_)
        .SetDefaultFileName(FileNameFromTitle(entry.title, Tr("Clipboard text")) + "." + extension)
        .SetDefaultExtension(extension)
        .SetSaveSettingsButton(false);
    if (rich) {
        opts.AddFilter(Tr("HTML document"), std::vector<std::string>{"html", "htm"});
        UltraCanvasFileLoader::AddTextDocumentSaveTypes(opts);
    }
    if (!languageExtension.empty()) opts.AddFilter(TrF("{0} file", language), languageExtension);
    opts.AddFilter(Tr("Plain text"), "txt");
    opts.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    const int64_t id = entry.id;
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, id, content](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        const std::string type = LowerExtension(path);
        const ClipboardFormat* html = content.Find(ClipboardMime::Html);
        std::string error;
        bool saved = false;
        if (html && (type == "odt" || type == "docx")) {
            const UCRichDocument document =
                    UCRichDocument::FromHTML(std::string(html->data.begin(), html->data.end()));
            saved = UltraCanvasFileLoader::SaveTextDocument(document, path, error);
        } else if (html && (type == "html" || type == "htm")) {
            saved = WriteWholeFile(path, html->data.data(), html->data.size());
        } else {
            const std::string text = content.GetText();
            saved = WriteWholeFile(path, text.data(), text.size());
        }
        if (!saved) {
            UltraCanvasAlert::Error(TrF("Could not save {0}", path) + (error.empty() ? std::string() : "\n" + error),
                                    Tr("Save as"), nullptr, window_.get());
            return;
        }
        OfferToDelete(id, path);
    });
}

// An image in any picture type this build writes, at its own size or the one
// the type's Settings give. Saved as the type it was copied in, at its own
// size, it is written as it came - nothing re-encoded.
void UltraClipboardWindow::SaveImageAs(const ClipboardHistoryEntry& entry, const ClipboardSnapshot& content) {
    const ClipboardFormat* image = content.FindImage();
    if (!image) return;
    std::string extension;
    std::vector<uint8_t> bytes = ClipboardImageFile(*image, extension);
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save image as"))
        .SetParentWindow(window_.get())
        .SetInitialDirectory(saveFolder_)
        .SetDefaultFileName((entry.width > 0 && entry.height > 0
                                     ? TrF("Clipboard image {0}x{1}", entry.width, entry.height)
                                     : Tr("Clipboard image")) +
                            "." + extension)
        .SetDefaultExtension(extension)
        .SetImageSize(entry.width, entry.height)
        .SetPicturePixels(UltraCanvasFileLoader::PicturePixels(UCImage::LoadFromMemory(bytes)));
    UltraCanvasFileLoader::AddImageSaveTypes(opts);
    const int64_t id = entry.id;
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, id, extension, bytes = std::move(bytes)](
                                                        DialogResult result, const std::string& path,
                                                        const FileSaveImageSize& size) {
        if (result != DialogResult::OK || path.empty()) return;
        std::string error;
        const std::string type = LowerExtension(path);
        const bool sameType = type == extension || (extension == "jpg" && type == "jpeg");
        if (size.IsOriginal() && sameType) {
            if (!WriteWholeFile(path, bytes.data(), bytes.size())) error = Tr("The file could not be written.");
        } else {
            UCImageSave::ImageExportOptions options;
            const std::shared_ptr<UCImage> picture = UCImage::LoadFromMemory(bytes);
            if (!picture) error = Tr("The image could not be read.");
            else if (!UltraCanvasFileLoader::GetImageExportOptions(path, size, options))
                error = TrF("This build cannot write .{0} pictures.", type);
            else error = picture->Save(path, options);
        }
        if (!error.empty()) {
            UltraCanvasAlert::Error(TrF("Could not save {0}", path) + "\n" + error, Tr("Save as"), nullptr, window_.get());
            return;
        }
        OfferToDelete(id, path);
    });
}

// Copied files are copied into the folder chosen; cut files are moved there,
// as pasting them would. A file of the same name already there is replaced
// only when the user says so.
void UltraClipboardWindow::SaveFilesTo(const ClipboardHistoryEntry& entry, const ClipboardSnapshot& content) {
    bool cut = false;
    const std::vector<std::string> paths = CopiedPaths(content, cut);
    if (paths.empty()) return;
    FileDialogOptions opts;
    opts.SetTitle(cut ? Tr("Move the files to") : Tr("Save copies of the files in"))
        .SetParentWindow(window_.get())
        .SetInitialDirectory(saveFolder_);
    const int64_t id = entry.id;
    UltraCanvasFileLoader::SelectFolderDialog(opts, [this, id, cut, paths](DialogResult result,
                                                                           const std::string& folder) {
        namespace fs = std::filesystem;
        if (result != DialogResult::OK || folder.empty()) return;
        auto transfer = [this, id, cut, paths, folder]() {
            std::vector<std::string> failed;
            size_t done = 0;
            for (const std::string& path : paths) {
                std::error_code ec;
                const fs::path source = PathFromUtf8(path);
                const fs::path target = PathFromUtf8(folder) / source.filename();
                if (fs::equivalent(source, target, ec)) {   // already there
                    ++done;
                    continue;
                }
                ec.clear();
                if (cut) {
                    if (fs::exists(target, ec)) fs::remove_all(target, ec);
                    ec.clear();
                    fs::rename(source, target, ec);
                    if (ec) {   // another device: copy, then remove the original
                        ec.clear();
                        fs::copy(source, target, fs::copy_options::recursive | fs::copy_options::overwrite_existing,
                                 ec);
                        if (!ec) fs::remove_all(source, ec);
                    }
                } else {
                    fs::copy(source, target, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
                }
                if (ec) failed.push_back(PathToUtf8(source.filename()) + ": " + ec.message());
                else ++done;
            }
            if (!failed.empty()) {
                std::string text =
                        cut ? TrN("Could not move {n} file to {0}:", "Could not move {n} files to {0}:",
                                  static_cast<long long>(failed.size()))
                            : TrN("Could not copy {n} file to {0}:", "Could not copy {n} files to {0}:",
                                  static_cast<long long>(failed.size()));
                const size_t at = text.find("{0}");
                if (at != std::string::npos) text.replace(at, 3, folder);
                for (const std::string& line : failed) text += "\n" + line;
                UltraCanvasAlert::Error(text, Tr("Save as"), nullptr, window_.get());
                if (done == 0) return;
            }
            OfferToDelete(id, folder);
        };
        size_t existing = 0;
        for (const std::string& path : paths) {
            std::error_code ec;
            const fs::path source = PathFromUtf8(path);
            const fs::path target = PathFromUtf8(folder) / source.filename();
            if (fs::exists(target, ec) && !fs::equivalent(source, target, ec)) ++existing;
        }
        if (existing == 0) {
            transfer();
            return;
        }
        UltraCanvasAlert::Confirm(
                [&]() {
                    std::string question = TrN("{n} file of the same name is already in {0}. Replace it?",
                                               "{n} files of the same names are already in {0}. Replace them?",
                                               static_cast<long long>(existing));
                    const size_t at = question.find("{0}");
                    if (at != std::string::npos) question.replace(at, 3, folder);
                    return question;
                }(),
                Tr("Save as"), [transfer](bool yes) { if (yes) transfer(); }, window_.get());
    });
}

// ===== EXTRACT TEXT =====

// An image always (text recognition says itself when it is missing); files
// when one of them is of a type that holds words - with or without the engine
// it needs, so choosing it can say what is missing.
bool UltraClipboardWindow::CanExtractText(const ClipboardHistoryEntry& entry) const {
    if (entry.kind == ClipboardEntryKind::Image) return true;
    if (entry.kind != ClipboardEntryKind::Files) return false;
    size_t start = 0;
    while (start < entry.preview.size()) {
        size_t end = entry.preview.find('\n', start);
        if (end == std::string::npos) end = entry.preview.size();
        const std::string path = entry.preview.substr(start, end - start);
        std::error_code ec;
        if (!path.empty() && std::filesystem::is_regular_file(PathFromUtf8(path), ec) &&
            UltraCanvasFileLoader::GetTextExtractionMethod(path) != UltraCanvasFileLoader::TextExtractionMethod::NoText)
            return true;
        start = end + 1;
    }
    return false;
}

void UltraClipboardWindow::ExtractText(int64_t id) {
    if (!history_ || !window_) return;
    HidePreview();
    if (extracting_.valid()) {
        Message(Tr("Still reading the text of another entry"));
        return;
    }
    const std::optional<ClipboardHistoryEntry> entry = history_->Get(id);
    if (!entry) return;
    std::vector<std::string> files;
    if (entry->kind == ClipboardEntryKind::Image) {
        // The image as a file, the one the preview shows.
        const std::string file = PreviewFileFor(*entry);
        if (file.empty()) {
            UltraCanvasAlert::Error(Tr("The image could not be read from the clipboard history."), Tr("Extract text"),
                                    nullptr, window_.get());
            return;
        }
        files.push_back(file);
    } else if (entry->kind == ClipboardEntryKind::Files) {
        ClipboardSnapshot content;
        if (!history_->ReadFormats(id, content.formats)) {
            UltraCanvasAlert::Error(Tr("This entry can no longer be read from the clipboard history."), Tr("Extract text"),
                                    nullptr, window_.get());
            return;
        }
        bool cut = false;
        files = CopiedPaths(content, cut);
    } else {
        Message(Tr("This entry is text already"));
        return;
    }
    // The files this build can read; why not, for the first one it cannot.
    std::vector<std::string> readable;
    std::string why;
    for (const std::string& file : files) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(PathFromUtf8(file), ec)) continue;
        if (UltraCanvasFileLoader::GetTextExtractionMethod(file) == UltraCanvasFileLoader::TextExtractionMethod::NoText)
            continue;
        if (!UltraCanvasFileLoader::CanExtractText(file)) {
            if (why.empty()) why = UltraCanvasFileLoader::WhyNoTextExtraction(file);
            continue;
        }
        readable.push_back(file);
    }
    if (readable.empty()) {
        UltraCanvasAlert::Info(why.empty() ? (files.size() == 1 ? Tr("There is no text to read in this file.")
                                                                 : Tr("There is no text to read in these files."))
                                           : why,
                               Tr("Extract text"), nullptr, window_.get());
        return;
    }
    // Several files: each one's text under its name.
    const bool named = readable.size() > 1;
    extractingId_ = id;
    if (undoTicks_ > 0) {   // the removal's Undo goes first, as with any message
        removedId_ = 0;
        undoTicks_ = 0;
        undo_->SetVisible(false);
    }
    message_->SetText(Tr("Reading the text\xE2\x80\xA6"));
    messageTicks_ = 0;   // until the text is there
    extracting_ = std::async(std::launch::async, [readable, named]() {
        ExtractedText out;
        for (const std::string& file : readable) {
            const std::string name = PathToUtf8(PathFromUtf8(file).filename());
            const UltraCanvasFileLoader::TextExtractionResult result = UltraCanvasFileLoader::ExtractText(file);
#ifdef ULTRACLIPBOARD_HAS_ULTRAAI
            if (const std::string reader = UltraAI::LastTextRecognitionProvider(); !reader.empty()) out.reader = reader;
            if (const std::string reader = UltraAI::LastSpeechTranscriptionProvider(); !reader.empty())
                out.reader = reader;
#endif
            if (!result.Ok()) {
                if (out.error.empty()) out.error = named ? name + ": " + result.error : result.error;
                continue;
            }
            if (result.text.empty()) continue;
            if (!out.text.empty()) out.text += "\n\n";
            if (named) out.text += name + "\n";
            out.text += result.text;
            ++out.sources;
        }
        return out;
    });
}

// The text as a new text entry, put on the clipboard; or why there is none.
void UltraClipboardWindow::FinishExtractText() {
    ExtractedText result = extracting_.get();
    extractingId_ = 0;
    message_->SetText("");
    if (!history_ || !window_) return;
    if (result.text.empty()) {
        if (result.error.empty()) {
            Message(Tr("No text was found"));
        } else {
            UltraCanvasAlert::Error(Tr("The text could not be read.") + "\n" + result.error, Tr("Extract text"), nullptr,
                                    window_.get());
        }
        return;
    }
    ClipboardSnapshot snapshot;
    snapshot.SetText(result.text);
    snapshot.sourceApplication = "UltraClipboard";
    int64_t newId = 0;
    const ClipboardRecordResult recorded = history_->Record(snapshot, &newId);
    if ((recorded == ClipboardRecordResult::Recorded || recorded == ClipboardRecordResult::MovedToTop ||
         recorded == ClipboardRecordResult::CopiedBack) && newId != 0) {
        generation_ = history_->GetGeneration();
        CopyEntry(newId);   // on the clipboard, at the top, chosen
    } else if (auto* clipboard = GetClipboard(); clipboard && clipboard->SetText(result.text)) {
        // Not kept (recording paused, too large): on the clipboard all the same.
        if (recorder_) recorder_->Tick();
    } else {
        UltraCanvasAlert::Error(Tr("The text could not be put on the clipboard."), Tr("Extract text"), nullptr,
                                window_.get());
        return;
    }
    size_t lines = 1;
    for (const char c : result.text) lines += c == '\n' ? 1 : 0;
    std::string done = result.error.empty()
            ? TrN("Text extracted and copied: {n} line", "Text extracted and copied: {n} lines",
                  static_cast<long long>(lines))
            : TrN("Text extracted and copied: {n} line (some files could not be read)",
                  "Text extracted and copied: {n} lines (some files could not be read)",
                  static_cast<long long>(lines));
    if (!result.reader.empty()) done += " \xC2\xB7 " + TrF("read by {0}", result.reader);
    Message(done);
}

void UltraClipboardWindow::OfferToDelete(int64_t id, const std::string& saved) {
    std::error_code ec;
    const std::filesystem::path where = PathFromUtf8(saved);
    saveFolder_ = PathToUtf8(std::filesystem::is_directory(where, ec) ? where : where.parent_path());
    const std::string name = PathToUtf8(where.filename());
    UltraCanvasAlert::Confirm(TrF("Saved to {0}.", saved) + "\n\n" + Tr("Delete the item from the clipboard?"), Tr("Save as"),
                              [this, id, name](bool yes) {
        if (!history_) return;
        if (!yes) {
            Message(TrF("Saved: {0}", name));
            return;
        }
        // The saved entry's row is the one the next row takes the place of.
        SelectRow(model_->FindRow(id));
        DeleteEntry(id);
    }, window_.get());
}

void UltraClipboardWindow::ShowRowMenu(int row, const UCEvent& event) {
    const ClipboardHistoryEntry* entry = model_ ? model_->GetEntry(row) : nullptr;
    if (!entry || !window_) return;
    HidePreview();
    const int64_t id = entry->id;
    menu_ = std::make_shared<UltraCanvasMenu>("ucb.rowMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Copy"), "Enter", [this, id]() { CopyFromList(id); }));
    if (entry->kind == ClipboardEntryKind::Image) {
        menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Edit in UltraPaint"), "F2", [this, id]() { EditEntry(id); }));
    } else if (entry->kind != ClipboardEntryKind::Files) {
        menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Edit\xE2\x80\xA6"), "F2", [this, id]() { EditEntry(id); }));
    }
    menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Save as\xE2\x80\xA6"), "Ctrl+S", [this, id]() { SaveEntryAs(id); }));
    if (CanExtractText(*entry)) {
        menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Extract text"), "Ctrl+T", [this, id]() { ExtractText(id); }));
    }
    menu_->AddItem(MenuItemData::ActionWithShortcut(entry->pinned ? Tr("Unpin") : Tr("Pin"), "Ctrl+P",
                                                    [this, id]() { TogglePin(id); }));
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), "Del", [this, id]() { DeleteEntry(id); }));
    PopupElementSettings settings;
    menu_->OpenMenu(event.pointerWindow, *window_, settings);
}

void UltraClipboardWindow::ShowMoreMenu() {
    if (!window_ || !history_) return;
    menu_ = std::make_shared<UltraCanvasMenu>("ucb.moreMenu", 0, 0, 260, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Find"), "Ctrl+F", [this]() {
        search_->SetFocus(true);
        search_->SelectAll();
    }));
    menu_->AddItem(MenuItemData::Action(Tr("Settings\xE2\x80\xA6"), [this]() { OpenSettings(); }));
    // UltraFeedback's form, with this application and its version filled in.
    menu_->AddItem(MenuItemData::Action(Tr("Report a problem"), [this]() {
        if (!UltraCanvasDesktopShell::LaunchProgram("UltraFeedback", {"--kind", "error", "--product", "app.ultraclipboard", "--app-version", ULTRACLIPBOARD_VERSION}))
            UltraCanvasAlert::Error(Tr("UltraFeedback could not be started."), Tr("Report a problem"), nullptr, window_.get());
    }));
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::Action(Tr("Clear history\xE2\x80\xA6"), [this]() { ConfirmClear(); }));
    if (keepRunning_) {
        // Closing only hides the window while it runs in the background.
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Quit"), "Ctrl+Q", [this]() { app_.RequestExit(); }));
    }
    const Rect2Df bounds = moreButton_->GetBoundsInWindow();
    PopupElementSettings settings;
    menu_->OpenMenu(Point2Di(static_cast<int>(bounds.x + bounds.width) - 260,
                             static_cast<int>(bounds.y + bounds.height + 2)),
                    *window_, settings);
}

void UltraClipboardWindow::OpenSettings() {
    if (!history_) return;
    ShowSettingsDialog(window_.get(), *history_, [this]() {
        history_->Prune();
        Message(Tr("Settings saved"));
        ApplyTrayIcon();
        Reload();
    });
}

void UltraClipboardWindow::ConfirmClear() {
    if (!history_) return;
    const ClipboardHistoryStats stats = history_->GetStats();
    const size_t unpinned = stats.entries - std::min(stats.entries, stats.pinned);
    std::string question = TrN("Remove the {n} entry that is not pinned from the clipboard history?",
                               "Remove the {n} entries that are not pinned from the clipboard history?",
                               static_cast<long long>(unpinned));
    if (stats.pinned > 0)
        question += " " + TrN("The {n} pinned entry stays.", "The {n} pinned entries stay.",
                              static_cast<long long>(stats.pinned));
    UltraCanvasAlert::Confirm(question, Tr("Clear clipboard history"), [this](bool yes) {
        if (!yes || !history_) return;
        history_->Clear(false);
        removedId_ = 0;
        undoTicks_ = 0;
        undo_->SetVisible(false);
        Message(Tr("History cleared"));
        Reload();
    }, window_.get());
}

void UltraClipboardWindow::SetRecording(bool on) {
    if (!history_) return;
    ClipboardHistoryPolicy policy = history_->GetPolicy();
    policy.recordingPaused = !on;
    history_->SetPolicy(policy);
    generation_ = history_->GetGeneration();
    Message(on ? Tr("Recording copies") : Tr("Recording paused: copies are not kept"));
    UpdateStatus();
    UpdateTrayIcon();
}

// ===== THE TRAY ICON =====

void UltraClipboardWindow::ApplyTrayIcon() {
    UltraCanvasAppSettings settings("UltraClipboard");
    settings.Load();
    if (!settings.GetBool("trayIcon", true)) {
        tray_.Hide();
        return;
    }
    if (tray_.IsShown()) return;
    tray_.onActivate = [this]() { Present("", 0); };
    trayRecording_ = -1;
    UpdateTrayIcon();   // the menu and the tooltip, before it is shown
    std::string why;
    const std::string icon = NormalizePath(GetResourcesDir() + "media/appicon/UltraClipboard.png");
    if (!tray_.Show("UltraClipboard", icon, "UltraClipboard", &why)) {
        // A desktop without a notification area: the window is reached as
        // before, by starting UltraClipboard again.
        debugOutput << "UltraClipboard: no tray icon: " << why << std::endl;
        return;
    }
    trayRecording_ = -1;
    UpdateTrayIcon();
}

void UltraClipboardWindow::UpdateTrayIcon() {
    const bool recording = history_ && !history_->GetPolicy().recordingPaused;
    const int state = recording ? 1 : 0;
    if (state == trayRecording_) return;
    trayRecording_ = state;
    std::vector<TrayMenuEntry> menu;
    menu.push_back(TrayMenuEntry::Item(Tr("Open UltraClipboard"), [this]() { Present("", 0); }));
    if (history_) {
        menu.push_back(TrayMenuEntry::Separator());
        menu.push_back(TrayMenuEntry::Check(Tr("Recording"), recording, [this]() {
            SetRecording(history_->GetPolicy().recordingPaused);
            Reload();   // the switch in the window follows
        }));
    }
    menu.push_back(TrayMenuEntry::Separator());
    menu.push_back(TrayMenuEntry::Item(Tr("Quit UltraClipboard"), [this]() { app_.RequestExit(); }));
    tray_.SetMenu(std::move(menu));
    tray_.SetTooltip(history_ && !recording ? "UltraClipboard - " + Tr("Recording is paused")
                                            : std::string("UltraClipboard"));
}

void UltraClipboardWindow::Message(const std::string& text) {
    if (!message_) return;
    if (undoTicks_ > 0) {   // the removal's Undo goes first
        removedId_ = 0;
        undoTicks_ = 0;
        undo_->SetVisible(false);
    }
    message_->SetText(text);
    messageTicks_ = kMessageTicks;
}

// ===== THE HOVER PREVIEW =====

// A frame over the right part of the list with the media viewer inside: the
// frame's padding is the 12 px border around the picture, so a small image
// still arrives as a visible panel. Out of the window's flow (absolute), and
// hidden until a thumbnail is rested on.
std::shared_ptr<UltraCanvasContainer> UltraClipboardWindow::BuildPreview() {
    preview_ = std::make_shared<UltraCanvasContainer>("ucb.preview");
    preview_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    preview_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
    preview_->SetPadding(kPreviewFrame);
    preview_->SetBackgroundColor(Roles().ground);
    preview_->SetBorders(1, Roles().line);
    preview_->SetVisible(false);

    previewViewer_ = CreateMediaViewer("ucb.preview.viewer", 0, 0, 0, 0);
    previewViewer_->SetTopBarsVisible(false);        // a preview: the picture and its info line
    previewViewer_->SetGrabFocusOnAttach(false);     // the search field keeps the keyboard
    previewViewer_->SetTransparentBackground(TransparentImageBackground::Checkered);
    previewViewer_->SetFitEnlarges(false);           // a small image at its own size; the wheel zooms
    previewViewer_->SetVideoPreviewMode(VideoPreviewMode::Still);   // a copied video: its first frame, silent
    previewViewer_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    preview_->AddChild(previewViewer_);
    if (history_) previewStyle_ = history_->GetPolicy().previewStyle;
    ApplyPreviewStyle();
    return preview_;
}

// Modern keeps the viewer's info line (name, size, zoom) and its backdrop
// strip under a transparent image; Classic is the picture alone.
void UltraClipboardWindow::ApplyPreviewStyle() {
    if (!previewViewer_) return;
    const bool modern = previewStyle_ == ClipboardPreviewStyle::Modern;
    previewViewer_->SetInfoBarVisible(modern);
    previewViewer_->SetTransparencyPaletteVisible(modern);
    if (previewId_ != 0) PlacePreview();
}

// From the list, on every pointer move over it and again when it scrolls
// under a still pointer: a thumbnail opens its entry's preview; the preview
// stays while the pointer is on that entry's row, or on the preview itself.
// The list reports no row when the pointer moves onto the preview (a leave,
// dispatched before the move itself reaches OnPointerMoved), below its rows,
// or out of the window: the move that follows settles which, and Tick the
// case where none follows.
void UltraClipboardWindow::OnCellHovered(int row, const Point2Di& posInCell) {
    const ClipboardHistoryEntry* entry = row >= 0 && model_ ? model_->GetEntry(row) : nullptr;
    if (entry && rows_->IsOverThumbnail(posInCell)) {
        RequestPreview(entry->id);
        return;
    }
    previewWantedId_ = 0;
    // A first page still being drawn opens while the pointer stays on its row.
    if (!entry || entry->id != pageWantedId_) pageWantedId_ = 0;
    if (previewId_ == 0) return;
    if (entry && entry->id == previewId_) return;
    if (row < 0) {
        previewLeaveCheck_ = true;
        return;
    }
    HidePreview();   // another entry's row, a header
}

// Every pointer move in the window, before the element under it sees it:
// where the pointer is, and whether the preview is done - the list lost the
// pointer to somewhere but the preview, or the pointer is off both.
bool UltraClipboardWindow::OnPointerMoved(const UCEvent& event) {
    pointer_ = event.pointerWindow;
    if (previewId_ == 0 || !preview_ || !list_) return false;
    const bool onPreview = preview_->GetBoundsInWindow().Contains(pointer_);
    if (previewLeaveCheck_) {
        previewLeaveCheck_ = false;
        if (!onPreview) HidePreview();
        return false;
    }
    if (onPreview) return false;
    if (list_->GetBoundsInWindow().Contains(pointer_)) return false;   // the list decides
    HidePreview();
    return false;
}

void UltraClipboardWindow::RequestPreview(int64_t id) {
    if (id == previewId_) {
        previewWantedId_ = 0;
        return;
    }
    // Sweeping down the thumbnails opens nothing until the pointer rests.
    previewWantedId_ = id;
    if (previewTimer_) app_.StopTimer(previewTimer_);
    previewTimer_ = app_.StartTimer(kPreviewDelayMs, false, [this](TimerId) {
        previewTimer_ = 0;
        const int64_t wanted = previewWantedId_;
        previewWantedId_ = 0;
        if (wanted == 0 || wanted == previewId_ || !model_) return;
        if (const ClipboardHistoryEntry* entry = model_->GetEntry(model_->FindRow(wanted))) ShowPreview(*entry);
    });
}

void UltraClipboardWindow::ShowPreview(const ClipboardHistoryEntry& entry) {
    if (!preview_ || !previewViewer_) return;
    const std::string file = PreviewFileFor(entry);
    if (file.empty()) {
        HidePreview();
        StartPagePreview(entry);   // a document whose first page is not drawn yet: opens when it is
        return;
    }
    previewId_ = entry.id;
    previewWidth_ = entry.kind == ClipboardEntryKind::Image ? entry.width : 0;
    previewHeight_ = entry.kind == ClipboardEntryKind::Image ? entry.height : 0;
    std::vector<std::string> files = {file};
    if (const auto page = pagePictures_.find(entry.id);
        page != pagePictures_.end() && !page->second.pictures.empty() &&
        PathToUtf8(page->second.pictures.front()) == file) {
        previewWidth_ = page->second.width;
        previewHeight_ = page->second.height;
        files.clear();   // every slide, for the viewer to turn through
        for (const auto& picture : page->second.pictures) files.push_back(PathToUtf8(picture));
    }
    PlacePreview();
    preview_->SetVisible(true);
    // The row's tooltip (the entry's title) would sit on the thumbnail while
    // the picture itself is beside it; back when the preview goes.
    UltraCanvasTooltipManager::HideTooltip();
    list_->SetShowItemTooltips(false);
    previewViewer_->SetFiles(files);
    window_->RequestRedraw();
}

void UltraClipboardWindow::HidePreview() {
    previewWantedId_ = 0;
    pageWantedId_ = 0;
    previewLeaveCheck_ = false;
    if (previewTimer_) {
        app_.StopTimer(previewTimer_);
        previewTimer_ = 0;
    }
    if (previewId_ == 0) return;
    previewId_ = 0;
    if (list_) list_->SetShowItemTooltips(true);
    if (previewViewer_) previewViewer_->StopPlayback();
    if (preview_) preview_->SetVisible(false);
    if (rows_ && rows_->SetCoveredFrom(0, 0) && list_) list_->RequestRedraw();
    if (window_) window_->RequestRedraw();
}

// Modern: the right 60 % of the list, its full height - the thumbnails and
// the start of every title stay readable on the left. Classic: centred over
// the list, the frame hugging the picture at the size it fits in 60 % of the
// list's width and the list's height, never enlarged; a file of unknown size
// takes that whole box.
void UltraClipboardWindow::PlacePreview() {
    if (!preview_ || !list_) return;
    const Rect2Df list = list_->GetBoundsInWindow();
    previewListBounds_ = list;
    float width = std::round(list.width * kPreviewShare);
    float height = list.height;
    float left = list.x + list.width - width;
    float top = list.y;
    if (previewStyle_ == ClipboardPreviewStyle::Classic) {
        const float edge = 2 * (kPreviewFrame + 1);   // the frame and the 1 px border, both sides
        if (previewWidth_ > 0 && previewHeight_ > 0) {
            const float scale = std::min({(width - edge) / previewWidth_, (height - edge) / previewHeight_, 1.0f});
            width = std::round(previewWidth_ * scale) + edge;
            height = std::round(previewHeight_ * scale) + edge;
        }
        left = std::round(list.x + (list.width - width) / 2);
        top = std::round(list.y + (list.height - height) / 2);
    }
    CSSLayout::Position at;
    at.left = CSSLayout::Dimension::Px(left);
    at.top = CSSLayout::Dimension::Px(top);
    preview_->layoutItem.SetPositionInsets(at);
    preview_->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Px(height));
    // The selected row's icons and the previewed row's stand left of the frame, where they can be reached.
    if (rows_ && rows_->SetCoveredFrom(static_cast<int>(left - list.x), previewId_)) list_->RequestRedraw();
}

std::string UltraClipboardWindow::PreviewFileFor(const ClipboardHistoryEntry& entry) {
    namespace fs = std::filesystem;
    if (entry.kind == ClipboardEntryKind::Files) {
        // The first file, when the viewer shows its kind (no sound on a hover).
        const std::string first = entry.preview.substr(0, entry.preview.find('\n'));
        std::error_code ec;
        if (first.empty() || !fs::is_regular_file(PathFromUtf8(first), ec)) return "";
        if (IsPageDocument(first)) {
            // Its first page, once drawn (StartPagePreview) and while the document is as it was then.
            const auto page = pagePictures_.find(entry.id);
            if (page == pagePictures_.end() || page->second.pictures.empty() || page->second.source != first) return "";
            const auto time = fs::last_write_time(PathFromUtf8(first), ec);
            if (ec || time != page->second.sourceTime || !fs::is_regular_file(page->second.pictures.front(), ec))
                return "";
            return PathToUtf8(page->second.pictures.front());
        }
        if (!UltraCanvasMediaViewer::IsSupportedMedia(first)) return "";
        switch (UltraCanvasMediaViewer::ClassifyFile(first)) {
            case MediaKind::Image:
            case MediaKind::Document:
            case MediaKind::Sheet:     // a spreadsheet's first sheet, scrollable
            case MediaKind::Vector:
            case MediaKind::Model:
            case MediaKind::Video:
                return first;
            default:
                return "";
        }
    }
    if (entry.kind != ClipboardEntryKind::Image || !history_) return "";
    if (const auto found = previewFiles_.find(entry.id); found != previewFiles_.end()) {
        std::error_code ec;
        if (fs::is_regular_file(found->second, ec)) return PathToUtf8(found->second);
        previewFiles_.erase(found);
    }
    // The image as a file, in the folder UltraPaint is handed images in.
    std::vector<ClipboardFormat> formats;
    ClipboardSnapshot snapshot;
    if (!history_->ReadFormats(entry.id, formats)) return "";
    snapshot.formats = std::move(formats);
    const ClipboardFormat* image = snapshot.FindImage();
    if (!image) return "";
    std::string extension;
    const std::vector<uint8_t> bytes = ClipboardImageFile(*image, extension);
    if (previewFolder_.empty()) previewFolder_ = ImageHandOffFolder();
    if (previewFolder_.empty()) return "";
    const fs::path file = previewFolder_ / PathFromUtf8("preview-" + std::to_string(entry.id) + "." + extension);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) return "";
    previewFiles_[entry.id] = file;
    return PathToUtf8(file);
}

bool UltraClipboardWindow::StartPagePreview(const ClipboardHistoryEntry& entry) {
    namespace fs = std::filesystem;
    if (entry.kind != ClipboardEntryKind::Files) return false;
    const std::string first = entry.preview.substr(0, entry.preview.find('\n'));
    if (first.empty() || !IsPageDocument(first)) return false;
    std::error_code ec;
    const fs::path source = PathFromUtf8(first);
    const auto time = fs::last_write_time(source, ec);
    if (ec) return false;
    // Drawn before and could not be: not again until the document changes.
    if (const auto page = pagePictures_.find(entry.id); page != pagePictures_.end() && page->second.source == first &&
                                                         page->second.sourceTime == time && page->second.pictures.empty()) {
        return false;
    }
    pageWantedId_ = entry.id;
    if (pageRendering_.valid()) return true;   // the worker draws it next (FinishPagePreview)
    if (previewFolder_.empty()) previewFolder_ = ImageHandOffFolder();
    if (previewFolder_.empty()) {
        pageWantedId_ = 0;
        return false;
    }
    PagePicture job;
    job.entryId = entry.id;
    job.source = first;
    job.sourceTime = time;
    // A folder of its own, the pictures under the document's name, which the viewer's info line shows.
    const fs::path folder = previewFolder_ / PathFromUtf8("page-" + std::to_string(entry.id));
    pageRendering_ = std::async(std::launch::async, [job, folder]() { return DrawPages(job, folder); });
    if (!pageTimer_) {
        pageTimer_ = app_.StartTimer(kPagePollMs, true, [this](TimerId) {
            if (pageRendering_.valid() && pageRendering_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                FinishPagePreview();
        });
    }
    return true;
}

// The worker drew a first page: kept for the next time, and shown when the
// pointer still waits on that entry - or the entry it moved on to is drawn next.
void UltraClipboardWindow::FinishPagePreview() {
    PagePicture done = pageRendering_.get();
    const int64_t drawn = done.entryId;
    pagePictures_[drawn] = std::move(done);
    const int64_t wanted = pageWantedId_;
    pageWantedId_ = 0;
    if (wanted != 0 && model_) {
        if (const ClipboardHistoryEntry* entry = model_->GetEntry(model_->FindRow(wanted))) ShowPreview(*entry);
    }
    if (!pageRendering_.valid() && pageTimer_) {
        app_.StopTimer(pageTimer_);
        pageTimer_ = 0;
    }
}

} // namespace UltraClipboard
