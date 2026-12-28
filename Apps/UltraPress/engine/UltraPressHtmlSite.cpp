// Apps/UltraPress/engine/UltraPressHtmlSite.cpp
// See UltraPressHtmlSite.h: an existing website's folder, its links, and a
// page's text edited in its source.
// Version: 1.0.1 - the reasons a folder or a page cannot be opened, edited or saved through Tr
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressHtmlSite.h"

#include "UltraPressModel.h"   // SitePathText

#include "HTMLReader/HTMLPageLoader.h"   // DetectCharset, DecodeDataUrl, RewriteCssUrls
#include "HTMLReader/HTMLParser.h"
#include "UltraCanvasCSVImport.h"        // CSVDecodeToUtf8 / CSVEncodeFromUtf8: the Western single-byte charsets
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"        // IsWellFormedUtf8
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;

namespace UltraPress {

namespace {

namespace fs = std::filesystem;

const size_t kMaxPages = 5000;                         // a folder with more is not a site to click through
const uintmax_t kMaxResourceBytes = 64u * 1024u * 1024u;
const size_t kMaxUndo = 200;
const char* const kIndexNames[] = {"index.html", "index.htm", "index.xhtml", "default.html", "default.htm"};

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string Trim(const std::string& text) {
    size_t start = 0, end = text.size();
    while (start < end && std::isspace(static_cast<unsigned char>(text[start]))) ++start;
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(start, end - start);
}

bool EndsWith(const std::string& text, const std::string& tail) {
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

bool IsPageName(const std::string& name) {
    const std::string lower = Lower(name);
    return EndsWith(lower, ".html") || EndsWith(lower, ".htm") || EndsWith(lower, ".xhtml");
}

bool IsIndexName(const std::string& name) {
    const std::string lower = Lower(name);
    for (const char* index : kIndexNames)
        if (lower == index) return true;
    return false;
}

// "https:", "mailto:" - a scheme, as RFC 3986 spells one. "C:" is not taken
// for one: a single letter is a drive.
bool HasScheme(const std::string& href) {
    if (href.empty() || !std::isalpha(static_cast<unsigned char>(href[0]))) return false;
    for (size_t i = 1; i < href.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(href[i]);
        if (c == ':') return i > 1;
        if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') return false;
    }
    return false;
}

bool IsWebAddress(const std::string& href) {
    const std::string lower = Lower(href.substr(0, 8));
    return lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0;
}

std::string PercentDecoded(const std::string& text) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() && hex(text[i + 1]) >= 0 && hex(text[i + 2]) >= 0) {
            out += static_cast<char>(hex(text[i + 1]) * 16 + hex(text[i + 2]));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

// The folder part of a path, with its trailing '/': "a/b.html" is "a/".
std::string FolderOf(const std::string& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

// "a/./b/../c" as "a/c"; false when it climbs out of the root.
bool Normalized(const std::string& path, std::string& out) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= path.size()) {
        const size_t slash = path.find('/', start);
        const std::string part = path.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (part == "..") {
            if (parts.empty()) return false;
            parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    out.clear();
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += '/';
        out += parts[i];
    }
    if (!path.empty() && path.back() == '/' && !out.empty()) out += '/';
    return true;
}

// A reference read against a base, for the two shapes a style sheet's
// address has here: a web address ("https://host/css/site.css") and a path
// from the site's root ("/css/site.css"). The answer is of the base's kind.
bool ResolveReference(const std::string& base, const std::string& reference, std::string& absolute) {
    const std::string ref = Trim(reference);
    if (ref.empty()) return false;
    if (HasScheme(ref)) {
        absolute = ref;
        return true;
    }
    std::string origin, basePath = base;
    if (IsWebAddress(base)) {
        const size_t host = base.find("://") + 3;
        const size_t path = base.find('/', host);
        origin = base.substr(0, path == std::string::npos ? base.size() : path);
        basePath = path == std::string::npos ? std::string("/") : base.substr(path);
    }
    if (ref.rfind("//", 0) == 0) {
        absolute = (origin.empty() ? std::string("https:") : origin.substr(0, origin.find(':') + 1)) + ref;
        return true;
    }
    // The query and the fragment stay on the answer; only the path is joined.
    const size_t cut = ref.find_first_of("?#");
    const std::string refPath = ref.substr(0, cut);
    const std::string tail = cut == std::string::npos ? std::string() : ref.substr(cut);
    const size_t baseCut = basePath.find_first_of("?#");
    if (baseCut != std::string::npos) basePath.erase(baseCut);
    std::string joined = refPath.empty() ? basePath : refPath[0] == '/' ? refPath : FolderOf(basePath) + refPath;
    std::string path;
    if (!Normalized(joined, path)) return false;
    absolute = origin + "/" + path + tail;
    return true;
}

std::vector<uint8_t> ReadFile(const fs::path& file) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) return {};
    const uintmax_t size = fs::file_size(file, ec);
    if (ec || size > kMaxResourceBytes) return {};
    // As it is on disk: a .svgz or a .css.gz is the site's file, not ours to unpack.
    FileBytesResult loaded = UltraCanvasFileLoader::LoadFile(PathToUtf8(file), /*autoDecompress=*/false);
    return loaded.success ? std::move(loaded.bytes) : std::vector<uint8_t>{};
}

} // namespace

