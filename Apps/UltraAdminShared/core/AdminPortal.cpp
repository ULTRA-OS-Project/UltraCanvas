// Apps/UltraAdminShared/core/AdminPortal.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "AdminPortal.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraAdmin {

namespace {

constexpr int64_t kLargestFile = int64_t(1) << 30;       // a build to try; the store takes half of that
constexpr int64_t kLargestPicture = int64_t(32) << 20;

bool Has(const std::vector<std::string>& list, const std::string& value) { return std::find(list.begin(), list.end(), value) != list.end(); }

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

// A part of a path, or a value in a query.
std::string Escaped(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

std::string Serialize(const JSONValue& v) { return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions()); }

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

template <typename T, typename F>
Result<T> Map(const Result<std::string>& body, F&& read) {
    if (!body) return Result<T>::Fail(body.error);
    const std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<T>::Fail(Error{"parse", Tr("The store's answer could not be read"), 0});
    return Result<T>::Succeed(read(*v));
}

Result<Done> Nothing(const Result<std::string>& body) {
    return body ? Result<Done>::Succeed(Done{}) : Result<Done>::Fail(body.error);
}

template <typename T, typename F>
std::vector<T> ListOf(const JSONValue& list, F&& read) {
    std::vector<T> out;
    if (list.IsArray())
        for (const JSONValue& v : list.GetElements()) out.push_back(read(v));
    return out;
}

std::string TextOf(const JSONValue& v) { return v.GetString(); }

std::vector<std::string> TextsOf(const JSONValue& list) { return ListOf<std::string>(list, TextOf); }

// A request's body, its members one after the other.
struct Body {
    JSONValue v = JSONValue::MakeObject();
    Body& Set(const char* name, const std::string& value) {
        v.Set(name, JSONValue(value));
        return *this;
    }
    Body& SetFlag(const char* name, bool value) {
        v.Set(name, JSONValue(value));
        return *this;
    }
    Body& From(const Source& source) {
        if (source.Empty()) return *this;
        JSONValue from = JSONValue::MakeObject();
        from.Set("kind", JSONValue(source.kind));
        if (!source.id.empty()) from.Set("id", JSONValue(source.id));
        if (!source.reason.empty()) from.Set("reason", JSONValue(source.reason));
        v.Set("from", std::move(from));
        return *this;
    }
    std::string Text() const { return Serialize(v); }
};

void ReadRow(const JSONValue& v, OrderRow& row) {
    row.id = v.Get("id").GetString();
    row.app = v.Get("app").GetString();
    row.name = v.Get("name").GetString();
    row.amount = v.Get("amount").GetString();
    row.currency = v.Get("currency").GetString();
    row.status = v.Get("status").GetString();
    row.statusName = v.Get("status_name").GetString();
    row.cycle = v.Get("cycle").GetString();
    row.email = v.Get("email").GetString();
    row.at = v.Get("at").GetString();
    row.refunded = v.Get("refunded").GetString();
    row.receiptNo = v.Get("receipt_no").GetInteger(0);
}

OrderRow OrderRowOf(const JSONValue& v) {
    OrderRow row;
    ReadRow(v, row);
    return row;
}

HistoryLine HistoryOf(const JSONValue& v) {
    HistoryLine line;
    line.at = v.Get("at").GetString();
    line.by = v.Get("by").GetString();
    line.action = v.Get("action").GetString();
    if (v.Get("detail").IsObject())
        for (const JSONValue::Member& part : v.Get("detail").GetMembers()) {
            const JSONValue& said = part.second;
            line.detail.emplace_back(part.first, said.IsString() ? said.GetString() : Serialize(said));
        }
    return line;
}

RefundRequest RequestOf(const JSONValue& v) {
    RefundRequest r;
    r.id = v.Get("id").GetInteger(0);
    r.conversation = v.Get("conversation").GetInteger(0);
    r.order = v.Get("order").GetString();
    r.name = v.Get("name").GetString();
    r.amount = v.Get("amount").GetString();
    r.currency = v.Get("currency").GetString();
    r.note = v.Get("note").GetString();
    r.askedBy = v.Get("asked_by").GetString();
    r.askedAt = v.Get("asked_at").GetString();
    if (v.Get("revoke").IsBoolean()) r.revoke = v.Get("revoke").GetBoolean(false);
    r.yours = v.Get("yours").GetBoolean(false);
    return r;
}

Order OrderOf(const JSONValue& v) {
    Order o;
    ReadRow(v, o);
    o.publisher = v.Get("publisher").GetString();
    o.publisherSlug = v.Get("publisher_slug").GetString();
    o.opened = v.Get("opened").GetString();
    o.provider = v.Get("provider").GetString();
    o.transaction = v.Get("transaction").GetString();
    o.licenceId = v.Get("licence_id").GetString();
    o.revokedAt = v.Get("revoked_at").GetString();
    o.revokedReason = v.Get("revoked_reason").GetString();
    o.notes = v.Get("notes").GetString();
    o.hasAccount = v.Get("has_account").GetBoolean(false);
    if (const JSONValue& s = v.Get("subscription"); s.IsObject()) {
        o.subscriptionState = s.Get("state").GetString();
        o.paidUntil = s.Get("paid_until").GetString();
        o.validUntil = s.Get("valid_until").GetString();
        o.cancelledAt = s.Get("cancelled_at").GetString();
        o.cancelledBy = s.Get("cancelled_by").GetString();
        o.endDue = s.Get("end_due").GetBoolean(false);
    }
    o.payments = ListOf<Payment>(v.Get("payments"), [](const JSONValue& p) {
        return Payment{p.Get("at").GetString(), p.Get("kind").GetString(), p.Get("name").GetString(), p.Get("amount").GetString(), p.Get("currency").GetString(),
                       p.Get("transaction").GetString(), p.Get("note").GetString(), p.Get("receipt_no").GetInteger(0)};
    });
    o.left = v.Get("left").GetString();
    if (v.Get("limit").IsString()) o.limit = v.Get("limit").GetString();
    if (v.Get("request").IsObject()) o.request = RequestOf(v.Get("request"));
    o.may = TextsOf(v.Get("may"));
    o.history = ListOf<HistoryLine>(v.Get("history"), HistoryOf);
    return o;
}

FactorRemoval RemovalOf(const JSONValue& v) {
    FactorRemoval r;
    r.id = v.Get("id").GetInteger(0);
    r.conversation = v.Get("conversation").GetInteger(0);
    r.account = v.Get("account").GetString();
    r.email = v.Get("email").GetString();
    r.askedBy = v.Get("asked_by").GetString();
    r.askedAt = v.Get("asked_at").GetString();
    r.confirmedBy = v.Get("confirmed_by").GetString();
    r.confirmedAt = v.Get("confirmed_at").GetString();
    r.dueAt = v.Get("due_at").GetString();
    r.waitsFor = v.Get("waits_for").GetString();
    r.again = v.Get("again").GetBoolean(false);
    r.yours = v.Get("yours").GetBoolean(false);
    return r;
}

ConversationRow ConversationOf(const JSONValue& v) {
    return {v.Get("id").GetInteger(0), v.Get("kind").GetString(), v.Get("title").GetString(), v.Get("status").GetString(), v.Get("updated_at").GetString()};
}

Person PersonOf(const JSONValue& v) {
    Person p;
    p.id = v.Get("id").GetString();
    p.email = v.Get("email").GetString();
    p.name = v.Get("name").GetString();
    p.shownName = v.Get("shown_name").GetString();
    p.since = v.Get("since").GetString();
    p.state = v.Get("state").GetString();
    p.eraseAfter = v.Get("erase_after").GetString();
    p.lastSignIn = v.Get("last_sign_in").GetString();
    p.emailVerified = v.Get("email_verified").GetBoolean(false);
    p.isOperator = v.Get("operator").GetBoolean(false);
    p.twoFactor = v.Get("two_factor").Get("on").GetBoolean(false);
    p.twoFactorSince = v.Get("two_factor").Get("since").GetString();
    p.recoveryCodesLeft = static_cast<int>(v.Get("two_factor").Get("recovery_codes_left").GetInteger(0));
    if (v.Get("factor_removal").IsObject()) p.removal = RemovalOf(v.Get("factor_removal"));
    p.browsers = static_cast<int>(v.Get("signed_in").Get("browsers").GetInteger(0));
    p.applications = static_cast<int>(v.Get("signed_in").Get("applications").GetInteger(0));
    p.services = static_cast<int>(v.Get("signed_in").Get("services").GetInteger(0));
    p.source = Source{v.Get("source").Get("kind").GetString(), v.Get("source").Get("id").GetString(), {}};
    p.trust = v.Get("source").Get("trust").GetString();
    p.may = TextsOf(v.Get("may"));
    const JSONValue& storage = v.Get("storage");
    p.storageUsed = storage.Get("used").GetInteger(0);
    p.storageLimit = storage.Get("limit").GetInteger(0);
    p.storageFiles = static_cast<int>(storage.Get("files").GetInteger(0));
    p.storageStopped = storage.Get("stopped").GetString();
    p.storageOwn = storage.Get("own_gigabytes").GetString();
    p.storageUntil = storage.Get("until").GetString();
    p.showsOrders = v.Get("orders").IsArray();
    p.showsConversations = v.Get("conversations").IsArray();
    p.showsPublishers = v.Get("publishers").IsArray();
    p.orders = ListOf<OrderRow>(v.Get("orders"), OrderRowOf);
    p.conversations = ListOf<ConversationRow>(v.Get("conversations"), ConversationOf);
    p.publishers = ListOf<PublisherRow>(v.Get("publishers"), [](const JSONValue& row) {
        return PublisherRow{row.Get("slug").GetString(), row.Get("name").GetString(), row.Get("state").GetString(), row.Get("role").GetString()};
    });
    p.history = ListOf<HistoryLine>(v.Get("history"), HistoryOf);
    return p;
}

void ReadRow(const JSONValue& v, ReportRow& row) {
    row.id = v.Get("id").GetInteger(0);
    row.about = v.Get("about").GetString();
    row.aboutName = v.Get("about_name").GetString();
    row.targetName = v.Get("target_name").GetString();
    row.target = v.Get("target").GetString();
    row.kind = v.Get("kind").GetString();
    row.text = v.Get("text").GetString();
    row.state = v.Get("state").GetString();
    row.stateName = v.Get("state_name").GetString();
    row.at = v.Get("at").GetString();
}

ReportRow ReportRowOf(const JSONValue& v) {
    ReportRow row;
    ReadRow(v, row);
    return row;
}

Report ReportOf(const JSONValue& v) {
    Report r;
    ReadRow(v, r);
    r.reporter = v.Get("reporter").GetString();
    r.findings = v.Get("findings").GetString();
    r.outcome = v.Get("outcome").GetString();
    r.handledBy = v.Get("handled_by").GetString();
    r.handledAt = v.Get("handled_at").GetString();
    if (const JSONValue& a = v.Get("app"); a.IsObject())
        r.app = ReportedApp{a.Get("id").GetString(), a.Get("name").GetString(), a.Get("publisher").GetString(), a.Get("suspend_reason").GetString(),
                            a.Get("url").GetString(), a.Get("suspended").GetBoolean(false), !TextsOf(a.Get("may")).empty()};
    if (const JSONValue& w = v.Get("review"); w.IsObject())
        r.review = ReportedReview{w.Get("id").GetInteger(0), w.Get("app").GetString(), w.Get("app_name").GetString(), w.Get("by").GetString(),
                                  w.Get("title").GetString(), w.Get("text").GetString(), w.Get("at").GetString(), w.Get("removed_at").GetString(),
                                  w.Get("removed_reason").GetString(), static_cast<int>(w.Get("rating").GetInteger(0)), !TextsOf(w.Get("may")).empty()};
    r.publisher = v.Get("publisher").Get("name").GetString();
    r.publisherState = v.Get("publisher").Get("state").GetString();
    r.mayDecide = Has(TextsOf(v.Get("may")), "decide");
    return r;
}

// ----- the desk -----
DeskCell CellOf(const JSONValue& v) {
    DeskCell cell;
    cell.label = v.Get("label").GetString();
    cell.text = v.Get("text").GetString();
    cell.at = v.Get("at").GetString();
    cell.amount = v.Get("amount").GetString();
    cell.currency = v.Get("currency").GetString();
    cell.link = v.Get("link").GetString();
    cell.parts = ListOf<DeskCell>(v.Get("parts"), CellOf);
    cell.open = Target{v.Get("open").Get("kind").GetString(), v.Get("open").Get("id").GetString()};
    return cell;
}

// A name and a cell, both of one object.
std::vector<std::pair<std::string, DeskCell>> NamedCells(const JSONValue& list, const char* name) {
    return ListOf<std::pair<std::string, DeskCell>>(list, [name](const JSONValue& v) { return std::make_pair(v.Get(name).GetString(), CellOf(v)); });
}

std::vector<DeskBadge> BadgesOf(const JSONValue& list) {
    return ListOf<DeskBadge>(list, [](const JSONValue& v) { return DeskBadge{v.Get("label").GetString(), v.Get("tone").GetString()}; });
}

DeskBlock BlockOf(const JSONValue& v) {
    DeskBlock block;
    block.type = v.Get("type").GetString();
    block.title = CellOf(v.Get("title"));
    block.text = v.Get("text").GetString();
    block.tone = v.Get("tone").GetString();
    block.lines = ListOf<DeskCell>(v.Get("lines"), CellOf);
    block.columns = TextsOf(v.Get("columns"));
    block.empty = v.Get("empty").GetString();
    block.more = static_cast<int>(v.Get("more").GetInteger(0));
    block.pictures = NamedCells(v.Get("pictures"), "url");
    block.files = ListOf<DeskFile>(v.Get("files"), [](const JSONValue& f) {
        return DeskFile{f.Get("name").GetString(), f.Get("title").GetString(), f.Get("size").GetString(), f.Get("path").GetString(), f.Get("logged").GetBoolean(false)};
    });
    // The rows of three types, each its own.
    const JSONValue& rows = v.Get("rows");
    if (block.type == "facts") block.facts = NamedCells(rows, "name");
    else if (block.type == "history") block.history = ListOf<HistoryLine>(rows, HistoryOf);
    else block.rows = ListOf<std::vector<DeskCell>>(rows, [](const JSONValue& row) { return ListOf<DeskCell>(row, CellOf); });
    return block;
}

DeskAct ActOf(const JSONValue& v) {
    DeskAct act;
    act.act = v.Get("do").GetString();
    act.name = v.Get("name").GetString();
    act.intro = v.Get("intro").GetString();
    act.tone = v.Get("tone").GetString();
    act.code = v.Get("code").GetBoolean(false);
    act.fields = ListOf<DeskField>(v.Get("fields"), [](const JSONValue& f) {
        DeskField field;
        field.name = f.Get("name").GetString();
        field.label = f.Get("label").GetString();
        field.kind = f.Get("kind").GetString();
        field.value = f.Get("value").GetString();
        field.hint = f.Get("hint").GetString();
        field.required = f.Get("required").GetBoolean(false);
        field.options = NamedCells(f.Get("options"), "id");
        return field;
    });
    return act;
}

DeskLetter LetterOf(const JSONValue& v) {
    DeskLetter letter;
    letter.language = v.Get("language").GetString();
    letter.sender = v.Get("sender").GetString();
    letter.senderAddress = v.Get("sender_address").GetString();
    letter.address = v.Get("address").GetString();
    letter.date = v.Get("date").GetString();
    letter.title = v.Get("title").GetString();
    letter.code = v.Get("code").GetString();
    letter.url = v.Get("url").GetString();
    letter.signature = v.Get("signed").GetString();
    letter.before = TextsOf(v.Get("before"));
    const auto led = [](const JSONValue& part) { return std::make_pair(part.Get("lead").GetString(), part.Get("text").GetString()); };
    letter.after = ListOf<std::pair<std::string, std::string>>(v.Get("after"), led);
    letter.small = led(v.Get("small"));
    letter.modules = TextsOf(v.Get("modules"));
    return letter;
}

std::string DeskPath(const std::string& kind, const std::string& id = {}) {
    return "/v1/desk/" + Escaped(kind) + (id.empty() ? std::string() : "/" + Escaped(id));
}

std::string Listed(const std::string& path, const std::string& state, int offset, int limit) {
    return path + "?state=" + Escaped(state) + "&offset=" + std::to_string(offset) + "&limit=" + std::to_string(limit);
}

std::string PersonPath(const std::string& account, const char* rest) { return "/v1/support/people/" + Escaped(account) + rest; }
std::string OrderPath(const std::string& id, const char* rest = "") { return "/v1/support/orders/" + Escaped(id) + rest; }

} // namespace

