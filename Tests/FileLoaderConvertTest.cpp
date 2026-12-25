// Tests/FileLoaderConvertTest.cpp
// UltraCanvasFileLoader's Save as for a file of any kind (AddConversionSaveTypes,
// ConvertFile): the types each kind is offered - its own first, only similar
// ones after it - and what is written: the same type copied byte for byte, a
// document, a page, text, a deck, a sheet, an e-book, a 3D model, a layered
// image and a drawing read back from the type they were saved as; a type that
// is not similar, and a protected file without its password, refused.
//
// Headless: the pages of a PDF are laid out without a window.
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasModelPreview.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasRichDocument.h"
#include "UltraCanvasSpreadsheet.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;
using Loader = UltraCanvasFileLoader;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

bool Contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void WriteFile(const fs::path& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::string ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

fs::path g_folder;

std::string InFolder(const std::string& name) { return PathToUtf8(g_folder / PathFromUtf8(name)); }

std::string Joined(const std::vector<std::string>& list) {
    std::string out;
    for (const std::string& item : list) out += (out.empty() ? "" : " ") + item;
    return out;
}

// The types a file is offered, in order: exactly `expected`.
void Offers(const std::string& name, const std::string& expected) {
    const std::string offered = Joined(Loader::GetConversionExtensions(InFolder(name)));
    Check(offered == expected, name + " is offered: " + expected + (offered == expected ? "" : "   GOT " + offered));
}

bool Converts(const std::string& from, const std::string& to, const std::string& password = std::string()) {
    std::string error;
    const bool ok = Loader::ConvertFile(InFolder(from), InFolder(to), error, password);
    Check(ok, from + " -> " + to + (ok ? "" : ": " + error));
    return ok;
}

// ... refused, with a reason, and nothing written.
void Refuses(const std::string& from, const std::string& to, const std::string& why) {
    std::string error;
    std::error_code ec;
    const bool ok = Loader::ConvertFile(InFolder(from), InFolder(to), error);
    Check(!ok && !error.empty() && !fs::exists(PathFromUtf8(InFolder(to)), ec),
          from + " -> " + to + " is refused: " + why + " (" + error + ")");
}

std::string TextOfDocument(const std::string& name, const std::string& password = std::string()) {
    std::string error;
    const auto document = Loader::LoadTextDocument(InFolder(name), error, password);
    return document ? document->ToPlainText() : "UNREADABLE: " + error;
}

bool IsPdf(const std::string& name) {
    const std::string bytes = ReadFile(PathFromUtf8(InFolder(name)));
    return bytes.size() > 500 && bytes.compare(0, 5, "%PDF-") == 0 && Contains(bytes, "%%EOF");
}

} // namespace

