// MatterCertificate.cpp
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterCertificate.h"

#include "MatterCrypto.h"
#include "MatterTlv.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;

uint64_t MatterCertificate::SubjectNumber(uint8_t tag) const {
    for (const auto& a : Subject) if (a.Tag == tag) return a.Number;
    return 0;
}

uint64_t MatterCertificate::IssuerNumber(uint8_t tag) const {
    for (const auto& a : Issuer) if (a.Tag == tag) return a.Number;
    return 0;
}

namespace MatterCert {

namespace {

constexpr uint32_t kEpochOffset = 946684800;   // 2000-01-01 in Unix time

// ---- DER writing ----

void Append(CertBytes& out, const CertBytes& more) { out.insert(out.end(), more.begin(), more.end()); }

CertBytes Der(uint8_t tag, const CertBytes& content) {
    CertBytes out{tag};
    const size_t n = content.size();
    if (n < 0x80) out.push_back(static_cast<uint8_t>(n));
    else if (n <= 0xFF) { out.push_back(0x81); out.push_back(static_cast<uint8_t>(n)); }
    else { out.push_back(0x82); out.push_back(static_cast<uint8_t>(n >> 8)); out.push_back(static_cast<uint8_t>(n)); }
    Append(out, content);
    return out;
}

CertBytes Seq(std::initializer_list<CertBytes> parts) {
    CertBytes content;
    for (const auto& p : parts) Append(content, p);
    return Der(0x30, content);
}

CertBytes Oid(std::initializer_list<uint8_t> bytes) { return Der(0x06, CertBytes(bytes)); }

const CertBytes& OidEcdsaSha256() { static const CertBytes o = Oid({0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02}); return o; }

// The attribute's OID and DER string type.
bool AttributeOid(uint8_t tag, CertBytes& oid, uint8_t& stringType) {
    const bool printable = (tag & 0x80) != 0;
    const uint8_t base = tag & 0x7F;
    static const uint8_t standard[17] = {0, 3, 4, 5, 6, 7, 8, 10, 11, 12, 41, 42, 43, 44, 46, 65, 0};
    stringType = printable ? 0x13 : 0x0C;
    if (base >= 1 && base <= 15) {
        oid = Oid({0x55, 0x04, standard[base]});
        return true;
    }
    if (base == 16) {
        oid = Oid({0x09, 0x92, 0x26, 0x89, 0x93, 0xf2, 0x2c, 0x64, 0x01, 0x19});
        stringType = 0x16;   // IA5String
        return true;
    }
    if (base >= 17 && base <= 22 && !printable) {
        oid = Oid({0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0xa2, 0x7c, 0x01, static_cast<uint8_t>(base - 16)});
        return true;
    }
    return false;
}

CertBytes Name(const std::vector<MatterDnAttribute>& attributes) {
    CertBytes rdns;
    for (const auto& a : attributes) {
        CertBytes oid;
        uint8_t stringType = 0;
        if (!AttributeOid(a.Tag, oid, stringType)) continue;
        std::string text = a.Text;
        const uint8_t base = a.Tag & 0x7F;
        if (base >= 17) {
            char hex[17];
            if (base == MatterDn::FirmwareSigningId || base == MatterDn::NocCat)
                std::snprintf(hex, sizeof hex, "%08X", static_cast<unsigned>(a.Number));
            else
                std::snprintf(hex, sizeof hex, "%016llX", static_cast<unsigned long long>(a.Number));
            text = hex;
        }
        Append(rdns, Der(0x31, Seq({oid, Der(stringType, CertBytes(text.begin(), text.end()))})));
    }
    return Der(0x30, rdns);
}

CertBytes Time(uint32_t matterSeconds, bool notAfter) {
    if (notAfter && matterSeconds == 0) {
        const std::string never = "99991231235959Z";
        return Der(0x18, CertBytes(never.begin(), never.end()));
    }
    // Days to a civil date (Howard Hinnant's algorithm).
    const int64_t unixSeconds = static_cast<int64_t>(matterSeconds) + kEpochOffset;
    int64_t days = unixSeconds / 86400;
    const int64_t secondsOfDay = unixSeconds % 86400;
    days += 719468;
    const int64_t era = days / 146097;
    const int64_t doe = days - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t year = yoe + era * 400;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t day = doy - (153 * mp + 2) / 5 + 1;
    const int64_t month = mp < 10 ? mp + 3 : mp - 9;
    if (month <= 2) ++year;
    char text[32];
    const int h = static_cast<int>(secondsOfDay / 3600), m = static_cast<int>(secondsOfDay / 60 % 60),
              s = static_cast<int>(secondsOfDay % 60);
    if (year < 2050) {
        std::snprintf(text, sizeof text, "%02d%02d%02d%02d%02d%02dZ", static_cast<int>(year % 100),
                      static_cast<int>(month), static_cast<int>(day), h, m, s);
        return Der(0x17, CertBytes(text, text + 13));
    }
    std::snprintf(text, sizeof text, "%04d%02d%02d%02d%02d%02dZ", static_cast<int>(year), static_cast<int>(month),
                  static_cast<int>(day), h, m, s);
    return Der(0x18, CertBytes(text, text + 15));
}

CertBytes Extension(const CertBytes& oid, bool critical, const CertBytes& value) {
    if (critical) return Seq({oid, Der(0x01, {0xFF}), Der(0x04, value)});
    return Seq({oid, Der(0x04, value)});
}

CertBytes ExtensionDer(const MatterCertificate& c, uint8_t which) {
    switch (which) {
        case 1: {
            CertBytes content;
            if (c.IsCa) Append(content, Der(0x01, {0xFF}));
            if (c.PathLength >= 0) Append(content, Der(0x02, {static_cast<uint8_t>(c.PathLength)}));
            return Extension(Oid({0x55, 0x1d, 0x13}), true, Der(0x30, content));
        }
        case 2: {
            // A BIT STRING whose bit 0 is the first byte's top bit, with no
            // trailing zero bits (DER).
            int highest = -1;
            for (int b = 0; b < 16; ++b) if (c.KeyUsage & (1u << b)) highest = b;
            const int bits = highest + 1;
            const int bytes = (bits + 7) / 8;
            CertBytes value{static_cast<uint8_t>(bytes * 8 - bits)};
            for (int i = 0; i < bytes; ++i) {
                uint8_t byte = 0;
                for (int k = 0; k < 8; ++k) {
                    if (c.KeyUsage & (1u << (i * 8 + k))) byte |= static_cast<uint8_t>(0x80 >> k);
                }
                value.push_back(byte);
            }
            return Extension(Oid({0x55, 0x1d, 0x0f}), true, Der(0x03, value));
        }
        case 3: {
            static const uint8_t purpose[7] = {0, 1, 2, 3, 4, 8, 9};
            CertBytes oids;
            for (uint8_t usage : c.ExtendedKeyUsage) {
                if (usage >= 1 && usage <= 6)
                    Append(oids, Oid({0x2b, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, purpose[usage]}));
            }
            return Extension(Oid({0x55, 0x1d, 0x25}), true, Der(0x30, oids));
        }
        case 4: return Extension(Oid({0x55, 0x1d, 0x0e}), false, Der(0x04, c.SubjectKeyId));
        case 5: return Extension(Oid({0x55, 0x1d, 0x23}), false, Seq({Der(0x80, c.AuthorityKeyId)}));
        default: return {};
    }
}

// ---- DER reading ----

struct DerItem {
    uint8_t Tag = 0;
    const uint8_t* Content = nullptr;
    size_t Length = 0;
    const uint8_t* Start = nullptr;   // the tag byte
    size_t Total = 0;                 // tag, length and content
};

struct DerReader {
    const uint8_t* p;
    size_t n;
    bool Next(DerItem& item) {
        if (n < 2) return false;
        item.Start = p;
        item.Tag = p[0];
        size_t length = p[1];
        size_t header = 2;
        if (length & 0x80) {
            const size_t count = length & 0x7F;
            if (count == 0 || count > 3 || n < 2 + count) return false;
            length = 0;
            for (size_t i = 0; i < count; ++i) length = (length << 8) | p[2 + i];
            header += count;
        }
        if (n - header < length) return false;
        item.Content = p + header;
        item.Length = length;
        item.Total = header + length;
        p += item.Total;
        n -= item.Total;
        return true;
    }
};

bool ReadSpki(const DerItem& spki, CertBytes& publicKey) {
    DerReader r{spki.Content, spki.Length};
    DerItem algorithm, bits;
    if (!r.Next(algorithm) || algorithm.Tag != 0x30 || !r.Next(bits) || bits.Tag != 0x03) return false;
    if (bits.Length != 66 || bits.Content[0] != 0 || bits.Content[1] != 0x04) return false;
    publicKey.assign(bits.Content + 1, bits.Content + bits.Length);
    return true;
}

bool ReadSignature(const DerItem& bits, CertBytes& signature) {
    if (bits.Tag != 0x03 || bits.Length < 2 || bits.Content[0] != 0) return false;
    return MatterCrypto::P256::SignatureFromDer(CertBytes(bits.Content + 1, bits.Content + bits.Length), signature);
}

// ---- TLV ----

T::Element DnList(uint32_t tag, const std::vector<MatterDnAttribute>& attributes) {
    T::Element list = T::List(tag);
    for (const auto& a : attributes) {
        if ((a.Tag & 0x7F) >= 17) list.Add(T::UInt(a.Tag, a.Number));
        else list.Add(T::Str(a.Tag, a.Text));
    }
    return list;
}

bool ReadDn(const T::Element* list, std::vector<MatterDnAttribute>& out) {
    if (!list || list->ElementType != T::Type::List) return false;
    for (const auto& item : list->Items) {
        if (item.Kind != T::TagKind::Context) return false;
        MatterDnAttribute a;
        a.Tag = static_cast<uint8_t>(item.Tag);
        if ((a.Tag & 0x7F) >= 17) {
            if (item.ElementType != T::Type::Unsigned) return false;
            a.Number = item.UInt;
        } else {
            if (item.ElementType != T::Type::Utf8) return false;
            a.Text = item.Text();
        }
        out.push_back(std::move(a));
    }
    return true;
}

std::vector<uint8_t> Order(const MatterCertificate& c) {
    if (!c.ExtensionOrder.empty()) return c.ExtensionOrder;
    std::vector<uint8_t> order;
    if (c.HasBasicConstraints) order.push_back(1);
    if (c.KeyUsage) order.push_back(2);
    if (!c.ExtendedKeyUsage.empty()) order.push_back(3);
    if (!c.SubjectKeyId.empty()) order.push_back(4);
    if (!c.AuthorityKeyId.empty()) order.push_back(5);
    for (size_t i = 0; i < c.FutureExtensions.size(); ++i) order.push_back(6);
    return order;
}

}  // namespace

bool Decode(const CertBytes& tlv, MatterCertificate& c) {
    T::Element root;
    if (!T::Decode(tlv, root) || root.ElementType != T::Type::Structure) return false;
    c = MatterCertificate();
    uint64_t algorithm = 0, keyAlgorithm = 0, curve = 0, notBefore = 0, notAfter = 0;
    if (!root.GetOctets(1, c.Serial) || !root.GetUInt(2, algorithm) || algorithm != 1) return false;
    if (!ReadDn(root.Find(3), c.Issuer) || !ReadDn(root.Find(6), c.Subject)) return false;
    if (!root.GetUInt(4, notBefore) || !root.GetUInt(5, notAfter) || notBefore > 0xFFFFFFFFu || notAfter > 0xFFFFFFFFu)
        return false;
    c.NotBefore = static_cast<uint32_t>(notBefore);
    c.NotAfter = static_cast<uint32_t>(notAfter);
    if (!root.GetUInt(7, keyAlgorithm) || keyAlgorithm != 1 || !root.GetUInt(8, curve) || curve != 1) return false;
    if (!root.GetOctets(9, c.PublicKey) || c.PublicKey.size() != 65) return false;
    const T::Element* extensions = root.Find(10);
    if (!extensions || extensions->ElementType != T::Type::List) return false;
    for (const auto& e : extensions->Items) {
        if (e.Kind != T::TagKind::Context) return false;
        switch (e.Tag) {
            case 1:
                if (e.ElementType != T::Type::Structure) return false;
                c.HasBasicConstraints = true;
                e.GetBool(1, c.IsCa);
                if (uint64_t length = 0; e.GetUInt(2, length)) c.PathLength = static_cast<int>(length & 0xFF);
                break;
            case 2:
                if (e.ElementType != T::Type::Unsigned) return false;
                c.KeyUsage = static_cast<uint16_t>(e.UInt);
                break;
            case 3:
                if (e.ElementType != T::Type::Array) return false;
                for (const auto& usage : e.Items) c.ExtendedKeyUsage.push_back(static_cast<uint8_t>(usage.UInt));
                break;
            case 4: if (e.ElementType != T::Type::Octets) return false; c.SubjectKeyId = e.Data; break;
            case 5: if (e.ElementType != T::Type::Octets) return false; c.AuthorityKeyId = e.Data; break;
            case 6: if (e.ElementType != T::Type::Octets) return false; c.FutureExtensions.push_back(e.Data); break;
            default: return false;
        }
        c.ExtensionOrder.push_back(static_cast<uint8_t>(e.Tag));
    }
    return root.GetOctets(11, c.Signature) && c.Signature.size() == 64;
}

CertBytes Encode(const MatterCertificate& c) {
    T::Element root = T::Struct(T::Anonymous);
    root.Add(T::Octets(1, c.Serial));
    root.Add(T::UInt(2, 1));
    root.Add(DnList(3, c.Issuer));
    root.Add(T::UInt(4, c.NotBefore));
    root.Add(T::UInt(5, c.NotAfter));
    root.Add(DnList(6, c.Subject));
    root.Add(T::UInt(7, 1));
    root.Add(T::UInt(8, 1));
    root.Add(T::Octets(9, c.PublicKey));
    T::Element extensions = T::List(10);
    size_t future = 0;
    for (uint8_t which : Order(c)) {
        switch (which) {
            case 1: {
                T::Element bc = T::Struct(1, {T::Boolean(1, c.IsCa)});
                if (c.PathLength >= 0) bc.Add(T::UInt(2, static_cast<uint64_t>(c.PathLength)));
                extensions.Add(bc);
                break;
            }
            case 2: extensions.Add(T::UInt(2, c.KeyUsage)); break;
            case 3: {
                T::Element eku = T::Array(3);
                for (uint8_t usage : c.ExtendedKeyUsage) eku.Add(T::UInt(T::Anonymous, usage));
                extensions.Add(eku);
                break;
            }
            case 4: extensions.Add(T::Octets(4, c.SubjectKeyId)); break;
            case 5: extensions.Add(T::Octets(5, c.AuthorityKeyId)); break;
            case 6: if (future < c.FutureExtensions.size()) extensions.Add(T::Octets(6, c.FutureExtensions[future++])); break;
            default: break;
        }
    }
    root.Add(extensions);
    root.Add(T::Octets(11, c.Signature));
    return T::Encode(root);
}

CertBytes TbsDer(const MatterCertificate& c) {
    const CertBytes spki = Seq({Seq({Oid({0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01}),
                                     Oid({0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07})}),
                                [&] {
                                    CertBytes bits{0x00};
                                    Append(bits, c.PublicKey);
                                    return Der(0x03, bits);
                                }()});
    CertBytes extensions;
    size_t future = 0;
    for (uint8_t which : Order(c)) {
        if (which == 6) {
            if (future < c.FutureExtensions.size()) Append(extensions, c.FutureExtensions[future++]);
        } else {
            Append(extensions, ExtensionDer(c, which));
        }
    }
    return Seq({Der(0xA0, Der(0x02, {0x02})), Der(0x02, c.Serial), Seq({OidEcdsaSha256()}), Name(c.Issuer),
                Seq({Time(c.NotBefore, false), Time(c.NotAfter, true)}), Name(c.Subject), spki,
                Der(0xA3, Der(0x30, extensions))});
}

CertBytes ToX509(const MatterCertificate& c) {
    CertBytes bits{0x00};
    Append(bits, MatterCrypto::P256::SignatureToDer(c.Signature));
    return Seq({TbsDer(c), Seq({OidEcdsaSha256()}), Der(0x03, bits)});
}

bool Sign(MatterCertificate& c, const CertBytes& issuerPrivateKey) {
    return MatterCrypto::P256::Sign(issuerPrivateKey, TbsDer(c), c.Signature);
}

bool VerifySignature(const MatterCertificate& c, const CertBytes& issuerPublicKey) {
    return c.Signature.size() == 64 && MatterCrypto::P256::Verify(issuerPublicKey, TbsDer(c), c.Signature);
}

CertBytes KeyId(const CertBytes& publicKey) {
    const CertBytes hash = MatterCrypto::Sha256Of(publicKey);
    return CertBytes(hash.begin(), hash.begin() + 20);
}

uint32_t MatterEpochNow() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const int64_t unixSeconds = std::chrono::duration_cast<std::chrono::seconds>(now).count();
    return unixSeconds > kEpochOffset ? static_cast<uint32_t>(unixSeconds - kEpochOffset) : 0;
}

