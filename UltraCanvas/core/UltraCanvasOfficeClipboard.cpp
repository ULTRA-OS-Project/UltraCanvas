// core/UltraCanvasOfficeClipboard.cpp
// Copy and paste between the office elements (include/UltraCanvasOfficeClipboard.h).
//
// Version: 1.3.0 - OfficeSvgPngCopy: the PNG copy an Office file keeps beside an SVG picture
// Version: 1.2.0 - a drawing, a layered image, a 3D model and a camera's raw file as an office picture;
//                  LoadOfficePictureInBackground
// Version: 1.1.0 - pictures: a file or a clipboard image as an office picture (kept in its type, or
//                  stored as PNG), the clipboard's pictures for a paste
// Version: 1.0.0 - tables, text and shapes between the flavours; the office clipboard's chart
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#include "UltraCanvasOfficeClipboard.h"

#include "HTMLReader/HTMLDocument.h"
#include "HTMLReader/HTMLParser.h"
#include "UltraCanvasCSVImport.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasRichDocumentChart.h"
#include "UltraCanvasTextUtils.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>

namespace UltraCanvas {

namespace {

std::string WithoutCarriageReturns(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

std::string WithoutSpaces(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (unsigned char c : text) {
        if (!std::isspace(c)) out += static_cast<char>(c);
    }
    // A no-break space (U+00A0) is a space too.
    std::string result;
    for (size_t i = 0; i < out.size(); ++i) {
        if (static_cast<unsigned char>(out[i]) == 0xC2 && i + 1 < out.size() && static_cast<unsigned char>(out[i + 1]) == 0xA0) {
            ++i;
            continue;
        }
        result += out[i];
    }
    return result;
}

// A paragraph per line of `text`, each with one run in `look`.
std::vector<PptxParagraph> LinesAsParagraphs(const std::string& text, const PptxRun& look) {
    std::vector<PptxParagraph> out;
    size_t start = 0;
    const std::string clean = WithoutCarriageReturns(text);
    while (true) {
        const size_t end = clean.find('\n', start);
        PptxRun run = look;
        run.text = clean.substr(start, end == std::string::npos ? std::string::npos : end - start);
        PptxParagraph paragraph;
        paragraph.runs.push_back(std::move(run));
        out.push_back(std::move(paragraph));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return out;
}

// The rows of `table`, inside thead / tbody / tfoot or not (not into a table
// nested in a cell).
std::vector<HTML::Node*> RowsOf(HTML::Node* table) {
    std::vector<HTML::Node*> rows;
    std::function<void(HTML::Node*)> collect = [&](HTML::Node* node) {
        for (const auto& child : node->children) {
            if (child->IsElement("tr")) rows.push_back(child.get());
            else if (child->IsElement("thead") || child->IsElement("tbody") || child->IsElement("tfoot")) collect(child.get());
        }
    };
    collect(table);
    return rows;
}

int SpanOf(const HTML::Node& cell, const char* name) {
    int span = 1;
    const std::string value = cell.GetAttribute(name);
    if (!value.empty()) {
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), span);
        if (parsed.ec != std::errc()) span = 1;
    }
    return std::clamp(span, 1, 1000);
}

// A rich block's runs without what has no place on a slide: pictures, text
// frames, note references.
std::vector<RichTextRun> TextRuns(const std::vector<RichTextRun>& runs) {
    std::vector<RichTextRun> out;
    for (const RichTextRun& run : runs) {
        if (run.IsInlineImage() || run.IsTextFrame() || run.IsNoteReference()) continue;
        out.push_back(run);
    }
    return out;
}

// One cell's runs as a slide cell's paragraphs.
std::vector<PptxParagraph> CellParagraphs(const RichTableCell& cell) {
    UCRichDocument one;
    RichDocBlock block;
    block.align = cell.align;
    block.runs = TextRuns(cell.runs);
    one.blocks.push_back(std::move(block));
    return PptxParagraphsFromRichDocument(one, {});
}

// A slide cell's (or shape's) paragraphs as one rich block's runs, a line
// break between paragraphs.
std::vector<RichTextRun> ParagraphsAsRuns(const std::vector<PptxParagraph>& paragraphs) {
    std::vector<RichTextRun> out;
    const UCRichDocument document = PptxParagraphsToRichDocument(paragraphs);
    for (size_t b = 0; b < document.blocks.size(); ++b) {
        const auto& runs = document.blocks[b].runs;
        for (size_t r = 0; r < runs.size(); ++r) {
            RichTextRun run = runs[r];
            if (b > 0 && r == 0) run.lineBreakBefore = true;
            out.push_back(std::move(run));
        }
        if (b > 0 && runs.empty()) {
            RichTextRun gap;
            gap.lineBreakBefore = true;
            out.push_back(std::move(gap));
        }
    }
    return out;
}

std::string ParagraphsText(const std::vector<PptxParagraph>& paragraphs) {
    std::string text;
    for (size_t i = 0; i < paragraphs.size(); ++i) {
        if (i) text += '\n';
        text += paragraphs[i].Text();
    }
    return text;
}

bool HasText(const std::vector<PptxParagraph>& paragraphs) {
    for (const PptxParagraph& paragraph : paragraphs)
        for (const PptxRun& run : paragraph.runs)
            if (!run.text.empty()) return true;
    return false;
}

// What the office clipboard holds.
struct OfficeClipboard {
    bool hasChart = false;
    RichChart chart;
    int width = 0, height = 0;
    std::string text;            // what was put on the system clipboard as text
};

OfficeClipboard& Office() {
    static OfficeClipboard office;
    return office;
}

} // namespace

// ===== TABLES =====

bool ClipboardTableFromHtml(const std::string& html, ClipboardCellRows& out) {
    out.clear();
    HTML::Parser parser;
    HTML::Document document = parser.Parse(html);
    HTML::Node* table = document.root ? document.root->FindFirst("table") : nullptr;
    if (!table) return false;
    const std::vector<HTML::Node*> rows = RowsOf(table);
    if (rows.empty()) return false;
    ClipboardCellRows grid(rows.size());
    std::vector<std::vector<bool>> taken(rows.size());
    bool anyCell = false;
    for (size_t r = 0; r < rows.size(); ++r) {
        size_t col = 0;
        for (const auto& child : rows[r]->children) {
            if (!child->IsElement("td") && !child->IsElement("th")) continue;
            while (col < taken[r].size() && taken[r][col]) ++col;
            const int colSpan = SpanOf(*child, "colspan");
            const int rowSpan = SpanOf(*child, "rowspan");
            for (int dr = 0; dr < rowSpan && r + static_cast<size_t>(dr) < rows.size(); ++dr) {
                auto& line = taken[r + static_cast<size_t>(dr)];
                auto& values = grid[r + static_cast<size_t>(dr)];
                const size_t end = col + static_cast<size_t>(colSpan);
                if (line.size() < end) line.resize(end, false);
                if (values.size() < end) values.resize(end);
                for (size_t c = col; c < end; ++c) line[c] = true;
            }
            grid[r][col] = HTML::ExtractPlainText(*child);
            col += static_cast<size_t>(colSpan);
            anyCell = true;
        }
    }
    if (!anyCell) return false;
    out = std::move(grid);
    return true;
}

bool ClipboardHtmlIsTable(const std::string& html) {
    HTML::Parser parser;
    HTML::Document document = parser.Parse(html);
    HTML::Node* table = document.root ? document.root->FindFirst("table") : nullptr;
    if (!table) return false;
    // Everything said outside the table (a heading, a paragraph) makes it
    // a document's selection, which a table alone would lose.
    return WithoutSpaces(HTML::ExtractPlainText(*document.root)) == WithoutSpaces(HTML::ExtractPlainText(*table));
}

bool ClipboardTableFromTabbedText(const std::string& given, ClipboardCellRows& out) {
    out.clear();
    std::string text = WithoutCarriageReturns(given);
    while (!text.empty() && text.back() == '\n') text.pop_back();   // the line end after the last row
    if (text.find('\t') == std::string::npos) return false;
    CSVImportOptions options;
    options.SetSingleSeparator('\t');
    for (const CSVRow& row : CSVParse(text, options)) {
        std::vector<std::string> values;
        for (const CSVField& field : row) values.push_back(field.text);
        out.push_back(std::move(values));
    }
    return !out.empty();
}

PptxTableCells PptxTableCellsFromRows(const ClipboardCellRows& rows) {
    size_t columns = 0;
    for (const auto& row : rows) columns = std::max(columns, row.size());
    PptxTableCells cells;
    for (const auto& row : rows) {
        std::vector<std::vector<PptxParagraph>> line;
        for (size_t c = 0; c < columns; ++c) line.push_back(LinesAsParagraphs(c < row.size() ? row[c] : std::string(), PptxRun()));
        cells.push_back(std::move(line));
    }
    return cells;
}

bool PptxTableCellsFromHtml(const std::string& html, PptxTableCells& cells) {
    cells.clear();
    if (!ClipboardHtmlIsTable(html)) return false;
    ClipboardCellRows rows;
    if (!ClipboardTableFromHtml(html, rows)) return false;
    cells = PptxTableCellsFromRows(rows);
    // Each cell's look, where the importer read the same table: no spans, a
    // cell for every one of the grid's (a one-column table it reads as
    // paragraphs, which keeps the plain cells).
    const UCRichDocument document = UCRichDocument::FromHTML(html);
    const RichDocBlock* table = nullptr;
    for (const RichDocBlock& block : document.blocks) {
        if (block.type == RichBlockType::Table) { table = &block; break; }
    }
    if (!table || table->tableRows.size() != rows.size()) return true;
    for (size_t r = 0; r < rows.size(); ++r) {
        const auto& richCells = table->tableRows[r].cells;
        if (richCells.size() != rows[r].size()) return true;
        for (const RichTableCell& cell : richCells)
            if (cell.columnSpan != 1 || cell.rowSpan != 1) return true;
    }
    for (size_t r = 0; r < rows.size(); ++r) {
        const auto& richCells = table->tableRows[r].cells;
        for (size_t c = 0; c < richCells.size() && c < cells[r].size(); ++c) {
            std::vector<PptxParagraph> paragraphs = CellParagraphs(richCells[c]);
            if (ParagraphsText(paragraphs) == ParagraphsText(cells[r][c])) cells[r][c] = std::move(paragraphs);
        }
    }
    return true;
}

// ===== TEXT =====

std::vector<PptxParagraph> PptxParagraphsFromClipboardHtml(const std::string& html, const PptxRun& look) {
    const UCRichDocument document = UCRichDocument::FromHTML(html);
    UCRichDocument flat;
    for (const RichDocBlock& block : document.blocks) {
        switch (block.type) {
            case RichBlockType::Table:
                // A row a line, a tab between its cells.
                for (const RichTableRow& row : block.tableRows) {
                    RichDocBlock line;
                    for (size_t c = 0; c < row.cells.size(); ++c) {
                        if (c) {
                            RichTextRun tab;
                            tab.text = "\t";
                            line.runs.push_back(std::move(tab));
                        }
                        for (RichTextRun run : TextRuns(row.cells[c].runs)) {
                            run.lineBreakBefore = false;
                            line.runs.push_back(std::move(run));
                        }
                    }
                    flat.blocks.push_back(std::move(line));
                }
                break;
            case RichBlockType::Image:
            case RichBlockType::HorizontalRule:
            case RichBlockType::PageBreak:
                break;
            default: {
                RichDocBlock copy = block;
                copy.runs = TextRuns(block.runs);
                if (block.type == RichBlockType::Heading) {
                    copy.type = RichBlockType::Paragraph;   // a heading stands out in bold
                    for (RichTextRun& run : copy.runs) run.bold = true;
                } else if (block.type != RichBlockType::ListItem) {
                    copy.type = RichBlockType::Paragraph;
                }
                flat.blocks.push_back(std::move(copy));
                break;
            }
        }
    }
    // Empty paragraphs at the ends are the fragment's edges, not text.
    auto empty = [](const RichDocBlock& block) {
        for (const RichTextRun& run : block.runs)
            if (!run.text.empty()) return false;
        return true;
    };
    while (!flat.blocks.empty() && empty(flat.blocks.back())) flat.blocks.pop_back();
    while (!flat.blocks.empty() && empty(flat.blocks.front())) flat.blocks.erase(flat.blocks.begin());
    if (flat.blocks.empty()) return {};
    PptxParagraph model;
    PptxRun first = look;
    first.text.clear();
    model.runs.push_back(first);
    return PptxParagraphsFromRichDocument(flat, {model});
}

std::vector<PptxParagraph> PptxParagraphsFromClipboardText(const std::string& given, const PptxRun& look) {
    std::string text = WithoutCarriageReturns(given);
    while (!text.empty() && text.back() == '\n') text.pop_back();
    PptxRun model = look;
    model.text.clear();
    return LinesAsParagraphs(text, model);
}

std::string PptxShapesAsClipboardText(const std::vector<PptxShape>& shapes) {
    std::string out;
    for (const PptxShape& shape : shapes) {
        std::string text;
        if (shape.kind == PptxShapeKind::Table) {
            for (size_t r = 0; r < shape.rows.size(); ++r) {
                if (r) text += '\n';
                for (size_t c = 0; c < shape.rows[r].size(); ++c) {
                    if (c) text += '\t';
                    std::string cell = ParagraphsText(shape.rows[r][c]);
                    std::replace(cell.begin(), cell.end(), '\n', ' ');
                    std::replace(cell.begin(), cell.end(), '\t', ' ');
                    text += cell;
                }
            }
        } else {
            text = ParagraphsText(shape.paragraphs);
        }
        if (text.empty()) continue;
        if (!out.empty()) out += "\n\n";
        out += text;
    }
    return out;
}

std::string PptxShapesAsClipboardHtml(const std::vector<PptxShape>& shapes) {
    UCRichDocument document;
    for (const PptxShape& shape : shapes) {
        if (shape.kind == PptxShapeKind::Table) {
            RichDocBlock table;
            table.type = RichBlockType::Table;
            for (size_t r = 0; r < shape.rows.size(); ++r) {
                RichTableRow row;
                row.header = r == 0;
                for (const auto& cell : shape.rows[r]) {
                    RichTableCell richCell;
                    richCell.runs = ParagraphsAsRuns(cell);
                    row.cells.push_back(std::move(richCell));
                }
                table.tableRows.push_back(std::move(row));
            }
            if (!table.tableRows.empty()) document.blocks.push_back(std::move(table));
        } else if (HasText(shape.paragraphs)) {
            for (RichDocBlock& block : PptxParagraphsToRichDocument(shape.paragraphs).blocks)
                document.blocks.push_back(std::move(block));
        }
    }
    if (document.blocks.empty()) return std::string();
    return document.ToHTML();
}

// ===== CHARTS =====

std::string RichChartAsClipboardText(const RichChart& chart) {
    std::string out;
    auto clean = [](std::string text) {
        std::replace(text.begin(), text.end(), '\t', ' ');
        std::replace(text.begin(), text.end(), '\n', ' ');
        return text;
    };
    if (!chart.title.empty()) out += clean(chart.title) + "\n";
    const bool scatter = chart.kind == RichChart::Kind::Scatter || chart.kind == RichChart::Kind::Bubble;
    size_t points = chart.categories.size();
    for (const RichChartSeries& series : chart.series) points = std::max(points, series.values.size());
    for (const RichChartSeries& series : chart.series) out += "\t" + clean(series.name);
    out += "\n";
    for (size_t i = 0; i < points; ++i) {
        if (i < chart.categories.size()) out += clean(chart.categories[i]);
        else if (scatter && !chart.series.empty() && i < chart.series.front().xValues.size())
            out += FormatFloatClassic(chart.series.front().xValues[i], 15);
        for (const RichChartSeries& series : chart.series) {
            out += "\t";
            if (i < series.values.size()) out += FormatFloatClassic(series.values[i], 15);
        }
        if (i + 1 < points) out += "\n";
    }
    return out;
}

bool RichChartToPng(const RichChart& chart, int width, int height, std::vector<uint8_t>& png) {
    png.clear();
    if (!chart.IsChart() || width <= 0 || height <= 0) return false;
    width = std::min(width, 4096);
    height = std::min(height, 4096);
    // The process-wide font machinery, one drawing at a time.
    static std::mutex drawing;
    std::lock_guard<std::mutex> lock(drawing);
    UCPixmap pixmap;
    if (!pixmap.Init(width, height)) return false;
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(width, height), nullptr);
    if (!ctx) return false;
    ctx->SetFillPaint(Color(255, 255, 255));
    ctx->FillRectangle(Rect2Dd(0, 0, width, height));
    if (!DrawRichDocumentChart(ctx.get(), chart, Rect2Dd(0, 0, width, height), Size2Di(width, height))) return false;
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.Flush();
    const uint32_t* pixels = pixmap.GetPixelData();
    if (!pixels) return false;
    // Cairo's rows may be wider than the picture.
    const int stride = pixmap.GetRawWidth() > 0 ? pixmap.GetRawWidth() : width;
    ClipboardDib::RgbaImage image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const uint32_t p = pixels[static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x)];
            uint8_t* to = &image.pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4];
            // Opaque on white: premultiplied or not, the same bytes.
            to[0] = static_cast<uint8_t>((p >> 16) & 0xFF);
            to[1] = static_cast<uint8_t>((p >> 8) & 0xFF);
            to[2] = static_cast<uint8_t>(p & 0xFF);
            to[3] = 255;
        }
    }
    return ClipboardDib::EncodePng(image, png);
}

