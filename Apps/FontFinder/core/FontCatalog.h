// Apps/FontFinder/core/FontCatalog.h
// The font mirror's catalogue (Server/FontMirror/README.md, schema 1) as
// FontFinder reads it: every family with its files, licences and preview.
// Parsing checks what FontFinder relies on - every path inside the mirror
// names the SHA-256 it is stored under, and nothing in it leaves the
// mirror's folder - and leaves out a family that breaks that rather than
// the whole catalogue. A catalogue newer than this FontFinder understands is
// refused as a whole.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace FontFinder {

// The schema this FontFinder reads; a catalogue with a higher one is refused.
constexpr int kCatalogSchemaVersion = 1;

struct FontAxis {
    std::string tag;     // "wght", "wdth", "opsz", "ital", ...
    double min = 0;
    double max = 0;
};

struct FontLicenseFile {
    std::string name;     // OFL.txt, LICENSE.txt, NOTICE, ...
    std::string path;     // licenses/<sha256>.txt
    std::string sha256;
};

struct FontPreview {
    bool present = false;
    std::string path;     // previews/<sha256>.png
    std::string sha256;   // read from the path
    std::string text;     // what the strip shows
    int width = 0;        // logical pixels
    int height = 0;
};

struct FontFileEntry {
    std::string name;            // the name to install it under
    std::string style;           // "normal" or "italic"
    int weight = 400;
    std::string fullName;        // "Playfair Display Bold Italic"
    std::string postScriptName;
    std::string outlines;        // "TrueType" or "OpenType"
    std::string path;            // files/ab/<sha256>.ttf
    std::string sha256;
    int64_t size = 0;
    std::string upstreamUrl;

    bool Italic() const { return style == "italic"; }
};

struct FontFamilyEntry {
    std::string id;
    std::string name;
    std::vector<std::string> categories;   // serif, sans-serif, display, handwriting, monospace
    std::vector<std::string> designers;
    std::string license;                   // OFL-1.1, Apache-2.0, UFL-1.0
    std::vector<FontLicenseFile> licenseFiles;
    std::string dateAdded;                 // YYYY-MM-DD
    std::vector<std::string> subsets;      // latin, cyrillic, thai, ...
    std::string primaryScript;
    bool variable = false;
    std::vector<FontAxis> axes;
    std::string description;
    FontPreview preview;
    std::string repository;
    std::string upstream;
    int64_t size = 0;                      // all its files together
    std::vector<FontFileEntry> files;

    bool HasCategory(const std::string& category) const;
    bool HasSubset(const std::string& subset) const;
    // The file a sample is drawn from: upright at the regular weight, or the
    // nearest to it.
    const FontFileEntry* RegularFile() const;
    // The family's weights, light to heavy, each once (a variable font's
    // range comes from its wght axis).
    std::vector<int> Weights() const;
    bool HasItalic() const;
};

struct FontCatalog {
    int schemaVersion = 0;
    std::string generatedAt;
    int previewScale = 2;
    std::vector<FontFamilyEntry> families;   // sorted by name, as the mirror writes them
    int skippedFamilies = 0;                 // left out by the checks above

    const FontFamilyEntry* Find(const std::string& id) const;
};

// The catalogue from catalog.json's bytes. false, with a sentence a person
// reads in `error`, when it is not a font catalogue or one too new for this
// FontFinder.
bool ParseFontCatalog(const std::string& bytes, FontCatalog& out, std::string& error);

// A path inside the mirror the catalogue may name: relative, forward
// slashes, under files/, licenses/ or previews/, no "." or ".." parts, and
// its file name the 64 lower-case hex digits of `sha256` (with an
// extension). Everything FontFinder downloads goes through this check.
bool IsMirrorPathOf(const std::string& path, const std::string& sha256);

// A 64-digit lower-case hex SHA-256.
bool IsSha256Hex(const std::string& text);

} // namespace FontFinder