namespace {

bool SameOid(const DerItem& item, std::initializer_list<uint8_t> oid) {
    return item.Tag == 0x06 && item.Length == oid.size() && std::equal(oid.begin(), oid.end(), item.Content);
}

// UTCTime or GeneralizedTime, in Unix seconds.
bool ReadTime(const DerItem& item, int64_t& out) {
    const std::string text(reinterpret_cast<const char*>(item.Content), item.Length);
    int year = 0, at = 0;
    auto digits = [&](int count, int& value) {
        value = 0;
        for (int i = 0; i < count; ++i) {
            if (at >= static_cast<int>(text.size()) || text[at] < '0' || text[at] > '9') return false;
            value = value * 10 + (text[at++] - '0');
        }
        return true;
    };
    if (item.Tag == 0x17) {
        if (!digits(2, year)) return false;
        year += year < 50 ? 2000 : 1900;
    } else if (item.Tag == 0x18) {
        if (!digits(4, year)) return false;
    } else {
        return false;
    }
    int month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (!digits(2, month) || !digits(2, day) || !digits(2, hour) || !digits(2, minute) || !digits(2, second) ||
        at >= static_cast<int>(text.size()) || text[at] != 'Z' || month < 1 || month > 12 || day < 1 || day > 31)
        return false;
    // Days from a civil date (Howard Hinnant's algorithm).
    const int y = year - (month <= 2 ? 1 : 0);
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const int64_t days = static_cast<int64_t>(era) * 146097 + doe - 719468;
    out = days * 86400 + hour * 3600 + minute * 60 + second;
    return true;
}

int HexValue(const std::string& text) {
    if (text.size() != 4) return -1;
    int value = 0;
    for (char c : text) {
        int d = -1;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        if (d < 0) return -1;
        value = value * 16 + d;
    }
    return value;
}

void ReadName(const DerItem& name, MatterX509Info& info, bool subject) {
    DerReader rdns{name.Content, name.Length};
    DerItem set;
    while (rdns.Next(set)) {
        if (set.Tag != 0x31) continue;
        DerReader attributes{set.Content, set.Length};
        DerItem attribute;
        while (attributes.Next(attribute)) {
            DerReader parts{attribute.Content, attribute.Length};
            DerItem oid, value;
            if (attribute.Tag != 0x30 || !parts.Next(oid) || !parts.Next(value) || !subject) continue;
            const std::string text(reinterpret_cast<const char*>(value.Content), value.Length);
            if (SameOid(oid, {0x55, 0x04, 0x03})) info.CommonName = text;
            else if (SameOid(oid, {0x55, 0x04, 0x0a})) info.Organization = text;
            else if (SameOid(oid, {0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0xa2, 0x7c, 0x02, 0x01})) info.VendorId = HexValue(text);
            else if (SameOid(oid, {0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0xa2, 0x7c, 0x02, 0x02})) info.ProductId = HexValue(text);
        }
    }
    if (!subject) return;
    // Early certificates carry the ids in the common name: "... Mvid:FFF1 Mpid:8000".
    auto fromCommonName = [&](const char* key, int& out) {
        const size_t at = info.CommonName.find(key);
        if (out < 0 && at != std::string::npos) out = HexValue(info.CommonName.substr(at + 5, 4));
    };
    fromCommonName("Mvid:", info.VendorId);
    fromCommonName("Mpid:", info.ProductId);
}

void ReadExtensions(const DerItem& wrapper, MatterX509Info& info) {
    DerReader outer{wrapper.Content, wrapper.Length};
    DerItem list;
    if (!outer.Next(list) || list.Tag != 0x30) return;
    DerReader extensions{list.Content, list.Length};
    DerItem extension;
    while (extensions.Next(extension)) {
        DerReader parts{extension.Content, extension.Length};
        DerItem oid, value;
        if (!parts.Next(oid) || !parts.Next(value)) continue;
        if (value.Tag == 0x01 && !parts.Next(value)) continue;   // critical
        if (value.Tag != 0x04) continue;
        DerReader inner{value.Content, value.Length};
        DerItem content;
        if (!inner.Next(content)) continue;
        if (SameOid(oid, {0x55, 0x1d, 0x0e}) && content.Tag == 0x04) {
            info.SubjectKeyId.assign(content.Content, content.Content + content.Length);
        } else if (SameOid(oid, {0x55, 0x1d, 0x23}) && content.Tag == 0x30) {
            DerReader fields{content.Content, content.Length};
            DerItem field;
            while (fields.Next(field)) {
                if (field.Tag == 0x80) info.AuthorityKeyId.assign(field.Content, field.Content + field.Length);
            }
        } else if (SameOid(oid, {0x55, 0x1d, 0x13}) && content.Tag == 0x30) {
            info.HasBasicConstraints = true;
            DerReader fields{content.Content, content.Length};
            DerItem field;
            while (fields.Next(field)) {
                if (field.Tag == 0x01 && field.Length == 1) info.IsCa = field.Content[0] != 0;
                if (field.Tag == 0x02 && field.Length >= 1 && field.Length <= 2) {
                    info.PathLength = 0;
                    for (size_t i = 0; i < field.Length; ++i) info.PathLength = (info.PathLength << 8) | field.Content[i];
                }
            }
        }
    }
}

}  // namespace

