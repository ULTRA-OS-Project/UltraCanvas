// Tests/SpreadsheetPictureTest.cpp
// Pictures on a spreadsheet (UltraCanvasSpreadsheetPicture.h):
//  - a picture's type and own size read from its bytes; placed at a cell at
//    its own size, or made smaller to fit, its proportions kept; columns
//    fitted to their text under it (as after a load) leave its size alone;
//  - the grid inserts one at the active cell (an undo step, "Picture 1"),
//    draws it where it stands and nowhere else, moves it with the cells when
//    scrolled; a click selects it, a drag moves it, a corner handle resizes
//    it keeping its proportions, a side handle stretches it, Delete removes
//    it - each an undo step Undo and Redo take back and forth; rows inserted
//    above it move it down; a chart selected lets go of it;
//  - printed, it is on the page, and the pages reach the cells under it;
//  - .xlsx and .ods keep each picture's anchor, size, bytes, type, name and
//    alt text, beside a chart on the same sheet, on two sheets, and through
//    .xlsx -> .ods and .ods -> .xlsx; the parts are where Excel and
//    LibreOffice look for them (xl/media + an image relationship + a Default
//    content type; Pictures/ + a manifest entry);
//  - a picture Excel anchors to one cell with a size (oneCellAnchor) and one
//    LibreOffice anchors in a cell (a draw:frame inside table:table-cell)
//    are read where they stand;
//  - an SVG picture in .xlsx: a PNG copy as large as it is shown, which the
//    blip names for a program that draws no SVG, the SVG in the blip's
//    extension (asvg:svgBlip); read back as the SVG, or as the copy where
//    the SVG's part is missing.
// The grid is drawn on an off-screen raster (RasterPageTarget): no window,
// no display. The pictures are made here: plain PNGs of one colour.
//
// Usage: SpreadsheetPictureTest
// Exit code is the number of failed checks.
// Version: 1.1.0 - an SVG picture in .xlsx: its PNG copy and the blip's SVG extension
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "IODeviceManager/UltraCanvasIODevicePrinterRasterTarget.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetChart.h"
#include "UltraCanvasSpreadsheetPicture.h"
#include "UltraCanvasSpreadsheetPrint.h"
#include "UltraCanvasZipPackage.h"

#include <cairo/cairo.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <regex>
#include <string>
#include <system_error>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

std::string Box(const Rect2Di& r) {
    return std::to_string(r.x) + "," + std::to_string(r.y) + " " + std::to_string(r.width) + "x" + std::to_string(r.height);
}

// A `width` x `height` PNG of one colour.
std::vector<uint8_t> SolidPng(int width, int height, double r, double g, double b) {
    std::vector<uint8_t> png;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, r, g, b);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_write_to_png_stream(surface, [](void* closure, const unsigned char* data, unsigned int length) {
        auto* out = static_cast<std::vector<uint8_t>*>(closure);
        out->insert(out->end(), data, data + length);
        return CAIRO_STATUS_SUCCESS;
    }, &png);
    cairo_surface_destroy(surface);
    return png;
}

bool IsRed(const uint8_t* p) { return p[0] > 200 && p[1] < 60 && p[2] < 60; }

// How many red pixels `target` holds inside `area`, and outside it.
void CountRed(const RasterPageTarget& target, const Rect2Di& area, int& inside, int& outside) {
    inside = outside = 0;
    int y = 0;
    target.ForEachRow([&](const uint8_t* rgba, int width) {
        for (int x = 0; x < width; ++x) {
            if (!IsRed(rgba + 4 * x)) continue;
            const bool in = x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height;
            (in ? inside : outside)++;
        }
        ++y;
        return true;
    });
}

void Draw(UltraCanvasSpreadsheet& grid, RasterPageTarget& target) {
    target.BeginPage();
    grid.Render(target.GetRenderContext(), Rect2Df(0, 0, grid.GetWidth(), grid.GetHeight()));
}

UCEvent Mouse(UCEventType type, int x, int y) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.pointer = Point2Di(x, y);
    e.pointerWindow = e.pointer;
    return e;
}

void Click(UltraCanvasSpreadsheet& grid, int x, int y) {
    grid.OnEvent(Mouse(UCEventType::MouseDown, x, y));
    grid.OnEvent(Mouse(UCEventType::MouseUp, x, y));
}

void DragFromTo(UltraCanvasSpreadsheet& grid, int x, int y, int toX, int toY) {
    grid.OnEvent(Mouse(UCEventType::MouseDown, x, y));
    grid.OnEvent(Mouse(UCEventType::MouseMove, (x + toX) / 2, (y + toY) / 2));
    grid.OnEvent(Mouse(UCEventType::MouseMove, toX, toY));
    grid.OnEvent(Mouse(UCEventType::MouseUp, toX, toY));
}

void Key(UltraCanvasSpreadsheet& grid, UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    grid.OnEvent(e);
}

