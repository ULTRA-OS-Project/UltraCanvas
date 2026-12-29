// Apps/UltraDesktop/ui/UltraDesktopCategoryBoard.cpp
// The Sticker board: files sorted into categories. See the header.
// Version: 0.6.1 - a category's header is its name alone, without the number of its cards
// Version: 0.6.0 - Paste, the card dialog, KanbanCard::link for a file's path, a note's text on its card
// Version: 0.5.0 - the board's ground, its bar and its title from the theme in
//                  force, again when it changes (ApplyLook); a light design on the
//                  theme's ground in a dark look
// Version: 0.4.0 - the context menu, three card displays, the hover preview
// Version: 0.3.0 - thumbnails as UltraFiler makes them (RenderFileThumbnail):
//                  a PDF's first page, a page of a document's text
// Version: 0.2.0 - its own window's content; close button; thumbnails;
//                  smaller card text
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopCategoryBoard.h"
#include "UltraDesktopCardContent.h"
#include "UltraDesktopCardDialogs.h"
#include "UltraDesktopWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFilePreviews.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasHostFileIcons.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasNativeFileIcons.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTrash.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "Plugins/Charts/UltraCanvasKanbanBoard.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <filesystem>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDesktop {
namespace {

constexpr float kBarHeight = 38;
// A card's text: smaller than the board's own default, so a category holds
// more files at a glance.
constexpr float kCardTitleFont = 10.0f;
constexpr float kCardTextFont = 9.0f;
constexpr float kCardMetaFont = 8.5f;
// Lines of a note's text on its card; the tooltip has all of it.
constexpr int kCardTextLines = 4;
// The thumbnail band on a card, and the pixels it is made at (twice the
// band, sharp on a HiDPI screen).
constexpr float kThumbnailHeight = 58.0f;
constexpr int kThumbnailPixels = 2 * 58;
// The small square beside the name in the "row" display.
constexpr float kRowThumbnail = 34.0f;
// How long the pointer stays still on a card before its preview opens:
// long enough that sweeping across the board opens nothing.
constexpr unsigned kHoverRestMs = 350;

struct DesignChoice {
    const char* key;
    KanbanDesign design;
};

// The display styles the picker offers, in its order.
const DesignChoice kDesigns[] = {
    {"stickynotes", KanbanDesign::StickyNotes},
    {"poster", KanbanDesign::Poster},
    {"schematic", KanbanDesign::Schematic},
    {"dark", KanbanDesign::Dark},
};
// The labels are not in the table: Tr needs the language, loaded after static initialisation.
std::string DesignLabel(const std::string& key) {
    if (key == "poster") return Tr("Poster");
    if (key == "schematic") return Tr("Schematic");
    if (key == "dark") return Tr("Dark");
    return Tr("Sticky notes");
}

// The card displays, in the menu's order.
struct DisplayChoice {
    const char* key;
};
const DisplayChoice kDisplays[] = {{"text"}, {"thumbnail"}, {"row"}};

std::string DisplayLabel(const std::string& key) {
    if (key == "text") return Tr("Text only");
    if (key == "row") return Tr("Thumbnail and text in a row");
    return Tr("Thumbnail and text");
}

// The hover preview's sizes and their longest side in pixels.
struct PreviewChoice {
    const char* key;
    float size;
};
const PreviewChoice kPreviews[] = {{"small", 180.0f}, {"medium", 300.0f}, {"large", 460.0f}};

std::string PreviewLabel(const std::string& key) {
    if (key == "small") return Tr("Small");
    if (key == "large") return Tr("Large");
    return Tr("Medium");
}

std::string KnownDisplay(const std::string& key) {
    for (const DisplayChoice& choice : kDisplays) {
        if (key == choice.key) return key;
    }
    return "thumbnail";
}

std::string KnownPreview(const std::string& key) {
    for (const PreviewChoice& choice : kPreviews) {
        if (key == choice.key) return key;
    }
    return "medium";
}

int DesignIndex(const std::string& key) {
    for (size_t i = 0; i < std::size(kDesigns); ++i) {
        if (key == kDesigns[i].key) return static_cast<int>(i);
    }
    return 0;
}

GanttDate Today() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return GanttDate(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
}

// "/home/me/Docs/plan.pdf" -> "plan.pdf"; a folder keeps its own name even
// with a trailing separator.
std::string DisplayName(const std::string& path) {
    fs::path p = PathFromUtf8(path);
    if (!p.has_filename()) p = p.parent_path();
    std::string name = PathToUtf8(p.filename());
    return name.empty() ? path : name;
}

// A file's kind for its fallback icon: its extension ("pdf"), or "folder".
std::string KindTag(const std::string& path) {
    std::error_code ec;
    const fs::path p = PathFromUtf8(path);
    if (fs::is_directory(p, ec)) return "folder";
    std::string ext = PathToUtf8(p.extension());
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext.empty() ? "file" : ext;
}

// The framework's icons, for a system without an icon theme.
std::string IconFolder() {
    return NormalizePath(GetResourcesDir() + "media/icons/");
}

// A PDF in a build that cannot draw its pages (no MuPDF - a Windows build
// whose MSYS2 had no package, say): the board shows no picture of it, on
// the card or as the hover preview, rather than the type's icon.
bool PdfWithoutRenderer(const std::string& path) {
    return KindTag(path) == "pdf" && !CanRenderFileThumbnail("pdf");
}

// A file's picture on the board: MakeFilePicture, but none for a PDF that
// cannot be drawn.
std::shared_ptr<UCPixmap> BoardPicture(const std::string& path, int pixels, const std::string& icons);

} // namespace