bool ParseX509Info(const CertBytes& der, MatterX509Info& info) {
    info = MatterX509Info();
    DerReader outer{der.data(), der.size()};
    DerItem certificate;
    if (!outer.Next(certificate) || certificate.Tag != 0x30) return false;
    DerReader parts{certificate.Content, certificate.Length};
    DerItem tbsItem, algorithm, bits;
    if (!parts.Next(tbsItem) || tbsItem.Tag != 0x30 || !parts.Next(algorithm) || algorithm.Tag != 0x30 ||
        !parts.Next(bits))
        return false;
    {
        DerReader a{algorithm.Content, algorithm.Length};
        DerItem oid;
        if (!a.Next(oid) || !SameOid(oid, {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02})) return false;
    }
    info.Tbs.assign(tbsItem.Start, tbsItem.Start + tbsItem.Total);
    if (!ReadSignature(bits, info.Signature)) return false;
    DerReader fields{tbsItem.Content, tbsItem.Length};
    DerItem item, serial, signatureAlgorithm, issuer, validity, subject, spki;
    if (!fields.Next(item)) return false;
    if (item.Tag == 0xA0) {
        if (!fields.Next(serial)) return false;
    } else {
        serial = item;
    }
    if (serial.Tag != 0x02 || !fields.Next(signatureAlgorithm) || !fields.Next(issuer) || issuer.Tag != 0x30 ||
        !fields.Next(validity) || validity.Tag != 0x30 || !fields.Next(subject) || subject.Tag != 0x30 ||
        !fields.Next(spki) || spki.Tag != 0x30)
        return false;
    info.Issuer.assign(issuer.Start, issuer.Start + issuer.Total);
    info.Subject.assign(subject.Start, subject.Start + subject.Total);
    {
        DerReader times{validity.Content, validity.Length};
        DerItem from, to;
        if (!times.Next(from) || !times.Next(to) || !ReadTime(from, info.NotBefore) || !ReadTime(to, info.NotAfter))
            return false;
    }
    ReadName(subject, info, true);
    ReadSpki(spki, info.PublicKey);   // stays empty for a key that is not P-256
    while (fields.Next(item)) {
        if (item.Tag == 0xA3) ReadExtensions(item, info);
    }
    return true;
}

