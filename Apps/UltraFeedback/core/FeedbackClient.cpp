// Apps/UltraFeedback/core/FeedbackClient.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "FeedbackClient.h"

#include "FeedbackProductsData.h"   // generated: kBuiltInProductsJson (CMakeLists.txt)

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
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

// A file sent or fetched: the one call that is not JSON, so not the
// account client's (which also stops at a megabyte). `sent` set: a POST of
// those bytes; else a GET.
struct FileReply {
    int status = 0;
    std::vector<uint8_t> body;
    std::string error;
};

FileReply FileCall(const std::string& url, const std::string& token, const std::vector<uint8_t>* sent) {
    FileReply out;
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    UltraNetHttpRequest request;
    request.url = url;
    request.method = sent ? UltraNetHttpMethod::Post : UltraNetHttpMethod::Get;
    request.options.httpsOnlyRedirects = true;
    request.options.maxReceiveSize = int64_t(64) << 20;
    if (!token.empty()) request.headers.Set("Authorization", "Bearer " + token);
    if (sent) {
        request.headers.Set("Content-Type", "application/octet-stream");
        request.body = *sent;
    }
    UltraNetResponse response;
    const UltraNetResult r = UltraNet_HttpRequest(request, response);
    out.status = response.statusCode;
    out.body.assign(response.body.begin(), response.body.end());
    if (!r && r.code != UltraNetResultCode::HttpError) out.error = r.message.empty() ? "no answer" : r.message;
    if (!response.IsComplete()) out.error = response.transferError;
    return out;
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
    p.internal = v.Get("internal").GetBoolean(false);
    p.retired = v.Get("retired").GetBoolean(false);
    p.assignee = v.Get("assignee").GetString();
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

Attachment AttachmentOf(const JSONValue& a) {
    return Attachment{a.Get("id").GetInteger(0), a.Get("name").GetString(), a.Get("size").GetInteger(0), a.Get("readable").GetBoolean(false)};
}

// What a file call that failed says.
Error FileError(const FileReply& reply) {
    if (!reply.error.empty() && reply.status == 0) return Error{"network", Tr("The feedback service could not be reached"), 0};
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(std::string(reply.body.begin(), reply.body.end()))) {
        const std::string code = v->Get("error").GetString();
        if (!code.empty()) error.code = code;
        error.message = v->Get("error_description").GetString();
    }
    if (error.message.empty()) error.message = Tr("The feedback service refused the request");
    return error;
}

Result<std::vector<uint8_t>> Fetched(const FileReply& reply) {
    if (reply.status >= 200 && reply.status < 300 && reply.error.empty()) return Result<std::vector<uint8_t>>::Succeed(reply.body);
    return Result<std::vector<uint8_t>>::Fail(FileError(reply));
}

Help HelpOf(const JSONValue& v) {
    Help help;
    help.channel = v.Get("channel").GetString();
    help.aboutKind = v.Get("about").Get("kind").GetString();
    help.aboutId = v.Get("about").Get("id").GetString();
    help.aboutTitle = v.Get("about").Get("title").GetString();
    help.waitingForYou = v.Get("waiting_for_you").GetBoolean(false);
    help.continues = v.Get("continues").GetInteger(0);
    help.solvedAt = v.Get("solved_at").GetString();
    help.trust = v.Get("trust").GetString();
    help.email = v.Get("email").GetString();
    help.waitingSince = v.Get("waiting_since").GetString();
    help.openedBy = v.Get("opened").Get("name").GetString();
    help.openedSince = v.Get("opened").Get("since").GetString();
    help.closed = v.Get("closed").GetBoolean(false);
    return help;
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
    item.priority = v.Get("priority").GetString();
    item.assignee = v.Get("assignee").GetString();
    item.authorId = v.Get("author_id").GetString();
    item.language = v.Get("language").GetString();
    if (v.Get("help").IsObject()) item.help = HelpOf(v.Get("help"));
    if (v.Get("entries").IsArray())
        for (const JSONValue& e : v.Get("entries").GetElements()) item.entries.push_back(EntryOf(e));
    if (v.Get("attachments").IsArray())
        for (const JSONValue& a : v.Get("attachments").GetElements())
            item.attachments.push_back(AttachmentOf(a));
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
    static const std::vector<std::string> statuses = {"new", "accepted", "clarifying", "confirmed", "under_review", "planned",
                                                      "in_progress", "shipped", "declined", "forwarded", "duplicate"};
    return statuses;
}

