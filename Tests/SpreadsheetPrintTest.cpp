// Tests/SpreadsheetPrintTest.cpp
// A sheet cut into pages for print and PDF (UltraCanvasSpreadsheetPrint.h):
// how many pages, which cells each shows, for the default paper, landscape,
// a print area, a manual break, fit to one page wide and title rows; that a
// text runs over the empty cells beside it, on to the next page but not out of
// a repeated title column; and that the PDF holds those pages (pdfinfo counts
// them in a file the test writes).
//
// A 100 x 15 sheet of default cells (64 x 20 px) on Letter with the default
// margins has 511.2 x 684 pt of room: 10 columns and 45 rows at 100 %.
//
// Usage: SpreadsheetPrintTest [pdf-output-path]
// Exit code is the number of failed checks.

#include "IODeviceManager/UltraCanvasIODevicePrinterRasterTarget.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetPrint.h"
#include "UltraCanvasSpreadsheetSheet.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

std::string Pages(SpreadsheetPrintPages& pages) {
    std::string out;
    for (int i = 0; i < pages.GetPageCount(); ++i) out += (i ? " " : "") + pages.GetPageCells(i).ToString();
    return out;
}

// The dark pixels of a page of Letter, a pixel to the point, in row `row` of
// the default margins, from `fromX` to `toX` points.
int InkInRow(SpreadsheetPrintPages& pages, int page, int row, double fromX, double toX) {
    RasterPageTarget paper(612, 792, 72, 72);
    if (!paper.IsValid()) return -1;
    paper.BeginPage();
    pages.RenderPage(paper.GetRenderContext(), page);
    int ink = 0, y = 0;
    const double top = 0.75 * 72 + row * 15.0, bottom = top + 15.0;   // 20 px rows
    paper.ForEachRow([&](const uint8_t* rgba, int width) {
        for (int x = 0; x < width; ++x)
            if (y >= top && y < bottom && x >= fromX && x < toX && rgba[4 * x] < 128) ++ink;
        ++y;
        return true;
    });
    return ink;
}

void TextOverTheEdge() {
    std::printf("\n-- a text wider than its cell --\n");
    auto grid = std::make_shared<UltraCanvasSpreadsheet>("text", 0, 0, 900, 600);
    SpreadsheetSheet& sheet = *grid->GetActiveSheet();
    sheet.SetDefaultColumnWidth(64);
    const std::string text = "A long line of text over its neighbours";
    sheet.SetCellValue(0, 9, text);                 // J1, the last column of the first page
    sheet.SetCellValue(1, 0, text);                 // A2, the title column
    sheet.SetCellValue(2, 0, text);                 // A3, stopped by B3
    sheet.SetCellValue(2, 1, std::string("x"));
    sheet.SetCellValue(3, 14, std::string("end"));  // O4
    const double left = 0.7 * 72, column = 48.0;    // points; 64 px columns
    {
        SpreadsheetPrintPages pages(sheet);
        Check(pages.Paginate() == 2 && pages.GetPageCells(1).ToString() == "K1:O4", "two pages across [" + Pages(pages) + "]");
        const int beside = InkInRow(pages, 0, 1, left + column + 2, left + 3 * column);
        if (beside < 0) {
            std::printf("  skipped: no off-screen surface in this build\n");
            return;
        }
        Check(beside > 20, "A2 runs over B2 and C2 (" + std::to_string(beside) + " pixels)");
        Check(InkInRow(pages, 0, 2, left + 2 * column + 1, left + 6 * column) == 0, "A3 stops at B3");
        Check(InkInRow(pages, 1, 0, left, left + column) > 20, "J1 goes on over K1 on the next page");
    }
    {
        SpreadsheetPrintPages pages(sheet);
        pages.SetTitleColumns(0, 0);
        Check(pages.Paginate() == 2 && pages.GetPageCells(1).start.col > 1, "column A repeats [" + Pages(pages) + "]");
        Check(InkInRow(pages, 1, 1, left, left + column) > 20, "A2 is on the second page too");
        Check(InkInRow(pages, 1, 1, left + column + 1, left + 5 * column) == 0, "and does not run over K2, which is not beside it");
    }
}

} // namespace

