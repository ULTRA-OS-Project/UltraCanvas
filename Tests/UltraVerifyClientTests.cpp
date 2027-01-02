// Tests/UltraVerifyClientTests.cpp
// UltraVerify's core (Apps/UltraVerify/core): what the client asks the
// service and makes of its answers, the check of a code somebody shows -
// without a network - and the picture of a document as it is sent.
//
// The answers, the code and the key below are the portal's own, as its tests
// (Server/UltraStorePortal/tests/test_verify_people.py) get them: what the one
// side signs the other one has to read.
//
// Self-contained: no test framework, no window.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "../Apps/UltraVerify/core/DocumentPicture.h"
#include "../Apps/UltraVerify/core/ShownCode.h"
#include "../Apps/UltraVerify/core/VerifyClient.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/UltraCryptCore.h"
#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace UltraVerify;
namespace fs = std::filesystem;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static const std::string kService = "https://store.ultraos.example";

// A service that gives one answer, with everything asked written down.
struct FakeService {
    std::vector<UltraAccount::HttpRequest> asked;
    HttpReply reply{200, "{}", ""};

    Client Make(const std::string& root = kService) {
        return Client(root, [this](const UltraAccount::HttpRequest& request) {
            asked.push_back(request);
            return reply;
        });
    }
    const UltraAccount::HttpRequest& Last() const { return asked.back(); }
};

static bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// ----- the client -----

static const char* kMe = R"({"name": "Dana", "email": "dana@example.org",
 "proofs": [{"kind": "identity", "strength": "met", "method": "call", "at": "2027-01-01", "until": "2032-06-23"},
            {"kind": "age", "strength": "met", "method": "call", "at": "2027-01-01", "until": "", "over": 18},
            {"kind": "phone", "strength": "", "method": "phone", "at": "2027-01-01", "until": "", "ends": "67"}],
 "ends_soon": false, "texted": {"ends": "12", "until": "2027-01-01T05:23:52Z"}, "can_text": true, "mark": {"asked": true, "shown": false, "possible": true},
 "cases": [{"id": "vg8uyh3ffryg", "purpose": "organisation", "about_a_person": false, "way": "call", "state": "operator", "open": true,
            "organisation": "Nordfertigung GmbH", "organisation_id": "n83h6ce96mak", "created": "2027-01-01", "since": "2027-01-01",
            "for_you": {"call": "Say when a video call suits you"}, "for_us": {"acts": "Decide whether the person may act"}}],
 "organisations": [{"id": "n83h6ce96mak", "name": "Nordfertigung GmbH", "mark": "Confirmed company", "until": "2029-01-01", "url": "https://store.ultraos.eu/verify/o/n83h6ce96mak/"}],
 "show": [{"what": "age_18", "organisation": "", "text": "18 or older"}, {"what": "acts", "organisation": "n83h6ce96mak", "text": "May act for Nordfertigung GmbH"}],
 "told": [{"id": 7, "service": "A shop", "scope": "age_18", "strength": "met", "first": "2027-01-01T04:00:00Z", "last": "2027-01-02T04:00:00Z", "ended": "", "taken_back": false}],
 "youngest": 16, "adult": 18, "copy_for": "Copy for UltraVerify", "told_months": 24})";

static const char* kCase = R"({"id": "vg8uyh3ffryg", "purpose": "organisation", "about_a_person": false, "way": "call", "state": "operator", "open": true,
 "organisation": "Nordfertigung GmbH", "organisation_id": "n83h6ce96mak", "created": "2027-01-01", "since": "2027-01-01", "for_you": {"code": "Enter the code from the letter", "call": "Say when"},
 "for_us": {"acts": "Decide whether the person may act"},
 "questions": [{"key": "exists", "text": "Does it exist?", "answered": true, "how": "Amtsgericht Bochum HRB 12345, read on 2027-01-01"},
               {"key": "acts", "text": "May this person act for it?", "answered": false, "how": "The video call."}],
 "call": {"state": "set", "at": "2027-01-05T09:00:00Z", "link": "https://meet.example/x", "wish": "Monday"}, "letter": {"sent": "2027-01-01", "until": "2027-03-02"},
 "papers": [{"kind": "image/jpeg", "size": 12, "sent": "2027-01-01"}],
 "messages": [{"kind": "ask", "from_us": true, "text": "Which branch?", "at": "2027-01-01T04:00:00Z"}],
 "may_reply": true, "takes_paper": true, "page": "https://store.ultraos.eu/verify/case/vg8uyh3ffryg/", "said": "The code is right: the address is proven."})";