// ===========================================================================
// The client
// ===========================================================================
Client::Client(std::string serviceUrl, HttpCall call) : url_(TrimSlash(std::move(serviceUrl))), call_(std::move(call)) {}

Result<std::string> Client::Ask(const std::string& method, const std::string& path, const std::string& token,
                                const std::string& jsonBody) const {
    if (!token.empty())
        if (const auto refused = RefuseAddress(url_)) return Result<std::string>::Fail(*refused);
    const HttpReply reply = call_({method, url_ + path, token.empty() ? std::string() : "Bearer " + token, jsonBody, {}});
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

Result<std::vector<FittingAnswer>> Client::Answers(const std::string& question, const std::string& language) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("q", JSONValue(question));
    body.Set("language", JSONValue(language));
    return Map<std::vector<FittingAnswer>>(Ask("POST", "/v1/help/answers", {}, Serialize(body)), [](const JSONValue& v) {
        std::vector<FittingAnswer> out;
        if (v.Get("answers").IsArray())
            for (const JSONValue& a : v.Get("answers").GetElements()) out.push_back({a.Get("id").GetString(), a.Get("text").GetString()});
        return out;
    });
}

Result<Item> Client::GetItem(int64_t id, const std::string& token) const {
    return Map<Item>(Ask("GET", ItemPath(id), token), ItemOf);
}

Result<Roadmap> Client::GetRoadmap() const {
    return Map<Roadmap>(Ask("GET", "/v1/roadmap", {}), [](const JSONValue& v) {
        return Roadmap{ItemsOf(v.Get("planned")), ItemsOf(v.Get("in_progress")), ItemsOf(v.Get("shipped"))};
    });
}

namespace {
Person PersonOf(const JSONValue& v) {
    return Person{v.Get("id").GetString(), v.Get("name").GetString(), v.Get("mail").GetBoolean(true)};
}
} // namespace

Result<Person> Client::Me(const std::string& token) const {
    return Map<Person>(Ask("GET", "/v1/me", token), PersonOf);
}

Result<Person> Client::SetMail(const std::string& token, bool on) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("mail", JSONValue(on));
    return Map<Person>(Ask("PUT", "/v1/me/settings", token, Serialize(body)), PersonOf);
}

std::string HelpPageUrl(const std::string& serviceUrl, const std::string& about) {
    std::string url = serviceUrl;
    while (!url.empty() && url.back() == '/') url.pop_back();
    const std::string service = "/feedback";
    if (url.size() > service.size() && url.compare(url.size() - service.size(), service.size(), service) == 0) url.resize(url.size() - service.size());
    url += "/help/";
    if (!about.empty()) AddQuery(url, "about", about);
    return url;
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
    body.Set("language", JSONValue(item.language));
    if (item.kind == kHelp) {
        body.Set("about", JSONValue(item.about));
        if (item.continues > 0) body.Set("continues", JSONValue(item.continues));
    }
    JSONValue fields = JSONValue::MakeObject();
    for (const auto& field : item.fields)
        if (!field.second.empty()) fields.Set(field.first, JSONValue(field.second));
    body.Set("fields", std::move(fields));
    return Map<Item>(Ask("POST", "/v1/items", token, Serialize(body)), ItemOf);
}

