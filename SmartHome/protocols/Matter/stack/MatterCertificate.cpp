// MatterCertificate.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterCertificate.h"

#include "MatterCrypto.h"
#include "MatterTlv.h"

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
                T::Element bc = T::Struct(1, {T::Bool(1, c.IsCa)});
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

bool ParseX509(const CertBytes& der, CertBytes& tbs, CertBytes& publicKey, CertBytes& signature) {
    DerReader outer{der.data(), der.size()};
    DerItem certificate;
    if (!outer.Next(certificate) || certificate.Tag != 0x30) return false;
    DerReader parts{certificate.Content, certificate.Length};
    DerItem tbsItem, algorithm, bits;
    if (!parts.Next(tbsItem) || tbsItem.Tag != 0x30 || !parts.Next(algorithm) || !parts.Next(bits)) return false;
    tbs.assign(tbsItem.Start, tbsItem.Start + tbsItem.Total);
    if (!ReadSignature(bits, signature)) return false;
    DerReader fields{tbsItem.Content, tbsItem.Length};
    DerItem item;
    if (!fields.Next(item)) return false;
    if (item.Tag == 0xA0 && !fields.Next(item)) return false;   // version
    // serial (in item), then algorithm, issuer, validity, subject, key
    for (int i = 0; i < 5; ++i) {
        if (!fields.Next(item)) return false;
    }
    return item.Tag == 0x30 && ReadSpki(item, publicKey);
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
