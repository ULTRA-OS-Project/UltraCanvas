// Apps/UltraPress/engine/UltraPressModel.cpp
// The content model: JSON in and out, the site folder, addresses, the page list.
// Version: 0.10.0 - a page's "author" and "modified", StampChanges
// Version: 0.9.2 - the messages of LoadSite and SaveSite through Tr
// Version: 0.9.1 - a page's "tags"
// Version: 0.9.1 - "navigation" in site.json
// Version: 0.9.0 - "output" in site.json, "dark" in theme.json
// Version: 0.8.3 - IsSiteAddress
// Version: 0.8.2 - SitePathText
// Version: 0.7.0 - text in a block: paragraphs, locations, block paths
// Version: 0.5.0 - "hosting" in site.json
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressModel.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <set>
#include <sstream>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::TrF;

namespace UltraPress {

// ----- Block ------------------------------------------------------------------

std::string Block::Text(const std::string& name, const std::string& fallback) const {
    return props[name].GetString(fallback);
}
bool Block::Flag(const std::string& name, bool fallback) const {
    return props[name].GetBoolean(fallback);
}
double Block::Number(const std::string& name, double fallback) const {
    return props[name].GetNumber(fallback);
}
const JSONValue& Block::Items(const std::string& name) const {
    return props[name];
}
Block& Block::Set(const std::string& name, JSONValue value) {
    props.Set(name, std::move(value));
    return *this;
}

// ----- Text in a block ----------------------------------------------------------------

bool IsSiteAddress(const std::string& url) {
    std::string rest;
    if (url.rfind("https://", 0) == 0) rest = url.substr(8);
    else if (url.rfind("http://", 0) == 0) rest = url.substr(7);
    else return false;
    if (rest.empty() || rest.back() == '/') return false;
    const size_t slash = rest.find('/');
    std::string host = slash == std::string::npos ? rest : rest.substr(0, slash);
    const size_t colon = host.find(':');
    if (colon != std::string::npos) host = host.substr(0, colon);
    if (host.empty() || host.front() == '.' || host.back() == '.') return false;
    for (char c : url) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '"' || c == '<' || c == '>') return false;
    }
    return host == "localhost" || host.find('.') != std::string::npos;
}

std::vector<std::string> SplitParagraphs(const std::string& text) {
    std::vector<std::string> out;
    std::string paragraph;
    auto flush = [&]() {
        const size_t start = paragraph.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) { paragraph.clear(); return; }
        const size_t end = paragraph.find_last_not_of(" \t\r\n");
        out.push_back(paragraph.substr(start, end - start + 1));
        paragraph.clear();
    };
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.find_first_not_of(" \t\r") == std::string::npos) flush();
        else {
            if (!paragraph.empty()) paragraph += '\n';
            paragraph += line;
        }
    }
    flush();
    return out;
}

bool SetBlockText(Block& block, const TextLocation& where, const std::string& text) {
    if (where.property.empty()) return false;
    if (where.item >= 0) {
        const JSONValue& items = block.props[where.property];
        if (!items.IsArray() || where.item >= static_cast<int>(items.GetSize())) return false;
        JSONValue copy = JSONValue::MakeArray();
        int index = 0;
        for (const JSONValue& item : items.GetElements()) {
            if (index == where.item) {
                if (where.key.empty()) copy.Append(text);
                else {
                    JSONValue changed = item.IsObject() ? item : JSONValue::MakeObject();
                    if (where.paragraph >= 0) {
                        std::vector<std::string> paragraphs = SplitParagraphs(changed[where.key].GetString());
                        if (where.paragraph >= static_cast<int>(paragraphs.size())) return false;
                        paragraphs[static_cast<size_t>(where.paragraph)] = text;
                        std::string joined;
                        for (const std::string& p : paragraphs) joined += (joined.empty() ? "" : "\n\n") + p;
                        changed.Set(where.key, joined);
                    } else {
                        changed.Set(where.key, text);
                    }
                    copy.Append(changed);
                }
            } else {
                copy.Append(item);
            }
            ++index;
        }
        block.Set(where.property, copy);
        return true;
    }
    if (where.paragraph >= 0) {
        std::vector<std::string> paragraphs = SplitParagraphs(block.Text(where.property));
        if (where.paragraph >= static_cast<int>(paragraphs.size())) return false;
        paragraphs[static_cast<size_t>(where.paragraph)] = text;
        std::string joined;
        for (const std::string& p : paragraphs) joined += (joined.empty() ? "" : "\n\n") + p;
        block.Set(where.property, joined);
        return true;
    }
    block.Set(where.property, text);
    return true;
}

