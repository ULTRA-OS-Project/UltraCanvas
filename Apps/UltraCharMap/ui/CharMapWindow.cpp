// Apps/UltraCharMap/ui/CharMapWindow.cpp
// See CharMapWindow.h.
// Author: UltraCanvas Framework / ULTRA OS
#include "CharMapWindow.h"

#include "core/CharMapText.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFontPicker.h"
#include "UltraCanvasFontViewer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasInstalledFonts.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <system_error>

#ifndef ULTRACHARMAP_VERSION
#error "ULTRACHARMAP_VERSION must come from Docs/UltraCharMap/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace CharMap {

namespace {

constexpr float kControlHeight = 30.0f;
constexpr float kDetailsWidth = 260.0f;
constexpr int kBigGlyph = 150;        // the big glyph's square, logical pixels
constexpr float kGap = 12.0f;
const char* const kSettingsFile = "settings.json";

const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }
float FontSizeOf(ThemeTextRole role) { return static_cast<float>(UltraCanvasTheme::Current().FontSize(role)); }

std::string WindowTitle() {
    return std::string("UltraCharMap ") + ULTRACHARMAP_VERSION;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float height, float gap = 10.0f) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

// A line of interface text in one of the theme's inks, following it.
std::shared_ptr<UltraCanvasLabel> Line(const std::string& id, const std::string& text,
                                       ThemeTextRole role = ThemeTextRole::Body,
                                       LabelVariant variant = LabelVariant::Body) {
    const float size = FontSizeOf(role);
    auto label = CreateLabel(id, 0, 0, 0, size * 1.7f, text);
    label->SetFontSize(size);
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    label->layoutItem.SetFlexShrink(0);
    return label;
}

// A label that wraps, for values that can be long (a glyph's name, a block).
std::shared_ptr<UltraCanvasLabel> Wrapped(const std::string& id, ThemeTextRole role = ThemeTextRole::Body,
                                          LabelVariant variant = LabelVariant::Body) {
    auto label = Line(id, "", role, variant);
    label->SetWrap(TextWrap::WrapWordChar);
    label->size.height = CSSLayout::Dimension::Auto();
    return label;
}

std::shared_ptr<UltraCanvasButton> Button(const std::string& id, const std::string& text, bool primary,
                                          float minWidth = 80.0f) {
    auto button = CreateButton(id, 0, 0, minWidth, kControlHeight, text);
    button->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(minWidth);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    button->SetThemeVariant(primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->SetFollowTheme(true);
    return button;
}

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// The face of a font file that is `family` in `style`: a collection (.ttc)
// holds several, and the installed catalogue names the file, not the face.
// The first face of the family when no face has that style, 0 when none
// has the family.
int FaceIndexFor(const std::string& path, const std::string& family, const std::string& style) {
    FontFileInfo info;
    if (!ReadFontFileInfo(path, info) || info.faces.size() < 2) return 0;
    const std::string wantFamily = Lower(family);
    const std::string wantStyle = Lower(style.empty() ? std::string("Regular") : style);
    int familyMatch = -1;
    for (const FontFaceInfo& face : info.faces) {
        if (Lower(face.family) != wantFamily) continue;
        if (Lower(face.subfamily) == wantStyle) return face.index;
        if (familyMatch < 0) familyMatch = face.index;
    }
    return familyMatch < 0 ? 0 : familyMatch;
}

// The glyph grid, with the two keys a character map needs on top of the
// viewer's own: Return puts the selected character into the text, Ctrl+C
// copies it.
class GlyphGrid : public UltraCanvasFontViewer {
public:
    using UltraCanvasFontViewer::UltraCanvasFontViewer;
    std::function<void()> onInsertKey;
    std::function<void()> onCopyKey;

    bool OnEvent(const UCEvent& event) override {
        // The viewer takes the keyboard on a click, so Return and Ctrl+C land here.
        if (event.type == UCEventType::KeyDown) {
            const bool enter = event.virtualKey == UCKeys::Return || event.virtualKey == UCKeys::NumPadEnter;
            if (enter && !event.ctrl && !event.alt && onInsertKey) {
                onInsertKey();
                return true;
            }
            if (event.virtualKey == UCKeys::C && event.ctrl && !event.shift && !event.alt && onCopyKey) {
                onCopyKey();
                return true;
            }
        }
        return UltraCanvasFontViewer::OnEvent(event);
    }

    // Bring the selection into view at the next layout with a real size. A
    // font is loaded and its first character selected before the window is
    // laid out, while the grid is one column wide, so the scroll worked out
    // then lands rows away from the selection once the columns are known.
    void RevealSelectionAfterLayout() { revealPending_ = true; }

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasFontViewer::Arrange(finalRect, ctx);
        RevealIfPending();
    }
    void SetBounds(const Rect2Df& bounds) override {
        UltraCanvasFontViewer::SetBounds(bounds);
        RevealIfPending();
    }

private:
    void RevealIfPending() {
        if (!revealPending_ || GetColumnCount() < 2) return;
        revealPending_ = false;
        const size_t selected = GetSelectedEntry();
        if (selected != NoEntry) ScrollToEntry(selected);
    }
    bool revealPending_ = false;
};

} // namespace