Result<Attachment> Client::AddAttachment(const std::string& token, int64_t id, const std::string& name,
                                         const std::vector<uint8_t>& bytes) const {
    std::string path = ItemPath(id) + "/attachments";
    AddQuery(path, "name", name);
    const FileReply reply = FileCall(url_ + path, token, &bytes);
    if (reply.status < 200 || reply.status >= 300 || !reply.error.empty()) return Result<Attachment>::Fail(FileError(reply));
    const std::optional<JSONValue> v = ParseObject(std::string(reply.body.begin(), reply.body.end()));
    if (!v) return Result<Attachment>::Fail(ParseError());
    Attachment made = AttachmentOf(*v);
    made.readable = true;
    return Result<Attachment>::Succeed(made);
}

Result<std::vector<uint8_t>> Client::GetAttachment(const std::string& token, int64_t id, int64_t attachmentId) const {
    return Fetched(FileCall(url_ + ItemPath(id) + "/attachments/" + std::to_string(attachmentId), token, nullptr));
}

Result<ItemPage> Client::MyItems(const std::string& token) const {
    return Map<ItemPage>(Ask("GET", "/v1/me/items?help=1", token), PageOf);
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
// The team's side
// ===========================================================================
const std::vector<std::string>& Priorities() {
    static const std::vector<std::string> priorities = {"", "low", "normal", "high", "urgent"};
    return priorities;
}

const std::vector<std::string>& StatusesOf(const std::string& kind) {
    static const std::vector<std::string> error = {"new", "accepted", "clarifying", "confirmed", "planned", "in_progress",
                                                   "shipped", "declined", "forwarded", "duplicate"};
    static const std::vector<std::string> wish = {"new", "accepted", "clarifying", "under_review", "planned", "in_progress",
                                                  "shipped", "declined", "forwarded", "duplicate"};
    static const std::vector<std::string> inquiry = {"new", "clarifying", "quoted", "accepted", "in_work", "delivered", "declined",
                                                     "forwarded"};
    static const std::vector<std::string> help = {"new", "in_progress", "clarifying", "solved"};
    if (kind == kHelp) return help;
    return kind == "error" ? error : kind == "inquiry" ? inquiry : wish;
}

const std::vector<std::string>& AllStatuses() {
    static const std::vector<std::string> statuses = {"new", "accepted", "clarifying", "confirmed", "under_review", "quoted", "planned",
                                                      "in_progress", "in_work", "shipped", "delivered", "declined", "forwarded",
                                                      "duplicate"};
    return statuses;
}

bool IsClosed(const std::string& status) {
    return status == "shipped" || status == "declined" || status == "duplicate" || status == "delivered" || status == "solved";
}

AdminClient::AdminClient(std::string serviceUrl, std::string token, HttpCall call)
    : url_(TrimSlash(std::move(serviceUrl))), token_(std::move(token)), call_(std::move(call)) {}

std::optional<Error> RefuseAddress(const std::string& url) {
    if (UltraAccount::MayCarryASignIn(url)) return std::nullopt;
    return Error{"address", Tr("The service's address has to begin with https://, because your sign-in is sent to it"), 0};
}

std::string FullAddress(const std::string& typed) {
    if (typed.empty() || typed.find("://") != std::string::npos) return typed;
    for (const char* here : {"127.0.0.1", "localhost"})
        if (typed.rfind(here, 0) == 0) return "http://" + typed;
    return "https://" + typed;
}

Result<std::string> AdminClient::Ask(const std::string& method, const std::string& path, const std::string& jsonBody) const {
    if (token_.empty())
        return Result<std::string>::Fail(Error{"unauthorized", Tr("Sign in with your operator account first"), 401});
    if (const auto refused = RefuseAddress(url_)) return Result<std::string>::Fail(*refused);
    const HttpReply reply = call_({method, url_ + path, "Bearer " + token_, jsonBody, {}});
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

Result<StaffSession> AdminClient::SignIn(const std::string& signInUrl, const std::string& email, const std::string& password,
                                         const std::string& code, const HttpCall& call) {
    using R = Result<StaffSession>;
    if (const auto refused = RefuseAddress(signInUrl)) return R::Fail(*refused);
    JSONValue body = JSONValue::MakeObject();
    body.Set("email", JSONValue(email));
    body.Set("password", JSONValue(password));
    std::string plain;
    for (char c : code)
        if (c != ' ') plain.push_back(c);
    if (!plain.empty()) {
        bool digits = plain.size() == 6;
        for (unsigned char c : plain) digits = digits && std::isdigit(c) != 0;
        body.Set(digits ? "totp" : "recovery_code", JSONValue(plain));
    }
    const HttpReply reply = call({"POST", TrimSlash(signInUrl) + "/v1/operators/signin", {}, Serialize(body), {}});
    if (!reply.error.empty() && reply.status == 0)
        return R::Fail(Error{"network", Tr("The sign-in service could not be reached"), 0});
    const std::optional<JSONValue> v = ParseObject(reply.body);
    if (reply.status < 200 || reply.status >= 300) {
        Error error{"error", {}, reply.status};
        if (v) {
            const std::string name = v->Get("error").GetString();
            if (!name.empty()) error.code = name;
            error.message = v->Get("error_description").GetString();
        }
        if (error.message.empty()) error.message = Tr("The sign-in was refused");
        return R::Fail(error);
    }
    if (!v) return R::Fail(Error{"parse", Tr("The sign-in service's answer could not be read"), 0});
    StaffSession session;
    session.token = v->Get("token").GetString();
    session.name = v->Get("operator").Get("name").GetString();
    session.role = v->Get("operator").Get("role").GetString();
    session.hours = static_cast<int>(v->Get("hours").GetInteger(0));
    if (session.token.empty()) return R::Fail(Error{"parse", Tr("The sign-in answered no session"), 0});
    return R::Succeed(session);
}

Result<bool> AdminClient::SignOut(const std::string& signInUrl, const std::string& token, const HttpCall& call) {
    using R = Result<bool>;
    if (token.empty() || TrimSlash(signInUrl).empty()) return R::Succeed(false);
    if (const auto refused = RefuseAddress(signInUrl)) return R::Fail(*refused);
    const HttpReply reply = call({"POST", TrimSlash(signInUrl) + "/v1/operators/signout", "Bearer " + token, "{}", {}});
    if (!reply.error.empty() && reply.status == 0)
        return R::Fail(Error{"network", Tr("The sign-in service could not be reached"), 0});
    const std::optional<JSONValue> v = ParseObject(reply.body);
    if (reply.status < 200 || reply.status >= 300) {
        Error error{"error", {}, reply.status};
        if (v) {
            const std::string name = v->Get("error").GetString();
            if (!name.empty()) error.code = name;
            error.message = v->Get("error_description").GetString();
        }
        if (error.message.empty()) error.message = Tr("The sign-out was refused");
        return R::Fail(error);
    }
    return R::Succeed(v && v->Get("signed_out").GetBoolean(false));
}

Result<Staff> AdminClient::Me() const {
    return Map<Staff>(Ask("GET", "/v1/admin/me"), [](const JSONValue& v) {
        Staff staff{v.Get("id").GetString(), v.Get("name").GetString(), v.Get("role").GetString(), {}};
        if (v.Get("permissions").IsArray())
            for (const JSONValue& p : v.Get("permissions").GetElements()) staff.permissions.push_back(p.GetString());
        return staff;
    });
}

// What the service says the roles allow; a service from before there could
// be several of them names the one role.
bool Staff::MayWrite() const {
    if (permissions.empty()) return role == "admin" || role == "support" || role == "reviewer";
    return std::find(permissions.begin(), permissions.end(), "feedback.answer") != permissions.end();
}

Result<ItemPage> AdminClient::Items(const AdminListing& asked) const {
    const Listing& listing = asked.listing;
    std::string path = "/v1/admin/items";
    AddQuery(path, "kind", listing.kind);
    AddQuery(path, "product", listing.product);
    AddQuery(path, "status", listing.status);
    AddQuery(path, "q", listing.query);
    AddQuery(path, "sort", listing.sort);
    if (asked.byAssignee) {
        // Nobody's items are asked for with an empty value, which AddQuery leaves out.
        path += path.find('?') == std::string::npos ? '?' : '&';
        path += "assignee=" + Escaped(asked.assignee);
        if (asked.orNobody) AddQuery(path, "or_nobody", "1");
    }
    if (asked.help) AddQuery(path, "help", "1");
    if (listing.offset > 0) AddQuery(path, "offset", std::to_string(listing.offset));
    AddQuery(path, "limit", std::to_string(listing.limit));
    return Map<ItemPage>(Ask("GET", path), PageOf);
}

Result<Item> AdminClient::GetItem(int64_t id) const {
    return Map<Item>(Ask("GET", "/v1/admin/items/" + std::to_string(id)), ItemOf);
}

Result<Item> AdminClient::Update(int64_t id, const ItemChange& change) const {
    JSONValue body = JSONValue::MakeObject();
    auto set = [&body](const char* name, const std::optional<std::string>& value) {
        if (value) body.Set(name, JSONValue(*value));
    };
    set("status", change.status);
    set("priority", change.priority);
    set("assignee", change.assignee);
    if (change.assignee) set("assignee_was", change.assigneeWas);
    set("release_target", change.releaseTarget);
    set("kind", change.kind);
    set("product", change.product);
    set("product_other", change.productOther);
    set("component", change.component);
    set("title", change.title);
    if (change.isPrivate) body.Set("private", JSONValue(*change.isPrivate));
    return Map<Item>(Ask("PUT", "/v1/admin/items/" + std::to_string(id), Serialize(body)), ItemOf);
}

Result<Entry> AdminClient::AddComment(int64_t id, const std::string& text, bool internal, const std::string& status, int64_t after) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("body", JSONValue(text));
    body.Set("internal", JSONValue(internal));
    if (!status.empty()) body.Set("status", JSONValue(status));
    if (after >= 0) body.Set("after", JSONValue(after));
    return Map<Entry>(Ask("POST", "/v1/admin/items/" + std::to_string(id) + "/comments", Serialize(body)), EntryOf);
}

Result<std::string> AdminClient::Open(int64_t id) const {
    return Map<std::string>(Ask("POST", "/v1/admin/items/" + std::to_string(id) + "/open", "{}"),
                            [](const JSONValue& v) { return v.Get("opened").Get("name").GetString(); });
}

Result<Item> AdminClient::Begin(const std::string& account, const std::string& title, const std::string& text, const std::string& about) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("account", JSONValue(account));
    body.Set("title", JSONValue(title));
    body.Set("body", JSONValue(text));
    body.Set("about", JSONValue(about));
    return Map<Item>(Ask("POST", "/v1/admin/conversations", Serialize(body)), ItemOf);
}

