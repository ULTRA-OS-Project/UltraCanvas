// Apps/UltraAffiliates/core/AffiliateClient.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <optional>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraAffiliates {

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

void AddQuery(std::string& address, const std::string& name, const std::string& value) {
    if (value.empty()) return;
    address += address.find('?') == std::string::npos ? '?' : '&';
    address += name + "=" + Escaped(value);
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

std::string Text(const JSONValue& v, const char* name) { return v.Get(name).GetString(); }
int Count(const JSONValue& v, const char* name) { return static_cast<int>(v.Get(name).GetInteger(0)); }
bool Yes(const JSONValue& v, const char* name) { return v.Get(name).GetBoolean(false); }

// An amount as the service writes one ("1234.50"); invalid when it is not one.
Money Amount(const std::string& text, const std::string& currency) {
    Money out = Money::Invalid();
    if (!Money::TryParse(text, out, currency, UltraCanvas::MoneyStyle::Plain)) return Money::Invalid();
    return out;
}
Money Amount(const JSONValue& v, const char* name, const std::string& currency) { return Amount(Text(v, name), currency); }

template <typename T, typename F>
std::vector<T> Each(const JSONValue& list, F&& read) {
    std::vector<T> out;
    if (!list.IsArray()) return out;
    for (const JSONValue& v : list.GetElements()) out.push_back(read(v));
    return out;
}

// [{"currency": "EUR", "amount": "12.00"}]
std::vector<Money> AmountsOf(const JSONValue& list) {
    return Each<Money>(list, [](const JSONValue& v) { return Amount(v, "amount", Text(v, "currency")); });
}

Programme ProgrammeOf(const JSONValue& v) {
    Programme p;
    p.basePercent = Text(v, "base_percent");
    p.ownSoftwarePercent = Text(v, "own_software_percent");
    p.ownHardwarePercent = Text(v, "own_hardware_percent");
    p.superPercent = Text(v, "super_percent");
    p.holdbackPercent = Text(v, "holdback_percent");
    p.linkDays = Count(v, "link_days");
    p.approvalDays = Count(v, "approval_days");
    p.holdbackMonths = Count(v, "holdback_months");
    p.payoutMinimum = Text(v, "payout_minimum");
    p.canText = Yes(v, "can_text");
    p.skrill = Yes(v, "skrill");
    p.terms = Text(v, "terms");
    p.periods = Each<int>(v.Get("periods"), [](const JSONValue& n) { return static_cast<int>(n.GetInteger(0)); });
    p.qrColours = Each<std::string>(v.Get("qr_colours"), [](const JSONValue& c) { return c.GetString(); });
    p.captionMost = Count(v, "caption_most");
    return p;
}

Sum SumOf(const JSONValue& v) {
    Sum s;
    s.currency = Text(v, "currency");
    s.pending = Amount(v, "pending", s.currency);
    s.held = Amount(v, "held", s.currency);
    s.nextRelease = Text(v, "next_release");
    s.nextReleaseAmount = Amount(v, "next_release_amount", s.currency);
    s.balance = Amount(v, "balance", s.currency);
    s.toPay = Amount(v, "to_pay", s.currency);
    s.paid = Amount(v, "paid", s.currency);
    s.vatPaid = Amount(v, "vat_paid", s.currency);
    s.payable = Yes(v, "payable");
    return s;
}

Sanction SanctionOf(const JSONValue& v) {
    Sanction s;
    s.id = v.Get("id").GetInteger(0);
    s.kind = Text(v, "kind");
    s.rule = Text(v, "rule");
    s.facts = Text(v, "facts");
    s.until = Text(v, "until");
    s.at = Text(v, "at");
    s.money = Text(v, "money");
    s.statement = Text(v, "statement");
    return s;
}

Profile ProfileOf(const JSONValue& v) {
    Profile p;
    p.handle = Text(v, "handle");
    p.state = Text(v, "state");
    p.website = Text(v, "website");
    p.channels = Text(v, "channels");
    p.legalName = Text(v, "legal_name");
    p.vatId = Text(v, "vat_id");
    p.payoutDetails = Text(v, "payout_details");
    p.skrillEmail = Text(v, "skrill_email");
    p.phone = Text(v, "phone");
    p.phoneVerified = Yes(v, "phone_verified");
    p.identityChecked = Yes(v, "identity_checked");
    p.identityUrl = Text(v, "identity_url");
    p.identityBy = Text(v, "identity_by");
    p.leaving = Yes(v, "leaving");
    p.payoutsFrom = Text(v, "payouts_from");
    p.created = Text(v, "created");
    p.activeSince = Text(v, "active_since");
    p.superaffiliate = Text(v, "superaffiliate");
    p.shopLink = Text(v, "shop_link");
    p.joinLink = Text(v, "join_link");
    p.clicks = Count(v, "clicks");
    p.clicksByProduct = Each<ProductClicks>(v.Get("clicks_by_product"), [](const JSONValue& row) {
        return ProductClicks{Text(row, "app"), Text(row, "product"), Count(row, "clicks")};
    });
    p.customers = Count(v, "customers");
    p.sums = Each<Sum>(v.Get("sums"), SumOf);
    p.recruits = Each<Recruit>(v.Get("recruits"), [](const JSONValue& row) {
        return Recruit{Text(row, "handle"), Text(row, "state"), AmountsOf(row.Get("earned"))};
    });
    p.sanctions = Each<Sanction>(v.Get("sanctions"), SanctionOf);
    return p;
}

Me MeOf(const JSONValue& v) {
    Me me;
    me.name = Text(v, "name");
    me.email = Text(v, "email");
    if (v.Get("profile").IsObject()) me.profile = ProfileOf(v.Get("profile"));
    return me;
}

Numbers NumbersOf(const JSONValue& v) {
    Numbers n;
    n.days = Count(v, "days");
    n.since = Text(v, "since");
    n.clicks = Count(v, "clicks");
    n.sales = Count(v, "sales");
    n.customers = Count(v, "customers");
    n.earned = AmountsOf(v.Get("earned"));
    n.campaigns = Each<Campaign>(v.Get("campaigns"), [](const JSONValue& row) {
        return Campaign{Text(row, "label"), Count(row, "clicks"), Count(row, "sales"), AmountsOf(row.Get("earned"))};
    });
    n.products = Each<ProductSales>(v.Get("products"), [](const JSONValue& row) {
        return ProductSales{Text(row, "product"), Count(row, "sales"), AmountsOf(row.Get("earned"))};
    });
    n.chart = Each<Series>(v.Get("chart"), [](const JSONValue& row) {
        Series series;
        series.currency = Text(row, "currency");
        series.weeks = Each<Week>(row.Get("weeks"), [&series](const JSONValue& week) {
            return Week{Text(week, "from"), Amount(week, "links", series.currency), Amount(week, "customers", series.currency),
                        Amount(week, "share", series.currency), Amount(week, "total", series.currency)};
        });
        return series;
    });
    return n;
}

Commission CommissionOf(const JSONValue& v) {
    Commission c;
    const std::string currency = Text(v, "currency");
    c.id = v.Get("id").GetInteger(0);
    c.date = Text(v, "date");
    c.product = Text(v, "product");
    c.basis = Text(v, "basis");
    c.state = Text(v, "state");
    c.customer = v.Get("customer").GetInteger(0);
    c.affiliate = Text(v, "affiliate");
    c.label = Text(v, "label");
    c.percent = Text(v, "percent");
    c.net = Amount(v, "net", currency);
    c.amount = Amount(v, "amount", currency);
    c.approveAfter = Text(v, "approve_after");
    c.awaitsDelivery = Yes(v, "awaits_delivery");
    c.held = Amount(v, "held", currency);
    c.heldUntil = Text(v, "held_until");
    c.released = Yes(v, "released");
    c.fromHoldback = Amount(v, "from_holdback", currency);
    c.payable = Amount(v, "payable", currency);
    c.payout = v.Get("payout").GetInteger(0);
    c.paid = Yes(v, "paid");
    return c;
}

Product ProductOf(const JSONValue& v) {
    Product p;
    p.app = Text(v, "app");
    p.name = Text(v, "name");
    p.summary = Text(v, "summary");
    p.publisher = Text(v, "publisher");
    p.category = Text(v, "category");
    p.page = Text(v, "page");
    p.price = Amount(v, "price", Text(v, "currency"));
    p.pricing = Text(v, "pricing");
    p.base = Text(v, "base");
    p.boost = Text(v, "boost");
    p.total = Text(v, "total");
    p.link = Text(v, "link");
    return p;
}

Payout PayoutOf(const JSONValue& v) {
    Payout p;
    p.id = v.Get("id").GetInteger(0);
    p.currency = Text(v, "currency");
    p.amount = Amount(v, "amount", p.currency);
    p.gross = Amount(v, "gross", p.currency);
    p.vat = Amount(v, "vat", p.currency);
    p.until = Text(v, "until");
    p.state = Text(v, "state");
    p.created = Text(v, "created");
    p.paidOn = Text(v, "paid_on");
    p.reference = Text(v, "reference");
    p.details = Text(v, "details");
    p.skrillEmail = Text(v, "skrill_email");
    p.regardless = Yes(v, "regardless");
    p.documentNo = Text(v, "document_no");
    p.documentIssued = Text(v, "document_issued");
    p.vatPercent = Text(v, "vat_percent");
    p.documentUrl = Text(v, "document_url");
    return p;
}

Statement StatementOf(const JSONValue& v) {
    Statement s;
    s.payout = PayoutOf(v);
    s.lines = Each<Commission>(v.Get("lines"), CommissionOf);
    s.releases = Each<Release>(v.Get("releases"), [&s](const JSONValue& row) {
        return Release{Text(row, "date"), Text(row, "product"), Text(row, "sold_on"), Amount(row, "amount", s.payout.currency)};
    });
    s.commissions = Amount(v, "commissions", s.payout.currency);
    s.held = Amount(v, "held", s.payout.currency);
    s.takenBack = Amount(v, "taken_back", s.payout.currency);
    s.released = Amount(v, "released", s.payout.currency);
    return s;
}

// What a refusal says: the service's code and sentence, and with "invalid"
// what is wrong with which field.
Error ErrorOf(const HttpReply& reply, FieldErrors* wrong) {
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(reply.body)) {
        if (const std::string code = Text(*v, "error"); !code.empty()) error.code = code;
        error.message = Text(*v, "error_description");
        if (wrong && v->Get("fields").IsObject())
            for (const JSONValue::Member& field : v->Get("fields").GetMembers())
                (*wrong)[field.first] = FieldError{Text(field.second, "code"), Text(field.second, "message")};
    }
    if (error.message.empty()) error.message = Tr("The store refused the request");
    return error;
}

