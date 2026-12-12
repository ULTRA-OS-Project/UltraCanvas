// UltraCanvas/core/UltraCanvasStartPage.cpp
// See include/UltraCanvasStartPage.h.
// Version: 1.7.2 - the title set smaller for its column: a quarter point less until it fits
// Version: 1.7.1 - a caption, a heading and a title too long for their line go on to more lines; the
//                  hint, the notes and the status line break inside a word wider than their column
// Version: 1.7.0 - the page keeps its parts and lays them out again: every text at the theme's size,
//                  every part as tall as its text needs; onHeightChanged; AddTiles' texts whole
// Version: 1.6.0 - a recent tile's name in the theme's font, whole at any length: a row of tiles is as
//                  tall as its longest name needs, and fitted again when the theme changes
// Version: 1.5.0 - SetLogo: the application's logo above the title
// Version: 1.4.0 - SetRecentTiles with StartPageRecentTiles (nameFor)
// Version: 1.3.0 - AddActionBeside; recent tiles in a scrolled box past visibleRows
// Version: 1.2.0 - the title and hint in a column at the left; SetRecentTiles (pictures drawn one per tick), AddTiles
// Version: 1.1.1 - a recent entry too long for its button loses its middle, not its end
// Version: 1.1.0 - AddField, AddNote and AddButton; a section grows with its rows
// Version: 1.0.0
// Author: UltraCanvas Framework
#include "UltraCanvasStartPage.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasFilePreviews.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

namespace UltraCanvas {

namespace {

// What each part is at least - its height at the bundled 12 pt font, which
// the page was drawn for. A part is taller where its text needs it.
const int kTitleHeight = 32;
const int kHintHeight = 70;        // three lines: a path and what was wrong with it
const int kRow = UltraCanvasStartPage::RowHeight();
const int kRowPadding = 10;        // around a row's text, above and below together
const int kRowGap = 10;
const int kButtonPadding = 32;     // beside a button's text, left and right together
const int kCaptionGap = 8;         // between a field's caption and its input, at least
const int kBesideGap = 10;         // between the action and the button beside it
const int kHeadingHeight = 24;
const int kSideTitleHeight = 40;
const int kSideHintHeight = 160;   // eight lines in a column of its own
const int kNoteHeight = 40;        // the note under the action
const int kStatusHeight = 44;      // two lines
const int kTileTextHeight = 40;    // two lines under a tile's icon
const int kTileIcon = 40;
const int kLogoGap = 12;           // between the logo and the title under it
const int kLogoSmallest = 16;
// The title and the hint, in body sizes: 22 and 14 pt of the 12 pt body above
// the content, 30 and 15 pt in a column of their own.
const double kDrawnForBody = 12.0;   // the bundled font's size, which the pixel sizes were chosen at
const double kTitleTimes = 22.0 / 12.0;
const double kSideTitleTimes = 30.0 / 12.0;
const double kHintTimes = 14.0 / 12.0;
const double kSideHintTimes = 15.0 / 12.0;

// The pictures of the recent files, kept while the file is unchanged.
struct CachedPicture {
    std::filesystem::file_time_type written;
    std::shared_ptr<UCPixmap> picture;   // null: none could be drawn
};
std::map<std::string, CachedPicture>& PictureCache() {
    static std::map<std::string, CachedPicture> cache;
    return cache;
}

std::shared_ptr<UCPixmap> PictureOf(const std::string& path, int width, int height, bool& known) {
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(PathFromUtf8(path), ec);
    auto& cache = PictureCache();
    const auto hit = cache.find(path);
    if (hit != cache.end() && hit->second.written == written) { known = true; return hit->second.picture; }
    known = false;
    FileThumbnailRequest request;
    request.width = width;
    request.height = height;
    std::shared_ptr<UCPixmap> picture = CanRenderFileThumbnail(path) ? RenderFileThumbnailFromProvider(path, request)
                                                                     : nullptr;
    cache[path] = {written, picture};
    return picture;
}

// Draws the pictures one per tick, so the page shows at once and stays
// responsive while the files are read.
void DrawPicturesLater(std::vector<std::pair<std::string, std::weak_ptr<UltraCanvasImageElement>>> pending,
                       size_t next, int width, int height) {
    if (next >= pending.size()) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    app->StartTimer(1, false, [pending = std::move(pending), next, width, height](TimerId) mutable {
        if (auto image = pending[next].second.lock()) {
            bool known = false;
            if (auto picture = PictureOf(pending[next].first, width, height, known)) image->LoadFromPixmap(picture);
        }
        DrawPicturesLater(std::move(pending), next + 1, width, height);
    });
}

void Follow(const std::shared_ptr<UltraCanvasLabel>& label, LabelVariant variant) {
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
}

void Follow(const std::shared_ptr<UltraCanvasButton>& button, ButtonVariant variant) {
    button->SetThemeVariant(variant);
    button->SetFollowTheme(true);
}

// How tall `text` is in `font`: wrapped at `width` (0: one line). Measured on
// `ctx`; where there is none, by the letters.
int MeasuredTextHeight(IRenderContext* ctx, const std::string& text, const FontStyle& font, TextWrap wrap, bool insertHyphens,
                       int width) {
    const std::string measured = text.empty() ? std::string("Ag") : text;
    const bool wraps = wrap != TextWrap::WrapNone && width > 0;
    if (ctx) {
        TextLayoutKey key;
        key.text = measured;
        key.font = font;
        key.wrap = wrap;
        key.insertHyphens = insertHyphens;
        if (wraps) key.width = width;
        UltraCanvasTextLayoutCache layout;
        if (layout.Get(ctx, key)) {
            const int height = static_cast<int>(std::ceil(layout->GetLayoutHeight()));
            if (height > 0) return height;
        }
    }
    // A point is 4/3 px; a letter about half its size wide (a CJK one the
    // whole), a line 1.4 of it tall.
    const double px = font.fontSize * 4.0 / 3.0;
    double units = 0;
    for (size_t i = 0; i < measured.size();) {
        const unsigned char c = static_cast<unsigned char>(measured[i]);
        const size_t length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        units += length >= 3 ? 1.0 : 0.55;
        i += length;
    }
    const int lines = wraps ? std::max(1, static_cast<int>(std::ceil(units * px / width))) : 1;
    return static_cast<int>(std::ceil(lines * px * 1.4));
}

// How wide `text` is on one line in `font`.
int MeasuredTextWidth(IRenderContext* ctx, const std::string& text, const FontStyle& font) {
    if (text.empty()) return 0;
    if (ctx) {
        TextLayoutKey key;
        key.text = text;
        key.font = font;
        UltraCanvasTextLayoutCache layout;
        if (layout.Get(ctx, key)) return static_cast<int>(std::ceil(layout->GetLayoutWidth()));
    }
    double units = 0;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        const size_t length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        units += length >= 3 ? 1.0 : 0.6;
        i += length;
    }
    return static_cast<int>(std::ceil(units * font.fontSize * 4.0 / 3.0));
}

// A tile's text under its icon or picture: in the theme's body font, which it
// follows, centred and wrapped onto as many lines as it has - inside a word
// too long for one. The page gives it its height (FitTileGrid).
std::shared_ptr<UltraCanvasLabel> TileText(const std::string& id, const std::string& text, int width, bool bold) {
    auto label = CreateLabel(id, 0, 0, width, 0, text);
    if (bold) label->SetFontWeight(FontWeight::Bold);
    label->SetWrap(TextWrap::WrapWordChar);
    label->SetAlignment(TextAlignment::Center, VerticalAlignment::Top);
    label->layoutItem.SetFlexShrink(0);
    Follow(label, LabelVariant::Body);
    return label;
}

// The card a tile is: no header, its content centred, clicked as a whole
// (a press on the picture or the text as one on the rest).
std::shared_ptr<UltraCanvasCard> TileCard(const std::string& id, int width, int height, const std::string& tooltip,
                                          const std::string& name, std::function<void()> onClick) {
    auto card = CreateCard(id);
    card->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(width)), CSSLayout::Dimension::Px(static_cast<float>(height)));
    card->layoutItem.SetFlexShrink(0);
    card->GetContent()->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    card->SetTooltip(tooltip.empty() ? name : tooltip);
    card->SetAccessibleName(name);
    card->onClick = std::move(onClick);
    return card;
}

