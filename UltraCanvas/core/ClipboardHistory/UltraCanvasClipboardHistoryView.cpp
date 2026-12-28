// core/ClipboardHistory/UltraCanvasClipboardHistoryView.cpp
// The list model and row painter for a clipboard history. See
// include/UltraCanvasClipboardHistoryView.h.
// Version: 1.7.0 - the meta line without the source program; an image's "Dimensions W × H pixels",
//                  its title "Image" alone
// Version: 1.6.0 - the compact row's selection bar in the theme's accent
// Version: 1.5.0 - the age at the right end of the meta line; a text's lines, characters and size
//                  gone from it; the selected (and previewed) row's actions left of a cover (SetCoveredFrom)
// Version: 1.4.0 - the Link tile from the style; a dark theme's selected row in the soft accent with ink
// Version: 1.3.0 - every text through Tr (UltraLocalisation): sections, sizes, ages, the
//                  description line, the action tooltips, an image's and files' titles
// Version: 1.2.0 - the Save as action (ClipboardRowStyle::saveAction)
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasClipboardHistoryView.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <ctime>

namespace UltraCanvas {

namespace {

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
}

std::tm LocalTime(int64_t ms) {
    const std::time_t seconds = static_cast<std::time_t>(ms / 1000);
    std::tm local{};
    if (const std::tm* t = std::localtime(&seconds)) local = *t;   // the UI thread only
    return local;
}

std::string TwoDigits(int value) {
    return (value < 10 ? "0" : "") + std::to_string(value);
}

// The month's short name, in the person's language.
std::string ShortMonth(int month) {
    switch (month) {
        case 0: return TrC("month-short", "Jan");
        case 1: return TrC("month-short", "Feb");
        case 2: return TrC("month-short", "Mar");
        case 3: return TrC("month-short", "Apr");
        case 4: return TrC("month-short", "May");
        case 5: return TrC("month-short", "Jun");
        case 6: return TrC("month-short", "Jul");
        case 7: return TrC("month-short", "Aug");
        case 8: return TrC("month-short", "Sep");
        case 9: return TrC("month-short", "Oct");
        case 10: return TrC("month-short", "Nov");
        default: return TrC("month-short", "Dec");
    }
}

std::string Host(const std::string& url) {
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos) return "";
    const size_t start = scheme + 3;
    const size_t end = url.find_first_of("/?#", start);
    std::string host = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (const size_t at = host.rfind('@'); at != std::string::npos) host = host.substr(at + 1);
    return host;
}

int HexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

const std::string& IconsDir(const std::string& configured) {
    static const std::string defaultDir = GetResourcesDir() + "media/icons/clipboard/";
    return configured.empty() ? defaultDir : configured;
}

} // namespace

// ===== MODEL =====
void ClipboardHistoryListModel::SetEntries(std::vector<ClipboardHistoryEntry> entries, Sections sections,
                                           const LeadSection& lead) {
    rows.clear();
    entryCount = entries.size();
    const size_t leading = lead.title.empty() ? 0 : std::min(lead.count, entries.size());
    if (leading > 0) {
        ClipboardHistoryRow header;
        header.header = true;
        header.headerText = lead.title;
        header.headerCount = static_cast<int>(leading);
        rows.push_back(std::move(header));
        for (size_t i = 0; i < leading; ++i) {
            ClipboardHistoryRow row;
            row.entry = std::move(entries[i]);
            rows.push_back(std::move(row));
        }
        entries.erase(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(leading));
    }
    if (sections == Sections::Flat) {
        for (auto& entry : entries) {
            ClipboardHistoryRow row;
            row.entry = std::move(entry);
            rows.push_back(std::move(row));
        }
        NotifyDataChanged();
        return;
    }

    // Day boundaries in local time.
    const int64_t now = NowMs();
    std::tm today = LocalTime(now);
    today.tm_hour = 0;
    today.tm_min = 0;
    today.tm_sec = 0;
    const int64_t startOfToday = static_cast<int64_t>(std::mktime(&today)) * 1000;
    const int64_t startOfYesterday = startOfToday - 86400000;

    auto sectionOf = [&](const ClipboardHistoryEntry& entry) -> std::string {
        if (entry.pinned) return Tr("PINNED");
        if (sections == Sections::PinnedAndRecent) return Tr("RECENT");
        if (entry.lastUsedAt >= startOfToday) return Tr("TODAY");
        if (entry.lastUsedAt >= startOfYesterday) return Tr("YESTERDAY");
        return Tr("EARLIER");
    };
    std::string current;
    size_t headerIndex = 0;
    for (auto& entry : entries) {
        const std::string section = sectionOf(entry);
        if (section != current) {
            current = section;
            ClipboardHistoryRow header;
            header.header = true;
            header.headerText = section;
            headerIndex = rows.size();
            rows.push_back(std::move(header));
        }
        rows[headerIndex].headerCount++;
        ClipboardHistoryRow row;
        row.entry = std::move(entry);
        rows.push_back(std::move(row));
    }
    NotifyDataChanged();
}