template <typename T, typename F>
Result<T> Map(const Result<std::string>& body, F&& read) {
    if (!body) return Result<T>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<T>::Fail(Error{"parse", Tr("The store's answer could not be read"), 0});
    return Result<T>::Succeed(read(*v));
}

void Put(JSONValue& body, const char* name, const std::string& value) {
    if (!value.empty()) body.Set(name, JSONValue(value));
}

} // namespace

const Sanction* Profile::InForce() const {
    if ((state != "blocked" && state != "banned") || sanctions.empty() || sanctions.front().kind == "lift") return nullptr;
    return &sanctions.front();
}

// ===========================================================================
// Links and their QR codes
// ===========================================================================
namespace {
// Letters, digits, ".", "_" and "-", with one "-" for whatever else is between them.
std::string PlainName(const std::string& typed) {
    std::string out;
    bool gap = false;
    for (unsigned char c : typed) {
        const bool kept = c < 0x80 && (std::isalnum(c) || c == '.' || c == '_' || c == '-');
        if (!kept) { gap = true; continue; }
        if (gap && !out.empty()) out += '-';
        gap = false;
        out += static_cast<char>(c);
    }
    const size_t first = out.find_first_not_of('-');
    if (first == std::string::npos) return {};
    return out.substr(first, out.find_last_not_of('-') - first + 1);
}
} // namespace