bool CopyChartToClipboard(const RichChart& chart, int widthPx, int heightPx) {
    if (!chart.IsChart()) return false;
    widthPx = std::clamp(widthPx, 40, 2400);
    heightPx = std::clamp(heightPx, 40, 2400);
    OfficeClipboard& office = Office();
    office.hasChart = true;
    office.chart = chart;
    office.width = widthPx;
    office.height = heightPx;
    office.text = RichChartAsClipboardText(chart);
    // Other programs: a picture of it, and its data as text.
    std::vector<uint8_t> png;
    if (RichChartToPng(chart, widthPx, heightPx, png)) {
        std::string alt = chart.title;
        std::string escaped;
        for (char c : alt) {
            if (c == '"') escaped += "&quot;";
            else if (c == '&') escaped += "&amp;";
            else if (c == '<') escaped += "&lt;";
            else escaped += c;
        }
        const std::string html = "<img src=\"data:image/png;base64," + Base64Encode(png, false) + "\" width=\"" +
                                 std::to_string(widthPx) + "\" height=\"" + std::to_string(heightPx) + "\" alt=\"" +
                                 escaped + "\">";
        SetClipboardHtml(html, office.text);
    } else {
        SetClipboardText(office.text);
    }
    return true;
}

bool GetClipboardChart(RichChart& chart, int& widthPx, int& heightPx) {
    OfficeClipboard& office = Office();
    if (!office.hasChart) return false;
    std::string now;
    if (GetClipboardText(now) && WithoutCarriageReturns(now) != WithoutCarriageReturns(office.text)) {
        ClearClipboardChart();   // something else was copied since
        return false;
    }
    chart = office.chart;
    widthPx = office.width;
    heightPx = office.height;
    return true;
}

