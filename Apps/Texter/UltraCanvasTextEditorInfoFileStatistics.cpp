// Apps/Texter/UltraCanvasTextEditorInfoFileStatistics.cpp
// File statistics dialog for the text editor.
// Version: 1.4.1 - the table is wider by ScrollbarStyle::Gutter() when it scrolls
// Version: 1.4.0 - sizes, counts, and the created and modified times, in the person's formats;
//                  the status column fits "Saved" / "Unsaved" in the person's language;
//                  as many rows as fit the monitor (at most 16); more files than fit scroll: the rows sit in a scrolling body under a fixed header
// Version: 1.3.2 - Android (MobilePC) builds: no statx there, the creation time is "Not available"
// Version: 1.3.2 - the status and the totals go through Tr / TrN
// Version: 1.3.1 - a column is as wide as its translated header; the cells fill their columns
// Version: 1.3.0 - the dialog's texts go through Tr / TrF / TrN
// Version: 1.2.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
// V1.2.0: Migrated from the removed legacy layout-manager API (CreateVBoxLayout /
//   CreateGridLayout / GridRowColumnDefinition) to the CSS layout API — the dialog
//   is a flex column and the table is a CSS grid.

#include "UltraCanvasContainer.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraCanvasSpacer.h"
#include "CSSLayout/CSSLayout.h"
#include <vector>
#include <filesystem>
#include <chrono>
#include <ctime>
#include <sstream>
#include <algorithm>
#include "UltraCanvasTextEditor.h"
#include "UltraLocalisation/UltraLocalisation.h"

#if defined(__linux__)
#include <fcntl.h>
#include <sys/stat.h>
#endif

namespace UltraCanvas {
// Helper: a file time as a date and time in the person's formats
// (UltraLocalisation: the regional settings, or the interface language's),
// with seconds - "04.12.2026 07:39:40", "12/4/2026 7:39:40 AM".
static std::string FormatLocalDateTime(std::time_t when) {
    return UltraLocalisation::FormatDateTime(when, UltraLocalisation::DateStyle::Short,
                                             UltraLocalisation::TimeStyle::Medium);
}

static std::string FormatFileTime(const std::filesystem::file_time_type &ftime) {
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ftime - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now()
    );
    return FormatLocalDateTime(std::chrono::system_clock::to_time_t(sctp));
}

// Helper: TrN's text with its count grouped as the person's formats group
// ("53.521 Wörter"): TrN writes the bare digits.
static std::string GroupedCount(std::string text, long long count) {
    const std::string digits = std::to_string(count);
    const size_t at = text.find(digits);
    if (at != std::string::npos) text.replace(at, digits.size(), UltraLocalisation::FormatInteger(count));
    return text;
}

// Helper: count UTF-8 characters and whitespace-delimited words in text.
static void CountWordsAndChars(const std::string &text, int &wordCount, int &charCount) {
    wordCount = 0;
    charCount = 0;
    bool inWord = false;

    for (size_t i = 0; i < text.size();) {
        unsigned char c = static_cast<unsigned char>(text[i]);

        int charBytes = 1;
        if (c >= 0xF0) charBytes = 4;
        else if (c >= 0xE0) charBytes = 3;
        else if (c >= 0xC0) charBytes = 2;

        if (c != '\n' && c != '\r') {
            charCount++;
        }

        bool isWhitespace = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
        if (!isWhitespace && !inWord) {
            wordCount++;
            inWord = true;
        } else if (isWhitespace) {
            inWord = false;
        }

        i += charBytes;
    }
}