bool ParseX509(const CertBytes& der, CertBytes& tbs, CertBytes& publicKey, CertBytes& signature) {
    MatterX509Info info;
    if (!ParseX509Info(der, info) || info.PublicKey.empty()) return false;
    tbs = std::move(info.Tbs);
    publicKey = std::move(info.PublicKey);
    signature = std::move(info.Signature);
    return true;
}

std::vector<CertBytes> FromPem(const std::string& pem) {
    std::vector<CertBytes> out;
    const std::string begin = "-----BEGIN CERTIFICATE-----", end = "-----END CERTIFICATE-----";
    size_t at = 0;
    while ((at = pem.find(begin, at)) != std::string::npos) {
        const size_t from = at + begin.size();
        const size_t to = pem.find(end, from);
        if (to == std::string::npos) break;
        CertBytes der;
        uint32_t buffer = 0;
        int bits = 0;
        bool bad = false;
        for (size_t i = from; i < to; ++i) {
            const char c = pem[i];
            int value;
            if (c >= 'A' && c <= 'Z') value = c - 'A';
            else if (c >= 'a' && c <= 'z') value = c - 'a' + 26;
            else if (c >= '0' && c <= '9') value = c - '0' + 52;
            else if (c == '+') value = 62;
            else if (c == '/') value = 63;
            else if (c == '=' || c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
            else { bad = true; break; }
            buffer = (buffer << 6) | static_cast<uint32_t>(value);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                der.push_back(static_cast<uint8_t>(buffer >> bits));
            }
        }
        if (!bad) out.push_back(std::move(der));
        at = to + end.size();
    }
    return out;
}

