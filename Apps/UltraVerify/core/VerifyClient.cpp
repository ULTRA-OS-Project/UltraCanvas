// Apps/UltraVerify/core/VerifyClient.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraVerify {

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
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

template <typename T, typename F>
std::vector<T> Each(const JSONValue& list, F&& read) {
    std::vector<T> out;
    if (!list.IsArray()) return out;
    for (const JSONValue& v : list.GetElements()) out.push_back(read(v));
    return out;
}

Steps StepsOf(const JSONValue& v) {
    Steps out;
    if (v.IsObject())
        for (const JSONValue::Member& step : v.GetMembers()) out.emplace_back(step.first, step.second.GetString());
    return out;
}

CaseShort CaseShortOf(const JSONValue& v) {
    CaseShort c;
    c.id = Text(v, "id");
    c.purpose = Text(v, "purpose");
    c.aboutAPerson = Yes(v, "about_a_person");
    c.way = Text(v, "way");
    c.state = Text(v, "state");
    c.open = Yes(v, "open");
    c.organisation = Text(v, "organisation");
    c.organisationId = Text(v, "organisation_id");
    c.created = Text(v, "created");
    c.since = Text(v, "since");
    c.forYou = StepsOf(v.Get("for_you"));
    c.forUs = StepsOf(v.Get("for_us"));
    return c;
}

Case CaseOf(const JSONValue& v) {
    Case c;
    static_cast<CaseShort&>(c) = CaseShortOf(v);
    c.questions = Each<Question>(v.Get("questions"), [](const JSONValue& row) {
        return Question{Text(row, "key"), Text(row, "text"), Text(row, "how"), Yes(row, "answered")};
    });
    const JSONValue& call = v.Get("call");
    c.hasCall = call.IsObject();
    if (c.hasCall) {
        c.callIsSet = Text(call, "state") == "set";
        c.callAt = Text(call, "at");
        c.callLink = Text(call, "link");
        c.callWish = Text(call, "wish");
    }
    if (const JSONValue& letter = v.Get("letter"); letter.IsObject()) {
        c.letterSent = Text(letter, "sent");
        c.letterUntil = Text(letter, "until");
    }
    c.papers = v.Get("papers").IsArray() ? static_cast<int>(v.Get("papers").GetElements().size()) : 0;
    c.messages = Each<Message>(v.Get("messages"), [](const JSONValue& row) {
        return Message{Text(row, "kind"), Text(row, "text"), Text(row, "at"), Yes(row, "from_us")};
    });
    c.mayReply = Yes(v, "may_reply");
    c.takesPaper = Yes(v, "takes_paper");
    c.page = Text(v, "page");
    c.said = Text(v, "said");
    return c;
}

Me MeOf(const JSONValue& v) {
    Me me;
    me.name = Text(v, "name");
    me.email = Text(v, "email");
    me.proofs = Each<Proof>(v.Get("proofs"), [](const JSONValue& row) {
        return Proof{Text(row, "kind"), Text(row, "strength"), Text(row, "at"), Text(row, "until"), Count(row, "over"), Text(row, "ends")};
    });
    me.endsSoon = Yes(v, "ends_soon");
    if (v.Get("texted").IsObject()) me.textedEnds = Text(v.Get("texted"), "ends");
    me.canText = Yes(v, "can_text");
    const JSONValue& mark = v.Get("mark");
    me.markAsked = Yes(mark, "asked");
    me.markShown = Yes(mark, "shown");
    me.markPossible = Yes(mark, "possible");
    me.cases = Each<CaseShort>(v.Get("cases"), CaseShortOf);
    me.organisations = Each<Acting>(v.Get("organisations"), [](const JSONValue& row) {
        return Acting{Text(row, "id"), Text(row, "name"), Text(row, "mark"), Text(row, "until"), Text(row, "url")};
    });
    me.show = Each<Showable>(v.Get("show"), [](const JSONValue& row) { return Showable{Text(row, "what"), Text(row, "organisation"), Text(row, "text")}; });
    me.told = Each<Told>(v.Get("told"), [](const JSONValue& row) {
        return Told{row.Get("id").GetInteger(0), Text(row, "service"), Text(row, "scope"), Text(row, "first"), Text(row, "last"), Text(row, "ended"), Yes(row, "taken_back")};
    });
    me.youngest = Count(v, "youngest");
    me.adult = Count(v, "adult");
    me.toldMonths = Count(v, "told_months");
    me.copyFor = Text(v, "copy_for");
    me.said = Text(v, "said");
    return me;
}