// Helper: get creation time string for a file (platform-specific).
static std::string GetFileCreatedTimeString(const std::string &filePath) {
// Not on Android: bionic has statx only from API 30, the APKs start at 28.
#if defined(__linux__) && !defined(__ANDROID__)
    struct statx stx;
    if (statx(AT_FDCWD, filePath.c_str(), 0, STATX_BTIME, &stx) == 0 &&
        (stx.stx_mask & STATX_BTIME)) {
        return FormatLocalDateTime(static_cast<std::time_t>(stx.stx_btime.tv_sec));
    }
    return Tr("Not available");
#elif defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(PathFromUtf8(filePath).c_str(), GetFileExInfoStandard, &fad)) {
        // 100 ns ticks since 1601-01-01 (UTC) to seconds since 1970.
        ULARGE_INTEGER ticks;
        ticks.LowPart = fad.ftCreationTime.dwLowDateTime;
        ticks.HighPart = fad.ftCreationTime.dwHighDateTime;
        const unsigned long long sinceEpoch = ticks.QuadPart - 116444736000000000ULL;
        return FormatLocalDateTime(static_cast<std::time_t>(sinceEpoch / 10000000ULL));
    }
    return Tr("Not available");
#elif defined(__APPLE__)
    struct stat st;
    if (stat(filePath.c_str(), &st) == 0) {
        return FormatLocalDateTime(st.st_birthtime);
    }
    return Tr("Not available");
#else
    return Tr("Not available");
#endif
}