std::shared_ptr<UCPixmap> MakeFilePicture(const std::string& path, int pixels, const std::string& icons) {
    std::error_code ec;
    if (!fs::exists(PathFromUtf8(path), ec)) return nullptr;   // a note, or a file gone
    const bool folder = fs::is_directory(PathFromUtf8(path), ec);
    if (!folder) {
        if (auto preview = RenderFileThumbnail(path, pixels * 2, pixels, 1.0f)) return preview;
    }
    {
        NativeFileIconThreadScope scope;
        if (auto icon = LoadHostFileIconPixmap(path, folder, pixels)) return icon;
    }
    // No icon theme to ask (a bare system): the framework's own.
    const std::string kind = folder ? "folder" : KindTag(path);
    const std::string fallback = icons + (folder ? "folder-brown.svg" : kind == "pdf" ? "pdf.png" : "document.svg");
    if (auto image = UCImage::GetFresh(fallback)) {
        return image->GetPixmap(pixels, pixels, ImageFitMode::Contain, 1.0f);
    }
    return nullptr;
}

namespace {
std::shared_ptr<UCPixmap> BoardPicture(const std::string& path, int pixels, const std::string& icons) {
    if (PdfWithoutRenderer(path)) return nullptr;
    return MakeFilePicture(path, pixels, icons);
}
} // namespace

std::vector<std::string> UltraDesktopCategoryBoard::DefaultCategories() {
    return {Tr("Docs"), Tr("Work"), Tr("Home")};
}

UltraDesktopCategoryBoard::UltraDesktopCategoryBoard(const std::string& identifier,
                                                     UltraDesktopWindow* desktop)
    : UltraCanvasContainer(identifier, 0, 0, 0, 0), desktop_(desktop) {
    ContainerStyle plain;
    plain.autoShowScrollbars = false;
    SetContainerStyle(plain);
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The bar: the title, the display style, "Add category", close.
    auto bar = CreateContainer("CategoryBoard.Bar", 0, 0, 0, kBarHeight);
    bar_ = bar;
    bar->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center).SetFlexGap(8);
    bar->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kBarHeight));
    bar->SetPadding(0, 8, 0, 12);
    bar->layoutItem.SetFlexShrink(0.0f);
    bar->SetContainerStyle(plain);

    title_ = CreateLabel("CategoryBoard.Title", 150, 24, Tr("Sticker board"));
    title_->SetFontSize(13);
    title_->SetFontWeight(FontWeight::Bold);
    // Its size and weight are the board's own: the colour is set from the
    // theme by ApplyLook, not by the framework's re-style.
    title_->SetFollowTheme(false);
    title_->SetTooltip(Tr("Drop files onto a category, or paste them; double-click one to open it."));
    title_->layoutItem.SetFlexShrink(0.0f);
    bar->AddChild(title_);

    auto spacer = CreateContainer("CategoryBoard.Spacer", 0, 0, 0, 1);
    spacer->SetBackgroundColor(Colors::Transparent);
    spacer->layoutItem.SetFlexGrow(1.0f);
    bar->AddChild(spacer);

    designPicker_ = CreateDropdown("CategoryBoard.Design", 0, 0, 140, 24);
    for (const DesignChoice& choice : kDesigns) designPicker_->AddItem(DesignLabel(choice.key), choice.key);
    designPicker_->SetSelectedIndex(0, /*runNotifications=*/false);
    designPicker_->SetTooltip(Tr("Display style"));
    designPicker_->layoutItem.SetFlexShrink(0.0f);
    designPicker_->onSelectionChanged = [this](int, const DropdownItem& item) {
        SetDesign(item.value);
        if (desktop_) {
            desktop_->Settings().categoryBoard.design = item.value;
            desktop_->SaveSettings();
        }
    };
    bar->AddChild(designPicker_);

    auto add = CreateButton("CategoryBoard.AddCategory", 0, 0, 140, 24, Tr("+ Add category"));
    add->SetTooltip(Tr("Add a category"));
    add->layoutItem.SetFlexShrink(0.0f);
    add->onClick = [this]() { AddCategory(); };
    bar->AddChild(add);

    auto close = CreateButton("CategoryBoard.Close", 0, 0, 30, 26, "\u2715");
    close->SetTooltip(Tr("Hide the Sticker board (the pinboard icon shows it again)"));
    close->layoutItem.SetFlexShrink(0.0f);
    close->onClick = [this]() {
        // After this click: hiding takes the window this button is in.
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([desktop = desktop_]() {
                if (desktop) desktop->ToggleCategoryBoard(false);
            });
        }
    };
    bar->AddChild(close);
    AddChild(bar);

    data_ = std::make_shared<KanbanDataSource>();
    board_ = std::make_shared<UltraCanvasKanbanBoardElement>("CategoryBoard.Board", 0, 0, 0, 0);
    board_->SetKanbanDataSource(data_);
    board_->SetEditable(true);
    board_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    board_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // Files dropped onto a category join it straight away.
    board_->onFilesDropped = [this](const std::vector<std::string>& files, int columnId, int) {
        if (columnId >= 0) AddFiles(files, columnId);
    };
    board_->onBoardChanged = [this]() { SaveBoard(); };
    // "+ Add card" and a note's double click open the card dialog in place
    // of the editor the element draws; a file's double click opens the file.
    board_->onAddCard = [this](int columnId) {
        ShowNewCardDialog(columnId);
        return true;
    };
    board_->onEditCard = [this](int cardId) {
        if (!CardFile(cardId).empty()) OpenCardFile(cardId);
        else ShowEditCardDialog(cardId);
        return true;
    };
    // The Delete key does what the card's menu's Delete does - as on the
    // desktop icons, after a question: a file's card moves the file to the
    // trash, a note is deleted. "Remove from the board" stays on the menu.
    board_->onDeleteKey = [this](int cardId) {
        if (!CardFile(cardId).empty()) DeleteCardFile(cardId);
        else DeleteNote(cardId);
        return true;
    };
    board_->cardImageProvider = [this](const KanbanCard& card) { return Thumbnail(card); };
    board_->onContextMenu = [this](int cardId, int columnId, const Point2Di& at) {
        ShowContextMenu(cardId, columnId, at);
    };
    board_->onCardHoverChanged = [this](int cardId) { OnCardHover(cardId); };
    board_->onCardPointerMoved = [this](int cardId) { OnCardPointerMoved(cardId); };
    AddChild(board_);
    ApplyLook();   // and the first design, Sticky notes
    // The look changes (the desktop's Theme menu, UOS-Settings, the host):
    // the bar, its title and the board's ground follow. The display style
    // is the person's choice (Dark among them) and stays.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
}

