// Apps/UltraPress/engine/UltraPressHtmlSite.h
// A website that already exists, as the folder of HTML files it is: opened
// where it lies, walked by its own links, its text changed and written back.
//
// Nothing is imported and nothing is converted. The pages stay the files
// they are - whoever made them, with whatever tool - and an edit rewrites
// only the characters that changed: the markup, the attributes, the
// indentation, the scripts and every byte of text that was not touched are
// in the saved file exactly as they were (HTMLReader/HTMLSourceText.h does
// the mapping from a shown text back onto its source). That is the
// difference to the WordPress importer (UltraPressImport.h), which turns a
// site into UltraPress's own content model.
//
// HtmlSite is the folder: its pages, where a link of one of them leads, and
// the files a page shows (style sheets, pictures). HtmlPage is one file:
// read, parsed, edited, undone, saved. Both are headless; the window on
// them is ui/UltraPressHtmlSiteWindow.h.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "HTMLReader/HTMLDocument.h"
#include "HTMLReader/HTMLSourceText.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraPress {

// Where a link of a page leads.
struct HtmlLinkTarget {
    enum class Kind {
        Page,       // another page of the folder: `page`, and `fragment` when the link names one
        SamePage,   // the page itself: "#top", "" - `fragment`
        File,       // a file of the folder that is no page (a PDF, a picture): `page` is its path
        External,   // an address outside the folder (https:, mailto:, tel:): `url`
        Missing     // inside the folder, but no such file: `page` is the path it names
    };
    Kind kind = Kind::Missing;
    std::string page;       // relative to the site folder, '/' between the parts
    std::string fragment;   // without the '#'
    std::string url;        // the link as written
};

class HtmlSite {
public:
    // Reads the folder: every .html, .htm and .xhtml file in it and below it
    // (hidden folders and node_modules left out). False, with why, when the
    // folder cannot be read or holds no page.
    bool Open(const std::string& directory, std::string& error);
    // Whether a folder holds a page at all - what the start window asks
    // before it opens one.
    static bool HoldsPages(const std::string& directory);
    // Whether a file is a page by its name: .html, .htm or .xhtml.
    static bool IsPageFile(const std::string& filePath);

    const std::string& Directory() const { return directory; }
    // The folder's name: what the window is titled.
    std::string Name() const;
    // The pages, relative to the folder with '/' between the parts, sorted;
    // a folder's index page before its other pages.
    const std::vector<std::string>& Pages() const { return pages; }
    bool HasPage(const std::string& page) const;
    // index.html (index.htm, default.htm ...) of the folder itself, else the
    // first page there is.
    std::string FrontPage() const;
    // The file of a page, absolute, UTF-8.
    std::string FilePath(const std::string& page) const;

    // Where `href`, written in `fromPage`, leads. A path is read against the
    // page's folder - or the site's root when it starts with '/' or the page
    // sets a <base href> (`baseHref`, as written) - and a folder means its
    // index page; "about" finds about.html, as hosts serve it.
    HtmlLinkTarget ResolveLink(const std::string& fromPage, const std::string& href,
                               const std::string& baseHref = std::string()) const;

    // The bytes of a file a page shows - a style sheet, a picture - by the
    // address the page writes: a file of the folder, a data: URL, or, with
    // `fetchRemote` set, an http(s) address fetched once and kept (an
    // address that failed is not asked again). Empty when there is none.
    std::vector<uint8_t> LoadResource(const std::string& fromPage, const std::string& href,
                                      const std::string& baseHref = std::string()) const;
    // Fetches an http(s) address; unset, pages show their local files only.
    std::function<std::vector<uint8_t>(const std::string& url)> fetchRemote;

private:
    // The path `href` names, relative to the folder; false when it leaves it.
    bool LocalPath(const std::string& fromPage, const std::string& href, const std::string& baseHref,
                   std::string& path) const;

    std::string directory;
    std::vector<std::string> pages;
    mutable std::map<std::string, std::vector<uint8_t>> remote;   // url -> bytes (empty: failed)
};

// One page of the site: the file, parsed, and its text edited in the source.
class HtmlPage {
public:
    // Reads and parses the file. False, with why, when it cannot be read.
    bool Load(const std::string& filePath, std::string& error);
    // The same from bytes in memory (`filePath` is where Save writes).
    void LoadBytes(const std::vector<uint8_t>& bytes, const std::string& filePath = std::string());

    const std::string& FilePath() const { return filePath; }
    // The page as parsed from Source(). Every edit, undo and redo parses it
    // again: nodes taken from it before are gone after.
    UltraCanvas::HTML::Document& Document() { return *document; }
    const UltraCanvas::HTML::Document& Document() const { return *document; }
    // The file's text as UTF-8 - what Document() was parsed from and what
    // its nodes' sourceStart / sourceEnd count in.
    const std::string& Source() const { return source; }
    // "utf-8", "windows-1252" ...: what the file's bytes were read as.
    const std::string& Charset() const { return charset; }
    // Whether the file can be written back byte for byte: UTF-8 and the
    // Western single-byte charsets can. One in another charset (Shift_JIS,
    // UTF-16, ISO-8859-2 ...) is shown and walked but not edited;
    // WhyReadOnly() says so.
    bool CanEdit() const { return readOnlyReason.empty(); }
    const std::string& WhyReadOnly() const { return readOnlyReason; }

    std::string Title() const { return document ? document->title : std::string(); }
    // <base href>, as written; empty without one.
    std::string BaseHref() const;

    // A line of the page as a text field edits it: `parts` are the nodes the
    // line shows, in order (HTML::BuiltTextRun::parts of the label clicked).
    UltraCanvas::HTML::SourceText TextOf(const std::vector<UltraCanvas::HTML::SourceTextPart>& parts) const;
    // Rewrites that line to read `edited` - only what differs, in the source
    // - and parses the page again. False when nothing changed or it cannot
    // be edited.
    bool ChangeText(const std::vector<UltraCanvas::HTML::SourceTextPart>& parts, const std::string& edited);
    // The page's <title>. False when the page has none to change.
    bool SetTitle(const std::string& title);

    // Whether the page differs from its file.
    bool IsModified() const { return source != savedSource; }
    bool CanUndo() const { return !undone.empty(); }
    bool CanRedo() const { return !redone.empty(); }
    bool Undo();
    bool Redo();

    // The bytes Save writes: Source() in the file's own charset.
    std::vector<uint8_t> Bytes() const;
    // Writes the file (beside it first, then moved into place). Refused,
    // with why, when the file was changed by something else since it was
    // read - reload it, or the other change would be lost.
    bool Save(std::string& error);

private:
    enum class Encoding { Utf8, Windows1252, Latin1 };
    void Parse();
    bool Apply(std::vector<UltraCanvas::HTML::SourceEdit> edits);
    UltraCanvas::HTML::SourceEditOptions EditOptions() const;

    std::string filePath;
    std::vector<uint8_t> fileBytes;          // as read, or as last saved
    std::string source, savedSource;
    std::string charset;
    Encoding encoding = Encoding::Utf8;
    bool asciiOnly = false;                  // new text is written as ASCII with &#N; references
    std::string readOnlyReason;
    std::shared_ptr<UltraCanvas::HTML::Document> document = std::make_shared<UltraCanvas::HTML::Document>();
    std::vector<std::string> undone, redone; // sources before each edit / after each undo
};

} // namespace UltraPress