ListDataValue ClipboardHistoryListModel::GetData(const ListIndex& index, ListDataRole role) const {
    const ClipboardHistoryRow* row = GetRow(index.row);
    if (!row) return std::monostate{};
    if (role == ListDataRole::DisplayRole) return row->header ? row->headerText : ClipboardEntryDisplayTitle(row->entry);
    if (role == ListDataRole::ToolTipRole && !row->header) {
        std::string text = row->entry.preview.empty() ? row->entry.title : row->entry.preview;
        if (text.size() > 600) {
            size_t n = 600;
            while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) --n;
            text = text.substr(0, n) + "\xE2\x80\xA6";
        }
        return text;
    }
    return std::monostate{};
}

const ClipboardHistoryRow* ClipboardHistoryListModel::GetRow(int row) const {
    if (row < 0 || row >= static_cast<int>(rows.size())) return nullptr;
    return &rows[static_cast<size_t>(row)];
}

const ClipboardHistoryEntry* ClipboardHistoryListModel::GetEntry(int row) const {
    const ClipboardHistoryRow* r = GetRow(row);
    return r && !r->header ? &r->entry : nullptr;
}

int ClipboardHistoryListModel::FindRow(int64_t entryId) const {
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!rows[i].header && rows[i].entry.id == entryId) return static_cast<int>(i);
    }
    return -1;
}

int ClipboardHistoryListModel::EntryRowFrom(int row, int step) const {
    if (step == 0) step = 1;
    for (int r = row; r >= 0 && r < static_cast<int>(rows.size()); r += step) {
        if (!rows[static_cast<size_t>(r)].header) return r;
    }
    return -1;
}

// ===== STYLES =====
ClipboardRowStyle ClipboardRowStyle::Light() {
    return ClipboardRowStyle{};
}

ClipboardRowStyle ClipboardRowStyle::Dark() {
    ClipboardRowStyle s;
    s.compact = true;
    s.rowHeight = 48;
    s.headerHeight = 24;
    s.thumbnailSize = 32;
    s.padding = 10;
    s.actionSize = 28;
    s.actionGlyph = 16;
    s.titleSize = 10.0f;
    s.metaSize = 8.5f;
    s.titleColor = Color(242, 242, 242);
    s.metaColor = Color(140, 140, 140);
    s.selectedTitleColor = Color(255, 255, 255);
    s.selectedMetaColor = Color(170, 170, 170);
    s.headerColor = Color(140, 140, 140);
    s.headerBackground = Color(31, 31, 31);
    s.divider = Color(31, 31, 31);
    s.actionColor = Color(229, 229, 229);
    s.actionActiveColor = Color(255, 255, 255);
    s.actionHoverBackground = Color(74, 74, 74);
    s.deleteHoverColor = Color(248, 113, 113);
    s.deleteHoverBackground = Color(90, 40, 40);
    s.pinColor = Color(96, 165, 250);
    s.copiedColor = Color(74, 222, 128);
    s.copiedBackground = Color(30, 70, 45);
    s.tileBackground = Color(55, 55, 55);
    s.tileBorder = Color(70, 70, 70);
    s.linkTileBackground = Color(30, 58, 95);
    s.linkTileBorder = Colors::Transparent;
    s.linkGlyph = Color(147, 197, 253);
    s.selectionBackground = Color(56, 56, 56);
    s.hoverBackground = Color(44, 44, 44);
    s.listBackground = Color(31, 31, 31);
    return s;
}

// ===== DESCRIPTIONS =====
std::string FormatClipboardSize(uint64_t bytes) {
    if (bytes < 1024) return TrF("{0} bytes", bytes);
    if (bytes < 1024 * 1024) return TrF("{0} KB", (bytes + 512) / 1024);
    const uint64_t tenths = (bytes * 10 + 524288) / 1048576;
    if (tenths >= 100) return TrF("{0} MB", tenths / 10);
    // locale-ok: the decimal point is the English one; the size's number formatting is phase L6
    return TrF("{0} MB", std::to_string(tenths / 10) + "." + std::to_string(tenths % 10));
}

