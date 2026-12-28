// MatterAttestation.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterAttestation.h"

#include "MatterCrypto.h"
#include "MatterTlv.h"

#include <algorithm>

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;

// ===== TRUST STORE =====

bool MatterTrustStore::Anchor(const CertBytes& der, bool production, MatterTrustAnchor& out) {
    MatterX509Info info;
    if (!MatterCert::ParseX509Info(der, info) || info.PublicKey.empty()) return false;
    out = MatterTrustAnchor();
    out.KeyId = info.SubjectKeyId.empty() ? MatterCert::KeyId(info.PublicKey) : info.SubjectKeyId;
    out.PublicKey = info.PublicKey;
    out.Subject = info.Subject;
    out.Name = !info.CommonName.empty() ? info.CommonName : info.Organization;
    out.VendorId = info.VendorId;
    out.NotBefore = info.NotBefore;
    out.NotAfter = info.NotAfter;
    out.Production = production;
    return true;
}

bool MatterTrustStore::AddPaa(const CertBytes& der, bool production) {
    MatterTrustAnchor anchor;
    if (!Anchor(der, production, anchor)) return false;
    paas.push_back(std::move(anchor));
    return true;
}

bool MatterTrustStore::AddCdSigner(const CertBytes& der, bool production) {
    MatterTrustAnchor anchor;
    if (!Anchor(der, production, anchor)) return false;
    cdSigners.push_back(std::move(anchor));
    return true;
}

const MatterTrustAnchor* MatterTrustStore::FindPaa(const CertBytes& keyId, const CertBytes& subject) const {
    if (!keyId.empty()) {
        for (const auto& a : paas) if (a.KeyId == keyId) return &a;
        return nullptr;
    }
    for (const auto& a : paas) if (a.Subject == subject) return &a;
    return nullptr;
}

const MatterTrustAnchor* MatterTrustStore::FindCdSigner(const CertBytes& keyId) const {
    for (const auto& a : cdSigners) if (a.KeyId == keyId) return &a;
    return nullptr;
}

size_t MatterTrustStore::PaaCount(bool production) const {
    return static_cast<size_t>(std::count_if(paas.begin(), paas.end(),
                                             [&](const MatterTrustAnchor& a) { return a.Production == production; }));
}

size_t MatterTrustStore::CdSignerCount(bool production) const {
    return static_cast<size_t>(std::count_if(cdSigners.begin(), cdSigners.end(),
                                             [&](const MatterTrustAnchor& a) { return a.Production == production; }));
}

const MatterTrustStore& MatterTrustStore::Official() {
    static const MatterTrustStore store = [] {
        MatterTrustStore s;
        auto add = [](const MatterTrustStoreEntry* entries, size_t count, auto&& into) {
            for (size_t i = 0; i < count; ++i)
                for (const auto& der : MatterCert::FromPem(entries[i].Pem)) into(der);
        };
        using namespace MatterTrustStoreData;
        add(ProductionPaa, ProductionPaaCount, [&](const CertBytes& d) { s.AddPaa(d, true); });
        add(DevelopmentPaa, DevelopmentPaaCount, [&](const CertBytes& d) { s.AddPaa(d, false); });
        add(ProductionCdSigners, ProductionCdSignersCount, [&](const CertBytes& d) { s.AddCdSigner(d, true); });
        add(DevelopmentCdSigners, DevelopmentCdSignersCount, [&](const CertBytes& d) { s.AddCdSigner(d, false); });
        return s;
    }();
    return store;
}

// ===== VERIFICATION =====