void UltraDesktopCategoryBoard::ApplyLook() {
    const ThemeRoles& r = UltraCanvasTheme::Current().roles;
    SetBackgroundColor(r.ground);
    if (bar_) {
        bar_->SetBackgroundColor(r.raised);
        bar_->SetBorderBottom(1, r.line);
    }
    if (title_) title_->SetTextColor(r.ink);
    // The board's design again, over the new look's ground.
    if (board_) SetDesign(design_);
    RequestRedraw();
}

UltraDesktopCategoryBoard::~UltraDesktopCategoryBoard() {
    if (themeHandler_ != 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    if (hoverTimer_ != InvalidTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(hoverTimer_);
    }
}

void UltraDesktopCategoryBoard::LoadFrom(const DesktopSettings& settings) {
    const CategoryBoardSettings& cb = settings.categoryBoard;
    data_->SetCurrentDate(Today());
    std::string error;
    if (cb.board.empty() || !data_->LoadFromJSONText(cb.board, &error)) {
        if (!error.empty()) debugOutput << "UltraDesktop: Sticker board not read: " << error << std::endl;
        data_->Clear();
        for (const std::string& name : DefaultCategories()) data_->AddColumn(name);
    }
    AdoptFileCards();
    data_->SetCurrentDate(Today());
    designPicker_->SetSelectedIndex(DesignIndex(cb.design), /*runNotifications=*/false);
    display_ = KnownDisplay(cb.display);
    hoverPreview_ = KnownPreview(cb.hoverPreview);
    SetDesign(cb.design);
    InvalidateLayout();
    RequestRedraw();
}

void UltraDesktopCategoryBoard::SetDesign(const std::string& design) {
    design_ = kDesigns[DesignIndex(design)].key;
    board_->ApplyDesign(kDesigns[DesignIndex(design)].design);
    // The bar above already names the board, and files carry no priorities.
    KanbanBoardStyle& style = board_->EditStyle();
    style.showTitle = false;
    style.showPriorityLegend = false;
    // A category's name alone: "Docs", not "Docs (1)".
    style.showCardCount = false;
    // The start of a note's text under its title, but not on Schematic's
    // small blocks. A file's path is its card's link: the tooltip shows it,
    // the card keeps to the name.
    style.showCardDescription = design_ != "schematic";
    style.descriptionMaxLines = kCardTextLines;
    // No file-type chips ("pdf", "jpg"): the name already carries its
    // extension, and boards saved with a chip on each card hide it too.
    style.showTags = false;
    style.cardTitleFontSize = kCardTitleFont;
    style.cardTextFontSize = kCardTextFont;
    style.metaFontSize = kCardMetaFont;
    // In a dark look a light design keeps its cards and column colours but
    // stands on the theme's ground: the board's ground, the column tracks,
    // the rules, "+ Add card" and the card editor from the theme, so the
    // board is not a white sheet in a dark desktop. The Dark design, and
    // every design in a light look, stay as they are drawn.
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    if (theme.dark && design_ != "dark") {
        const ThemeRoles& r = theme.roles;
        style.background = r.ground;
        style.columnTrackColor = r.panel;
        style.separatorColor = r.line;
        style.laneSeparatorColor = r.line;
        style.titleColor = r.ink;
        style.legendTextColor = r.inkMuted;
        style.addButtonColor = r.inkMuted;
        style.editorPanelColor = r.raised;
        style.editorFieldColor = r.well;
        style.editorTextColor = r.ink;
        style.editorAccentColor = r.accent;
        style.selectionColor = r.accent;
        style.dropIndicatorColor = r.accent;
    }
    board_->SetToday(Today());
    ApplyDisplayStyle();
}

void UltraDesktopCategoryBoard::ApplyDisplayStyle() {
    KanbanBoardStyle& style = board_->EditStyle();
    if (display_ == "text") {
        style.cardImageHeight = 0;   // no pictures: just the name
        style.centerCardTitle = false;
    } else if (display_ == "row") {
        style.cardImageHeight = kRowThumbnail;
        style.cardImagePlacement = KanbanCardImagePlacement::Left;
        style.centerCardTitle = false;
    } else {
        style.cardImageHeight = kThumbnailHeight;
        style.cardImagePlacement = KanbanCardImagePlacement::Top;
        style.centerCardTitle = true;
    }
    board_->StyleChanged();
    board_->InvalidateLayout();
    board_->RequestRedraw();
    RequestRedraw();
}

void UltraDesktopCategoryBoard::SetDisplay(const std::string& display) {
    display_ = KnownDisplay(display);
    ApplyDisplayStyle();
    if (desktop_) {
        desktop_->Settings().categoryBoard.display = display_;
        desktop_->SaveSettings();
    }
}

void UltraDesktopCategoryBoard::SetHoverPreview(const std::string& size) {
    hoverPreview_ = KnownPreview(size);
    board_->HideCardPreview();
    if (desktop_) {
        desktop_->Settings().categoryBoard.hoverPreview = hoverPreview_;
        desktop_->SaveSettings();
    }
}

void UltraDesktopCategoryBoard::ApplyDisplaySettings(const CategoryBoardSettings& settings) {
    const std::string display = KnownDisplay(settings.display);
    hoverPreview_ = KnownPreview(settings.hoverPreview);
    if (display != display_) {
        display_ = display;
        ApplyDisplayStyle();
    }
}

float UltraDesktopCategoryBoard::PreviewSize() const {
    for (const PreviewChoice& choice : kPreviews) {
        if (hoverPreview_ == choice.key) return choice.size;
    }
    return kPreviews[1].size;
}

void UltraDesktopCategoryBoard::AddCategory() {
    const int columnId = data_->AddColumn(Tr("New category"));
    // Renaming scrolls the board to the new category when it is too wide to
    // show them all.
    board_->BeginColumnRename(columnId, /*startEmpty=*/true);
    SaveBoard();
}

void UltraDesktopCategoryBoard::AddFilesToCategory(const std::vector<std::string>& files,
                                                   const std::string& category) {
    int columnId = -1;
    for (const KanbanColumn& column : data_->GetColumns()) {
        if (column.title == category) {
            columnId = column.id;
            break;
        }
    }
    if (columnId < 0) columnId = data_->AddColumn(category);
    AddFiles(files, columnId);
}

void UltraDesktopCategoryBoard::AddFiles(const std::vector<std::string>& files, int columnId) {
    if (columnId < 0) {
        if (data_->GetColumns().empty()) return;
        columnId = data_->GetColumns().front().id;
    }
    if (!data_->FindColumn(columnId)) return;
    data_->SetCurrentDate(Today());
    int last = -1;
    for (const std::string& path : files) {
        if (path.empty()) continue;
        missing_.erase(path);   // a file may have come where there was none
        // One card per file: dropped again, it moves to the new category.
        const int existing = FileCard(path);
        if (existing >= 0) {
            data_->MoveCard(existing, columnId);
            last = existing;
            continue;
        }
        const int cardId = data_->AddCard(columnId, DisplayName(path));
        if (cardId < 0) continue;
        data_->SetCardLink(cardId, path);
        last = cardId;
    }
    CardsChanged(last);
}

void UltraDesktopCategoryBoard::CardsChanged(int cardId) {
    if (cardId >= 0) board_->ScrollToCard(cardId);
    SaveBoard();
    board_->InvalidateLayout();
    board_->RequestRedraw();
}

int UltraDesktopCategoryBoard::FileCard(const std::string& path) const {
    if (path.empty()) return -1;
    for (const KanbanColumn& column : data_->GetColumns()) {
        for (int id : data_->GetCardsInColumn(column.id)) {
            const KanbanCard* card = data_->FindCard(id);
            if (card && card->link == path) return id;
        }
    }
    return -1;
}

void UltraDesktopCategoryBoard::AdoptFileCards() {
    for (const KanbanColumn& column : data_->GetColumns()) {
        for (int id : data_->GetCardsInColumn(column.id)) {
            const KanbanCard* card = data_->FindCard(id);
            if (!card || !card->link.empty() || card->description.empty()) continue;
            const std::string path = card->description;
            // A file's card was titled with the file's name, also after the
            // file has gone.
            std::error_code ec;
            const bool named = path != card->title && DisplayName(path) == card->title;
            if (!named && !(PathFromUtf8(path).is_absolute() && fs::exists(PathFromUtf8(path), ec))) continue;
            data_->SetCardLink(id, path);
            data_->SetCardDescription(id, "");
        }
    }
}

// ===== PASTE =====

bool UltraDesktopCategoryBoard::HandlePasteKey(const UCEvent& event) {
    if (!IsPasteKey(event) || board_->IsTyping()) return false;
    Paste(kAskCategory);
    return true;
}

void UltraDesktopCategoryBoard::Paste(int columnId) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    board_->HideCardPreview();
    CardContent content = ReadCardContent(GetClipboard());
    if (content.Empty()) {
        UltraCanvasDialogManager::ShowInformation(Tr("There is nothing on the clipboard to paste."),
                                                  Tr("Sticker board"), nullptr, window);
        return;
    }
    if (columnId != kAskCategory) {
        AddContent(content, columnId);
        return;
    }
    std::vector<CategoryChoice> categories;
    for (const KanbanColumn& column : data_->GetColumns()) {
        categories.push_back({column.id, board_->GetColumnCaption(column.id),
                              board_->GetColumnButtonStyle(column.id)});
    }
    // The board can go while its dialog is open (its window closed from
    // outside).
    std::weak_ptr<UltraCanvasUIElement> alive = weak_from_this();
    ShowCategoryPicker(window, content, categories, lastPasteColumn_, IconFolder(),
                       [this, alive, content](int chosen) {
        if (alive.expired()) return;
        if (chosen != kNewCategory) {
            lastPasteColumn_ = chosen;
            AddContent(content, chosen);
            return;
        }
        // A new category at the end, its name open for typing.
        const int added = data_->AddColumn(Tr("New category"));
        lastPasteColumn_ = added;
        AddContent(content, added);
        board_->BeginColumnRename(added, /*startEmpty=*/true);
    });
}

