// Tests/OfficeClipboardTest.cpp
// Copy and paste between the office elements (UltraCanvasOfficeClipboard.h),
// on a clipboard backend that stands in for the platform's (no display):
//  - the converters: an HTML table and tab-separated text as cells, a
//    document's selection as a text box's paragraphs, slide shapes as text
//    and HTML, a chart's data as text;
//  - cells from the grid pasted into a document (a table) and onto a slide
//    (a table shape with the cells' text, the header row bold);
//  - the slide editor's Ctrl+V: its own shapes while the clipboard holds
//    their copy; else a document's selection as a text box, plain text as a
//    text box, tab-separated text as a table, a picture as a picture;
//  - pictures (OfficePicture): which files are pictures, a picture kept in
//    its type or stored as PNG, a drawing, a 3D model, a PDF's page and a
//    camera's raw file made a picture, a file that is no picture refused; a
//    clipboard image and copied picture files pasted into a document and
//    onto a slide, text beside an image pasted as the text;
//  - a chart copied from the grid: on the office clipboard while the system
//    clipboard holds its picture and data, pasted as a chart into a
//    document and onto a slide, gone once something else is copied.
//
// Usage: OfficeClipboardTest
// Exit code is the number of failed checks.

#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasOfficeClipboard.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSlideEdit.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetChart.h"
#include "UltraCanvasRichDocumentChart.h"   // IsRichChartEngineKind: is there a chart engine

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

struct FakeState {
    std::string text;
    std::string html;
    std::vector<uint8_t> image;
    std::string imageFormat;
    std::vector<std::string> files;
};

// A platform clipboard with text, HTML, image and file flavours; setting one
// flavour replaces the others, as a new owner does.
class FakeBackend : public UltraCanvasClipboardBackend {
public:
    explicit FakeBackend(std::shared_ptr<FakeState> state) : state_(std::move(state)) {}
    bool Initialize() override { return true; }
    void Shutdown() override {}
    bool GetClipboardText(std::string& text) override {
        text = state_->text;
        return !state_->text.empty() || state_->image.empty();
    }
    bool SetClipboardText(const std::string& text) override {
        *state_ = FakeState();
        state_->text = text;
        return true;
    }
    bool SetClipboardHtml(const std::string& html, const std::string& plain) override {
        *state_ = FakeState();
        state_->html = html;
        state_->text = plain;
        return true;
    }
    bool GetClipboardHtml(std::string& html) override { html = state_->html; return !html.empty(); }
    bool GetClipboardImage(std::vector<uint8_t>& data, std::string& format) override {
        data = state_->image;
        format = state_->imageFormat;
        return !data.empty();
    }
    bool SetClipboardImage(const std::vector<uint8_t>& data, const std::string& format) override {
        *state_ = FakeState();
        state_->image = data;
        state_->imageFormat = format;
        return true;
    }
    bool GetClipboardFiles(std::vector<std::string>& files) override {
        files = state_->files;
        return !files.empty();
    }
    bool SetClipboardFiles(const std::vector<std::string>& files) override {
        *state_ = FakeState();
        state_->files = files;
        // A file manager's copy says the paths as text too.
        for (const std::string& file : files) state_->text += file + "\n";
        return true;
    }
    bool HasClipboardChanged() override { return false; }
    void ResetChangeState() override {}
    std::vector<std::string> GetAvailableFormats() override { return {"text/plain", "text/html", "image/png"}; }
    bool IsFormatAvailable(const std::string&) override { return true; }

private:
    std::shared_ptr<FakeState> state_;
};

std::string WriteFile(const std::filesystem::path& folder, const std::string& name, const std::vector<uint8_t>& bytes) {
    const std::filesystem::path path = folder / PathFromUtf8(name);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return PathToUtf8(path);
}

size_t PictureRuns(const UCRichDocument& document) {
    size_t count = 0;
    for (const RichDocBlock& block : document.blocks) {
        if (block.type == RichBlockType::Image) ++count;
        for (const RichTextRun& run : block.runs)
            if (run.IsInlineImage()) ++count;
    }
    return count;
}

