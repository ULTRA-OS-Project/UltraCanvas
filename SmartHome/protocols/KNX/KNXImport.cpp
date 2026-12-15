// KNXImport.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "KNXImport.h"
#include "../../../UltraCanvas/include/UltraCanvasPathUtf8.h"
#include "../../../UltraCanvas/include/UltraCanvasZipPackage.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>

namespace UltraCanvas {
namespace SmartHome {

namespace {

std::string Trim(const std::string& text) {
    size_t begin = 0, end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(begin, end - begin);
}

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

bool StartsWith(const std::string& text, const char* prefix) {
    return text.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

// Digits from pos on; false when there are none or too many to be a number here.
bool ReadNumber(const std::string& text, size_t& pos, int& value) {
    const size_t start = pos;
    value = 0;
    while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
        if (pos - start >= 6) return false;
        value = value * 10 + (text[pos] - '0');
        ++pos;
    }
    return pos > start;
}

bool AllDigits(const std::string& text) {
    return !text.empty() && std::all_of(text.begin(), text.end(),
                                        [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

void AppendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

bool IsUtf8(const std::string& text) {
    size_t i = 0;
    while (i < text.size()) {
        const auto c = static_cast<unsigned char>(text[i]);
        size_t follow = 0;
        if (c < 0x80) follow = 0;
        else if ((c & 0xE0) == 0xC0 && c >= 0xC2) follow = 1;
        else if ((c & 0xF0) == 0xE0) follow = 2;
        else if ((c & 0xF8) == 0xF0 && c <= 0xF4) follow = 3;
        else return false;
        if (i + follow >= text.size()) return false;   // cut off at the end
        for (size_t k = 1; k <= follow; ++k) {
            if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) return false;
        }
        i += follow + 1;
    }
    return true;
}

std::string Utf16ToUtf8(const std::string& bytes, size_t start, bool little) {
    std::string out;
    out.reserve(bytes.size() / 2);
    auto unit = [&](size_t at) -> uint32_t {
        const auto a = static_cast<unsigned char>(bytes[at]), b = static_cast<unsigned char>(bytes[at + 1]);
        return little ? (a | (b << 8)) : ((a << 8) | b);
    };
    for (size_t i = start; i + 1 < bytes.size(); i += 2) {
        uint32_t cp = unit(i);
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 3 < bytes.size()) {
            const uint32_t low = unit(i + 2);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        AppendUtf8(out, cp);
    }
    return out;
}

// ===== CSV =====

std::vector<std::vector<std::string>> CsvRows(const std::string& text, char separator) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string cell;
    bool quoted = false, any = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') {
                    cell += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                cell += c;
            }
        } else if (c == '"') {
            quoted = true;
            any = true;
        } else if (c == separator) {
            row.push_back(Trim(cell));
            cell.clear();
            any = true;
        } else if (c == '\n' || c == '\r') {
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
            if (any || !cell.empty()) {
                row.push_back(Trim(cell));
                rows.push_back(std::move(row));
            }
            row.clear();
            cell.clear();
            any = false;
        } else {
            cell += c;
        }
    }
    if (any || !cell.empty()) {
        row.push_back(Trim(cell));
        rows.push_back(std::move(row));
    }
    return rows;
}

char GuessSeparator(const std::string& text) {
    int semicolons = 0, tabs = 0, commas = 0;
    bool quoted = false;
    for (char c : text) {
        if (c == '"') quoted = !quoted;
        else if (!quoted && (c == '\n' || c == '\r')) break;
        else if (!quoted && c == ';') ++semicolons;
        else if (!quoted && c == '\t') ++tabs;
        else if (!quoted && c == ',') ++commas;
    }
    if (semicolons >= tabs && semicolons >= commas && semicolons > 0) return ';';
    if (tabs >= commas && tabs > 0) return '\t';
    return ',';
}

// "1/2/3", "1/515", or a range: "1/-/-", "1/2/-", "1/-".
enum class AddressCell { NotAddress, Full, MainRange, MiddleRange };

AddressCell ParseAddressCell(const std::string& text, KNXGroupAddress& address, int& main, int& middle) {
    std::vector<std::string> parts;
    std::string part;
    for (char c : text) {
        if (c == '/') {
            parts.push_back(part);
            part.clear();
        } else {
            part += c;
        }
    }
    parts.push_back(part);
    if (parts.size() < 2 || parts.size() > 3 || !AllDigits(parts[0])) return AddressCell::NotAddress;
    main = std::stoi(parts[0]);
    if (main > 31) return AddressCell::NotAddress;
    if (parts.size() == 2) {
        if (parts[1] == "-") return AddressCell::MainRange;
        if (!AllDigits(parts[1]) || parts[1].size() > 4) return AddressCell::NotAddress;
        const int sub = std::stoi(parts[1]);
        if (sub > 2047) return AddressCell::NotAddress;
        address = KNXGroupAddress(static_cast<uint16_t>((main << 11) | sub));
        return address.Raw != 0 ? AddressCell::Full : AddressCell::NotAddress;
    }
    if (parts[1] == "-" && parts[2] == "-") return AddressCell::MainRange;
    if (!AllDigits(parts[1]) || parts[1].size() > 1) return AddressCell::NotAddress;
    middle = std::stoi(parts[1]);
    if (middle > 7) return AddressCell::NotAddress;
    if (parts[2] == "-") return AddressCell::MiddleRange;
    if (!AllDigits(parts[2]) || parts[2].size() > 3) return AddressCell::NotAddress;
    const int sub = std::stoi(parts[2]);
    if (sub > 255) return AddressCell::NotAddress;
    address = KNXGroupAddress(static_cast<uint8_t>(main), static_cast<uint8_t>(middle), static_cast<uint8_t>(sub));
    return address.Raw != 0 ? AddressCell::Full : AddressCell::NotAddress;
}

void SetDpt(KNXGroupObject& object, const std::string& text) {
    // ETS lists several when a group address has more than one ("DPST-1-1,
    // DPST-1-2"); the first is the one it is used as.
    int main = 0, sub = -1;
    if (ParseKNXDatapointType(text, main, sub)) {
        object.DptMain = main;
        object.DptSub = sub;
        object.DPT = KNXDatapointTypeFrom(main, sub);
    }
}

// The range names an address is in, filled once every row has been read.
struct RangeNames {
    std::map<int, std::string> main;
    std::map<int, std::string> middle;   // main << 3 | middle