void UltraDesktopCategoryBoard::AddContent(const CardContent& content, int columnId) {
    std::vector<std::string> files = content.files;
    if (!content.picture.empty()) {
        const std::string kept = KeepPastedPicture(content.picture, content.pictureType);
        if (kept.empty()) {
            UltraCanvasDialogManager::ShowWarning(Tr("The picture on the clipboard could not be kept."),
                                                  Tr("Sticker board"), nullptr, GetWindow());
            return;
        }
        files.push_back(kept);
    } else if (content.text.size() > kLongestNote) {
        const std::string kept = KeepPastedText(content.text);
        if (!kept.empty()) files.push_back(kept);
    }
    if (!files.empty()) {
        AddFiles(files, columnId);
        return;
    }
    if (content.text.empty()) return;
    const NoteText note = SplitNoteText(content.text);
    data_->SetCurrentDate(Today());
    const int cardId = data_->AddCard(columnId, note.title);
    if (cardId < 0) return;
    data_->SetCardDescription(cardId, note.body);
    CardsChanged(cardId);
}

// ===== THE CARD DIALOG =====

void UltraDesktopCategoryBoard::ShowNewCardDialog(int columnId) {
    const KanbanColumn* column = data_->FindColumn(columnId);
    UltraCanvasWindowBase* window = GetWindow();
    if (!column || !window) return;
    std::weak_ptr<UltraCanvasUIElement> alive = weak_from_this();
    ShowCardDialog(window, column->title.empty() ? Tr("New category") : column->title, CardDraft(), IconFolder(),
                   [this, alive, columnId](const CardDraft& draft) {
        if (!alive.expired()) SaveCard(-1, columnId, draft);
    });
}

