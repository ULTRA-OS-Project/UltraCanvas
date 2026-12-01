// core/UltraLocalisation/UltraLocalisation.cpp
// See UltraLocalisation/UltraLocalisation.h. The catalogue files are read
// with the vendored yyjson engine directly, as UltraWin's QMP client does,
// so the archive stands without the core; the format is the one
// UltraCanvasLocalisationProposal.md §4 shows.
// Version: 1.4.0 - FormatMonthYear / FormatMonthDay: the medium date without its day or its year
// Version: 1.3.0 - the operating system's formats (GetLocaleInfoEx, CFLocale, nl_langinfo_l, Intl) or CLDR's for
//                  the language; FormatInteger, FormatPercent, FormatFileSize, FormatDate / Time / DateTime
// Version: 1.2.0 - DecimalSeparator, GroupSeparator, FormatNumber, ParseNumber (CLDR symbols); TrF's double in them
// Version: 1.1.0 - the plural rules of Breton, Scottish Gaelic, Manx, Cornish, Tachelhit, Tamazight, Filipino, Colognian, the Sami languages, Hebrew's many, pt-PT
// Version: 1.0.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8 / GetEnvUtf8 / OpenFileUtf8

#include <yyjson.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <locale>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <unordered_map>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <cstring>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <cstdlib>
#elif defined(__unix__) && !defined(__ANDROID__) && !defined(_WIN32)
#include <cstdlib>
#include <langinfo.h>
#include <locale.h>
#endif

namespace UltraCanvas {

namespace {

namespace fs = std::filesystem;

// ===== TAGS =====

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// "de_AT" and "de-at" -> "de-AT"; a four-letter script in title case.
std::string CanonicalTag(const std::string& raw) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : raw) {
        if (c == '-' || c == '_') { parts.push_back(current); current.clear(); }
        else current += c;
    }
    parts.push_back(current);
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        std::string p = Lower(parts[i]);
        if (p.empty()) continue;
        if (i > 0 && p.size() == 4 && std::isalpha(static_cast<unsigned char>(p[0])))
            p[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(p[0])));
        else if (i > 0 && (p.size() == 2 || (p.size() == 3 && std::isdigit(static_cast<unsigned char>(p[0])))))
            for (char& c : p) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (!out.empty()) out += '-';
        out += p;
    }
    return out;
}

// "zh-Hant-TW" -> {"zh-Hant-TW", "zh-Hant", "zh"}
std::vector<std::string> FallbackWalk(const std::string& tag) {
    std::vector<std::string> walk;
    std::string t = CanonicalTag(tag);
    while (!t.empty()) {
        walk.push_back(t);
        const size_t dash = t.rfind('-');
        if (dash == std::string::npos) break;
        t.erase(dash);
    }
    return walk;
}

std::string TrimSlash(std::string s) {
    while (!s.empty() && (s.back() == '/' || s.back() == '\\')) s.pop_back();
    return s;
}

std::string ReadWholeFile(const fs::path& path, bool& found) {
    found = false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    found = true;
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// ===== THE STATE =====

struct Layer {
    LocalisationOrigin origin = LocalisationOrigin::Source;
    std::string name;                                                        // "UltraMail", "Video", "Standard"
    std::unordered_map<std::string, std::string> entries;
    std::unordered_map<std::string, std::map<std::string, std::string>> plurals;
};

struct State {
    std::shared_mutex mutex;
    std::string shipped;          // media/locale, no trailing separator
    std::string settings;         // the UltraCanvas settings folder
    std::string languageOverride;
    std::string language = "en";
    std::string application;
    std::vector<std::string> basesSet;        // UseBaseSets
    bool basesGiven = false;
    std::vector<std::string> libraries;       // AddSet
    std::vector<Layer> layers;                // lookup order
    struct Handler { int id; UltraLocalisation::ChangeHandler fn; };
    std::vector<Handler> handlers;
    int nextHandler = 1;
};

State& S() {
    static State state;
    return state;
}

// Every file of a set for a language, most specific first, the settings
// folder before the shipped tree for each tag.
std::vector<std::string> SetFiles(const State& st, const std::string& language, const std::string& set, bool base) {
    std::vector<std::string> files;
    for (const std::string& tag : FallbackWalk(language)) {
        for (const std::string& root : {st.settings.empty() ? std::string() : st.settings + "/locale", st.shipped}) {
            if (root.empty()) continue;
            std::string path = root + "/" + tag + "/";
            if (base) path += "base/";
            path += set + ".json";
            files.push_back(path);
        }
    }
    return files;
}

// Adds a catalogue's entries to a layer where the layer has none yet, so
// the more specific file, loaded first, wins.
void Merge(Layer& layer, const LocalisationCatalogue& catalogue) {
    for (const auto& [key, text] : catalogue.entries) layer.entries.emplace(key, text);
    for (const auto& [key, forms] : catalogue.plurals) layer.plurals.emplace(key, forms);
}

bool LoadLayer(const State& st, const std::string& language, const std::string& set, bool base,
               LocalisationOrigin origin, Layer& layer, std::vector<std::string>* basesOut) {
    layer.origin = origin;
    layer.name = set;
    bool any = false;
    for (const std::string& path : SetFiles(st, language, set, base)) {
        LocalisationCatalogue catalogue;
        std::string error;
        if (!UltraLocalisation::ReadCatalogue(path, catalogue, error)) continue;
        any = true;
        Merge(layer, catalogue);
        if (basesOut && basesOut->empty() && !catalogue.bases.empty()) *basesOut = catalogue.bases;
    }
    return any;
}

// The "@bases" of the application's catalogue, from the source catalogue
// (en) when the language's own has none.
std::vector<std::string> BasesFromCatalogue(const State& st, const std::string& language, const std::string& application) {
    std::vector<std::string> bases;
    for (const std::string& lang : {language, std::string("en")}) {
        for (const std::string& path : SetFiles(st, lang, application, false)) {
            LocalisationCatalogue catalogue;
            std::string error;
            if (UltraLocalisation::ReadCatalogue(path, catalogue, error) && !catalogue.bases.empty()) return catalogue.bases;
        }
    }
    return bases;
}

const Layer* FindLayer(const State& st, std::string_view key, const std::string** text) {
    for (const Layer& layer : st.layers) {
        auto it = layer.entries.find(std::string(key));
        if (it != layer.entries.end()) { if (text) *text = &it->second; return &layer; }
    }
    return nullptr;
}

std::string ReplaceAll(std::string text, std::string_view what, std::string_view with) {
    size_t pos = 0;
    while ((pos = text.find(what, pos)) != std::string::npos) {
        text.replace(pos, what.size(), with);
        pos += with.size();
    }
    return text;
}

// ===== JSON =====

std::string JsonString(yyjson_val* v) {
    return yyjson_is_str(v) ? std::string(yyjson_get_str(v), yyjson_get_len(v)) : std::string();
}

void JsonEscape(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); out += buf; }
                else out += static_cast<char>(c);
        }
    }
    out += '"';
}

}  // namespace

// ===== THE CATALOGUE =====

bool LocalisationCatalogue::Parse(const std::string& text, LocalisationCatalogue& out, std::string& error) {
    yyjson_read_err err;
    yyjson_doc* doc = yyjson_read_opts(const_cast<char*>(text.data()), text.size(), 0, nullptr, &err);
    if (!doc) { error = err.msg ? err.msg : "not JSON"; return false; }
    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!yyjson_is_obj(root)) { yyjson_doc_free(doc); error = "a catalogue is a JSON object"; return false; }
    LocalisationCatalogue result;
    yyjson_obj_iter iter;
    yyjson_obj_iter_init(root, &iter);
    yyjson_val* keyVal;
    while ((keyVal = yyjson_obj_iter_next(&iter))) {
        const std::string key = JsonString(keyVal);
        yyjson_val* val = yyjson_obj_iter_get_val(keyVal);
        if (!key.empty() && key[0] == '@') {
            if (key == "@language") result.language = JsonString(val);
            else if (key == "@name") result.nativeName = JsonString(val);
            else if (key == "@source-language") result.sourceLanguage = JsonString(val);
            else if (key == "@translated-by") result.translatedBy = JsonString(val);
            else if ((key == "@bases" || key == "@inherited") && yyjson_is_arr(val)) {
                std::vector<std::string>& list = key == "@bases" ? result.bases : result.inherited;
                yyjson_arr_iter ai;
                yyjson_arr_iter_init(val, &ai);
                yyjson_val* item;
                while ((item = yyjson_arr_iter_next(&ai))) {
                    const std::string s = JsonString(item);
                    if (!s.empty()) list.push_back(s);
                }
            }
            continue;
        }
        if (yyjson_is_str(val)) {
            result.entries[key] = JsonString(val);
        } else if (yyjson_is_obj(val)) {
            std::map<std::string, std::string> forms;
            yyjson_obj_iter fi;
            yyjson_obj_iter_init(val, &fi);
            yyjson_val* formKey;
            while ((formKey = yyjson_obj_iter_next(&fi))) {
                yyjson_val* formVal = yyjson_obj_iter_get_val(formKey);
                if (yyjson_is_str(formVal)) forms[JsonString(formKey)] = JsonString(formVal);
            }
            if (!forms.empty()) result.plurals[key] = std::move(forms);
        }
    }
    yyjson_doc_free(doc);
    out = std::move(result);
    error.clear();
    return true;
}

