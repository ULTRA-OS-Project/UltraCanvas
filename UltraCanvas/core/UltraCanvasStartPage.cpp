// UltraCanvas/core/UltraCanvasStartPage.cpp
// See include/UltraCanvasStartPage.h.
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

const int kTitleHeight = 32;
const int kHintHeight = 70;    // three lines of 14 px: a path and what was wrong with it
const int kRow = UltraCanvasStartPage::RowHeight();
const int kRowGap = 10;
const int kHeadingHeight = 24;
const int kSideTitleHeight = 40;
const int kSideHintHeight = 160;   // eight lines of 15 px in a column of its own
const int kTileTextHeight = 40;    // two lines of 13 px under a tile's icon
const int kTileIcon = 40;
const int kLogoGap = 12;           // between the logo and the title under it
const int kLogoSmallest = 16;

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

} // namespace

UltraCanvasStartPage::UltraCanvasStartPage(const std::string& identifier, int width, int sideWidth)
    : UltraCanvasContainer(identifier, 0, 0, static_cast<float>(width), 0.0f), width_(width),
      sideWidth_(std::max(0, sideWidth)), y_(Margin()) {
    // Beside the content, the title is larger and the hint has the column's
    // height to wrap in; above it, the two take the content's width.
    const bool side = sideWidth_ > 0;
    const int columnWidth = side ? sideWidth_ : ContentWidth();
    const int titleHeight = side ? kSideTitleHeight : kTitleHeight;
    title_ = CreateLabel(identifier + ".title", Margin(), y_, columnWidth, titleHeight, "");
    title_->SetFontSize(side ? 30 : 22);
    title_->SetFontWeight(FontWeight::Bold);
    Follow(title_, LabelVariant::Heading);
    AddChild(title_);
    y_ += titleHeight + (side ? 12 : 8);
    const int hintHeight = side ? kSideHintHeight : kHintHeight;
    hint_ = CreateLabel(identifier + ".hint", Margin(), y_, columnWidth, hintHeight, "");
    hint_->SetFontSize(side ? 15 : 14);
    hint_->SetWrap(TextWrap::WrapWord);
    hint_->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    Follow(hint_, LabelVariant::Body);
    AddChild(hint_);
    y_ += hintHeight + 14;
    if (side) {
        // The content starts at the top, beside the title.
        sideBottom_ = y_;
        y_ = Margin();
    }
    Grow(0);
}

void UltraCanvasStartPage::Grow(int height) {
    y_ += height;
    // The layout's size, not the final bounds alone: the layout pass would
    // put those back.
    SetElementSize(Size2Df(static_cast<float>(width_), static_cast<float>(std::max(y_, sideBottom_) + Margin())));
}

int UltraCanvasStartPage::GrowSection(int height) {
    if (!section_) return -1;
    // The next row goes under the last one, with a gap between rows.
    const int y = sectionHeight_ == 0 ? 0 : sectionHeight_ + kRowGap;
    sectionHeight_ = y + height;
    section_->SetElementSize(Size2Df(static_cast<float>(ContentWidth()), static_cast<float>(sectionHeight_)));
    // The page's cursor sits 8 px under the section; it moves with it.
    y_ = static_cast<int>(section_->GetY()) + sectionHeight_;
    Grow(8);
    return y;
}

void UltraCanvasStartPage::SetTitle(const std::string& text) {
    title_->SetText(text);
    if (logo_) logo_->SetAccessibleName(text);
}