void ClickAsCard(const std::shared_ptr<UltraCanvasUIElement>& part, const std::shared_ptr<UltraCanvasCard>& card) {
    std::weak_ptr<UltraCanvasCard> weak = card;
    if (auto image = std::dynamic_pointer_cast<UltraCanvasImageElement>(part)) {
        image->SetClickable(true);
        image->onClick = [weak]() { if (auto c = weak.lock(); c && c->onClick) c->onClick(); };
    } else if (auto label = std::dynamic_pointer_cast<UltraCanvasLabel>(part)) {
        label->onClick = [weak]() { if (auto c = weak.lock(); c && c->onClick) c->onClick(); };
    }
}

void MoveTo(const std::shared_ptr<UltraCanvasUIElement>& element, int y) {
    element->SetElementAbsolutePosition(Point2Df(element->GetX(), static_cast<float>(y)));
}

} // namespace

UltraCanvasStartPage::UltraCanvasStartPage(const std::string& identifier, int width, int sideWidth)
    : UltraCanvasContainer(identifier, 0, 0, static_cast<float>(width), 0.0f), width_(width),
      sideWidth_(std::max(0, sideWidth)), y_(Margin()) {
    // Beside the content, the title is larger and the hint has the column's
    // height to wrap in; above it, the two take the content's width.
    const bool side = sideWidth_ > 0;
    const int columnWidth = side ? sideWidth_ : ContentWidth();
    title_ = CreateLabel(identifier + ".title", Margin(), 0, columnWidth, 0, "");
    title_->SetFontWeight(FontWeight::Bold);
    Follow(title_, LabelVariant::Heading);
    AddChild(title_);
    head_.push_back({title_, side ? 12 : 8, [this, side, columnWidth]() {
        // The title is one line and whole: where the theme's text is so
        // large that it would not fit its column, it is as large as fits -
        // the body size at least. A title too long even at that size goes
        // on to a second line; it is not cut.
        float size = Scaled(side ? kSideTitleTimes : kTitleTimes);
        title_->SetFontSize(size);
        title_->SetWrap(TextWrap::WrapNone);
        int natural = MeasuredTextWidth(Measure(), title_->GetText(), title_->GetStyle().fontStyle);
        if (natural > columnWidth) {
            const float least = Scaled(1.0);
            size = std::max(least, std::floor(size * static_cast<float>(columnWidth) / static_cast<float>(natural) * 4.0f) / 4.0f - 0.25f);
            title_->SetFontSize(size);
            natural = MeasuredTextWidth(Measure(), title_->GetText(), title_->GetStyle().fontStyle);
            // That size is by proportion, and a font's widths are not quite
            // in proportion to its size (each glyph sits on a whole pixel):
            // a quarter point less until the title does fit.
            while (natural > columnWidth && size > least) {
                size = std::max(least, size - 0.25f);
                title_->SetFontSize(size);
                natural = MeasuredTextWidth(Measure(), title_->GetText(), title_->GetStyle().fontStyle);
            }
            if (natural > columnWidth) title_->SetWrap(TextWrap::WrapWordChar);
        }
        return FitText(title_.get(), columnWidth, side ? kSideTitleHeight : kTitleHeight);
    }, {}});
    hint_ = CreateLabel(identifier + ".hint", Margin(), 0, columnWidth, 0, "");
    hint_->SetWrap(TextWrap::WrapWordChar);
    hint_->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    Follow(hint_, LabelVariant::Body);
    AddChild(hint_);
    head_.push_back({hint_, 14, [this, side, columnWidth]() {
        hint_->SetFontSize(Scaled(side ? kSideHintTimes : kHintTimes));
        return FitText(hint_.get(), columnWidth, side ? kSideHintHeight : kHintHeight);
    }, {}});
    Relayout();
}

