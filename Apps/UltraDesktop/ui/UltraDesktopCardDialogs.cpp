// Apps/UltraDesktop/ui/UltraDesktopCardDialogs.cpp
// The Sticker board's category picker and card dialog. See the header.
// Version: 0.1.1 - the corners are the theme's
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopCardDialogs.h"

#include "UltraDesktopCategoryBoard.h"   // MakeFilePicture
#include "UltraDesktopPanelWork.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <sstream>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDesktop {
namespace {

constexpr float kGap = 8.0f;
constexpr float kCaptionHeight = 16.0f;
constexpr float kFieldHeight = 28.0f;

// The picker: its content's width, the buttons in a row, their least height
// (a header on the board is as low as 22, which is a poor thing to press)
// and the rows shown before the list scrolls.
constexpr float kPickerWidth = 520.0f;
constexpr int kPickerColumns = 3;
constexpr float kPickerButtonHeight = 34.0f;
constexpr int kPickerRows = 6;
constexpr size_t kPickerTiles = 5;
constexpr float kTileWidth = 88.0f;
constexpr float kTilePicture = 76.0f;

// The card dialog.
constexpr float kCardWidth = 560.0f;
constexpr float kTextHeight = 92.0f;
constexpr float kDropHeight = 172.0f;
constexpr float kRowPicture = 40.0f;

// A picture is made at twice the box it is shown in: sharp on a HiDPI
// screen.
constexpr int kPictureScale = 2;

std::string NameOf(const std::string& path) {
    fs::path p = PathFromUtf8(path);
    if (!p.has_filename()) p = p.parent_path();
    const std::string name = PathToUtf8(p.filename());
    return name.empty() ? path : name;
}

bool Blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

std::string Trimmed(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::shared_ptr<UltraCanvasContainer> MakeBox(const std::string& id, float width, float height) {
    auto box = CreateContainer(id, 0, 0, width, height);
    box->SetBackgroundColor(Colors::Transparent);
    return box;
}

std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id, float height, const std::string& text,
                                           ThemeTextRole role = ThemeTextRole::Body,
                                           LabelVariant variant = LabelVariant::Body) {
    auto label = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, height, text);
    label->SetThemeVariant(variant);
    label->SetFontSize(static_cast<float>(UltraCanvasTheme::Current().FontSize(role)));
    label->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
    return label;
}

// A file's picture, made on a worker of `work`'s and shown when it is there.
// The element may have gone by then (a row taken off the list).
void ShowFilePicture(UltraDesktopPanelWork& work, const std::shared_ptr<UltraCanvasImageElement>& element,
                     const std::string& path, float box, const std::string& icons,
                     std::function<void(const std::shared_ptr<UCPixmap>&)> done = nullptr) {
    const int pixels = static_cast<int>(box) * kPictureScale;
    work.Run<std::shared_ptr<UCPixmap>>(
        [path, pixels, icons]() { return MakeFilePicture(path, pixels, icons); },
        [shown = std::weak_ptr<UltraCanvasImageElement>(element), done](std::shared_ptr<UCPixmap> pixmap) {
            if (auto image = shown.lock()) image->LoadFromPixmap(pixmap);
            if (done) done(pixmap);
        });
}

// ===== THE PICKER'S PREVIEW =====