std::string AllText(const UCRichDocument& document) {
    std::string text;
    for (const RichDocBlock& block : document.blocks)
        for (const RichTextRun& run : block.runs)
            if (!run.IsInlineImage()) text += run.text;
    return text;
}

const PptxShape* LastShape(const UCSlideDeckEditor& editor) {
    const PptxSlide* slide = editor.CurrentSlide();
    return slide && !slide->shapes.empty() ? &slide->shapes.back() : nullptr;
}

std::string CellText(const PptxShape& table, size_t row, size_t col) {
    if (row >= table.rows.size() || col >= table.rows[row].size()) return "<none>";
    std::string text;
    for (size_t i = 0; i < table.rows[row][col].size(); ++i) {
        if (i) text += '\n';
        text += table.rows[row][col][i].Text();
    }
    return text;
}

bool CellBold(const PptxShape& table, size_t row, size_t col) {
    if (row >= table.rows.size() || col >= table.rows[row].size()) return false;
    for (const PptxParagraph& p : table.rows[row][col])
        for (const PptxRun& r : p.runs)
            if (!r.text.empty() && !r.bold) return false;
    return true;
}

const RichDocBlock* FirstTable(const UCRichDocument& document) {
    for (const RichDocBlock& block : document.blocks)
        if (block.type == RichBlockType::Table) return &block;
    return nullptr;
}

std::string RichCellText(const RichDocBlock& table, size_t row, size_t col) {
    if (row >= table.tableRows.size() || col >= table.tableRows[row].cells.size()) return "<none>";
    std::string text;
    for (const RichTextRun& run : table.tableRows[row].cells[col].runs) text += run.text;
    return text;
}

} // namespace