// ===== HtmlSite ================================================================

bool HtmlSite::HoldsPages(const std::string& dir) {
    HtmlSite site;
    std::string error;
    return site.Open(dir, error);
}

bool HtmlSite::IsPageFile(const std::string& filePath) { return IsPageName(filePath); }

bool HtmlSite::Open(const std::string& dir, std::string& error) {
    directory.clear();
    pages.clear();
    remote.clear();
    std::error_code ec;
    const fs::path root = PathFromUtf8(dir);
    if (dir.empty() || !fs::is_directory(root, ec)) {
        error = TrF("\"{0}\" is not a folder.", dir);
        return false;
    }
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    if (ec) {
        error = TrF("\"{0}\" cannot be read: {1}", dir, ec.message());
        return false;
    }
    for (; it != end; it.increment(ec)) {
        if (ec) break;
        const fs::path& entry = it->path();
        const std::string name = PathToUtf8(entry.filename());
        if (it->is_directory(ec)) {
            // What a site's folder holds beside the site: version control,
            // tool caches, UltraPress's own output.
            if (name.empty() || name[0] == '.' || name == "node_modules") it.disable_recursion_pending();
            continue;
        }
        if (!IsPageName(name) || !it->is_regular_file(ec)) continue;
        pages.push_back(SitePathText(PathToUtf8(entry.lexically_relative(root))));
        if (pages.size() >= kMaxPages) break;
    }
    if (pages.empty()) {
        error = TrF("\"{0}\" holds no HTML page (no .html or .htm file).", dir);
        return false;
    }
    // Folder by folder, the folder's own pages before its subfolders', an
    // index page first.
    auto key = [](const std::string& page) {
        const std::string folder = FolderOf(page);
        const std::string name = page.substr(folder.size());
        return std::make_tuple(Lower(folder), IsIndexName(name) ? 0 : 1, Lower(name), page);
    };
    std::sort(pages.begin(), pages.end(), [&](const std::string& a, const std::string& b) { return key(a) < key(b); });
    directory = dir;
    return true;
}

std::string HtmlSite::Name() const {
    fs::path root = PathFromUtf8(directory);
    std::string name = PathToUtf8(root.filename());
    if (name.empty()) name = PathToUtf8(root.parent_path().filename());   // "site/" has an empty last part
    return name.empty() ? directory : name;
}

bool HtmlSite::HasPage(const std::string& page) const {
    return std::find(pages.begin(), pages.end(), page) != pages.end();
}

std::string HtmlSite::FrontPage() const {
    for (const char* index : kIndexNames)
        for (const std::string& page : pages)
            if (Lower(page) == index) return page;
    return pages.empty() ? std::string() : pages.front();
}

std::string HtmlSite::FilePath(const std::string& page) const {
    return PathToUtf8(PathFromUtf8(directory) / PathFromUtf8(page));
}