void ClearClipboardChart() {
    OfficeClipboard& office = Office();
    office.hasChart = false;
    office.chart = RichChart();
    office.text.clear();
}

// ===== PICTURES =====

namespace {

std::string LowerAscii(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// "photo.JPG" -> "jpg"; "" without one.
std::string ExtensionOf(const std::string& name) {
    const size_t slash = name.find_last_of("/\\");
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return std::string();
    return LowerAscii(name.substr(dot + 1));
}

// "folder/photo.heic" -> "photo".
std::string StemOf(const std::string& name) {
    const size_t slash = name.find_last_of("/\\");
    std::string file = slash == std::string::npos ? name : name.substr(slash + 1);
    const size_t dot = file.rfind('.');
    if (dot != std::string::npos && dot > 0) file.erase(dot);
    return file;
}

bool StartsWith(const std::vector<uint8_t>& bytes, const char* magic, size_t count, size_t at = 0) {
    return bytes.size() >= at + count && std::memcmp(bytes.data() + at, magic, count) == 0;
}

// What the bytes are, for the types an office file keeps as they are; ""
// for anything else.
std::string SniffOfficePictureType(const std::vector<uint8_t>& bytes) {
    if (StartsWith(bytes, "\x89PNG", 4)) return "image/png";
    if (StartsWith(bytes, "\xFF\xD8", 2)) return "image/jpeg";
    if (StartsWith(bytes, "GIF8", 4)) return "image/gif";
    if (StartsWith(bytes, "II*\0", 4) || StartsWith(bytes, "MM\0*", 4)) return "image/tiff";
    if (StartsWith(bytes, "RIFF", 4) && StartsWith(bytes, "WEBP", 4, 8)) return "image/webp";
    // An enhanced metafile's header record says " EMF" at byte 40; a Windows
    // metafile starts with the placeable header's key, or with its own
    // header (type 1 or 2, a header of nine words).
    if (StartsWith(bytes, "\x01\0\0\0", 4) && StartsWith(bytes, " EMF", 4, 40)) return "image/x-emf";
    if (StartsWith(bytes, "\xD7\xCD\xC6\x9A", 4)) return "image/x-wmf";
    if ((StartsWith(bytes, "\x01\0\x09\0", 4) || StartsWith(bytes, "\x02\0\x09\0", 4)) && bytes.size() >= 18) {
        return "image/x-wmf";
    }
    // A bitmap: "BM", then the file's size, which a text starting with BM
    // does not hold.
    if (StartsWith(bytes, "BM", 2) && bytes.size() >= 26) {
        const uint32_t stated = static_cast<uint32_t>(bytes[2]) | (static_cast<uint32_t>(bytes[3]) << 8) |
                                (static_cast<uint32_t>(bytes[4]) << 16) | (static_cast<uint32_t>(bytes[5]) << 24);
        if (stated == bytes.size() || stated == 0) return "image/bmp";
    }
    // SVG: its root element within the first kilobytes (after a declaration,
    // a doctype, comments).
    const size_t head = std::min<size_t>(bytes.size(), 4096);
    const std::string start(reinterpret_cast<const char*>(bytes.data()), head);
    if (start.find("<svg") != std::string::npos && start.find('\0') == std::string::npos) return "image/svg+xml";
    return std::string();
}

bool KeptAsItIs(const std::string& mimeType, OfficePictureUse use) {
    if (mimeType == "image/webp") return use == OfficePictureUse::Document;
    return !mimeType.empty();
}

// The picture's size by a decode of its header, where the bytes do not say
// it in a place SniffImagePixelSize reads.
void MeasurePicture(OfficePicture& picture) {
    if (UCRichDocument::SniffImagePixelSize(picture.bytes, picture.widthPx, picture.heightPx)) return;
    picture.widthPx = picture.heightPx = 0;
    if (picture.mimeType == "image/x-emf" || picture.mimeType == "image/x-wmf") return;
    const std::shared_ptr<UCImage> image = UCImage::LoadFromMemory(picture.bytes);
    if (image && image->IsValid()) {
        picture.widthPx = image->GetWidth();
        picture.heightPx = image->GetHeight();
    }
}

// `image` drawn `width` x `height` pixels as PNG (straight, not
// premultiplied, alpha). False when nothing could be drawn.
bool EncodeImageAsPng(UCImage& image, int width, int height, std::vector<uint8_t>& png, int& rawWidth, int& rawHeight) {
    const auto pixmap = image.CreatePixmap(width, height, ImageFitMode::Fill);
    if (!pixmap || !pixmap->IsValid()) return false;
    pixmap->Flush();
    const uint32_t* pixels = pixmap->GetPixelData();
    rawWidth = pixmap->GetRawWidth();
    rawHeight = pixmap->GetRawHeight();
    if (!pixels || rawWidth <= 0 || rawHeight <= 0) return false;
    const bool opaque = pixmap->IsOpaque();
    ClipboardDib::RgbaImage rgba;
    rgba.width = rawWidth;
    rgba.height = rawHeight;
    rgba.pixels.resize(static_cast<size_t>(rawWidth) * static_cast<size_t>(rawHeight) * 4);
    for (size_t i = 0, count = static_cast<size_t>(rawWidth) * static_cast<size_t>(rawHeight); i < count; ++i) {
        // Cairo's pixels are premultiplied; a PNG's are not.
        const uint32_t p = pixels[i];
        const uint32_t a = opaque ? 255u : (p >> 24) & 0xFFu;
        uint32_t r = (p >> 16) & 0xFFu, g = (p >> 8) & 0xFFu, b = p & 0xFFu;
        if (a > 0 && a < 255) {
            r = std::min(255u, (r * 255u + a / 2) / a);
            g = std::min(255u, (g * 255u + a / 2) / a);
            b = std::min(255u, (b * 255u + a / 2) / a);
        }
        uint8_t* to = &rgba.pixels[i * 4];
        to[0] = static_cast<uint8_t>(r);
        to[1] = static_cast<uint8_t>(g);
        to[2] = static_cast<uint8_t>(b);
        to[3] = static_cast<uint8_t>(a);
    }
    return ClipboardDib::EncodePng(rgba, png) && !png.empty();
}

// `width` x `height` made no larger than kOfficePictureMaxSide on the longer
// side, the proportions kept.
void FitOfficePictureSide(int& width, int& height) {
    const int longer = std::max(width, height);
    if (longer <= kOfficePictureMaxSide) return;
    const double scale = static_cast<double>(kOfficePictureMaxSide) / longer;
    width = std::max(1, static_cast<int>(width * scale + 0.5));
    height = std::max(1, static_cast<int>(height * scale + 0.5));
}

// The decoded picture as PNG, no larger than kOfficePictureMaxSide on its
// longer side. False when the image pipeline does not read the bytes.
bool StoreAsPng(const std::vector<uint8_t>& bytes, OfficePicture& picture) {
    const std::shared_ptr<UCImage> image = UCImage::LoadFromMemory(bytes);
    if (!image || !image->IsValid() || image->GetWidth() <= 0 || image->GetHeight() <= 0) return false;
    int width = image->GetWidth(), height = image->GetHeight();
    FitOfficePictureSide(width, height);
    int rawWidth = 0, rawHeight = 0;
    if (!EncodeImageAsPng(*image, width, height, picture.bytes, rawWidth, rawHeight)) return false;
    picture.mimeType = "image/png";
    picture.widthPx = rawWidth;
    picture.heightPx = rawHeight;
    return true;
}

} // namespace

bool IsOfficePictureFile(const std::string& path) {
    const std::string ext = ExtensionOf(path);
    if (ext.empty()) return false;
    static const char* const kKept[] = {"png", "jpg", "jpeg", "jfif", "gif", "bmp", "tif", "tiff",
                                        "svg", "svgz", "webp", "emf", "wmf"};
    for (const char* kept : kKept) {
        if (ext == kept) return true;
    }
    // A PDF is dropped to be opened, not to be a picture of its first page.
    return ext != "pdf" && UltraCanvasFileLoader::CanLoadPicture(ext);
}

bool MakeOfficePicture(const std::vector<uint8_t>& bytes, const std::string& hint, OfficePictureUse use,
                       OfficePicture& picture) {
    picture = OfficePicture();
    if (bytes.empty()) return false;
    // The hint as a file name: "photo.heic" has a stem; "image/png" and
    // "png" name a type and no file.
    const bool hintIsName = hint.find('.') != std::string::npos && hint.find('/') == std::string::npos;
    const std::string stem = hintIsName ? StemOf(hint) : std::string();

    std::string type = SniffOfficePictureType(bytes);
    if (KeptAsItIs(type, use)) {
        picture.bytes = bytes;
        picture.mimeType = type;
        MeasurePicture(picture);
    } else if (!StoreAsPng(bytes, picture)) {
        picture = OfficePicture();
        return false;
    }
    picture.title = stem;
    picture.name = (stem.empty() ? std::string("picture") : stem) + "." +
                   UCRichDocument::FileExtensionForMimeType(picture.mimeType);
    return true;
}

bool LoadOfficePicture(const std::string& path, OfficePictureUse use, OfficePicture& picture) {
    picture = OfficePicture();
    std::error_code ec;
    if (path.empty() || !std::filesystem::is_regular_file(PathFromUtf8(path), ec)) return false;
    FileBytesResult file = UltraCanvasFileLoader::LoadFile(path);
    if (!file.success || file.bytes.empty()) return false;
    const std::string type = SniffOfficePictureType(file.bytes);
    // Many a camera's raw file is a TIFF by its first bytes, and no office
    // program shows it.
    const std::string ext = ExtensionOf(path);
    const bool cameraRaw = type == "image/tiff" && ext != "tif" && ext != "tiff" && UltraCanvasFileLoader::CanLoadPicture(ext);
    if (KeptAsItIs(type, use) && !cameraRaw) {
        return MakeOfficePicture(file.bytes, PathToUtf8(PathFromUtf8(path).filename()), use, picture);
    }
    file.bytes = std::vector<uint8_t>();
    FilePictureFormats office;
    office.types = {"png", "jpg"};
    office.maxSide = kOfficePictureMaxSide;
    office.drawnSide = kOfficePictureDrawnSide;
    office.paper = Color(0, 0, 0, 0);
    FilePictureFile made;
    std::string error;
    return UltraCanvasFileLoader::LoadPictureAs(path, office, made, error) &&
           MakeOfficePicture(made.bytes, made.name, use, picture);
}

void LoadOfficePictureInBackground(const std::string& path, OfficePictureUse use,
                                   std::function<void(bool read, OfficePicture& picture)> onRead) {
    struct Loading {
        OfficePicture picture;
        bool read = false;
    };
    const auto loading = std::make_shared<Loading>();
    UltraCanvasFileLoader::LoadInBackground(
        [path, use, loading]() { loading->read = LoadOfficePicture(path, use, loading->picture); },
        [onRead = std::move(onRead), loading]() { onRead(loading->read, loading->picture); });
}

bool GetClipboardPictures(OfficePictureUse use, std::vector<OfficePicture>& pictures) {
    pictures.clear();
    UltraCanvasClipboard* clipboard = GetClipboard();
    if (!clipboard) return false;
    // Picture files copied in a file manager: the files, not their names.
    std::vector<std::string> files;
    if (clipboard->GetFiles(files)) {
        for (const std::string& file : files) {
            OfficePicture picture;
            if (IsOfficePictureFile(file) && LoadOfficePicture(file, use, picture)) pictures.push_back(std::move(picture));
        }
        if (!pictures.empty()) return true;
    }
    // An image with no text beside it.
    std::string text;
    if (clipboard->GetText(text) && !WithoutSpaces(text).empty()) return false;
    std::vector<uint8_t> bytes;
    std::string format;
    if (!clipboard->GetImage(bytes, format) || bytes.empty()) return false;
    OfficePicture picture;
    if (!MakeOfficePicture(bytes, format, use, picture)) return false;
    pictures.push_back(std::move(picture));
    return true;
}

// ===== AN SVG PICTURE IN AN OFFICE FILE =====

bool OfficeSvgPngCopy(const std::vector<uint8_t>& svg, double widthPt, double heightPt, std::vector<uint8_t>& png) {
    png.clear();
    if (svg.empty()) return false;
    const std::shared_ptr<UCImage> image = UCImage::LoadFromMemory(svg);
    if (!image || !image->IsValid() || image->GetWidth() <= 0 || image->GetHeight() <= 0) return false;
    // As shown, at 192 pixels an inch; without a size, its own (in CSS
    // pixels, 96 an inch) at the same density, and large enough to be shown
    // large.
    constexpr double kPixelsPerPoint = 192.0 / 72.0;
    int width = 0, height = 0;
    if (widthPt > 0.0 && heightPt > 0.0) {
        width = static_cast<int>(widthPt * kPixelsPerPoint + 0.5);
        height = static_cast<int>(heightPt * kPixelsPerPoint + 0.5);
    } else {
        width = image->GetWidth() * 2;
        height = image->GetHeight() * 2;
        const int longer = std::max(width, height);
        if (longer < kOfficeSvgCopyMinSide) {
            const double scale = static_cast<double>(kOfficeSvgCopyMinSide) / longer;
            width = static_cast<int>(width * scale + 0.5);
            height = static_cast<int>(height * scale + 0.5);
        }
    }
    width = std::max(1, width);
    height = std::max(1, height);
    FitOfficePictureSide(width, height);
    int rawWidth = 0, rawHeight = 0;
    return EncodeImageAsPng(*image, width, height, png, rawWidth, rawHeight);
}

} // namespace UltraCanvas