std::shared_ptr<UltraCanvasImageElement> UltraCanvasStartPage::SetLogo(const std::string& imagePath, int size) {
    size = std::max(kLogoSmallest, size);
    // A picture that is not there takes no room: the title stays at the top
    // rather than under an empty square.
    std::error_code ec;
    const bool there = !imagePath.empty() && std::filesystem::is_regular_file(PathFromUtf8(imagePath), ec);
    const int taken = there ? size + kLogoGap : 0;
    const int delta = taken - logoHeight_;
    if (logo_) {
        RemoveChild(logo_);
        logo_.reset();
    }
    if (delta != 0) {
        const auto move = [delta](const std::shared_ptr<UltraCanvasUIElement>& part) {
            part->SetElementAbsolutePosition(Point2Df(part->GetX(), part->GetY() + static_cast<float>(delta)));
        };
        if (sideWidth_ > 0) {
            // The title's column alone: the content beside it stays at the top.
            move(title_);
            move(hint_);
            sideBottom_ += delta;
        } else {
            // One column: everything under the logo moves with the title.
            for (const auto& part : GetChildren()) move(part);
            y_ += delta;
            recent_.top += delta;
        }
    }
    logoHeight_ = taken;
    if (taken > 0) {
        logo_ = std::make_shared<UltraCanvasImageElement>(GetIdentifier() + ".logo", static_cast<float>(Margin()),
                                                          static_cast<float>(Margin()), static_cast<float>(size),
                                                          static_cast<float>(size));
        logo_->SetFitMode(ImageFitMode::Contain);
        logo_->SetAccessibleName(title_->GetText());
        logo_->LoadFromFile(imagePath);
        AddChild(logo_);
    }
    Grow(0);
    return logo_;
}
void UltraCanvasStartPage::SetHint(const std::string& text) { hint_->SetText(text); }