std::string LocalisationCatalogue::Serialize() const {
    std::string out = "{\n";
    bool first = true;
    auto line = [&](const std::string& key, const std::string& valueJson) {
        if (!first) out += ",\n";
        first = false;
        out += "  ";
        JsonEscape(out, key);
        out += ": ";
        out += valueJson;
    };
    auto quoted = [](const std::string& s) { std::string q; JsonEscape(q, s); return q; };
    auto list = [&](const std::vector<std::string>& items) {
        std::string a = "[";
        for (size_t i = 0; i < items.size(); ++i) { if (i) a += ", "; a += quoted(items[i]); }
        return a + "]";
    };
    if (!language.empty()) line("@language", quoted(language));
    if (!nativeName.empty()) line("@name", quoted(nativeName));
    if (!sourceLanguage.empty()) line("@source-language", quoted(sourceLanguage));
    if (!translatedBy.empty()) line("@translated-by", quoted(translatedBy));
    if (!bases.empty()) line("@bases", list(bases));
    if (!inherited.empty()) line("@inherited", list(inherited));
    // Entries and plurals in one key order
    std::map<std::string, int> keys;
    for (const auto& e : entries) keys[e.first] = 0;
    for (const auto& p : plurals) keys[p.first] = 1;
    for (const auto& [key, kind] : keys) {
        if (kind == 0) {
            line(key, quoted(entries.at(key)));
        } else {
            std::string obj = "{ ";
            bool firstForm = true;
            for (const auto& [category, form] : plurals.at(key)) {
                if (!firstForm) obj += ", ";
                firstForm = false;
                obj += quoted(category) + ": " + quoted(form);
            }
            line(key, obj + " }");
        }
    }
    out += "\n}\n";
    return out;
}

// ===== LANGUAGE.CONF =====

LanguageSettings LanguageSettings::Parse(const std::string& text) {
    LanguageSettings s;
    std::string line;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] != '\n') { line += text[i]; continue; }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t eq = line.find('=');
        if (eq != std::string::npos) {
            const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
            if (key == "language" && !value.empty()) s.language = value == "system" ? value : CanonicalTag(value);
            else if (key == "translator") s.translator = value;
            else if (key == "formats" && (value == "system" || value == "language")) s.formats = value;
        }
        line.clear();
    }
    return s;
}

std::string LanguageSettings::Serialize() const {
    std::string out = "language=" + (language.empty() ? std::string("system") : language) + "\n";
    if (!translator.empty()) out += "translator=" + translator + "\n";
    if (formats == "language") out += "formats=language\n";
    return out;
}

std::string LanguageSettings::FilePath(const std::string& settingsFolder) {
    if (settingsFolder.empty()) return {};
    return TrimSlash(settingsFolder) + "/Language.conf";
}

LanguageSettings LanguageSettings::Load(const std::string& settingsFolder) {
    const std::string path = FilePath(settingsFolder);
    if (path.empty()) return {};
    bool found = false;
    const std::string text = ReadWholeFile(PathFromUtf8(path), found);
    return found ? Parse(text) : LanguageSettings{};
}

bool LanguageSettings::Save(const std::string& settingsFolder) const {
    const std::string path = FilePath(settingsFolder);
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(PathFromUtf8(settingsFolder), ec);
    const std::string temp = path + ".tmp";
    {
        std::ofstream out(PathFromUtf8(temp), std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << Serialize();
        if (!out) return false;
    }
    fs::rename(PathFromUtf8(temp), PathFromUtf8(path), ec);
    if (ec) { fs::remove(PathFromUtf8(temp), ec); return false; }
    return true;
}

// ===== THE MODULE =====

void UltraLocalisation::SetFolders(const std::string& shippedLocaleDir, const std::string& settingsFolder) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    st.shipped = TrimSlash(shippedLocaleDir);
    st.settings = TrimSlash(settingsFolder);
}

std::string UltraLocalisation::ShippedFolder() { State& st = S(); std::shared_lock lock(st.mutex); return st.shipped; }
std::string UltraLocalisation::SettingsFolder() { State& st = S(); std::shared_lock lock(st.mutex); return st.settings; }

void UltraLocalisation::SetLanguageOverride(const std::string& language) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    st.languageOverride = language.empty() ? std::string() : CanonicalTag(language);
}

std::vector<std::string> UltraLocalisation::AvailableLanguages() {
    State& st = S();
    std::vector<std::string> roots;
    {
        std::shared_lock lock(st.mutex);
        if (!st.settings.empty()) roots.push_back(st.settings + "/locale");
        if (!st.shipped.empty()) roots.push_back(st.shipped);
    }
    std::vector<std::string> languages = {"en"};
    for (const std::string& root : roots) {
        std::error_code ec;
        for (const fs::directory_entry& entry : fs::directory_iterator(PathFromUtf8(root), ec)) {
            if (!entry.is_directory(ec)) continue;
            bool any = false;
            for (const fs::directory_entry& file : fs::recursive_directory_iterator(entry.path(), ec)) {
                if (file.is_regular_file(ec) && file.path().extension() == ".json") { any = true; break; }
            }
            if (!any) continue;
            const std::string tag = CanonicalTag(PathToUtf8(entry.path().filename()));
            if (!tag.empty() && std::find(languages.begin(), languages.end(), tag) == languages.end()) languages.push_back(tag);
        }
    }
    std::sort(languages.begin(), languages.end());
    return languages;
}

std::string UltraLocalisation::NativeName(const std::string& language) {
    State& st = S();
    std::vector<std::string> files;
    {
        std::shared_lock lock(st.mutex);
        files = SetFiles(st, language, "Standard", false);
    }
    for (const std::string& path : files) {
        LocalisationCatalogue catalogue;
        std::string error;
        if (ReadCatalogue(path, catalogue, error) && !catalogue.nativeName.empty()) return catalogue.nativeName;
    }
    return CanonicalTag(language);
}

std::string UltraLocalisation::ChooseLanguage(const std::vector<std::string>& systemLanguages) {
    State& st = S();
    std::string override, settings;
    {
        std::shared_lock lock(st.mutex);
        override = st.languageOverride;
        settings = st.settings;
    }
    if (!override.empty()) return override;
    const std::string env = GetEnvUtf8("ULTRACANVAS_LANG");
    if (!env.empty()) return CanonicalTag(env);
    const LanguageSettings conf = LanguageSettings::Load(settings);
    if (!conf.language.empty() && conf.language != "system") return conf.language;
    const std::vector<std::string> available = AvailableLanguages();
    for (const std::string& wanted : systemLanguages) {
        for (const std::string& tag : FallbackWalk(wanted)) {
            if (std::find(available.begin(), available.end(), tag) != available.end()) return tag;
        }
    }
    return "en";
}

bool UltraLocalisation::Initialize(const std::string& application, const std::vector<std::string>& systemLanguages) {
    // Numbers, dates and times: the regional settings, or the language's.
    std::string settings;
    { State& st = S(); std::shared_lock lock(st.mutex); settings = st.settings; }
    std::string formats = GetEnvUtf8("ULTRACANVAS_FORMATS");
    if (formats != "system" && formats != "language") formats = LanguageSettings::Load(settings).formats;
    SetFormatSource(formats == "language" ? FormatSource::Language : FormatSource::System);
    return Load(ChooseLanguage(systemLanguages), application);
}

bool UltraLocalisation::Load(const std::string& language, const std::string& application) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    const std::string tag = CanonicalTag(language.empty() ? std::string("en") : language);
    st.language = tag;
    st.application = application;
    st.layers.clear();
    const bool english = Lower(tag) == "en";
    bool any = false;
    std::vector<std::string> bases = st.basesGiven ? st.basesSet : BasesFromCatalogue(st, tag, application);
    if (english) {
        // The source is the text; only the bases are worth knowing
        st.basesSet = bases;
        return true;
    }
    if (!application.empty()) {
        Layer layer;
        if (LoadLayer(st, tag, application, false, LocalisationOrigin::Application, layer, nullptr)) any = true;
        st.layers.push_back(std::move(layer));
    }
    for (const std::string& library : st.libraries) {
        Layer layer;
        if (LoadLayer(st, tag, library, false, LocalisationOrigin::Library, layer, nullptr)) any = true;
        st.layers.push_back(std::move(layer));
    }
    for (const std::string& base : bases) {
        Layer layer;
        if (LoadLayer(st, tag, base, true, LocalisationOrigin::Base, layer, nullptr)) any = true;
        st.layers.push_back(std::move(layer));
    }
    {
        Layer layer;
        if (LoadLayer(st, tag, "Standard", false, LocalisationOrigin::Standard, layer, nullptr)) any = true;
        st.layers.push_back(std::move(layer));
    }
    if (!st.basesGiven) st.basesSet = bases;
    return any;
}

bool UltraLocalisation::SetLanguage(const std::string& language) {
    State& st = S();
    std::string application;
    { std::shared_lock lock(st.mutex); application = st.application; }
    const bool ok = Load(language, application);
    std::vector<State::Handler> handlers;
    std::string current;
    { std::shared_lock lock(st.mutex); handlers = st.handlers; current = st.language; }
    for (const State::Handler& h : handlers) if (h.fn) h.fn(current);
    return ok;
}

std::string UltraLocalisation::CurrentLanguage() { State& st = S(); std::shared_lock lock(st.mutex); return st.language; }
std::string UltraLocalisation::CurrentApplication() { State& st = S(); std::shared_lock lock(st.mutex); return st.application; }

int UltraLocalisation::AddChangeHandler(ChangeHandler handler) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    const int id = st.nextHandler++;
    st.handlers.push_back({id, std::move(handler)});
    return id;
}

void UltraLocalisation::RemoveChangeHandler(int id) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    for (auto it = st.handlers.begin(); it != st.handlers.end(); ++it) {
        if (it->id == id) { st.handlers.erase(it); return; }
    }
}

void UltraLocalisation::UseBaseSets(const std::vector<std::string>& bases) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    st.basesSet = bases;
    st.basesGiven = true;
}

std::vector<std::string> UltraLocalisation::BaseSets() { State& st = S(); std::shared_lock lock(st.mutex); return st.basesSet; }

void UltraLocalisation::AddSet(const std::string& name) {
    State& st = S();
    std::unique_lock lock(st.mutex);
    if (!name.empty() && std::find(st.libraries.begin(), st.libraries.end(), name) == st.libraries.end())
        st.libraries.push_back(name);
}

std::vector<std::string> UltraLocalisation::LibrarySets() { State& st = S(); std::shared_lock lock(st.mutex); return st.libraries; }

LocalisationOrigin UltraLocalisation::OriginOf(std::string_view source) {
    State& st = S();
    std::shared_lock lock(st.mutex);
    const Layer* layer = FindLayer(st, source, nullptr);
    if (!layer) {
        for (const Layer& l : st.layers) if (l.plurals.count(std::string(source))) return l.origin;
        return LocalisationOrigin::Source;
    }
    return layer->origin;
}