int main() {
    std::cout << "FileLoaderConvertTest" << std::endl;
    // An application does this on start; a headless test has to.
    UCImage::InitializeImageSubsysterm("FileLoaderConvertTest");
    std::error_code ec;
    // (A folder named in Thai: every reader and writer here takes UTF-8.)
    g_folder = fs::temp_directory_path(ec) / PathFromUtf8("uc-convert-\xE0\xB8\x97\xE0\xB8\x94");
    fs::remove_all(g_folder, ec);
    fs::create_directories(g_folder, ec);
    std::string error;

    std::cout << "\nA document\n";
    const UCRichDocument letter =
            UCRichDocument::FromMarkdown("# Dear reader\n\nThe *quick* brown fox & co.\n\n- one\n- two\n", "");
    Check(Loader::SaveTextDocument(letter, InFolder("letter.docx"), error), "a DOCX to start from: " + error);
    Offers("letter.docx", "docx odt pdf html htm md markdown txt");
    if (Converts("letter.docx", "copy.docx"))
        Check(ReadFile(PathFromUtf8(InFolder("copy.docx"))) == ReadFile(PathFromUtf8(InFolder("letter.docx"))),
              "... its own type is the file itself, byte for byte");
    if (Converts("letter.docx", "letter.odt"))
        Check(Contains(TextOfDocument("letter.odt"), "Dear reader") &&
              Contains(TextOfDocument("letter.odt"), "quick brown fox & co."), "... the .odt reads back with its words");
    if (Converts("letter.docx", "letter.pdf")) Check(IsPdf("letter.pdf"), "... the .pdf is one");
    if (Converts("letter.docx", "letter.html")) {
        const std::string html = ReadFile(PathFromUtf8(InFolder("letter.html")));
        Check(html.compare(0, 15, "<!DOCTYPE html>") == 0 && Contains(html, "<meta charset=\"utf-8\">") &&
              Contains(html, "<title>") && Contains(html, "fox &amp; co.") && Contains(html, "</html>"),
              "... the .html is a whole page");
    }
    if (Converts("letter.docx", "letter.md")) {
        const std::string md = ReadFile(PathFromUtf8(InFolder("letter.md")));
        Check(Contains(md, "# Dear reader") && Contains(md, "*quick*"), "... the .md keeps heading and emphasis");
    }
    if (Converts("letter.docx", "letter.txt")) {
        const std::string txt = ReadFile(PathFromUtf8(InFolder("letter.txt")));
        Check(Contains(txt, "Dear reader") && !Contains(txt, "#") && !Contains(txt, "*quick*"),
              "... the .txt is the words alone");
    }
    Refuses("letter.docx", "letter.xlsx", "a letter is no spreadsheet");
    Refuses("letter.docx", "letter.png", "nor a picture");
    Refuses("letter.docx", "letter", "a name without an extension says no type");
    Refuses("missing.docx", "missing.odt", "no such file");
    Check(Loader::CanConvertFile(InFolder("letter.docx"), "odt") && Loader::CanConvertFile(InFolder("letter.docx"), ".PDF") &&
          Loader::CanConvertFile(InFolder("letter.docx"), InFolder("other.html")) &&
          !Loader::CanConvertFile(InFolder("letter.docx"), "xlsx"), "CanConvertFile takes a type or a path");

    std::cout << "\nIts Save dialog's types\n";
    {
        FileDialogOptions opts;
        Loader::AddConversionSaveTypes(opts, InFolder("letter.docx"));
        Check(opts.filters.size() == 6 && opts.filters.front().extensions.front() == "docx",
              "one entry a type, the file's own first");
        bool named = true;
        for (const FileFilter& filter : opts.filters) named = named && !filter.description.empty();
        Check(named, "... each with a name");
        for (const FileFilter& filter : opts.filters)
            std::cout << "         " << filter.description << " (" << Joined(filter.extensions) << ")\n";
        FileDialogOptions legacy;
        Loader::AddConversionSaveTypes(legacy, InFolder("old.doc"));
        Check(legacy.filters.size() == 7 && Joined(legacy.filters.front().extensions) == "doc",
              "a type that is only read (.doc) is offered too: the file itself");
        FileDialogOptions font;
        Loader::AddConversionSaveTypes(font, InFolder("face.ttf"));
        Check(font.filters.size() == 1 && Joined(font.filters.front().extensions) == "ttf",
              "a font: its own type and no other");
    }

    std::cout << "\nA protected document\n";
    Check(Loader::SaveTextDocument(letter, InFolder("secret.docx"), error, "open sesame"), "a DOCX with a password: " + error);
    Refuses("secret.docx", "secret.odt", "its password was not given");
    if (Converts("secret.docx", "secret-copy.docx"))
        Check(ReadFile(PathFromUtf8(InFolder("secret-copy.docx"))) == ReadFile(PathFromUtf8(InFolder("secret.docx"))),
              "... copied without it, and as protected as it was");
    if (Converts("secret.docx", "secret.txt", "open sesame"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("secret.txt"))), "Dear reader"), "... converted with it");
    if (Converts("secret.docx", "secret.odt", "open sesame"))
        Check(Contains(TextOfDocument("secret.odt"), "Dear reader"), "... an .odt is written without a password");
    Check(Loader::CanSaveWithPassword("docx") && Loader::CanSaveWithPassword(InFolder("a.PPTX")) &&
          Loader::CanSaveWithPassword("xlsx") && Loader::CanSaveWithPassword("ucd") &&
          !Loader::CanSaveWithPassword("odt") && !Loader::CanSaveWithPassword("pdf") &&
          !Loader::CanSaveWithPassword("txt"), "CanSaveWithPassword: the Office types and .ucd");

    std::cout << "\nText\n";
    WriteFile(PathFromUtf8(InFolder("notes.txt")), "# 1 is no heading\r\n2 * 3 * 4 <b>\r\n\r\nGr\xC3\xB6\xC3\x9F" "e\r\n");
    Offers("notes.txt", "txt odt docx pdf html htm md markdown");
    if (Converts("notes.txt", "notes.docx")) {
        const std::string back = TextOfDocument("notes.docx");
        Check(Contains(back, "# 1 is no heading") && Contains(back, "2 * 3 * 4 <b>") &&
              Contains(back, "Gr\xC3\xB6\xC3\x9F" "e"), "... taken as it is, not as Markdown");
    }
    if (Converts("notes.txt", "notes.html"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("notes.html"))), "&lt;b&gt;"), "... escaped in a page");
    WriteFile(PathFromUtf8(InFolder("legacy.txt")), "Gr\xF6\xDF" "e\n");   // Windows-1252
    if (Converts("legacy.txt", "legacy.odt"))
        Check(Contains(TextOfDocument("legacy.odt"), "Gr\xC3\xB6\xC3\x9F" "e"), "... an old code page read as text");
    WriteFile(PathFromUtf8(InFolder("readme.md")), "# Title\n\nSome **bold** text.\n");
    Offers("readme.md", "md markdown odt docx pdf html htm txt");
    if (Converts("readme.md", "readme.html")) {
        const std::string html = ReadFile(PathFromUtf8(InFolder("readme.html")));
        Check(Contains(html, "<h1") && !Contains(html, "**bold**"), "... Markdown is rendered");
    }
    if (Converts("readme.md", "readme.txt"))
        Check(!Contains(ReadFile(PathFromUtf8(InFolder("readme.txt"))), "**"), "... and its marks go in a .txt");
    WriteFile(PathFromUtf8(InFolder("main.cpp")), "int main() {\n    return 0;   // # not *this*\n}\n");
    Offers("main.cpp", "cpp odt docx pdf html htm md markdown txt");
    if (Converts("main.cpp", "main.txt"))
        Check(ReadFile(PathFromUtf8(InFolder("main.txt"))) == ReadFile(PathFromUtf8(InFolder("main.cpp"))),
              "... source code as .txt is the same text");
    if (Converts("main.cpp", "main.docx"))
        Check(Contains(TextOfDocument("main.docx"), "    return 0;   // # not *this*"),
              "... its lines and columns kept in a document");
    if (Converts("main.cpp", "main.md"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("main.md"))), "```cpp"), "... a listing in Markdown");
    if (Converts("main.cpp", "main.pdf")) Check(IsPdf("main.pdf"), "... and printed in a PDF");

    std::cout << "\nA web page\n";
    WriteFile(PathFromUtf8(InFolder("secret.txt2")), "not a picture");
    WriteFile(PathFromUtf8(InFolder("page.html")),
              "<!DOCTYPE html><html><head><meta charset=\"windows-1252\"><title>My page</title></head><body>"
              "<h1>Gr\xF6\xDF" "e</h1><p>A <b>bold</b> word.</p><img src=\"secret.txt2\"></body></html>");
    Offers("page.html", "html htm odt docx pdf md markdown txt");
    if (Converts("page.html", "page.md")) {
        const std::string md = ReadFile(PathFromUtf8(InFolder("page.md")));
        Check(Contains(md, "# Gr\xC3\xB6\xC3\x9F" "e") && Contains(md, "**bold**"),
              "... its heading and emphasis, in its own charset");
    }
    if (Converts("page.html", "page.docx")) {
        std::string why;
        const auto page = Loader::LoadTextDocument(InFolder("page.docx"), why);
        Check(page && page->media.empty(), "... a file beside it that is no picture is not carried off in it");
    }

    std::cout << "\nAn e-book\n";
    WriteFile(PathFromUtf8(InFolder("tale.fb2")),
              "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
              "<FictionBook xmlns=\"http://www.gribuser.ru/xml/fictionbook/2.0\"><description><title-info>"
              "<author><first-name>Ada</first-name><last-name>Writer</last-name></author>"
              "<book-title>A Tale</book-title><lang>en</lang></title-info></description><body>"
              "<section><title><p>Chapter One</p></title><p>It was a dark night.</p></section>"
              "<section><title><p>Chapter Two</p></title><p>Then it was day.</p></section></body></FictionBook>");
    Offers("tale.fb2", "fb2 odt docx pdf html htm md markdown txt");
    if (Converts("tale.fb2", "tale.docx")) {
        const std::string back = TextOfDocument("tale.docx");
        Check(back.find("dark night") != std::string::npos && back.find("dark night") < back.find("it was day"),
              "... its chapters, in order");
    }
    if (Converts("tale.fb2", "tale.html"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("tale.html"))), "<title>A Tale</title>"), "... under its title");
    if (Converts("tale.fb2", "tale.pdf")) Check(IsPdf("tale.pdf"), "... and as pages");

    std::cout << "\nA spreadsheet\n";
    {
        UltraCanvasSpreadsheet sheet;
        sheet.SetCellValue(0, 0, std::string("Item"));
        sheet.SetCellValue(1, 0, std::string("Apple"));
        sheet.SetCellValue(1, 1, std::string("12"));
        Check(Loader::SaveSpreadsheet(sheet, InFolder("stock.ods"), error), "an .ods to start from: " + error);
        Check(Loader::SaveSpreadsheet(sheet, InFolder("stock-sheet.pdf"), error) && IsPdf("stock-sheet.pdf"),
              "SaveSpreadsheet writes a PDF: " + error);
        error.clear();
        Check(!Loader::SaveSpreadsheet(sheet, InFolder("stock-secret.pdf"), error, "x") && !error.empty(),
              "... not one with a password (" + error + ")");
        error.clear();
        Check(!Loader::SaveSpreadsheet(sheet, InFolder("stock.xls"), error) && !error.empty(),
              "... nor a type it does not write (" + error + ")");
    }
    Offers("stock.ods", "ods xlsx csv tsv pdf");
    Offers("old.xls", "xls ods xlsx csv tsv pdf");
    if (Converts("stock.ods", "stock.csv"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("stock.csv"))), "Apple"), "... its cells in the .csv");
    if (Converts("stock.csv", "stock.xlsx")) {
        UltraCanvasSpreadsheet back;
        Check(back.LoadFromFile(InFolder("stock.xlsx")) && back.GetCellDisplayValue(1, 1) == "12", "... and in the .xlsx");
    }
    if (Converts("stock.ods", "stock.pdf")) Check(IsPdf("stock.pdf"), "... printed in the .pdf");
    Refuses("stock.ods", "stock.docx", "a sheet is no letter");

    std::cout << "\nA presentation\n";
    {
        fs::copy_file(PathFromUtf8(std::string(UC_MEDIA_DIR) + "/docs/presentation.pptx"),
                      PathFromUtf8(InFolder("deck.pptx")), ec);
        Offers("deck.pptx", "pptx ppsx odp fodp pdf html htm md markdown txt");
        if (Converts("deck.pptx", "deck.odp")) {
            PptxPresentation a, b;
            Check(Loader::LoadPresentation(InFolder("deck.pptx"), a, error) &&
                  Loader::LoadPresentation(InFolder("deck.odp"), b, error) && !b.slides.empty() &&
                  a.slides.size() == b.slides.size(), "... every slide is in the .odp " + error);
        }
        if (Converts("deck.pptx", "deck.pdf")) Check(IsPdf("deck.pdf"), "... and the .pdf is one");
        Converts("deck.pptx", "deck.md");
    }