float UltraCanvasStartPage::Scaled(double times) {
    // To a quarter point, like the theme's own sizes.
    return static_cast<float>(std::round(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body) * times * 4.0) / 4.0);
}

IRenderContext* UltraCanvasStartPage::Measure() {
    // A surface of the page's own: it is asked before the page is in a window.
    if (!measure_ && !measureTried_) {
        measureTried_ = true;
        measure_ = CreateRenderContext(Size2Di(8, 8), nullptr);
    }
    return measure_.get();
}

int UltraCanvasStartPage::TextHeight(const UltraCanvasLabel& label, int width) {
    const LabelStyle& style = label.GetStyle();
    // A little under the label's width: a text that only just fits a line
    // here may not on the window's own surface, and a line too many is
    // better than one cut.
    return MeasuredTextHeight(Measure(), label.GetText(), style.fontStyle, style.wrap, style.insertHyphens,
                              std::max(8, width - 2));
}

int UltraCanvasStartPage::FitText(UltraCanvasLabel* label, int width, int least) {
    const int height = std::max(least, TextHeight(*label, width));
    label->SetElementSize(Size2Df(static_cast<float>(width), static_cast<float>(height)));
    return height;
}

int UltraCanvasStartPage::RowNow() {
    // A button's text is the theme's body font, bold on the action.
    FontStyle font = UltraCanvasTheme::Current().Font(ThemeTextRole::Body);
    font.fontWeight = FontWeight::Bold;
    return std::max(kRow, MeasuredTextHeight(Measure(), "Ag", font, TextWrap::WrapNone, true, 0) + kRowPadding);
}

int UltraCanvasStartPage::ButtonTextWidth(UltraCanvasButton& button) {
    return MeasuredTextWidth(Measure(), button.GetText(), button.GetStyle().fontStyle) + kButtonPadding;
}

void UltraCanvasStartPage::Grow(int height) {
    y_ += height;
    // The layout's size, not the final bounds alone: the layout pass would
    // put those back.
    SetElementSize(Size2Df(static_cast<float>(width_), static_cast<float>(std::max(y_, sideBottom_) + Margin())));
}

int UltraCanvasStartPage::LayoutColumn(std::vector<Part>& parts, int y) {
    for (Part& part : parts) {
        const int height = part.fit ? part.fit() : static_cast<int>(part.element->GetHeight());
        MoveTo(part.element, y);
        for (const auto& other : part.beside) MoveTo(other, y);
        y += height + part.gap;
    }
    return y;
}

void UltraCanvasStartPage::Append(Part part) {
    parts_.push_back(std::move(part));
    Part& placed = parts_.back();
    const int height = placed.fit ? placed.fit() : static_cast<int>(placed.element->GetHeight());
    MoveTo(placed.element, y_);
    Grow(height + placed.gap);
}

void UltraCanvasStartPage::Relayout() {
    const int before = PreferredHeight();
    int y = LayoutColumn(head_, Margin());
    if (sideWidth_ > 0) {
        // The content starts at the top, beside the title.
        sideBottom_ = y;
        y = Margin();
    }
    y_ = LayoutColumn(parts_, y);
    Grow(0);
    if (PreferredHeight() != before && onHeightChanged) onHeightChanged();
}

void UltraCanvasStartPage::OnThemeChanged(const UltraCanvasTheme& theme) {
    // The parts take the theme's colours and fonts first; then each is as
    // tall as its text needs in them, and the ones under it move.
    UltraCanvasContainer::OnThemeChanged(theme);
    Relayout();
}