void UltraDesktopCategoryBoard::ShowEditCardDialog(int cardId) {
    const KanbanCard* card = data_->FindCard(cardId);
    UltraCanvasWindowBase* window = GetWindow();
    if (!card || !window) return;
    board_->HideCardPreview();
    CardDraft draft;
    draft.title = card->title;
    draft.text = card->description;
    if (!card->link.empty()) draft.files.push_back(card->link);
    draft.assignee = card->assignee;
    draft.tags = card->tags;
    draft.priority = card->priority;
    draft.hasDueDate = card->hasDueDate;
    draft.dueDate = card->dueDate;
    std::weak_ptr<UltraCanvasUIElement> alive = weak_from_this();
    ShowCardDialog(window, "", draft, IconFolder(), [this, alive, cardId](const CardDraft& edited) {
        if (!alive.expired()) SaveCard(cardId, -1, edited);
    });
}

void UltraDesktopCategoryBoard::SaveCard(int cardId, int columnId, const CardDraft& draft) {
    const KanbanCard* edited = data_->FindCard(cardId);
    if (edited) columnId = edited->columnId;
    if (!data_->FindColumn(columnId)) return;
    data_->SetCurrentDate(Today());
    const std::string before = edited ? edited->link : std::string();

    // The file that is this card's: the one it had, else the only one.
    // Each of several others is a card of its own.
    std::string own;
    if (!before.empty() && std::find(draft.files.begin(), draft.files.end(), before) != draft.files.end()) own = before;
    else if (draft.files.size() == 1) own = draft.files.front();

    const auto setDetails = [this, &draft](int id) {
        data_->SetCardAssignee(id, draft.assignee);
        data_->SetCardTags(id, draft.tags);
        data_->SetCardPriority(id, draft.priority);
        if (draft.hasDueDate) data_->SetCardDueDate(id, draft.dueDate);
        else data_->ClearCardDueDate(id);
    };

    NoteText note{draft.title, draft.text};
    if (note.title.empty()) {
        if (!own.empty()) note.title = DisplayName(own);
        else if (!note.body.empty()) note = SplitNoteText(note.body);
    }
    int last = -1;
    const int present = edited ? -1 : FileCard(own);
    if (present >= 0) {
        // A file that is on the board already keeps its card, which comes
        // here. Only what was typed replaces what the card had.
        data_->MoveCard(present, columnId);
        if (!draft.title.empty()) data_->SetCardTitle(present, draft.title);
        if (!draft.text.empty()) data_->SetCardDescription(present, draft.text);
        if (!draft.assignee.empty()) data_->SetCardAssignee(present, draft.assignee);
        if (!draft.tags.empty()) data_->SetCardTags(present, draft.tags);
        if (draft.priority != KanbanPriority::NoPriority) data_->SetCardPriority(present, draft.priority);
        if (draft.hasDueDate) data_->SetCardDueDate(present, draft.dueDate);
        missing_.erase(own);
        last = present;
    } else if (edited || !own.empty() || !note.title.empty()) {
        const int id = edited ? cardId : data_->AddCard(columnId, note.title);
        if (!note.title.empty()) data_->SetCardTitle(id, note.title);
        data_->SetCardDescription(id, note.body);
        data_->SetCardLink(id, own);
        missing_.erase(own);
        setDetails(id);
        last = id;
    }
    for (const std::string& path : draft.files) {
        if (path.empty() || path == own) continue;
        missing_.erase(path);
        int id = FileCard(path);
        if (id >= 0) {
            data_->MoveCard(id, columnId);
        } else {
            id = data_->AddCard(columnId, DisplayName(path));
            if (id < 0) continue;
            data_->SetCardLink(id, path);
            setDetails(id);
        }
        last = id;
    }
    // A pasted picture taken off its only card is on no other program's
    // list: to the trash with it, not lost and not left lying.
    if (IsBoardFile(before) && FileCard(before) < 0) {
        std::string error;
        if (!TrashAvailable() || !MoveToTrash(before, error)) DropBoardFile(before);
    }
    CardsChanged(last);
}