Result<Item> AdminClient::Merge(int64_t id, int64_t into) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("into", JSONValue(into));
    return Map<Item>(Ask("POST", "/v1/admin/items/" + std::to_string(id) + "/merge", Serialize(body)), ItemOf);
}

Result<Item> AdminClient::Forward(int64_t id, const std::string& to, const std::string& note) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("to", JSONValue(to));
    body.Set("note", JSONValue(note));
    return Map<Item>(Ask("POST", "/v1/admin/items/" + std::to_string(id) + "/forward", Serialize(body)), ItemOf);
}

Result<std::vector<Product>> AdminClient::Products() const {
    return Map<std::vector<Product>>(Ask("GET", "/v1/admin/products"), [](const JSONValue& v) {
        std::vector<Product> out;
        if (v.Get("products").IsArray())
            for (const JSONValue& p : v.Get("products").GetElements()) out.push_back(ProductOf(p));
        return out;
    });
}

Result<Product> AdminClient::PutProduct(const Product& product) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("name", JSONValue(product.name));
    body.Set("kind", JSONValue(product.kind));
    body.Set("description", JSONValue(product.description));
    body.Set("icon", JSONValue(product.icon));
    body.Set("internal", JSONValue(product.internal));
    body.Set("retired", JSONValue(product.retired));
    body.Set("assignee", JSONValue(product.assignee));
    JSONValue components = JSONValue::MakeArray();
    for (const std::string& c : product.components) components.Append(JSONValue(c));
    body.Set("components", std::move(components));
    return Map<Product>(Ask("PUT", "/v1/admin/products/" + Escaped(product.id), Serialize(body)), ProductOf);
}