static void TestThePerson() {
    FakeService service;
    service.reply.body = kMe;
    const auto got = service.Make(kService + "/").GetMe("tok");
    Check(static_cast<bool>(got), "the person is read");
    Check(service.Last().url == kService + "/v1/verify/me" && service.Last().method == "GET" && service.Last().authorization == "Bearer tok", "asked with the person's token");
    const Me& me = got.Value();
    Check(me.proofs.size() == 3 && me.Find("identity") && me.Find("identity")->strength == "met" && me.Find("identity")->until == "2032-06-23", "the identity, how and until when");
    Check(me.Find("age") && me.Find("age")->over == 18 && me.Find("phone") && me.Find("phone")->ends == "67" && !me.Find("bank"), "the age and the number");
    Check(me.markAsked && !me.markShown && me.markPossible && me.canText && me.textedEnds == "12" && !me.endsSoon, "the mark, the text and the switches");
    Check(me.cases.size() == 1 && me.cases[0].Waits("call") && !me.cases[0].Waits("code") && me.OpenCase(false) && !me.OpenCase(true), "the check that is open");
    Check(me.organisations.size() == 1 && me.show.size() == 2 && me.show[1].organisation == "n83h6ce96mak", "whom they act for and what they can show");
    Check(me.told.size() == 1 && me.told[0].id == 7 && me.told[0].scope == "age_18" && me.told[0].ended.empty(), "who was told");
    Check(me.copyFor == "Copy for UltraVerify" && me.youngest == 16 && me.toldMonths == 24, "what goes across a copy");

    service.Make().DeleteProof("tok", "age");
    Check(service.Last().method == "DELETE" && Has(service.Last().url, "/v1/verify/proofs/age"), "a proof is deleted");
    service.Make().ShowMark("tok", true);
    Check(service.Last().method == "PUT" && Has(service.Last().url, "/mark"), "the mark is shown");
    service.Make().ShowMark("tok", false);
    Check(service.Last().method == "DELETE" && Has(service.Last().url, "/mark"), "the mark is hidden");
    service.Make().EndTold("tok", 7);
    Check(service.Last().method == "DELETE" && Has(service.Last().url, "/told/7"), "a service is told no more");
    service.Make().SendPhoneCode("tok", "+49 170");
    Check(service.Last().method == "POST" && Has(service.Last().body, "+49 170") && service.Last().url == kService + "/v1/verify/phone", "a code by text");

    service.reply = HttpReply{400, R"({"error": "wrong_code", "error_description": "That is not the code."})", ""};
    Check(service.Make().ConfirmPhone("tok", "1").error.code == "wrong_code", "a wrong code is told apart");
    service.reply = HttpReply{403, R"({"error": "insufficient_scope", "error_description": "sign in again"})", ""};
    Check(service.Make().GetMe("tok").error.code == "insufficient_scope", "a sign-in without the scope is told apart");
    service.reply = HttpReply{404, R"({"error": "not_found", "error_description": "UltraVerify is not switched on"})", ""};
    Check(service.Make().GetMe("tok").error.code == "not_found", "a service that is switched off is told apart");
    service.reply = HttpReply{502, "<html>Bad gateway</html>", ""};
    const auto broken = service.Make().GetMe("tok");
    Check(!broken && broken.error.status == 502 && !Has(broken.error.message, "<html>"), "a page in place of an answer is no message for a person");
    service.reply = HttpReply{200, "<html>", ""};
    Check(service.Make().GetMe("tok").error.code == "parse", "an answer that is none");
    service.reply = HttpReply{0, "", "no route"};
    Check(service.Make().GetMe("tok").error.code == "network", "a service that does not answer is the network's error");
}