bool Operator::May(const std::string& permission) const { return Has(permissions, permission); }
bool Operator::Opens(const std::string& area) const { return Has(areas, area); }
bool Order::May(const std::string& action) const { return Has(may, action); }
bool Person::May(const std::string& action) const { return Has(may, action); }

// ===========================================================================
// The portal
// ===========================================================================
Portal::Portal(std::string portalUrl, std::string token, HttpCall call)
    : url_(TrimSlash(std::move(portalUrl))), token_(std::move(token)), call_(std::move(call)) {}

std::string Portal::FeedbackUrl(const std::string& portalUrl) { return TrimSlash(portalUrl) + "/feedback"; }

Result<std::string> Portal::Ask(const std::string& method, const std::string& path, const std::string& jsonBody, int64_t largest) const {
    using R = Result<std::string>;
    if (token_.empty()) return R::Fail(Error{"unauthorized", Tr("Sign in with your operator account first"), 401});
    if (const auto refused = UltraFeedback::RefuseAddress(url_)) return R::Fail(*refused);
    const HttpReply reply = call_({method, url_ + path, "Bearer " + token_, jsonBody, {}, largest});
    if (!reply.error.empty() && reply.status == 0) return R::Fail(Error{"network", Tr("The store could not be reached"), 0});
    // Of a file a part is no file.
    if (largest > 0 && !reply.error.empty()) return R::Fail(Error{"incomplete", reply.error, 0});
    if (reply.status >= 200 && reply.status < 300) return R::Succeed(reply.body);
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(reply.body)) {
        const std::string code = v->Get("error").GetString();
        if (!code.empty()) error.code = code;
        error.message = v->Get("error_description").GetString();
    }
    if (error.message.empty()) error.message = Tr("The store refused the request");
    return R::Fail(error);
}