// The files as tiles, each a picture over its name; the last tile counts
// those there is no room for.
std::shared_ptr<UltraCanvasContainer> FilePreview(const std::vector<std::string>& files,
                                                  UltraDesktopPanelWork& work, const std::string& icons) {
    auto row = MakeBox("CardPicker.Files", kPickerWidth, kTilePicture + 28);
    row->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    const size_t shown = files.size() > kPickerTiles ? kPickerTiles - 1 : files.size();
    for (size_t i = 0; i < shown; ++i) {
        const std::string id = "CardPicker.File" + std::to_string(i);
        auto tile = MakeBox(id, kTileWidth, kTilePicture + 22);
        tile->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        tile->layoutItem.SetFlexShrink(0);
        auto picture = std::make_shared<UltraCanvasImageElement>(id + ".Picture", kTileWidth, kTilePicture);
        picture->SetFitMode(ImageFitMode::Contain);
        picture->SetAccessibleName(NameOf(files[i]));
        picture->layoutItem.SetFlexShrink(0);
        tile->AddChild(picture);
        auto name = MakeText(id + ".Name", 18, NameOf(files[i]), ThemeTextRole::Small);
        name->SetElementSize(Size2Df(kTileWidth, 18));
        name->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
        name->SetTooltip(files[i]);
        tile->AddChild(name);
        row->AddChild(tile);
        ShowFilePicture(work, picture, files[i], kTilePicture, icons);
    }
    if (shown < files.size()) {
        auto more = MakeText("CardPicker.More", 24, TrF("{0} more", files.size() - shown), ThemeTextRole::Body,
                             LabelVariant::Muted);
        more->SetElementSize(Size2Df(kTileWidth, 24));
        more->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
        row->AddChild(more);
    }
    return row;
}

std::shared_ptr<UltraCanvasContainer> PicturePreview(const CardContent& content) {
    constexpr float height = 150.0f;
    auto box = MakeBox("CardPicker.PictureBox", kPickerWidth, height);
    box->layout.SetFlexRow();
    auto picture = std::make_shared<UltraCanvasImageElement>("CardPicker.Picture", kPickerWidth, height);
    picture->SetFitMode(ImageFitMode::ScaleDown);
    picture->SetAccessibleName(Tr("Preview of the content"));
    picture->LoadFromImage(UCImage::LoadFromMemory(content.picture));
    box->AddChild(picture);
    return box;
}

// The text as the note it becomes: its title, and the first lines under it.
std::shared_ptr<UltraCanvasContainer> TextPreview(const std::string& text) {
    const NoteText note = SplitNoteText(text);
    const float bodyHeight = note.body.empty() ? 0.0f : 62.0f;
    const float height = 20 + (bodyHeight > 0 ? bodyHeight + 4 : 0) + 2 * kGap + 2;
    const ThemeRoles& r = UltraCanvasTheme::Current().roles;
    auto box = MakeBox("CardPicker.Note", kPickerWidth, height);
    box->SetBackgroundColor(r.well);
    box->SetBorders(1, r.line, ThemeRadius::Control);
    box->SetPadding(kGap);
    box->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    auto title = MakeText("CardPicker.NoteTitle", 20, note.title);
    title->SetFontWeight(FontWeight::Bold);
    title->layoutItem.SetFlexShrink(0);
    box->AddChild(title);
    if (bodyHeight > 0) {
        // The start is enough: a long text is not laid out whole for four
        // lines of it.
        std::string start = note.body.substr(0, 600);
        while (!start.empty() && (static_cast<unsigned char>(start.back()) & 0xC0) == 0x80) start.pop_back();
        if (start.size() < note.body.size() && !start.empty() && static_cast<unsigned char>(start.back()) >= 0xC0)
            start.pop_back();
        auto body = MakeText("CardPicker.NoteBody", bodyHeight, start, ThemeTextRole::Caption, LabelVariant::Muted);
        body->SetWrap(TextWrap::WrapWordChar);
        body->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
        body->layoutItem.SetFlexShrink(0);
        box->AddChild(body);
    }
    return box;
}

struct PickerState {
    UltraDesktopPanelWork work;
    UltraCanvasModalDialog* dialog = nullptr;   // the window that holds this through its buttons
    bool chosen = false;
    int columnId = kNewCategory;

    void Choose(int id) {
        chosen = true;
        columnId = id;
        dialog->CloseDialog(DialogResult::OK);
    }
};

} // namespace