void UltraCanvasStartPage::SetRecent(const std::string& heading, const std::vector<std::string>& entries,
                                     std::function<void(const std::string&)> onPick, int shown) {
    const int count = static_cast<int>(std::min<size_t>(entries.size(), static_cast<size_t>(std::max(shown, 0))));
    if (count == 0) return;
    section_.reset();   // a section is the last part only until the next
    lastAction_.reset();
    auto title = CreateLabel(GetIdentifier() + ".recent", ContentLeft(), y_, ContentWidth(), kHeadingHeight, heading);
    title->SetFontSize(15);
    title->SetFontWeight(FontWeight::Bold);
    Follow(title, LabelVariant::Heading);
    AddChild(title);
    Grow(kHeadingHeight + 6);
    for (int i = 0; i < count; ++i) {
        const std::string entry = entries[static_cast<size_t>(i)];
        const std::string last = PathToUtf8(PathFromUtf8(entry).filename());
        auto button = CreateButton(GetIdentifier() + ".recent" + std::to_string(i), ContentLeft(), y_, ContentWidth(), kRow,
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
        Grow(kRow + 6);
    }
    Grow(10);
}

int UltraCanvasStartPage::TileWidth(int perRow) const {
    perRow = std::max(1, perRow);
    return std::max(40, (ContentWidth() - (perRow - 1) * TileGap()) / perRow);
}

namespace {

// How tall `text` is in `font`, wrapped at `width` where a word ends and
// inside a word too long for a line. Measured on a surface of its own, so a
// page not yet in a window can ask; where there is none, by the letters.
int WrappedTextHeight(IRenderContext* ctx, const std::string& text, const FontStyle& font, int width) {
    const std::string measured = text.empty() ? std::string("Ag") : text;
    if (ctx) {
        TextLayoutKey key;
        key.text = measured;
        key.font = font;
        key.wrap = TextWrap::WrapWordChar;
        key.align = TextAlignment::Center;
        key.width = width;
        key.insertHyphens = false;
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
    const int lines = std::max(1, static_cast<int>(std::ceil(units * px / std::max(1, width))));
    return static_cast<int>(std::ceil(lines * px * 1.4));
}

// The name under a recent file's picture: in the theme's body font, which it
// follows, centred and wrapped onto as many lines as it has - the page gives
// it the height (FitRecentTiles).
std::shared_ptr<UltraCanvasLabel> TileName(const std::string& id, const std::string& text, int width) {
    auto label = CreateLabel(id, 0, 0, width, 0, text);
    label->SetWrap(TextWrap::WrapWordChar);
    label->SetInsertHyphens(false);   // a name broken inside a word reads as it is written
    label->SetAlignment(TextAlignment::Center, VerticalAlignment::Top);
    label->layoutItem.SetFlexShrink(0);
    Follow(label, LabelVariant::Body);
    return label;
}

// A tile's text: centred, wrapping onto a second line; the tooltip has it whole.
std::shared_ptr<UltraCanvasLabel> TileText(const std::string& id, const std::string& text, int width, int height,
                                           float size, bool bold) {
    auto label = CreateLabel(id, 0, 0, width, height, text);
    label->SetFontSize(size);
    if (bold) label->SetFontWeight(FontWeight::Bold);
    label->SetWrap(TextWrap::WrapWord);
    label->SetAlignment(TextAlignment::Center, VerticalAlignment::Top);
    label->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(width)), CSSLayout::Dimension::Px(static_cast<float>(height)));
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

} // namespace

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
    section_.reset();   // a section is the last part only until the next
    lastAction_.reset();
    auto title = CreateLabel(GetIdentifier() + ".recent", ContentLeft(), y_, ContentWidth(), kHeadingHeight, heading);
    title->SetFontSize(15);
    title->SetFontWeight(FontWeight::Bold);
    Follow(title, LabelVariant::Heading);
    AddChild(title);
    Grow(kHeadingHeight + 6);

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
    // (FitRecentTiles, below): a row is as tall as its longest name needs.
    auto grid = CreateContainer(GetIdentifier() + ".recent-tiles", scrolled ? 0.0f : static_cast<float>(ContentLeft()),
                                scrolled ? 0.0f : static_cast<float>(y_), static_cast<float>(gridWidth), 0.0f);
    recent_ = RecentTiles();
    recent_.grid = grid;
    recent_.perRow = perRow;
    recent_.visibleRows = scrolled ? visibleRows : 0.0f;
    recent_.gridWidth = gridWidth;
    recent_.tileWidth = tileWidth;
    recent_.nameWidth = pictureWidth;
    // What a tile is besides its name: the card's padding, the picture and
    // the gap the card keeps between its parts.
    recent_.tileBase = static_cast<int>(2 * padding) + pictureHeight + static_cast<int>(std::ceil(cardStyle.gap));
    recent_.top = y_;
    grid->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(static_cast<float>(TileGap()));
    std::vector<std::pair<std::string, std::weak_ptr<UltraCanvasImageElement>>> pending;
    for (int i = 0; i < count; ++i) {
        const std::string entry = entries[static_cast<size_t>(i)];
        const std::string last = PathToUtf8(PathFromUtf8(entry).filename());
        const std::string name = last.empty() ? entry : last;
        // Under the picture the name without its extension, which the
        // picture and the tooltip's whole path tell: two lines hold more of it.
        const std::string stem = PathToUtf8(PathFromUtf8(entry).stem());
        const std::string id = GetIdentifier() + ".recent" + std::to_string(i);
        auto card = TileCard(id, tileWidth, recent_.tileBase, entry, name, [onPick, entry]() { if (onPick) onPick(entry); });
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
        auto label = TileName(id + ".name", shownName, recent_.nameWidth);
        card->AddContent(label);
        ClickAsCard(label, card);
        grid->AddChild(card);
        recent_.tiles.push_back({card, label});
    }
    if (scrolled) {
        auto box = std::make_shared<UltraCanvasContainer>(GetIdentifier() + ".recent-scroll", static_cast<float>(ContentLeft()),
                                                          static_cast<float>(y_), static_cast<float>(ContentWidth()), 0.0f);
        ContainerStyle style = box->GetContainerStyle();
        style.autoShowScrollbars = true;
        style.forceShowVerticalScrollbar = false;
        style.forceShowHorizontalScrollbar = false;
        box->SetContainerStyle(style);
        box->AddChild(grid);
        AddChild(box);
        recent_.box = box;
    } else {
        AddChild(grid);
    }
    recent_.shown = FitRecentTiles();
    Grow(recent_.shown + 16);
    DrawPicturesLater(std::move(pending), 0, pictureWidth, pictureHeight);
}