std::vector<std::string> UltraLocalisation::StandardKeys() {
    State& st = S();
    std::shared_lock lock(st.mutex);
    std::vector<std::string> keys;
    for (const Layer& layer : st.layers) {
        if (layer.origin != LocalisationOrigin::Standard) continue;
        for (const auto& e : layer.entries) keys.push_back(e.first);
        for (const auto& p : layer.plurals) keys.push_back(p.first);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

size_t UltraLocalisation::EntryCount(LocalisationOrigin origin) {
    State& st = S();
    std::shared_lock lock(st.mutex);
    size_t count = 0;
    for (const Layer& layer : st.layers) if (layer.origin == origin) count += layer.entries.size() + layer.plurals.size();
    return count;
}

bool UltraLocalisation::ReadCatalogue(const std::string& path, LocalisationCatalogue& out, std::string& error) {
    bool found = false;
    const std::string text = ReadWholeFile(PathFromUtf8(path), found);
    if (!found) { error = "not found"; return false; }
    return LocalisationCatalogue::Parse(text, out, error);
}

void UltraLocalisation::Reset() {
    SetFormatSource(FormatSource::System);
    OverrideSystemFormats(std::nullopt);
    State& st = S();
    std::unique_lock lock(st.mutex);
    st.shipped.clear();
    st.settings.clear();
    st.languageOverride.clear();
    st.language = "en";
    st.application.clear();
    st.basesSet.clear();
    st.basesGiven = false;
    st.libraries.clear();
    st.layers.clear();
    st.handlers.clear();
}

// ===== PLURALS =====

std::string UltraLocalisation::PluralCategory(const std::string& language, long long count) {
    // The CLDR plural rules for integers (cardinal), by base language, with
    // the two regional exceptions that have a rule of their own.
    const std::vector<std::string> walk = FallbackWalk(language);
    const std::string base = Lower(walk.empty() ? std::string("en") : walk.back());
    const std::string full = Lower(walk.empty() ? std::string("en") : walk.front());
    const long long n = count < 0 ? -count : count;
    const long long m10 = n % 10, m100 = n % 100, m1000 = n % 1000, m100000 = n % 100000, m1000000 = n % 1000000;
    auto in = [](long long v, long long lo, long long hi) { return v >= lo && v <= hi; };
    auto oneOf = [&](std::initializer_list<const char*> langs) {
        for (const char* l : langs) if (base == l) return true;
        return false;
    };
    // One form: the East and South-East Asian languages and a few more
    if (oneOf({"ja", "zh", "yue", "ko", "th", "vi", "id", "ms", "my", "km", "lo", "jv", "ig", "yo", "bo", "dz", "ii",
               "kde", "kea", "ses", "sg", "to", "wo", "jbo", "nqo", "sah", "su", "osa", "hnj", "tpi"})) return "other";
    // 0 and 1 are singular
    if (oneOf({"fr", "hy", "kab", "ff", "pt"}) && full != "pt-pt") return n <= 1 ? "one" : "other";
    if (oneOf({"hi", "bn", "gu", "fa", "mr", "kn", "zu", "am", "as", "si", "ln", "mg", "nso", "ti", "wa", "ak", "pa", "pcm", "doi"}))
        return n <= 1 ? "one" : "other";
    // Filipino: one unless the last digit is 4, 6 or 9
    if (oneOf({"fil", "tl"})) return (m10 != 4 && m10 != 6 && m10 != 9) ? "one" : "other";
    // Tachelhit: 0 and 1 singular, 2 to 10 few
    if (oneOf({"shi"})) return n <= 1 ? "one" : in(n, 2, 10) ? "few" : "other";
    // Central Atlas Tamazight: 0, 1 and 11 to 99 singular
    if (oneOf({"tzm"})) return (n <= 1 || in(n, 11, 99)) ? "one" : "other";
    // Colognian and Langi: a zero form
    if (oneOf({"ksh", "lag"})) return n == 0 ? "zero" : n == 1 ? "one" : "other";
    // One, two, other: the Sami languages, Inuktitut, Nama, Northern Sami
    if (oneOf({"iu", "naq", "se", "sma", "smi", "smj", "smn", "sms"})) return n == 1 ? "one" : n == 2 ? "two" : "other";
    // Scottish Gaelic: 1 and 11, 2 and 12, 3 to 10 and 13 to 19
    if (oneOf({"gd"})) {
        if (n == 1 || n == 11) return "one";
        if (n == 2 || n == 12) return "two";
        if (in(n, 3, 10) || in(n, 13, 19)) return "few";
        return "other";
    }
    // Breton: by the last digit, with the teens and the seventies and nineties excepted; many for the millions
    if (oneOf({"br"})) {
        if (m10 == 1 && m100 != 11 && m100 != 71 && m100 != 91) return "one";
        if (m10 == 2 && m100 != 12 && m100 != 72 && m100 != 92) return "two";
        if ((in(m10, 3, 4) || m10 == 9) && !in(m100, 10, 19) && !in(m100, 70, 79) && !in(m100, 90, 99)) return "few";
        if (n != 0 && m1000000 == 0) return "many";
        return "other";
    }
    // Manx: by the last digit, few for the round twenties
    if (oneOf({"gv"})) {
        if (m10 == 1) return "one";
        if (m10 == 2) return "two";
        if (m100 == 0 || m100 == 20 || m100 == 40 || m100 == 60 || m100 == 80) return "few";
        return "other";
    }
    // Cornish: the full CLDR rule
    if (oneOf({"kw"})) {
        if (n == 0) return "zero";
        if (n == 1) return "one";
        if (m100 == 2 || m100 == 22 || m100 == 42 || m100 == 62 || m100 == 82) return "two";
        if (m1000 == 0 && (in(m100000, 1000, 20000) || m100000 == 40000 || m100000 == 60000 || m100000 == 80000)) return "two";
        if (n != 0 && m1000000 == 100000) return "two";
        if (m100 == 3 || m100 == 23 || m100 == 43 || m100 == 63 || m100 == 83) return "few";
        if (n != 1 && (m100 == 1 || m100 == 21 || m100 == 41 || m100 == 61 || m100 == 81)) return "many";
        return "other";
    }
    if (oneOf({"ru", "uk", "be"})) {
        if (m10 == 1 && m100 != 11) return "one";
        if (in(m10, 2, 4) && !in(m100, 12, 14)) return "few";
        return "many";
    }
    if (oneOf({"pl"})) {
        if (n == 1) return "one";
        if (in(m10, 2, 4) && !in(m100, 12, 14)) return "few";
        return "many";
    }
    if (oneOf({"cs", "sk"})) return n == 1 ? "one" : in(n, 2, 4) ? "few" : "other";
    if (oneOf({"ro"})) return n == 1 ? "one" : (n == 0 || in(m100, 2, 19)) ? "few" : "other";
    if (oneOf({"lt"})) {
        if (m10 == 1 && !in(m100, 11, 19)) return "one";
        if (in(m10, 2, 9) && !in(m100, 11, 19)) return "few";
        return "other";
    }
    if (oneOf({"lv"})) {
        if (m10 == 0 || in(m100, 11, 19)) return "zero";
        if (m10 == 1 && m100 != 11) return "one";
        return "other";
    }
    if (oneOf({"hr", "sr", "bs", "sh"})) {
        if (m10 == 1 && m100 != 11) return "one";
        if (in(m10, 2, 4) && !in(m100, 12, 14)) return "few";
        return "other";
    }
    if (oneOf({"sl"})) return m100 == 1 ? "one" : m100 == 2 ? "two" : in(m100, 3, 4) ? "few" : "other";
    if (oneOf({"ga"})) return n == 1 ? "one" : n == 2 ? "two" : in(n, 3, 6) ? "few" : in(n, 7, 10) ? "many" : "other";
    if (oneOf({"ar"})) {
        if (n == 0) return "zero";
        if (n == 1) return "one";
        if (n == 2) return "two";
        if (in(m100, 3, 10)) return "few";
        if (in(m100, 11, 99)) return "many";
        return "other";
    }
    if (oneOf({"he", "iw"})) return n == 1 ? "one" : n == 2 ? "two" : (m10 == 0 && n > 10) ? "many" : "other";
    if (oneOf({"cy"})) return n == 0 ? "zero" : n == 1 ? "one" : n == 2 ? "two" : n == 3 ? "few" : n == 6 ? "many" : "other";
    if (oneOf({"mt"})) return n == 1 ? "one" : (n == 0 || in(m100, 2, 10)) ? "few" : in(m100, 11, 19) ? "many" : "other";
    if (oneOf({"is", "mk"})) return (m10 == 1 && m100 != 11) ? "one" : "other";
    // Everything else - en, de, nl, sv, da, nb, nn, fi, et, it, es, ca, el,
    // hu, tr, bg, sq, eu, gl, ka, sw, ur, pt-PT and the rest of the
    // one-for-1 languages, which are most of them: one for 1
    return n == 1 ? "one" : "other";
}

// ===== THE CALLS =====

std::string Tr(std::string_view source) {
    State& st = S();
    std::shared_lock lock(st.mutex);
    const std::string* text = nullptr;
    if (FindLayer(st, source, &text) && text) return *text;
    return std::string(source);
}

std::string TrC(std::string_view context, std::string_view source) {
    std::string key(context);
    key += '|';
    key += source;
    State& st = S();
    std::shared_lock lock(st.mutex);
    const std::string* text = nullptr;
    if (FindLayer(st, key, &text) && text) return *text;
    return std::string(source);
}

std::string TrN(std::string_view singular, std::string_view plural, long long count) {
    State& st = S();
    std::string countText = LocalisationDetail::ArgText(count);
    std::shared_lock lock(st.mutex);
    const std::string key(singular);
    for (const Layer& layer : st.layers) {
        auto p = layer.plurals.find(key);
        if (p != layer.plurals.end()) {
            const std::string category = UltraLocalisation::PluralCategory(st.language, count);
            auto form = p->second.find(category);
            if (form == p->second.end()) form = p->second.find("other");
            if (form == p->second.end()) form = p->second.begin();
            return ReplaceAll(form->second, "{n}", countText);
        }
        auto e = layer.entries.find(key);
        if (e != layer.entries.end()) return ReplaceAll(e->second, "{n}", countText);   // a language with one form
    }
    return ReplaceAll(std::string(count == 1 || count == -1 ? singular : plural), "{n}", countText);
}

namespace LocalisationDetail {

std::string Substitute(std::string_view text, const std::vector<std::string>& args) {
    std::string out;
    out.reserve(text.size() + 16);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{') {
            size_t j = i + 1;
            size_t index = 0;
            bool digits = false;
            while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) { index = index * 10 + (text[j] - '0'); ++j; digits = true; }
            if (digits && j < text.size() && text[j] == '}' && index < args.size()) {
                out += args[index];
                i = j;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

std::string ArgText(std::string_view value) { return std::string(value); }
std::string ArgText(long long value) { return std::to_string(value); }
std::string ArgText(unsigned long long value) { return std::to_string(value); }
std::string ArgText(double value) {
    // the language's decimal separator, up to six places, not grouped
    return UltraLocalisation::FormatNumber(value, -1, false);
}

}  // namespace LocalisationDetail

// ===== NUMBERS, DATES, TIMES AND SIZES =====

namespace {

constexpr const char* kNoBreakSpace = "\xC2\xA0";         // U+00A0
constexpr const char* kNarrowNoBreakSpace = "\xE2\x80\xAF";  // U+202F
constexpr const char* kApostrophe = "\xE2\x80\x99";      // U+2019

// "de_DE.UTF-8@euro" -> "de-de"; empty -> the interface language.
std::string NormalisedTag(std::string_view language) {
    std::string tag = language.empty() ? UltraLocalisation::CurrentLanguage() : std::string(language);
    const size_t dot = tag.find_first_of(".@");
    if (dot != std::string::npos) tag.resize(dot);
    for (char& c : tag) {
        if (c == '_') c = '-';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return tag;
}

bool TagIs(const std::string& tag, std::initializer_list<const char*> tags) {
    for (const char* t : tags)
        if (tag == t || tag.rfind(std::string(t) + "-", 0) == 0) return true;
    return false;
}

// CLDR's Gregorian, latin-digit formats for the languages UltraCanvas ships
// and their neighbours (the patterns as CLDR writes them, a two-digit year
// widened to four); a language not listed writes as English does.
UltraLocalisation::LocaleFormats CldrFormats(std::string_view language) {
    using F = UltraLocalisation::LocaleFormats;
    const std::string tag = NormalisedTag(language);
    const std::string base = tag.substr(0, tag.find('-'));
    F f;
    f.tag = tag.empty() ? "en" : tag;
    auto numbers = [&f](const char* decimal, const char* group, int minimumGrouping = 1) {
        f.decimal = decimal;
        f.group = group;
        f.minimumGrouping = minimumGrouping;
    };
    auto dates = [&f](const char* shortDate, const char* mediumDate, const char* longDate, const char* fullDate) {
        f.shortDate = shortDate;
        f.mediumDate = mediumDate;
        f.longDate = longDate;
        f.fullDate = fullDate;
    };
    auto clock24 = [&f](const char* shortTime = "HH:mm", const char* mediumTime = "HH:mm:ss") {
        f.shortTime = shortTime;
        f.mediumTime = mediumTime;
    };
    auto clock12 = [&f](const char* am, const char* pm, const char* shortTime = "h:mm a",
                        const char* mediumTime = "h:mm:ss a") {
        f.shortTime = shortTime;
        f.mediumTime = mediumTime;
        f.am = am;
        f.pm = pm;
    };
    const std::string pct = std::string("#") + kNoBreakSpace + "%";   // "12,5 %"
    if (base == "en") {
        if (TagIs(tag, {"en-gb", "en-ie", "en-au", "en-nz", "en-za", "en-in", "en-150", "en-001"})) {
            dates("dd/MM/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
            if (TagIs(tag, {"en-gb", "en-ie", "en-150", "en-001", "en-za"})) clock24();
            if (TagIs(tag, {"en-in"})) f.indian = true;
            if (TagIs(tag, {"en-za"})) numbers(",", kNoBreakSpace);
        } else if (TagIs(tag, {"en-ca"})) {
            dates("yyyy-MM-dd", "MMM d, yyyy", "MMMM d, yyyy", "EEEE, MMMM d, yyyy");
        }
    } else if (base == "de") {
        numbers(",", ".");
        if (TagIs(tag, {"de-ch", "de-li"})) numbers(".", kApostrophe);
        f.percent = TagIs(tag, {"de-ch", "de-li"}) ? "#%" : pct;
        dates("dd.MM.yyyy", "dd.MM.yyyy", "d. MMMM yyyy", "EEEE, d. MMMM yyyy");
        clock24();
    } else if (base == "fr") {
        numbers(",", kNarrowNoBreakSpace);
        f.percent = std::string("#") + kNarrowNoBreakSpace + "%";
        if (TagIs(tag, {"fr-ca"})) { numbers(",", kNoBreakSpace); f.percent = pct; }
        dates(TagIs(tag, {"fr-ca"}) ? "yyyy-MM-dd" : TagIs(tag, {"fr-ch"}) ? "dd.MM.yyyy" : "dd/MM/yyyy",
              "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
        clock24();
    } else if (base == "es") {
        if (TagIs(tag, {"es-mx", "es-us", "es-419"})) numbers(".", ",");
        else numbers(",", ".", 2);
        f.percent = TagIs(tag, {"es-mx", "es-us", "es-419"}) ? "#%" : pct;
        dates("d/M/yyyy", "d MMM yyyy", "d 'de' MMMM 'de' yyyy", "EEEE, d 'de' MMMM 'de' yyyy");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "it") {
        numbers(",", ".");
        if (TagIs(tag, {"it-ch"})) numbers(".", kApostrophe);
        dates("dd/MM/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
        clock24();
    } else if (base == "pt") {
        if (TagIs(tag, {"pt-pt", "pt-ao", "pt-mz"})) numbers(",", kNoBreakSpace, 2);
        else numbers(",", ".");
        dates("dd/MM/yyyy", "d 'de' MMM 'de' yyyy", "d 'de' MMMM 'de' yyyy", "EEEE, d 'de' MMMM 'de' yyyy");
        clock24();
    } else if (base == "nl") {
        numbers(",", ".");
        dates("dd-MM-yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
        clock24();
    } else if (base == "ru" || base == "uk") {
        numbers(",", kNoBreakSpace);
        f.percent = pct;
        const bool ru = base == "ru";
        dates("dd.MM.yyyy", ru ? "d MMM yyyy 'г.'" : "d MMM yyyy 'р.'", ru ? "d MMMM yyyy 'г.'" : "d MMMM yyyy 'р.'",
              ru ? "EEEE, d MMMM yyyy 'г.'" : "EEEE, d MMMM yyyy 'р.'");
        clock24();
    } else if (base == "pl") {
        numbers(",", kNoBreakSpace, 2);
        dates("dd.MM.yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock24();
    } else if (base == "cs" || base == "sk") {
        numbers(",", kNoBreakSpace);
        f.percent = pct;
        dates("dd.MM.yyyy", "d. M. yyyy", "d. MMMM yyyy", "EEEE d. MMMM yyyy");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "da") {
        numbers(",", ".");
        f.percent = pct;
        dates("dd.MM.yyyy", "d. MMM yyyy", "d. MMMM yyyy", "EEEE 'den' d. MMMM yyyy");
        clock24("HH.mm", "HH.mm.ss");
    } else if (base == "fi") {
        numbers(",", kNoBreakSpace);
        f.percent = pct;
        dates("d.M.yyyy", "d.M.yyyy", "d. MMMM yyyy", "EEEE d. MMMM yyyy");
        clock24("H.mm", "H.mm.ss");
    } else if (base == "nb" || base == "nn" || base == "no") {
        numbers(",", kNoBreakSpace);
        f.percent = pct;
        dates("dd.MM.yyyy", "d. MMM yyyy", "d. MMMM yyyy", "EEEE d. MMMM yyyy");
        clock24();
    } else if (base == "sv") {
        numbers(",", kNoBreakSpace);
        f.percent = pct;
        dates("yyyy-MM-dd", "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
        clock24();
    } else if (base == "hu") {
        numbers(",", kNoBreakSpace);
        dates("yyyy. MM. dd.", "yyyy. MMM d.", "yyyy. MMMM d.", "yyyy. MMMM d., EEEE");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "tr") {
        numbers(",", ".");
        f.percent = "%#";
        dates("dd.MM.yyyy", "d MMM yyyy", "d MMMM yyyy", "d MMMM yyyy EEEE");
        clock24();
    } else if (base == "el") {
        numbers(",", ".");
        dates("d/M/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE d MMMM yyyy");
        clock12("π.μ.", "μ.μ.");
    } else if (base == "ro") {
        numbers(",", ".");
        f.percent = pct;
        dates("dd.MM.yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock24();
    } else if (base == "ca") {
        numbers(",", ".");
        dates("d/M/yyyy", "d MMM yyyy", "d MMMM 'de' yyyy", "EEEE, d MMMM 'de' yyyy");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "ja") {
        dates("yyyy/MM/dd", "yyyy/MM/dd", "yyyy年M月d日", "yyyy年M月d日EEEE");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "zh") {
        const bool hant = TagIs(tag, {"zh-hant", "zh-tw", "zh-hk", "zh-mo"});
        dates("yyyy/M/d", "yyyy年M月d日", "yyyy年M月d日", "yyyy年M月d日 EEEE");
        if (hant) clock12("上午", "下午", "ah:mm", "ah:mm:ss");
        else clock24();
    } else if (base == "ko") {
        dates("yyyy. M. d.", "yyyy. M. d.", "yyyy년 M월 d일", "yyyy년 M월 d일 EEEE");
        clock12("오전", "오후", "a h:mm", "a h:mm:ss");
    } else if (base == "ar") {
        dates("d/M/yyyy", "dd/MM/yyyy", "d MMMM yyyy", "EEEE، d MMMM yyyy");
        clock12("ص", "م");
    } else if (base == "he") {
        dates("d.M.yyyy", "d בMMM yyyy", "d בMMMM yyyy", "EEEE, d בMMMM yyyy");
        clock24("H:mm", "H:mm:ss");
    } else if (base == "hi" || base == "bn" || base == "mr") {
        f.indian = true;
        dates("d/M/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock12("am", "pm");
    } else if (base == "th") {
        dates("d/M/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEEที่ d MMMM yyyy");
        clock24();
    } else if (base == "vi") {
        numbers(",", ".");
        dates("dd/MM/yyyy", "d MMM, yyyy", "d MMMM, yyyy", "EEEE, d MMMM, yyyy");
        clock24();
    } else if (base == "id" || base == "ms") {
        if (base == "id") numbers(",", ".");
        dates("dd/MM/yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock24("HH.mm", "HH.mm.ss");
    } else if (base == "sl" || base == "hr" || base == "sr" || base == "bs") {
        numbers(",", ".", base == "sl" ? 2 : 1);
        dates("d. M. yyyy", "d. MMM yyyy", "d. MMMM yyyy", "EEEE, d. MMMM yyyy");
        clock24();
    } else if (base == "bg" || base == "lt" || base == "lv" || base == "et") {
        numbers(",", kNoBreakSpace, base == "bg" || base == "et" ? 2 : 1);
        f.percent = pct;
        dates("dd.MM.yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock24();
    } else if (base == "is" || base == "gl" || base == "eu") {
        numbers(",", ".");
        f.percent = base == "eu" ? std::string("%") + kNoBreakSpace + "#" : pct;
        dates("d.M.yyyy", "d MMM yyyy", "d MMMM yyyy", "EEEE, d MMMM yyyy");
        clock24();
    }
    return f;
}

std::string GroupDigits(const std::string& digits, const UltraLocalisation::LocaleFormats& f) {
    const size_t n = digits.size();
    if (f.group.empty() || n < static_cast<size_t>(3 + std::max(1, f.minimumGrouping))) return digits;
    std::vector<size_t> cuts;   // where a separator goes, counted from the left
    size_t at = n;
    size_t width = 3;
    while (at > width) {
        at -= width;
        cuts.push_back(at);
        if (f.indian) width = 2;
    }
    std::string out;
    size_t from = 0;
    for (auto cut = cuts.rbegin(); cut != cuts.rend(); ++cut) {
        out.append(digits, from, *cut - from);
        out += f.group;
        from = *cut;
    }
    out.append(digits, from, std::string::npos);
    return out;
}

std::string NumberText(double value, int decimals, bool grouped, const UltraLocalisation::LocaleFormats& f) {
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value < 0 ? "-\xE2\x88\x9E" : "\xE2\x88\x9E";   // -∞, ∞
    // The digits in the classic locale, whatever LC_NUMERIC says, then the
    // formats' symbols put in.
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text.setf(std::ios::fixed);
    text.precision(decimals < 0 ? 6 : std::min(decimals, 17));
    text << std::fabs(value);
    std::string digits = text.str();
    std::string fraction;
    const size_t point = digits.find('.');
    if (point != std::string::npos) {
        fraction = digits.substr(point + 1);
        digits.resize(point);
        if (decimals < 0)
            while (!fraction.empty() && fraction.back() == '0') fraction.pop_back();
    }
    std::string out = grouped ? GroupDigits(digits, f) : digits;
    if (!fraction.empty()) out += (f.decimal.empty() ? std::string(".") : f.decimal) + fraction;
    const bool zero = std::all_of(digits.begin(), digits.end(), [](char c) { return c == '0'; }) &&
                      std::all_of(fraction.begin(), fraction.end(), [](char c) { return c == '0'; });
    if (value < 0 && !zero) out.insert(0, "-");   // never "-0"
    return out;
}

// ----- the operating system's formats -----

// A Windows (LOCALE_SSHORTDATE ...) or POSIX (nl_langinfo's D_FMT ...)
// pattern in TR35's letters.
std::string PatternFromWindows(const std::string& w) {
    std::string out;
    for (size_t i = 0; i < w.size();) {
        const char c = w[i];
        if (c == '\'') {   // quoted text is quoted alike
            const size_t end = w.find('\'', i + 1);
            const size_t stop = end == std::string::npos ? w.size() : end + 1;
            out.append(w, i, stop - i);
            i = stop;
            continue;
        }
        size_t run = 1;
        while (i + run < w.size() && w[i + run] == c) ++run;
        if (c == 'd' && run >= 4) out += "EEEE";
        else if (c == 'd' && run == 3) out += "EEE";
        else if (c == 't') out += "a";
        else if (c == 'g') {}   // the era
        else if (c == 'y' && run == 1) out += "y";
        else out.append(run, c);
        i += run;
    }
    return out;
}

std::string PatternFromStrftime(const std::string& p) {
    std::string out;
    std::string literal;
    auto flush = [&]() {
        if (literal.empty()) return;
        bool plain = true;
        for (char c : literal) if (std::isalpha(static_cast<unsigned char>(c)) || c == '\'') plain = false;
        if (plain) out += literal;
        else {
            out += '\'';
            for (char c : literal) { out += c; if (c == '\'') out += '\''; }
            out += '\'';
        }
        literal.clear();
    };
    for (size_t i = 0; i < p.size(); ++i) {
        if (p[i] != '%' || i + 1 >= p.size()) { literal += p[i]; continue; }
        char k = p[++i];
        while ((k == 'E' || k == 'O' || k == '-' || k == '_' || k == '0' || k == '^' || k == '#') && i + 1 < p.size())
            k = p[++i];   // modifiers
        const char* token = nullptr;
        switch (k) {
            case 'd': token = "dd"; break;
            case 'e': token = "d"; break;
            case 'm': token = "MM"; break;
            case 'b': case 'h': token = "MMM"; break;
            case 'B': token = "MMMM"; break;
            case 'y': token = "yy"; break;
            case 'Y': case 'C': token = "yyyy"; break;
            case 'a': token = "EEE"; break;
            case 'A': token = "EEEE"; break;
            case 'H': token = "HH"; break;
            case 'k': token = "H"; break;
            case 'I': token = "hh"; break;
            case 'l': token = "h"; break;
            case 'M': token = "mm"; break;
            case 'S': token = "ss"; break;
            case 'p': case 'P': token = "a"; break;
            case 'T': token = "HH:mm:ss"; break;
            case 'R': token = "HH:mm"; break;
            case 'r': token = "hh:mm:ss a"; break;
            case 'D': token = "MM/dd/yy"; break;
            case 'F': token = "yyyy-MM-dd"; break;
            case '%': literal += '%'; break;
            case 'n': case 't': literal += ' '; break;
            default: break;   // a zone, a week number: left out
        }
        if (token) { flush(); out += token; }
    }
    flush();
    return out;
}

// A medium time without its seconds: "HH:mm:ss" -> "HH:mm", "h.mm.ss a" -> "h.mm a".
std::string WithoutSeconds(const std::string& pattern) {
    const size_t s = pattern.find('s');
    if (s == std::string::npos) return pattern;
    size_t from = s;
    while (from > 0 && !std::isalpha(static_cast<unsigned char>(pattern[from - 1])) && pattern[from - 1] != '\'') --from;
    size_t to = s;
    while (to < pattern.size() && pattern[to] == 's') ++to;
    return pattern.substr(0, from) + pattern.substr(to);
}

// "#,##0 %" (a platform's percent pattern) -> "# %".
std::string PercentShape(const std::string& pattern) {
    const size_t first = pattern.find_first_of("#0");
    const size_t last = pattern.find_last_of("#0");
    if (first == std::string::npos || pattern.find('%') == std::string::npos) return "#%";
    return pattern.substr(0, first) + "#" + pattern.substr(last + 1);
}

#if defined(_WIN32)
}  // namespace
}  // namespace UltraCanvas
// Declared here rather than by including <windows.h> (as UltraCanvasPathUtf8.h
// does for GetEnvironmentVariableW): windows.h's macros would rename this
// file's own names. The declarations are windows.h's (LCTYPE is unsigned long).
extern "C" __declspec(dllimport) int __stdcall GetUserDefaultLocaleName(wchar_t* lpLocaleName, int cchLocaleName);
extern "C" __declspec(dllimport) int __stdcall GetLocaleInfoEx(const wchar_t* lpLocaleName, unsigned long LCType,
                                                               wchar_t* lpLCData, int cchData);
namespace UltraCanvas {
namespace {

std::optional<UltraLocalisation::LocaleFormats> ReadPlatformFormats() {
    constexpr unsigned long kDecimal = 0x0E, kThousand = 0x0F, kGrouping = 0x10, kShortDate = 0x1F,
                            kLongDate = 0x20, kAm = 0x28, kPm = 0x29, kPositivePercent = 0x75,
                            kShortTime = 0x79, kTimeFormat = 0x1003, kReturnNumber = 0x20000000;
    wchar_t name[85] = {};
    if (GetUserDefaultLocaleName(name, 85) <= 0) return std::nullopt;
    const std::string tag = PathUtf8Detail::Utf16ToUtf8(std::wstring(name));
    UltraLocalisation::LocaleFormats f = CldrFormats(tag);
    f.tag = tag;
    auto info = [](unsigned long type) {
        wchar_t buffer[128] = {};
        const int n = GetLocaleInfoEx(nullptr, type, buffer, 128);   // nullptr: the user's default
        return n > 1 ? PathUtf8Detail::Utf16ToUtf8(std::wstring(buffer, static_cast<size_t>(n - 1))) : std::string();
    };
    if (std::string v = info(kDecimal); !v.empty()) f.decimal = v;
    f.group = info(kThousand);   // empty: no grouping
    const std::string grouping = info(kGrouping);   // "3;0", "3;2;0", "0;0"
    f.indian = grouping.rfind("3;2", 0) == 0;
    if (grouping.rfind("0", 0) == 0) f.group.clear();
    if (std::string v = info(kShortDate); !v.empty()) f.shortDate = PatternFromWindows(v);
    if (std::string v = info(kLongDate); !v.empty()) {
        // Windows' long date is ours with or without the weekday.
        const std::string pattern = PatternFromWindows(v);
        if (pattern.find("EEEE") != std::string::npos) f.fullDate = pattern;
        else f.longDate = pattern;
    }
    if (std::string v = info(kTimeFormat); !v.empty()) f.mediumTime = PatternFromWindows(v);
    if (std::string v = info(kShortTime); !v.empty()) f.shortTime = PatternFromWindows(v);
    else f.shortTime = WithoutSeconds(f.mediumTime);
    if (std::string v = info(kAm); !v.empty()) f.am = v;
    if (std::string v = info(kPm); !v.empty()) f.pm = v;
    unsigned long percent = 0;
    if (GetLocaleInfoEx(nullptr, kPositivePercent | kReturnNumber, reinterpret_cast<wchar_t*>(&percent),
                        static_cast<int>(sizeof(percent) / sizeof(wchar_t))) > 0) {
        static const char* const shapes[] = {"# %", "#%", "%#", "% #"};
        if (percent < 4) f.percent = shapes[percent];
    }
    return f;
}

#elif defined(__APPLE__)

std::string FromCF(CFStringRef s) {
    if (!s) return {};
    const CFIndex length = CFStringGetLength(s);
    const CFIndex size = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
    std::string out(static_cast<size_t>(size), '\0');
    if (!CFStringGetCString(s, out.data(), size, kCFStringEncodingUTF8)) return {};
    out.resize(std::strlen(out.c_str()));
    return out;
}

std::optional<UltraLocalisation::LocaleFormats> ReadPlatformFormats() {
    CFLocaleRef locale = CFLocaleCopyCurrent();
    if (!locale) return std::nullopt;
    const std::string tag = FromCF(CFLocaleGetIdentifier(locale));
    UltraLocalisation::LocaleFormats f = CldrFormats(tag);
    f.tag = NormalisedTag(tag);
    if (std::string v = FromCF(static_cast<CFStringRef>(CFLocaleGetValue(locale, kCFLocaleDecimalSeparator))); !v.empty())
        f.decimal = v;
    f.group = FromCF(static_cast<CFStringRef>(CFLocaleGetValue(locale, kCFLocaleGroupingSeparator)));
    auto pattern = [locale](CFDateFormatterStyle date, CFDateFormatterStyle time) {
        CFDateFormatterRef formatter = CFDateFormatterCreate(nullptr, locale, date, time);
        if (!formatter) return std::string();
        std::string p = FromCF(CFDateFormatterGetFormat(formatter));
        CFRelease(formatter);
        return p;
    };
    if (std::string v = pattern(kCFDateFormatterShortStyle, kCFDateFormatterNoStyle); !v.empty()) f.shortDate = v;
    if (std::string v = pattern(kCFDateFormatterMediumStyle, kCFDateFormatterNoStyle); !v.empty()) f.mediumDate = v;
    if (std::string v = pattern(kCFDateFormatterLongStyle, kCFDateFormatterNoStyle); !v.empty()) f.longDate = v;
    if (std::string v = pattern(kCFDateFormatterFullStyle, kCFDateFormatterNoStyle); !v.empty()) f.fullDate = v;
    if (std::string v = pattern(kCFDateFormatterNoStyle, kCFDateFormatterShortStyle); !v.empty()) f.shortTime = v;
    if (std::string v = pattern(kCFDateFormatterNoStyle, kCFDateFormatterMediumStyle); !v.empty()) f.mediumTime = v;
    if (CFDateFormatterRef formatter = CFDateFormatterCreate(nullptr, locale, kCFDateFormatterNoStyle, kCFDateFormatterShortStyle)) {
        for (const auto& [key, field] : {std::pair{kCFDateFormatterAMSymbol, &f.am}, std::pair{kCFDateFormatterPMSymbol, &f.pm}}) {
            CFTypeRef value = CFDateFormatterCopyProperty(formatter, key);
            if (value) {
                if (CFGetTypeID(value) == CFStringGetTypeID())
                    if (std::string v = FromCF(static_cast<CFStringRef>(value)); !v.empty()) *field = v;
                CFRelease(value);
            }
        }
        CFRelease(formatter);
    }
    if (CFNumberFormatterRef number = CFNumberFormatterCreate(nullptr, locale, kCFNumberFormatterPercentStyle)) {
        f.percent = PercentShape(FromCF(CFNumberFormatterGetFormat(number)));
        CFRelease(number);
    }
    CFRelease(locale);
    return f;
}

#elif defined(__EMSCRIPTEN__)
}  // namespace
}  // namespace UltraCanvas
// The browser's formats through Intl, one field a line: the locale, the
// decimal and group separators, the percent shape, four date and two time
// patterns (from formatToParts on 2 Jan 2006 03:04:05), AM, PM. Null without Intl.
EM_JS(char*, uc_localisation_js_formats, (), {
    try {
        const q = String.fromCharCode(39);
        const quote = (text) => text.length ? q + text.split(q).join(q + q) + q : "";
        const nf = new Intl.NumberFormat();
        let dec = ".", grp = "";
        for (const p of nf.formatToParts(1234567.5)) {
            if (p.type === "decimal") dec = p.value;
            if (p.type === "group") grp = p.value;
        }
        const pct = new Intl.NumberFormat(undefined, {style: "percent"}).formatToParts(0.5)
            .map((p) => p.type === "integer" ? "#" : p.value).join("");
        const when = new Date(2006, 0, 2, 3, 4, 5);
        const pattern = (opts, longMonth) => new Intl.DateTimeFormat(undefined, opts).formatToParts(when).map((p) => {
            const numeric = !isNaN(Number(p.value));
            switch (p.type) {
                case "day": return p.value.length === 2 ? "dd" : "d";
                case "month": return numeric ? (p.value.length === 2 ? "MM" : "M") : (longMonth ? "MMMM" : "MMM");
                case "year": return p.value.length === 2 ? "yy" : "yyyy";
                case "weekday": return "EEEE";
                case "hour": return p.value.length === 2 ? "HH" : "H";
                case "minute": return "mm";
                case "second": return "ss";
                case "dayPeriod": return "a";
                case "literal": return quote(p.value);
                default: return "";
            }
        }).join("");
        const twelve = (opts) => {
            const parts = new Intl.DateTimeFormat(undefined, opts).formatToParts(when);
            return parts.some((p) => p.type === "dayPeriod");
        };
        const time = (opts) => {
            const p = pattern(opts, false);
            return twelve(opts) ? p.split("HH").join("hh").split("H").join("h") : p;
        };
        const period = (hour) => {
            const p = new Intl.DateTimeFormat(undefined, {hour: "numeric", hour12: true})
                .formatToParts(new Date(2006, 0, 2, hour)).find((x) => x.type === "dayPeriod");
            return p ? p.value : "";
        };
        const fields = [nf.resolvedOptions().locale, dec, grp, pct,
            pattern({dateStyle: "short"}, false), pattern({dateStyle: "medium"}, false),
            pattern({dateStyle: "long"}, true), pattern({dateStyle: "full"}, true),
            time({timeStyle: "short"}), time({timeStyle: "medium"}), period(3), period(15)];
        return stringToNewUTF8(fields.join("\n"));
    } catch (e) {
        return 0;
    }
});
namespace UltraCanvas {
namespace {

std::optional<UltraLocalisation::LocaleFormats> ReadPlatformFormats() {
    char* text = uc_localisation_js_formats();
    if (!text) return std::nullopt;
    std::vector<std::string> fields;
    std::string field;
    for (const char* c = text; *c; ++c) {
        if (*c == '\n') { fields.push_back(field); field.clear(); }
        else field += *c;
    }
    fields.push_back(field);
    std::free(text);
    if (fields.size() < 12 || fields[0].empty()) return std::nullopt;
    UltraLocalisation::LocaleFormats f = CldrFormats(fields[0]);
    f.tag = NormalisedTag(fields[0]);
    if (!fields[1].empty()) f.decimal = fields[1];
    f.group = fields[2];
    if (fields[3].find('#') != std::string::npos) f.percent = fields[3];
    std::string* patterns[] = {&f.shortDate, &f.mediumDate, &f.longDate, &f.fullDate, &f.shortTime, &f.mediumTime};
    for (size_t i = 0; i < 6; ++i) if (!fields[4 + i].empty()) *patterns[i] = fields[4 + i];
    if (!fields[10].empty()) f.am = fields[10];
    if (!fields[11].empty()) f.pm = fields[11];
    return f;
}

#elif defined(__unix__) && !defined(__ANDROID__)

// The POSIX variables for a category: LC_ALL, the category's, LANG.
std::string PosixLocaleName(const char* category) {
    for (const char* name : {"LC_ALL", category, "LANG"}) {
        const char* value = std::getenv(name);
        if (value && *value) return value;
    }
    return {};
}

bool IsPlainC(const std::string& name) {
    return name.empty() || name == "C" || name == "POSIX" || name.rfind("C.", 0) == 0;
}

std::optional<UltraLocalisation::LocaleFormats> ReadPlatformFormats() {
    const std::string numericName = PosixLocaleName("LC_NUMERIC");
    const std::string timeName = PosixLocaleName("LC_TIME");
    if (IsPlainC(numericName) && IsPlainC(timeName)) return std::nullopt;
    // The numbers from the numeric locale's language, the dates from the
    // time locale's; then what the installed locales say over them.
    UltraLocalisation::LocaleFormats f = CldrFormats(IsPlainC(numericName) ? "en" : numericName);
    if (!IsPlainC(timeName)) {
        const UltraLocalisation::LocaleFormats t = CldrFormats(timeName);
        f.shortDate = t.shortDate; f.mediumDate = t.mediumDate; f.longDate = t.longDate; f.fullDate = t.fullDate;
        f.shortTime = t.shortTime; f.mediumTime = t.mediumTime; f.am = t.am; f.pm = t.pm;
    }
    f.tag = NormalisedTag(IsPlainC(numericName) ? timeName : numericName);
    if (!IsPlainC(numericName)) {
        if (locale_t numeric = newlocale(LC_NUMERIC_MASK, numericName.c_str(), static_cast<locale_t>(nullptr))) {
            if (const char* v = nl_langinfo_l(RADIXCHAR, numeric); v && *v) f.decimal = v;
            if (const char* v = nl_langinfo_l(THOUSEP, numeric)) f.group = v;
            freelocale(numeric);
        }
    }
    if (!IsPlainC(timeName)) {
        if (locale_t time = newlocale(LC_TIME_MASK, timeName.c_str(), static_cast<locale_t>(nullptr))) {
            if (const char* v = nl_langinfo_l(D_FMT, time); v && *v) f.shortDate = PatternFromStrftime(v);
            const char* t = nl_langinfo_l(T_FMT, time);
            if (t && *t) {
                f.mediumTime = PatternFromStrftime(t);
                f.shortTime = WithoutSeconds(f.mediumTime);
            }
            if (const char* v = nl_langinfo_l(AM_STR, time); v && *v) f.am = v;
            if (const char* v = nl_langinfo_l(PM_STR, time); v && *v) f.pm = v;
            freelocale(time);
        }
    }
    return f;
}

#else

std::optional<UltraLocalisation::LocaleFormats> ReadPlatformFormats() { return std::nullopt; }

#endif

struct FormatState {
    std::mutex mutex;
    UltraLocalisation::FormatSource source = UltraLocalisation::FormatSource::System;
    bool read = false;
    std::optional<UltraLocalisation::LocaleFormats> system;
    bool overridden = false;
};

FormatState& Formats() {
    static FormatState state;
    return state;
}

// The interface language's month and weekday names, from the standard set;
// month-of is the month in a date ("28 ноября"), the month on its own where
// the language has no such form.
std::string MonthName(int month, bool abbreviated, bool inDate) {
    static const char* const full[] = {"January", "February", "March", "April", "May", "June", "July",
                                       "August", "September", "October", "November", "December"};
    static const char* const shortNames[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                             "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (month < 0 || month > 11) return {};
    if (abbreviated) {
        switch (month) {
            case 0: return TrC("month-short", "Jan");   case 1: return TrC("month-short", "Feb");
            case 2: return TrC("month-short", "Mar");   case 3: return TrC("month-short", "Apr");
            case 4: return TrC("month-short", "May");   case 5: return TrC("month-short", "Jun");
            case 6: return TrC("month-short", "Jul");   case 7: return TrC("month-short", "Aug");
            case 8: return TrC("month-short", "Sep");   case 9: return TrC("month-short", "Oct");
            case 10: return TrC("month-short", "Nov");  default: return TrC("month-short", "Dec");
        }
    }
    (void)shortNames;
    if (inDate) {
        std::string of;
        switch (month) {
            case 0: of = TrC("month-of", "January"); break;     case 1: of = TrC("month-of", "February"); break;
            case 2: of = TrC("month-of", "March"); break;       case 3: of = TrC("month-of", "April"); break;
            case 4: of = TrC("month-of", "May"); break;         case 5: of = TrC("month-of", "June"); break;
            case 6: of = TrC("month-of", "July"); break;        case 7: of = TrC("month-of", "August"); break;
            case 8: of = TrC("month-of", "September"); break;   case 9: of = TrC("month-of", "October"); break;
            case 10: of = TrC("month-of", "November"); break;   default: of = TrC("month-of", "December"); break;
        }
        // A language whose set lacks the form has the month on its own.
        if (UltraLocalisation::OriginOf(std::string("month-of|") + full[month]) != LocalisationOrigin::Source) return of;
    }
    switch (month) {
        case 0: return TrC("month", "January");    case 1: return TrC("month", "February");
        case 2: return TrC("month", "March");      case 3: return TrC("month", "April");
        case 4: return TrC("month", "May");        case 5: return TrC("month", "June");
        case 6: return TrC("month", "July");       case 7: return TrC("month", "August");
        case 8: return TrC("month", "September");  case 9: return TrC("month", "October");
        case 10: return TrC("month", "November");  default: return TrC("month", "December");
    }
}

// tm_wday: 0 is Sunday.
std::string WeekdayName(int weekday, bool abbreviated) {
    if (weekday < 0 || weekday > 6) return {};
    if (abbreviated) {
        switch (weekday) {
            case 1: return TrC("weekday", "Mo");  case 2: return TrC("weekday", "Tu");
            case 3: return TrC("weekday", "We");  case 4: return TrC("weekday", "Th");
            case 5: return TrC("weekday", "Fr");  case 6: return TrC("weekday", "Sa");
            default: return TrC("weekday", "Su");
        }
    }
    switch (weekday) {
        case 1: return TrC("weekday-long", "Monday");    case 2: return TrC("weekday-long", "Tuesday");
        case 3: return TrC("weekday-long", "Wednesday"); case 4: return TrC("weekday-long", "Thursday");
        case 5: return TrC("weekday-long", "Friday");    case 6: return TrC("weekday-long", "Saturday");
        default: return TrC("weekday-long", "Sunday");
    }
}

std::string Padded(int value, size_t width) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    if (digits.size() < width) digits.insert(0, width - digits.size(), '0');
    return value < 0 ? "-" + digits : digits;
}

std::tm LocalTime(std::time_t when) {
    std::tm out{};
#if defined(_WIN32)
    localtime_s(&out, &when);
#else
    localtime_r(&when, &out);
#endif
    return out;
}

}  // namespace

void UltraLocalisation::SetFormatSource(FormatSource source) {
    FormatState& st = Formats();
    std::lock_guard lock(st.mutex);
    st.source = source;
}

UltraLocalisation::FormatSource UltraLocalisation::GetFormatSource() {
    FormatState& st = Formats();
    std::lock_guard lock(st.mutex);
    return st.source;
}

UltraLocalisation::LocaleFormats UltraLocalisation::LanguageFormats(std::string_view language) {
    return CldrFormats(language.empty() ? std::string_view("en") : language);
}

std::optional<UltraLocalisation::LocaleFormats> UltraLocalisation::SystemFormats() {
    FormatState& st = Formats();
    std::lock_guard lock(st.mutex);
    if (!st.read && !st.overridden) {
        st.system = ReadPlatformFormats();
        st.read = true;
    }
    return st.system;
}

void UltraLocalisation::RefreshSystemFormats() {
    FormatState& st = Formats();
    std::lock_guard lock(st.mutex);
    if (st.overridden) return;
    st.read = false;
    st.system.reset();
}

void UltraLocalisation::OverrideSystemFormats(std::optional<LocaleFormats> formats) {
    FormatState& st = Formats();
    std::lock_guard lock(st.mutex);
    st.overridden = formats.has_value();
    st.system = std::move(formats);
    st.read = st.overridden;
}

UltraLocalisation::LocaleFormats UltraLocalisation::CurrentFormats() {
    if (GetFormatSource() == FormatSource::System)
        if (std::optional<LocaleFormats> system = SystemFormats()) return *system;
    return CldrFormats(CurrentLanguage());
}

namespace {
UltraLocalisation::LocaleFormats FormatsFor(std::string_view language) {
    return language.empty() ? UltraLocalisation::CurrentFormats() : CldrFormats(language);
}
}  // namespace

std::string UltraLocalisation::DecimalSeparator(std::string_view language) { return FormatsFor(language).decimal; }
std::string UltraLocalisation::GroupSeparator(std::string_view language) { return FormatsFor(language).group; }

std::string UltraLocalisation::FormatNumber(double value, int decimals, bool grouped, std::string_view language) {
    return NumberText(value, decimals, grouped, FormatsFor(language));
}

std::string UltraLocalisation::FormatNumber(double value, int decimals, bool grouped, const LocaleFormats& formats) {
    return NumberText(value, decimals, grouped, formats);
}

std::string UltraLocalisation::FormatInteger(long long value) {
    const LocaleFormats f = CurrentFormats();
    const unsigned long long magnitude = value < 0 ? 0ull - static_cast<unsigned long long>(value)
                                                   : static_cast<unsigned long long>(value);
    const std::string digits = GroupDigits(std::to_string(magnitude), f);
    return value < 0 ? "-" + digits : digits;
}

std::string UltraLocalisation::FormatPercent(double fraction, int decimals) {
    const LocaleFormats f = CurrentFormats();
    const std::string number = NumberText(fraction * 100.0, decimals, true, f);
    std::string out = f.percent.find('#') == std::string::npos ? std::string("#%") : f.percent;
    out.replace(out.find('#'), 1, number);
    return out;
}

std::string UltraLocalisation::FormatFileSize(unsigned long long bytes, int decimals) {
    using LocalisationDetail::Substitute;
    const LocaleFormats formats = CurrentFormats();
    if (bytes < 1024) {
        const std::string number = decimals >= 0 ? NumberText(static_cast<double>(bytes), decimals, true, formats)
                                                 : FormatInteger(static_cast<long long>(bytes));
        return Substitute(TrC("file size", "{0} B"), {number});
    }
    double value = static_cast<double>(bytes) / 1024.0;
    int unit = 0;   // KB, MB, GB, TB, PB
    while (value >= 1024.0 && unit < 4) { value /= 1024.0; ++unit; }
    std::string number;
    if (decimals >= 0) {
        number = NumberText(value, decimals, true, formats);
    } else {
        // One decimal below a hundred, none on a whole number: "1,5 MB", "96 MB", "512 KB".
        const double tenths = std::round(value * 10.0) / 10.0;
        const bool whole = value >= 100.0 || tenths == std::floor(tenths);
        number = NumberText(whole ? std::round(value) : tenths, whole ? 0 : 1, true, formats);
    }
    switch (unit) {
        case 0: return Substitute(TrC("file size", "{0} KB"), {number});
        case 1: return Substitute(TrC("file size", "{0} MB"), {number});
        case 2: return Substitute(TrC("file size", "{0} GB"), {number});
        case 3: return Substitute(TrC("file size", "{0} TB"), {number});
        default: return Substitute(TrC("file size", "{0} PB"), {number});
    }
}

std::string UltraLocalisation::FormatDatePattern(const std::tm& when, std::string_view pattern,
                                                 const LocaleFormats& formats) {
    const bool hasDay = pattern.find('d') != std::string_view::npos;
    std::string out;
    for (size_t i = 0; i < pattern.size();) {
        const char c = pattern[i];
        if (c == '\'') {
            if (i + 1 < pattern.size() && pattern[i + 1] == '\'') { out += '\''; i += 2; continue; }
            size_t j = i + 1;
            for (; j < pattern.size(); ++j) {
                if (pattern[j] != '\'') { out += pattern[j]; continue; }
                if (j + 1 < pattern.size() && pattern[j + 1] == '\'') { out += '\''; ++j; continue; }
                break;
            }
            i = j + 1;
            continue;
        }
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) { out += c; ++i; continue; }
        size_t run = 1;
        while (i + run < pattern.size() && pattern[i + run] == c) ++run;
        i += run;
        const int hour = when.tm_hour;
        switch (c) {
            case 'y': case 'Y': case 'u':
                out += run == 2 ? Padded((when.tm_year + 1900) % 100, 2) : std::to_string(when.tm_year + 1900);
                break;
            case 'M': case 'L':
                if (run <= 2) out += Padded(when.tm_mon + 1, run);
                else out += MonthName(when.tm_mon, run == 3, c == 'M' && hasDay);
                break;
            case 'd': out += Padded(when.tm_mday, std::min<size_t>(run, 2)); break;
            case 'E': case 'c': case 'e':
                if ((c == 'c' || c == 'e') && run <= 2) out += std::to_string(when.tm_wday == 0 ? 7 : when.tm_wday);
                else out += WeekdayName(when.tm_wday, run < 4);
                break;
            case 'H': out += Padded(hour, std::min<size_t>(run, 2)); break;
            case 'k': out += Padded(hour == 0 ? 24 : hour, std::min<size_t>(run, 2)); break;
            case 'h': out += Padded(hour % 12 == 0 ? 12 : hour % 12, std::min<size_t>(run, 2)); break;
            case 'K': out += Padded(hour % 12, std::min<size_t>(run, 2)); break;
            case 'm': out += Padded(when.tm_min, std::min<size_t>(run, 2)); break;
            case 's': out += Padded(when.tm_sec, std::min<size_t>(run, 2)); break;
            case 'a': case 'b': case 'B': out += hour < 12 ? formats.am : formats.pm; break;
            default: break;   // an era, a zone, a week: left out
        }
    }
    // What a left-out field leaves: a doubled or an end space.
    std::string tidy;
    for (char c : out) {
        if (c == ' ' && (tidy.empty() || tidy.back() == ' ')) continue;
        tidy += c;
    }
    while (!tidy.empty() && tidy.back() == ' ') tidy.pop_back();
    return tidy;
}

std::string UltraLocalisation::FormatDate(const std::tm& when, DateStyle style) {
    const LocaleFormats f = CurrentFormats();
    const std::string& pattern = style == DateStyle::Short ? f.shortDate : style == DateStyle::Medium ? f.mediumDate
                               : style == DateStyle::Long ? f.longDate : f.fullDate;
    return FormatDatePattern(when, pattern, f);
}

std::string UltraLocalisation::FormatDate(std::time_t when, DateStyle style) { return FormatDate(LocalTime(when), style); }

std::string UltraLocalisation::FormatTime(const std::tm& when, TimeStyle style) {
    const LocaleFormats f = CurrentFormats();
    return FormatDatePattern(when, style == TimeStyle::Short ? f.shortTime : f.mediumTime, f);
}

std::string UltraLocalisation::FormatTime(std::time_t when, TimeStyle style) { return FormatTime(LocalTime(when), style); }

std::string UltraLocalisation::FormatDateTime(std::time_t when, DateStyle date, TimeStyle time) {
    const std::tm local = LocalTime(when);
    return FormatDate(local, date) + " " + FormatTime(local, time);
}

namespace {

// A TR35 pattern without its day ('d') or its year ('y'), for a month on
// its own and a day without its year: the region's medium date with one
// field taken out, and the separator that goes with it - "d. MMM yyyy" is
// "MMM yyyy" and "d. MMM", "MMM d, yyyy" is "MMM yyyy" and "MMM d",
// "y年M月d日" is "y年M月" and "M月d日", "d MMM yyyy 'г'." is
// "MMM yyyy 'г'." and "d MMM".
std::string PatternWithout(const std::string& pattern, char field) {
    struct Piece { std::string text; bool isField; char letter; };
    std::vector<Piece> pieces;
    for (size_t i = 0; i < pattern.size();) {
        const char c = pattern[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            size_t n = 1;
            while (i + n < pattern.size() && pattern[i + n] == c) ++n;
            pieces.push_back({pattern.substr(i, n), true, c});
            i += n;
            continue;
        }
        // A literal: quoted text and the unquoted characters around it, up to the next field
        std::string literal;
        while (i < pattern.size()) {
            const char l = pattern[i];
            if ((l >= 'a' && l <= 'z') || (l >= 'A' && l <= 'Z')) break;
            if (l == '\'') {
                literal += l;
                ++i;
                while (i < pattern.size()) {
                    literal += pattern[i];
                    if (pattern[i++] == '\'') {
                        if (i < pattern.size() && pattern[i] == '\'') { literal += pattern[i++]; continue; }
                        break;
                    }
                }
                continue;
            }
            literal += l;
            ++i;
        }
        pieces.push_back({literal, false, 0});
    }
    auto matches = [field](const Piece& piece) { return piece.isField && (piece.letter == field || (field == 'y' && piece.letter == 'u')); };
    size_t at = pieces.size();
    for (size_t i = 0; i < pieces.size(); ++i) if (matches(pieces[i])) { at = i; break; }
    if (at == pieces.size()) return pattern;
    const bool literalBefore = at > 0 && !pieces[at - 1].isField;
    const bool literalAfter = at + 1 < pieces.size() && !pieces[at + 1].isField;
    const bool afterIsLast = literalAfter && at + 2 == pieces.size();
    std::vector<bool> drop(pieces.size(), false);
    drop[at] = true;
    if (field == 'd' || at == 0) {
        // A day, or a year in front ("y年", "y. "), takes the separator after it
        if (literalAfter) drop[at + 1] = true;
        else if (literalBefore) drop[at - 1] = true;
    } else {
        // A year after the month takes the separator before it, and a mark after it ("'г'.") - but
        // not a dot that ends the month or the day before it ("d. M. yyyy" is "d. M.", "28.11.")
        if (literalBefore) {
            if (pieces[at - 1].text[0] == '.') pieces[at - 1].text = ".";
            else drop[at - 1] = true;
        }
        if (afterIsLast) drop[at + 1] = true;
    }
    std::string out;
    for (size_t i = 0; i < pieces.size(); ++i) if (!drop[i]) out += pieces[i].text;
    while (!out.empty() && (out.back() == ' ' || out.back() == ',')) out.pop_back();
    while (!out.empty() && (out.front() == ' ' || out.front() == ',')) out.erase(out.begin());
    return out;
}

}  // namespace

std::string UltraLocalisation::MonthYearPattern(const LocaleFormats& formats) { return PatternWithout(formats.mediumDate, 'd'); }
std::string UltraLocalisation::MonthDayPattern(const LocaleFormats& formats) { return PatternWithout(formats.mediumDate, 'y'); }

std::string UltraLocalisation::FormatMonthYear(const std::tm& when) {
    const LocaleFormats f = CurrentFormats();
    return FormatDatePattern(when, MonthYearPattern(f), f);
}

std::string UltraLocalisation::FormatMonthDay(const std::tm& when) {
    const LocaleFormats f = CurrentFormats();
    return FormatDatePattern(when, MonthDayPattern(f), f);
}

bool UltraLocalisation::ParseNumber(std::string_view text, double& out, std::string_view language) {
    const LocaleFormats symbols = FormatsFor(language);
    const char decimal = symbols.decimal.size() == 1 ? symbols.decimal[0] : '.';
    const char groupChar = symbols.group.size() == 1 ? symbols.group[0] : '\0';   // "." or "," when it is one
    // Spaces and apostrophes of grouping out, U+2212 to "-".
    std::string s;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == ' ' || c == '\t' || c == '\'') { ++i; continue; }
        if (text.compare(i, 2, kNoBreakSpace) == 0) { i += 2; continue; }
        if (text.compare(i, 3, kNarrowNoBreakSpace) == 0 || text.compare(i, 3, kApostrophe) == 0 ||
            text.compare(i, 3, "\xE2\x80\x89") == 0) { i += 3; continue; }   // and U+2009 thin space
        if (text.compare(i, 3, "\xE2\x88\x92") == 0) { s += '-'; i += 3; continue; }
        s += static_cast<char>(c);
        ++i;
    }
    size_t start = (!s.empty() && (s[0] == '-' || s[0] == '+')) ? 1 : 0;
    if (start == s.size()) return false;
    for (size_t i = start; i < s.size(); ++i)
        if (!(std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == ',')) return false;
    // Which of "." and "," is the decimal point.
    const size_t dots = static_cast<size_t>(std::count(s.begin(), s.end(), '.'));
    const size_t commas = static_cast<size_t>(std::count(s.begin(), s.end(), ','));
    char point = '\0';
    if (dots && commas) {
        point = s.find_last_of(".,") == s.rfind('.') ? '.' : ',';
        if ((point == '.' ? dots : commas) > 1) return false;
    } else if (dots + commas == 1) {
        const char only = dots ? '.' : ',';
        const size_t at = s.find(only);
        const size_t after = s.size() - at - 1;
        // "1.234" in German is a thousand and more; "1.5" is one and a half.
        const bool grouping = only != decimal && only == groupChar && after == 3 && at > start;
        point = grouping ? '\0' : only;
    }
    std::string plain;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '.' || s[i] == ',') { if (s[i] == point) plain += '.'; continue; }
        plain += s[i];
    }
    if (plain.empty() || plain == "-" || plain == "+" || plain == ".") return false;
    std::istringstream in(plain);
    in.imbue(std::locale::classic());
    double v = 0.0;
    in >> v;
    if (in.fail() || in.peek() != std::char_traits<char>::eof()) return false;
    out = v;
    return true;
}

}  // namespace UltraCanvas