bool HtmlSite::LocalPath(const std::string& fromPage, const std::string& href, const std::string& baseHref,
                         std::string& path) const {
    std::string target = Trim(href);
    const size_t cut = target.find_first_of("?#");
    if (cut != std::string::npos) target.erase(cut);
    target = PercentDecoded(target);
    std::replace(target.begin(), target.end(), '\\', '/');   // "img\logo.png", as old Windows tools wrote it
    // What a relative path is read against: the page's folder, or the
    // <base href>'s - a path from the root, or the path of an address on
    // the site's own host.
    std::string folder = "/" + FolderOf(fromPage);
    std::string base = Trim(baseHref);
    if (!base.empty()) {
        if (IsWebAddress(base) || base.rfind("//", 0) == 0) {
            const size_t host = base.find("//") + 2;
            const size_t slash = base.find('/', host);
            base = slash == std::string::npos ? std::string("/") : base.substr(slash);
        }
        const size_t baseCut = base.find_first_of("?#");
        if (baseCut != std::string::npos) base.erase(baseCut);
        if (!base.empty() && !HasScheme(base)) folder = base[0] == '/' ? FolderOf(base) : folder + FolderOf(base);
    }
    const std::string joined = !target.empty() && target[0] == '/' ? target : folder + target;
    return Normalized(joined, path);
}

HtmlLinkTarget HtmlSite::ResolveLink(const std::string& fromPage, const std::string& href,
                                     const std::string& baseHref) const {
    HtmlLinkTarget target;
    target.url = href;
    const std::string link = Trim(href);
    const size_t hash = link.find('#');
    if (hash != std::string::npos) target.fragment = PercentDecoded(link.substr(hash + 1));
    const std::string address = link.substr(0, std::min(hash, link.find('?')));
    if (address.empty()) {
        target.kind = HtmlLinkTarget::Kind::SamePage;
        target.page = fromPage;
        return target;
    }
    if (HasScheme(link) || link.rfind("//", 0) == 0) {
        target.kind = HtmlLinkTarget::Kind::External;
        return target;
    }
    std::string path;
    if (!LocalPath(fromPage, link, baseHref, path)) {
        target.kind = HtmlLinkTarget::Kind::Missing;
        target.page = address;
        return target;
    }
    const fs::path root = PathFromUtf8(directory);
    std::error_code ec;
    auto isFile = [&](const std::string& candidate) {
        return !candidate.empty() && fs::is_regular_file(root / PathFromUtf8(candidate), ec);
    };
    auto found = [&](const std::string& file) {
        target.page = file;
        if (!HasPage(file)) target.kind = HtmlLinkTarget::Kind::File;
        else target.kind = file == fromPage ? HtmlLinkTarget::Kind::SamePage : HtmlLinkTarget::Kind::Page;
        return target;
    };
    // A folder is its index page; a name without an extension is the page
    // of that name, as hosts that hide ".html" serve it.
    std::string folder = path;
    if (!folder.empty() && folder.back() == '/') folder.pop_back();
    if (path.empty() || path.back() == '/' || fs::is_directory(root / PathFromUtf8(folder), ec)) {
        for (const char* index : kIndexNames) {
            const std::string candidate = folder.empty() ? std::string(index) : folder + "/" + index;
            if (isFile(candidate)) return found(candidate);
        }
    } else {
        if (isFile(path)) return found(path);
        for (const char* extension : {".html", ".htm"})
            if (isFile(path + extension)) return found(path + extension);
    }
    target.kind = HtmlLinkTarget::Kind::Missing;
    target.page = path;
    return target;
}

