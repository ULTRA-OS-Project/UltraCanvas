// SmartHome/tests/MatterStackTest.cpp
// The in-tree Matter stack's codecs: TLV against the examples in appendix A
// of the Matter Core Specification, setup codes against the ones a matter.js
// test device prints, and SPAKE2+ against values matter.js computes from the
// same fixed inputs. No expected value here was made by this code.
//
// Author: UltraCanvas Framework

#include "MatterSetupPayload.h"
#include "MatterSpake2p.h"
#include "MatterTlv.h"

#include <cstdio>
#include <string>

using namespace UltraCanvas::SmartHome;
using MatterCrypto::Bytes;
namespace T = MatterTlv;

static int failures = 0;

static void Check(bool condition, const std::string& what) {
    if (condition) { std::printf("ok  %s\n", what.c_str()); }
    else           { std::printf("FAIL %s\n", what.c_str()); ++failures; }
    std::fflush(stdout);
}

static Bytes H(const std::string& hex) {
    Bytes out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        if (hex[i] == ' ') { --i; continue; }
        out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    }
    return out;
}
static std::string Hex(const Bytes& b) {
    std::string out;
    char part[3];
    for (uint8_t c : b) { std::snprintf(part, sizeof part, "%02x", c); out += part; }
    return out;
}

// Encodes `e`, compares with `hex`, decodes `hex` back and re-encodes it.
static void Round(const T::Element& e, const std::string& hex, const std::string& what) {
    const Bytes expected = H(hex);
    Check(T::Encode(e) == expected, "TLV encode: " + what);
    T::Element back;
    size_t used = 0;
    Check(T::Decode(expected, back, &used) && used == expected.size() && T::Encode(back) == expected,
          "TLV decode: " + what);
}

static T::Element ProfileTagged(T::TagKind kind, uint32_t tag, uint16_t vendor, uint16_t profile, uint64_t v) {
    T::Element e = T::UInt(T::Anonymous, v);
    e.Kind = kind;
    e.Tag = tag;
    e.VendorId = vendor;
    e.ProfileNumber = profile;
    return e;
}