void ShowCategoryPicker(UltraCanvasWindowBase* parent, const CardContent& content,
                        const std::vector<CategoryChoice>& categories, int preferred,
                        const std::string& icons, std::function<void(int)> onChosen) {
    DialogConfig config;
    config.title = Tr("Paste onto the Sticker board");
    config.message = Tr("Select the category you want to paste the content to.");
    config.dialogType = DialogType::Information;   // Custom has no content area and no footer
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    config.width = static_cast<int>(kPickerWidth) + 40;
    config.height = 320;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->SetIconVisible(false);
    auto state = std::make_shared<PickerState>();
    state->dialog = dialog.get();

    // What is being pasted.
    std::shared_ptr<UltraCanvasContainer> preview;
    if (!content.files.empty()) preview = FilePreview(content.files, state->work, icons);
    else if (!content.picture.empty()) preview = PicturePreview(content);
    else if (!content.text.empty()) preview = TextPreview(content.text);
    if (preview) {
        preview->layoutItem.SetFlexShrink(0);
        dialog->AddDialogElement(preview);
    }

    // The categories, as they look on the board.
    UltraCanvasButton* first = nullptr;
    if (!categories.empty()) {
        const int rows = (static_cast<int>(categories.size()) + kPickerColumns - 1) / kPickerColumns;
        const bool scrolls = rows > kPickerRows;
        const float buttonWidth = std::floor((kPickerWidth - (scrolls ? 18 : 0) - (kPickerColumns - 1) * kGap) /
                                             kPickerColumns);
        // Half a row more where it scrolls, which shows that it does.
        const float shownRows = scrolls ? kPickerRows + 0.5f : static_cast<float>(rows);
        auto list = MakeBox("CardPicker.Categories", kPickerWidth,
                            shownRows * kPickerButtonHeight + (std::ceil(shownRows) - 1) * kGap);
        if (scrolls) {
            ContainerStyle style = list->GetContainerStyle();
            style.autoShowScrollbars = true;
            style.forceShowVerticalScrollbar = true;
            list->SetContainerStyle(style);
        }
        list->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(kGap)
            .SetFlexAlignContent(CSSLayout::AlignContent::Start);
        list->layoutItem.SetFlexShrink(0);
        for (const CategoryChoice& category : categories) {
            auto button = CreateButton("CardPicker.Category" + std::to_string(category.columnId), 0, 0, buttonWidth,
                                       kPickerButtonHeight, category.caption);
            ButtonStyle look = category.look;
            look.cornerRadius = std::min(look.cornerRadius, kPickerButtonHeight / 2);
            // The ring of the one in focus lies on the dialog, not the board.
            look.focusedColor = UltraCanvasTheme::Current().roles.ink;
            button->SetStyle(look);
            // The board's colours, which are the person's, in every look.
            button->SetFollowTheme(false);
            button->SetGrowToFitText(false);
            button->SetTooltip(category.caption);
            button->layoutItem.SetFlexShrink(0).SetFlexGrow(0);
            button->onClick = [state, id = category.columnId]() { state->Choose(id); };
            if (!first || category.columnId == preferred) first = button.get();
            list->AddChild(button);
        }
        dialog->AddDialogElement(list);
    }

    auto add = CreateButton("CardPicker.AddCategory", 0, 0, 130, 32, Tr("+ Add category"));
    add->SetTooltip(Tr("Paste into a new category"));
    add->onClick = [state]() { state->Choose(kNewCategory); };
    dialog->AddFooterElement(add);
    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->SetFollowTheme(true);
    if (!first) first = add.get();

    UltraCanvasModalDialog* window = dialog.get();
    UltraCanvasDialogManager::ShowDialog(dialog, [state, onChosen](DialogResult) {
        if (state->chosen && onChosen) onChosen(state->columnId);
    }, parent);
    window->SetFocusedElement(first);
}

// ===== THE CARD DIALOG =====

bool CardDraft::Empty() const {
    return files.empty() && Blank(title) && Blank(text);
}