const Block* ResolveBlockPath(const Page& page, const std::string& path) {
    // "blocks[i]" then any number of ".children[j]".
    size_t pos = 0;
    auto readIndex = [&](const std::string& word, int& out) {
        if (path.compare(pos, word.size(), word) != 0) return false;
        pos += word.size();
        if (pos >= path.size() || path[pos] != '[') return false;
        const size_t close = path.find(']', pos);
        if (close == std::string::npos) return false;
        const std::string digits = path.substr(pos + 1, close - pos - 1);
        if (digits.empty() || digits.find_first_not_of("0123456789") != std::string::npos) return false;
        out = std::atoi(digits.c_str());   // locale-ok: digits only
        pos = close + 1;
        return true;
    };
    int index = 0;
    if (!readIndex("blocks", index) || index >= static_cast<int>(page.blocks.size())) return nullptr;
    const Block* block = &page.blocks[static_cast<size_t>(index)];
    while (pos < path.size()) {
        if (path[pos] != '.') return nullptr;
        ++pos;
        if (!readIndex("children", index) || index >= static_cast<int>(block->children.size())) return nullptr;
        block = &block->children[static_cast<size_t>(index)];
    }
    return block;
}

Block* ResolveBlockPath(Page& page, const std::string& path) {
    return const_cast<Block*>(ResolveBlockPath(static_cast<const Page&>(page), path));
}

// ----- Site lookups --------------------------------------------------------------

const Page* Site::FindPage(const std::string& slug) const {
    for (const Page& page : pages) {
        if (page.slug == slug) return &page;
    }
    return nullptr;
}
const Menu* Site::FindMenu(const std::string& name) const {
    for (const Menu& menu : menus) {
        if (menu.name == name) return &menu;
    }
    return nullptr;
}

// ----- JSON ------------------------------------------------------------------------

JSONValue BlockToJson(const Block& block) {
    JSONValue json = JSONValue::MakeObject();
    json.Set("type", block.type);
    json.Set("props", block.props.IsObject() ? block.props : JSONValue::MakeObject());
    if (!block.children.empty()) {
        JSONValue children = JSONValue::MakeArray();
        for (const Block& child : block.children) children.Append(BlockToJson(child));
        json.Set("children", children);
    }
    return json;
}

Block BlockFromJson(const JSONValue& json) {
    Block block;
    block.type = json["type"].GetString();
    block.props = json["props"].IsObject() ? json["props"] : JSONValue::MakeObject();
    for (const JSONValue& child : json["children"].GetElements()) {
        block.children.push_back(BlockFromJson(child));
    }
    return block;
}

JSONValue PageToJson(const Page& page) {
    JSONValue json = JSONValue::MakeObject();
    json.Set("slug", page.slug);
    json.Set("title", page.title);
    json.Set("kind", page.kind);
    json.Set("status", page.status);
    if (!page.date.empty()) json.Set("date", page.date);
    if (!page.modified.empty()) json.Set("modified", page.modified);
    if (!page.author.empty()) json.Set("author", page.author);
    if (!page.language.empty()) json.Set("language", page.language);
    json.Set("template", page.templateName);
    json.Set("pinned", page.pinned);
    if (!page.tags.empty()) {
        JSONValue tags = JSONValue::MakeArray();
        for (const std::string& tag : page.tags) tags.Append(tag);
        json.Set("tags", tags);
    }
    JSONValue seo = JSONValue::MakeObject();
    seo.Set("description", page.seo.description);
    if (!page.seo.image.empty()) seo.Set("image", page.seo.image);
    seo.Set("noindex", page.seo.noindex);
    json.Set("seo", seo);
    JSONValue blocks = JSONValue::MakeArray();
    for (const Block& block : page.blocks) blocks.Append(BlockToJson(block));
    json.Set("blocks", blocks);
    return json;
}