static void TestAnApplication() {
    FakeService service;
    service.reply = HttpReply{400, R"({"error": "invalid", "error_description": "country: two letters", "fields": {"country": {"code": "max_length", "message": "Two letters."}}})", ""};
    Application a;
    a.kind = "company";
    a.name = "Nordfertigung GmbH";
    a.country = "Germany";
    a.registerName = "Amtsgericht Bochum";
    a.how = "register";
    FieldErrors wrong;
    const auto refused = service.Make().AskForOrganisation("tok", a, &wrong);
    Check(!refused && refused.error.code == "invalid" && wrong.count("country") == 1 && wrong["country"].code == "max_length", "a refusal names the field and why");
    Check(Has(service.Last().body, "\"register\"") && !Has(service.Last().body, "\"vat_id\"") && !Has(service.Last().body, "\"position\""), "what is empty is not sent");

    service.reply = HttpReply{200, kCase, ""};
    const auto got = service.Make().GetCase("tok", "vg8uyh3ffryg");
    Check(got && got.Value().organisationId == "n83h6ce96mak" && got.Value().questions.size() == 2 && got.Value().questions[0].answered, "a check and its questions");
    const Case& c = got.Value();
    Check(c.Waits("code") && c.hasCall && c.callIsSet && c.callAt == "2027-01-05T09:00:00Z" && c.callLink == "https://meet.example/x" && c.letterUntil == "2027-03-02", "the letter and the call");
    Check(c.papers == 1 && c.messages.size() == 1 && c.messages[0].fromUs && c.mayReply && c.takesPaper && !c.page.empty(), "what was sent and said");

    service.Make().AskForIdentity("tok", "picture");
    Check(service.Last().url == kService + "/v1/verify/cases" && Has(service.Last().body, "\"identity\"") && Has(service.Last().body, "\"picture\""), "an identity by a picture");
    service.Make().Act("tok", "x1", "code", {{"code", "ABCD"}});
    Check(Has(service.Last().url, "/v1/verify/cases/x1/code") && Has(service.Last().body, "ABCD") && service.Last().method == "POST", "the code of the letter");
    service.Make().SendEvidence("tok", "x1", std::string("\xFF\xD8\x00\x01", 4), "image/jpeg");
    Check(Has(service.Last().url, "/cases/x1/evidence") && service.Last().body.size() == 4 && service.Last().contentType == "image/jpeg", "a picture goes as its bytes");
    service.Make().DeleteEvidence("tok", "x1");
    Check(service.Last().method == "DELETE" && Has(service.Last().url, "/cases/x1/evidence"), "and is taken back");
}

static void TestAnOrganisation() {
    FakeService service;
    service.reply.body = R"({"id": "n83h6ce96mak", "name": "Nordfertigung GmbH", "confirmed": true, "until": "2029-01-01", "url": "https://x/o/n83h6ce96mak/", "domain": "", "domain_proven": false,
        "domain_path": "/.well-known/ultraverify.txt", "domain_line": "ultraverify=b5dc", "may_manage": true, "acting": true, "people": [{"account": 4, "name": "Dana", "me": true}],
        "invitations": [{"id": 1, "email": "eve@example.org", "until": "2027-01-15"}], "said": "The invitation is on its way."})";
    const auto got = service.Make().Manage("tok", "n83h6ce96mak", "invite", {{"email", "eve@example.org"}});
    Check(got && got.Value().confirmed && got.Value().mayManage && !got.Value().gone && got.Value().people.size() == 1 && got.Value().people[0].me, "whoever acts for it");
    Check(got && got.Value().invitations.size() == 1 && got.Value().invitations[0].id == 1 && got.Value().domainLine == "ultraverify=b5dc", "who was asked, and the website's file");
    Check(Has(service.Last().url, "/v1/verify/organisation/n83h6ce96mak/invite"), "the address of the call");
    service.reply.body = R"({"id": "n83h6ce96mak", "name": "Nordfertigung GmbH", "acting": false, "said": "The confirmation is ended."})";
    Check(service.Make().Manage("tok", "n83h6ce96mak", "leave").Value().gone, "after it is ended there is no more to see of it");

    service.reply.body = R"({"id": "n83h6ce96mak", "name": "Nordfertigung GmbH", "kind": "company", "kind_name": "Company in a register", "mark": "Confirmed company", "country": "DE", "country_name": "Germany",
        "register": "Amtsgericht Bochum", "number": "HRB 12345", "domain": "", "since": "2027-01-01", "until": "2029-01-01", "url": "https://x/o/n83h6ce96mak/"})";
    const auto open = service.Make().GetOrganisation("n83h6ce96mak");
    Check(open && open.Value().countryName == "Germany" && open.Value().number == "HRB 12345" && service.Last().authorization.empty(), "the public facts need no account");
    service.reply = HttpReply{404, R"({"error": "not_confirmed", "error_description": "No organisation with this id is confirmed today."})", ""};
    Check(service.Make().GetOrganisation("x").error.code == "not_confirmed", "one that is not confirmed");
}