std::string FormatClipboardAge(int64_t whenMs, int64_t nowMs) {
    const int64_t seconds = std::max<int64_t>(0, (nowMs - whenMs) / 1000);
    if (seconds < 60) return Tr("just now");
    if (seconds < 3600) return TrF("{0} min ago", seconds / 60);
    const std::tm when = LocalTime(whenMs);
    const std::tm now = LocalTime(nowMs);
    const std::string clock = TwoDigits(when.tm_hour) + ":" + TwoDigits(when.tm_min);
    if (seconds < 6 * 3600) return TrF("{0} h ago", seconds / 3600);
    if (when.tm_year == now.tm_year && when.tm_yday == now.tm_yday) return TrF("today {0}", clock);
    std::tm yesterday = now;
    yesterday.tm_mday -= 1;
    std::mktime(&yesterday);
    if (when.tm_year == yesterday.tm_year && when.tm_yday == yesterday.tm_yday) return TrF("yesterday {0}", clock);
    const std::string month = ShortMonth(std::clamp(when.tm_mon, 0, 11));
    if (when.tm_year != now.tm_year)
        return LocalisationDetail::Substitute(TrC("day, month and year", "{0} {1} {2}"),
                                              {std::to_string(when.tm_mday), month, std::to_string(when.tm_year + 1900)});
    return LocalisationDetail::Substitute(TrC("day and month", "{0} {1}"), {std::to_string(when.tm_mday), month});
}

bool ParseClipboardColour(const std::string& text, Color& colour) {
    std::string t;
    for (char c : text) {
        if (!std::isspace(static_cast<unsigned char>(c))) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (!t.empty() && t[0] == '#') {
        std::vector<int> v;
        for (size_t i = 1; i < t.size(); ++i) {
            const int h = HexValue(t[i]);
            if (h < 0) return false;
            v.push_back(h);
        }
        if (v.size() == 3 || v.size() == 4) {
            colour = Color(static_cast<uint8_t>(v[0] * 17), static_cast<uint8_t>(v[1] * 17),
                           static_cast<uint8_t>(v[2] * 17), static_cast<uint8_t>(v.size() == 4 ? v[3] * 17 : 255));
            return true;
        }
        if (v.size() == 6 || v.size() == 8) {
            colour = Color(static_cast<uint8_t>(v[0] * 16 + v[1]), static_cast<uint8_t>(v[2] * 16 + v[3]),
                           static_cast<uint8_t>(v[4] * 16 + v[5]),
                           static_cast<uint8_t>(v.size() == 8 ? v[6] * 16 + v[7] : 255));
            return true;
        }
        return false;
    }
    // rgb(59, 130, 246), rgba(59 130 246 / 50%), rgb(100%, 50%, 0%): the first
    // three numbers, a percentage taken of 255. Close is plenty for a swatch.
    const bool rgba = t.rfind("rgba(", 0) == 0;
    if ((rgba || t.rfind("rgb(", 0) == 0) && t.back() == ')') {
        const std::string inner = t.substr(rgba ? 5 : 4, t.size() - (rgba ? 6 : 5));
        int values[3] = {0, 0, 0};
        int count = 0;
        size_t i = 0;
        while (i < inner.size() && count < 3) {
            if (!std::isdigit(static_cast<unsigned char>(inner[i]))) {
                if (inner[i] != ',' && inner[i] != ' ' && inner[i] != '/' && inner[i] != '.') return false;
                ++i;
                continue;
            }
            int value = 0;
            while (i < inner.size() && std::isdigit(static_cast<unsigned char>(inner[i]))) {
                value = std::min(value * 10 + (inner[i] - '0'), 100000);
                ++i;
            }
            while (i < inner.size() && (std::isdigit(static_cast<unsigned char>(inner[i])) || inner[i] == '.')) ++i;
            if (i < inner.size() && inner[i] == '%') {
                value = value * 255 / 100;
                ++i;
            }
            values[count++] = std::clamp(value, 0, 255);
        }
        if (count < 3) return false;
        colour = Color(static_cast<uint8_t>(values[0]), static_cast<uint8_t>(values[1]),
                       static_cast<uint8_t>(values[2]), 255);
        return true;
    }
    return false;
}

std::string ClipboardEntryKindLabel(ClipboardEntryKind kind) {
    switch (kind) {
        case ClipboardEntryKind::Text: return Tr("Text");
        case ClipboardEntryKind::Code: return Tr("Code");
        case ClipboardEntryKind::RichText: return Tr("Formatted text");
        case ClipboardEntryKind::Link: return Tr("Link");
        case ClipboardEntryKind::Colour: return Tr("Colour");
        case ClipboardEntryKind::Image: return Tr("Image");
        case ClipboardEntryKind::Files: return Tr("Files");
    }
    return Tr("Text");
}

// The title the history stores for an image: "Image", or "Image 1200 × 730".
static bool IsStoredImageTitle(const std::string& title) {
    if (title == "Image") return true;
    const std::string times = " \xC3\x97 ";
    if (title.rfind("Image ", 0) != 0) return false;
    const size_t x = title.find(times, 6);
    if (x == std::string::npos || x == 6 || x + times.size() == title.size()) return false;
    auto digits = [&title](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            if (!std::isdigit(static_cast<unsigned char>(title[i]))) return false;
        }
        return true;
    };
    return digits(6, x) && digits(x + times.size(), title.size());
}