    void Apply(std::vector<KNXGroupObject>& objects) const {
        for (KNXGroupObject& o : objects) {
            if (auto it = main.find(o.Address.Main); it != main.end()) o.MainGroup = it->second;
            if (auto it = middle.find((o.Address.Main << 3) | o.Address.Middle); it != middle.end())
                o.MiddleGroup = it->second;
        }
    }
};

// ===== XML =====

struct XmlTag {
    std::string name;                                        // local name, without a prefix
    std::vector<std::pair<std::string, std::string>> attributes;
    bool end = false;                                        // </name>
    bool empty = false;                                      // <name ... />

    std::string Attr(const char* key) const {
        for (const auto& [k, v] : attributes)
            if (k == key) return v;
        return std::string();
    }
};

std::string LocalName(const std::string& name) {
    const size_t colon = name.find(':');
    return colon == std::string::npos ? name : name.substr(colon + 1);
}

std::string DecodeEntities(const std::string& text) {
    if (text.find('&') == std::string::npos) return text;
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '&') {
            out += text[i];
            continue;
        }
        const size_t semi = text.find(';', i);
        if (semi == std::string::npos || semi - i > 10) {
            out += '&';
            continue;
        }
        const std::string entity = text.substr(i + 1, semi - i - 1);
        if (entity == "amp") out += '&';
        else if (entity == "lt") out += '<';
        else if (entity == "gt") out += '>';
        else if (entity == "quot") out += '"';
        else if (entity == "apos") out += '\'';
        else if (!entity.empty() && entity[0] == '#') {
            uint32_t cp = 0;
            const bool hex = entity.size() > 1 && (entity[1] == 'x' || entity[1] == 'X');
            for (size_t k = hex ? 2 : 1; k < entity.size(); ++k) {
                const char c = entity[k];
                int digit = -1;
                if (c >= '0' && c <= '9') digit = c - '0';
                else if (hex && c >= 'a' && c <= 'f') digit = c - 'a' + 10;
                else if (hex && c >= 'A' && c <= 'F') digit = c - 'A' + 10;
                if (digit < 0 || cp > 0x10FFFF) {
                    cp = 0xFFFD;
                    break;
                }
                cp = cp * (hex ? 16 : 10) + static_cast<uint32_t>(digit);
            }
            AppendUtf8(out, cp > 0x10FFFF ? 0xFFFD : cp);
        } else {
            out += text.substr(i, semi - i + 1);
        }
        i = semi;
    }
    return out;
}