std::string UltraDesktopCategoryBoard::CardFile(int cardId) const {
    const KanbanCard* card = data_->FindCard(cardId);
    if (!card || card->link.empty()) return "";
    std::error_code ec;
    if (!fs::exists(PathFromUtf8(card->link), ec)) return "";   // the file has gone
    return card->link;
}

void UltraDesktopCategoryBoard::OpenCardFile(int cardId) {
    const std::string path = CardFile(cardId);
    if (path.empty()) return;
    std::string error;
    if (!FileAssociations::OpenWithDefaultApplication({path}, error)) {
        debugOutput << "UltraDesktop: could not open " << path << ": " << error << std::endl;
    }
}

// ===== THE CONTEXT MENU =====

void UltraDesktopCategoryBoard::ShowContextMenu(int cardId, int columnId, const Point2Di& windowPos) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    board_->HideCardPreview();
    menu_ = std::make_shared<UltraCanvasMenu>("CategoryBoard.Menu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);

    const KanbanCard* card = cardId >= 0 ? data_->FindCard(cardId) : nullptr;
    if (card) {
        const std::string file = CardFile(cardId);
        menu_->AddItem(MenuItemData::Header(card->title.empty() ? Tr("Note") : card->title));
        if (!file.empty()) {
            menu_->AddItem(MenuItemData::Action(Tr("Open"), [this, cardId]() { OpenCardFile(cardId); }));
            menu_->AddItem(MenuItemData::Action(Tr("Edit"), [this, cardId]() { ShowEditCardDialog(cardId); }));
            menu_->AddItem(MenuItemData::Action(Tr("Copy"), [this, cardId]() { CopyCard(cardId); }));
            menu_->AddItem(MenuItemData::ActionWithShortcut(
                    TrashAvailable() ? Tr("Delete (move to the trash)") : Tr("Delete"), "Delete",
                    [this, cardId]() { DeleteCardFile(cardId); }));
            // A pasted picture is nowhere but here: it is deleted or stays.
            if (!IsBoardFile(file)) {
                menu_->AddItem(MenuItemData::Action(Tr("Remove from the board"),
                                                    [this, cardId]() { RemoveCard(cardId); }));
            }
        } else {
            // A note, or a file that has gone: its text, and the card.
            menu_->AddItem(MenuItemData::Action(Tr("Edit"), [this, cardId]() { ShowEditCardDialog(cardId); }));
            menu_->AddItem(MenuItemData::Action(Tr("Copy"), [this, cardId]() { CopyCard(cardId); }));
            menu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), "Delete",
                                                            [this, cardId]() { DeleteNote(cardId); }));
        }
        // The same as dragging it onto another category.
        std::vector<MenuItemData> targets;
        for (const KanbanColumn& column : data_->GetColumns()) {
            if (column.id == card->columnId) continue;
            const int target = column.id;
            targets.push_back(MenuItemData::Action(column.title, [this, cardId, target]() { MoveCardTo(cardId, target); }));
        }
        if (!targets.empty()) menu_->AddItem(MenuItemData::Submenu(Tr("Move to"), targets));
        menu_->AddItem(MenuItemData::Separator());
    } else if (columnId >= 0) {
        menu_->AddItem(MenuItemData::Action(Tr("Paste here"), [this, columnId]() { Paste(columnId); }));
        menu_->AddItem(MenuItemData::Action(Tr("Rename category"), [this, columnId]() {
            board_->BeginColumnRename(columnId);
        }));
        menu_->AddItem(MenuItemData::Action(Tr("Add category"), [this]() { AddCategory(); }));
        menu_->AddItem(MenuItemData::Separator());
    }

    // Display: how cards show their files, and the hover preview's size.
    std::vector<MenuItemData> display;
    for (const DisplayChoice& choice : kDisplays) {
        const std::string key = choice.key;
        display.push_back(MenuItemData::Radio(DisplayLabel(key), 1, display_ == key, [this, key]() { SetDisplay(key); }));
    }
    display.push_back(MenuItemData::Separator());
    std::vector<MenuItemData> previews;
    for (const PreviewChoice& choice : kPreviews) {
        const std::string key = choice.key;
        previews.push_back(MenuItemData::Radio(PreviewLabel(key), 2, hoverPreview_ == key,
                                               [this, key]() { SetHoverPreview(key); }));
    }
    display.push_back(MenuItemData::Submenu(Tr("Mouse hover preview"), previews));
    menu_->AddItem(MenuItemData::Submenu(Tr("Display"), display));

    PopupElementSettings settings;
    menu_->OpenMenu(windowPos, *window, settings);
}