// ----- a shown code -----

static const char* kKeys = R"({"keys": [{"kid": "932f3f51", "alg": "Ed25519", "key": "8u1Nc_VddATv7M4SPYl8HhIOlm5z7aHVsfMmaBawPKc"}], "seconds": 300})";
static const std::string kCode =
    "932f3f51.eyJzIjoiYWdlXzE4IiwibiI6IkRhbmEgQi4iLCJsIjoibWV0IiwidCI6MTc5ODc4MDQzMn0.l8xsjMZLpT3bhqbzg7lZJQaoDm1zRz0FizUf4wSdfX8cTs0JaZkSULX1b-G9K89A4KXHV2LOQw8NmwuXxiugAg";
static const std::string kActsCode =
    "932f3f51.eyJzIjoiYWN0cyIsIm4iOiJEYW5hIEIuIiwibCI6Im1ldCIsInQiOjE3OTg3ODA0MzIsIm8iOiJOb3JkZmVydGlndW5nIEdtYkgifQ."
    "PMBk1FynV54eEZi6a5uLKLVJFbmkgKQ2XzDK3mrSKLS_iFqYSAbirYoRC2UqiKX63imrqQ4X5JxbZ72q9g-eCA";
static constexpr int64_t kAt = 1798780432;

static std::string Base64Url(const std::vector<uint8_t>& data) {
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t held = 0;
    int bits = 0;
    for (const uint8_t byte : data) {
        held = (held << 8) | byte;
        for (bits += 8; bits >= 6; bits -= 6) out += letters[(held >> (bits - 6)) & 63];
    }
    if (bits > 0) out += letters[(held << (6 - bits)) & 63];
    return out;
}

// A service of our own, to sign what the real one never does.
struct Signer {
    std::vector<uint8_t> key;
    UltraCryptSecureBuffer secret;
    explicit Signer(uint8_t seed) {
        UltraCryptSecureBuffer from(32);
        std::fill_n(from.Data(), from.GetSize(), seed);
        UltraCrypt_SignatureKeyPairFromSeed(UltraCryptSignatureAlgorithm::Ed25519, from, key, secret);
    }
    std::string Code(const std::string& payload, const std::string& id = "ours", const std::string& context = "ultraverify show v1\n") const {
        const std::string signedPart = id + "." + Base64Url(std::vector<uint8_t>(payload.begin(), payload.end()));
        const std::string text = context + signedPart;
        std::vector<uint8_t> signature;
        UltraCrypt_Sign(UltraCryptSignatureAlgorithm::Ed25519, secret, text.data(), text.size(), signature);
        return signedPart + "." + Base64Url(signature);
    }
};