std::string CampaignName(const std::string& typed) { return PlainName(typed).substr(0, kCampaignMost); }

std::string WithCampaign(const std::string& link, const std::string& campaign) {
    std::string out = link.substr(0, link.find('?'));
    AddQuery(out, "s", CampaignName(campaign));
    return out;
}

std::string QrAddress(const std::string& link, const std::string& format, const QrLook& look) {
    const size_t query = link.find('?');
    std::string out = link.substr(0, query);
    if (out.empty() || out.back() != '/') out += '/';
    out += "qr." + format;
    if (query != std::string::npos) out += link.substr(query);
    AddQuery(out, "color", !look.colour.empty() && look.colour.front() == '#' ? look.colour.substr(1) : look.colour);
    AddQuery(out, "caption", look.caption);
    if (format == "png" && look.size > 0) AddQuery(out, "size", std::to_string(look.size));
    return out;
}

std::string QrFileName(const std::string& link, const std::string& format) {
    const size_t query = link.find('?');
    const std::string path = TrimSlash(link.substr(0, query));
    std::string name = path.substr(path.rfind('/') + 1);
    if (query != std::string::npos && link.compare(query, 3, "?s=") == 0) name += "-" + link.substr(query + 3);
    name = PlainName(name);
    return "ultraaffiliates" + (name.empty() ? std::string() : "-" + name) + "." + format;
}