int UltraCanvasStartPage::LayoutSection(size_t index) {
    Section& section = sections_[index];
    // A caption wider than the width asked for, in the theme's font: every
    // caption of the section that much wider, so the inputs stay in line.
    section.captionGrowth = 0;
    for (const auto& caption : section.captions) {
        const int needs = MeasuredTextWidth(Measure(), caption.first->GetText(), caption.first->GetStyle().fontStyle) + kCaptionGap;
        section.captionGrowth = std::max(section.captionGrowth, needs - caption.second);
    }
    int y = 0;
    bool first = true;
    for (Part& row : section.rows) {
        // The next row goes under the last one, with a gap between rows.
        if (!first) y += kRowGap;
        first = false;
        // Placed first: a field's input is centred on a caption of more
        // than one line by the row's own fit.
        MoveTo(row.element, y);
        for (const auto& other : row.beside) MoveTo(other, y);
        const int height = row.fit ? row.fit() : static_cast<int>(row.element->GetHeight());
        y += height;
    }
    section.box->SetElementSize(Size2Df(static_cast<float>(ContentWidth()), static_cast<float>(y)));
    return y;
}

void UltraCanvasStartPage::SetTitle(const std::string& text) {
    title_->SetText(text);
    if (logo_) logo_->SetAccessibleName(text);
    Relayout();   // the title is as large as fits its column
}

void UltraCanvasStartPage::SetHint(const std::string& text) {
    hint_->SetText(text);
    Relayout();   // a hint of more lines than its room takes them
}

std::shared_ptr<UltraCanvasImageElement> UltraCanvasStartPage::SetLogo(const std::string& imagePath, int size) {
    size = std::max(kLogoSmallest, size);
    if (logo_) {
        RemoveChild(logo_);
        head_.erase(head_.begin());
        logo_.reset();
    }
    // A picture that is not there takes no room: the title stays at the top
    // rather than under an empty square.
    std::error_code ec;
    if (!imagePath.empty() && std::filesystem::is_regular_file(PathFromUtf8(imagePath), ec)) {
        logo_ = std::make_shared<UltraCanvasImageElement>(GetIdentifier() + ".logo", static_cast<float>(Margin()), 0.0f,
                                                          static_cast<float>(size), static_cast<float>(size));
        logo_->SetFitMode(ImageFitMode::Contain);
        logo_->SetAccessibleName(title_->GetText());
        logo_->LoadFromFile(imagePath);
        AddChild(logo_);
        head_.insert(head_.begin(), Part{logo_, kLogoGap, nullptr, {}});
    }
    // With a side column the title and the hint alone move; without one,
    // every part added so far.
    Relayout();
    return logo_;
}

std::shared_ptr<UltraCanvasLabel> UltraCanvasStartPage::AppendHeading(const std::string& id, const std::string& text) {
    // In the theme's heading size, which the label follows. One line where
    // it fits; a heading longer than the column (another language, a large
    // text size) goes on to the next line, and the parts under it move.
    auto title = CreateLabel(id, ContentLeft(), 0, ContentWidth(), 0, text);
    title->SetFontWeight(FontWeight::Bold);
    title->SetWrap(TextWrap::WrapWordChar);
    Follow(title, LabelVariant::Heading);
    AddChild(title);
    UltraCanvasLabel* raw = title.get();
    Append({title, 6, [this, raw]() { return FitText(raw, ContentWidth(), kHeadingHeight); }, {}});
    return title;
}

void UltraCanvasStartPage::SetRecent(const std::string& heading, const std::vector<std::string>& entries,
                                     std::function<void(const std::string&)> onPick, int shown) {
    const int count = static_cast<int>(std::min<size_t>(entries.size(), static_cast<size_t>(std::max(shown, 0))));
    if (count == 0) return;
    section_ = -1;   // a section is the last part only until the next
    lastAction_ = -1;
    AppendHeading(GetIdentifier() + ".recent", heading);
    for (int i = 0; i < count; ++i) {
        const std::string entry = entries[static_cast<size_t>(i)];
        const std::string last = PathToUtf8(PathFromUtf8(entry).filename());
        auto button = CreateButton(GetIdentifier() + ".recent" + std::to_string(i), ContentLeft(), 0, ContentWidth(), kRow,
                                   (last.empty() ? entry : last) + "  \xE2\x80\x93  " + entry);
        button->SetBorder(1, Colors::Transparent);
        button->SetCornerRadius(6);
        button->SetTextAlign(TextAlignment::Left);
        // A path too long for the button loses its middle, so the last part
        // and the drive or root stay readable; the tooltip has it whole.
        button->SetEllipsize(EllipsizeMode::EllipsizeMiddle);
        button->SetPadding(0, 10);
        button->SetTooltip(entry);
        Follow(button, ButtonVariant::Standard);
        button->onClick = [onPick, entry]() { if (onPick) onPick(entry); };
        AddChild(button);
        UltraCanvasButton* raw = button.get();
        // 6 px between the buttons, 16 under the last.
        Append({button, i + 1 < count ? 6 : 16, [this, raw]() {
            const int height = RowNow();
            raw->SetElementSize(Size2Df(static_cast<float>(ContentWidth()), static_cast<float>(height)));
            return height;
        }, {}});
    }
}

int UltraCanvasStartPage::TileWidth(int perRow) const {
    perRow = std::max(1, perRow);
    return std::max(40, (ContentWidth() - (perRow - 1) * TileGap()) / perRow);
}