void UltraDesktopCategoryBoard::CopyCard(int cardId) {
    const std::string file = CardFile(cardId);
    if (!file.empty()) {
        // As the file manager copies it: pasted there, the file is copied.
        if (auto* clipboard = GetClipboard()) clipboard->SetFiles({file});
        return;
    }
    const KanbanCard* card = data_->FindCard(cardId);
    if (!card) return;
    // A pasted text whose first line was cut for the title is in the
    // description whole (SplitNoteText).
    std::string text = card->title;
    const std::string cut = "\u2026";
    const bool whole = text.size() > cut.size() && text.compare(text.size() - cut.size(), cut.size(), cut) == 0 &&
                       card->description.compare(0, text.size() - cut.size(), text, 0, text.size() - cut.size()) == 0;
    if (whole) text = card->description;
    else if (!card->description.empty()) text += (text.empty() ? "" : "\n") + card->description;
    SetClipboardText(text);
}

void UltraDesktopCategoryBoard::DeleteCardFile(int cardId) {
    const std::string file = CardFile(cardId);
    if (file.empty()) return;
    const bool trash = TrashAvailable();
    const std::string question = trash ? TrF("Move \"{0}\" to the {1}?", DisplayName(file), TrashDisplayName())
                                       : TrF("Delete \"{0}\" for good? It cannot be brought back.", DisplayName(file));
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Sticker board"), [this, cardId, file, trash](bool yes) {
        if (!yes) return;
        std::string error;
        bool gone = false;
        if (trash) {
            gone = MoveToTrash(file, error);
        } else {
            std::error_code ec;
            fs::remove_all(PathFromUtf8(file), ec);
            gone = !ec;
            if (ec) error = ec.message();
        }
        if (!gone) {
            UltraCanvasDialogManager::ShowWarning(TrF("\"{0}\" was not deleted: {1}", DisplayName(file), error),
                                                  Tr("Sticker board"), nullptr, GetWindow());
            return;
        }
        RemoveCard(cardId);
    }, GetWindow());
}