Page PageFromJson(const JSONValue& json) {
    Page page;
    page.slug = json["slug"].GetString();
    page.title = json["title"].GetString();
    page.kind = json["kind"].GetString("page");
    page.status = json["status"].GetString("published");
    page.date = json["date"].GetString();
    page.modified = json["modified"].GetString();
    page.author = json["author"].GetString();
    page.language = json["language"].GetString();
    page.templateName = json["template"].GetString("default");
    page.pinned = json["pinned"].GetBoolean(false);
    for (const JSONValue& tag : json["tags"].GetElements()) {
        if (!tag.GetString().empty()) page.tags.push_back(tag.GetString());
    }
    page.seo.description = json["seo"]["description"].GetString();
    page.seo.image = json["seo"]["image"].GetString();
    page.seo.noindex = json["seo"]["noindex"].GetBoolean(false);
    for (const JSONValue& block : json["blocks"].GetElements()) {
        page.blocks.push_back(BlockFromJson(block));
    }
    return page;
}

static JSONValue MenuItemToJson(const MenuItem& item) {
    JSONValue json = JSONValue::MakeObject();
    json.Set("title", item.title);
    if (!item.page.empty()) json.Set("page", item.page);
    if (!item.url.empty()) json.Set("url", item.url);
    if (!item.children.empty()) {
        JSONValue children = JSONValue::MakeArray();
        for (const MenuItem& child : item.children) children.Append(MenuItemToJson(child));
        json.Set("items", children);
    }
    return json;
}

static MenuItem MenuItemFromJson(const JSONValue& json) {
    MenuItem item;
    item.title = json["title"].GetString();
    item.page = json["page"].GetString();
    item.url = json["url"].GetString();
    for (const JSONValue& child : json["items"].GetElements()) {
        item.children.push_back(MenuItemFromJson(child));
    }
    return item;
}

JSONValue MenusToJson(const std::vector<Menu>& menus) {
    JSONValue json = JSONValue::MakeObject();
    for (const Menu& menu : menus) {
        JSONValue items = JSONValue::MakeArray();
        for (const MenuItem& item : menu.items) items.Append(MenuItemToJson(item));
        json.Set(menu.name, items);
    }
    return json;
}

std::vector<Menu> MenusFromJson(const JSONValue& json) {
    std::vector<Menu> menus;
    for (const auto& [name, items] : json.GetMembers()) {
        Menu menu;
        menu.name = name;
        for (const JSONValue& item : items.GetElements()) menu.items.push_back(MenuItemFromJson(item));
        menus.push_back(std::move(menu));
    }
    return menus;
}

JSONValue ThemeToJson(const Theme& theme) {
    JSONValue json = JSONValue::MakeObject();
    json.Set("name", theme.name);
    JSONValue colors = JSONValue::MakeObject();
    for (const auto& [name, value] : theme.colors) colors.Set(name, value);
    json.Set("colors", colors);
    if (!theme.darkColors.empty()) {
        JSONValue dark = JSONValue::MakeObject();
        for (const auto& [name, value] : theme.darkColors) dark.Set(name, value);
        json.Set("dark", dark);
    }
    json.Set("fontFamily", theme.fontFamily);
    return json;
}

Theme ThemeFromJson(const JSONValue& json) {
    Theme theme;
    theme.name = json["name"].GetString("default");
    for (const auto& [name, value] : json["colors"].GetMembers()) {
        theme.colors.emplace_back(name, value.GetString());
    }
    for (const auto& [name, value] : json["dark"].GetMembers()) {
        theme.darkColors.emplace_back(name, value.GetString());
    }
    theme.fontFamily = json["fontFamily"].GetString("Ubuntu");
    return theme;
}

JSONValue SiteToJson(const Site& site) {
    JSONValue json = JSONValue::MakeObject();
    json.Set("name", site.name);
    json.Set("tagline", site.tagline);
    json.Set("url", site.url);
    json.Set("language", site.language);
    JSONValue languages = JSONValue::MakeArray();
    for (const std::string& language : site.languages) languages.Append(language);
    json.Set("languages", languages);
    json.Set("owner", site.owner);
    json.Set("output", site.output);
    if (site.navigation == "swap") json.Set("navigation", site.navigation);
    if (!site.hosting.account.empty()) {
        json.Set("hosting", JSONValue::MakeObject().Set("account", site.hosting.account).Set("path", site.hosting.path));
    }
    return json;
}