int UltraCanvasStartPage::FitRecentTiles() {
    auto grid = recent_.grid.lock();
    if (!grid) return 0;
    const int count = static_cast<int>(recent_.tiles.size());
    const int perRow = std::max(1, recent_.perRow);
    const int rows = (count + perRow - 1) / perRow;
    // Each name's height in the font its label has now, at a width a little
    // under the label's: a name that only just fits a line here may not on
    // the window's own surface, and one line too many is better than one cut.
    std::unique_ptr<IRenderContext> measure = CreateRenderContext(Size2Di(std::max(1, recent_.nameWidth), 1), nullptr);
    std::vector<int> rowName(static_cast<size_t>(rows), 0);
    for (int i = 0; i < count; ++i) {
        auto label = recent_.tiles[static_cast<size_t>(i)].second.lock();
        if (!label) continue;
        const int height = WrappedTextHeight(measure.get(), label->GetText(), label->GetStyle().fontStyle,
                                             std::max(8, recent_.nameWidth - 2));
        int& tallest = rowName[static_cast<size_t>(i / perRow)];
        tallest = std::max(tallest, height);
    }
    // Every tile of a row as tall as the row's longest name needs.
    int gridHeight = 0;
    std::vector<int> rowHeight(static_cast<size_t>(rows), 0);
    for (int row = 0; row < rows; ++row) {
        rowHeight[static_cast<size_t>(row)] = recent_.tileBase + rowName[static_cast<size_t>(row)];
        gridHeight += rowHeight[static_cast<size_t>(row)] + (row > 0 ? TileGap() : 0);
    }
    for (int i = 0; i < count; ++i) {
        const size_t row = static_cast<size_t>(i / perRow);
        if (auto card = recent_.tiles[static_cast<size_t>(i)].first.lock()) {
            card->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(recent_.tileWidth)),
                                 CSSLayout::Dimension::Px(static_cast<float>(rowHeight[row])));
        }
        if (auto label = recent_.tiles[static_cast<size_t>(i)].second.lock()) {
            label->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(recent_.nameWidth)),
                                  CSSLayout::Dimension::Px(static_cast<float>(rowName[row])));
        }
    }
    grid->SetElementSize(Size2Df(static_cast<float>(recent_.gridWidth), static_cast<float>(gridHeight)));
    int shown = gridHeight;
    if (auto box = recent_.box.lock()) {
        // The whole rows asked for, and the part of the next that says there
        // is more.
        const int whole = std::min(rows, static_cast<int>(recent_.visibleRows));
        const float part = recent_.visibleRows - static_cast<float>(whole);
        shown = 0;
        for (int row = 0; row < whole; ++row) shown += rowHeight[static_cast<size_t>(row)] + TileGap();
        if (whole < rows) shown += static_cast<int>(part * static_cast<float>(rowHeight[static_cast<size_t>(whole)] + TileGap()));
        box->SetElementSize(Size2Df(static_cast<float>(ContentWidth()), static_cast<float>(shown)));
    }
    return shown;
}