// Tags one after another; text between them, comments, declarations and
// CDATA are passed over - only names and attributes matter here.
class XmlScanner {
public:
    explicit XmlScanner(const std::string& text) : s(text) {}

    bool Next(XmlTag& tag) {
        while (true) {
            pos = s.find('<', pos);
            if (pos == std::string::npos) return false;
            if (s.compare(pos, 4, "<!--") == 0) {
                if (!SkipPast("-->")) return false;
                continue;
            }
            if (s.compare(pos, 9, "<![CDATA[") == 0) {
                if (!SkipPast("]]>")) return false;
                continue;
            }
            if (s.compare(pos, 2, "<?") == 0) {
                if (!SkipPast("?>")) return false;
                continue;
            }
            if (s.compare(pos, 2, "<!") == 0) {
                if (!SkipPast(">")) return false;
                continue;
            }
            break;
        }
        tag = XmlTag{};
        ++pos;
        if (pos < s.size() && s[pos] == '/') {
            tag.end = true;
            ++pos;
        }
        const size_t nameStart = pos;
        while (pos < s.size() && !std::isspace(static_cast<unsigned char>(s[pos])) && s[pos] != '>' &&
               s[pos] != '/')
            ++pos;
        tag.name = LocalName(s.substr(nameStart, pos - nameStart));
        while (pos < s.size()) {
            while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
            if (pos >= s.size()) return false;
            if (s[pos] == '>') {
                ++pos;
                return true;
            }
            if (s[pos] == '/') {
                tag.empty = true;
                ++pos;
                continue;
            }
            const size_t keyStart = pos;
            while (pos < s.size() && s[pos] != '=' && s[pos] != '>' && s[pos] != '/' &&
                   !std::isspace(static_cast<unsigned char>(s[pos])))
                ++pos;
            std::string key = LocalName(s.substr(keyStart, pos - keyStart));
            while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
            if (pos >= s.size() || s[pos] != '=') {
                if (pos == keyStart) ++pos;   // a stray character: step over it
                continue;
            }
            ++pos;
            while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
            if (pos >= s.size() || (s[pos] != '"' && s[pos] != '\'')) return false;
            const char quote = s[pos++];
            const size_t valueEnd = s.find(quote, pos);
            if (valueEnd == std::string::npos) return false;
            tag.attributes.emplace_back(std::move(key), DecodeEntities(s.substr(pos, valueEnd - pos)));
            pos = valueEnd + 1;
        }
        return false;
    }

private:
    bool SkipPast(const char* marker) {
        const size_t at = s.find(marker, pos);
        if (at == std::string::npos) return false;
        pos = at + std::char_traits<char>::length(marker);
        return true;
    }

    const std::string& s;
    size_t pos = 0;
};

bool ReadFile(const std::string& path, std::string& out, std::string& error) {
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) {
        error = "The file cannot be opened: " + path;
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    // A project is tens of megabytes at most; a file of gigabytes is not one.
    if (size < 0 || size > (std::streamoff(1) << 30)) {
        error = "The file is too large to be an ETS export: " + path;
        return false;
    }
    in.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(size));
    if (size > 0 && !in.read(&out[0], size)) {
        error = "The file cannot be read: " + path;
        return false;
    }
    return true;
}

KNXImportResult ParseProject(std::vector<uint8_t> bytes) {
    KNXImportResult result;
    result.Format = "knxproj";
    UCZipPackageReader zip;
    if (!zip.OpenFromMemory(std::move(bytes))) {
        result.Error = "The file is not an ETS project (.knxproj): " + zip.GetLastError();
        return result;
    }
    const std::vector<std::string> names = zip.EntryNames();
    // ETS 4 and 5 keep the project in P-xxxx/0.xml.
    for (const std::string& name : names) {
        if (StartsWith(name, "P-") && name.size() > 6 && name.compare(name.size() - 6, 6, "/0.xml") == 0) {
            std::string xml;
            if (!zip.ReadEntry(name, xml)) {
                result.Error = "The project cannot be read: " + zip.GetLastError();
                return result;
            }
            KNXImportResult parsed = ParseKNXGroupAddressXml(xml);
            parsed.Format = "knxproj";
            return parsed;
        }
    }
    // Later ones in P-xxxx.zip, encrypted when the project has a password.
    for (const std::string& name : names) {
        if (!StartsWith(name, "P-") || name.size() < 6 || name.compare(name.size() - 4, 4, ".zip") != 0) continue;
        std::vector<uint8_t> inner;
        if (!zip.ReadEntry(name, inner)) break;
        UCZipPackageReader project;
        std::string xml;
        if (!project.OpenFromMemory(std::move(inner)) || !project.HasEntry("0.xml") ||
            !project.ReadEntry("0.xml", xml)) {
            result.Error = "The project is protected by a password, which this import cannot open. In ETS, "
                           "export the group addresses (Group Addresses, Export) and import that file instead.";
            return result;
        }
        KNXImportResult parsed = ParseKNXGroupAddressXml(xml);
        parsed.Format = "knxproj";
        return parsed;
    }
    result.Error = "The file is a ZIP archive, but not an ETS project: it holds no P-xxxx project.";
    return result;
}

}  // namespace