void SiteFromJson(const JSONValue& json, Site& site) {
    site.name = json["name"].GetString();
    site.tagline = json["tagline"].GetString();
    site.url = json["url"].GetString();
    while (!site.url.empty() && site.url.back() == '/') site.url.pop_back();
    site.language = json["language"].GetString("en");
    site.languages.clear();
    for (const JSONValue& language : json["languages"].GetElements()) {
        site.languages.push_back(language.GetString());
    }
    site.owner = json["owner"].GetString();
    site.hosting = Hosting();
    // A site from before the two outputs, or with a value this version does
    // not know, publishes HTML + JavaScript.
    site.output = json["output"].GetString(kOutputHtml) == kOutputWasm ? kOutputWasm : kOutputHtml;
    site.navigation = json["navigation"].GetString("load") == "swap" ? "swap" : "load";
    if (json.Contains("hosting")) {
        site.hosting.account = json["hosting"]["account"].GetString();
        site.hosting.path = json["hosting"]["path"].GetString("/");
        if (site.hosting.path.empty()) site.hosting.path = "/";
    }
}

// ----- The site folder --------------------------------------------------------------

static bool ParseJsonFile(const fs::path& path, JSONValue& out, std::vector<std::string>& errors) {
    UltraCanvas::JSONParseResult result;
    out = UltraCanvas::JSON::ParseFile(UltraCanvas::PathToUtf8(path), &result);
    if (!result.success) {
        errors.push_back(UltraCanvas::PathToUtf8(path) + ": " + result.errorMessage);
        return false;
    }
    return true;
}

bool LoadSite(const std::string& directory, Site& site, std::vector<std::string>& errors) {
    const fs::path dir = UltraCanvas::PathFromUtf8(directory);
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) {
        errors.push_back(TrF("{0}: not a folder", directory));
        return false;
    }
    JSONValue json;
    if (!fs::exists(dir / "site.json", ec)) {
        errors.push_back(TrF("{0}: no site.json", directory));
        return false;
    }
    if (!ParseJsonFile(dir / "site.json", json, errors)) return false;
    site = Site();
    SiteFromJson(json, site);
    if (fs::exists(dir / "theme.json", ec)) {
        if (ParseJsonFile(dir / "theme.json", json, errors)) site.theme = ThemeFromJson(json);
    }
    if (fs::exists(dir / "menus.json", ec)) {
        if (ParseJsonFile(dir / "menus.json", json, errors)) site.menus = MenusFromJson(json);
    }
    const fs::path pagesDir = dir / "pages";
    std::vector<fs::path> pageFiles;
    if (fs::is_directory(pagesDir, ec)) {
        for (const fs::directory_entry& entry : fs::directory_iterator(pagesDir, ec)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") pageFiles.push_back(entry.path());
        }
    }
    std::sort(pageFiles.begin(), pageFiles.end());   // a stable order, whatever the file system gives
    const size_t errorsBefore = errors.size();
    for (const fs::path& file : pageFiles) {
        if (!ParseJsonFile(file, json, errors)) continue;
        Page page = PageFromJson(json);
        if (page.slug.empty()) page.slug = UltraCanvas::PathToUtf8(file.stem());
        site.pages.push_back(std::move(page));
    }
    return errors.size() == errorsBefore;
}

static bool WriteJsonFile(const fs::path& path, const JSONValue& json, std::vector<std::string>& errors) {
    UltraCanvas::JSONSerializeOptions pretty;
    pretty.pretty = true;
    pretty.indentWidth = 2;
    if (!UltraCanvas::JSON::SerializeToFile(UltraCanvas::PathToUtf8(path), json, pretty)) {
        errors.push_back(TrF("{0}: cannot write", UltraCanvas::PathToUtf8(path)));
        return false;
    }
    return true;
}