std::string ClipboardEntryDisplayTitle(const ClipboardHistoryEntry& entry) {
    // An image's title is stored as the English "Image 1200 × 730" (or
    // "Image"); copied files' as "a, b and 2 more" - both read again here, in
    // the person's language: an image as "Image" alone, the meta line under
    // it gives its dimensions; files from the paths the entry lists (its
    // preview, one path a line).
    if (entry.kind == ClipboardEntryKind::Image && IsStoredImageTitle(entry.title)) return Tr("Image");
    if (entry.kind == ClipboardEntryKind::Files && entry.fileCount >= 1) {
        std::vector<std::string> names;
        size_t start = 0;
        while (start < entry.preview.size() && names.size() < 2) {
            size_t end = entry.preview.find('\n', start);
            if (end == std::string::npos) end = entry.preview.size();
            const std::string path = entry.preview.substr(start, end - start);
            if (!path.empty()) {
                std::string name = PathToUtf8(PathFromUtf8(path).filename());
                if (name.empty()) name = path;   // a folder written with a trailing slash
                names.push_back(name);
            }
            start = end + 1;
        }
        if (names.empty()) return entry.title;
        std::string title = names[0];
        if (names.size() >= 2) title += ", " + names[1];
        if (entry.fileCount > 2) title += " " + TrN("and {n} more", "and {n} more", entry.fileCount - 2);
        return title;
    }
    return entry.title;
}

std::string DescribeClipboardEntry(const ClipboardHistoryEntry& entry, int64_t nowMs, bool compact, bool withAge) {
    const char* dot = " \xC2\xB7 ";   // ·
    std::string meta;
    auto add = [&meta, dot](const std::string& part) {
        if (part.empty()) return;
        if (!meta.empty()) meta += dot;
        meta += part;
    };
    switch (entry.kind) {
        case ClipboardEntryKind::Image:
            // The title already says it is an image: its size in pixels, and in bytes.
            if (entry.width > 0) add(TrF("Dimensions {0} \xC3\x97 {1} pixels", entry.width, entry.height));
            else add(Tr("Image"));
            if (!compact) add(FormatClipboardSize(entry.sizeBytes));
            break;
        case ClipboardEntryKind::Files:
            add(TrN("{n} file", "{n} files", entry.fileCount));
            if (entry.cut) add(TrC("files that were cut", "cut"));
            break;
        case ClipboardEntryKind::Link:
            add(Tr("Link"));
            add(Host(entry.title));
            break;
        case ClipboardEntryKind::Colour: {
            add(Tr("Colour"));
            Color c;
            if (!compact && !entry.title.empty() && entry.title[0] == '#' && ParseClipboardColour(entry.title, c)) {
                add("rgb(" + std::to_string(c.r) + ", " + std::to_string(c.g) + ", " + std::to_string(c.b) + ")");
            }
            break;
        }
        default:
            // A text's kind alone: its lines and size said little the title does not.
            add(ClipboardEntryKindLabel(entry.kind));
            break;
    }
    // Which program it came from is left out: search still finds it there.
    if (withAge) add(FormatClipboardAge(entry.lastUsedAt, nowMs));
    return meta;
}

// ===== THE ROW PAINTER =====
ClipboardHistoryRowDelegate::ClipboardHistoryRowDelegate(ClipboardRowStyle rowStyle) : style(rowStyle) {}

int ClipboardHistoryRowDelegate::GetRowHeight(const IListModel* model, int row) const {
    const auto* history = dynamic_cast<const ClipboardHistoryListModel*>(model);
    const ClipboardHistoryRow* r = history ? history->GetRow(row) : nullptr;
    return r && r->header ? style.headerHeight : style.rowHeight;
}

std::vector<ClipboardRowAction> ClipboardHistoryRowDelegate::Actions() const {
    if (style.saveAction) {
        return {ClipboardRowAction::Copy, ClipboardRowAction::Edit, ClipboardRowAction::SaveAs,
                ClipboardRowAction::Delete};
    }
    return {ClipboardRowAction::Copy, ClipboardRowAction::Edit, ClipboardRowAction::Delete};
}

double ClipboardHistoryRowDelegate::ActionsLeft(int width) const {
    if (style.actionsLeftOfText) return style.padding + style.thumbnailSize + (style.compact ? 6 : 10);
    return width - (style.compact ? 8 : 12) - static_cast<double>(Actions().size()) * style.actionSize;
}

double ClipboardHistoryRowDelegate::RowActionsLeft(int row) const {
    const auto moved = movedActionsLeft.find(row);
    return moved != movedActionsLeft.end() ? moved->second : ActionsLeft(rowWidth);
}

bool ClipboardHistoryRowDelegate::SetCoveredFrom(int x, int64_t entryId) {
    x = std::max(0, x);
    if (x == 0) entryId = 0;
    if (x == coveredFrom && entryId == coveredEntryId) return false;
    coveredFrom = x;
    coveredEntryId = entryId;
    if (x == 0) movedActionsLeft.clear();   // the rows repaint with their actions back at the edge
    return true;
}