// ===== DATAPOINT TYPES =====

bool ParseKNXDatapointType(const std::string& text, int& main, int& sub) {
    const std::string t = Lower(Trim(text));
    size_t pos = 0;
    main = 0;
    sub = -1;
    if (StartsWith(t, "dpst-")) {
        pos = 5;
        if (!ReadNumber(t, pos, main) || pos >= t.size() || t[pos] != '-') return false;
        ++pos;
        if (!ReadNumber(t, pos, sub)) return false;
        return main > 0 && main < 1000;
    }
    if (StartsWith(t, "dpt")) {
        pos = 3;
        while (pos < t.size() && (t[pos] == '-' || t[pos] == ' ' || t[pos] == '_')) ++pos;
    }
    if (!ReadNumber(t, pos, main) || main <= 0 || main >= 1000) return false;
    if (pos < t.size() && (t[pos] == '.' || t[pos] == '-')) {
        ++pos;
        int value = 0;
        if (ReadNumber(t, pos, value)) sub = value;
        else if (pos >= t.size() || t[pos] != 'x') return false;   // "9.xxx": the main type alone
    }
    // A bare number with something after it that is not a description
    // ("12abc") is not a datapoint type.
    if (pos < t.size() && std::isalnum(static_cast<unsigned char>(t[pos])) && t[pos] != 'x') return false;
    return true;
}

KNXDatapointType KNXDatapointTypeFrom(int main, int sub) {
    if (main <= 0 || main > 255) return KNXDatapointType::DPT_Unknown;
    if (main == 232) return KNXDatapointType::DPT_Colour_RGB;
    const int minor = (sub < 0 || sub > 255) ? 0 : sub;
    return static_cast<KNXDatapointType>((main << 8) | minor);
}

std::string KNXDatapointTypeText(int main, int sub) {
    if (main <= 0) return std::string();
    if (sub < 0) return std::to_string(main);
    std::string minor = std::to_string(sub);
    while (minor.size() < 3) minor.insert(minor.begin(), '0');
    return std::to_string(main) + "." + minor;
}

// ===== TEXT =====

std::string KNXTextToUtf8(const std::string& bytes) {
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF)
        return bytes.substr(3);
    if (bytes.size() >= 2) {
        const auto a = static_cast<unsigned char>(bytes[0]), b = static_cast<unsigned char>(bytes[1]);
        if (a == 0xFF && b == 0xFE) return Utf16ToUtf8(bytes, 2, true);
        if (a == 0xFE && b == 0xFF) return Utf16ToUtf8(bytes, 2, false);
        // UTF-16 without a mark: ASCII text with every other byte zero.
        if (bytes.size() >= 4 && a != 0 && b == 0 && bytes[2] != 0 && bytes[3] == 0) return Utf16ToUtf8(bytes, 0, true);
        if (bytes.size() >= 4 && a == 0 && b != 0 && bytes[2] == 0 && bytes[3] != 0) return Utf16ToUtf8(bytes, 0, false);
    }
    if (IsUtf8(bytes)) return bytes;
    static const uint16_t kCp1252[32] = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    std::string out;
    out.reserve(bytes.size() + bytes.size() / 8);
    for (char ch : bytes) {
        const auto c = static_cast<unsigned char>(ch);
        AppendUtf8(out, (c >= 0x80 && c < 0xA0) ? kCp1252[c - 0x80] : c);
    }
    return out;
}

// ===== CSV =====