Managed ManagedOf(const JSONValue& v) {
    Managed m;
    m.id = Text(v, "id");
    m.name = Text(v, "name");
    m.confirmed = Yes(v, "confirmed");
    m.until = Text(v, "until");
    m.url = Text(v, "url");
    m.domain = Text(v, "domain");
    m.domainProven = Yes(v, "domain_proven");
    m.domainPath = Text(v, "domain_path");
    m.domainLine = Text(v, "domain_line");
    m.mayManage = Yes(v, "may_manage");
    m.gone = v.Get("confirmed").IsNull();
    m.people = Each<Member>(v.Get("people"), [](const JSONValue& row) { return Member{row.Get("account").GetInteger(0), Text(row, "name"), Yes(row, "me")}; });
    m.invitations = Each<Invitation>(v.Get("invitations"), [](const JSONValue& row) {
        return Invitation{row.Get("id").GetInteger(0), Text(row, "email"), Text(row, "until")};
    });
    m.said = Text(v, "said");
    return m;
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
    if (error.message.empty()) error.message = Tr("UltraVerify refused the request");
    return error;
}

template <typename T, typename F>
Result<T> Map(const Result<std::string>& body, F&& read) {
    if (!body) return Result<T>::Fail(body.error);
    const std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<T>::Fail(Error{"parse", Tr("UltraVerify's answer could not be read"), 0});
    return Result<T>::Succeed(read(*v));
}

// A JSON object of texts; what is empty is left out.
std::string BodyOf(const Fields& fields) {
    JSONValue body = JSONValue::MakeObject();
    for (const auto& field : fields)
        if (!field.second.empty()) body.Set(field.first, JSONValue(field.second));
    return UltraCanvas::JSON::Serialize(body, UltraCanvas::JSONSerializeOptions());
}

} // namespace

bool CaseShort::Waits(const char* key) const {
    return std::any_of(forYou.begin(), forYou.end(), [key](const auto& step) { return step.first == key; });
}

const Proof* Me::Find(const char* kind) const {
    const auto found = std::find_if(proofs.begin(), proofs.end(), [kind](const Proof& p) { return p.kind == kind; });
    return found == proofs.end() ? nullptr : &*found;
}

const CaseShort* Me::OpenCase(bool aboutAPerson) const {
    const auto found = std::find_if(cases.begin(), cases.end(), [aboutAPerson](const CaseShort& c) { return c.open && c.aboutAPerson == aboutAPerson; });
    return found == cases.end() ? nullptr : &*found;
}

std::string PageOf(const std::string& serviceUrl) { return TrimSlash(serviceUrl) + "/verify/"; }

Client::Client(std::string serviceUrl, HttpCall call) : url_(TrimSlash(std::move(serviceUrl))), call_(std::move(call)) {}

Result<std::string> Client::Ask(const std::string& method, const std::string& path, const std::string& token, std::string body, FieldErrors* wrong,
                                const std::string& contentType) const {
    using R = Result<std::string>;
    UltraAccount::HttpRequest request;
    request.method = method;
    request.url = url_ + "/v1/verify" + path;
    if (!token.empty()) request.authorization = "Bearer " + token;
    request.body = std::move(body);
    request.contentType = contentType;
    const HttpReply reply = call_(request);
    if (!reply.error.empty() || reply.status == 0) return R::Fail(Error{"network", Tr("UltraVerify could not be reached"), 0});
    if (reply.status < 200 || reply.status >= 300) return R::Fail(ErrorOf(reply, wrong));
    return R::Succeed(reply.body);
}

Result<std::vector<SigningKey>> Client::Keys() const {
    return Map<std::vector<SigningKey>>(Ask("GET", "/keys", ""), [](const JSONValue& v) {
        std::vector<SigningKey> out;
        if (!v.Get("keys").IsArray()) return out;
        for (const JSONValue& row : v.Get("keys").GetElements()) {
            SigningKey key{Text(row, "kid"), {}};
            if (Text(row, "alg") == "Ed25519" && !key.id.empty() && DecodeBase64Url(Text(row, "key"), key.key)) out.push_back(std::move(key));
        }
        return out;
    });
}