bool ClipboardHistoryRowDelegate::ActionsVisible(const ListItemStyleOption& option) const {
    return !style.compact || option.isHovered || option.isSelected;
}

ClipboardRowAction ClipboardHistoryRowDelegate::ActionAt(int row, const Point2Di& posInCell) const {
    if (rowWidth <= 0) return ClipboardRowAction::NoAction;
    const std::vector<ClipboardRowAction> actions = Actions();
    const double left = RowActionsLeft(row);
    if (posInCell.x < left || posInCell.x >= left + static_cast<double>(actions.size()) * style.actionSize) {
        return ClipboardRowAction::NoAction;
    }
    const size_t slot = static_cast<size_t>((posInCell.x - left) / style.actionSize);
    return slot < actions.size() ? actions[slot] : ClipboardRowAction::NoAction;
}

bool ClipboardHistoryRowDelegate::IsOverThumbnail(const Point2Di& posInCell) const {
    const int left = style.padding;
    return posInCell.x >= left && posInCell.x < left + style.thumbnailSize && posInCell.y >= 0 &&
           posInCell.y < style.rowHeight;
}

bool ClipboardHistoryRowDelegate::SetHover(int row, const Point2Di& posInCell) {
    const ClipboardRowAction action = row >= 0 ? ActionAt(row, posInCell) : ClipboardRowAction::NoAction;
    const bool changed = row != hoverRow || action != hoverAction;
    hoverRow = row;
    hoverAction = action;
    return changed;
}

void ClipboardHistoryRowDelegate::ShowCopied(int64_t entryId) {
    copiedId = entryId;
    copiedAt = std::chrono::steady_clock::now();
}

bool ClipboardHistoryRowDelegate::IsShowingCopied() const {
    return copiedId != 0 && std::chrono::steady_clock::now() - copiedAt < std::chrono::milliseconds(1500);
}

std::string ClipboardHistoryRowDelegate::ActionTooltip(ClipboardRowAction action) {
    switch (action) {
        case ClipboardRowAction::Copy: return Tr("Copy") + "  (Enter)";
        case ClipboardRowAction::Edit: return Tr("Edit") + "  (F2)";
        case ClipboardRowAction::SaveAs: return Tr("Save as") + "  (Ctrl+S)";
        case ClipboardRowAction::Delete: return Tr("Delete") + "  (Del)";
        default: return "";
    }
}

double ClipboardHistoryRowDelegate::PaintText(IRenderContext* ctx, const std::string& text, const Rect2Dd& rect,
                                              float size, FontWeight weight, const Color& color, bool monospace,
                                              bool alignRight) const {
    if (text.empty() || rect.width <= 4) return 0;
    auto layout = ctx->CreateTextLayout(text, false);
    if (!layout) return 0;
    FontStyle font;
    font.fontSize = size;
    font.fontWeight = weight;
    if (monospace) font.fontFamily = "monospace";
    layout->SetFontStyle(font);
    layout->SetWrap(TextWrap::WrapNone);
    layout->SetEllipsize(EllipsizeMode::EllipsizeEnd);
    layout->SetExplicitWidth(rect.width);
    ctx->SetTextPaint(color);
    const Size2Dd measured = layout->GetLayoutSize();
    const double width = std::min(measured.width, rect.width);
    const double x = alignRight ? rect.x + rect.width - width : rect.x;
    ctx->DrawTextLayout(*layout, Point2Dd(x, rect.y + (rect.height - measured.height) / 2.0));
    return width;
}