KNXImportResult ParseKNXGroupAddressCsv(const std::string& bytes) {
    KNXImportResult result;
    result.Format = "csv";
    const std::string text = KNXTextToUtf8(bytes);
    const auto rows = CsvRows(text, GuessSeparator(text));

    // The header, when the export has one: "Group name";"Address";...
    // (1/1 layout) or "Main";"Middle";"Sub";... (3/1 layout, the names in
    // the first three columns and the address numbers - or one Address
    // column - after them).
    int addressCol = -1, nameCol = -1, descriptionCol = -1, dptCol = -1;
    std::vector<int> nameParts, numberParts;
    size_t first = 0;
    for (size_t r = 0; r < rows.size() && r < 5; ++r) {
        bool header = false;
        for (size_t c = 0; c < rows[r].size(); ++c) {
            const std::string cell = Lower(rows[r][c]);
            if (cell == "address" || cell == "group address" || cell == "adresse") addressCol = static_cast<int>(c), header = true;
            else if (cell == "group name" || cell == "name" || cell == "gruppenname") nameCol = static_cast<int>(c), header = true;
            else if (cell == "description" || cell == "beschreibung") descriptionCol = static_cast<int>(c);
            else if (cell == "datapointtype" || cell == "datapoint type" || cell == "dpt" || cell == "dpts" ||
                     cell == "datenpunkttyp")
                dptCol = static_cast<int>(c), header = true;
            else if (cell == "main" || cell == "middle" || cell == "sub" || cell == "hauptgruppe" ||
                     cell == "mittelgruppe" || cell == "untergruppe") {
                header = true;
                (nameParts.size() < 3 ? nameParts : numberParts).push_back(static_cast<int>(c));
            }
        }
        if (header) {
            first = r + 1;
            break;
        }
        addressCol = nameCol = descriptionCol = dptCol = -1;
        nameParts.clear();
        numberParts.clear();
    }

    auto cell = [](const std::vector<std::string>& row, int c) -> std::string {
        return (c >= 0 && static_cast<size_t>(c) < row.size()) ? row[static_cast<size_t>(c)] : std::string();
    };

    RangeNames ranges;
    for (size_t r = first; r < rows.size(); ++r) {
        const auto& row = rows[r];
        KNXGroupAddress address;
        int main = 0, middle = 0;
        AddressCell kind = AddressCell::NotAddress;
        std::string name;
        int at = -1;

        if (addressCol >= 0) {
            kind = ParseAddressCell(cell(row, addressCol), address, main, middle);
            at = addressCol;
        } else if (numberParts.size() == 3) {
            const std::string a = cell(row, numberParts[0]), b = cell(row, numberParts[1]), c = cell(row, numberParts[2]);
            if (AllDigits(a) && AllDigits(b) && AllDigits(c)) kind = ParseAddressCell(a + "/" + b + "/" + c, address, main, middle);
            else if (AllDigits(a) && AllDigits(b)) kind = ParseAddressCell(a + "/" + b + "/-", address, main, middle);
            else if (AllDigits(a)) kind = ParseAddressCell(a + "/-/-", address, main, middle);
        } else {
            // No header: the first cell that is an address.
            for (size_t c = 0; c < row.size() && kind == AddressCell::NotAddress; ++c) {
                kind = ParseAddressCell(row[c], address, main, middle);
                if (kind != AddressCell::NotAddress) at = static_cast<int>(c);
            }
        }
        if (kind == AddressCell::NotAddress) continue;

        if (nameCol >= 0) {
            name = cell(row, nameCol);
        } else if (!nameParts.empty()) {
            for (int c : nameParts)
                if (!cell(row, c).empty()) name = cell(row, c);   // the deepest one given
        } else {
            for (size_t c = 0; c < row.size() && name.empty(); ++c)
                if (static_cast<int>(c) != at) name = row[c];
        }

        if (kind == AddressCell::MainRange) {
            if (!name.empty()) ranges.main[main] = name;
            continue;
        }
        if (kind == AddressCell::MiddleRange) {
            if (!name.empty()) ranges.middle[(main << 3) | middle] = name;
            continue;
        }
        KNXGroupObject object;
        object.Address = address;
        object.Name = name;
        object.Description = cell(row, descriptionCol);
        if (dptCol >= 0) {
            SetDpt(object, cell(row, dptCol));
        } else {
            // A header-less export: a cell that says it is a datapoint type.
            for (const std::string& c : row) {
                const std::string l = Lower(c);
                if (StartsWith(l, "dpt") || StartsWith(l, "dpst")) {
                    SetDpt(object, c);
                    break;
                }
            }
        }
        result.Addresses.push_back(std::move(object));
    }
    ranges.Apply(result.Addresses);
    if (result.Addresses.empty())
        result.Error = "No group addresses in this file. Export them from ETS as CSV or XML (Group Addresses, Export).";
    return result;
}

