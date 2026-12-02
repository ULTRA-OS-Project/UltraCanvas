// Apps/UltraFeedback/core/FeedbackClient.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FeedbackClient.h"

#include "FeedbackProductsData.h"   // generated: kBuiltInProductsJson (CMakeLists.txt)

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <filesystem>
#include <optional>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraFeedback {

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

// A value in a query string.
std::string Escaped(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

void AddQuery(std::string& path, const std::string& name, const std::string& value) {
    if (value.empty()) return;
    path += path.find('?') == std::string::npos ? '?' : '&';
    path += name + "=" + Escaped(value);
}

std::string Serialize(const JSONValue& v) {
    return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions());
}

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

Error ParseError() {
    return Error{"parse", Tr("The feedback service's answer could not be read"), 0};
}

Product ProductOf(const JSONValue& v) {
    Product p;
    p.id = v.Get("id").GetString();
    p.name = v.Get("name").GetString();
    p.kind = v.Get("kind").GetString();
    p.description = v.Get("description").GetString();
    p.icon = v.Get("icon").GetString();
    if (v.Get("components").IsArray())
        for (const JSONValue& c : v.Get("components").GetElements()) p.components.push_back(c.GetString());
    return p;
}

// The products of a {"products": [...]} document a person is offered: no
// internal tool, no retired one, nothing without a name.
std::vector<Product> ProductsOf(const JSONValue& document) {
    std::vector<Product> out;
    const JSONValue& list = document.Get("products");
    if (!list.IsArray()) return out;
    for (const JSONValue& v : list.GetElements()) {
        if (v.Get("internal").GetBoolean(false) || v.Get("retired").GetBoolean(false)) continue;
        Product p = ProductOf(v);
        if (!p.id.empty() && !p.name.empty()) out.push_back(std::move(p));
    }
    return out;
}

Entry EntryOf(const JSONValue& v) {
    Entry e;
    e.id = v.Get("id").GetInteger(0);
    e.kind = v.Get("kind").GetString();
    e.authorName = v.Get("author_name").GetString();
    e.body = v.Get("body").GetString();
    e.createdAt = v.Get("created_at").GetString();
    e.staff = v.Get("staff").GetBoolean(false);
    e.own = v.Get("own").GetBoolean(false);
    return e;
}

Item ItemOf(const JSONValue& v) {
    Item item;
    item.id = v.Get("id").GetInteger(0);
    item.kind = v.Get("kind").GetString();
    item.product = v.Get("product").GetString();
    item.productOther = v.Get("product_other").GetString();
    item.component = v.Get("component").GetString();
    item.title = v.Get("title").GetString();
    item.body = v.Get("body").GetString();
    if (v.Get("fields").IsObject())
        for (const JSONValue::Member& field : v.Get("fields").GetMembers())
            item.fields.emplace_back(field.first, field.second.GetString());
    item.status = v.Get("status").GetString();
    item.releaseTarget = v.Get("release_target").GetString();
    item.authorName = v.Get("author_name").GetString();
    item.createdAt = v.Get("created_at").GetString();
    item.updatedAt = v.Get("updated_at").GetString();
    item.duplicateOf = v.Get("duplicate_of").GetInteger(0);
    item.votes = static_cast<int>(v.Get("votes").GetInteger(0));
    item.comments = static_cast<int>(v.Get("comments").GetInteger(0));
    item.unread = static_cast<int>(v.Get("unread").GetInteger(0));
    item.isPrivate = v.Get("private").GetBoolean(false);
    item.own = v.Get("own").GetBoolean(false);
    item.voted = v.Get("voted").GetBoolean(false);
    item.following = v.Get("following").GetBoolean(false);
    if (v.Get("entries").IsArray())
        for (const JSONValue& e : v.Get("entries").GetElements()) item.entries.push_back(EntryOf(e));
    if (v.Get("attachments").IsArray())
        for (const JSONValue& a : v.Get("attachments").GetElements())
            item.attachments.push_back(Attachment{a.Get("id").GetInteger(0), a.Get("name").GetString(), a.Get("size").GetInteger(0)});
    return item;
}