void ClipboardHistoryRowDelegate::PaintThumbnail(IRenderContext* ctx, const ClipboardHistoryEntry& entry,
                                                 const Rect2Dd& tile) const {
    const double s = tile.width / 48.0;   // drawn on a 48-unit grid, like the mock-up
    const double radius = 7 * s;
    auto bar = [&](double x, double y, double w, const Color& colour) {
        ctx->DrawFilledRectangle(Rect2Dd(tile.x + x * s, tile.y + y * s, w * s, 3 * s), colour, 0.0f,
                                 Colors::Transparent, static_cast<float>(1.5 * s));
    };
    auto tileFill = [&](const Color& fill, const Color& border) {
        ctx->DrawFilledRectangle(tile, fill, border.a ? 1.0f : 0.0f, border, static_cast<float>(radius));
    };
    switch (entry.kind) {
        case ClipboardEntryKind::Image: {
            tileFill(style.tileBackground, style.tileBorder);
            if (!entry.thumbnailPath.empty()) {
                ctx->PushState();
                ctx->ClipRect(tile);
                if (entry.width > 2 * entry.height && entry.height > 0) {
                    // A narrow image (a wide screenshot, a banner): its left
                    // end - where a line of text starts - at 0.7 of the
                    // tile's height, centred upright, the rest cut off at
                    // the right, rather than its middle filling the tile.
                    const double h = tile.height * 0.7;
                    const double w = h * entry.width / entry.height;
                    ctx->DrawImage(entry.thumbnailPath, Rect2Dd(tile.x, tile.y + (tile.height - h) / 2.0, w, h),
                                   ImageFitMode::Fill);
                } else {
                    ctx->DrawImage(entry.thumbnailPath, tile, ImageFitMode::Cover);
                }
                ctx->PopState();
            }
            break;
        }
        case ClipboardEntryKind::Code:
            tileFill(Color(30, 30, 46), Colors::Transparent);
            bar(8, 12, 20, Color(137, 180, 250));
            bar(14, 20, 24, Color(249, 226, 175));
            bar(14, 28, 18, Color(166, 227, 161));
            bar(8, 36, 10, Color(137, 180, 250));
            break;
        case ClipboardEntryKind::RichText:
            tileFill(Color(255, 247, 237), Color(254, 215, 170));
            ctx->DrawFilledRectangle(Rect2Dd(tile.x + 8 * s, tile.y + 10 * s, 26 * s, 5 * s), Color(234, 88, 12),
                                     0.0f, Colors::Transparent, static_cast<float>(2 * s));
            bar(8, 21, 32, Color(168, 162, 158));
            bar(8, 28, 29, Color(168, 162, 158));
            bar(8, 35, 20, Color(168, 162, 158));
            bar(30, 35, 10, Color(37, 99, 235));
            break;
        case ClipboardEntryKind::Link: {
            tileFill(style.linkTileBackground, style.linkTileBorder);
            if (auto icon = UCImage::Get(IconsDir(iconsDir) + "link.svg")) {
                ctx->DrawMask(style.linkGlyph, *icon,
                              Rect2Dd(tile.x + 12 * s, tile.y + 12 * s, 24 * s, 24 * s), ImageFitMode::Contain);
            }
            break;
        }
        case ClipboardEntryKind::Colour: {
            Color swatch(156, 163, 175);
            ParseClipboardColour(entry.title, swatch);
            ctx->DrawFilledRectangle(tile, swatch, 1.0f, Color(0, 0, 0, 38), static_cast<float>(radius));
            break;
        }
        case ClipboardEntryKind::Files: {
            tileFill(style.tileBackground, style.tileBorder);
            const Color paper = style.compact ? Color(229, 229, 229) : Colors::White;
            const Color edge(156, 163, 175);
            ctx->DrawFilledRectangle(Rect2Dd(tile.x + 18 * s, tile.y + 6 * s, 20 * s, 28 * s), paper, 1.0f, edge,
                                     static_cast<float>(2 * s));
            ctx->DrawFilledRectangle(Rect2Dd(tile.x + 18 * s, tile.y + 25 * s, 20 * s, 6 * s), Color(37, 99, 235),
                                     0.0f, Colors::Transparent, 0.0f);
            ctx->DrawFilledRectangle(Rect2Dd(tile.x + 10 * s, tile.y + 12 * s, 20 * s, 30 * s), paper, 1.0f, edge,
                                     static_cast<float>(2 * s));
            ctx->DrawFilledRectangle(Rect2Dd(tile.x + 10 * s, tile.y + 30 * s, 20 * s, 7 * s), Color(220, 38, 38),
                                     0.0f, Colors::Transparent, 0.0f);
            if (entry.fileCount > 1) {
                const Point2Dd centre(tile.x + 39 * s, tile.y + 39 * s);
                ctx->SetFillPaint(Color(55, 65, 81));
                ctx->FillCircle(centre, 8 * s);
                PaintText(ctx, "+" + std::to_string(std::min(entry.fileCount - 1, 99)),
                          Rect2Dd(centre.x - 7 * s, centre.y - 7 * s, 14 * s, 14 * s),
                          static_cast<float>(6.0 * s), FontWeight::Bold, Colors::White, false);
            }
            break;
        }
        default:   // Text
            tileFill(style.tileBackground, style.tileBorder);
            bar(8, 12, 32, Color(156, 163, 175));
            bar(8, 20, 26, Color(156, 163, 175));
            bar(8, 28, 30, Color(156, 163, 175));
            bar(8, 36, 17, Color(156, 163, 175));
            break;
    }
}