std::vector<uint8_t> HtmlSite::LoadResource(const std::string& fromPage, const std::string& href,
                                            const std::string& baseHref) const {
    const std::string address = Trim(href);
    if (address.empty()) return {};
    if (Lower(address.substr(0, 5)) == "data:") {
        std::vector<uint8_t> bytes;
        return HTML::PageLoader::DecodeDataUrl(address, bytes) ? bytes : std::vector<uint8_t>{};
    }
    // A style sheet's own addresses - url(...) and @import - are written
    // against the sheet; made absolute here, they mean the same wherever
    // the page that links the sheet lies.
    auto asStyleSheet = [](std::vector<uint8_t> bytes, const std::string& sheetAddress) {
        const std::string css = HTML::PageLoader::RewriteCssUrls(std::string(bytes.begin(), bytes.end()), sheetAddress,
                                                                 ResolveReference);
        return std::vector<uint8_t>(css.begin(), css.end());
    };
    auto isStyleSheet = [](const std::string& path) {
        return EndsWith(Lower(path.substr(0, path.find_first_of("?#"))), ".css");
    };

    const bool web = IsWebAddress(address) || address.rfind("//", 0) == 0;
    if (web) {
        if (!fetchRemote) return {};
        const std::string url = address.rfind("//", 0) == 0 ? "https:" + address : address;
        auto known = remote.find(url);
        if (known == remote.end()) {
            std::vector<uint8_t> bytes = fetchRemote(url);
            if (!bytes.empty() && isStyleSheet(url)) bytes = asStyleSheet(std::move(bytes), url);
            known = remote.emplace(url, std::move(bytes)).first;
        }
        return known->second;
    }
    if (HasScheme(address)) return {};

    std::string path;
    if (!LocalPath(fromPage, address, baseHref, path) || path.empty()) return {};
    std::vector<uint8_t> bytes = ReadFile(PathFromUtf8(directory) / PathFromUtf8(path));
    if (!bytes.empty() && isStyleSheet(path)) bytes = asStyleSheet(std::move(bytes), "/" + path);
    return bytes;
}

// ===== HtmlPage ================================================================

bool HtmlPage::Load(const std::string& path, std::string& error) {
    FileBytesResult loaded = UltraCanvasFileLoader::LoadFile(path, /*autoDecompress=*/false);
    if (!loaded.success) {
        error = loaded.error.empty() ? TrF("\"{0}\" cannot be read.", path) : loaded.error;
        return false;
    }
    LoadBytes(loaded.bytes, path);
    return true;
}

void HtmlPage::LoadBytes(const std::vector<uint8_t>& bytes, const std::string& path) {
    filePath = path;
    fileBytes = bytes;
    undone.clear();
    redone.clear();
    readOnlyReason.clear();
    asciiOnly = false;
    encoding = Encoding::Utf8;

    const std::string text(bytes.begin(), bytes.end());
    const std::string declared = Lower(HTML::PageLoader::DetectCharset(bytes, std::string()));
    const bool utf8 = declared.empty() || declared == "utf-8" || declared == "utf8";
    static const char* const kWestern[] = {"windows-1252", "cp1252", "iso-8859-1", "iso8859-1", "latin1", "l1",
                                           "us-ascii", "ascii", "x-cp1252"};
    const bool western = std::any_of(std::begin(kWestern), std::end(kWestern),
                                     [&](const char* name) { return declared == name; });
    using Csv = CSVImportOptions::Encoding;
    if (declared.rfind("utf-16", 0) == 0) {
        charset = declared;
        source = CSVDecodeToUtf8(text, declared == "utf-16be" ? Csv::UTF16BE : Csv::UTF16LE);
        readOnlyReason = Tr("This page is written in UTF-16; UltraPress edits pages in UTF-8 and in the Western charsets.");
    } else if (IsWellFormedUtf8(text)) {
        // UTF-8, or plain ASCII under any name: the bytes are the text. In a
        // file that names another charset, new text is written in ASCII.
        charset = utf8 ? "utf-8" : declared;
        source = text;
        asciiOnly = !utf8;
    } else if (utf8 || western) {
        // One byte a character. Windows-1252 where the file reads back from
        // it byte for byte; Latin-1 - which every byte does - where it has
        // one of the five bytes Windows-1252 leaves undefined.
        charset = utf8 ? "windows-1252" : declared;
        source = CSVDecodeToUtf8(text, Csv::Windows1252);
        encoding = Encoding::Windows1252;
        if (CSVEncodeFromUtf8(source, Csv::Windows1252) != text) {
            source = CSVDecodeToUtf8(text, Csv::Latin1);
            encoding = Encoding::Latin1;
        }
        asciiOnly = true;
    } else {
        charset = declared;
        source = CSVDecodeToUtf8(text, Csv::Latin1);
        readOnlyReason = TrF("This page is written in {0}; UltraPress edits pages in UTF-8 and in the Western charsets.", declared);
    }
    savedSource = source;
    Parse();
}

void HtmlPage::Parse() {
    HTML::Parser parser;
    document = std::make_shared<HTML::Document>(parser.Parse(source));
}