// ===== XML =====

KNXImportResult ParseKNXGroupAddressXml(const std::string& bytes) {
    KNXImportResult result;
    result.Format = "xml";
    const std::string text = KNXTextToUtf8(bytes);
    XmlScanner scanner(text);
    XmlTag tag;

    std::vector<std::string> ranges;
    struct Space {
        std::string type, name;
    };
    std::vector<Space> spaces;
    struct Function {
        std::string id, name, room, floor;
    };
    Function function;
    bool inFunction = false;
    std::map<std::string, size_t> byId;
    struct Ref {
        std::string address;
        Function function;
    };
    std::vector<Ref> refs;

    while (scanner.Next(tag)) {
        if (tag.end) {
            if (tag.name == "GroupRange" && !ranges.empty()) ranges.pop_back();
            else if ((tag.name == "Space" || tag.name == "BuildingPart") && !spaces.empty()) spaces.pop_back();
            else if (tag.name == "Function") inFunction = false;
            continue;
        }
        if (tag.name == "GroupRange") {
            if (!tag.empty) ranges.push_back(tag.Attr("Name"));
        } else if (tag.name == "GroupAddress") {
            const std::string text = Trim(tag.Attr("Address"));
            KNXGroupAddress address;
            int main = 0, middle = 0;
            if (AllDigits(text) && text.size() <= 5) {
                const int raw = std::stoi(text);
                if (raw <= 0 || raw > 0xFFFF) continue;
                address = KNXGroupAddress(static_cast<uint16_t>(raw));
            } else if (ParseAddressCell(text, address, main, middle) != AddressCell::Full) {
                continue;
            }
            KNXGroupObject object;
            object.Address = address;
            object.Name = tag.Attr("Name");
            object.Description = tag.Attr("Description");
            std::string dpt = tag.Attr("DPTs");
            if (dpt.empty()) dpt = tag.Attr("DatapointType");
            SetDpt(object, dpt);
            if (!ranges.empty()) object.MainGroup = ranges[0];
            if (ranges.size() > 1) object.MiddleGroup = ranges[1];
            if (const std::string id = tag.Attr("Id"); !id.empty()) byId[id] = result.Addresses.size();
            result.Addresses.push_back(std::move(object));
        } else if (tag.name == "Space" || tag.name == "BuildingPart") {
            if (!tag.empty) spaces.push_back({tag.Attr("Type"), tag.Attr("Name")});
        } else if (tag.name == "Function") {
            if (tag.empty) continue;
            inFunction = true;
            function = Function{tag.Attr("Id"), tag.Attr("Name"), "", ""};
            // Its room: the innermost space that is a room of some kind (not
            // the building, a floor or a distribution board).
            for (auto it = spaces.rbegin(); it != spaces.rend(); ++it) {
                if (function.floor.empty() && it->type == "Floor") function.floor = it->name;
                if (function.room.empty() && it->type != "Building" && it->type != "BuildingPart" &&
                    it->type != "Floor" && it->type != "DistributionBoard")
                    function.room = it->name;
            }
        } else if (tag.name == "GroupAddressRef" && inFunction) {
            refs.push_back({tag.Attr("RefId"), function});
        }
    }
    for (const Ref& ref : refs) {
        auto it = byId.find(ref.address);
        if (it == byId.end()) continue;
        KNXGroupObject& object = result.Addresses[it->second];
        if (!object.FunctionId.empty()) continue;   // the first function that names it
        object.FunctionId = ref.function.id;
        object.FunctionName = ref.function.name;
        object.Room = ref.function.room;
        object.Floor = ref.function.floor;
    }
    if (result.Addresses.empty())
        result.Error = "No group addresses in this file. Export them from ETS as CSV or XML (Group Addresses, Export).";
    return result;
}

KNXImportResult ImportKNXGroupAddresses(const std::string& path) {
    KNXImportResult result;
    std::string bytes;
    if (!ReadFile(path, bytes, result.Error)) return result;
    if (bytes.size() >= 4 && bytes.compare(0, 4, "PK\x03\x04") == 0)
        return ParseProject(std::vector<uint8_t>(bytes.begin(), bytes.end()));
    const std::string text = KNXTextToUtf8(bytes);
    const size_t start = text.find_first_not_of(" \t\r\n");
    if (start != std::string::npos && text[start] == '<') return ParseKNXGroupAddressXml(text);
    return ParseKNXGroupAddressCsv(text);
}

}  // namespace SmartHome
}  // namespace UltraCanvas