Result<Operator> Portal::Me() const {
    return Map<Operator>(Ask("GET", "/v1/operators/me"), [](const JSONValue& v) {
        Operator me;
        me.id = v.Get("id").GetString();
        me.name = v.Get("name").GetString();
        me.email = v.Get("email").GetString();
        me.shownName = v.Get("shown_name").GetString();
        me.roles = TextsOf(v.Get("roles"));
        me.permissions = TextsOf(v.Get("permissions"));
        me.areas = TextsOf(v.Get("areas"));
        me.twoFactor = v.Get("two_factor").GetBoolean(false);
        me.twoFactorDue = v.Get("two_factor_due").GetString();
        return me;
    });
}

Result<Waiting> Portal::GetWaiting() const {
    return Map<Waiting>(Ask("GET", "/v1/operators/waiting"), [](const JSONValue& v) {
        Waiting waiting;
        waiting.count = static_cast<int>(v.Get("count").GetInteger(0));
        waiting.url = v.Get("url").GetString();
        waiting.groups = ListOf<WaitingGroup>(v.Get("groups"), [](const JSONValue& g) {
            WaitingGroup group;
            group.kind = g.Get("kind").GetString();
            group.name = g.Get("name").GetString();
            group.area = g.Get("area").GetString();
            group.url = g.Get("url").GetString();
            group.oldest = g.Get("oldest").GetString();
            group.count = static_cast<int>(g.Get("count").GetInteger(0));
            group.yours = g.Get("yours").GetBoolean(false);
            group.entries = ListOf<WaitingEntry>(g.Get("items"), [](const JSONValue& e) {
                return WaitingEntry{e.Get("id").GetString(), e.Get("title").GetString(), e.Get("by").GetString(), e.Get("since").GetString(),
                                    e.Get("url").GetString(), Target{e.Get("target").Get("kind").GetString(), e.Get("target").Get("id").GetString()}};
            });
            return group;
        });
        waiting.notices = ListOf<std::string>(v.Get("notices"), [](const JSONValue& n) { return n.Get("text").GetString(); });
        return waiting;
    });
}