void UltraDesktopCategoryBoard::DeleteNote(int cardId) {
    const KanbanCard* card = data_->FindCard(cardId);
    if (!card) return;
    const std::string question = card->title.empty() ? Tr("Delete this note?")
                                                     : TrF("Delete the note \"{0}\"?", card->title);
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Sticker board"), [this, cardId](bool yes) {
        if (yes) RemoveCard(cardId);
    }, GetWindow());
}

void UltraDesktopCategoryBoard::RemoveCard(int cardId) {
    board_->HideCardPreview();
    if (board_->GetSelectedCardId() == cardId) board_->SelectCard(-1);
    if (!data_->RemoveCard(cardId)) return;
    SaveBoard();
    board_->InvalidateLayout();
    board_->RequestRedraw();
}

void UltraDesktopCategoryBoard::MoveCardTo(int cardId, int columnId) {
    if (!data_->MoveCard(cardId, columnId)) return;
    board_->ScrollToCard(cardId);
    SaveBoard();
    board_->InvalidateLayout();
    board_->RequestRedraw();
}

// ===== THE HOVER PREVIEW =====

void UltraDesktopCategoryBoard::StopHoverTimer() {
    if (hoverTimer_ == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(hoverTimer_);
    hoverTimer_ = InvalidTimerId;
}

void UltraDesktopCategoryBoard::OnCardHover(int cardId) {
    hoverCardId_ = cardId;
    restingCardId_ = -1;
    StopHoverTimer();
    // Made while the pointer is still on its way, so the preview is there
    // the moment the pointer stops (a PDF's page takes a moment).
    if (cardId >= 0 && !CardFile(cardId).empty()) PrepareHoverPreview(cardId, /*show=*/false);
}

void UltraDesktopCategoryBoard::OnCardPointerMoved(int cardId) {
    if (cardId != hoverCardId_ || CardFile(cardId).empty()) return;
    // Open already: moving on the card keeps it.
    if (board_->GetPreviewCardId() == cardId) return;
    restingCardId_ = -1;
    StopHoverTimer();
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    hoverTimer_ = app->StartTimer(kHoverRestMs, /*periodic=*/false, [this, cardId](TimerId) {
        hoverTimer_ = InvalidTimerId;
        if (hoverCardId_ != cardId) return;
        restingCardId_ = cardId;
        PrepareHoverPreview(cardId, /*show=*/true);
    });
}

void UltraDesktopCategoryBoard::PrepareHoverPreview(int cardId, bool show) {
    const std::string path = CardFile(cardId);
    if (path.empty()) return;
    const float size = PreviewSize();
    const int pixels = static_cast<int>(size);
    const std::string key = std::to_string(pixels) + "|" + path;
    auto ready = previews_.find(key);
    if (ready != previews_.end()) {
        if (show) board_->ShowCardPreview(cardId, ready->second, size);
        return;
    }
    if (previewPending_.count(key)) return;   // shown when it arrives
    previewPending_.insert(key);
    const std::string icons = IconFolder();
    work_.Run<std::shared_ptr<UCPixmap>>(
        [path, pixels, icons]() { return BoardPicture(path, pixels, icons); },
        [this, key, cardId, size](std::shared_ptr<UCPixmap> pixmap) {
            previewPending_.erase(key);
            if (!pixmap) return;
            previews_[key] = pixmap;
            // Shown only once the pointer has come to rest on that card.
            if (hoverCardId_ == cardId && restingCardId_ == cardId)
                board_->ShowCardPreview(cardId, pixmap, size);
        });
}

void UltraDesktopCategoryBoard::SaveBoard() {
    if (!desktop_) return;
    desktop_->Settings().categoryBoard.board = data_->ToJSON(/*pretty=*/false);
    desktop_->SaveSettings();
}

std::shared_ptr<UCPixmap> UltraDesktopCategoryBoard::Thumbnail(const KanbanCard& card) {
    const std::string& path = card.link;   // a file's card keeps its path there
    if (path.empty()) return nullptr;
    auto ready = thumbnails_.find(path);
    if (ready != thumbnails_.end()) return ready->second;
    if (pending_.count(path) || missing_.count(path)) return nullptr;
    pending_.insert(path);
    const std::string icons = IconFolder();
    // Off the UI thread: a photo decodes, the system is asked for an icon.
    work_.Run<std::shared_ptr<UCPixmap>>(
        [path, icons]() { return BoardPicture(path, kThumbnailPixels, icons); },
        [this, path](std::shared_ptr<UCPixmap> pixmap) {
            pending_.erase(path);
            if (!pixmap) {
                missing_.insert(path);
                return;
            }
            thumbnails_[path] = pixmap;
            // The card grows to take the picture.
            board_->InvalidateLayout();
            board_->RequestRedraw();
        });
    return nullptr;
}

} // namespace UltraDesktop