bool SameAnchor(const SpreadsheetChartAnchor& a, const SpreadsheetChartAnchor& b) {
    return a.from == b.from && a.to == b.to && a.fromOffsetX == b.fromOffsetX && a.fromOffsetY == b.fromOffsetY &&
           a.toOffsetX == b.toOffsetX && a.toOffsetY == b.toOffsetY;
}

std::string Describe(const SpreadsheetChartAnchor& a) {
    return std::to_string(a.from.col) + "/" + std::to_string(a.from.row) + "+" + std::to_string(a.fromOffsetX) + "," +
           std::to_string(a.fromOffsetY) + " -> " + std::to_string(a.to.col) + "/" + std::to_string(a.to.row) + "+" +
           std::to_string(a.toOffsetX) + "," + std::to_string(a.toOffsetY);
}

// The workbook the files are checked with: on "Report", a column chart of
// A1:B5 and two pictures (one with alt text, one moved a few pixels into its
// cells); on "Logos", one picture.
std::shared_ptr<UltraCanvasSpreadsheet> BuildWorkbook(const std::vector<uint8_t>& red, const std::vector<uint8_t>& blue) {
    auto book = std::make_shared<UltraCanvasSpreadsheet>("book", 0, 0, 1000, 700);
    book->RenameSheet(0, "Report");
    book->AddSheet("Logos");
    SpreadsheetSheet& report = *book->GetSheet(0);
    report.SetCellValue(0, 0, std::string("Item"));
    report.SetCellValue(0, 1, std::string("Amount"));
    for (int i = 0; i < 4; ++i) {
        report.SetCellValue(i + 1, 0, std::string("Item ") + std::to_string(i + 1));
        report.SetCellValue(i + 1, 1, 10.0 * (i + 1));
    }
    book->SetActiveSheet(0);
    book->Select(CellRange(0, 0, 4, 1));
    book->InsertChartFromSelection(RichChart::Kind::Column);

    SpreadsheetPicture logo = MakeSpreadsheetPicture(red);
    logo.description = "The red square";
    PlaceSpreadsheetPicture(report, logo, 8, 1);
    book->InsertPicture(logo);
    SpreadsheetPicture second = MakeSpreadsheetPicture(blue, "image/png");
    second.name = "Blue band";
    PlaceSpreadsheetPicture(report, second, 12, 4);
    Rect2Di box = SpreadsheetChartBox(report, second.anchor);
    box.x += 7;
    box.y += 3;
    second.anchor = SpreadsheetChartAnchorForBox(report, box);
    book->InsertPicture(second);

    book->SetActiveSheet(1);
    SpreadsheetPicture alone = MakeSpreadsheetPicture(blue);
    PlaceSpreadsheetPicture(*book->GetSheet(1), alone, 2, 2);
    book->InsertPicture(alone);
    book->SetActiveSheet(0);
    return book;
}

// `book` holds the pictures BuildWorkbook made, read back from `label`.
void CheckWorkbook(UltraCanvasSpreadsheet& book, const UltraCanvasSpreadsheet& built, const std::string& label) {
    const SpreadsheetSheet* report = book.GetSheetByName("Report");
    const SpreadsheetSheet* logos = book.GetSheetByName("Logos");
    Check(report && logos, label + ": both sheets");
    if (!report || !logos) return;
    Check(report->GetCharts().size() == 1, label + ": the chart is still on Report");
    Check(report->GetPictures().size() == 2 && logos->GetPictures().size() == 1,
          label + ": two pictures on Report, one on Logos (" + std::to_string(report->GetPictures().size()) + ", " +
              std::to_string(logos->GetPictures().size()) + ")");
    if (report->GetPictures().size() != 2 || logos->GetPictures().size() != 1) return;
    const auto& was = built.GetSheet(0)->GetPictures();
    for (size_t i = 0; i < 2; ++i) {
        const SpreadsheetPicture& p = report->GetPictures()[i];
        const SpreadsheetPicture& w = was[i];
        Check(SameAnchor(p.anchor, w.anchor),
              label + ": picture " + std::to_string(i + 1) + " stands where it stood (" + Describe(p.anchor) + ", was " +
                  Describe(w.anchor) + ")");
        Check(p.HasData() && *p.data == *w.data, label + ": picture " + std::to_string(i + 1) + " has its bytes");
        Check(p.mimeType == "image/png", label + ": ...as a PNG (" + p.mimeType + ")");
        Check(p.name == w.name, label + ": ...named \"" + p.name + "\"");
    }
    Check(report->GetPictures()[0].description == "The red square",
          label + ": the first keeps its alt text (\"" + report->GetPictures()[0].description + "\")");
    Check(SameAnchor(logos->GetPictures()[0].anchor, built.GetSheet(1)->GetPictures()[0].anchor),
          label + ": the picture on Logos stands where it stood");
}