namespace {

std::string PriorityLabel(KanbanPriority priority) {
    switch (priority) {
        case KanbanPriority::Low:    return Tr("Low");
        case KanbanPriority::Normal: return Tr("Normal");
        case KanbanPriority::High:   return Tr("High");
        case KanbanPriority::Urgent: return Tr("Urgent");
        default:                     return TrC("priority", "None");
    }
}

// The open dialog. Its closures hold this; it holds none of the dialog's
// elements, only where they are.
struct CardDialog {
    UltraDesktopPanelWork work;
    std::string icons;
    std::vector<std::string> files;      // as they are listed
    std::vector<std::string> pasted;     // the board's own files made here
    std::map<std::string, std::shared_ptr<UCPixmap>> pictures;
    bool saving = false;
    bool dropping = false;               // files are being dragged over the dialog
    bool problem = false;                // the hint line names one
    int rowSerial = 0;
    CardDraft draft;

    UltraCanvasModalDialog* window = nullptr;
    UltraCanvasTextInput* title = nullptr;
    UltraCanvasTextArea* text = nullptr;
    UltraCanvasDropdown* priority = nullptr;
    UltraCanvasDatePicker* due = nullptr;
    UltraCanvasTextInput* assignee = nullptr;
    UltraCanvasTextInput* tags = nullptr;
    UltraCanvasContainer* drop = nullptr;    // the drop area
    UltraCanvasContainer* invite = nullptr;  // in it while there is no file
    UltraCanvasContainer* list = nullptr;    // in it once there is one
    UltraCanvasLabel* hint = nullptr;        // under it: a word about several files, or a problem
};

void SetHint(CardDialog& d, const std::string& text, bool problem) {
    d.problem = problem;
    d.hint->SetText(text);
    if (problem) d.hint->SetTextColor(UltraCanvasTheme::Current().roles.danger);
    else d.hint->SetThemeVariant(LabelVariant::Muted);
}

// The drop area's frame: dashed, and in the accent while files hover the
// dialog.
void ApplyDropLook(CardDialog& d) {
    const ThemeRoles& r = UltraCanvasTheme::Current().roles;
    d.drop->SetBackgroundColor(d.dropping ? r.accentSoft : r.well);
    d.drop->SetBorders(d.dropping ? 2.0f : 1.5f, d.dropping ? r.accent : r.lineStrong, 8.0f,
                       UCDashPattern({6.0, 4.0}));
    d.drop->RequestRedraw();
}

// The hint line as it is without a problem: a word about several files.
void ShowUsualHint(CardDialog& d) {
    SetHint(d, d.files.size() > 1 ? Tr("Each file becomes a card of its own, the text a note.") : std::string(), false);
}

void FillFiles(const std::shared_ptr<CardDialog>& d);

void RemoveFile(const std::shared_ptr<CardDialog>& d, const std::string& path) {
    d->files.erase(std::remove(d->files.begin(), d->files.end(), path), d->files.end());
    // The row - with the button that was pressed in it - goes after the
    // click, not inside it.
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([open = std::weak_ptr<CardDialog>(d)]() {
            if (auto dialog = open.lock()) FillFiles(dialog);
        });
    }
}