CharMapWindow::CharMapWindow(UltraCanvasApplication& app) : app_(app) {
    const fs::path folder = UltraCanvasDataFolder("UltraCharMap");
    settingsFolder_ = folder.empty() ? std::string() : PathToUtf8(folder);
}

CharMapWindow::~CharMapWindow() {
    app_.SetOpenFilesHandler(nullptr);
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    // Also when the program ends without the window being closed (a signal,
    // the session ending): closing saves too, and saving twice is harmless.
    if (window_) SaveSettings();
}

// ===========================================================================
// Creating the window
// ===========================================================================

bool CharMapWindow::Create() {
    LoadSettings();

    WindowConfig config;
    config.title = WindowTitle();
    config.width = 1080;
    config.height = 760;
    config.minWidth = 720;
    config.minHeight = 520;
    config.backgroundColor = Roles().ground;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(14, 16, 14, 16);

    window->AddChild(BuildToolbar());

    auto body = CreateContainer("cm.body", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto grid = std::make_shared<GlyphGrid>("cm.glyphs", 0, 0, 0, 0);
    grid->onInsertKey = [this]() { InsertSelected(); };
    grid->onCopyKey = [this]() { CopySelected(); };
    viewer_ = grid;
    viewer_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    viewer_->SetCellSize(52);
    viewer_->onGlyphSelected = [this](size_t entry) { OnGlyphSelected(entry); };
    viewer_->onGlyphActivated = [this](size_t entry) {
        if (entry == UltraCanvasFontViewer::NoEntry) return;
        InsertSelected();
    };
    body->AddChild(viewer_);
    body->AddChild(BuildDetails());
    window->AddChild(body);

    window->AddChild(BuildTextPanel());

    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    window->onWindowClosing = [this]() {
        SaveSettings();
        app_.RequestExit();
        return true;
    };

    // macOS: a font opened with this application in Finder, or dropped on
    // its icon in the Dock. One font is shown at a time: the first.
    app_.SetOpenFilesHandler([this](const std::vector<std::string>& paths) { OpenFontFile(paths.front()); });

    // The font: one from the command line, else the last one, else the
    // interface's own.
    bool shown = false;
    if (!startFontFile_.empty()) shown = ShowFontFile(startFontFile_);
    if (!shown && !fontFile_.empty() && fs::exists(PathFromUtf8(fontFile_))) shown = ShowFontFile(fontFile_);
    if (!shown && !family_.empty()) {
        ShowInstalledFont(family_, style_);
        shown = viewer_->IsFontLoaded();
    }
    if (!shown) {
        ShowInstalledFont(UltraCanvasTheme::Current().fonts.ui.fontFamily, "");
        shown = viewer_->IsFontLoaded();
    }
    // Still nothing (the interface's font is a bundled one the catalogue
    // does not list): the first installed family with a file.
    if (!shown) {
        if (auto fonts = GetInstalledFontCatalogue()) {
            for (const InstalledFontFamily& family : *fonts) {
                const InstalledFontStyle* regular = family.RegularStyle();
                if (family.symbol || !regular || regular->file.empty()) continue;
                ShowInstalledFont(family.name, "");
                if (viewer_->IsFontLoaded()) break;
            }
        }
    }
    UpdateDetails();
    return true;
}

void CharMapWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> CharMapWindow::BuildToolbar() {
    auto bar = Row("cm.toolbar", kControlHeight + 2.0f);

    fontPicker_ = CreateFontPicker("cm.font", 0, 0, 280, kControlHeight);
    fontPicker_->SetListWidth(340);
    fontPicker_->SetStylesSubmenu(FontPickerStylesSubmenu::EveryMultiStyleFamily);
    fontPicker_->SetRecentFonts(recentFonts_);
    fontPicker_->layoutItem.SetFlexShrink(1);
    fontPicker_->onFontChosen = [this](const FontPickerChoice& choice) { OnFontChosen(choice); };
    fontPicker_->onRecentFontsChanged = [this](const std::vector<std::string>& families) {
        recentFonts_ = families;
    };
    bar->AddChild(fontPicker_);

    openButton_ = Button("cm.open", Tr("Open font file"), false);
    openButton_->onClick = [this]() { ChooseFontFile(); };
    bar->AddChild(openButton_);

    auto spacer = CreateContainer("cm.toolbar.spacer", 0, 0, 0, 1);
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bar->AddChild(spacer);

    findInput_ = std::make_shared<UltraCanvasTextInput>("cm.find", 0, 0, 220, kControlHeight);
    findInput_->SetPlaceholder(Tr("A character or U+20AC"));
    findInput_->layoutItem.SetFlexShrink(1);
    findInput_->onEnterPressed = [this](const std::string&) {
        Find();
        return true;
    };
    bar->AddChild(findInput_);

    findButton_ = Button("cm.findButton", Tr("Find"), false, 64.0f);
    findButton_->onClick = [this]() { Find(); };
    bar->AddChild(findButton_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> CharMapWindow::BuildDetails() {
    details_ = CreateContainer("cm.details", 0, 0, kDetailsWidth, 0);
    details_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    details_->layoutItem.SetFlexShrink(0);
    details_->SetPadding(12, 14, 12, 14);

    bigGlyph_ = std::make_shared<UltraCanvasImageElement>("cm.bigGlyph", 0, 0, kBigGlyph, kBigGlyph);
    bigGlyph_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    details_->AddChild(bigGlyph_);

    codePointLabel_ = Line("cm.codePoint", "", ThemeTextRole::Heading, LabelVariant::Heading);
    details_->AddChild(codePointLabel_);
    glyphNameLabel_ = Wrapped("cm.glyphName");
    details_->AddChild(glyphNameLabel_);
    blockLabel_ = Wrapped("cm.block", ThemeTextRole::Caption, LabelVariant::Muted);
    details_->AddChild(blockLabel_);
    utf8Label_ = Wrapped("cm.utf8", ThemeTextRole::Caption, LabelVariant::Muted);
    details_->AddChild(utf8Label_);
    utf16Label_ = Wrapped("cm.utf16", ThemeTextRole::Caption, LabelVariant::Muted);
    details_->AddChild(utf16Label_);
    htmlLabel_ = Wrapped("cm.html", ThemeTextRole::Caption, LabelVariant::Muted);
    details_->AddChild(htmlLabel_);

    auto spacer = CreateContainer("cm.details.spacer", 0, 0, 1, 0);
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    details_->AddChild(spacer);

    auto buttons = Row("cm.details.buttons", kControlHeight + 2.0f, 8.0f);
    insertButton_ = Button("cm.insert", Tr("Insert"), true);
    insertButton_->onClick = [this]() { InsertSelected(); };
    buttons->AddChild(insertButton_);
    copyButton_ = Button("cm.copy", Tr("Copy"), false);
    copyButton_->onClick = [this]() { CopySelected(); };
    buttons->AddChild(copyButton_);
    details_->AddChild(buttons);
    return details_;
}

std::shared_ptr<UltraCanvasContainer> CharMapWindow::BuildTextPanel() {
    auto panel = CreateContainer("cm.textPanel", 0, 0, 0, 0);
    panel->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    panel->size.height = CSSLayout::Dimension::Auto();
    panel->layoutItem.SetFlexShrink(0);

    panel->AddChild(Line("cm.textCaption", Tr("Your text"), ThemeTextRole::Caption, LabelVariant::Muted));

    text_ = std::make_shared<UltraCanvasTextArea>("cm.text", 0, 0, 0, 110);
    text_->layoutItem.SetFlexShrink(0);
    text_->SetWordWrap(true);
    text_->SetFontSize(textSize_);
    text_->SetPlaceholder(Tr("Double-click a character to add it here, or type"));
    panel->AddChild(text_);

    auto row = Row("cm.textButtons", kControlHeight + 2.0f, 8.0f);
    auto copyText = Button("cm.copyText", Tr("Copy text"), true);
    copyText->onClick = [this]() { CopyText(); };
    row->AddChild(copyText);
    auto clear = Button("cm.clear", Tr("Clear"), false);
    clear->onClick = [this]() {
        text_->SetText("");
        SetStatus("");
    };
    row->AddChild(clear);
    status_ = Line("cm.status", "", ThemeTextRole::Caption, LabelVariant::Muted);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(status_);
    panel->AddChild(row);
    return panel;
}

// ===========================================================================
// The font
// ===========================================================================

void CharMapWindow::OnFontChosen(const FontPickerChoice& choice) {
    if (choice.family.empty()) return;
    ShowInstalledFont(choice.family, choice.fromStyles ? choice.style : std::string());
}

void CharMapWindow::ShowInstalledFont(const std::string& family, const std::string& style) {
    auto fonts = GetInstalledFontCatalogue();
    const InstalledFontStyle* face = nullptr;
    const InstalledFontFamily* found = fonts ? FindInstalledFontFamilyOfName(*fonts, family, &face) : nullptr;
    if (!found) {
        SetStatus(TrF("{0} is not installed.", family));
        return;
    }
    // The style asked for, else the face the name stands for, else the
    // regular one.
    const InstalledFontStyle* chosen = nullptr;
    if (!style.empty()) {
        for (const InstalledFontStyle& s : found->styles)
            if (Lower(s.name) == Lower(style)) chosen = &s;
    }
    if (!chosen) chosen = face ? face : found->RegularStyle();
    if (!chosen || chosen->file.empty()) {
        SetStatus(TrF("The file of {0} cannot be found.", found->name));
        return;
    }
    // The text is set in the face's own family name where the text engine
    // reaches the face by it (Ubuntu Light), else in the family.
    const bool byFaceName = !chosen->faceFamily.empty() &&
        chosen->faceFamilyReach == InstalledFontStyle::FaceFamilyReach::WithoutBold;
    const std::string textFamily = byFaceName ? chosen->faceFamily : found->name;
    const int faceIndex = FaceIndexFor(chosen->file, found->name, chosen->name);
    if (!ShowFace(chosen->file, faceIndex, textFamily)) {
        SetStatus(TrF("{0} cannot be read.", found->name));
        return;
    }
    family_ = found->name;
    style_ = chosen->IsRegular() ? std::string() : chosen->name;
    fontFile_.clear();
    fontPicker_->SetCurrentFont(family_, style_);
    SetStatus("");
}

void CharMapWindow::ChooseFontFile() {
    FileDialogOptions options;
    options.title = Tr("Open font file");
    options.parentWindow = window_.get();
    UltraCanvasFileLoader::AddLoadTypes(options, Tr("Fonts"), {MediaFormatCategory::Font});
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        OpenFontFile(path);
    });
}

void CharMapWindow::OpenFontFile(const std::string& path) {
    if (!ShowFontFile(path)) SetStatus(TrF("{0} is not a font this computer can read.", PathToUtf8(PathFromUtf8(path).filename())));
}

bool CharMapWindow::ShowFontFile(const std::string& path) {
    FontFileInfo info;
    if (!ReadFontFileInfo(path, info) || info.faces.empty()) return false;
    // Registered for this run, so the text below can be set in the font too;
    // a font the text engine refuses is still shown in the grid.
    const bool registered = app_.RegisterFontFile(path);
    const std::string family = info.faces.front().family;
    if (!ShowFace(path, 0, registered ? family : std::string())) return false;
    family_ = family;
    style_.clear();
    fontFile_ = path;
    if (fontPicker_) fontPicker_->SetCurrentFont(family_);
    SetStatus(registered ? TrF("Showing {0} from its file.", family)
                         : TrF("Showing {0}; your text cannot be set in it.", family));
    return true;
}

bool CharMapWindow::ShowFace(const std::string& path, int faceIndex, const std::string& textFamily) {
    if (!viewer_->LoadFont(path, faceIndex)) return false;
    previewFace_.Close();
    if (!textFamily.empty()) text_->SetFontFamily(textFamily);
    // Start at the letters, where a font has them; a symbol font at its start.
    const size_t a = viewer_->GetFace().FindCodepoint(U'A');
    if (a < viewer_->GetFace().Glyphs().size()) viewer_->SetSelectedEntry(a);
    else if (!viewer_->GetFace().Glyphs().empty()) viewer_->SetSelectedEntry(0);
    // Not laid out yet (the font at start): scroll to it once the grid has
    // its columns. viewer_ is always the GlyphGrid made in Create.
    if (viewer_->GetColumnCount() < 2) static_cast<GlyphGrid*>(viewer_.get())->RevealSelectionAfterLayout();
    UpdateDetails();
    return true;
}

// ===========================================================================
// The character
// ===========================================================================

void CharMapWindow::OnGlyphSelected(size_t) {
    UpdateDetails();
}

uint32_t CharMapWindow::SelectedCodePoint() const {
    if (!viewer_ || !viewer_->IsFontLoaded()) return 0;
    const size_t entry = viewer_->GetSelectedEntry();
    const UltraCanvasFontFace& face = viewer_->GetFace();
    if (entry == UltraCanvasFontViewer::NoEntry || entry >= face.Glyphs().size()) return 0;
    if (!face.GlyphsAreByCodepoint()) return 0;
    const uint32_t cp = face.Glyphs()[entry].codepoint;
    return IsEncodable(cp) ? cp : 0;
}

void CharMapWindow::UpdateDetails() {
    if (!viewer_ || !details_) return;
    const size_t entry = viewer_->GetSelectedEntry();
    const bool loaded = viewer_->IsFontLoaded();
    const bool selected = loaded && entry != UltraCanvasFontViewer::NoEntry &&
                          entry < viewer_->GetFace().Glyphs().size();
    const uint32_t cp = SelectedCodePoint();

    // The big glyph, from a face of our own that follows the viewer's -
    // including a face picked in a collection.
    std::shared_ptr<UCPixmap> picture;
    if (selected) {
        if (!previewFace_.IsOpen() || previewFace_.Path() != viewer_->GetFontPath() ||
            previewFace_.FaceIndex() != viewer_->GetFaceIndex())
            previewFace_.Open(viewer_->GetFontPath(), viewer_->GetFaceIndex());
        if (previewFace_.IsOpen()) {
            FontGlyphOptions options;
            options.textColor = Roles().ink;
            options.backgroundColor = Roles().raised;
            options.padding = 8;
            const float scale = window_ ? window_->GetDeviceScale() : 1.0f;
            picture = previewFace_.RenderGlyph(entry, kBigGlyph, kBigGlyph, scale, options);
        }
    }
    if (picture) bigGlyph_->LoadFromPixmap(picture);
    else bigGlyph_->LoadFromPixmap(nullptr);

    if (!selected) {
        codePointLabel_->SetText(loaded ? Tr("No character selected") : Tr("No font"));
        glyphNameLabel_->SetText("");
        blockLabel_->SetText("");
        utf8Label_->SetText("");
        utf16Label_->SetText("");
        htmlLabel_->SetText("");
    } else {
        const UltraCanvasFontFace& face = viewer_->GetFace();
        const std::string name = face.GlyphName(entry);
        std::string block;
        for (const FontCoverageRange& range : face.Ranges())
            if (entry >= range.firstEntry && entry < range.firstEntry + range.count) block = range.label;
        if (cp != 0) {
            codePointLabel_->SetText(FormatCodePoint(cp));
            glyphNameLabel_->SetText(name.empty() ? std::string() : TrF("Glyph name: {0}", name));
            blockLabel_->SetText(block);
            utf8Label_->SetText(TrF("UTF-8: {0}", FormatUtf8Bytes(cp)));
            utf16Label_->SetText(TrF("UTF-16: {0}", FormatUtf16Units(cp)));
            htmlLabel_->SetText(TrF("HTML: {0}  {1}", FormatHtmlHex(cp), FormatHtmlDecimal(cp)));
        } else {
            // A glyph with no character: a ligature or an alternate reached
            // only through substitution, or a face with no character map.
            codePointLabel_->SetText(TrF("Glyph {0}", std::to_string(face.Glyphs()[entry].glyphIndex)));
            glyphNameLabel_->SetText(name.empty() ? std::string() : TrF("Glyph name: {0}", name));
            blockLabel_->SetText(Tr("This glyph has no character of its own, so it cannot be inserted or copied."));
            utf8Label_->SetText("");
            utf16Label_->SetText("");
            htmlLabel_->SetText("");
        }
    }
    insertButton_->SetDisabled(cp == 0);
    copyButton_->SetDisabled(cp == 0);
}

void CharMapWindow::InsertSelected() {
    const uint32_t cp = SelectedCodePoint();
    if (cp == 0) return;
    const std::string character = EncodeUtf8(cp);
    text_->InsertText(character);
    SetStatus(TrF("Added {0} ({1})", character, FormatCodePoint(cp)));
}

void CharMapWindow::CopySelected() {
    const uint32_t cp = SelectedCodePoint();
    if (cp == 0) return;
    const std::string character = EncodeUtf8(cp);
    if (SetClipboardText(character)) SetStatus(TrF("Copied {0} ({1})", character, FormatCodePoint(cp)));
    else SetStatus(Tr("The clipboard could not be written."));
}

void CharMapWindow::CopyText() {
    const std::string text = text_->GetText();
    if (text.empty()) {
        SetStatus(Tr("There is no text to copy."));
        return;
    }
    if (SetClipboardText(text)) SetStatus(Tr("Copied your text."));
    else SetStatus(Tr("The clipboard could not be written."));
}

void CharMapWindow::Find() {
    const std::string query = findInput_->GetText();
    const std::optional<uint32_t> cp = ParseCodePointQuery(query);
    if (!cp) {
        SetStatus(query.empty() ? Tr("Type a character, or its code such as U+20AC.")
                                : TrF("{0} is neither a character nor a code such as U+20AC.", query));
        return;
    }
    if (!viewer_->IsFontLoaded()) return;
    const UltraCanvasFontFace& face = viewer_->GetFace();
    const size_t entry = face.FindCodepoint(*cp);
    if (entry >= face.Glyphs().size()) {
        SetStatus(TrF("{0} has no {1}.", family_, FormatCodePoint(*cp)));
        return;
    }
    viewer_->SetSelectedEntry(entry);
    viewer_->SetFocus(true);
    SetStatus("");
}

void CharMapWindow::SetStatus(const std::string& text) {
    if (status_) status_->SetText(text);
}

void CharMapWindow::ApplyLook() {
    if (!window_) return;
    window_->SetBackgroundColor(Roles().ground);
    if (details_) {
        details_->SetBackgroundColor(Roles().panel);
        details_->SetBorders(1.0f, Roles().line);
    }
    UpdateDetails();   // the big glyph is drawn in the theme's ink
}

// ===========================================================================
// Settings: the font last shown, the recent fonts, the text's size
// ===========================================================================

void CharMapWindow::LoadSettings() {
    if (settingsFolder_.empty()) return;
    const fs::path file = PathFromUtf8(settingsFolder_) / kSettingsFile;
    std::error_code ec;
    if (!fs::exists(file, ec)) return;
    JSONParseResult parse;
    const JSONValue v = JSON::ParseFile(PathToUtf8(file), &parse);
    if (!v.IsObject()) return;
    family_ = v.Get("family").GetString();
    style_ = v.Get("style").GetString();
    fontFile_ = v.Get("fontFile").GetString();
    textSize_ = static_cast<float>(std::clamp(v.Get("textSize").GetNumber(28.0), 10.0, 96.0));
    for (const JSONValue& s : v.Get("recentFonts").GetElements())
        if (s.IsString() && !s.GetString().empty()) recentFonts_.push_back(s.GetString());
}

void CharMapWindow::SaveSettings() {
    if (settingsFolder_.empty()) return;
    JSONValue v = JSONValue::MakeObject();
    v.Set("family", family_);
    v.Set("style", style_);
    v.Set("fontFile", fontFile_);
    v.Set("textSize", static_cast<double>(textSize_));
    JSONValue list = JSONValue::MakeArray();
    for (const std::string& s : recentFonts_) list.Append(s);
    v.Set("recentFonts", std::move(list));
    std::error_code ec;
    const fs::path dir = PathFromUtf8(settingsFolder_);
    fs::create_directories(dir, ec);
    JSONSerializeOptions options;
    options.pretty = true;
    options.indentWidth = 2;
    if (!JSON::SerializeToFile(PathToUtf8(dir / kSettingsFile), v, options))
        std::cerr << "UltraCharMap: the settings could not be saved\n";
}

} // namespace CharMap