// A copy of the package at `from` with `entry` replaced by `xml`.
bool RewriteEntry(const std::string& from, const std::string& to, const std::string& entry, const std::string& xml) {
    UCZipPackageReader reader;
    if (!reader.Open(from)) return false;
    UCZipPackageWriter writer;
    if (!writer.Open(to)) return false;
    for (const std::string& name : reader.EntryNames()) {
        std::string data;
        if (name == entry) data = xml;
        else if (!reader.ReadEntry(name, data)) return false;
        if (!writer.AddEntry(name, data, name != "mimetype")) return false;
    }
    return writer.Finalize();
}

} // namespace

int main() {
    std::printf("=== Spreadsheet pictures: placed, drawn, handled, printed and kept in files ===\n");
    const std::vector<uint8_t> red = SolidPng(80, 40, 1.0, 0.0, 0.0);
    const std::vector<uint8_t> blue = SolidPng(60, 30, 0.0, 0.0, 1.0);
    const std::vector<uint8_t> big = SolidPng(1600, 800, 1.0, 0.0, 0.0);

    // 1. The model.
    SpreadsheetPicture made = MakeSpreadsheetPicture(red);
    int w = 0, h = 0;
    Check(made.mimeType == "image/png" && made.HasData(), "a PNG's type read from its bytes (" + made.mimeType + ")");
    Check(SpreadsheetPictureOwnSize(made, w, h) && w == 80 && h == 40,
          "its own size, 80 x 40 (" + std::to_string(w) + " x " + std::to_string(h) + ")");
    Check(SpreadsheetPictureExtension("image/jpeg") == "jpeg" && SpreadsheetPictureExtension("image/svg+xml") == "svg" &&
              SpreadsheetPictureExtension("image/x-emf") == "emf",
          "the extensions a type is stored with");
    Check(SpreadsheetPictureMimeType({'G', 'I', 'F', '8', '9', 'a', 0, 0}) == "image/gif" &&
              SpreadsheetPictureMimeType({0xFF, 0xD8, 0xFF, 0xE0}) == "image/jpeg",
          "GIF and JPEG known by their first bytes");

    auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 900, 600);
    SpreadsheetSheet& sheet = *grid->GetActiveSheet();
    {
        SpreadsheetPicture placed = made;
        PlaceSpreadsheetPicture(sheet, placed, 1, 1);
        const Rect2Di box = SpreadsheetChartBox(sheet, placed.anchor);
        const Rect2Di b2 = SpreadsheetChartBox(sheet, SpreadsheetChartAnchor{CellAddress(1, 1), CellAddress(1, 1)});
        Check(box.x == b2.x && box.y == b2.y && box.width == 80 && box.height == 40,
              "placed at B2 at its own size " + Box(box));
        SpreadsheetPicture large = MakeSpreadsheetPicture(big);
        PlaceSpreadsheetPicture(sheet, large, 0, 0);
        const Rect2Di fitted = SpreadsheetChartBox(sheet, large.anchor);
        Check(fitted.width == 640 && fitted.height == 320, "a 1600 x 800 picture made 640 x 320 to fit " + Box(fitted));
    }

    // Columns fitted to their text under a picture (as after a file is
    // loaded) leave its size alone: it moves with its cells, its size its own.
    {
        auto fitted = std::make_shared<UltraCanvasSpreadsheet>("fitted", 0, 0, 900, 600);
        SpreadsheetSheet& cells = *fitted->GetActiveSheet();
        cells.SetCellValue(0, 0, std::string("x"));
        cells.SetCellValue(0, 1, std::string("y"));
        SpreadsheetPicture wide = MakeSpreadsheetPicture(red);
        PlaceSpreadsheetPicture(cells, wide, 2, 0);
        Rect2Di start = SpreadsheetChartBox(cells, wide.anchor);
        start.x += 10;
        wide.anchor = SpreadsheetChartAnchorForBox(cells, start);
        fitted->InsertPicture(wide);
        cells.AutoFitUnsizedColumns(CellTextMeasureFn());
        const Rect2Di after = SpreadsheetChartBox(cells, cells.GetPictures()[0].anchor);
        Check(cells.GetColumnWidth(0) < 85 && after.x == 10 && after.width == 80 && after.height == 40,
              "columns fitted under it (A now " + std::to_string(cells.GetColumnWidth(0)) + " px): it keeps its size " +
                  Box(start) + " -> " + Box(after));
    }

    // 2. Inserted at the active cell.
    grid->SetActiveCell(2, 2);
    const int index = grid->InsertPictureFromData(red, "", "A red rectangle");
    Check(index == 0 && grid->GetPictureCount() == 1, "a picture inserted at C3");
    Check(grid->GetSelectedPicture() == 0, "the new picture is selected");
    Check(grid->GetPicture(0) && grid->GetPicture(0)->name == "Picture 1" &&
              grid->GetPicture(0)->description == "A red rectangle",
          "named Picture 1, with its alt text");
    Check(grid->CanUndo() && grid->GetUndoDescription() == "Insert picture", "inserting it is an undo step");
    Check(grid->InsertPictureFromData({'n', 'o', 't', ' ', 'a', ' ', 'p', 'i', 'c', 't', 'u', 'r', 'e'}) == -1 &&
              grid->GetPictureCount() == 1,
          "bytes that are no picture are refused");
    Rect2Di box = grid->GetPictureBounds(0);
    const Rect2Di c3 = grid->GetCellBounds(2, 2);
    Check(box.x == c3.x && box.y == c3.y && box.width == 80 && box.height == 40, "its box on screen " + Box(box));

    RasterPageTarget target(900, 600, 96, 96);
    if (!target.IsValid()) {
        std::printf("  skipped: no off-screen surface in this build\n");
        return failures;
    }

    // 3. Drawn where it stands, and nowhere else.
    Draw(*grid, target);
    int inside = 0, outside = 0;
    CountRed(target, box, inside, outside);
    Check(inside > 80 * 40 * 8 / 10, "drawn in its box (" + std::to_string(inside) + " red pixels)");
    Check(outside == 0, "and not outside it (" + std::to_string(outside) + ")");

    // Scrolled down two rows: it moves up with the cells.
    sheet.SetScrollPosition(2, 0);
    const Rect2Di scrolled = grid->GetPictureBounds(0);
    Check(scrolled.y == box.y - 2 * sheet.GetRowHeight(0) && scrolled.x == box.x, "scrolled, it moves up " + Box(scrolled));
    sheet.SetScrollPosition(0, 0);

    // 4. A click on a cell lets go of it; a click on it selects it.
    const Rect2Di away = grid->GetCellBounds(15, 0);
    Click(*grid, away.x + 5, away.y + 5);
    Check(grid->GetSelectedPicture() == -1, "a click on a cell deselects it");
    Click(*grid, box.x + 20, box.y + 20);
    Check(grid->GetSelectedPicture() == 0, "a click on it selects it");
    Check(grid->GetSelection().start.row == 15, "...and leaves the cells' selection as it was");

    // 5. Dragged a column right and two rows down.
    const int column = sheet.GetColumnWidth(2);
    const int rows = sheet.GetRowHeight(2) + sheet.GetRowHeight(3);
    const SpreadsheetChartAnchor before = grid->GetPicture(0)->anchor;
    DragFromTo(*grid, box.x + 20, box.y + 20, box.x + 20 + column, box.y + 20 + rows);
    const SpreadsheetChartAnchor moved = grid->GetPicture(0)->anchor;
    Check(moved.from.col == before.from.col + 1 && moved.from.row == before.from.row + 2,
          "dragged, it stands a column right and two rows down (" + Describe(moved) + ")");
    Check(grid->GetUndoDescription() == "Move picture", "moving it is an undo step");
    grid->Undo();
    Check(SameAnchor(grid->GetPicture(0)->anchor, before), "Undo puts it back");
    grid->Redo();
    Check(SameAnchor(grid->GetPicture(0)->anchor, moved), "Redo moves it again");

    // 6. The bottom-right corner keeps its proportions; the right side stretches it.
    Rect2Di start = grid->GetPictureBounds(0);
    grid->SelectPicture(0);
    DragFromTo(*grid, start.x + start.width, start.y + start.height, start.x + start.width + 40,
               start.y + start.height + 5);
    Rect2Di resized = grid->GetPictureBounds(0);
    Check(resized.x == start.x && resized.y == start.y && resized.width == 120 && resized.height == 60,
          "the corner handle makes it 120 x 60, its proportions kept " + Box(start) + " -> " + Box(resized));
    Check(grid->GetUndoDescription() == "Resize picture", "resizing it is an undo step");
    start = resized;
    DragFromTo(*grid, start.x + start.width, start.y + start.height / 2, start.x + start.width + 30,
               start.y + start.height / 2 + 15);
    resized = grid->GetPictureBounds(0);
    Check(resized.width == start.width + 30 && resized.height == start.height,
          "the right side stretches it to " + Box(resized));
    grid->Undo();
    grid->Undo();
    Check(grid->GetPictureBounds(0).width == 80 && grid->GetPictureBounds(0).height == 40, "two Undos: 80 x 40 again");

    // 7. Rows inserted above it move it down with its cells.
    const int fromRow = grid->GetPicture(0)->anchor.from.row;
    grid->InsertRowsAt(0, 3);
    Check(grid->GetPicture(0) && grid->GetPicture(0)->anchor.from.row == fromRow + 3, "three rows inserted above: three rows down");
    grid->Undo();
    Check(grid->GetPicture(0) && grid->GetPicture(0)->anchor.from.row == fromRow, "Undo takes the rows and the move back");

    // 8. A chart selected lets go of the picture, and the other way round.
    SpreadsheetSheet& cells = *grid->GetActiveSheet();
    cells.SetCellValue(20, 0, std::string("x"));
    cells.SetCellValue(20, 1, std::string("y"));
    cells.SetCellValue(21, 0, std::string("a"));
    cells.SetCellValue(21, 1, 5.0);
    grid->Select(CellRange(20, 0, 21, 1));
    Check(grid->InsertChartFromSelection(RichChart::Kind::Column) == 0, "a chart beside it");
    grid->SelectPicture(0);
    Check(grid->GetSelectedPicture() == 0 && grid->GetSelectedChart() == -1, "the picture selected, the chart is not");
    grid->SelectChart(0);
    Check(grid->GetSelectedChart() == 0 && grid->GetSelectedPicture() == -1, "the chart selected, the picture is not");
    grid->Undo();   // the chart goes again
    Check(grid->GetChartCount() == 0 && grid->GetPictureCount() == 1, "Undo takes the chart away, the picture stays");

    // A chart lying over the selected picture's corner: the handle there is
    // still the picture's.
    {
        auto over = std::make_shared<UltraCanvasSpreadsheet>("over", 0, 0, 900, 600);
        SpreadsheetSheet& cells = *over->GetActiveSheet();
        cells.SetCellValue(0, 5, std::string("x"));
        cells.SetCellValue(0, 6, std::string("y"));
        cells.SetCellValue(1, 5, std::string("a"));
        cells.SetCellValue(1, 6, 5.0);
        SpreadsheetPicture under = MakeSpreadsheetPicture(red);
        PlaceSpreadsheetPicture(cells, under, 3, 1);
        over->InsertPicture(under);
        const Rect2Di pic = over->GetPictureBounds(0);
        over->Select(CellRange(0, 5, 1, 6));
        over->InsertChartFromSelection(RichChart::Kind::Column);
        SpreadsheetChart chart = *over->GetChart(0);
        Rect2Di chartBox = SpreadsheetChartBox(cells, chart.anchor);
        const Rect2Di picBox = SpreadsheetChartBox(cells, over->GetActiveSheet()->GetPictures()[0].anchor);
        chartBox.x = picBox.x + picBox.width / 2;
        chartBox.y = picBox.y + picBox.height / 2;
        chart.anchor = SpreadsheetChartAnchorForBox(cells, chartBox);
        over->SetChart(0, chart);
        over->SelectPicture(0);
        DragFromTo(*over, pic.x + pic.width, pic.y + pic.height, pic.x + pic.width + 40, pic.y + pic.height + 20);
        const Rect2Di grown = over->GetPictureBounds(0);
        Check(over->GetSelectedPicture() == 0 && over->GetSelectedChart() == -1 && grown.width == 120 && grown.height == 60,
              "the selected picture's corner under a chart still resizes it " + Box(pic) + " -> " + Box(grown));
    }

    // 9. Delete removes it; Undo brings it back.
    grid->SelectPicture(0);
    Key(*grid, UCKeys::Delete);
    Check(grid->GetPictureCount() == 0, "Delete removes the selected picture");
    grid->Undo();
    Check(grid->GetPictureCount() == 1 && grid->GetPicture(0)->HasData(), "Undo brings it back, its bytes with it");

    // 10. Printed: on the page, and the pages reach the cells under it.
    {
        SpreadsheetSheet& printedSheet = *grid->GetActiveSheet();
        SpreadsheetPicture beyond = MakeSpreadsheetPicture(red);
        PlaceSpreadsheetPicture(printedSheet, beyond, 3, 9);   // J4, beyond every cell in use
        grid->InsertPicture(beyond);
        SpreadsheetPrintPages pages(printedSheet);
        const int count = pages.Paginate();
        int lastCol = -1;
        for (int i = 0; i < count; ++i) lastCol = std::max(lastCol, pages.GetPageCells(i).end.col);
        Check(count >= 1 && lastCol >= 9, "the pages reach the picture in column J (" + std::to_string(lastCol) + ")");
        RasterPageTarget paper(612, 792, 72, 72);
        paper.BeginPage();
        pages.RenderPage(paper.GetRenderContext(), 0);
        int printed = 0, none = 0;
        CountRed(paper, Rect2Di(0, 0, 612, 792), printed, none);
        Check(printed > 1000, "the first page shows the pictures (" + std::to_string(printed) + " red pixels)");
        grid->Undo();
    }

    // 11. In files.
    std::error_code ec;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8("uc-picture-roundtrip-" + std::to_string(stamp));
    fs::create_directories(dir, ec);
    const std::string xlsx = PathToUtf8(dir / "pictures.xlsx");
    const std::string ods = PathToUtf8(dir / "pictures.ods");
    auto book = BuildWorkbook(red, blue);
    Check(book->GetSheet(0)->GetPictures().size() == 2 && book->GetSheet(1)->GetPictures().size() == 1,
          "the workbook holds three pictures and a chart");
    Check(book->SaveToFile(xlsx), "saved as .xlsx " + book->GetLastError());
    Check(book->SaveToFile(ods), "saved as .ods " + book->GetLastError());
    {
        UCZipPackageReader package;
        Check(package.Open(xlsx), "the .xlsx opens as a package");
        std::string drawing, rels, types, media;
        Check(package.ReadEntry("xl/drawings/drawing1.xml", drawing) && drawing.find("<xdr:pic>") != std::string::npos &&
                  drawing.find("<xdr:graphicFrame") != std::string::npos && drawing.find("descr=\"The red square\"") != std::string::npos,
              "Report's drawing holds the pictures and the chart");
        Check(package.ReadEntry("xl/drawings/_rels/drawing1.xml.rels", rels) &&
                  rels.find("relationships/image\" Target=\"../media/image1.png\"") != std::string::npos,
              "an image relationship names xl/media/image1.png");
        Check(package.ReadEntry("xl/media/image1.png", media) && media.size() == red.size(), "the PNG is kept as it was");
        Check(package.ReadEntry("[Content_Types].xml", types) &&
                  types.find("<Default Extension=\"png\" ContentType=\"image/png\"/>") != std::string::npos,
              "PNG has a Default content type");
        Check(package.HasEntry("xl/drawings/drawing2.xml") && package.HasEntry("xl/media/image3.png"),
              "Logos has a drawing of its own, its picture image3.png");
    }
    {
        UCZipPackageReader package;
        Check(package.Open(ods), "the .ods opens as a package");
        std::string content, manifest;
        Check(package.ReadEntry("content.xml", content) && content.find("<draw:image xlink:href=\"Pictures/image1.png\"") != std::string::npos &&
                  content.find("<svg:desc>The red square</svg:desc>") != std::string::npos,
              "content.xml holds the picture frames, with the alt text");
        Check(package.ReadEntry("META-INF/manifest.xml", manifest) &&
                  manifest.find("manifest:full-path=\"Pictures/image1.png\" manifest:media-type=\"image/png\"") != std::string::npos,
              "the manifest lists Pictures/image1.png");
    }
    for (const std::string& path : {xlsx, ods}) {
        auto loaded = std::make_shared<UltraCanvasSpreadsheet>("loaded", 0, 0, 1000, 700);
        const std::string label = fs::path(PathFromUtf8(path)).extension().string();
        Check(loaded->LoadFromFile(path), label + " loaded " + loaded->GetLastError());
        CheckWorkbook(*loaded, *book, label);
        // Across: saved in the other format, and read once more.
        const std::string across = PathToUtf8(dir / (label == ".xlsx" ? "across.ods" : "across.xlsx"));
        Check(loaded->SaveToFile(across), label + " saved in the other format");
        auto again = std::make_shared<UltraCanvasSpreadsheet>("again", 0, 0, 1000, 700);
        Check(again->LoadFromFile(across), label + " -> the other format loaded");
        CheckWorkbook(*again, *book, label + " -> the other format");
    }

    // 12. As Excel writes one: a oneCellAnchor with its size; as LibreOffice
    //     anchors one: a frame in a cell, its position from the cell's corner.
    {
        std::string drawing;
        UCZipPackageReader package;
        if (package.Open(xlsx) && package.ReadEntry("xl/drawings/drawing2.xml", drawing)) {
            const size_t open = drawing.find("<xdr:twoCellAnchor");
            const size_t pic = drawing.find("<xdr:pic>");
            const size_t close = drawing.find("</xdr:twoCellAnchor>");
            if (open != std::string::npos && pic != std::string::npos && close != std::string::npos) {
                const std::string one =
                    "<xdr:oneCellAnchor><xdr:from><xdr:col>3</xdr:col><xdr:colOff>95250</xdr:colOff><xdr:row>4</xdr:row>"
                    "<xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:ext cx=\"952500\" cy=\"476250\"/>" +
                    drawing.substr(pic, close - pic) + "</xdr:oneCellAnchor>";
                drawing.replace(open, close + std::string("</xdr:twoCellAnchor>").size() - open, one);
            }
            package.Close();
            const std::string edited = PathToUtf8(dir / "onecell.xlsx");
            Check(RewriteEntry(xlsx, edited, "xl/drawings/drawing2.xml", drawing), "an .xlsx with a oneCellAnchor picture");
            auto loaded = std::make_shared<UltraCanvasSpreadsheet>("one", 0, 0, 1000, 700);
            const SpreadsheetSheet* logos = loaded->LoadFromFile(edited) ? loaded->GetSheetByName("Logos") : nullptr;
            Check(logos && logos->GetPictures().size() == 1, "its picture is read");
            if (logos && logos->GetPictures().size() == 1) {
                const SpreadsheetPicture& p = logos->GetPictures()[0];
                const Rect2Di at = SpreadsheetChartBox(*logos, p.anchor);
                const Rect2Di d5 = SpreadsheetChartBox(*logos, SpreadsheetChartAnchor{CellAddress(4, 3), CellAddress(4, 3)});
                Check(p.anchor.from == CellAddress(4, 3) && p.anchor.fromOffsetX == 10 && at.x == d5.x + 10 &&
                          at.width == 100 && at.height == 50,
                      "at D5 ten pixels in, 100 x 50 " + Box(at));
            }
        }
    }
    {
        std::string content;
        UCZipPackageReader package;
        if (package.Open(ods) && package.ReadEntry("content.xml", content)) {
            // Logos' frame moved out of its table:shapes into cell C2, half a
            // centimetre from the cell's corner each way, with no end cell
            // (its size says where it ends). Logos holds no cells: its rows
            // are replaced.
            const size_t logos = content.find("table:name=\"Logos\"");
            const size_t shapes = content.find("<table:shapes>", logos);
            const size_t shapesEnd = content.find("</table:shapes>", shapes);
            const size_t tableEnd = content.find("</table:table>", logos);
            if (logos != std::string::npos && shapes != std::string::npos && shapesEnd < tableEnd) {
                std::string frame = content.substr(shapes + 14, shapesEnd - shapes - 14);
                frame = std::regex_replace(frame, std::regex("svg:x=\"[^\"]*\""), "svg:x=\"0.5cm\"");
                frame = std::regex_replace(frame, std::regex("svg:y=\"[^\"]*\""), "svg:y=\"0.5cm\"");
                frame = std::regex_replace(frame, std::regex(" table:end-(cell-address|x|y)=\"[^\"]*\""), "");
                const std::string cells = "<table:table-row><table:table-cell/></table:table-row>"
                                          "<table:table-row><table:table-cell/><table:table-cell/><table:table-cell>" +
                                          frame + "</table:table-cell></table:table-row>";
                const size_t firstRow = content.find("<table:table-row", shapesEnd);
                const size_t rowsFrom = firstRow < tableEnd ? firstRow : tableEnd;
                content.replace(rowsFrom, tableEnd - rowsFrom, cells);
                content.erase(shapes, shapesEnd + 15 - shapes);
            }
            package.Close();
            const std::string edited = PathToUtf8(dir / "incell.ods");
            Check(RewriteEntry(ods, edited, "content.xml", content), "an .ods with a picture anchored in a cell");
            auto loaded = std::make_shared<UltraCanvasSpreadsheet>("cell", 0, 0, 1000, 700);
            const SpreadsheetSheet* sheetLogos = loaded->LoadFromFile(edited) ? loaded->GetSheetByName("Logos") : nullptr;
            Check(sheetLogos && sheetLogos->GetPictures().size() == 1, "its picture is read");
            if (sheetLogos && sheetLogos->GetPictures().size() == 1) {
                const SpreadsheetPicture& p = sheetLogos->GetPictures()[0];
                const Rect2Di at = SpreadsheetChartBox(*sheetLogos, p.anchor);
                const Rect2Di c2 = SpreadsheetChartBox(*sheetLogos, SpreadsheetChartAnchor{CellAddress(1, 2), CellAddress(1, 2)});
                Check(p.anchor.from == CellAddress(1, 2) && std::abs(at.x - (c2.x + 19)) <= 1 && std::abs(at.y - (c2.y + 19)) <= 1 &&
                          at.width == 60 && at.height == 30,
                      "in C2, half a centimetre into it, 60 x 30 " + Box(at) + " (C2 at " + Box(c2) + ")");
            }
        }
    }

    // 13. An SVG in .xlsx: the blip names a PNG copy, which Excel before
    //     2016 and other programs draw; its extension names the SVG.
    {
        const std::string svgText =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"80\" height=\"40\">"
            "<rect width=\"80\" height=\"40\" fill=\"#00C000\"/></svg>";
        const std::vector<uint8_t> svg(svgText.begin(), svgText.end());
        auto svgBook = std::make_shared<UltraCanvasSpreadsheet>("svg", 0, 0, 1000, 700);
        SpreadsheetPicture drawing = MakeSpreadsheetPicture(svg);
        Check(drawing.mimeType == "image/svg+xml", "an SVG's type read from its bytes (" + drawing.mimeType + ")");
        PlaceSpreadsheetPicture(*svgBook->GetSheet(0), drawing, 1, 1);
        const Rect2Di shown = SpreadsheetChartBox(*svgBook->GetSheet(0), drawing.anchor);
        svgBook->InsertPicture(drawing);
        const std::string svgXlsx = PathToUtf8(dir / "svg.xlsx");
        Check(svgBook->SaveToFile(svgXlsx), "a sheet with an SVG saved as .xlsx " + svgBook->GetLastError());
        UCZipPackageReader package;
        std::string sheetDrawing, rels, types, svgPart, pngPart;
        Check(package.Open(svgXlsx) && package.ReadEntry("xl/drawings/drawing1.xml", sheetDrawing) &&
                  package.ReadEntry("xl/drawings/_rels/drawing1.xml.rels", rels) &&
                  package.ReadEntry("[Content_Types].xml", types),
              "its drawing and relationships");
        Check(sheetDrawing.find("<a:blip r:embed=\"rId2\"><a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\">"
                                "<asvg:svgBlip xmlns:asvg=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\" "
                                "r:embed=\"rId1\"/></a:ext></a:extLst></a:blip>") != std::string::npos,
              "the blip names the PNG copy (rId2), its extension the SVG (rId1)");
        Check(rels.find("Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
                        "Target=\"../media/image1.svg\"") != std::string::npos &&
                  rels.find("Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
                            "Target=\"../media/image2.png\"") != std::string::npos,
              "rId1 is xl/media/image1.svg, rId2 xl/media/image2.png");
        Check(package.ReadEntry("xl/media/image1.svg", svgPart) && svgPart == svgText, "the SVG kept as it was");
        Check(types.find("<Default Extension=\"svg\" ContentType=\"image/svg+xml\"/>") != std::string::npos &&
                  types.find("<Default Extension=\"png\" ContentType=\"image/png\"/>") != std::string::npos,
              "both types are declared");
        Check(package.ReadEntry("xl/media/image2.png", pngPart) && pngPart.compare(0, 8, "\x89PNG\r\n\x1A\n") == 0,
              "the copy is a PNG (" + std::to_string(pngPart.size()) + " bytes)");
        // As large as it is shown, two pixels to the screen's one, and green.
        const std::shared_ptr<UCImage> copy = UCImage::LoadFromMemory(std::vector<uint8_t>(pngPart.begin(), pngPart.end()));
        Check(copy && copy->IsValid() && copy->GetWidth() == shown.width * 2 && copy->GetHeight() == shown.height * 2,
              "the copy is " + std::to_string(shown.width * 2) + " x " + std::to_string(shown.height * 2) + " (" +
                  (copy ? std::to_string(copy->GetWidth()) + " x " + std::to_string(copy->GetHeight()) : std::string("none")) + ")");
        if (copy && copy->IsValid()) {
            const auto pixmap = copy->GetPixmap(copy->GetWidth(), copy->GetHeight());
            const uint32_t middle = pixmap ? pixmap->GetPixel(copy->GetWidth() / 2, copy->GetHeight() / 2) : 0;
            const int r = (middle >> 16) & 0xFF, g = (middle >> 8) & 0xFF, b = middle & 0xFF;
            Check(r < 10 && g > 180 && g < 200 && b < 10, "...and green as the SVG (" + std::to_string(r) + ", " +
                                                             std::to_string(g) + ", " + std::to_string(b) + ")");
        }
        package.Close();
        auto loaded = std::make_shared<UltraCanvasSpreadsheet>("svg-loaded", 0, 0, 1000, 700);
        const SpreadsheetSheet* sheet = loaded->LoadFromFile(svgXlsx) ? loaded->GetSheet(0) : nullptr;
        Check(sheet && sheet->GetPictures().size() == 1, "read back: one picture");
        if (sheet && sheet->GetPictures().size() == 1) {
            const SpreadsheetPicture& p = sheet->GetPictures()[0];
            Check(p.mimeType == "image/svg+xml" && p.HasData() && *p.data == svg,
                  "...the SVG, not its copy (" + p.mimeType + ")");
            Check(SameAnchor(p.anchor, drawing.anchor), "...where it stood");
        }
        // Saved again, still one SVG and one copy.
        const std::string again = PathToUtf8(dir / "svg-again.xlsx");
        UCZipPackageReader second;
        Check(loaded->SaveToFile(again) && second.Open(again) && second.HasEntry("xl/media/image1.svg") &&
                  second.HasEntry("xl/media/image2.png") && !second.HasEntry("xl/media/image3.png"),
              "saved again: the SVG and one copy");
        second.Close();
        // A program that kept the copy and dropped the SVG's part: the PNG.
        std::string dropped = rels;
        const size_t svgRel = dropped.find("<Relationship Id=\"rId1\"");
        if (svgRel != std::string::npos) dropped.erase(svgRel, dropped.find("/>", svgRel) + 2 - svgRel);
        const std::string pngOnly = PathToUtf8(dir / "png-only.xlsx");
        Check(RewriteEntry(svgXlsx, pngOnly, "xl/drawings/_rels/drawing1.xml.rels", dropped),
              "an .xlsx whose SVG relationship is gone");
        auto fallback = std::make_shared<UltraCanvasSpreadsheet>("png-only", 0, 0, 1000, 700);
        const SpreadsheetSheet* kept = fallback->LoadFromFile(pngOnly) ? fallback->GetSheet(0) : nullptr;
        Check(kept && kept->GetPictures().size() == 1 && kept->GetPictures()[0].mimeType == "image/png" &&
                  kept->GetPictures()[0].HasData() &&
                  std::string(kept->GetPictures()[0].data->begin(), kept->GetPictures()[0].data->end()) == pngPart,
              "...reads its PNG copy");
    }

    fs::remove_all(dir, ec);
    std::printf("\n%s: %d failed check(s)\n", failures == 0 ? "PASSED" : "FAILED", failures);
    return failures;
}