// The files as rows, the newest on top: the picture, the name, the button
// that takes it off.
void FillFiles(const std::shared_ptr<CardDialog>& d) {
    d->list->ClearChildren();
    const bool any = !d->files.empty();
    for (auto file = d->files.rbegin(); file != d->files.rend(); ++file) {
        const std::string& path = *file;
        const std::string id = "CardDialog.File" + std::to_string(d->rowSerial++);
        auto row = MakeBox(id, 0, kRowPicture + 4);
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowPicture + 4));
        row->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexShrink(0);
        auto picture = std::make_shared<UltraCanvasImageElement>(id + ".Picture", kRowPicture * 1.4f, kRowPicture);
        picture->SetFitMode(ImageFitMode::Contain);
        picture->SetAccessibleName(NameOf(path));
        picture->layoutItem.SetFlexShrink(0);
        row->AddChild(picture);
        auto name = MakeText(id + ".Name", 20, NameOf(path));
        name->SetTooltip(path);
        name->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->AddChild(name);
        auto remove = CreateButton(id + ".Remove", 0, 0, 26, 26, "\u2715");
        remove->SetTooltip(TrF("Take \"{0}\" off the card", NameOf(path)));
        remove->layoutItem.SetFlexShrink(0);
        remove->onClick = [d, path]() { RemoveFile(d, path); };
        row->AddChild(remove);
        d->list->AddChild(row);

        auto ready = d->pictures.find(path);
        if (ready != d->pictures.end()) {
            picture->LoadFromPixmap(ready->second);
        } else {
            CardDialog* dialog = d.get();   // the answer comes only while it is there
            ShowFilePicture(d->work, picture, path, kRowPicture, d->icons,
                            [dialog, path](const std::shared_ptr<UCPixmap>& pixmap) { dialog->pictures[path] = pixmap; });
        }
    }
    d->invite->SetVisible(!any);
    d->list->SetVisible(any);
    // A card with one file is called as the file, unless a title is typed.
    d->title->SetPlaceholder(d->files.size() == 1 ? NameOf(d->files.front()) : Tr("Title of the card"));
    ShowUsualHint(*d);
    d->drop->InvalidateLayout();
    d->window->RequestRedraw();
}

void AddFiles(const std::shared_ptr<CardDialog>& d, const std::vector<std::string>& paths) {
    for (const std::string& path : paths) {
        if (!path.empty() && std::find(d->files.begin(), d->files.end(), path) == d->files.end())
            d->files.push_back(path);
    }
    FillFiles(d);
}

bool IsTextField(const CardDialog& d, const UltraCanvasUIElement* element) {
    return element && (element == d.title || element == d.text || element == d.assignee || element == d.tags ||
                       (element->GetParentContainer() && element->GetParentContainer() == d.due));
}

// The clipboard into the card: files and a picture to its files, a text to
// the field that is being typed in - or, with none, to the card's text. A
// text of several lines pasted into the title of an empty card is the whole
// note, not one long title. False: a text, for that field to take itself
// (`key`: the paste key was pressed, which the field gets next).
bool PasteIntoCard(const std::shared_ptr<CardDialog>& d, bool key) {
    CardContent content = ReadCardContent(GetClipboard());
    if (content.Empty()) {
        SetHint(*d, Tr("There is nothing on the clipboard to paste."), true);
        return true;
    }
    std::string made;
    if (!content.picture.empty()) {
        made = KeepPastedPicture(content.picture, content.pictureType);
        if (made.empty()) {
            SetHint(*d, Tr("The picture on the clipboard could not be kept."), true);
            return true;
        }
    } else if (content.text.size() > kLongestNote) {
        made = KeepPastedText(content.text);
    }
    if (!made.empty()) {
        d->pasted.push_back(made);
        content.files.push_back(made);
    }
    if (!content.files.empty()) {
        AddFiles(d, content.files);
        return true;
    }
    // Nothing typed yet: as the board makes a note of it.
    const bool empty = Blank(d->title->GetText()) && Blank(d->text->GetText());
    const UltraCanvasUIElement* focused = d->window->GetFocusedElement();
    const bool wholeNote = empty && focused == d->title && Trimmed(content.text).find('\n') != std::string::npos;
    if (key && !wholeNote && IsTextField(*d, focused)) return false;
    if (empty) {
        const NoteText note = SplitNoteText(content.text);
        d->title->SetText(note.title);
        d->text->SetText(note.body);
    } else {
        const std::string before = d->text->GetText();
        d->text->SetText(Blank(before) ? content.text : before + "\n" + content.text);
    }
    ShowUsualHint(*d);
    return true;
}