static void TestACode(const fs::path& folder) {
    FakeService service;
    service.reply.body = kKeys;
    const auto fetched = service.Make().Keys();
    Check(fetched && fetched.Value().size() == 1 && fetched.Value()[0].key.size() == 32 && service.Last().authorization.empty(), "the keys are anybody's");
    const std::vector<SigningKey> keys = fetched.Value();
    const size_t askedForKeys = service.asked.size();
    if (!UltraCrypt_IsSignatureAvailable(UltraCryptSignatureAlgorithm::Ed25519)) {
        Check(CheckCode(kCode, keys, kAt).verdict == Verdict::NoKeys, "a build without signatures checks none");
        std::printf("  (no Ed25519 in this build: the rest of the code's checks is left out)\n");
        return;
    }

    const CheckedCode good = CheckCode(kCode, keys, kAt + 10);
    Check(good.verdict == Verdict::Good && good.what == "age_18" && good.name == "Dana B." && good.strength == "met" && good.until == kAt + 300, "what the portal signs is read here");
    Check(CheckCode("https://store.ultraos.eu/verify/check/" + kCode + "/", keys, kAt).verdict == Verdict::Good, "as the address in the QR code");
    Check(CheckCode("  " + kCode + "\n", keys, kAt).verdict == Verdict::Good, "and pasted with a line's end");
    const CheckedCode acts = CheckCode(kActsCode, keys, kAt);
    Check(acts.verdict == Verdict::Good && acts.what == "acts" && acts.organisation == "Nordfertigung GmbH", "whom somebody acts for");

    Check(CheckCode(kCode, keys, kAt + 300).verdict == Verdict::Good && CheckCode(kCode, keys, kAt + 301).verdict == Verdict::TooOld, "five minutes and no longer");
    Check(CheckCode(kCode, keys, kAt - 60).verdict == Verdict::Good && CheckCode(kCode, keys, kAt - 61).verdict == Verdict::TooEarly, "a clock may be a minute off");

    // Every character, changed to its neighbour: nothing of it is good.
    static const std::string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    int passed = 0;
    for (size_t at = 0; at < kCode.size(); ++at) {
        std::string other = kCode;
        const size_t which = letters.find(other[at]);
        other[at] = which == std::string::npos ? 'A' : letters[(which ^ 1) % letters.size()];
        if (other != kCode && CheckCode(other, keys, kAt).verdict == Verdict::Good) ++passed;
    }
    Check(passed == 0, "a changed byte is refused, wherever it is");
    std::string payload = kCode;
    payload[20] = payload[20] == 'A' ? 'B' : 'A';
    const CheckedCode changed = CheckCode(payload, keys, kAt);
    Check(changed.verdict == Verdict::Changed && changed.name.empty() && changed.what.empty(), "nothing of a changed one is read");

    Check(CheckCode(kCode, {}, kAt).verdict == Verdict::NoKeys, "without the keys nothing is said");
    const Signer stranger(7), ours(3);
    Check(CheckCode(stranger.Code(R"({"s":"age_18","n":"Dana B.","l":"met","t":1798780432})", "stranger"), keys, kAt).verdict == Verdict::UnknownKey, "an unknown key");
    Check(CheckCode(stranger.Code(R"({"s":"age_18","n":"Dana B.","l":"met","t":1798780432})", "932f3f51"), keys, kAt).verdict == Verdict::Changed, "a stranger that says it is our key");
    const std::vector<SigningKey> mine = {{"ours", ours.key}};
    Check(CheckCode(ours.Code(R"({"s":"age_18","n":"Dana B.","l":"met","t":1798780432})"), mine, kAt).verdict == Verdict::Good, "a good one of this test's own key");
    Check(CheckCode(ours.Code(R"({"s":"age_18","n":"Dana B.","l":"met","t":1798780432})", "ours", "something else\n"), mine, kAt).verdict == Verdict::Changed, "a signature that was made for something else");
    for (const char* said : {R"({"s":"rich","n":"Dana B.","l":"met","t":1798780432})", R"({"s":"age_18","l":"met","t":1798780432})", R"({"s":"age_18","n":"Dana B.","l":"met"})", "[1]", "x", ""})
        Check(CheckCode(ours.Code(said), mine, kAt).verdict != Verdict::Good, std::string("what it cannot mean is not good: ") + said);
    for (const std::string& junk : {std::string(), std::string("."), std::string(".."), std::string("..."), std::string("a.b.c"), std::string(5000, 'x'), std::string("https://example.org/check/"),
                                    kCode + ".x", kCode.substr(0, kCode.rfind('.')), std::string("932f3f51.\xC3\xA9.AAAA"), kCode + "="})
        Check(CheckCode(junk, keys, kAt).verdict != Verdict::Good, "junk is not good: " + junk.substr(0, 20));
    Check(service.asked.size() == askedForKeys, "no code was asked of the service");

    // The keys on this machine: read back, and a broken file is no file.
    const std::string path = UltraCanvas::PathToUtf8(folder / "sub" / "keys.json");
    Check(LoadKeys(path).empty() && SaveKeys(keys, path), "the keys are kept");
    const std::vector<SigningKey> kept = LoadKeys(path);
    Check(kept.size() == 1 && kept[0].id == "932f3f51" && CheckCode(kCode, kept, kAt).verdict == Verdict::Good, "and check a code after a start without a network");
    if (FILE* file = std::fopen(path.c_str(), "wb")) {
        std::fputs(R"({"keys": [{"kid": "932f3f51", "key": "AAAA"}, {"kid": "", "key": "8u1Nc_VddATv7M4SPYl8HhIOlm5z7aHVsfMmaBawPKc"}]})", file);
        std::fclose(file);
    }
    Check(LoadKeys(path).empty(), "a key of another length or without a name is none");

    Check(OrganisationIn("https://store.ultraos.eu/verify/o/n83h6ce96mak/") == "n83h6ce96mak" && OrganisationIn(kCode).empty() && OrganisationIn("https://x/o/a%2Fb/").empty(), "an organisation's address");
}