int main() {
    std::printf("=== Copy and paste between cells, documents and slides ===\n");
    InitializeClipboard();   // no display: the platform's backend may not start
    auto state = std::make_shared<FakeState>();
    Check(GetClipboard() && GetClipboard()->InitializeWithBackend(std::make_unique<FakeBackend>(state)),
          "a stand-in clipboard backend");

    // ----- the converters -----
    std::printf("\n-- converters --\n");
    {
        ClipboardCellRows rows;
        Check(ClipboardTableFromHtml("<table><tr><th>A</th><th colspan=\"2\">B</th></tr>"
                                     "<tbody><tr><td>1</td><td>2</td><td>3</td></tr></tbody></table>", rows) &&
                  rows.size() == 2 && rows[0].size() == 3 && rows[0][1] == "B" && rows[0][2].empty() && rows[1][2] == "3",
              "an HTML table as cells, a spanned cell's cover left empty");
        Check(!ClipboardTableFromHtml("<p>no table</p>", rows), "no table: no cells");
        Check(ClipboardHtmlIsTable("<html><body><table><tr><td>x</td></tr></table></body></html>"),
              "a fragment that is only a table is cells");
        Check(!ClipboardHtmlIsTable("<h1>Report</h1><table><tr><td>x</td><td>y</td></tr></table>"),
              "a heading beside the table: a document's selection");
        Check(ClipboardTableFromTabbedText("Item\tPrice\n\"Tab\there\"\t2.5\r\n", rows) && rows.size() == 2 &&
                  rows[1][0] == "Tab\there" && rows[1][1] == "2.5",
              "tab-separated text as cells, a quoted value keeping its tab");
        Check(!ClipboardTableFromTabbedText("just words\nand more", rows), "text without a tab is not cells");

        PptxTableCells cells;
        Check(PptxTableCellsFromHtml("<table><tr><td style=\"font-weight:bold;\">Name</td><td>Sum</td></tr>"
                                     "<tr><td>Tea</td><td style=\"text-align:right;\">2.5</td></tr></table>", cells) &&
                  cells.size() == 2 && cells[0].size() == 2,
              "an HTML table as a slide table's cells");
        if (cells.size() == 2 && cells[0].size() == 2) {
            const PptxParagraph& name = cells[0][0].front();
            Check(name.Text() == "Name" && !name.runs.empty() && name.runs.front().bold, "a bold cell stays bold");
            Check(cells[1][1].front().align == PptxAlign::Right, "a right-aligned cell stays right-aligned");
        }

        PptxRun look;
        look.sizePt = 18;
        look.font = "Body Font";
        const std::vector<PptxParagraph> paragraphs = PptxParagraphsFromClipboardHtml(
            "<h1>Plan</h1><p>Some <b>bold</b> and <i>slanted</i> words.</p><ul><li>first</li><li>second</li></ul>", look);
        Check(paragraphs.size() == 4, "a document's selection: a paragraph each for heading, paragraph and items (" +
                                          std::to_string(paragraphs.size()) + ")");
        if (paragraphs.size() == 4) {
            Check(paragraphs[0].Text() == "Plan" && paragraphs[0].runs.front().bold, "the heading, bold");
            bool bold = false, italic = false;
            for (const PptxRun& run : paragraphs[1].runs) {
                bold = bold || (run.text == "bold" && run.bold);
                italic = italic || (run.text == "slanted" && run.italic);
            }
            Check(bold && italic, "bold and italic runs kept");
            Check(paragraphs[2].bullet && paragraphs[2].Text() == "first" && paragraphs[3].bullet, "list items bulleted");
            Check(paragraphs[1].runs.front().font == "Body Font" && paragraphs[1].runs.front().sizePt == 18,
                  "the look the HTML does not give comes from the slide's");
        }
        const std::vector<PptxParagraph> lines = PptxParagraphsFromClipboardText("one\r\ntwo\n", look);
        Check(lines.size() == 2 && lines[1].Text() == "two" && lines[1].runs.front().sizePt == 18,
              "plain text: a paragraph per line");

        PptxShape title;
        title.kind = PptxShapeKind::Title;
        title.paragraphs = PptxParagraphsFromClipboardText("Quarterly report", look);
        PptxShape table;
        table.kind = PptxShapeKind::Table;
        table.rows = PptxTableCellsFromRows({{"a", "b"}, {"1", "2"}});
        Check(PptxShapesAsClipboardText({title, table}) == "Quarterly report\n\na\tb\n1\t2",
              "shapes as text: a shape's lines, a table's rows tab-separated");
        const std::string html = PptxShapesAsClipboardHtml({title, table});
        Check(html.find("Quarterly report") != std::string::npos && html.find("<table") != std::string::npos,
              "shapes as HTML: the text, and the table as a table");

        RichChart chart;
        chart.kind = RichChart::Kind::Column;
        chart.title = "Sales";
        chart.categories = {"Jan", "Feb"};
        RichChartSeries series;
        series.name = "North";
        series.values = {1.5, 2};
        chart.series.push_back(series);
        Check(RichChartAsClipboardText(chart) == "Sales\n\tNorth\nJan\t1.5\nFeb\t2",
              "a chart's data as text [" + RichChartAsClipboardText(chart) + "]");
    }

    // ----- cells into a document and onto a slide -----
    std::printf("\n-- cells into a document and onto a slide --\n");
    auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 900, 600);
    grid->SetCellValue(0, 0, std::string("Item"));
    grid->SetCellValue(0, 1, std::string("Price"));
    grid->SetCellValue(1, 0, std::string("Tea"));
    grid->SetCellValue(1, 1, 2.5);
    grid->SetCellValue(2, 0, std::string("Cake"));
    grid->SetCellValue(2, 1, 4.0);
    grid->Select(CellRange(0, 0, 2, 1));
    grid->Copy();
    Check(state->html.find("<table>") == 0, "the grid's copy is an HTML table");

    auto edit = std::make_shared<UltraCanvasRichTextEdit>("doc", 0, 0, 700, 500);
    edit->SetDocument(std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Before\n")));
    edit->Paste();
    const RichDocBlock* table = FirstTable(*edit->GetDocument());
    Check(table && table->tableRows.size() == 3 && RichCellText(*table, 0, 0) == "Item" &&
              RichCellText(*table, 2, 1) == "4",
          "cells into a document: a table holding them");

    auto deck = std::make_shared<PptxPresentation>();
    deck->slideWidth = 12192000;
    deck->slideHeight = 6858000;
    deck->minorFont = "Body Font";
    auto slides = CreateSlideEdit("deck", 0, 0, 1400, 800);
    slides->SetDeck(deck);
    UCSlideDeckEditor& editor = slides->Editor();
    editor.NewSlide(-1);
    const size_t before = editor.CurrentSlide()->shapes.size();
    slides->Paste();
    const PptxShape* pasted = LastShape(editor);
    Check(editor.CurrentSlide()->shapes.size() == before + 1 && pasted && pasted->kind == PptxShapeKind::Table,
          "cells onto a slide: a table shape");
    if (pasted && pasted->kind == PptxShapeKind::Table) {
        Check(pasted->rows.size() == 3 && pasted->rows[0].size() == 2 && CellText(*pasted, 0, 1) == "Price" &&
                  CellText(*pasted, 1, 1) == "2.5",
              "the cells' text in the table's cells");
        Check(CellBold(*pasted, 0, 0) && !CellBold(*pasted, 1, 0), "the header row bold, as the banded look has it");
        Check(pasted->width > 0 && pasted->height > 0 && pasted->x >= 0 && pasted->x + pasted->width <= deck->slideWidth,
              "placed on the slide");
    }
    editor.Undo();
    Check(editor.CurrentSlide()->shapes.size() == before, "the paste is one undo step");

    // ----- the slide editor's own shapes, and other text -----
    std::printf("\n-- the slide editor's own copy, text and pictures --\n");
    const int box = editor.InsertTextBox(SlideBox{914400, 914400, 3 * 914400, 914400}, "Hello slide");
    editor.Select({box});
    slides->Copy();
    Check(state->text == "Hello slide", "Copy puts the shapes' text on the clipboard [" + state->text + "]");
    size_t count = editor.CurrentSlide()->shapes.size();
    slides->Paste();
    Check(editor.CurrentSlide()->shapes.size() == count + 1 && LastShape(editor)->kind == PptxShapeKind::Text &&
              LastShape(editor)->x == 914400 + 152400,
          "Ctrl+V takes its own shapes while the clipboard holds their copy");

    SetClipboardText("First line\nSecond line");
    count = editor.CurrentSlide()->shapes.size();
    slides->Paste();
    pasted = LastShape(editor);
    Check(editor.CurrentSlide()->shapes.size() == count + 1 && pasted->kind == PptxShapeKind::Text &&
              pasted->paragraphs.size() == 2 && pasted->paragraphs[1].Text() == "Second line" &&
              pasted->paragraphs[0].runs.front().font == "Body Font",
          "another program's text: a text box, a paragraph a line, in the deck's body font");

    SetClipboardText("a\tb\nc\td\n");
    slides->Paste();
    pasted = LastShape(editor);
    Check(pasted->kind == PptxShapeKind::Table && CellText(*pasted, 1, 1) == "d", "tab-separated text: a table");

    {
        // A document's selection, formatted.
        auto source = std::make_shared<UltraCanvasRichTextEdit>("source", 0, 0, 700, 500);
        source->SetDocument(std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Some **bold** words\n")));
        source->SelectAll();
        source->Copy();
        Check(!state->html.empty(), "a document's copy carries HTML");
        slides->Paste();
        pasted = LastShape(editor);
        bool bold = false;
        if (pasted && !pasted->paragraphs.empty())
            for (const PptxRun& run : pasted->paragraphs.front().runs) bold = bold || (run.text == "bold" && run.bold);
        Check(pasted && pasted->kind == PptxShapeKind::Text && UCSlideDeckEditor::ShapeText(*pasted) == "Some bold words" && bold,
              "a document's selection: a text box with its bold [" + (pasted ? UCSlideDeckEditor::ShapeText(*pasted) : "") + "]");
    }

    {
        ClipboardDib::RgbaImage image;
        image.width = 40;
        image.height = 20;
        image.pixels.assign(40 * 20 * 4, 200);
        std::vector<uint8_t> png;
        if (ClipboardDib::EncodePng(image, png)) {
            GetClipboard()->SetImage(png, "image/png");
            count = editor.CurrentSlide()->shapes.size();
            slides->Paste();
            pasted = LastShape(editor);
            Check(editor.CurrentSlide()->shapes.size() == count + 1 && pasted->kind == PptxShapeKind::Picture &&
                      deck->pictures.count(pasted->pictureTarget) == 1 &&
                      std::abs(static_cast<double>(pasted->width) / pasted->height - 2.0) < 0.01,
                  "a picture on the clipboard: a picture, its proportions kept");
        } else {
            std::printf("skip: this cairo writes no PNG\n");
        }
    }

    // ----- pictures -----
    std::printf("\n-- pictures: files, the clipboard's image, copied files --\n");
    {
        ClipboardDib::RgbaImage image;
        image.width = 40;
        image.height = 20;
        image.pixels.assign(40 * 20 * 4, 200);
        std::vector<uint8_t> png;
        const bool havePng = ClipboardDib::EncodePng(image, png);
        // A 3x2 picture in a type no office file keeps (PPM).
        std::vector<uint8_t> ppm;
        {
            const std::string head = "P6\n3 2\n255\n";
            ppm.assign(head.begin(), head.end());
            for (int i = 0; i < 3 * 2; ++i) {
                ppm.push_back(static_cast<uint8_t>(40 * i));
                ppm.push_back(120);
                ppm.push_back(200);
            }
        }
        const std::string words = "Not a picture, just words.";
        const std::vector<uint8_t> wordBytes(words.begin(), words.end());

        Check(IsOfficePictureFile("/home/me/Holiday Photo.JPG") && IsOfficePictureFile("drawing.svg") &&
                  IsOfficePictureFile("scan.webp") && IsOfficePictureFile("C:\\Pictures\\logo.emf"),
              "picture files by their names");
        Check(IsOfficePictureFile("bracket.stl") && IsOfficePictureFile("IMG_1.NEF") && IsOfficePictureFile("poster.ucd"),
              "a 3D model, a camera's raw file and a layered image are pictures too");
        Check(!IsOfficePictureFile("manual.pdf"), "a PDF is a document to open");
        Check(!IsOfficePictureFile("report.docx") && !IsOfficePictureFile("notes.md") &&
                  !IsOfficePictureFile("/folder.png/readme") && !IsOfficePictureFile(""),
              "documents and files without an extension are no pictures");

        OfficePicture picture;
        Check(!MakeOfficePicture(wordBytes, "words.png", OfficePictureUse::Document, picture) && picture.bytes.empty(),
              "bytes that are no picture are refused, whatever the name says");
        Check(!MakeOfficePicture({}, "image/png", OfficePictureUse::Document, picture), "no bytes, no picture");

        if (!havePng) {
            std::printf("skip: this cairo writes no PNG\n");
        } else {
            Check(MakeOfficePicture(png, "holiday photo.png", OfficePictureUse::Slide, picture) && picture.bytes == png &&
                      picture.mimeType == "image/png" && picture.widthPx == 40 && picture.heightPx == 20 &&
                      picture.title == "holiday photo" && picture.name == "holiday photo.png",
                  "a PNG file is kept as it is, named and titled after the file [" + picture.name + "]");
            Check(MakeOfficePicture(png, "png", OfficePictureUse::Document, picture) && picture.title.empty() &&
                      picture.name == "picture.png",
                  "a clipboard image has no title [" + picture.name + "]");
            // The bytes decide, not the name.
            Check(MakeOfficePicture(png, "wrongly named.jpg", OfficePictureUse::Document, picture) &&
                      picture.mimeType == "image/png" && picture.name == "wrongly named.png",
                  "a PNG named .jpg is stored as the PNG it is");
        }

        const std::shared_ptr<UCImage> decoded = UCImage::LoadFromMemory(ppm);
        const bool readsPpm = decoded && decoded->IsValid();
        if (!readsPpm) {
            std::printf("skip: this image pipeline reads no PPM\n");
        } else {
            Check(MakeOfficePicture(ppm, "chart export.ppm", OfficePictureUse::Slide, picture) &&
                      picture.mimeType == "image/png" && picture.widthPx == 3 && picture.heightPx == 2 &&
                      picture.bytes.size() > 8 && picture.bytes[1] == 'P' && picture.name == "chart export.png" &&
                      picture.title == "chart export",
                  "a type an office file does not keep is stored as PNG [" + picture.name + "]");
            int width = 0, height = 0;
            Check(UCRichDocument::SniffImagePixelSize(picture.bytes, width, height) && width == 3 && height == 2,
                  "...a PNG of the picture's size");
        }

        // Files on disk.
        std::error_code ec;
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "office-clipboard-test";
        std::filesystem::remove_all(folder, ec);
        std::filesystem::create_directories(folder, ec);
        const std::string wordsFile = WriteFile(folder, "words.txt", wordBytes);
        const std::string fakeFile = WriteFile(folder, "fake.png", wordBytes);
        Check(!LoadOfficePicture(wordsFile, OfficePictureUse::Document, picture) &&
                  !LoadOfficePicture(fakeFile, OfficePictureUse::Document, picture) &&
                  !LoadOfficePicture(PathToUtf8(folder), OfficePictureUse::Document, picture) &&
                  !LoadOfficePicture(PathToUtf8(folder / "missing.png"), OfficePictureUse::Document, picture),
              "LoadOfficePicture refuses text, a text named .png, a folder and a missing file");

        // What no office file keeps: drawn, or decoded, as PNG or JPEG.
        {
            const std::string facets =
                "solid t\n"
                "facet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 40 0 0\nvertex 0 30 0\nendloop\nendfacet\n"
                "facet normal 0 -1 1\nouter loop\nvertex 0 0 0\nvertex 40 0 0\nvertex 20 15 30\nendloop\nendfacet\n"
                "endsolid t\n";
            const std::string model = WriteFile(folder, "bracket.stl", std::vector<uint8_t>(facets.begin(), facets.end()));
            for (const OfficePictureUse use : {OfficePictureUse::Document, OfficePictureUse::Slide}) {
                const bool read = LoadOfficePicture(model, use, picture);
                Check(read && picture.mimeType == "image/png" && picture.name == "bracket.png" && picture.title == "bracket" &&
                          picture.widthPx == kOfficePictureDrawnSide && picture.heightPx > 0,
                      "a 3D model is a picture of it [" + picture.name + ", " + std::to_string(picture.widthPx) + " x " +
                          std::to_string(picture.heightPx) + "]");
                const auto shown = read ? UCImage::LoadFromMemory(picture.bytes) : nullptr;
                Check(shown && shown->HasTransparency(), "...with nothing painted behind it");
            }
            // Many a camera's raw file starts like a TIFF: stored as one, no
            // office program shows it. A TIFF is kept.
            FileBytesResult tiff = UltraCanvasFileLoader::LoadFile(std::string(UC_MEDIA_DIR) + "/images/dice.tiff");
            const std::shared_ptr<UCImage> readsTiff = tiff.success ? UCImage::LoadFromMemory(tiff.bytes) : nullptr;
            if (!readsTiff || !readsTiff->IsValid()) {
                std::printf("skip: this image pipeline reads no TIFF\n");
            } else {
                Check(LoadOfficePicture(WriteFile(folder, "scan.tiff", tiff.bytes), OfficePictureUse::Slide, picture) &&
                          picture.mimeType == "image/tiff" && picture.bytes == tiff.bytes,
                      "a TIFF is kept as it is");
                Check(LoadOfficePicture(WriteFile(folder, "IMG_1.NEF", tiff.bytes), OfficePictureUse::Slide, picture) &&
                          (picture.mimeType == "image/png" || picture.mimeType == "image/jpeg") && picture.title == "IMG_1" &&
                          picture.widthPx == readsTiff->GetWidth(),
                      "a camera's raw file is not [" + picture.name + "]");
            }
            // Without a running application the background is here and now.
            bool called = false;
            LoadOfficePictureInBackground(model, OfficePictureUse::Slide, [&called](bool read, OfficePicture& made) {
                called = read && made.title == "bracket";
            });
            Check(called, "LoadOfficePictureInBackground hands the picture over");
            LoadOfficePictureInBackground(wordsFile, OfficePictureUse::Slide, [&called](bool read, OfficePicture& made) {
                called = read || !made.bytes.empty();
            });
            Check(!called, "...and says when there is none");
        }

        if (havePng) {
            // A name outside ASCII, as a person's pictures have.
            const std::string photo = WriteFile(folder, "Fr\xC3\xBChst\xC3\xBC" "ck \xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E.png", png);
            const std::string second = WriteFile(folder, "second.png", png);
            Check(LoadOfficePicture(photo, OfficePictureUse::Document, picture) && picture.bytes == png &&
                      picture.title == "Fr\xC3\xBChst\xC3\xBC" "ck \xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E",
                  "LoadOfficePicture reads a picture whose name is not ASCII [" + picture.title + "]");

            // --- into a document ---
            auto page = std::make_shared<UltraCanvasRichTextEdit>("page", 0, 0, 700, 500);
            page->SetDocument(std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Text\n")));
            GetClipboard()->SetImage(png, "image/png");
            page->Paste();
            Check(PictureRuns(*page->GetDocument()) == 1 && page->GetDocument()->media.size() == 1 &&
                      page->GetDocument()->media[0].data == png,
                  "a clipboard image pasted into a document: a picture");
            Check(page->CanUndo() && page->Undo() && PictureRuns(*page->GetDocument()) == 0, "...one undo step");

            // Text and a picture of it (a spreadsheet's, a browser's copy): the text.
            GetClipboard()->SetImage(png, "image/png");
            state->text = "copied words";
            page->Paste();
            Check(PictureRuns(*page->GetDocument()) == 0 &&
                      AllText(*page->GetDocument()).find("copied words") != std::string::npos,
                  "text with a picture beside it pastes as the text");

            // Picture files copied in a file manager, among other files.
            GetClipboard()->SetFiles({photo, wordsFile, second});
            Check(state->text.find("second.png") != std::string::npos, "(copied files say their paths as text)");
            const size_t before = PictureRuns(*page->GetDocument());
            page->Paste();
            Check(PictureRuns(*page->GetDocument()) == before + 2 &&
                      AllText(*page->GetDocument()).find("second.png") == std::string::npos,
                  "copied picture files pasted into a document: the pictures, not their paths");

            // Copied files that hold no picture: their paths, as before.
            GetClipboard()->SetFiles({wordsFile});
            page->Paste();
            Check(PictureRuns(*page->GetDocument()) == before + 2 &&
                      AllText(*page->GetDocument()).find("words.txt") != std::string::npos,
                  "copied files without a picture paste as their paths");

            // --- onto a slide ---
            GetClipboard()->SetFiles({photo, wordsFile, second});
            count = editor.CurrentSlide()->shapes.size();
            slides->Paste();
            const auto& shapes = editor.CurrentSlide()->shapes;
            Check(shapes.size() == count + 2 && shapes[count].kind == PptxShapeKind::Picture &&
                      shapes[count + 1].kind == PptxShapeKind::Picture,
                  "copied picture files pasted onto a slide: a picture each");
            if (shapes.size() == count + 2) {
                Check(shapes[count + 1].x != shapes[count].x && shapes[count + 1].y != shapes[count].y,
                      "...a step apart, so that neither hides the other");
                Check(editor.GetSelection().size() == 2, "...both selected");
            }

            // Text beside the image: a text box.
            GetClipboard()->SetImage(png, "image/png");
            state->text = "words win";
            slides->Paste();
            pasted = LastShape(editor);
            Check(pasted && pasted->kind == PptxShapeKind::Text && UCSlideDeckEditor::ShapeText(*pasted) == "words win",
                  "text with a picture beside it pastes onto a slide as the text");

            // InsertPictureAt: centred where it is asked, kept on the slide.
            const int at = editor.InsertPictureAt(png, "png", 40, 20, editor.SlideWidth() / 4, editor.SlideHeight() / 4, "a dot");
            const PptxShape* placed = at >= 0 ? &editor.CurrentSlide()->shapes[static_cast<size_t>(at)] : nullptr;
            Check(placed && std::abs((placed->x + placed->width / 2) - editor.SlideWidth() / 4) <= 1 &&
                      std::abs((placed->y + placed->height / 2) - editor.SlideHeight() / 4) <= 1,
                  "InsertPictureAt centres the picture on the point");
            const int corner = editor.InsertPictureAt(png, "png", 40, 20, 0, editor.SlideHeight(), "");
            const PptxShape* kept = corner >= 0 ? &editor.CurrentSlide()->shapes[static_cast<size_t>(corner)] : nullptr;
            Check(kept && kept->x == 0 && kept->y + kept->height == editor.SlideHeight(),
                  "...and keeps it on the slide at a corner");
        }
        std::filesystem::remove_all(folder, ec);
    }

    // ----- a chart -----
    std::printf("\n-- a chart from the grid --\n");
    const int chart = grid->InsertChartFromSelection(RichChart::Kind::Column);
    Check(chart >= 0, "a chart over the cells");
    grid->SelectChart(chart);
    grid->Copy();
    RichChart held;
    int width = 0, height = 0;
    Check(GetClipboardChart(held, width, height) && held.kind == RichChart::Kind::Column && width > 0 && height > 0,
          "Copy with a chart selected keeps the chart on the office clipboard");
    Check(state->text.find("Tea\t2.5") != std::string::npos, "...its data as text for other programs");
    // The picture is the chart engine's; a core built without it has none to offer.
    Check(!IsRichChartEngineKind(RichChart::Kind::Column) || state->html.find("data:image/png;base64,") != std::string::npos, "...and a picture of it as HTML");

    count = editor.CurrentSlide()->shapes.size();
    slides->Paste();
    pasted = LastShape(editor);
    Check(editor.CurrentSlide()->shapes.size() == count + 1 && pasted->kind == PptxShapeKind::Chart &&
              pasted->chart.series.size() == held.series.size() && pasted->width > 0,
          "a chart onto a slide: a chart shape with its data");

    const size_t frames = edit->GetDocument()->frames.size();
    edit->Paste();
    const auto& document = *edit->GetDocument();
    bool chartFrame = false;
    for (size_t i = frames; i < document.frames.size(); ++i) chartFrame = chartFrame || document.frames[i].chart.IsChart();
    bool chartRun = false;
    for (const RichDocBlock& block : document.blocks)
        for (const RichTextRun& run : block.runs)
            if (run.IsTextFrame() && run.frameIndex < static_cast<int>(document.frames.size()) &&
                document.frames[static_cast<size_t>(run.frameIndex)].chart.IsChart())
                chartRun = run.imageWidthPt > 0;
    Check(chartFrame && chartRun, "a chart into a document: a chart frame where the caret is");

    grid->SelectChart(-1);
    grid->Select(CellRange(0, 0, 0, 0));
    grid->Copy();
    Check(!GetClipboardChart(held, width, height), "copying cells since: the chart is no longer what pastes");

    {
        // The document editor on its own: a chart frame where the caret is.
        UCRichDocumentEditor docEditor(std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Text\n")));
        RichChart tiny;
        Check(docEditor.InsertChart(tiny, 200, 100) < 0, "an empty chart is not inserted");
        Check(docEditor.InsertChart(held, 300, 200) >= 0 && docEditor.CanUndo(), "InsertChart is an undo step");
    }

    std::printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