// ===========================================================================
// The client
// ===========================================================================
Client::Client(std::string storeUrl, HttpCall call) : url_(TrimSlash(std::move(storeUrl))), call_(std::move(call)) {}

Result<std::string> Client::Ask(const std::string& method, const std::string& path, const std::string& token,
                                const std::string& jsonBody, FieldErrors* wrong) const {
    const HttpReply reply =
        call_({method, url_ + "/v1/affiliates" + path, token.empty() ? std::string() : "Bearer " + token, jsonBody, {}});
    if (!reply.error.empty()) return Result<std::string>::Fail(Error{"network", Tr("The store could not be reached"), 0});
    if (reply.status >= 200 && reply.status < 300) return Result<std::string>::Succeed(reply.body);
    return Result<std::string>::Fail(ErrorOf(reply, wrong));
}

Result<Programme> Client::GetProgramme() const { return Map<Programme>(Ask("GET", "/programme", {}), ProgrammeOf); }

Result<std::string> Client::Picture(const std::string& address) const {
    // A link names the store's public address, whatever it was reached by:
    // the picture is asked for where everything else is.
    const size_t host = address.find("://");
    const size_t path = host == std::string::npos ? std::string::npos : address.find('/', host + 3);
    if (path == std::string::npos) return Result<std::string>::Fail(Error{"error", Tr("The store refused the request"), 0});
    const HttpReply reply = call_({"GET", url_ + address.substr(path), {}, {}, {}});
    if (!reply.error.empty()) return Result<std::string>::Fail(Error{"network", Tr("The store could not be reached"), 0});
    if (reply.status == 200 && !reply.body.empty()) return Result<std::string>::Succeed(reply.body);
    return Result<std::string>::Fail(ErrorOf(reply, nullptr));
}

Result<Me> Client::GetMe(const std::string& token) const { return Map<Me>(Ask("GET", "/me", token), MeOf); }