std::vector<Item> ItemsOf(const JSONValue& list) {
    std::vector<Item> out;
    if (!list.IsArray()) return out;
    for (const JSONValue& v : list.GetElements()) out.push_back(ItemOf(v));
    return out;
}

ItemPage PageOf(const JSONValue& v) {
    ItemPage page;
    page.items = ItemsOf(v.Get("items"));
    page.total = static_cast<int>(v.Get("total").GetInteger(static_cast<int64_t>(page.items.size())));
    page.unread = static_cast<int>(v.Get("unread").GetInteger(0));
    return page;
}

template <typename T, typename F>
Result<T> Map(const Result<std::string>& body, F&& read) {
    if (!body) return Result<T>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<T>::Fail(ParseError());
    return Result<T>::Succeed(read(*v));
}

Result<Done> Nothing(const Result<std::string>& body) {
    if (!body) return Result<Done>::Fail(body.error);
    return Result<Done>::Succeed(Done{});
}

std::string ItemPath(int64_t id, const char* rest = "") {
    return "/v1/items/" + std::to_string(id) + rest;
}

fs::path ProductCachePath() {
    return UltraCanvas::UltraCanvasDataFolder(kDataFolderName) / "products.json";
}

} // namespace

std::string Item::Field(const std::string& name) const {
    for (const auto& field : fields)
        if (field.first == name) return field.second;
    return {};
}

const std::vector<std::string>& Kinds() {
    static const std::vector<std::string> kinds = {"error", "feature", "proposal", "inquiry"};
    return kinds;
}

const std::vector<std::string>& BoardStatuses() {
    static const std::vector<std::string> statuses = {"new", "confirmed", "under_review", "planned", "in_progress",
                                                      "shipped", "declined", "duplicate"};
    return statuses;
}

// ===========================================================================
// The client
// ===========================================================================
Client::Client(std::string serviceUrl, HttpCall call) : url_(TrimSlash(std::move(serviceUrl))), call_(std::move(call)) {}

Result<std::string> Client::Ask(const std::string& method, const std::string& path, const std::string& token,
                                const std::string& jsonBody) const {
    const HttpReply reply = call_(method, url_ + path, token.empty() ? std::string() : "Bearer " + token, jsonBody);
    if (!reply.error.empty() && reply.status == 0)
        return Result<std::string>::Fail(Error{"network", Tr("The feedback service could not be reached"), 0});
    if (reply.status >= 200 && reply.status < 300) return Result<std::string>::Succeed(reply.body);
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(reply.body)) {
        const std::string code = v->Get("error").GetString();
        if (!code.empty()) error.code = code;
        error.message = v->Get("error_description").GetString();
    }
    if (error.message.empty()) error.message = Tr("The feedback service refused the request");
    return Result<std::string>::Fail(error);
}

Result<std::vector<Product>> Client::Products() const {
    return Map<std::vector<Product>>(Ask("GET", "/v1/products", {}), [](const JSONValue& v) { return ProductsOf(v); });
}

Result<ItemPage> Client::Items(const Listing& listing, const std::string& token) const {
    std::string path = "/v1/items";
    AddQuery(path, "kind", listing.kind);
    AddQuery(path, "product", listing.product);
    AddQuery(path, "status", listing.status);
    AddQuery(path, "q", listing.query);
    AddQuery(path, "sort", listing.sort);
    if (listing.offset > 0) AddQuery(path, "offset", std::to_string(listing.offset));
    AddQuery(path, "limit", std::to_string(listing.limit));
    return Map<ItemPage>(Ask("GET", path, token), PageOf);
}

Result<std::vector<Item>> Client::Similar(const std::string& title, const std::string& kind) const {
    std::string path = "/v1/items/similar";
    AddQuery(path, "title", title);
    AddQuery(path, "kind", kind);
    return Map<std::vector<Item>>(Ask("GET", path, {}), [](const JSONValue& v) { return ItemsOf(v.Get("items")); });
}

Result<Item> Client::GetItem(int64_t id, const std::string& token) const {
    return Map<Item>(Ask("GET", ItemPath(id), token), ItemOf);
}

Result<Roadmap> Client::GetRoadmap() const {
    return Map<Roadmap>(Ask("GET", "/v1/roadmap", {}), [](const JSONValue& v) {
        return Roadmap{ItemsOf(v.Get("planned")), ItemsOf(v.Get("in_progress")), ItemsOf(v.Get("shipped"))};
    });
}