CardDraft Collect(const CardDialog& d) {
    CardDraft draft;
    draft.title = Trimmed(d.title->GetText());
    draft.text = Trimmed(d.text->GetText());
    draft.files = d.files;
    draft.assignee = Trimmed(d.assignee->GetText());
    std::stringstream tags(d.tags->GetText());
    for (std::string tag; std::getline(tags, tag, ',');) {
        tag = Trimmed(tag);
        if (!tag.empty()) draft.tags.push_back(tag);
    }
    draft.priority = static_cast<KanbanPriority>(std::max(0, d.priority->GetSelectedIndex()));
    const UCDate day = d.due->GetSelectedDate();
    draft.hasDueDate = !day.IsEmpty() && day.IsValid();
    if (draft.hasDueDate) draft.dueDate = GanttDate(day.year, day.month, day.day);
    return draft;
}

// A field under its caption.
std::shared_ptr<UltraCanvasContainer> Captioned(const std::string& id, const std::string& caption,
                                                const std::shared_ptr<UltraCanvasUIElement>& field, float fieldHeight) {
    auto box = MakeBox(id, 0, kCaptionHeight + 2 + fieldHeight);
    box->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kCaptionHeight + 2 + fieldHeight));
    box->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    auto label = MakeText(id + ".Caption", kCaptionHeight, caption, ThemeTextRole::Caption, LabelVariant::Muted);
    label->layoutItem.SetFlexShrink(0);
    box->AddChild(label);
    field->SetAccessibleName(caption);
    field->layoutItem.SetFlexShrink(0);
    box->AddChild(field);
    box->layoutItem.SetFlexShrink(0);
    return box;
}

} // namespace