void ClipboardHistoryRowDelegate::PaintActions(IRenderContext* ctx, const ClipboardHistoryEntry& entry,
                                               const ListItemStyleOption& option, int row,
                                               double actionsLeft) const {
    const Rect2Di& r = option.rect;
    const double left = r.x + actionsLeft;
    const double glyph = style.actionGlyph;
    const bool selectedLight = option.isSelected && !style.compact;
    const bool copied = entry.id == copiedId && IsShowingCopied();
    const std::vector<ClipboardRowAction> actions = Actions();
    auto iconOf = [](ClipboardRowAction action) {
        switch (action) {
            case ClipboardRowAction::Copy: return "copy.svg";
            case ClipboardRowAction::Edit: return "edit.svg";
            case ClipboardRowAction::SaveAs: return "save.svg";
            default: return "delete.svg";
        }
    };
    for (size_t i = 0; i < actions.size(); ++i) {
        const double x = left + i * style.actionSize;
        const Point2Dd centre(x + style.actionSize / 2.0, r.y + r.height / 2.0);
        const bool hovered = row == hoverRow && actions[i] == hoverAction;
        Color colour = selectedLight ? style.selectedTitleColor
                     : (option.isHovered || option.isSelected) ? style.actionActiveColor : style.actionColor;
        std::string icon = iconOf(actions[i]);
        if (i == 0 && copied) {
            ctx->SetFillPaint(style.copiedBackground);
            ctx->FillCircle(centre, style.actionSize / 2.0);
            colour = style.copiedColor;
            icon = "check.svg";
        } else if (hovered) {
            const bool destructive = actions[i] == ClipboardRowAction::Delete;
            ctx->SetFillPaint(destructive ? style.deleteHoverBackground
                              : selectedLight ? style.selectedTitleColor.WithAlpha(60) : style.actionHoverBackground);
            ctx->FillCircle(centre, style.actionSize / 2.0);
            if (destructive) colour = style.deleteHoverColor;
        }
        if (auto image = UCImage::Get(IconsDir(iconsDir) + icon)) {
            ctx->DrawMask(colour, *image, Rect2Dd(centre.x - glyph / 2, centre.y - glyph / 2, glyph, glyph),
                          ImageFitMode::Contain);
        }
    }
    if (copied && !style.compact) {
        auto layout = ctx->CreateTextLayout(Tr("Copied"), false);
        FontStyle copiedFont;
        copiedFont.fontSize = 8.5f;
        copiedFont.fontWeight = FontWeight::Bold;
        if (layout) layout->SetFontStyle(copiedFont);
        // As wide as the word needs in the person's language, 62 at least.
        const double w = std::max(62.0, layout ? layout->GetLayoutSize().width + 20.0 : 62.0), h = 22;
        // Beside the icons, or at the row's right edge when they are left of the text.
        const double pillX = style.actionsLeftOfText ? r.x + r.width - style.padding - w : left - w - 10;
        const Rect2Dd pill(pillX, r.y + (r.height - h) / 2.0, w, h);
        ctx->DrawFilledRectangle(pill, style.copiedBackground, 0.0f, Colors::Transparent, static_cast<float>(h / 2));
        if (layout) {
            const Size2Dd size = layout->GetLayoutSize();
            ctx->SetTextPaint(style.copiedColor);
            ctx->DrawTextLayout(*layout, Point2Dd(pill.x + (w - size.width) / 2, pill.y + (h - size.height) / 2));
        }
    }
}