void UltraCanvasStartPage::SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                                          std::function<void(const std::string&)> onPick, int shown, int perRow,
                                          std::function<std::string(const std::string&)> iconFor, float visibleRows) {
    StartPageRecentTiles options;
    options.shown = shown;
    options.perRow = perRow;
    options.iconFor = std::move(iconFor);
    options.visibleRows = visibleRows;
    SetRecentTiles(heading, entries, std::move(onPick), options);
}

void UltraCanvasStartPage::SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                                          std::function<void(const std::string&)> onPick,
                                          const StartPageRecentTiles& options) {
    int perRow = options.perRow;
    const int shown = options.shown;
    const float visibleRows = options.visibleRows;
    const auto& iconFor = options.iconFor;
    const int count = static_cast<int>(std::min<size_t>(entries.size(), static_cast<size_t>(std::max(shown, 0))));
    if (count == 0) return;
    section_ = -1;   // a section is the last part only until the next
    lastAction_ = -1;
    AppendHeading(GetIdentifier() + ".recent", heading);

    perRow = std::max(1, perRow);
    const int rows = (count + perRow - 1) / perRow;
    // More rows than are to be seen: the tiles in a box with a scrollbar,
    // narrowed by the bar's width so none sits under it.
    const bool scrolled = visibleRows > 0.0f && static_cast<float>(rows) > visibleRows;
    const int barRoom = scrolled ? 16 : 0;
    const int gridWidth = ContentWidth() - barRoom;
    const int tileWidth = std::max(40, (gridWidth - (perRow - 1) * TileGap()) / perRow);
    const CardStyle cardStyle = CardStyle::FromTheme();
    const float padding = cardStyle.padding;
    const int pictureWidth = std::max(24, tileWidth - static_cast<int>(2 * padding));
    const int pictureHeight = pictureWidth * 5 / 4;   // a page standing up
    // The tiles' heights, the grid's and the box's come from the names
    // (FitTileGrid): a row is as tall as its longest name needs.
    TileGrid tiles;
    tiles.grid = CreateContainer(GetIdentifier() + ".recent-tiles", scrolled ? 0.0f : static_cast<float>(ContentLeft()), 0.0f,
                                 static_cast<float>(gridWidth), 0.0f);
    tiles.grid->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(static_cast<float>(TileGap()));
    tiles.perRow = perRow;
    tiles.visibleRows = scrolled ? visibleRows : 0.0f;
    tiles.gridWidth = gridWidth;
    tiles.tileWidth = tileWidth;
    tiles.textWidth = pictureWidth;
    // What a tile is besides its name: the card's padding, the picture and
    // the gap the card keeps between its parts.
    tiles.tileBase = static_cast<int>(2 * padding) + pictureHeight + static_cast<int>(std::ceil(cardStyle.gap));
    std::vector<std::pair<std::string, std::weak_ptr<UltraCanvasImageElement>>> pending;
    for (int i = 0; i < count; ++i) {
        const std::string entry = entries[static_cast<size_t>(i)];
        const std::string last = PathToUtf8(PathFromUtf8(entry).filename());
        const std::string name = last.empty() ? entry : last;
        // Under the picture the name without its extension, which the
        // picture and the tooltip's whole path tell.
        const std::string stem = PathToUtf8(PathFromUtf8(entry).stem());
        const std::string id = GetIdentifier() + ".recent" + std::to_string(i);
        auto card = TileCard(id, tileWidth, tiles.tileBase, entry, name, [onPick, entry]() { if (onPick) onPick(entry); });
        auto picture = std::make_shared<UltraCanvasImageElement>(id + ".picture", static_cast<float>(pictureWidth),
                                                                 static_cast<float>(pictureHeight));
        picture->SetFitMode(ImageFitMode::Contain);
        picture->layoutItem.SetFlexShrink(0);
        bool known = false;
        std::shared_ptr<UCPixmap> cached;
        if (PictureCache().count(entry)) cached = PictureOf(entry, pictureWidth, pictureHeight, known);
        if (known && cached) {
            picture->LoadFromPixmap(cached);
        } else {
            // The kind's sign until the picture is drawn, or for good when
            // none can be.
            if (iconFor) {
                const std::string icon = iconFor(entry);
                if (!icon.empty()) picture->LoadFromFile(icon);
            }
            if (!known) pending.emplace_back(entry, picture);
        }
        card->AddContent(picture);
        ClickAsCard(picture, card);
        const std::string shownName = options.nameFor ? options.nameFor(entry) : (stem.empty() ? name : stem);
        auto label = TileText(id + ".name", shownName, tiles.textWidth, false);
        label->SetInsertHyphens(false);   // a name broken inside a word reads as it is written
        card->AddContent(label);
        ClickAsCard(label, card);
        tiles.grid->AddChild(card);
        tiles.tiles.push_back({card, label});
    }
    std::shared_ptr<UltraCanvasUIElement> block = tiles.grid;
    if (scrolled) {
        tiles.box = std::make_shared<UltraCanvasContainer>(GetIdentifier() + ".recent-scroll", static_cast<float>(ContentLeft()),
                                                           0.0f, static_cast<float>(ContentWidth()), 0.0f);
        ContainerStyle style = tiles.box->GetContainerStyle();
        style.autoShowScrollbars = true;
        style.forceShowVerticalScrollbar = false;
        style.forceShowHorizontalScrollbar = false;
        tiles.box->SetContainerStyle(style);
        tiles.box->AddChild(tiles.grid);
        block = tiles.box;
    }
    AddChild(block);
    const size_t index = grids_.size();
    grids_.push_back(std::move(tiles));
    Append({block, 16, [this, index]() { return FitTileGrid(index); }, {}});
    DrawPicturesLater(std::move(pending), 0, pictureWidth, pictureHeight);
}