void ShowCardDialog(UltraCanvasWindowBase* parent, const std::string& category, const CardDraft& draft,
                    const std::string& icons, std::function<void(const CardDraft&)> onSave) {
    const bool editing = category.empty();
    DialogConfig config;
    config.title = editing ? Tr("Edit card") : TrF("Add a card to \"{0}\"", category);
    config.dialogType = DialogType::Information;   // Custom has no content area and no footer
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    config.width = static_cast<int>(kCardWidth) + 40;
    config.height = 500;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->SetIconVisible(false);
    dialog->SetMessageVisible(false);

    auto d = std::make_shared<CardDialog>();
    d->window = dialog.get();
    d->icons = icons;
    d->files = draft.files;

    auto title = CreateTextInput("CardDialog.Title", 0, 0, 0, kFieldHeight);
    title->SetText(draft.title);
    d->title = title.get();
    dialog->AddDialogElement(Captioned("CardDialog.TitleBox", Tr("Title"), title, kFieldHeight));

    auto text = std::make_shared<UltraCanvasTextArea>("CardDialog.Text", 0, 0, 0, kTextHeight);
    text->SetWordWrap(true);
    text->SetShowLineNumbers(false);
    text->SetHighlightSyntax(false);
    text->SetText(draft.text, false);
    text->SetPlaceholder(Tr("Type or paste a text"));
    text->SetBorders(1, UltraCanvasTheme::Current().roles.lineStrong);
    d->text = text.get();
    dialog->AddDialogElement(Captioned("CardDialog.TextBox", Tr("Text"), text, kTextHeight));

    // ----- the drop area: an invitation, or the files; the two buttons -----
    auto drop = MakeBox("CardDialog.Drop", 0, kDropHeight);
    drop->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kDropHeight));
    drop->SetPadding(kGap);
    drop->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    drop->layoutItem.SetFlexShrink(0);
    d->drop = drop.get();

    auto invite = MakeBox("CardDialog.Invite", 0, 0);
    invite->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    invite->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    auto sign = std::make_shared<UltraCanvasImageElement>("CardDialog.DropIcon", 34, 34);
    sign->LoadFromFile(icons + "add-document.svg");
    sign->SetFitMode(ImageFitMode::Contain);
    sign->layoutItem.SetFlexShrink(0);
    invite->AddChild(sign);
    auto words = MakeText("CardDialog.DropText", 20, Tr("Drag and drop files here"));
    words->SetElementSize(Size2Df(kCardWidth - 4 * kGap, 20));
    words->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
    words->SetFontWeight(FontWeight::Bold);
    invite->AddChild(words);
    auto more = MakeText("CardDialog.DropMore", 18, Tr("or paste a file, a picture or a text"), ThemeTextRole::Caption,
                         LabelVariant::Muted);
    more->SetElementSize(Size2Df(kCardWidth - 4 * kGap, 18));
    more->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
    invite->AddChild(more);
    d->invite = invite.get();
    drop->AddChild(invite);

    auto list = MakeBox("CardDialog.Files", 0, 0);
    ContainerStyle scrolls = list->GetContainerStyle();
    scrolls.autoShowScrollbars = true;
    list->SetContainerStyle(scrolls);
    list->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    d->list = list.get();
    drop->AddChild(list);

    auto actions = MakeBox("CardDialog.DropActions", 0, kFieldHeight);
    actions->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kFieldHeight));
    actions->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    actions->layoutItem.SetFlexShrink(0);
    auto addFile = CreateButton("CardDialog.AddFile", 0, 0, 110, kFieldHeight, Tr("Add file"));
    addFile->SetTooltip(Tr("Choose documents, pictures or any other files"));
    addFile->layoutItem.SetFlexShrink(0);
    addFile->onClick = [d]() {
        FileDialogOptions options;
        options.title = Tr("Add file");
        options.parentWindow = d->window;
        UltraCanvasFileLoader::OpenMultipleFilesDialog(
            options, [open = std::weak_ptr<CardDialog>(d)](DialogResult result, const std::vector<std::string>& paths) {
                auto dialog = open.lock();
                if (dialog && result == DialogResult::OK) AddFiles(dialog, paths);
            });
    };
    actions->AddChild(addFile);
    auto paste = CreateButton("CardDialog.Paste", 0, 0, 110, kFieldHeight, Tr("Paste"));
    paste->SetTooltip(Tr("Add what is on the clipboard: files, a picture or a text"));
    paste->layoutItem.SetFlexShrink(0);
    paste->onClick = [d]() { PasteIntoCard(d, /*key=*/false); };
    actions->AddChild(paste);
    drop->AddChild(actions);
    dialog->AddDialogElement(drop);

    auto hint = MakeText("CardDialog.Hint", 18, "", ThemeTextRole::Caption, LabelVariant::Muted);
    hint->layoutItem.SetFlexShrink(0);
    d->hint = hint.get();
    dialog->AddDialogElement(hint);

    // ----- priority, due date, person, tags -----
    auto details = MakeBox("CardDialog.Details", 0, kCaptionHeight + 2 + kFieldHeight);
    details->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kCaptionHeight + 2 + kFieldHeight));
    details->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    details->layoutItem.SetFlexShrink(0);
    const auto addDetail = [&details](const std::string& id, const std::string& caption,
                                      const std::shared_ptr<UltraCanvasUIElement>& field) {
        auto box = Captioned(id, caption, field, kFieldHeight);
        box->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        details->AddChild(box);
    };
    auto priority = CreateDropdown("CardDialog.Priority", 0, 0, 0, kFieldHeight);
    for (int p = 0; p <= static_cast<int>(KanbanPriority::Urgent); ++p)
        priority->AddItem(PriorityLabel(static_cast<KanbanPriority>(p)));
    priority->SetSelectedIndex(static_cast<int>(draft.priority), /*runNotifications=*/false);
    d->priority = priority.get();
    addDetail("CardDialog.PriorityBox", Tr("Priority"), priority);
    auto due = CreateDatePicker("CardDialog.Due", 0, 0, 0, kFieldHeight);
    due->SetPlaceholder(Tr("No date"));
    if (draft.hasDueDate) {
        int year = 0, month = 0, day = 0;
        draft.dueDate.ToYMD(year, month, day);
        due->SetSelectedDate(UCDate(year, month, day));
    }
    d->due = due.get();
    addDetail("CardDialog.DueBox", Tr("Due date"), due);
    auto assignee = CreateTextInput("CardDialog.Assignee", 0, 0, 0, kFieldHeight);
    assignee->SetText(draft.assignee);
    d->assignee = assignee.get();
    addDetail("CardDialog.AssigneeBox", Tr("Assigned to"), assignee);
    auto tags = CreateTextInput("CardDialog.Tags", 0, 0, 0, kFieldHeight);
    std::string joined;
    for (const std::string& tag : draft.tags) joined += (joined.empty() ? "" : ", ") + tag;
    tags->SetText(joined);
    tags->SetTooltip(Tr("Separated by commas"));
    d->tags = tags.get();
    addDetail("CardDialog.TagsBox", Tr("Tags"), tags);
    dialog->AddDialogElement(details);

    dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->AddCustomButton(editing ? Tr("Save") : Tr("Add card"), DialogResult::OK, DialogButtonRole::Default,
                            [d]() { d->saving = true; });
    dialog->SetFollowTheme(true);
    ApplyDropLook(*d);
    sign->SetMaskColor(UltraCanvasTheme::Current().roles.inkMuted);
    const int themeHandler = UltraCanvasTheme::AddChangeHandler(
        [dialogState = d.get(), sign = sign.get()](const UltraCanvasTheme& theme) {
            ApplyDropLook(*dialogState);
            dialogState->text->SetBordersColor(theme.roles.lineStrong);
            sign->SetMaskColor(theme.roles.inkMuted);
        });
    // What was missing is there once something is typed.
    const auto typed = [d](const std::string&) {
        if (d->problem) ShowUsualHint(*d);
    };
    title->onTextChanged = typed;
    text->SetOnTextChanged(typed);
    FillFiles(d);

    // Files dropped anywhere on the dialog, and the paste key wherever the
    // focus is, before the element under the pointer or in focus has them.
    const auto setDropping = [](CardDialog& dialogState, bool on) {
        if (dialogState.dropping == on) return;
        dialogState.dropping = on;
        ApplyDropLook(dialogState);
    };
    dialog->InstallEventFilter("UltraDesktop.CardDialog", [d, setDropping](const UCEvent& event) {
        switch (event.type) {
            case UCEventType::DragEnter:
            case UCEventType::DragOver:
                setDropping(*d, true);
                return true;
            case UCEventType::DragLeave:
                setDropping(*d, false);
                return true;
            case UCEventType::Drop:
                setDropping(*d, false);
                if (!event.droppedFiles.empty()) AddFiles(d, event.droppedFiles);
                return true;
            case UCEventType::KeyDown:
                return IsPasteKey(event) && PasteIntoCard(d, /*key=*/true);
            default:
                return false;
        }
    }, {UCEventType::DragEnter, UCEventType::DragOver, UCEventType::DragLeave, UCEventType::Drop, UCEventType::KeyDown});

    // An empty card is not saved: the dialog stays and says what is missing.
    dialog->onWindowClosing = [d]() {
        if (!d->saving) return true;
        d->draft = Collect(*d);
        if (!d->draft.Empty()) return true;
        d->saving = false;
        SetHint(*d, Tr("Type a text, paste something or add a file first."), true);
        return false;
    };

    UltraCanvasModalDialog* window = dialog.get();
    UltraCanvasDialogManager::ShowDialog(dialog, [d, themeHandler, onSave](DialogResult) {
        UltraCanvasTheme::RemoveChangeHandler(themeHandler);
        // The pictures pasted here and not kept - all of them when cancelled
        // - have no card and no other name.
        for (const std::string& path : d->pasted) {
            const auto& kept = d->draft.files;
            if (!d->saving || std::find(kept.begin(), kept.end(), path) == kept.end()) DropBoardFile(path);
        }
        if (d->saving && onSave) onSave(d->draft);
    }, parent);
    window->SetFocusedElement(title.get());
}

} // namespace UltraDesktop