Result<Person> Client::Me(const std::string& token) const {
    return Map<Person>(Ask("GET", "/v1/me", token), [](const JSONValue& v) {
        return Person{v.Get("id").GetString(), v.Get("name").GetString()};
    });
}

Result<Item> Client::AddItem(const std::string& token, const NewItem& item) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("kind", JSONValue(item.kind));
    body.Set("product", JSONValue(item.product));
    body.Set("product_other", JSONValue(item.productOther));
    body.Set("component", JSONValue(item.component));
    body.Set("title", JSONValue(item.title));
    body.Set("body", JSONValue(item.body));
    body.Set("private", JSONValue(item.isPrivate));
    JSONValue fields = JSONValue::MakeObject();
    for (const auto& field : item.fields)
        if (!field.second.empty()) fields.Set(field.first, JSONValue(field.second));
    body.Set("fields", std::move(fields));
    return Map<Item>(Ask("POST", "/v1/items", token, Serialize(body)), ItemOf);
}

Result<ItemPage> Client::MyItems(const std::string& token) const {
    return Map<ItemPage>(Ask("GET", "/v1/me/items", token), PageOf);
}

Result<ItemPage> Client::Following(const std::string& token) const {
    return Map<ItemPage>(Ask("GET", "/v1/me/following", token), PageOf);
}

Result<Entry> Client::AddComment(const std::string& token, int64_t id, const std::string& text) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("body", JSONValue(text));
    return Map<Entry>(Ask("POST", ItemPath(id, "/comments"), token, Serialize(body)), EntryOf);
}

Result<int> Client::SetVote(const std::string& token, int64_t id, bool on) const {
    return Map<int>(Ask(on ? "PUT" : "DELETE", ItemPath(id, "/vote"), token, "{}"),
                    [](const JSONValue& v) { return static_cast<int>(v.Get("votes").GetInteger(0)); });
}

Result<Done> Client::SetFollow(const std::string& token, int64_t id, bool on) const {
    return Nothing(Ask(on ? "PUT" : "DELETE", ItemPath(id, "/follow"), token, "{}"));
}

Result<Done> Client::MarkSeen(const std::string& token, int64_t id) const {
    return Nothing(Ask("POST", ItemPath(id, "/seen"), token, "{}"));
}

// ===========================================================================
// The product list
// ===========================================================================
std::vector<Product> BuiltInProducts() {
    const std::optional<JSONValue> v = ParseObject(kBuiltInProductsJson);
    return v ? ProductsOf(*v) : std::vector<Product>{};
}

std::vector<Product> CachedProducts() {
    std::error_code ec;
    const fs::path path = ProductCachePath();
    if (!fs::exists(path, ec)) return {};
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::ParseFile(UltraCanvas::PathToUtf8(path), &parse);
    if (!parse.success || !v.IsObject()) return {};
    return ProductsOf(v);
}

void SaveProductCache(const std::vector<Product>& products) {
    JSONValue list = JSONValue::MakeArray();
    for (const Product& p : products) {
        JSONValue v = JSONValue::MakeObject();
        v.Set("id", JSONValue(p.id));
        v.Set("name", JSONValue(p.name));
        v.Set("kind", JSONValue(p.kind));
        v.Set("description", JSONValue(p.description));
        v.Set("icon", JSONValue(p.icon));
        JSONValue components = JSONValue::MakeArray();
        for (const std::string& c : p.components) components.Append(JSONValue(c));
        v.Set("components", std::move(components));
        list.Append(std::move(v));
    }
    JSONValue document = JSONValue::MakeObject();
    document.Set("products", std::move(list));
    std::error_code ec;
    const fs::path path = ProductCachePath();
    fs::create_directories(path.parent_path(), ec);
    UltraCanvas::JSON::SerializeToFile(UltraCanvas::PathToUtf8(path), document, UltraCanvas::JSONSerializeOptions());
}

const Product* FindProduct(const std::vector<Product>& products, const std::string& id) {
    for (const Product& p : products)
        if (p.id == id) return &p;
    return nullptr;
}

} // namespace UltraFeedback