namespace {
const std::initializer_list<uint8_t> kOidSignedData = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x07, 0x02};
const std::initializer_list<uint8_t> kOidData = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x07, 0x01};
const std::initializer_list<uint8_t> kOidSha256 = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01};
}  // namespace

bool ParseCmsSignedData(const CertBytes& der, CertBytes& content, CertBytes& signerKeyId, CertBytes& signature) {
    DerReader outer{der.data(), der.size()};
    DerItem contentInfo;
    if (!outer.Next(contentInfo) || contentInfo.Tag != 0x30) return false;
    DerReader ci{contentInfo.Content, contentInfo.Length};
    DerItem type, explicitContent, signedData;
    if (!ci.Next(type) || !SameOid(type, kOidSignedData) || !ci.Next(explicitContent) || explicitContent.Tag != 0xA0)
        return false;
    DerReader wrapper{explicitContent.Content, explicitContent.Length};
    if (!wrapper.Next(signedData) || signedData.Tag != 0x30) return false;
    DerReader sd{signedData.Content, signedData.Length};
    DerItem version, digestAlgorithms, encapsulated, item;
    if (!sd.Next(version) || version.Tag != 0x02 || !sd.Next(digestAlgorithms) || digestAlgorithms.Tag != 0x31 ||
        !sd.Next(encapsulated) || encapsulated.Tag != 0x30)
        return false;
    {
        DerReader e{encapsulated.Content, encapsulated.Length};
        DerItem eType, eExplicit, eOctets;
        if (!e.Next(eType) || !SameOid(eType, kOidData) || !e.Next(eExplicit) || eExplicit.Tag != 0xA0) return false;
        DerReader inner{eExplicit.Content, eExplicit.Length};
        if (!inner.Next(eOctets) || eOctets.Tag != 0x04) return false;
        content.assign(eOctets.Content, eOctets.Content + eOctets.Length);
    }
    // Certificates [0] and CRLs [1] may come before the signer infos.
    do {
        if (!sd.Next(item)) return false;
    } while (item.Tag != 0x31);
    DerReader signers{item.Content, item.Length};
    DerItem signer;
    if (!signers.Next(signer) || signer.Tag != 0x30) return false;
    DerReader si{signer.Content, signer.Length};
    DerItem siVersion, sid, digest, next;
    if (!si.Next(siVersion) || !si.Next(sid) || sid.Tag != 0x80 || !si.Next(digest) || digest.Tag != 0x30 ||
        !si.Next(next))
        return false;
    {
        DerReader d{digest.Content, digest.Length};
        DerItem oid;
        if (!d.Next(oid) || !SameOid(oid, kOidSha256)) return false;
    }
    if (next.Tag == 0xA0) return false;   // signed attributes: not the form Matter uses
    DerItem signatureItem;
    if (next.Tag != 0x30 || !si.Next(signatureItem) || signatureItem.Tag != 0x04) return false;
    {
        DerReader a{next.Content, next.Length};
        DerItem oid;
        if (!a.Next(oid) || !SameOid(oid, {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02})) return false;
    }
    signerKeyId.assign(sid.Content, sid.Content + sid.Length);
    return MatterCrypto::P256::SignatureFromDer(
        CertBytes(signatureItem.Content, signatureItem.Content + signatureItem.Length), signature);
}