// ----- people -----
Result<Found> Portal::Search(const std::string& exact) const {
    return Map<Found>(Ask("POST", "/v1/support/search", Body().Set("q", exact).Text()), [](const JSONValue& v) {
        Found found;
        found.people = ListOf<FoundPerson>(v.Get("people"), [](const JSONValue& p) {
            return FoundPerson{p.Get("id").GetString(), p.Get("email").GetString(), p.Get("name").GetString(), p.Get("state").GetString()};
        });
        found.orders = ListOf<OrderRow>(v.Get("orders"), OrderRowOf);
        found.conversations = ListOf<ConversationRow>(v.Get("conversations"), ConversationOf);
        found.reports = ListOf<ReportRow>(v.Get("reports"), ReportRowOf);
        return found;
    });
}

Result<Person> Portal::OpenPerson(const Source& from, const std::string& account) const {
    return Map<Person>(Ask("POST", "/v1/support/people/open", Body().Set("account", account).From(from).Text()), PersonOf);
}

Result<Person> Portal::SignOutEverywhere(const std::string& account, const Source& from) const {
    return Map<Person>(Ask("POST", PersonPath(account, "/sign-out"), Body().From(from).Text()), PersonOf);
}

Result<Person> Portal::SetStorage(const std::string& account, const Source& from, const std::string& what, const std::string& why,
                                  const std::string& gigabytes, const std::string& until) const {
    Body body;
    body.Set("do", what).Set("why", why).From(from);
    if (what == "amount") body.Set("gigabytes", gigabytes).Set("until", until);
    return Map<Person>(Ask("POST", PersonPath(account, "/storage"), body.Text()), PersonOf);
}