// ----- the picture of a document -----

#ifdef HAS_LIBVIPS
static std::vector<uint8_t> Encoded(int w, int h, const std::string& format) {
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3, 240);
    for (int y = 0; y < h; ++y)           // the upper left quarter is blue, to see which way up it is
        for (int x = 0; x < w; ++x)
            if (x < w / 2 && y < h / 2) {
                uint8_t* p = &rgb[(static_cast<size_t>(y) * w + x) * 3];
                p[0] = 20;
                p[1] = 40;
                p[2] = 230;
            }
    return PixelFX::FileIO::SaveToBuffer(PixelFX::Conversion::FromMemory(rgb.data(), w, h, 3, PixelFX::BandFormat::FmtUChar), format);
}

// As a telephone saves it: turned by a quarter, and with where it was taken.
static std::vector<uint8_t> WithExif(const std::vector<uint8_t>& jpeg, const std::string& maker) {
    std::vector<uint8_t> tiff = {'I', 'I', 42, 0, 8, 0, 0, 0, 2, 0};
    const auto entry = [&tiff](uint16_t tag, uint16_t type, uint32_t count, uint32_t value) {
        for (const uint16_t v : {tag, type}) for (int i = 0; i < 2; ++i) tiff.push_back(static_cast<uint8_t>(v >> (8 * i)));
        for (const uint32_t v : {count, value}) for (int i = 0; i < 4; ++i) tiff.push_back(static_cast<uint8_t>(v >> (8 * i)));
    };
    entry(0x010F, 2, static_cast<uint32_t>(maker.size() + 1), 8 + 2 + 2 * 12 + 4);
    entry(0x0112, 3, 1, 6);
    tiff.insert(tiff.end(), 4, 0);
    tiff.insert(tiff.end(), maker.begin(), maker.end());
    tiff.push_back(0);
    const size_t length = 2 + 6 + tiff.size();
    std::vector<uint8_t> out(jpeg.begin(), jpeg.begin() + 2);
    for (const uint8_t byte : {uint8_t(0xFF), uint8_t(0xE1), static_cast<uint8_t>(length >> 8), static_cast<uint8_t>(length), uint8_t('E'), uint8_t('x'), uint8_t('i'), uint8_t('f'), uint8_t(0), uint8_t(0)}) out.push_back(byte);
    out.insert(out.end(), tiff.begin(), tiff.end());
    out.insert(out.end(), jpeg.begin() + 2, jpeg.end());
    return out;
}

static int FilesIn(const fs::path& folder) {
    std::error_code ec;
    int n = 0;
    for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) n += it->is_regular_file() ? 1 : 0;
    return n;
}