int main(int argc, char** argv) {
    std::printf("=== Spreadsheet print and PDF pages ===\n");
    auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 900, 600);
    SpreadsheetSheet& sheet = *grid->GetActiveSheet();
    sheet.SetDefaultColumnWidth(64);   // the width the page counts below are for
    for (int r = 0; r < 100; ++r)
        for (int c = 0; c < 15; ++c) sheet.SetCellValue(r, c, static_cast<double>(r * 100 + c));
    sheet.GetCell(0, 0)->SetBold(true);

    {
        SpreadsheetPrintPages pages(sheet);
        Check(pages.Paginate() == 6, "Letter, portrait: 3 pages down, 2 across [" + Pages(pages) + "]");
        Check(pages.GetPageCells(0).ToString() == "A1:J45" && pages.GetPageCells(1).ToString() == "A46:J90"
                  && pages.GetPageCells(3).ToString() == "K1:O45",
              "down, then across");
        std::vector<uint8_t> pdf;
        std::string error;
        Check(pages.ExportPdf(pdf, error) && pdf.size() > 4 && std::string(pdf.begin(), pdf.begin() + 4) == "%PDF",
              "a PDF [" + error + "]");
        PrintSettings oneSettings = sheet.GetPrintSettings();
        oneSettings.printArea = CellRange(0, 0, 9, 4);
        SpreadsheetPrintPages one(sheet, oneSettings);
        std::vector<uint8_t> onePdf;
        Check(one.ExportPdf(onePdf, error) && pdf.size() > onePdf.size(),
              "six full pages are a larger file than one small page [" + std::to_string(pdf.size()) + " / " +
                  std::to_string(onePdf.size()) + " bytes]");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.orientation = PageOrientation::Landscape;
        SpreadsheetPrintPages pages(sheet, settings);
        Check(pages.Paginate() == 8, "landscape: 14 columns and 33 rows a page [" + Pages(pages) + "]");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.printArea = CellRange(0, 0, 19, 4);
        SpreadsheetPrintPages pages(sheet, settings);
        Check(pages.Paginate() == 1 && pages.GetPageCells(0).ToString() == "A1:E20", "a print area A1:E20: one page");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.rowBreaks = {10};
        SpreadsheetPrintPages pages(sheet, settings);
        Check(pages.Paginate() == 6 && pages.GetPageCells(0).ToString() == "A1:J10" && pages.GetPageCells(1).ToString() == "A11:J55",
              "a break before row 11 [" + Pages(pages) + "]");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.fitToWidth = 1;
        SpreadsheetPrintPages pages(sheet, settings);
        Check(pages.Paginate() == 2 && pages.GetPageCells(0).end.col == 14,
              "fit to one page wide: every column on each page [" + Pages(pages) + "]");
        Check(std::fabs(pages.GetScale() - 0.75 * 511.2 / 720.0) < 1e-6, "at 71 % [" + std::to_string(pages.GetScale()) + "]");
    }
    {
        SpreadsheetPrintPages pages(sheet);
        pages.SetTitleRows(0, 0);
        Check(pages.Paginate() == 6 && pages.GetPageCells(1).ToString() == "A46:J89" && pages.GetPageCells(2).ToString() == "A90:J100",
              "a title row takes its height from the pages after the first [" + Pages(pages) + "]");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.repeatRowsFirst = 0;
        settings.repeatRowsLast = 0;
        SpreadsheetPrintPages pages(sheet, settings);
        Check(pages.Paginate() == 6 && pages.GetPageCells(1).ToString() == "A46:J89",
              "the sheet's own print titles repeat too [" + Pages(pages) + "]");
    }
    {
        PrintSettings settings = sheet.GetPrintSettings();
        settings.printGridlines = true;
        settings.printRowColHeaders = true;
        settings.headerCenter = "&A";
        settings.footerRight = "Page &P of &N";
        settings.paperSize = PaperSize::A4;
        SpreadsheetPrintPages pages(sheet, settings);
        pages.SetTitleRows(0, 0);
        std::string error;
        const std::string path = argc > 1 ? argv[1] : "spreadsheet-print-test.pdf";
        Check(pages.ExportPdf(path, error), "A4 with gridlines, headings, header and footer to " + path + " [" + error + "]");
    }
    {
        auto empty = std::make_shared<UltraCanvasSpreadsheet>("empty", 0, 0, 900, 600);
        auto pages = CreateSpreadsheetPrintPages(*empty);
        Check(pages && pages->Paginate() == 1, "an empty sheet is one empty page");
    }
    TextOverTheEdge();

    std::printf("\n%s (%d failed)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