void UltraCanvasStartPage::OnThemeChanged(const UltraCanvasTheme& theme) {
    UltraCanvasContainer::OnThemeChanged(theme);
    // The names follow the theme's font: their tiles are fitted to it again,
    // and what is under them moves by what that took or gave.
    if (recent_.grid.expired()) return;
    const int shown = FitRecentTiles();
    const int delta = shown - recent_.shown;
    if (delta == 0) return;
    const float under = static_cast<float>(recent_.top + recent_.shown);
    const auto grid = recent_.grid.lock();
    const auto box = recent_.box.lock();
    for (const auto& part : GetChildren()) {
        if (part == title_ || part == hint_ || part == logo_ || part == grid || part == box) continue;
        if (part->GetY() < under) continue;
        part->SetElementAbsolutePosition(Point2Df(part->GetX(), part->GetY() + static_cast<float>(delta)));
    }
    recent_.shown = shown;
    y_ += delta;
    Grow(0);
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddActionBeside(const std::string& text,
                                                                         std::function<void()> onClick, int width) {
    if (!lastAction_) return nullptr;
    const int gap = 10;
    const int besideWidth = std::clamp(width > 0 ? width : ContentWidth() / 3, 60, std::max(60, ContentWidth() - 60 - gap));
    const int actionWidth = ContentWidth() - besideWidth - gap;
    lastAction_->SetElementSize(Size2Df(static_cast<float>(actionWidth), lastAction_->GetHeight()));
    auto button = CreateButton(GetIdentifier() + ".beside" + std::to_string(next_++),
                               static_cast<float>(ContentLeft() + actionWidth + gap), lastAction_->GetY(),
                               static_cast<float>(besideWidth), static_cast<float>(kRow), text);
    {
        ButtonStyle style = button->GetStyle();
        style.fontSize = 14.0f;
        button->SetStyle(style);
    }
    button->SetBorder(1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    AddChild(button);
    return button;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartPage::AddTiles(const std::string& heading,
                                                                     const std::vector<StartPageTile>& tiles, int perRow) {
    section_.reset();   // a section is the last part only until the next
    lastAction_.reset();
    if (!heading.empty()) {
        auto title = CreateLabel(GetIdentifier() + ".section" + std::to_string(next_++), ContentLeft(), y_, ContentWidth(),
                                 kHeadingHeight, heading);
        title->SetFontSize(15);
        title->SetFontWeight(FontWeight::Bold);
        Follow(title, LabelVariant::Heading);
        AddChild(title);
        Grow(kHeadingHeight + 6);
    }
    perRow = std::max(1, perRow);
    const int tileWidth = TileWidth(perRow);
    const float padding = CardStyle::FromTheme().padding;
    const int tileHeight = static_cast<int>(2 * padding) + kTileIcon + 8 + kTileTextHeight;
    const int count = static_cast<int>(tiles.size());
    const int rows = count == 0 ? 0 : (count + perRow - 1) / perRow;
    const int gridHeight = rows == 0 ? 0 : rows * tileHeight + (rows - 1) * TileGap();
    const int number = next_++;
    auto grid = CreateContainer(GetIdentifier() + ".tiles" + std::to_string(number), ContentLeft(), y_, ContentWidth(), gridHeight);
    grid->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(static_cast<float>(TileGap()));
    int index = 0;
    for (const StartPageTile& tile : tiles) {
        const std::string id = GetIdentifier() + ".tile" + std::to_string(number) + "-" + std::to_string(index++);
        auto card = TileCard(id, tileWidth, tileHeight, tile.tooltip, tile.text, tile.onClick);
        if (!tile.icon.empty()) {
            auto icon = std::make_shared<UltraCanvasImageElement>(id + ".icon", static_cast<float>(kTileIcon),
                                                                  static_cast<float>(kTileIcon));
            icon->SetFitMode(ImageFitMode::Contain);
            icon->layoutItem.SetFlexShrink(0);
            icon->LoadFromFile(tile.icon);
            card->AddContent(icon);
            ClickAsCard(icon, card);
        }
        auto label = TileText(id + ".text", tile.text, tileWidth - static_cast<int>(2 * padding), kTileTextHeight, 13, true);
        card->AddContent(label);
        ClickAsCard(label, card);
        grid->AddChild(card);
    }
    AddChild(grid);
    Grow(gridHeight + 16);
    return grid;
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddAction(const std::string& text, std::function<void()> onClick,
                                                                   const std::string& note, bool primary) {
    section_.reset();   // a section is the last part only until the next
    // As wide as the column: a long label ("Bestehende Buchhaltung öffnen ...") fits, bold.
    auto button = CreateButton(GetIdentifier() + ".action" + std::to_string(next_++), ContentLeft(), y_, ContentWidth(), kRow, text);
    {
        ButtonStyle style = button->GetStyle();
        style.fontSize = 14.0f;
        if (primary) style.fontWeight = FontWeight::Bold;
        button->SetStyle(style);
    }
    button->SetBorder(primary ? 0 : 1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    AddChild(button);
    lastAction_ = button;
    Grow(kRow + 8);
    if (!note.empty()) {
        auto label = CreateLabel(GetIdentifier() + ".note" + std::to_string(next_++), ContentLeft(), y_, ContentWidth(), 40, note);
        label->SetFontSize(12);
        label->SetWrap(TextWrap::WrapWord);
        Follow(label, LabelVariant::Muted);
        AddChild(label);
        Grow(40);
    }
    Grow(8);
    return button;
}

std::shared_ptr<UltraCanvasContainer> UltraCanvasStartPage::AddSection(const std::string& heading, int height) {
    section_.reset();
    lastAction_.reset();
    auto title = CreateLabel(GetIdentifier() + ".section" + std::to_string(next_++), ContentLeft(), y_, ContentWidth(), kHeadingHeight, heading);
    title->SetFontSize(15);
    title->SetFontWeight(FontWeight::Bold);
    Follow(title, LabelVariant::Heading);
    AddChild(title);
    Grow(kHeadingHeight + 6);
    auto section = CreateContainer(GetIdentifier() + ".fields" + std::to_string(next_++), ContentLeft(), y_, ContentWidth(), height);
    AddChild(section);
    Grow(height + 8);
    if (height == 0) {
        section_ = section;
        sectionHeight_ = 0;
    }
    return section;
}

int UltraCanvasStartPage::AddField(const std::string& caption, const std::shared_ptr<UltraCanvasUIElement>& input,
                                   int captionWidth) {
    if (!section_ || !input) return -1;
    // The input keeps a size of its own (a date picker, a dropdown); one
    // without gets the rest of the column, a row tall.
    const bool ownSize = input->GetWidth() > 0;
    const int height = ownSize ? std::max(static_cast<int>(input->GetHeight()), kRow) : kRow;
    const int y = GrowSection(height);
    auto label = CreateLabel(GetIdentifier() + ".caption" + std::to_string(next_++), 0, y, captionWidth, height, caption);
    label->SetFontSize(13);
    Follow(label, LabelVariant::Body);
    section_->AddChild(label);
    input->SetElementAbsolutePosition(Point2Df(static_cast<float>(captionWidth), static_cast<float>(y)));
    if (!ownSize) input->SetElementSize(Size2Df(static_cast<float>(ContentWidth() - captionWidth), static_cast<float>(kRow)));
    section_->AddChild(input);
    return y;
}

std::shared_ptr<UltraCanvasLabel> UltraCanvasStartPage::AddNote(const std::string& text, int height) {
    if (!section_) return nullptr;
    const int y = GrowSection(height);
    auto label = CreateLabel(GetIdentifier() + ".note" + std::to_string(next_++), 0, y, ContentWidth(), height, text);
    label->SetFontSize(12);
    label->SetWrap(TextWrap::WrapWord);
    Follow(label, LabelVariant::Muted);
    section_->AddChild(label);
    return label;
}

std::shared_ptr<UltraCanvasButton> UltraCanvasStartPage::AddButton(const std::string& text, std::function<void()> onClick,
                                                                   int width) {
    if (!section_) return nullptr;
    const int y = GrowSection(kRow);
    auto button = CreateButton(GetIdentifier() + ".button" + std::to_string(next_++), 0, y,
                               width > 0 ? std::min(width, ContentWidth()) : ContentWidth(), kRow, text);
    {
        ButtonStyle style = button->GetStyle();
        style.fontSize = 14.0f;
        button->SetStyle(style);
    }
    button->SetBorder(1, Colors::Transparent);
    button->SetCornerRadius(6);
    Follow(button, ButtonVariant::Standard);
    button->onClick = std::move(onClick);
    section_->AddChild(button);
    return button;
}

std::shared_ptr<UltraCanvasLabel> UltraCanvasStartPage::AddStatusLine() {
    section_.reset();   // the section is no longer the last part
    lastAction_.reset();
    status_ = CreateLabel(GetIdentifier() + ".status", ContentLeft(), y_, ContentWidth(), 44, "");
    status_->SetFontSize(13);
    status_->SetWrap(TextWrap::WrapWord);
    Follow(status_, LabelVariant::Muted);
    AddChild(status_);
    Grow(44);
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
}

int UltraCanvasStartPage::PreferredHeight() const { return std::max(y_, sideBottom_) + Margin(); }

} // namespace UltraCanvas