Result<Person> Portal::AskFactorOff(const std::string& account, const Source& from, const std::string& code) const {
    return Map<Person>(Ask("POST", PersonPath(account, "/factor"), Body().Set("code", code).From(from).Text()), PersonOf);
}

Result<std::vector<FactorRemoval>> Portal::Factors() const {
    return Map<std::vector<FactorRemoval>>(Ask("GET", "/v1/support/factors"),
                                           [](const JSONValue& v) { return ListOf<FactorRemoval>(v.Get("factors"), RemovalOf); });
}

Result<Done> Portal::ConfirmFactor(int64_t id, const std::string& code) const {
    return Nothing(Ask("POST", "/v1/support/factors/" + std::to_string(id) + "/confirm", Body().Set("code", code).Text()));
}

Result<Done> Portal::StopFactor(int64_t id, const std::string& why) const {
    return Nothing(Ask("POST", "/v1/support/factors/" + std::to_string(id) + "/stop", Body().Set("why", why).Text()));
}

// ----- orders -----
Result<OrderPage> Portal::Orders(const std::string& state, int offset, int limit) const {
    return Map<OrderPage>(Ask("GET", Listed("/v1/support/orders", state, offset, limit)), [](const JSONValue& v) {
        OrderPage page;
        page.rows = ListOf<OrderRow>(v.Get("orders"), OrderRowOf);
        page.total = static_cast<int>(v.Get("total").GetInteger(0));
        if (v.Get("states").IsArray())
            for (const JSONValue& s : v.Get("states").GetElements()) page.states.emplace_back(s.Get("id").GetString(), s.Get("name").GetString());
        return page;
    });
}