#ifdef ULTRACANVAS_PLUGIN_PDF
    std::cout << "\nA PDF\n";
    Offers("letter.pdf", "pdf txt");
    if (Converts("letter.pdf", "letter-words.txt"))
        Check(Contains(ReadFile(PathFromUtf8(InFolder("letter-words.txt"))), "Dear reader"), "... the words in it");
    Refuses("letter.pdf", "from-pdf.docx", "a PDF holds pages, not a document");
    fs::copy_file(PathFromUtf8(std::string(UC_FIXTURE_DIR) + "/pdf-aes256-locked.pdf"),
                  PathFromUtf8(InFolder("drawn.pdf")), ec);
    Refuses("drawn.pdf", "drawn.txt", "its password was not given");
    error.clear();
    Check(!Loader::ConvertFile(InFolder("drawn.pdf"), InFolder("drawn.txt"), error, "tulip") && !error.empty() &&
          !fs::exists(PathFromUtf8(InFolder("drawn.txt")), ec), "... and with it holds no text: no empty file (" + error + ")");
#endif

    std::cout << "\nA 3D model\n";
    WriteFile(PathFromUtf8(InFolder("part.stl")),
              "solid part\n facet normal 0 0 1\n  outer loop\n   vertex 0 0 0\n   vertex 1 0 0\n   vertex 0 1 0\n"
              "  endloop\n endfacet\nendsolid part\n");
    {
        const std::vector<std::string> models = Loader::GetConversionExtensions(InFolder("part.stl"));
        std::cout << "         " << Joined(models) << "\n";
        Check(!models.empty() && models.front() == "stl" && models.size() == WritableModelExtensions().size(),
              "every model type this build writes, its own first");
        for (const char* type : { "obj", "ply", "dae" }) {
            if (!Loader::CanConvertFile(InFolder("part.stl"), type)) continue;
            const std::string name = std::string("part.") + type;
            if (!Converts("part.stl", name)) continue;
            Mesh3D mesh;
            Check(LoadModelPreviewMesh(InFolder(name), mesh) && !mesh.Empty(), "... " + name + " reads back as a mesh");
            Converts(name, std::string("from-") + type + ".stl");
        }
        Refuses("part.stl", "part.docx", "a model is no document");
    }

    std::cout << "\nPictures, and what cannot be converted\n";
    {
        Offers("mail.eml", "eml");
        Offers("saved.mht", "mht");
        WriteFile(PathFromUtf8(InFolder("mail.eml")), "Subject: Hi\r\n\r\nHello\r\n");
        if (Converts("mail.eml", "copy.eml"))
            Check(ReadFile(PathFromUtf8(InFolder("copy.eml"))) == "Subject: Hi\r\n\r\nHello\r\n", "... a message as it is");
        Refuses("mail.eml", "mail.txt", "a message is a package of parts");
        WriteFile(PathFromUtf8(InFolder("blob.xyz")), std::string("\x00\x01\x02\xFF", 4));
        Offers("blob.xyz", "xyz");
        WriteFile(PathFromUtf8(InFolder("notes.xyz")), "just text\n");
        Offers("notes.xyz", "xyz odt docx pdf html htm md markdown txt");
        Check(Loader::ConvertFile(InFolder("mail.eml"), InFolder("mail.eml"), error) && !ReadFile(PathFromUtf8(InFolder("mail.eml"))).empty(),
              "a file saved over itself is left as it is");
#ifdef HAS_LIBVIPS
        fs::copy_file(PathFromUtf8(std::string(UC_MEDIA_DIR) + "/images/tn_dice.jpg"), PathFromUtf8(InFolder("photo.jpg")), ec);
        const std::vector<std::string> pictures = Loader::GetConversionExtensions(InFolder("photo.jpg"));
        std::cout << "         photo.jpg: " << Joined(pictures) << "\n";
        Check(!pictures.empty() && pictures.front() == "jpg" && Loader::CanConvertFile(InFolder("photo.jpg"), "png") &&
              Loader::CanConvertFile(InFolder("photo.jpg"), "webp") && !Loader::CanConvertFile(InFolder("photo.jpg"), "docx"),
              "a photo is offered the bitmap types, its own first");
        if (Converts("photo.jpg", "photo.png")) {
            const auto png = UCImage::GetFresh(InFolder("photo.png"));
            Check(png && png->IsValid() && png->GetWidth() > 0, "... and is a picture there too");
        }
        UCRasterDocument layered;
        Check(layered.LoadFromFile(InFolder("photo.jpg"), error) && layered.SaveToFile(InFolder("layers.ucd"), error),
              "a layered image to start from: " + error);
        Check(Loader::GetConversionExtensions(InFolder("layers.ucd")).front() == "ucd" &&
              Loader::CanConvertFile(InFolder("layers.ucd"), "png"), "... is offered its own type and the bitmap types");
        if (Converts("layers.ucd", "layers.png")) {
            const auto flat = UCImage::GetFresh(InFolder("layers.png"));
            Check(flat && flat->IsValid(), "... flattened");
        }
#endif
    }

    fs::remove_all(g_folder, ec);
    std::cout << "\n" << (g_failures == 0 ? "All checks passed" : std::to_string(g_failures) + " check(s) failed")
              << std::endl;
    return g_failures == 0 ? 0 : 1;
}