static void TestAPicture(const fs::path& folder) {
    std::string error;
    const int filesBefore = FilesIn(folder);
    const std::string maker = "SecretCameraOfDana";
    const std::vector<uint8_t> taken = WithExif(Encoded(1600, 1000, ".jpg[Q=90]"), maker);
    const auto picture = DocumentPicture::FromBytes(taken, error);
    Check(picture && picture->Width() == 1000 && picture->Height() == 1600, "a picture is upright: " + error);
    if (!picture) return;

    Check(!picture->AddCover({100, 100, 5, 200}) && picture->Covers().empty(), "a click that slipped is no cover");
    Check(picture->AddCover({200, 1000, 400, 80}) && picture->AddCover({950, 1550, 500, 500}), "two covers");
    Check(picture->Covers()[1].width == 50 && picture->Covers()[1].height == 50, "one that reaches over the edge is cut");
    picture->RemoveLast();
    picture->ChangeLast(10, -20, 30, 0);
    Check(picture->Covers().size() == 1 && picture->Covers()[0].x == 210 && picture->Covers()[0].y == 980 && picture->Covers()[0].width == 430, "moved and made wider");
    picture->ChangeLast(-9999, 9999, 0, -9999);
    Check(picture->Covers()[0].x == 0 && picture->Covers()[0].y + picture->Covers()[0].height == 1600 && picture->Covers()[0].height == kCoverLeast, "never out of the picture, never nothing");
    picture->RemoveLast();
    picture->AddCover({200, 1000, 400, 80});
    picture->SetStamp("Copy for UltraVerify, 2027-01-01");

    const std::string sent = picture->Jpeg(error);
    Check(sent.size() > 1000 && static_cast<uint8_t>(sent[0]) == 0xFF && static_cast<uint8_t>(sent[1]) == 0xD8, "what is sent is a JPEG: " + error);
    Check(Has(std::string(taken.begin(), taken.end()), maker) && !Has(sent, maker), "where and with what it was taken stays behind");
    std::vector<uint8_t> back(sent.begin(), sent.end());
    PixelFX::PFXImage read = PixelFX::FileIO::LoadFromMemory(back);
    Check(read.Width() == 1000 && read.Height() == 1600, "of the same size");
    const std::vector<uint8_t> pixels = PixelFX::Conversion::ToMemory(read);
    Check(pixels.size() == size_t(1000) * 1600 * 3, "in red, green and blue");
    if (pixels.size() != size_t(1000) * 1600 * 3) return;
    const auto at = [&pixels](int x, int y) { return std::array<int, 3>{pixels[(y * 1000 + x) * 3], pixels[(y * 1000 + x) * 3 + 1], pixels[(y * 1000 + x) * 3 + 2]}; };
    bool black = true;
    for (int y = 1006; y < 1076; y += 10)
        for (int x = 206; x < 596; x += 30)
            for (const int v : at(x, y)) black = black && v < 24;
    Check(black, "what is covered is black in what is sent");
    Check(at(150, 1040)[0] > 150 && at(700, 1500)[0] > 150, "and nothing beside it");
    Check(at(750, 60)[2] > 180 && at(750, 60)[0] < 90 && at(100, 60)[0] > 180, "the right way up");
    int red = 0;     // the stamp: dark red over the light part
    for (int y = 0; y < 1600; y += 4)
        for (int x = 0; x < 1000; x += 4) {
            const auto p = at(x, y);
            red += p[0] > 150 && p[1] < 170 && p[0] - p[1] > 50 ? 1 : 0;
        }
    Check(red > 200, "what it is for stands across it");

    Check(FilesIn(folder) == filesBefore, "no copy of it was left on the disk");

    const auto large = DocumentPicture::FromBytes(Encoded(5000, 3000, ".jpg[Q=80]"), error);
    Check(large && large->Width() == kPictureSide && large->Height() == 1440, "a large one is made smaller");
    Check(DocumentPicture::FromBytes(Encoded(900, 500, ".png"), error) != nullptr, "a PNG");
    error.clear();
    Check(!DocumentPicture::FromBytes(Encoded(900, 300, ".png"), error) && !error.empty(), "one too small to read is refused with a word");
    error.clear();
    Check(!DocumentPicture::FromBytes({'n', 'o'}, error) && !error.empty() && !DocumentPicture::FromBytes({}, error), "what is no picture is refused with a word");
}
#endif

int main() {
    // A home of its own: nothing of the machine's is read, and what is left
    // behind in it is seen.
    const fs::path folder = fs::temp_directory_path() / ("ultraverify-tests-" + std::to_string(static_cast<unsigned long long>(
                                reinterpret_cast<uintptr_t>(&g_checks) ^ static_cast<uintptr_t>(std::hash<std::string>{}(UltraCanvas::PathToUtf8(fs::current_path()))))));
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
#ifndef _WIN32
    for (const char* name : {"HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME"}) setenv(name, folder.c_str(), 1);
#endif
    TestThePerson();
    TestAnApplication();
    TestAnOrganisation();
    TestACode(folder);
#ifdef HAS_LIBVIPS
    TestAPicture(folder);
#else
    std::printf("  (no image library in this build: the picture's checks are left out)\n");
#endif
    fs::remove_all(folder, ec);
    std::printf("UltraVerify: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