Result<Order> Portal::GetOrder(const std::string& id) const { return Map<Order>(Ask("GET", OrderPath(id)), OrderOf); }

Result<RefundDone> Portal::GiveBack(const std::string& order, const Refund& refund) const {
    Body body;
    body.Set("amount", refund.amount).Set("note", refund.note).Set("once", refund.once).Set("code", refund.code).From(refund.from);
    if (refund.revoke) body.SetFlag("revoke", *refund.revoke);
    return Map<RefundDone>(Ask("POST", OrderPath(order, "/refund"), body.Text()),
                           [](const JSONValue& v) { return RefundDone{v.Get("state").GetString() == "made", OrderOf(v.Get("order"))}; });
}

Result<Order> Portal::EndRecurring(const std::string& order) const { return Map<Order>(Ask("POST", OrderPath(order, "/end-recurring"), "{}"), OrderOf); }

Result<std::vector<RefundRequest>> Portal::RefundRequests() const {
    return Map<std::vector<RefundRequest>>(Ask("GET", "/v1/support/refunds"),
                                           [](const JSONValue& v) { return ListOf<RefundRequest>(v.Get("requests"), RequestOf); });
}

Result<Order> Portal::DecideRefund(int64_t request, bool make, const std::string& answer, const std::string& code) const {
    return Map<Order>(Ask("POST", "/v1/support/refunds/" + std::to_string(request) + "/decide",
                          Body().SetFlag("make", make).Set("answer", answer).Set("code", code).Text()), OrderOf);
}