int UltraCanvasStartPage::FitTileGrid(size_t index) {
    TileGrid& tiles = grids_[index];
    const int count = static_cast<int>(tiles.tiles.size());
    const int perRow = std::max(1, tiles.perRow);
    const int rows = (count + perRow - 1) / perRow;
    // Each text's height in the font its label has now; every tile of a row
    // as tall as the row's longest text needs.
    std::vector<int> rowText(static_cast<size_t>(rows), tiles.leastText);
    for (int i = 0; i < count; ++i) {
        int& tallest = rowText[static_cast<size_t>(i / perRow)];
        tallest = std::max(tallest, TextHeight(*tiles.tiles[static_cast<size_t>(i)].second, tiles.textWidth));
    }
    int gridHeight = 0;
    std::vector<int> rowHeight(static_cast<size_t>(rows), 0);
    for (int row = 0; row < rows; ++row) {
        rowHeight[static_cast<size_t>(row)] = tiles.tileBase + rowText[static_cast<size_t>(row)];
        gridHeight += rowHeight[static_cast<size_t>(row)] + (row > 0 ? TileGap() : 0);
    }
    for (int i = 0; i < count; ++i) {
        const size_t row = static_cast<size_t>(i / perRow);
        tiles.tiles[static_cast<size_t>(i)].first->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(tiles.tileWidth)),
                                                                  CSSLayout::Dimension::Px(static_cast<float>(rowHeight[row])));
        tiles.tiles[static_cast<size_t>(i)].second->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(tiles.textWidth)),
                                                                   CSSLayout::Dimension::Px(static_cast<float>(rowText[row])));
    }
    tiles.grid->SetElementSize(Size2Df(static_cast<float>(tiles.gridWidth), static_cast<float>(gridHeight)));
    if (!tiles.box) return gridHeight;
    // The whole rows asked for, and the part of the next that says there is more.
    const int whole = std::min(rows, static_cast<int>(tiles.visibleRows));
    const float part = tiles.visibleRows - static_cast<float>(whole);
    int shown = 0;
    for (int row = 0; row < whole; ++row) shown += rowHeight[static_cast<size_t>(row)] + TileGap();
    if (whole < rows) shown += static_cast<int>(part * static_cast<float>(rowHeight[static_cast<size_t>(whole)] + TileGap()));
    tiles.box->SetElementSize(Size2Df(static_cast<float>(ContentWidth()), static_cast<float>(shown)));
    return shown;
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddActionBeside(const std::string& text,
                                                                         std::function<void()> onClick, int width) {
    if (lastAction_ < 0) return nullptr;
    Part& action = parts_[static_cast<size_t>(lastAction_)];
    if (!action.beside.empty()) return nullptr;   // one button beside an action
    auto button = CreateButton(GetIdentifier() + ".beside" + std::to_string(next_++), static_cast<float>(ContentLeft()),
                               action.element->GetY(), 60.0f, action.element->GetHeight(), text);
    button->SetBorder(1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    AddChild(button);
    // On the action's row, as tall as it: the action's fit gives the two
    // their widths and the button its place.
    action.besideWidth = width > 0 ? width : ContentWidth() / 3;
    action.beside.push_back(button);
    action.fit();
    return button;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartPage::AddTiles(const std::string& heading,
                                                                     const std::vector<StartPageTile>& tiles, int perRow) {
    section_ = -1;   // a section is the last part only until the next
    lastAction_ = -1;
    if (!heading.empty()) AppendHeading(GetIdentifier() + ".section" + std::to_string(next_++), heading);
    perRow = std::max(1, perRow);
    const CardStyle cardStyle = CardStyle::FromTheme();
    const float padding = cardStyle.padding;
    const int number = next_++;
    TileGrid grid;
    grid.grid = CreateContainer(GetIdentifier() + ".tiles" + std::to_string(number), ContentLeft(), 0, ContentWidth(), 0);
    grid.grid->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(static_cast<float>(TileGap()));
    grid.perRow = perRow;
    grid.gridWidth = ContentWidth();
    grid.tileWidth = TileWidth(perRow);
    grid.textWidth = grid.tileWidth - static_cast<int>(2 * padding);
    grid.tileBase = static_cast<int>(2 * padding) + kTileIcon + static_cast<int>(std::ceil(cardStyle.gap));
    grid.leastText = kTileTextHeight;
    int index = 0;
    for (const StartPageTile& tile : tiles) {
        const std::string id = GetIdentifier() + ".tile" + std::to_string(number) + "-" + std::to_string(index++);
        auto card = TileCard(id, grid.tileWidth, grid.tileBase + grid.leastText, tile.tooltip, tile.text, tile.onClick);
        if (!tile.icon.empty()) {
            auto icon = std::make_shared<UltraCanvasImageElement>(id + ".icon", static_cast<float>(kTileIcon),
                                                                  static_cast<float>(kTileIcon));
            icon->SetFitMode(ImageFitMode::Contain);
            icon->layoutItem.SetFlexShrink(0);
            icon->LoadFromFile(tile.icon);
            card->AddContent(icon);
            ClickAsCard(icon, card);
        }
        auto label = TileText(id + ".text", tile.text, grid.textWidth, true);
        card->AddContent(label);
        ClickAsCard(label, card);
        grid.grid->AddChild(card);
        grid.tiles.push_back({card, label});
    }
    auto container = grid.grid;
    AddChild(container);
    const size_t at = grids_.size();
    grids_.push_back(std::move(grid));
    Append({container, 16, [this, at]() { return FitTileGrid(at); }, {}});
    return container;
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddAction(const std::string& text, std::function<void()> onClick,
                                                                   const std::string& note, bool primary) {
    section_ = -1;   // a section is the last part only until the next
    // As wide as the column: a long label ("Bestehende Buchhaltung öffnen ...") fits, bold.
    auto button = CreateButton(GetIdentifier() + ".action" + std::to_string(next_++), ContentLeft(), 0, ContentWidth(), kRow, text);
    if (primary) {
        ButtonStyle style = button->GetStyle();
        style.fontWeight = FontWeight::Bold;
        button->SetStyle(style);
    }
    button->SetBorder(primary ? 0 : 1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    AddChild(button);
    const size_t index = parts_.size();
    // 8 px to its note, 16 to the next part without one.
    Append({button, note.empty() ? 16 : 8, [this, index]() {
        Part& action = parts_[index];
        const int height = RowNow();
        int actionWidth = ContentWidth();
        if (!action.beside.empty()) {
            // The button beside it: the width asked for, wider where its
            // text needs it, the action narrowed to make room.
            auto* other = static_cast<UltraCanvasButton*>(action.beside.front().get());
            const int width = std::clamp(std::max(action.besideWidth, ButtonTextWidth(*other)), 60,
                                         std::max(60, ContentWidth() - 60 - kBesideGap));
            actionWidth = ContentWidth() - width - kBesideGap;
            other->SetElementSize(Size2Df(static_cast<float>(width), static_cast<float>(height)));
            other->SetElementAbsolutePosition(Point2Df(static_cast<float>(ContentLeft() + actionWidth + kBesideGap), other->GetY()));
        }
        action.element->SetElementSize(Size2Df(static_cast<float>(actionWidth), static_cast<float>(height)));
        return height;
    }, {}});
    lastAction_ = static_cast<int>(index);
    if (!note.empty()) {
        auto label = CreateLabel(GetIdentifier() + ".note" + std::to_string(next_++), ContentLeft(), 0, ContentWidth(), 0, note);
        label->SetWrap(TextWrap::WrapWordChar);
        Follow(label, LabelVariant::Muted);
        AddChild(label);
        UltraCanvasLabel* raw = label.get();
        Append({label, 8, [this, raw]() { return FitText(raw, ContentWidth(), kNoteHeight); }, {}});
    }
    return button;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartPage::AddSection(const std::string& heading, int height) {
    section_ = -1;
    lastAction_ = -1;
    AppendHeading(GetIdentifier() + ".section" + std::to_string(next_++), heading);
    auto section = CreateContainer(GetIdentifier() + ".fields" + std::to_string(next_++), ContentLeft(), 0, ContentWidth(), height);
    AddChild(section);
    if (height > 0) {
        // The application's to lay out: as tall as asked.
        Append({section, 8, nullptr, {}});
        return section;
    }
    const size_t index = sections_.size();
    sections_.push_back({section, {}});
    Append({section, 8, [this, index]() { return LayoutSection(index); }, {}});
    section_ = static_cast<int>(index);
    return section;
}

int UltraCanvasStartPage::AddRow(Part row) {
    Section& section = sections_[static_cast<size_t>(section_)];
    section.rows.push_back(std::move(row));
    // The section is the last part: the page's cursor moves by what the row took.
    const int before = static_cast<int>(section.box->GetHeight());
    const int after = LayoutSection(static_cast<size_t>(section_));
    Grow(after - before);
    return static_cast<int>(section.rows.back().element->GetY());
}

int UltraCanvasStartPage::AddField(const std::string& caption, const std::shared_ptr<UltraCanvasUIElement>& input,
                                   int captionWidth) {
    if (section_ < 0 || !input) return -1;
    auto box = sections_[static_cast<size_t>(section_)].box;
    // The input keeps a size of its own (a date picker, a dropdown); one
    // without gets the rest of the column, a row tall.
    const bool ownSize = input->GetWidth() > 0;
    auto label = CreateLabel(GetIdentifier() + ".caption" + std::to_string(next_++), 0, 0, captionWidth, 0, caption);
    Follow(label, LabelVariant::Body);
    box->AddChild(label);
    input->SetElementAbsolutePosition(Point2Df(static_cast<float>(captionWidth), 0.0f));
    box->AddChild(input);
    UltraCanvasLabel* rawLabel = label.get();
    UltraCanvasUIElement* rawInput = input.get();
    const size_t index = static_cast<size_t>(section_);
    sections_[index].captions.push_back({rawLabel, captionWidth});
    const float ownWidth = input->GetWidth();
    const float ownHeight = input->GetHeight();
    return AddRow({label, 0, [this, index, rawLabel, rawInput, captionWidth, ownSize, ownWidth, ownHeight]() {
        const int row = RowNow();
        // The caption's column: as asked, wider by what the section's
        // widest caption needs (LayoutSection) - half the row at most, so
        // the input keeps a width to type in. A caption that needs more
        // than that (a long word in another language, a large text size)
        // goes on as many lines as it takes; none is cut.
        const int most = std::max(captionWidth, ContentWidth() / 2);
        const int column = std::max(1, std::min({captionWidth + sections_[index].captionGrowth, most, ContentWidth() - 40}));
        const int needs = MeasuredTextWidth(Measure(), rawLabel->GetText(), rawLabel->GetStyle().fontStyle) + kCaptionGap;
        const bool wraps = needs > column;
        const int textWidth = wraps ? std::max(1, column - kCaptionGap) : column;
        rawLabel->SetWrap(wraps ? TextWrap::WrapWordChar : TextWrap::WrapNone);
        const int captionHeight = wraps ? TextHeight(*rawLabel, textWidth) : 0;
        int inputHeight = row;
        if (ownSize) {
            // A size of the input's own is one for the bundled font: where
            // the theme's text is larger, the input is larger by as much,
            // the rest of the column at most.
            const double larger = std::max(1.0, UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body) / kDrawnForBody);
            const int width = std::min(ContentWidth() - column, static_cast<int>(std::lround(ownWidth * larger)));
            inputHeight = static_cast<int>(std::lround(ownHeight * larger));
            rawInput->SetElementSize(Size2Df(static_cast<float>(width), static_cast<float>(inputHeight)));
        } else {
            rawInput->SetElementSize(Size2Df(static_cast<float>(ContentWidth() - column), static_cast<float>(row)));
        }
        const int height = std::max({inputHeight, row, captionHeight});
        rawLabel->SetElementSize(Size2Df(static_cast<float>(textWidth), static_cast<float>(height)));
        // Beside a caption of several lines the input sits in the middle
        // of them; beside one line it keeps the row's top, as before.
        const int drop = captionHeight > std::max(inputHeight, row) ? (height - inputHeight) / 2 : 0;
        rawInput->SetElementAbsolutePosition(Point2Df(static_cast<float>(column), rawLabel->GetY() + static_cast<float>(drop)));
        return height;
    }, {input}, 0});
}

std::shared_ptr<UltraCanvasLabel> UltraCanvasStartPage::AddNote(const std::string& text, int height) {
    if (section_ < 0) return nullptr;
    auto label = CreateLabel(GetIdentifier() + ".note" + std::to_string(next_++), 0, 0, ContentWidth(), 0, text);
    label->SetWrap(TextWrap::WrapWordChar);
    Follow(label, LabelVariant::Muted);
    sections_[static_cast<size_t>(section_)].box->AddChild(label);
    UltraCanvasLabel* raw = label.get();
    AddRow({label, 0, [this, raw, height]() { return FitText(raw, ContentWidth(), height); }, {}});
    return label;
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddButton(const std::string& text, std::function<void()> onClick,
                                                                   int width) {
    if (section_ < 0) return nullptr;
    const int buttonWidth = width > 0 ? std::min(width, ContentWidth()) : ContentWidth();
    auto button = CreateButton(GetIdentifier() + ".button" + std::to_string(next_++), 0, 0, buttonWidth, kRow, text);
    button->SetBorder(1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    sections_[static_cast<size_t>(section_)].box->AddChild(button);
    UltraCanvasButton* raw = button.get();
    AddRow({button, 0, [this, raw, buttonWidth]() {
        const int height = RowNow();
        // As wide as asked, and as its text needs in the theme's font.
        const int fitted = std::min(ContentWidth(), std::max(buttonWidth, ButtonTextWidth(*raw)));
        raw->SetElementSize(Size2Df(static_cast<float>(fitted), static_cast<float>(height)));
        return height;
    }, {}});
    return button;
}

std::shared_ptr<UltraCanvasLabel> UltraCanvasStartPage::AddStatusLine() {
    section_ = -1;   // the section is no longer the last part
    lastAction_ = -1;
    status_ = CreateLabel(GetIdentifier() + ".status", ContentLeft(), 0, ContentWidth(), 0, "");
    status_->SetWrap(TextWrap::WrapWordChar);
    Follow(status_, LabelVariant::Muted);
    AddChild(status_);
    Append({status_, 0, [this]() { return FitText(status_.get(), ContentWidth(), kStatusHeight); }, {}});
    return status_;
}

void UltraCanvasStartPage::Say(const std::string& text, bool error) {
    if (!status_) AddStatusLine();
    if (error) {
        status_->SetFollowTheme(false);
        status_->SetTextColor(UltraCanvasTheme::Current().roles.danger);
    } else {
        Follow(status_, LabelVariant::Muted);
    }
    status_->SetText(text);
    Relayout();   // a message of more lines than the line's room takes them
}

int UltraCanvasStartPage::PreferredHeight() const { return std::max(y_, sideBottom_) + Margin(); }

} // namespace UltraCanvas