void UltraCanvasTextEditor::OnInfoFileStatistics() {
    if (fileStatsDialog) return;

    // ===== GATHER DATA FOR ALL OPEN DOCUMENTS =====
    struct FileStatRow {
        std::string fileName;
        std::string filePath;
        std::string location;
        std::string sizeStr;
        uintmax_t sizeBytes = 0;
        std::string charset;
        int wordCount = 0;
        int charCount = 0;
        std::string createdStr;
        std::string modifiedStr;
        std::string statusStr;
        bool isModified = false;
        bool isActive = false;
    };

    std::vector<FileStatRow> stats;
    uintmax_t totalBytes = 0;
    long long totalWords = 0;
    long long totalChars = 0;

    const DocumentTab *activeDoc = GetActiveDocument();

    for (const auto &doc : documents) {
        FileStatRow row;
        row.fileName = doc->fileName.empty() ? Tr("(Untitled)") : doc->fileName;
        row.filePath = doc->filePath;
        row.isActive = (doc.get() == activeDoc);
        row.isModified = doc->isModified;
        row.charset = doc->encoding.empty() ? "UTF-8" : doc->encoding;
        row.statusStr = doc->isModified ? Tr("Unsaved") : Tr("Saved");
        row.sizeStr = "—";
        row.createdStr = "—";
        row.modifiedStr = "—";
        row.location = Tr("(not saved)");

        if (!doc->filePath.empty() && std::filesystem::exists(UltraCanvas::PathFromUtf8(doc->filePath))) {
            std::filesystem::path p(UltraCanvas::PathFromUtf8(doc->filePath));
            row.location = PathToUtf8(p.parent_path());

            std::error_code ec;
            uintmax_t fileSize = std::filesystem::file_size(UltraCanvas::PathFromUtf8(doc->filePath), ec);
            if (!ec) {
                row.sizeBytes = fileSize;
                row.sizeStr = UltraLocalisation::FormatFileSize(fileSize);
                totalBytes += fileSize;
            }

            auto lastWriteTime = std::filesystem::last_write_time(UltraCanvas::PathFromUtf8(doc->filePath), ec);
            if (!ec) {
                row.modifiedStr = FormatFileTime(lastWriteTime);
            }

            row.createdStr = GetFileCreatedTimeString(doc->filePath);
        }

        // A word-processing tab keeps its content in the rich editor, not in
        // the text area, so counting the text area would report zero words.
        std::string text;
        if (doc->IsRichDocument() && doc->richEdit) {
            text = doc->richEdit->GetPlainText();
        } else if (doc->textArea) {
            text = doc->textArea->GetText();
        }
        CountWordsAndChars(text, row.wordCount, row.charCount);
        totalWords += row.wordCount;
        totalChars += row.charCount;

        stats.push_back(std::move(row));
    }

    // ===== LAYOUT METRICS =====
    const int dialogPadding = 16;
    const int titleHeight   = 28;
    const int headerHeight  = 26;
    const int rowHeight     = 24;
    const int summaryHeight = 22;
    const int buttonHeight  = 28;
    const int spacing       = 8;

    const int rowCount = static_cast<int>(stats.size());
    const int gridRowCount = std::max(1, rowCount) + 1;  // +1 for header

    // A column is at least as wide as its header: the widths below are the
    // English ones, and a translation can be longer (German "Zeichensatz"
    // needs 85 px in the 70 px Charset column). The header's font is a
    // label's, bold at 11 pt, with 8 px padding on each side.
    FontStyle headerFont = UltraCanvasLabel("StatHdrProbe", 0, 0, 1, 1).GetStyle().fontStyle;
    headerFont.fontWeight = FontWeight::Bold;
    headerFont.fontSize = 11;
    auto fitHeader = [this, &headerFont](int width, const std::string& title) {
        IRenderContext* rc = GetRenderContext();
        if (!rc || title.empty()) return width;
        rc->PushState();
        rc->SetFontStyle(headerFont);
        const int needed = rc->GetTextLineWidth(title) + 2 * 8 + 2;
        rc->PopState();
        return std::max(width, needed);
    };

    // Column widths: marker, name, size, charset, words, chars, modified, status
    const int colMarker   = 26;
    const int colName     = fitHeader(240, Tr("File Name"));
    // The size, count and date columns also fit their values, whose length
    // the person's formats decide ("1.600.023", a 12-hour clock's " AM");
    // the cells' font is a label's at 11 pt, with 6 px padding on each side.
    FontStyle cellFont = headerFont;
    cellFont.fontWeight = FontWeight::Normal;
    auto fitCells = [this, &cellFont, &stats](int width, auto textOf) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) return width;
        rc->PushState();
        rc->SetFontStyle(cellFont);
        for (const FileStatRow& row : stats) {
            width = std::max(width, rc->GetTextLineWidth(textOf(row)) + 2 * 6 + 2);
        }
        rc->PopState();
        return width;
    };
    const int colSize     = fitCells(fitHeader(90, Tr("Size")),
                                     [](const FileStatRow& r) { return r.sizeStr; });
    const int colCharset  = fitHeader(70, Tr("Charset"));
    const int colWords    = fitCells(fitHeader(65, Tr("Words")), [](const FileStatRow& r) {
                                return UltraLocalisation::FormatInteger(r.wordCount); });
    const int colChars    = fitCells(fitHeader(70, Tr("Chars")), [](const FileStatRow& r) {
                                return UltraLocalisation::FormatInteger(r.charCount); });
    const int colModified = fitCells(fitHeader(150, Tr("Modified")),
                                     [](const FileStatRow& r) { return r.modifiedStr; });
    // The status column also fits its values, which are bold too and can be
    // longer than the header (German "Nicht gespeichert"); a cell has 6 px
    // padding on each side, less than a header's 8, so this errs wide.
    const int colStatus   = fitHeader(fitHeader(fitHeader(90, Tr("Status")), Tr("Saved")), Tr("Unsaved"));
    const int gridWidth   = colMarker + colName + colSize + colCharset +
                            colWords + colChars + colModified + colStatus;

    // At most this many rows show; more scroll in the table's body, whose
    // vertical scrollbar takes a track's width out of it - the dialog is that
    // much wider, so the columns keep their widths. 16 rows, or fewer where the
    // dialog would be taller than 85% of the monitor (the cap the framework's
    // own dialogs use), but never fewer than 3.
    const int fixedHeight = dialogPadding * 2
                            + titleHeight + spacing
                            + headerHeight + 2 + spacing
                            + summaryHeight + spacing
                            + buttonHeight + spacing;
    int maxVisibleRows = 16;
    if (UltraCanvasWindowBase* win = GetWindow()) {
        int screenX = 0, screenY = 0, screenW = 0, screenH = 0;
        win->GetScreenBounds(screenX, screenY, screenW, screenH);
        if (screenH > 0) {
            const int fitRows = (static_cast<int>(screenH * 0.85f) - fixedHeight) / (rowHeight + 1);
            maxVisibleRows = std::clamp(fitRows, 3, maxVisibleRows);
        }
    }
    const int visibleRows = std::min(std::max(rowCount, 1), maxVisibleRows);
    const bool bodyScrolls = rowCount > maxVisibleRows;
    ContainerStyle bodyStyle = ContainerStyle::FromTheme();   // the theme's scrollbars
    bodyStyle.autoShowScrollbars = true;
    bodyStyle.autoShowHorizontalScrollbar = false;
    const int scrollbarWidth = bodyScrolls ? bodyStyle.scrollbarStyle.Gutter() : 0;
    const int tableWidth = gridWidth + scrollbarWidth;

    const int dialogWidth = tableWidth + dialogPadding * 2;
    const int gridHeight = headerHeight + 2 + visibleRows * (rowHeight + 1);

    const int dialogHeight = fixedHeight - (headerHeight + 2) + gridHeight;

    // ===== BUILD DIALOG =====
    DialogConfig dlgConfig;
    dlgConfig.title = Tr("File Statistics");
    dlgConfig.dialogType = DialogType::Custom;
    dlgConfig.buttons = DialogButtons::NoButtons;
    dlgConfig.width = dialogWidth;
    dlgConfig.height = dialogHeight;

    fileStatsDialog = UltraCanvasDialogManager::CreateDialog(dlgConfig);

    fileStatsDialog->layout.SetFlexColumn().SetFlexGap(spacing)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    fileStatsDialog->SetPadding(dialogPadding);

    // ===== TITLE =====
    std::string titleText = TrN("File Statistics  —  {n} file open", "File Statistics  —  {n} files open", rowCount);
    auto titleLabel = std::make_shared<UltraCanvasLabel>(
            "StatsTitle", 0, 0, tableWidth, titleHeight);
    titleLabel->SetText(titleText);
    titleLabel->SetFontSize(15);
    titleLabel->SetFontWeight(FontWeight::Bold);
    titleLabel->SetAlignment(TextAlignment::Left);
    fileStatsDialog->AddChild(titleLabel);
    titleLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    titleLabel->size.height = CSSLayout::Dimension::Px(titleHeight);

    // ===== TABLE =====
    // A bordered column: the header grid, then the rows' grid, which scrolls.
    // The 1 px gaps let the table's colour through as grid lines.
    auto tableBox = std::make_shared<UltraCanvasContainer>(
            "StatsTable", 0, 0, tableWidth, gridHeight);
    tableBox->SetBackgroundColor(Color(220, 220, 224));
    tableBox->SetBorders(1, Color(180, 180, 188));
    tableBox->layout.SetFlexColumn().SetFlexGap(1)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto headerGrid = std::make_shared<UltraCanvasContainer>(
            "StatsHeaderGrid", 0, 0, tableWidth, headerHeight);
    headerGrid->SetBackgroundColor(Color(220, 220, 224));

    auto gridContainer = std::make_shared<UltraCanvasContainer>(
            "StatsGridContainer", 0, 0, tableWidth, gridHeight - headerHeight - 3);
    // Opaque: a scroll repaints only this container.
    gridContainer->SetBackgroundColor(Color(220, 220, 224));
    gridContainer->SetContainerStyle(bodyStyle);

    using CSSLayout::GridTrackSize;
    using CSSLayout::GridTrackSizeKind;
    using CSSLayout::Dimension;

    // 8 columns: marker, name (expands), size, charset, words, chars, modified, status.
    std::vector<GridTrackSize> cols = {
            {GridTrackSizeKind::Fixed, Dimension::Px(colMarker)},
            {GridTrackSizeKind::Fr,    Dimension::Fr(1)},          // File Name expands
            {GridTrackSizeKind::Fixed, Dimension::Px(colSize)},
            {GridTrackSizeKind::Fixed, Dimension::Px(colCharset)},
            {GridTrackSizeKind::Fixed, Dimension::Px(colWords)},
            {GridTrackSizeKind::Fixed, Dimension::Px(colChars)},
            {GridTrackSizeKind::Fixed, Dimension::Px(colModified)},
            {GridTrackSizeKind::Fixed, Dimension::Px(colStatus)},
    };
    // The header has a column over the body's scrollbar, so its columns stand
    // over the body's (one pixel less: that column brings a gap of its own).
    std::vector<GridTrackSize> headerCols = cols;
    if (scrollbarWidth > 0) {
        headerCols.push_back({GridTrackSizeKind::Fixed, Dimension::Px(scrollbarWidth - 1)});
    }
    headerGrid->layout.SetGrid()
                      .SetGridColumns(headerCols)
                      .SetGridRows({{GridTrackSizeKind::Fixed, Dimension::Px(headerHeight)}})
                      .SetGridGap(1)
                      .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                      .SetGridAlignItems(CSSLayout::AlignItems::Stretch);

    // Body rows 1..N, one per document (row 1 is the grid's first row).
    std::vector<GridTrackSize> rows;
    for (int r = 1; r < gridRowCount; ++r) {
        rows.push_back({GridTrackSizeKind::Fixed, Dimension::Px(rowHeight)});
    }

    gridContainer->layout.SetGrid()
                        .SetGridColumns(cols)
                        .SetGridRows(rows)
                        .SetGridGap(1)  // 1px gaps act as grid lines via container bg color
                        .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                        .SetGridAlignItems(CSSLayout::AlignItems::Stretch);

    // ----- Header row -----
    auto addHeaderCell = [&](int col, const std::string &title, TextAlignment align) {
        auto label = std::make_shared<UltraCanvasLabel>(
                "StatHdr" + std::to_string(col), 0, 0, 80, headerHeight);
        label->SetText(title);
        label->SetFontSize(11);
        label->SetFontWeight(FontWeight::Bold);
        label->SetTextColor(Color(40, 40, 50));
        label->SetBackgroundColor(Color(235, 235, 240));
        label->SetAlignment(align, VerticalAlignment::Middle);
        label->SetPadding(0, 8, 0, 8);
        // As wide as its column (the grid stretches it): the 80 px it is
        // made with would otherwise cut a longer header in a wider column.
        label->size.width = Dimension::Auto();
        headerGrid->AddChild(label);
        label->layoutItem.SetGridRowColSimplified(0, col);
        label->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    };

    addHeaderCell(0, "",         TextAlignment::Center);
    addHeaderCell(1, Tr("File Name"), TextAlignment::Left);
    addHeaderCell(2, Tr("Size"),     TextAlignment::Right);
    addHeaderCell(3, Tr("Charset"),  TextAlignment::Center);
    addHeaderCell(4, Tr("Words"),    TextAlignment::Right);
    addHeaderCell(5, Tr("Chars"),    TextAlignment::Right);
    addHeaderCell(6, Tr("Modified"), TextAlignment::Center);
    addHeaderCell(7, Tr("Status"),   TextAlignment::Center);
    if (scrollbarWidth > 0) addHeaderCell(8, "", TextAlignment::Center);

    // ----- Data rows -----
    if (rowCount == 0) {
        auto empty = std::make_shared<UltraCanvasLabel>(
                "StatsEmpty", 0, 0, gridWidth, rowHeight);
        empty->SetText(Tr("No files open"));
        empty->SetFontSize(11);
        empty->SetTextColor(Color(120, 120, 120));
        empty->SetBackgroundColor(Colors::White);
        empty->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
        gridContainer->AddChild(empty);
        empty->layoutItem.SetGridRowColSimplified(0, 0, 1, 8);  // span all 8 columns
        empty->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    } else {
        for (int i = 0; i < rowCount; i++) {
            const FileStatRow &s = stats[i];
            const int rowIdx = i + 1;      // the cells' ids count from 1
            const int gridRow = i;         // the body grid's rows from 0
            const bool altRow = (i % 2 == 1);

            Color rowBgColor = s.isActive
                               ? Color(220, 235, 255)
                               : (altRow ? Color(248, 248, 250) : Colors::White);

            auto addCell = [&](int col, const std::string &text, TextAlignment align,
                               Color textColor = Color(30, 30, 30), bool bold = false,
                               const std::string &tooltip = "") {
                auto label = std::make_shared<UltraCanvasLabel>(
                        "StatCell" + std::to_string(rowIdx) + "_" + std::to_string(col),
                        0, 0, 80, rowHeight);
                label->SetText(text);
                label->SetFontSize(11);
                label->SetFontWeight(bold ? FontWeight::Bold : FontWeight::Normal);
                label->SetTextColor(textColor);
                label->SetBackgroundColor(rowBgColor);
                label->SetAlignment(align, VerticalAlignment::Middle);
                label->SetPadding(0, 6, 0, 6);
                if (!tooltip.empty()) label->SetTooltip(tooltip);
                label->size.width = Dimension::Auto();   // fills its column, as the header does
                gridContainer->AddChild(label);
                label->layoutItem.SetGridRowColSimplified(gridRow, col);
                label->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            };

            addCell(0, s.isActive ? "▶" : "",
                    TextAlignment::Center, Color(0, 100, 200), true);

            std::string nameTooltip;
            if (s.filePath.empty()) {
                nameTooltip = Tr("(not saved)");
            } else {
                nameTooltip = s.filePath;
                if (!s.createdStr.empty() && s.createdStr != "—") {
                    nameTooltip += "\n" + TrF("Created: {0}", s.createdStr);
                }
            }
            addCell(1, s.fileName, TextAlignment::Left,
                    Color(30, 30, 30), s.isActive, nameTooltip);

            addCell(2, s.sizeStr,                  TextAlignment::Right,  Color(30, 30, 30), false,
                    s.sizeBytes > 0 ? TrF("{0} bytes", UltraLocalisation::FormatInteger(static_cast<long long>(s.sizeBytes))) : std::string());
            addCell(3, s.charset,                  TextAlignment::Center);
            addCell(4, UltraLocalisation::FormatInteger(s.wordCount), TextAlignment::Right);
            addCell(5, UltraLocalisation::FormatInteger(s.charCount), TextAlignment::Right);
            addCell(6, s.modifiedStr,              TextAlignment::Center);

            Color statusColor = s.isModified ? Color(200, 120, 0) : Color(40, 130, 60);
            addCell(7, s.statusStr, TextAlignment::Center, statusColor, true);
        }
    }

    tableBox->AddChild(headerGrid);
    headerGrid->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    headerGrid->size.height = CSSLayout::Dimension::Px(headerHeight);
    tableBox->AddChild(gridContainer);
    gridContainer->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch)
                             .SetFlexGrow(1);

    fileStatsDialog->AddChild(tableBox);
    tableBox->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tableBox->size.height = CSSLayout::Dimension::Px(gridHeight);

    // ===== SUMMARY FOOTER =====
    std::ostringstream summary;
    summary << TrF("Total: {0}", TrN("{n} file", "{n} files", rowCount))
            << "   •   " << UltraLocalisation::FormatFileSize(totalBytes)
            << "   •   " << GroupedCount(TrN("{n} word", "{n} words", totalWords), totalWords)
            << "   •   " << GroupedCount(TrN("{n} character", "{n} characters", totalChars), totalChars);

    auto summaryLabel = std::make_shared<UltraCanvasLabel>(
            "StatsSummary", 0, 0, tableWidth, summaryHeight);
    summaryLabel->SetText(summary.str());
    summaryLabel->SetFontSize(11);
    summaryLabel->SetFontWeight(FontWeight::Bold);
    summaryLabel->SetTextColor(Color(60, 60, 60));
    summaryLabel->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
    fileStatsDialog->AddChild(summaryLabel);
    summaryLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    summaryLabel->size.height = CSSLayout::Dimension::Px(summaryHeight);

    // ===== OK BUTTON =====
    auto okButton = std::make_shared<UltraCanvasButton>("StatsOK", 0, 0, 80, buttonHeight);
    okButton->SetText(Tr("OK"));
    okButton->onClick = [this]() {
        fileStatsDialog->CloseDialog(DialogResult::OK);
    };
    fileStatsDialog->AddChild(okButton);
    okButton->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    okButton->size.width  = CSSLayout::Dimension::Px(80);
    okButton->size.height = CSSLayout::Dimension::Px(buttonHeight);

    fileStatsDialog->onResult = [this](DialogResult) {
        fileStatsDialog.reset();
    };

    UltraCanvasDialogManager::ShowDialog(fileStatsDialog, nullptr);
}
}