namespace {
StandardReply ReplyOf(const JSONValue& v) {
    StandardReply r;
    r.id = v.Get("id").GetString();
    r.title = v.Get("title").GetString();
    r.body = v.Get("body").GetString();
    r.status = v.Get("status").GetString();
    r.position = static_cast<int>(v.Get("position").GetInteger(0));
    if (v.Get("kinds").IsArray())
        for (const JSONValue& k : v.Get("kinds").GetElements()) r.kinds.push_back(k.GetString());
    if (v.Get("texts").IsObject())
        for (const JSONValue::Member& text : v.Get("texts").GetMembers())
            if (!text.second.GetString().empty()) r.texts[text.first] = text.second.GetString();
    return r;
}
} // namespace

bool StandardReply::For(const std::string& kind) const {
    if (kinds.empty()) return true;
    for (const std::string& k : kinds)
        if (k == kind) return true;
    return false;
}

std::string StandardReply::LanguageFor(const std::string& language) const {
    if (texts.count(language)) return language;
    const std::string base = language.substr(0, language.find('-'));
    if (texts.count(base)) return base;
    // "pt" asked and only "pt-BR" written, or the other way round: closer than English.
    if (base != "en")
        for (const auto& text : texts)
            if (text.first.substr(0, text.first.find('-')) == base) return text.first;
    return "en";
}