int main() {
    // ---- TLV: the examples of appendix A.12 ----
    Round(T::Boolean(T::Anonymous, false), "08", "false");
    Round(T::Boolean(T::Anonymous, true), "09", "true");
    Round(T::Int(T::Anonymous, 42), "002a", "signed 42");
    Round(T::Int(T::Anonymous, -17), "00ef", "signed -17");
    Round(T::UInt(T::Anonymous, 42), "042a", "unsigned 42");
    Round(T::Int(T::Anonymous, -170000), "02f067fdff", "signed -170000");
    Round(T::UInt(T::Anonymous, 40000000000ull), "0700902f5009000000", "unsigned 40000000000");
    Round(T::Str(T::Anonymous, "Hello!"), "0c0648656c6c6f21", "UTF-8 \"Hello!\"");
    Round(T::Octets(T::Anonymous, H("0001020304")), "10050001020304", "octets");
    Round(T::Null(T::Anonymous), "14", "null");
    Round(T::Float(T::Anonymous, 17.9f), "0a33338f41", "float 17.9");
    Round(T::Double(T::Anonymous, 17.9), "0b6666666666e63140", "double 17.9");
    Round(T::Struct(T::Anonymous), "1518", "empty structure");
    Round(T::Array(T::Anonymous), "1618", "empty array");
    Round(T::List(T::Anonymous), "1718", "empty list");
    Round(T::Struct(T::Anonymous, {T::Int(0, 42), T::Int(1, -17)}), "1520002a2001ef18",
          "structure with two context-tagged members");
    Round(T::Array(T::Anonymous, {T::Int(T::Anonymous, 0), T::Int(T::Anonymous, 1), T::Int(T::Anonymous, 2),
                                  T::Int(T::Anonymous, 3), T::Int(T::Anonymous, 4)}),
          "160000000100020003000418", "array of five signed integers");
    Round(T::List(T::Anonymous, {T::Int(T::Anonymous, 1), T::Int(T::Anonymous, 2), T::Int(T::Anonymous, 3)}),
          "1700010002000318", "list of three");
    Round(T::UInt(1, 42), "24012a", "context tag 1");
    Round(ProfileTagged(T::TagKind::CommonProfile, 1, 0, 0, 42), "4401002a", "common profile 2-byte tag");
    Round(ProfileTagged(T::TagKind::CommonProfile, 100000, 0, 0, 42), "64a08601002a", "common profile 4-byte tag");
    Round(ProfileTagged(T::TagKind::FullyQualified, 1, 0xFFF1, 0xDEED, 42), "c4f1ffedde01002a",
          "fully-qualified 6-byte tag");
    Round(ProfileTagged(T::TagKind::FullyQualified, 0xAA55FEED, 0xFFF1, 0xDEED, 42), "e4f1ffeddeedfe55aa2a",
          "fully-qualified 8-byte tag");
    {
        // A sender may use a wider form than needed; it must still read.
        T::Element e;
        Check(T::Decode(H("012a00"), e) && e.ElementType == T::Type::Signed && e.Int == 42,
              "TLV decode: two-byte signed 42");
        Check(T::Decode(H("0d080048656c6c6f21"), e) == false, "TLV decode: a length past the end is refused");
        Check(!T::Decode(H("1520002a"), e), "TLV decode: an unclosed structure is refused");
        Bytes deep;
        for (int i = 0; i < 40; ++i) deep.push_back(0x16);
        for (int i = 0; i < 40; ++i) deep.push_back(0x18);
        Check(!T::Decode(deep, e), "TLV decode: nesting deeper than 32 is refused");
        T::Element s;
        Check(T::Decode(H("1520002a2401ff18"), s), "TLV decode: a structure");
        uint64_t u = 0;
        int64_t i = 0;
        Check(s.GetUInt(1, u) && u == 255 && s.GetInt(0, i) && i == 42 && !s.GetUInt(2, u),
              "TLV members read by context tag");
    }

    // ---- Setup codes: as the matter.js test light printed them ----
    {
        MatterSetupPayload p;
        std::string error;
        Check(ParseMatterSetupCode("36321920115", p, error) && p.Passcode == 32962291 && p.ShortDiscriminator &&
                  p.MatchesDiscriminator(4062) && !p.MatchesDiscriminator(1000),
              "manual code 36321920115: passcode 32962291, discriminator 4062");
        Check(ParseMatterSetupCode(" 3632-192-0115 ", p, error), "manual code with spaces and dashes");
        Check(!ParseMatterSetupCode("36321920116", p, error), "manual code with a wrong check digit is refused");
        Check(!ParseMatterSetupCode("3632192011", p, error), "a 10-digit code is refused");

        Check(ParseMatterSetupCode("MT:Y.K90KCZ16JE5I7HQ00", p, error) && p.Passcode == 32962291 &&
                  p.Discriminator == 4062 && !p.ShortDiscriminator && p.VendorId == 0xFFF1 &&
                  p.ProductId == 0x8000,
              "QR MT:Y.K90KCZ16JE5I7HQ00: passcode, discriminator, vendor and product");
        Check(MakeMatterQrCode(p) == "MT:Y.K90KCZ16JE5I7HQ00", "the QR text made again from its fields");
        MatterSetupPayload plain = p;
        plain.VendorId = 0;
        plain.ProductId = 0;
        Check(MakeMatterManualCode(plain) == "36321920115", "the manual code made from passcode and discriminator");
        Check(!ParseMatterSetupCode("MT:Y.K90KCZ16JE5I7HQ0", p, error), "a QR text one character short is refused");

        // connectedhomeip's own example: passcode 20202021, discriminator 3840.
        Check(ParseMatterSetupCode("MT:-24J0AFN00KA0648G00", p, error) && p.Passcode == 20202021 &&
                  p.Discriminator == 3840 && p.VendorId == 0xFFF1 && p.ProductId == 0x8001,
              "QR MT:-24J0AFN00KA0648G00 (the SDK's example device)");
        Check(ParseMatterSetupCode("34970112332", p, error) && p.Passcode == 20202021 && p.MatchesDiscriminator(3840),
              "manual code 34970112332 (the SDK's example device)");
        Check(!IsValidMatterPasscode(11111111) && !IsValidMatterPasscode(12345678) && IsValidMatterPasscode(20202021),
              "forbidden passcodes");
    }

    // ---- SPAKE2+: matter.js's results for the same inputs ----
    {
        const Bytes salt = {'S', 'P', 'A', 'K', 'E', '2', 'P', ' ', 'K', 'e', 'y', ' ', 'S', 'a', 'l', 't'};
        Bytes w0, w1, w0b, L;
        MatterSpake2p::ComputeW0W1(20202021, salt, 1000, w0, w1);
        MatterSpake2p::ComputeVerifier(20202021, salt, 1000, w0b, L);
        Check(Hex(w0) == "b96170aae803346884724fe9a3b287c30330c2a660375d17bb205a8cf1aecb35" && w0 == w0b, "w0");
        Check(Hex(w1) == "823d264225e36f4923b43ad64f8c862a30f4a129bbf9ee8074a32d6d67586a90", "w1");
        Check(Hex(L) == "0457f8ab79ee253ab6a8e46bb09e543ae422736de501e3db37d441fe344920d095"
                        "48e4c18240630c4ff4913c53513839b7c07fcc0627a1b8573a149fcd1fa466cf", "L = w1·G");

        const Bytes context(32, 0x11);
        MatterSpake2p::Prover prover(context, w0, w1);
        MatterSpake2p::Verifier verifier(context, w0, L);
        Bytes X, Y;
        MatterSpake2p::Result a, b;
        Check(prover.Start(X, Bytes(32, 0x0a)) &&
                  Hex(X) == "04c39c70090b02bde8b552ef8072bf7af7450e6ba7ea43fc544da9fc4509865ebf"
                            "86229c19aea56d8732b4979037ae13af9a6fbf8e4fa1b2f6cbba373b7660b9cc", "X");
        Check(verifier.Respond(X, Y, b, Bytes(32, 0x0b)) &&
                  Hex(Y) == "041a4748d27ffaaf93fa255230e70f586075c7c7f132d97795248b73898e256d0f"
                            "aa428739d309c6f0c02c76097777c054a6470d4eb13aa241d0840cf0469f0455", "Y");
        Check(prover.Finish(Y, a), "prover finishes");
        Check(Hex(a.Ke) == "35288ccfd3259c0814e2c8f283b9a404" && a.Ke == b.Ke, "Ke on both sides");
        Check(Hex(a.ConfirmA) == "796498b9b00bd51de4334b4ea2c50f8d458d58aa14969e78dab581ab392d8ad4" &&
                  a.ConfirmA == b.ConfirmA, "cA");
        Check(Hex(a.ConfirmB) == "7a1d4f506d276213c78e5ae975da94c335a29b167ab477b89dc97e4549f68382" &&
                  a.ConfirmB == b.ConfirmB, "cB");

        // A wrong passcode gives other confirmations.
        Bytes w0x, w1x;
        MatterSpake2p::ComputeW0W1(20202022, salt, 1000, w0x, w1x);
        MatterSpake2p::Prover wrong(context, w0x, w1x);
        MatterSpake2p::Result c;
        Bytes X2;
        Check(wrong.Start(X2) && verifier.Respond(X2, Y, b) && wrong.Finish(Y, c) && c.ConfirmB != b.ConfirmB,
              "a wrong passcode does not confirm");
        Check(!prover.Finish(Bytes(65, 0x04), a), "a Y off the curve is refused");
    }

    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