bool SaveSite(const std::string& directory, const Site& site, std::vector<std::string>& errors) {
    const fs::path dir = UltraCanvas::PathFromUtf8(directory);
    std::error_code ec;
    fs::create_directories(dir / "pages", ec);
    if (ec) {
        errors.push_back(TrF("{0}: cannot create: {1}", directory, ec.message()));
        return false;
    }
    bool ok = WriteJsonFile(dir / "site.json", SiteToJson(site), errors);
    ok = WriteJsonFile(dir / "theme.json", ThemeToJson(site.theme), errors) && ok;
    ok = WriteJsonFile(dir / "menus.json", MenusToJson(site.menus), errors) && ok;
    std::set<std::string> written;
    for (const Page& page : site.pages) {
        const std::string file = page.slug + ".json";
        ok = WriteJsonFile(dir / "pages" / UltraCanvas::PathFromUtf8(file), PageToJson(page), errors) && ok;
        written.insert(file);
    }
    for (const fs::directory_entry& entry : fs::directory_iterator(dir / "pages", ec)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        if (!written.count(UltraCanvas::PathToUtf8(entry.path().filename()))) fs::remove(entry.path(), ec);
    }
    return ok;
}

void StampChanges(const std::string& directory, Site& site, const std::string& today) {
    const fs::path pages = UltraCanvas::PathFromUtf8(directory) / "pages";
    for (Page& page : site.pages) {
        const fs::path file = pages / UltraCanvas::PathFromUtf8(page.slug + ".json");
        std::error_code ec;
        if (!fs::exists(file, ec)) continue;
        JSONValue json;
        std::vector<std::string> unread;   // a file that does not read is SaveSite's to replace, not a change to date
        if (!ParseJsonFile(file, json, unread)) continue;
        Page before = PageFromJson(json);
        if (before.slug.empty()) before.slug = page.slug;
        before.modified = page.modified;
        if (UltraCanvas::JSON::Serialize(PageToJson(before)) != UltraCanvas::JSON::Serialize(PageToJson(page))) page.modified = today;
    }
}

std::string Today() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[16];
    std::strftime(text, sizeof text, "%Y-%m-%d", &local);
    return text;
}

// ----- Addresses -----------------------------------------------------------------------

std::string PagePath(const Page& page) {
    return page.slug == "home" ? std::string("/") : "/" + page.slug + "/";
}

std::string PageUrl(const Site& site, const Page& page) {
    return site.url + PagePath(page);
}

std::string LinkHref(const Site& site, const JSONValue& link) {
    const std::string url = link["url"].GetString();
    if (!url.empty()) return url;
    const std::string slug = link["page"].GetString();
    if (const Page* page = site.FindPage(slug)) return PagePath(*page);
    return std::string();
}

// ----- The page list ---------------------------------------------------------------------

std::vector<const Page*> SortedPages(const Site& site, PageOrder order,
                                     const std::map<std::string, long long>& views) {
    std::vector<const Page*> pages;
    for (const Page& page : site.pages) pages.push_back(&page);
    auto viewsOf = [&](const Page* page) {
        auto it = views.find(page->slug);
        return it == views.end() ? -1LL : it->second;
    };
    std::stable_sort(pages.begin(), pages.end(), [&](const Page* a, const Page* b) {
        if (a->pinned != b->pinned) return a->pinned;
        switch (order) {
            case PageOrder::Alphabetic: return a->title < b->title;
            case PageOrder::MostPopular: return viewsOf(a) > viewsOf(b);
            case PageOrder::Stored: break;
        }
        return false;
    });
    return pages;
}

std::string SitePathText(std::string path) {
#ifdef _WIN32
    std::replace(path.begin(), path.end(), '\\', '/');
#endif
    return path;
}

std::string MakeSlug(const std::string& title) {
    std::string slug;
    bool pendingHyphen = false;
    for (unsigned char c : title) {
        if (std::isalnum(c)) {
            if (pendingHyphen && !slug.empty()) slug += '-';
            pendingHyphen = false;
            slug += static_cast<char>(std::tolower(c));
        } else if (c < 0x80) {
            pendingHyphen = true;     // a space, punctuation: one hyphen between words
        } else {
            pendingHyphen = true;     // a non-ASCII letter: not representable, a word break
        }
    }
    return slug.empty() ? std::string("page") : slug;
}

} // namespace UltraPress