const std::string& StandardReply::Text(const std::string& language) const {
    const auto found = texts.find(language);
    return found == texts.end() ? body : found->second;
}

std::string StandardReply::Filled(const std::string& language, const std::string& name, const std::string& title,
                                  const std::string& product) const {
    std::string out = Text(LanguageFor(language));
    const std::pair<const char*, const std::string*> marks[] = {{"{name}", &name}, {"{title}", &title}, {"{product}", &product}};
    for (const auto& mark : marks) {
        const std::string what = mark.first;
        for (size_t at = out.find(what); at != std::string::npos; at = out.find(what, at + mark.second->size()))
            out.replace(at, what.size(), *mark.second);
    }
    return out;
}

Result<std::vector<uint8_t>> AdminClient::GetAttachment(int64_t id, int64_t attachmentId) const {
    return Fetched(FileCall(url_ + ItemPath(id) + "/attachments/" + std::to_string(attachmentId), token_, nullptr));
}

Result<std::vector<StandardReply>> AdminClient::Replies(bool help) const {
    return Map<std::vector<StandardReply>>(Ask("GET", help ? "/v1/admin/replies?help=1" : "/v1/admin/replies"), [](const JSONValue& v) {
        std::vector<StandardReply> out;
        if (v.Get("replies").IsArray())
            for (const JSONValue& r : v.Get("replies").GetElements()) out.push_back(ReplyOf(r));
        return out;
    });
}

Result<StandardReply> AdminClient::PutReply(const StandardReply& reply) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(reply.title));
    body.Set("body", JSONValue(reply.body));
    body.Set("status", JSONValue(reply.status));
    JSONValue kinds = JSONValue::MakeArray();
    for (const std::string& k : reply.kinds) kinds.Append(JSONValue(k));
    body.Set("kinds", std::move(kinds));
    JSONValue texts = JSONValue::MakeObject();
    for (const auto& text : reply.texts) texts.Set(text.first, JSONValue(text.second));
    body.Set("texts", std::move(texts));
    return Map<StandardReply>(Ask("PUT", "/v1/admin/replies/" + Escaped(reply.id), Serialize(body)), ReplyOf);
}