Result<Order> Portal::WithdrawRefund(int64_t request) const {
    return Map<Order>(Ask("POST", "/v1/support/refunds/" + std::to_string(request) + "/withdraw", "{}"), OrderOf);
}

// ----- reports -----
Result<Page<ReportRow>> Portal::Reports(const std::string& state, int offset, int limit) const {
    return Map<Page<ReportRow>>(Ask("GET", Listed("/v1/support/reports", state, offset, limit)), [](const JSONValue& v) {
        return Page<ReportRow>{ListOf<ReportRow>(v.Get("reports"), ReportRowOf), static_cast<int>(v.Get("total").GetInteger(0))};
    });
}

Result<Report> Portal::GetReport(int64_t id) const { return Map<Report>(Ask("GET", "/v1/support/reports/" + std::to_string(id)), ReportOf); }

Result<Report> Portal::DecideReport(int64_t id, bool resolve, const std::string& findings, const std::string& outcome) const {
    return Map<Report>(Ask("POST", "/v1/support/reports/" + std::to_string(id) + "/decide",
                           Body().Set("action", resolve ? "resolve" : "dismiss").Set("findings", findings).Set("outcome", outcome).Text()), ReportOf);
}

Result<Done> Portal::SetAppSuspended(const std::string& app, bool on, const std::string& reason) const {
    return Nothing(Ask("POST", "/v1/support/apps/" + Escaped(app) + (on ? "/suspend" : "/reinstate"), Body().Set("reason", reason).Text()));
}

Result<Done> Portal::SetReviewRemoved(int64_t review, bool on, const std::string& reason) const {
    return Nothing(Ask("POST", "/v1/support/reviews/" + std::to_string(review) + (on ? "/remove" : "/restore"), Body().Set("reason", reason).Text()));
}

Result<Done> Portal::SetSharedStopped(const std::string& link, bool on, const std::string& because) const {
    std::string word = link.substr(0, link.find_first_of("?#"));
    while (!word.empty() && word.back() == '/') word.pop_back();
    word = word.substr(word.rfind('/') + 1);   // npos + 1: the word alone
    return Nothing(Ask("POST", on ? "/v1/support/shared/stop" : "/v1/support/shared/allow", Body().Set("word", word).Set("because", because).Text()));
}

// ----- the desk -----
Result<std::vector<DeskKind>> Portal::DeskKinds() const {
    const Result<std::string> answer = Ask("GET", "/v1/desk/kinds");
    if (!answer && answer.error.status == 404) return Result<std::vector<DeskKind>>::Succeed({});
    return Map<std::vector<DeskKind>>(answer, [](const JSONValue& v) {
        return ListOf<DeskKind>(v.Get("kinds"), [](const JSONValue& k) {
            return DeskKind{k.Get("kind").GetString(), k.Get("area").GetString(), k.Get("name").GetString(), k.Get("lists").GetBoolean(false)};
        });
    });
}