CertBytes MakeCmsSignedData(const CertBytes& content, const CertBytes& signerKeyId, const CertBytes& privateKey) {
    CertBytes raw;
    if (!MatterCrypto::P256::Sign(privateKey, content, raw)) return {};
    const CertBytes derSignature = MatterCrypto::P256::SignatureToDer(raw);
    const CertBytes sha256 = Seq({Der(0x06, CertBytes(kOidSha256))});
    const CertBytes signerInfo =
        Seq({Der(0x02, {0x03}), Der(0x80, signerKeyId), sha256, Seq({OidEcdsaSha256()}), Der(0x04, derSignature)});
    const CertBytes signedData = Seq({Der(0x02, {0x03}), Der(0x31, sha256),
                                      Seq({Der(0x06, CertBytes(kOidData)), Der(0xA0, Der(0x04, content))}),
                                      Der(0x31, signerInfo)});
    return Seq({Der(0x06, CertBytes(kOidSignedData)), Der(0xA0, signedData)});
}

bool ParseCsr(const CertBytes& der, CertBytes& publicKey) {
    DerReader outer{der.data(), der.size()};
    DerItem request;
    if (!outer.Next(request) || request.Tag != 0x30) return false;
    DerReader parts{request.Content, request.Length};
    DerItem info, algorithm, bits;
    if (!parts.Next(info) || info.Tag != 0x30 || !parts.Next(algorithm) || !parts.Next(bits)) return false;
    DerReader fields{info.Content, info.Length};
    DerItem version, subject, spki;
    if (!fields.Next(version) || !fields.Next(subject) || !fields.Next(spki) || spki.Tag != 0x30) return false;
    CertBytes key, signature;
    if (!ReadSpki(spki, key) || !ReadSignature(bits, signature)) return false;
    if (!MatterCrypto::P256::Verify(key, CertBytes(info.Start, info.Start + info.Total), signature)) return false;
    publicKey = key;
    return true;
}

}  // namespace MatterCert
}  // namespace SmartHome
}  // namespace UltraCanvas