Result<Me> Client::Apply(const std::string& token, const Application& application, FieldErrors* wrong) const {
    JSONValue body = JSONValue::MakeObject();
    Put(body, "handle", application.handle);
    Put(body, "phone", application.phone);
    Put(body, "website", application.website);
    Put(body, "channels", application.channels);
    Put(body, "legal_name", application.legalName);
    Put(body, "vat_id", application.vatId);
    Put(body, "payout_details", application.payoutDetails);
    Put(body, "skrill_email", application.skrillEmail);
    Put(body, "recruiter", application.recruiter);
    body.Set("accept_terms", JSONValue(application.acceptTerms));
    return Map<Me>(Ask("POST", "/me", token, Serialize(body), wrong), MeOf);
}

Result<Me> Client::Change(const std::string& token, const Details& details, FieldErrors* wrong) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("website", JSONValue(details.website));
    body.Set("channels", JSONValue(details.channels));
    body.Set("legal_name", JSONValue(details.legalName));
    body.Set("vat_id", JSONValue(details.vatId));
    body.Set("payout_details", JSONValue(details.payoutDetails));
    if (details.skrill) body.Set("skrill_email", JSONValue(details.skrillEmail));
    return Map<Me>(Ask("PUT", "/me", token, Serialize(body), wrong), MeOf);
}

Result<std::string> Client::SendPhoneCode(const std::string& token) const {
    return Map<std::string>(Ask("POST", "/me/phone", token, "{}"), [](const JSONValue& v) { return Text(v, "phone"); });
}

Result<Me> Client::ConfirmPhone(const std::string& token, const std::string& code) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("code", JSONValue(code));
    return Map<Me>(Ask("POST", "/me/phone/confirm", token, Serialize(body)), MeOf);
}

Result<Me> Client::Pause(const std::string& token) const { return Map<Me>(Ask("POST", "/me/pause", token, "{}"), MeOf); }
Result<Me> Client::Resume(const std::string& token) const { return Map<Me>(Ask("POST", "/me/resume", token, "{}"), MeOf); }

Result<Me> Client::SayTo(const std::string& token, int64_t sanction, const std::string& statement) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("statement", JSONValue(statement));
    return Map<Me>(Ask("POST", "/me/sanctions/" + std::to_string(sanction) + "/statement", token, Serialize(body)), MeOf);
}

Result<Numbers> Client::GetNumbers(const std::string& token, int days) const {
    return Map<Numbers>(Ask("GET", "/me/numbers?days=" + std::to_string(days), token), NumbersOf);
}

Result<CommissionPage> Client::Commissions(const std::string& token, int offset, int limit) const {
    return Map<CommissionPage>(
        Ask("GET", "/me/commissions?offset=" + std::to_string(offset) + "&limit=" + std::to_string(limit), token),
        [](const JSONValue& v) {
            CommissionPage page;
            page.items = Each<Commission>(v.Get("items"), CommissionOf);
            page.total = static_cast<int>(v.Get("total").GetInteger(static_cast<int64_t>(page.items.size())));
            return page;
        });
}

Result<std::vector<Product>> Client::Products(const std::string& token, const std::string& query) const {
    std::string path = "/me/products";
    AddQuery(path, "q", query);
    return Map<std::vector<Product>>(Ask("GET", path, token),
                                     [](const JSONValue& v) { return Each<Product>(v.Get("items"), ProductOf); });
}

Result<std::vector<Payout>> Client::Payouts(const std::string& token) const {
    return Map<std::vector<Payout>>(Ask("GET", "/me/payouts", token),
                                    [](const JSONValue& v) { return Each<Payout>(v.Get("items"), PayoutOf); });
}

Result<Statement> Client::GetStatement(const std::string& token, int64_t payout) const {
    return Map<Statement>(Ask("GET", "/me/payouts/" + std::to_string(payout), token), StatementOf);
}

Result<std::string> Client::StatementCsv(const std::string& token, int64_t payout) const {
    return Ask("GET", "/me/payouts/" + std::to_string(payout) + "/csv", token);
}

} // namespace UltraAffiliates