Result<DeskList> Portal::GetDeskList(const std::string& kind, const std::optional<std::string>& filter, const std::string& words, int offset, int limit) const {
    std::string path = DeskPath(kind) + "?offset=" + std::to_string(offset) + "&limit=" + std::to_string(limit);
    if (filter) path += "&state=" + Escaped(*filter);
    if (!words.empty()) path += "&q=" + Escaped(words);
    return Map<DeskList>(Ask("GET", path), [](const JSONValue& v) {
        DeskList list;
        list.kind = v.Get("kind").GetString();
        list.area = v.Get("area").GetString();
        list.name = v.Get("name").GetString();
        list.filter = v.Get("filter").GetString();
        list.filters = NamedCells(v.Get("filters"), "id");
        list.searches = v.Get("searches").GetBoolean(false);
        list.rows = ListOf<DeskRow>(v.Get("rows"), [](const JSONValue& r) {
            return DeskRow{r.Get("id").GetString(), CellOf(r.Get("title")), ListOf<DeskCell>(r.Get("line"), CellOf), BadgesOf(r.Get("badges"))};
        });
        list.total = static_cast<int>(v.Get("total").GetInteger(0));
        list.blocks = ListOf<DeskBlock>(v.Get("blocks"), BlockOf);
        list.acts = ListOf<DeskAct>(v.Get("acts"), ActOf);
        return list;
    });
}

Result<DeskSheet> Portal::GetDeskSheet(const std::string& kind, const std::string& id) const {
    return Map<DeskSheet>(Ask("GET", DeskPath(kind, id)), [](const JSONValue& v) {
        DeskSheet sheet;
        sheet.kind = v.Get("kind").GetString();
        sheet.id = v.Get("id").GetString();
        sheet.area = v.Get("area").GetString();
        sheet.version = v.Get("version").GetString();
        sheet.page = v.Get("page").GetString();
        sheet.title = CellOf(v.Get("title"));
        sheet.about = CellOf(v.Get("about"));
        sheet.badges = BadgesOf(v.Get("badges"));
        sheet.blocks = ListOf<DeskBlock>(v.Get("blocks"), BlockOf);
        sheet.acts = ListOf<DeskAct>(v.Get("acts"), ActOf);
        return sheet;
    });
}

Result<DeskDone> Portal::DoAtDesk(const std::string& kind, const std::string& id, const std::string& act, const std::map<std::string, std::string>& fields,
                                  const std::string& version, const std::string& code) const {
    JSONValue given = JSONValue::MakeObject();
    for (const auto& field : fields) given.Set(field.first, JSONValue(field.second));
    Body body;
    body.Set("do", act);
    body.v.Set("fields", std::move(given));
    if (!version.empty()) body.Set("version", version);
    if (!code.empty()) body.Set("code", code);
    Result<std::string> answer = Ask("POST", DeskPath(kind, id), body.Text());
    // Nobody knows then whether it was done: pressed again, it might be done twice.
    if (!answer && answer.error.code == "network")
        answer.error.message = Tr("The store's answer did not come. It may have been done all the same: look before you do it again.");
    return Map<DeskDone>(answer, [](const JSONValue& v) {
        DeskDone done;
        done.said = CellOf(v.Get("said"));
        done.shown = ListOf<DeskBlock>(v.Get("shown"), BlockOf);
        if (v.Get("letter").IsObject()) done.letter = LetterOf(v.Get("letter"));
        return done;
    });
}

Result<std::vector<uint8_t>> Portal::GetDeskFile(const DeskFile& file) const {
    using R = Result<std::vector<uint8_t>>;
    if (file.path.empty()) return R::Fail(Error{"no_such_file", Tr("This file cannot be opened"), 0});
    const Result<std::string> got = file.logged ? Ask("POST", "/v1/desk/" + file.path, "{}", kLargestFile) : Ask("GET", "/v1/desk/" + file.path, {}, kLargestFile);
    if (!got) return R::Fail(got.error);
    return R::Succeed(std::vector<uint8_t>(got.Value().begin(), got.Value().end()));
}

Result<std::vector<uint8_t>> Portal::GetPicture(const std::string& url) const {
    using R = Result<std::vector<uint8_t>>;
    if (const auto refused = UltraFeedback::RefuseAddress(url)) return R::Fail(*refused);
    const HttpReply reply = call_({"GET", url, {}, {}, {}, kLargestPicture});
    if (!reply.error.empty() || reply.status != 200) return R::Fail(Error{"picture", Tr("The picture could not be fetched"), reply.status});
    return R::Succeed(std::vector<uint8_t>(reply.body.begin(), reply.body.end()));
}

} // namespace UltraAdmin