Result<Organisation> Client::GetOrganisation(const std::string& id) const {
    return Map<Organisation>(Ask("GET", "/organisations/" + id, ""), [](const JSONValue& v) {
        Organisation o;
        o.id = Text(v, "id");
        o.name = Text(v, "name");
        o.mark = Text(v, "mark");
        o.countryName = Text(v, "country_name");
        o.registerName = Text(v, "register");
        o.number = Text(v, "number");
        o.domain = Text(v, "domain");
        o.until = Text(v, "until");
        o.url = Text(v, "url");
        return o;
    });
}

Result<Me> Client::GetMe(const std::string& token) const { return Map<Me>(Ask("GET", "/me", token), MeOf); }
Result<Me> Client::DeleteProof(const std::string& token, const std::string& kind) const { return Map<Me>(Ask("DELETE", "/proofs/" + kind, token), MeOf); }
Result<Me> Client::ShowMark(const std::string& token, bool show) const { return Map<Me>(Ask(show ? "PUT" : "DELETE", "/mark", token, show ? "{}" : ""), MeOf); }
Result<Me> Client::EndTold(const std::string& token, int64_t id) const { return Map<Me>(Ask("DELETE", "/told/" + std::to_string(id), token), MeOf); }
Result<Me> Client::SendPhoneCode(const std::string& token, const std::string& number) const {
    return Map<Me>(Ask("POST", "/phone", token, BodyOf({{"number", number}})), MeOf);
}
Result<Me> Client::ConfirmPhone(const std::string& token, const std::string& code) const {
    return Map<Me>(Ask("POST", "/phone/code", token, BodyOf({{"code", code}})), MeOf);
}

Result<ShownCode> Client::Show(const std::string& token, const Showable& what) const {
    return Map<ShownCode>(Ask("POST", "/show", token, BodyOf({{"what", what.what}, {"organisation", what.organisation}})), [](const JSONValue& v) {
        return ShownCode{Text(v, "url"), Text(v, "name"), Text(v, "text"), v.Get("until").GetInteger(0)};
    });
}

Result<Case> Client::AskForIdentity(const std::string& token, const std::string& way) const {
    return Map<Case>(Ask("POST", "/cases", token, BodyOf({{"kind", "identity"}, {"way", way}})), CaseOf);
}

Result<Case> Client::AskForOrganisation(const std::string& token, const Application& a, FieldErrors* wrong) const {
    const Fields fields = {{"kind", a.kind},     {"name", a.name},     {"country", a.country},   {"register", a.registerName}, {"number", a.number},
                           {"vat_id", a.vatId}, {"domain", a.domain}, {"position", a.position}, {"how", a.how}};
    return Map<Case>(Ask("POST", "/cases", token, BodyOf(fields), wrong), CaseOf);
}

Result<Case> Client::GetCase(const std::string& token, const std::string& id) const { return Map<Case>(Ask("GET", "/cases/" + id, token), CaseOf); }

Result<Case> Client::Act(const std::string& token, const std::string& id, const std::string& action, const Fields& fields) const {
    return Map<Case>(Ask("POST", "/cases/" + id + "/" + action, token, BodyOf(fields)), CaseOf);
}

Result<Case> Client::SendEvidence(const std::string& token, const std::string& id, std::string bytes, const std::string& mimeType) const {
    return Map<Case>(Ask("POST", "/cases/" + id + "/evidence", token, std::move(bytes), nullptr, mimeType), CaseOf);
}

Result<Case> Client::DeleteEvidence(const std::string& token, const std::string& id) const {
    return Map<Case>(Ask("DELETE", "/cases/" + id + "/evidence", token), CaseOf);
}

Result<Managed> Client::GetManaged(const std::string& token, const std::string& id) const {
    return Map<Managed>(Ask("GET", "/organisation/" + id, token), ManagedOf);
}

Result<Managed> Client::Manage(const std::string& token, const std::string& id, const std::string& action, const Fields& fields, FieldErrors* wrong) const {
    return Map<Managed>(Ask("POST", "/organisation/" + id + "/" + action, token, BodyOf(fields), wrong), ManagedOf);
}

} // namespace UltraVerify