std::string HtmlPage::BaseHref() const {
    if (!document || !document->root) return std::string();
    HTML::Node* base = document->root->FindFirst("base");
    return base ? base->GetAttribute("href") : std::string();
}

HTML::SourceEditOptions HtmlPage::EditOptions() const {
    HTML::SourceEditOptions options;
    options.asciiOnly = asciiOnly;
    // XHTML closes its empty elements.
    const std::string head = Lower(source.substr(0, 512));
    if (EndsWith(Lower(filePath), ".xhtml") || head.find("<?xml") != std::string::npos ||
        Lower(document ? document->doctype : std::string()).find("xhtml") != std::string::npos)
        options.lineBreak = "<br />";
    return options;
}

HTML::SourceText HtmlPage::TextOf(const std::vector<HTML::SourceTextPart>& parts) const {
    return HTML::SourceText(source, parts);
}

bool HtmlPage::Apply(std::vector<HTML::SourceEdit> edits) {
    if (edits.empty() || !CanEdit()) return false;
    std::string changed = source;
    if (!HTML::ApplySourceEdits(changed, std::move(edits)) || changed == source) return false;
    undone.push_back(std::move(source));
    if (undone.size() > kMaxUndo) undone.erase(undone.begin());
    redone.clear();
    source = std::move(changed);
    Parse();
    return true;
}

bool HtmlPage::ChangeText(const std::vector<HTML::SourceTextPart>& parts, const std::string& edited) {
    if (!CanEdit()) return false;
    const HTML::SourceText text(source, parts);
    return Apply(text.EditsFor(edited, EditOptions()));
}

bool HtmlPage::SetTitle(const std::string& title) {
    if (!CanEdit() || !document) return false;
    HTML::Node* head = document->Head();
    HTML::Node* element = head ? head->FindFirst("title") : nullptr;
    if (!element || !element->HasSource()) return false;
    // A title is one line.
    std::string line = title;
    for (char& c : line) if (c == '\n' || c == '\r') c = ' ';
    std::vector<HTML::SourceTextPart> parts;
    for (const auto& child : element->children)
        if (child->IsText()) parts.push_back(HTML::SourceTextPart{child.get(), false});
    if (parts.empty()) {
        // <title></title>: the text goes in behind the start tag.
        if (line.empty()) return false;
        return Apply({HTML::SourceEdit{element->sourceEnd, element->sourceEnd, HTML::EscapeSourceText(line, EditOptions())}});
    }
    return ChangeText(parts, line);
}

bool HtmlPage::Undo() {
    if (undone.empty()) return false;
    redone.push_back(std::move(source));
    source = std::move(undone.back());
    undone.pop_back();
    Parse();
    return true;
}

bool HtmlPage::Redo() {
    if (redone.empty()) return false;
    undone.push_back(std::move(source));
    source = std::move(redone.back());
    redone.pop_back();
    Parse();
    return true;
}

std::vector<uint8_t> HtmlPage::Bytes() const {
    if (!CanEdit()) return fileBytes;
    using Csv = CSVImportOptions::Encoding;
    const std::string text = encoding == Encoding::Utf8 ? source
                             : CSVEncodeFromUtf8(source, encoding == Encoding::Windows1252 ? Csv::Windows1252 : Csv::Latin1);
    return std::vector<uint8_t>(text.begin(), text.end());
}

bool HtmlPage::Save(std::string& error) {
    if (!CanEdit()) {
        error = readOnlyReason;
        return false;
    }
    if (filePath.empty()) {
        error = Tr("The page has no file to be written to.");
        return false;
    }
    // Someone else's change to the file is not overwritten unseen.
    std::error_code ec;
    if (std::filesystem::exists(PathFromUtf8(filePath), ec)) {
        const FileBytesResult onDisk = UltraCanvasFileLoader::LoadFile(filePath, /*autoDecompress=*/false);
        if (onDisk.success && onDisk.bytes != fileBytes) {
            error = Tr("The file was changed by another program since it was opened. Reload the page, then edit it again.");
            return false;
        }
    }
    const std::vector<uint8_t> bytes = Bytes();
    if (!UltraCanvasFileLoader::SaveFile(filePath, bytes, error)) return false;
    fileBytes = bytes;
    savedSource = source;
    return true;
}

} // namespace UltraPress