void ClipboardHistoryRowDelegate::RenderItem(IRenderContext* ctx, const IListModel* model, int row, int,
                                             const ListItemStyleOption& option) {
    const auto* history = dynamic_cast<const ClipboardHistoryListModel*>(model);
    const ClipboardHistoryRow* r = history ? history->GetRow(row) : nullptr;
    if (!ctx || !r) return;
    const Rect2Di& rect = option.rect;
    rowWidth = rect.width;

    movedActionsLeft.erase(row);
    if (r->header) {
        ctx->DrawFilledRectangle(Rect2Dd(rect.x, rect.y, rect.width, rect.height), style.headerBackground, 0.0f,
                                 Colors::Transparent, 0.0f);
        PaintText(ctx, r->headerText + "   " + std::to_string(r->headerCount),
                  Rect2Dd(rect.x + style.padding + (style.compact ? 0 : 4), rect.y, rect.width / 2.0, rect.height),
                  style.headerSize, FontWeight::Bold, style.headerColor, false);
        if (!style.compact) {
            ctx->DrawFilledRectangle(Rect2Dd(rect.x, rect.y + rect.height - 1, rect.width, 1), style.divider, 0.0f,
                                     Colors::Transparent, 0.0f);
        }
        return;
    }

    const ClipboardHistoryEntry& entry = r->entry;
    const bool selectedLight = option.isSelected && !style.compact;
    if (style.compact && option.isSelected) {
        // The keyboard's row: an accent bar on its left edge.
        ctx->DrawFilledRectangle(Rect2Dd(rect.x + 2, rect.y + 8, 3, rect.height - 16), UltraCanvasTheme::Current().roles.accent, 0.0f,
                                 Colors::Transparent, 1.5f);
    }
    const double t = style.thumbnailSize;
    PaintThumbnail(ctx, entry, Rect2Dd(rect.x + style.padding, rect.y + (rect.height - t) / 2.0, t, t));

    const bool actions = ActionsVisible(option);
    // Icons left of the text keep their place while hidden (a compact row
    // shows them on hover), so the text does not jump.
    const double actionsWidth = static_cast<double>(Actions().size()) * style.actionSize;
    double actionsLeft = ActionsLeft(rect.width);
    const double textX = style.actionsLeftOfText ? rect.x + actionsLeft + actionsWidth + 8
                                                 : rect.x + style.padding + t + (style.compact ? 10 : 16);
    if (!style.actionsLeftOfText && coveredFrom > 0 && (option.isSelected || entry.id == coveredEntryId)) {
        // The cover (a preview) would hide them: just left of it, never over the thumbnail.
        const double clear = std::max(textX - rect.x, coveredFrom - (style.compact ? 8.0 : 12.0) - actionsWidth);
        if (clear < actionsLeft) {
            actionsLeft = clear;
            movedActionsLeft[row] = clear;
        }
    }
    const double textRight = actions && !style.actionsLeftOfText ? rect.x + actionsLeft - 8
                                                                 : rect.x + rect.width - style.padding;
    double titleX = textX;
    if (entry.pinned) {
        if (auto pin = UCImage::Get(IconsDir(iconsDir) + "pin.svg")) {
            const double side = style.compact ? 13 : 15;
            ctx->DrawMask(selectedLight ? style.selectedTitleColor : style.pinColor, *pin,
                          Rect2Dd(textX, rect.y + rect.height * 0.32 - side / 2, side, side), ImageFitMode::Contain);
            titleX += side + 5;
        }
    }
    const double half = rect.height / 2.0;
    std::string title = ClipboardEntryDisplayTitle(entry);
    std::replace(title.begin(), title.end(), '\n', ' ');
    PaintText(ctx, title.empty() ? ClipboardEntryKindLabel(entry.kind) : title,
              Rect2Dd(titleX, rect.y + half - (style.compact ? 18 : 22), textRight - titleX, style.compact ? 18 : 22),
              style.titleSize, FontWeight::Normal, selectedLight ? style.selectedTitleColor : style.titleColor,
              entry.kind == ClipboardEntryKind::Code);
    // The meta line, its age at the right end.
    const int64_t now = NowMs();
    const Color metaColor = selectedLight ? style.selectedMetaColor : style.metaColor;
    const Rect2Dd metaLine(textX, rect.y + half + 1, textRight - textX, style.compact ? 16 : 20);
    const double ageWidth = PaintText(ctx, FormatClipboardAge(entry.lastUsedAt, now), metaLine, style.metaSize,
                                      FontWeight::Normal, metaColor, false, true);
    PaintText(ctx, DescribeClipboardEntry(entry, now, style.compact, false),
              Rect2Dd(metaLine.x, metaLine.y, metaLine.width - (ageWidth > 0 ? ageWidth + 12 : 0), metaLine.height),
              style.metaSize, FontWeight::Normal, metaColor, false);

    if (actions) PaintActions(ctx, entry, option, row, actionsLeft);
    if (!style.compact && !option.isSelected && !option.isHovered) {
        ctx->DrawFilledRectangle(Rect2Dd(textX, rect.y + rect.height - 1, rect.x + rect.width - textX, 1),
                                 style.divider, 0.0f, Colors::Transparent, 0.0f);
    }
}


// ===== THE THEME =====
ClipboardRowStyle ClipboardRowStyle::FromTheme(const UltraCanvasTheme& theme, const ClipboardRowStyle& base) {
    ClipboardRowStyle s = base;
    const ThemeRoles& r = theme.roles;
    s.titleColor = r.ink;
    s.metaColor = r.inkMuted;
    // Under a dark theme the accent is a light blue that neither white nor
    // dark text reads well on: the selected row is the soft accent with ink.
    s.selectedTitleColor = theme.dark ? r.ink : r.onAccent;
    s.selectedMetaColor = theme.dark ? r.inkMuted : r.onAccent.WithAlpha(220);
    s.headerColor = r.inkMuted;
    s.headerBackground = r.panel;
    s.divider = r.line;
    s.actionColor = r.inkFaint;
    s.actionActiveColor = r.ink;
    s.actionHoverBackground = r.hover;
    s.deleteHoverColor = r.danger;
    s.deleteHoverBackground = r.danger.WithAlpha(40);
    s.pinColor = r.accent;
    s.tileBackground = r.panel;
    s.tileBorder = r.line;
    s.selectionBackground = theme.dark ? r.accentSoft : r.accent;
    if (theme.dark) {
        s.linkTileBackground = r.accentSoft;
        s.linkTileBorder = Colors::Transparent;
        s.linkGlyph = r.accent;
    }
    s.hoverBackground = r.hover;
    s.listBackground = r.well;
    return s;
}
} // namespace UltraCanvas
