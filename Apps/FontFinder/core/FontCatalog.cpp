// Apps/FontFinder/core/FontCatalog.cpp
// See FontCatalog.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontCatalog.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <set>

namespace FontFinder {

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace {

std::vector<std::string> Strings(const JSONValue& value) {
    std::vector<std::string> out;
    if (!value.IsArray()) return out;
    for (const JSONValue& item : value.GetElements())
        if (item.IsString() && !item.GetString().empty()) out.push_back(item.GetString());
    return out;
}

// The file name the mirror stores something under: the hex before the extension.
std::string StemOf(const std::string& path) {
    const size_t slash = path.rfind('/');
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = name.find('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

// A name to install a file under: one plain file name, no folders, no
// characters a file system refuses. UltraCanvasUserFonts checks it again.
bool IsPlainFileName(const std::string& name) {
    if (name.empty() || name.size() > 200 || name.front() == '.' || name.front() == ' ') return false;
    for (unsigned char c : name)
        if (c < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' ||
            c == '>' || c == '|')
            return false;
    return true;
}

bool ParseFile(const JSONValue& v, FontFileEntry& file) {
    if (!v.IsObject()) return false;
    file.name = v.Get("name").GetString();
    file.style = v.Get("style").GetString("normal");
    file.weight = static_cast<int>(std::clamp<int64_t>(v.Get("weight").GetInteger(400), 1, 1000));
    file.fullName = v.Get("fullName").GetString();
    file.postScriptName = v.Get("postScriptName").GetString();
    file.outlines = v.Get("outlines").GetString();
    file.path = v.Get("path").GetString();
    file.sha256 = v.Get("sha256").GetString();
    file.size = std::max<int64_t>(0, v.Get("size").GetInteger(0));
    file.upstreamUrl = v.Get("upstreamUrl").GetString();
    return IsPlainFileName(file.name) && IsSha256Hex(file.sha256) && IsMirrorPathOf(file.path, file.sha256) &&
           file.path.rfind("files/", 0) == 0;
}

bool ParseFamily(const JSONValue& v, FontFamilyEntry& family) {
    if (!v.IsObject()) return false;
    family.id = v.Get("id").GetString();
    family.name = v.Get("name").GetString();
    if (family.id.empty() || family.name.empty()) return false;
    family.categories = Strings(v.Get("category"));
    family.designers = Strings(v.Get("designers"));
    family.license = v.Get("license").GetString();
    family.dateAdded = v.Get("dateAdded").GetString();
    family.subsets = Strings(v.Get("subsets"));
    family.primaryScript = v.Get("primaryScript").GetString();
    family.variable = v.Get("variable").GetBoolean(false);
    family.description = v.Get("description").GetString();
    family.repository = v.Get("repository").GetString();
    family.upstream = v.Get("upstream").GetString();
    family.size = std::max<int64_t>(0, v.Get("size").GetInteger(0));

    for (const JSONValue& a : v.Get("axes").GetElements()) {
        FontAxis axis;
        axis.tag = a.Get("tag").GetString();
        axis.min = a.Get("min").GetNumber(0);
        axis.max = a.Get("max").GetNumber(0);
        if (!axis.tag.empty()) family.axes.push_back(axis);
    }

    // The licence text has to come with the fonts: a family without one,
    // or with one stored anywhere but under its hash, is left out.
    for (const JSONValue& l : v.Get("licenseFiles").GetElements()) {
        FontLicenseFile license;
        license.name = l.Get("name").GetString();
        license.path = l.Get("path").GetString();
        license.sha256 = l.Get("sha256").GetString();
        if (!IsSha256Hex(license.sha256) || !IsMirrorPathOf(license.path, license.sha256) ||
            license.path.rfind("licenses/", 0) != 0)
            return false;
        family.licenseFiles.push_back(license);
    }
    if (family.licenseFiles.empty()) return false;

    const JSONValue& p = v.Get("preview");
    if (p.IsObject()) {
        family.preview.path = p.Get("path").GetString();
        family.preview.sha256 = StemOf(family.preview.path);
        family.preview.text = p.Get("text").GetString();
        family.preview.width = static_cast<int>(std::clamp<int64_t>(p.Get("width").GetInteger(0), 0, 4096));
        family.preview.height = static_cast<int>(std::clamp<int64_t>(p.Get("height").GetInteger(0), 0, 1024));
        // A preview is a nicety: a wrong one is dropped, the family stays.
        family.preview.present = IsSha256Hex(family.preview.sha256) &&
                                 IsMirrorPathOf(family.preview.path, family.preview.sha256) &&
                                 family.preview.path.rfind("previews/", 0) == 0 && family.preview.width > 0 &&
                                 family.preview.height > 0;
    }

    std::set<std::string> names;
    for (const JSONValue& f : v.Get("files").GetElements()) {
        FontFileEntry file;
        if (!ParseFile(f, file)) return false;
        // Two files under one name would install over each other.
        if (!names.insert(file.name).second) return false;
        family.files.push_back(file);
    }
    return !family.files.empty();
}

} // namespace

bool IsSha256Hex(const std::string& text) {
    if (text.size() != 64) return false;
    return std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool IsMirrorPathOf(const std::string& path, const std::string& sha256) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos ||
        path.find(':') != std::string::npos)
        return false;
    if (path.rfind("files/", 0) != 0 && path.rfind("licenses/", 0) != 0 && path.rfind("previews/", 0) != 0)
        return false;
    size_t start = 0;
    while (start <= path.size()) {
        const size_t end = path.find('/', start);
        const std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    const std::string stem = StemOf(path);
    if (stem != sha256) return false;
    // At most one extension, of letters and digits.
    const size_t slash = path.rfind('/');
    const std::string name = path.substr(slash + 1);
    const std::string extension = name.size() > 64 ? name.substr(64) : std::string();
    if (!extension.empty()) {
        if (extension.front() != '.' || extension.size() > 6) return false;
        for (size_t i = 1; i < extension.size(); ++i)
            if (!std::isalnum(static_cast<unsigned char>(extension[i]))) return false;
    }
    return true;
}

bool FontFamilyEntry::HasCategory(const std::string& category) const {
    return std::find(categories.begin(), categories.end(), category) != categories.end();
}

bool FontFamilyEntry::HasSubset(const std::string& subset) const {
    return std::find(subsets.begin(), subsets.end(), subset) != subsets.end();
}

const FontFileEntry* FontFamilyEntry::RegularFile() const {
    const FontFileEntry* best = nullptr;
    int bestScore = 0;
    for (const FontFileEntry& file : files) {
        const int score = std::abs(file.weight - 400) + (file.Italic() ? 1000 : 0);
        if (!best || score < bestScore) {
            best = &file;
            bestScore = score;
        }
    }
    return best;
}

std::vector<int> FontFamilyEntry::Weights() const {
    std::set<int> weights;
    for (const FontAxis& axis : axes) {
        if (axis.tag != "wght") continue;
        for (int w = 100; w <= 900; w += 100)
            if (w >= axis.min - 0.5 && w <= axis.max + 0.5) weights.insert(w);
    }
    for (const FontFileEntry& file : files)
        if (!variable || weights.empty()) weights.insert(file.weight);
    return {weights.begin(), weights.end()};
}

bool FontFamilyEntry::HasItalic() const {
    for (const FontFileEntry& file : files)
        if (file.Italic()) return true;
    for (const FontAxis& axis : axes)
        if (axis.tag == "ital" || axis.tag == "slnt") return true;
    return false;
}

const FontFamilyEntry* FontCatalog::Find(const std::string& id) const {
    for (const FontFamilyEntry& family : families)
        if (family.id == id) return &family;
    return nullptr;
}

bool ParseFontCatalog(const std::string& bytes, FontCatalog& out, std::string& error) {
    out = FontCatalog{};
    error.clear();
    UltraCanvas::JSONParseResult parse;
    const JSONValue root = UltraCanvas::JSON::Parse(bytes, &parse);
    if (!parse.success || !root.IsObject() || root.Get("format").GetString() != "ultraos-font-catalog") {
        error = Tr("The font list from the server could not be read.");
        return false;
    }
    const int64_t schema = root.Get("schemaVersion").GetInteger(0);
    if (schema < 1) {
        error = Tr("The font list from the server could not be read.");
        return false;
    }
    if (schema > kCatalogSchemaVersion) {
        error = Tr("The font list needs a newer FontFinder. Update FontFinder to see it.");
        return false;
    }
    out.schemaVersion = static_cast<int>(schema);
    out.generatedAt = root.Get("generatedAt").GetString();
    out.previewScale = static_cast<int>(std::clamp<int64_t>(root.Get("previewScale").GetInteger(2), 1, 4));

    std::set<std::string> ids;
    for (const JSONValue& v : root.Get("families").GetElements()) {
        FontFamilyEntry family;
        if (!ParseFamily(v, family) || !ids.insert(family.id).second) {
            ++out.skippedFamilies;
            continue;
        }
        out.families.push_back(std::move(family));
    }
    return true;
}

} // namespace FontFinder