Result<Done> AdminClient::DeleteReply(const std::string& id) const {
    return Nothing(Ask("DELETE", "/v1/admin/replies/" + Escaped(id)));
}

Result<Stats> AdminClient::GetStats() const {
    return Map<Stats>(Ask("GET", "/v1/admin/stats"), [](const JSONValue& v) {
        Stats stats;
        stats.items = static_cast<int>(v.Get("items").GetInteger(0));
        stats.open = static_cast<int>(v.Get("open").GetInteger(0));
        stats.unassigned = static_cast<int>(v.Get("unassigned").GetInteger(0));
        stats.newThisWeek = static_cast<int>(v.Get("new_week").GetInteger(0));
        for (const std::string& kind : Kinds()) {
            stats.byKind.emplace_back(kind, static_cast<int>(v.Get("by_kind").Get(kind).GetInteger(0)));
            stats.openByKind.emplace_back(kind, static_cast<int>(v.Get("open_by_kind").Get(kind).GetInteger(0)));
        }
        for (const std::string& status : AllStatuses())
            stats.byStatus.emplace_back(status, static_cast<int>(v.Get("by_status").Get(status).GetInteger(0)));
        if (v.Get("by_product").IsArray())
            for (const JSONValue& p : v.Get("by_product").GetElements())
                stats.byProduct.push_back(ProductCount{p.Get("product").GetString(), static_cast<int>(p.Get("open").GetInteger(0))});
        return stats;
    });
}

// ----- the settings -----
std::string AdminSettings::DefaultPath(const std::string& application) {
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasDataFolder(application) / "settings.json");
}

AdminSettings AdminSettings::Load(const std::string& pathUtf8) {
    AdminSettings s;
    std::error_code ec;
    if (!fs::exists(UltraCanvas::PathFromUtf8(pathUtf8), ec)) return s;
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::ParseFile(pathUtf8, &parse);
    if (!parse.success || !v.IsObject()) return s;
    if (!v.Get("url").GetString().empty()) s.url = TrimSlash(v.Get("url").GetString());
    if (!v.Get("signin_url").GetString().empty()) s.signInUrl = TrimSlash(v.Get("signin_url").GetString());
    s.token = v.Get("token").GetString();
    s.email = v.Get("email").GetString();
    return s;
}

bool AdminSettings::Save(const std::string& pathUtf8) const {
    const fs::path file = UltraCanvas::PathFromUtf8(pathUtf8);
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    JSONValue v = JSONValue::MakeObject();
    v.Set("url", JSONValue(TrimSlash(url)));
    v.Set("signin_url", JSONValue(TrimSlash(signInUrl)));
    v.Set("token", JSONValue(token));
    v.Set("email", JSONValue(email));
    const fs::path temporary = UltraCanvas::PathFromUtf8(pathUtf8 + ".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        // The user's alone before the token is in it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        const std::string text = Serialize(v) + "\n";
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) return false;
    }
    fs::rename(temporary, file, ec);
    return !ec;
}

AdminSettings AdminSettings::WithEnvironment() const {
    AdminSettings s = *this;
    const std::string url = UltraCanvas::GetEnvUtf8("ULTRAFEEDBACK_ADMIN_URL");
    const std::string signIn = UltraCanvas::GetEnvUtf8("ULTRAFEEDBACK_ADMIN_SIGNIN_URL");
    const std::string token = UltraCanvas::GetEnvUtf8("ULTRAFEEDBACK_ADMIN_TOKEN");
    if (!url.empty()) s.url = TrimSlash(url);
    if (!signIn.empty()) s.signInUrl = TrimSlash(signIn);
    if (!token.empty()) s.token = token;
    return s;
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