namespace MatterAttestation {

const char* LevelName(MatterAttestationLevel level) {
    switch (level) {
        case MatterAttestationLevel::Certified: return "certified";
        case MatterAttestationLevel::Development: return "test device";
        case MatterAttestationLevel::UnknownMaker: return "maker not confirmed";
        default: return "not checked";
    }
}

namespace {

bool ValidAt(int64_t notBefore, int64_t notAfter, int64_t when) { return notBefore <= when && when <= notAfter; }

std::string Hex4(int value) {
    static const char* digits = "0123456789ABCDEF";
    std::string out(4, '0');
    for (int i = 3; i >= 0; --i, value >>= 4) out[static_cast<size_t>(i)] = digits[value & 0xF];
    return out;
}

}  // namespace

bool Verify(const MatterAttestationInput& in, const MatterTrustStore& store, MatterAttestationResult& out,
            std::string& error) {
    out = MatterAttestationResult();
    MatterX509Info dac, pai;
    if (!MatterCert::ParseX509Info(in.Dac, dac) || dac.PublicKey.empty() || !MatterCert::ParseX509Info(in.Pai, pai) ||
        pai.PublicKey.empty()) {
        error = "the device's attestation certificates cannot be read";
        return false;
    }

    // 1. The device's certificate and its product authority's.
    if (dac.IsCa || !pai.IsCa) {
        error = "the device's attestation certificates are not a device and an authority";
        return false;
    }
    if (!MatterCrypto::P256::Verify(pai.PublicKey, dac.Tbs, dac.Signature) ||
        (!dac.AuthorityKeyId.empty() && !pai.SubjectKeyId.empty() && dac.AuthorityKeyId != pai.SubjectKeyId)) {
        error = "the device's attestation certificate is not signed by its product authority";
        return false;
    }
    if (dac.VendorId < 0 || dac.ProductId < 0) {
        error = "the device's attestation certificate does not name its vendor and product";
        return false;
    }
    if ((pai.VendorId >= 0 && pai.VendorId != dac.VendorId) || (pai.ProductId >= 0 && pai.ProductId != dac.ProductId)) {
        error = "the device's attestation certificate names another vendor or product than its authority";
        return false;
    }
    // Validity, at the time the device's certificate was made (the device
    // may not know today's date, and its certificate outlives the check).
    const int64_t madeAt = dac.NotBefore;
    if (!ValidAt(pai.NotBefore, pai.NotAfter, madeAt)) {
        error = "the device's attestation certificate was made outside its authority's validity";
        return false;
    }
    out.VendorId = static_cast<uint16_t>(dac.VendorId);
    out.ProductId = static_cast<uint16_t>(dac.ProductId);
    out.DacPublicKey = dac.PublicKey;

    // 2. The device holds the certificate's key: it signed the elements
    // together with this session's challenge.
    T::Element elements;
    CertBytes cd, echoedNonce;
    {
        CertBytes signedData = in.Elements;
        signedData.insert(signedData.end(), in.Challenge.begin(), in.Challenge.end());
        if (!T::Decode(in.Elements, elements) || !elements.GetOctets(2, echoedNonce) || echoedNonce != in.Nonce ||
            !MatterCrypto::P256::Verify(dac.PublicKey, signedData, in.Signature)) {
            error = "the device could not prove it is genuine";
            return false;
        }
        elements.GetOctets(1, cd);
    }

    // 3. The root: one the CSA lists, or a test root.
    std::vector<std::string> notes;
    const MatterTrustAnchor* paa = store.FindPaa(pai.AuthorityKeyId, pai.Issuer);
    if (paa) {
        if (!MatterCrypto::P256::Verify(paa->PublicKey, pai.Tbs, pai.Signature)) {
            error = "the device's product authority is not signed by the root it names (" + paa->Name + ")";
            return false;
        }
        if (paa->VendorId >= 0 && paa->VendorId != dac.VendorId) {
            error = "the device's root (" + paa->Name + ") belongs to another vendor";
            return false;
        }
        if (!ValidAt(paa->NotBefore, paa->NotAfter, madeAt)) {
            error = "the device's attestation certificate was made outside its root's validity";
            return false;
        }
        out.Authority = paa->Name;
        if (!paa->Production) notes.push_back("its root is a Matter test root");
    } else {
        notes.push_back("its maker's root certificate is not on the CSA's list");
    }

    // 4. The Certification Declaration: signed by the CSA, for this product.
    bool cdKnown = false, cdProduction = false;
    CertBytes cdContent, signerKeyId, cdSignature;
    if (cd.empty() || !MatterCert::ParseCmsSignedData(cd, cdContent, signerKeyId, cdSignature)) {
        notes.push_back("it has no readable certification declaration");
    } else if (const MatterTrustAnchor* signer = store.FindCdSigner(signerKeyId)) {
        if (!MatterCrypto::P256::Verify(signer->PublicKey, cdContent, cdSignature)) {
            error = "the device's certification declaration is not signed by the key it names";
            return false;
        }
        T::Element declaration;
        uint64_t cdVendor = 0, certificationType = 0;
        if (!T::Decode(cdContent, declaration) || !declaration.GetUInt(1, cdVendor)) {
            error = "the device's certification declaration cannot be read";
            return false;
        }
        std::vector<uint64_t> products;
        if (const T::Element* list = declaration.Find(2))
            for (const auto& p : list->Items) products.push_back(p.UInt);
        auto lists = [&](uint64_t product) { return std::find(products.begin(), products.end(), product) != products.end(); };
        declaration.GetUInt(8, certificationType);
        if (cdVendor != in.VendorId || !lists(in.ProductId)) {
            error = "the device's certification declaration is for another product (vendor " +
                    Hex4(static_cast<int>(cdVendor)) + ")";
            return false;
        }
        uint64_t originVendor = 0, originProduct = 0;
        const bool hasOrigin = declaration.GetUInt(9, originVendor) && declaration.GetUInt(10, originProduct);
        if (hasOrigin) {
            if (originVendor != static_cast<uint64_t>(dac.VendorId) ||
                originProduct != static_cast<uint64_t>(dac.ProductId) ||
                (pai.VendorId >= 0 && originVendor != static_cast<uint64_t>(pai.VendorId))) {
                error = "the device's certificates are not the ones its certification declaration names";
                return false;
            }
        } else if (cdVendor != static_cast<uint64_t>(dac.VendorId) || !lists(static_cast<uint64_t>(dac.ProductId))) {
            error = "the device's attestation certificate is for another product than its certification declaration";
            return false;
        }
        if (const T::Element* authorized = declaration.Find(11)) {
            bool listed = false;
            for (const auto& keyId : authorized->Items) listed = listed || (paa && keyId.Data == paa->KeyId);
            if (!listed) {
                error = "the device's root is not one its certification declaration allows";
                return false;
            }
        }
        cdKnown = true;
        cdProduction = signer->Production && certificationType != 0;
        if (!signer->Production) notes.push_back("its certification declaration is signed with the Matter test key");
        else if (certificationType == 0) notes.push_back("its certification declaration is for development and test");
    } else {
        notes.push_back("its certification declaration is not signed by the CSA");
    }

    if (paa && cdKnown) {
        out.Level = paa->Production && cdProduction ? MatterAttestationLevel::Certified
                                                    : MatterAttestationLevel::Development;
    } else {
        out.Level = MatterAttestationLevel::UnknownMaker;
    }
    for (size_t i = 0; i < notes.size(); ++i) out.Note += (i ? "; " : "") + notes[i];
    return true;
}

CertBytes EncodeCertificationDeclaration(uint16_t vendorId, const std::vector<uint16_t>& productIds,
                                         uint32_t deviceType, const std::string& certificateId,
                                         uint8_t certificationType) {
    T::Element products = T::Array(2);
    for (uint16_t p : productIds) products.Add(T::UInt(T::Anonymous, p));
    return T::Encode(T::Struct(T::Anonymous, {T::UInt(0, 1), T::UInt(1, vendorId), products, T::UInt(3, deviceType),
                                              T::Str(4, certificateId), T::UInt(5, 0), T::UInt(6, 0), T::UInt(7, 1),
                                              T::UInt(8, certificationType)}));
}

}  // namespace MatterAttestation
}  // namespace SmartHome
}  // namespace UltraCanvas
