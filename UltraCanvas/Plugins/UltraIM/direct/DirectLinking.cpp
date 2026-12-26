// Plugins/UltraIM/direct/DirectLinking.cpp
// ChatCube Direct - linking a device: the two sides of a pairing (DirectLinking.h)
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectLinking.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr auto kSha256 = UltraCryptHashAlgorithm::SHA256;
constexpr size_t kKeyBytes = 32;
constexpr size_t kNonceBytes = 32;
constexpr size_t kQrBytes = 16;
constexpr const char* kLinkAlphabet = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
constexpr size_t kLinkCodeLength = 8;
constexpr const char* kQrPrefix = "chatcube-link:1:";

std::vector<uint8_t> BytesOf(const std::string& text) {
    return std::vector<uint8_t>(text.begin(), text.end());
}

// `label`, then the parts one after the other. Every part has a fixed size
// where this is used, so no two lists read the same.
std::vector<uint8_t> Hashed(const std::string& label, const std::vector<const std::vector<uint8_t>*>& parts) {
    std::vector<uint8_t> all = BytesOf(label);
    for (const auto* part : parts) all.insert(all.end(), part->begin(), part->end());
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(kSha256, all.data(), all.size(), digest)) digest.clear();
    return digest;
}

std::vector<uint8_t> CommitmentOf(const std::vector<uint8_t>& exchangePublic, const std::vector<uint8_t>& nonce) {
    return Hashed("chatcube-link-commit-v1\n", {&exchangePublic, &nonce});
}

// Everything the two said before they had a key: what the key and the number
// are bound to.
std::vector<uint8_t> TranscriptOf(const std::vector<uint8_t>& commit, const std::vector<uint8_t>& mainPublic,
                                  const std::vector<uint8_t>& mainNonce, const std::vector<uint8_t>& newPublic,
                                  const std::vector<uint8_t>& newNonce) {
    return Hashed("chatcube-link-v1\n", {&commit, &mainPublic, &mainNonce, &newPublic, &newNonce});
}

// Six digits of the hash of everything said.
std::string NumberOf(const std::vector<uint8_t>& transcript) {
    const std::vector<uint8_t> digest = Hashed("chatcube-link-number-v1\n", {&transcript});
    if (digest.size() < 8) return std::string();
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value = (value << 8) | digest[static_cast<size_t>(i)];
    char text[8];
    std::snprintf(text, sizeof(text), "%06u", static_cast<unsigned>(value % 1000000u));
    return text;
}

// What the main device proves it read from the QR code: an HMAC, keyed with
// the code's secret, over the new device's commitment and its own key.
std::vector<uint8_t> QrProof(const std::vector<uint8_t>& secret, const std::vector<uint8_t>& commit,
                             const std::vector<uint8_t>& mainPublic, const std::vector<uint8_t>& mainNonce) {
    std::vector<uint8_t> said = BytesOf("chatcube-link-qr-v1\n");
    for (const auto* part : {&commit, &mainPublic, &mainNonce}) said.insert(said.end(), part->begin(), part->end());
    const UltraCryptSecureBuffer key(secret.data(), secret.size());
    std::vector<uint8_t> mac;
    if (!UltraCrypt_Hmac(kSha256, key, said.data(), said.size(), mac)) mac.clear();
    return mac;
}

// The two keys - one for what the new device says, one for the main device's -
// from what X25519 gave and everything said.
bool DeriveKeys(const UltraCryptSecureBuffer& mySecret, const std::vector<uint8_t>& theirPublic,
                const std::vector<uint8_t>& transcript, UltraCryptSecureBuffer& fromNew,
                UltraCryptSecureBuffer& fromMain) {
    UltraCryptSecureBuffer agreed, both;
    if (theirPublic.size() != kKeyBytes || transcript.size() != 32 ||
        !UltraCrypt_KeyExchange(mySecret, theirPublic, agreed) ||
        !UltraCrypt_DeriveKeyHkdf(kSha256, agreed, transcript, BytesOf("chatcube-link-key-v1"), 2 * kKeyBytes, both) ||
        both.GetSize() != 2 * kKeyBytes)
        return false;
    fromNew = UltraCryptSecureBuffer(both.Data(), kKeyBytes);
    fromMain = UltraCryptSecureBuffer(both.Data() + kKeyBytes, kKeyBytes);
    return true;
}

bool Equal(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    return a.size() == b.size() && UltraCrypt_ConstantTimeEquals(a.data(), a.size(), b.data(), b.size());
}

// A sealed frame: `said`, readable by the other side alone. `side` and
// `number` are what it is bound to - who says it, and which of theirs it is -
// so a frame cannot be sent back to its writer, nor twice, nor out of turn.
std::string SealFrame(const UltraCryptSecureBuffer& key, char side, uint64_t number, const JSONValue& said) {
    const std::string body = UltraCanvas::JSON::Serialize(said);
    const std::string bound = std::string("chatcube-link-frame-v1\n") + side + "\n" + std::to_string(number);
    UltraCryptAeadParams params;
    params.algorithm = UltraCryptAeadAlgorithm::XChaCha20Poly1305;
    params.associatedData.assign(bound.begin(), bound.end());
    std::vector<uint8_t> ciphertext;
    if (!UltraCrypt_AeadSeal(key, params, body.data(), body.size(), ciphertext)) return std::string();
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("sealed"));
    frame.Set("n", JSONValue(Base64(params.nonce)));
    frame.Set("c", JSONValue(Base64(ciphertext)));
    return UltraCanvas::JSON::Serialize(frame);
}

bool OpenFrame(const UltraCryptSecureBuffer& key, char side, uint64_t number, const JSONValue& frame,
               JSONValue& said) {
    const std::string bound = std::string("chatcube-link-frame-v1\n") + side + "\n" + std::to_string(number);
    UltraCryptAeadParams params;
    params.algorithm = UltraCryptAeadAlgorithm::XChaCha20Poly1305;
    params.nonce = FromBase64(frame["n"].GetString());
    params.associatedData.assign(bound.begin(), bound.end());
    const std::vector<uint8_t> ciphertext = FromBase64(frame["c"].GetString());
    UltraCryptSecureBuffer plain;
    if (key.GetSize() != kKeyBytes || ciphertext.empty() ||
        !UltraCrypt_AeadOpen(key, params, ciphertext.data(), ciphertext.size(), plain))
        return false;
    UltraCanvas::JSONParseResult parsed;
    said = UltraCanvas::JSON::Parse(std::string(reinterpret_cast<const char*>(plain.Data()), plain.GetSize()),
                                    &parsed);
    return parsed.success && said.IsObject();
}

bool ParseFrame(const std::string& text, JSONValue& frame) {
    UltraCanvas::JSONParseResult parsed;
    frame = UltraCanvas::JSON::Parse(text, &parsed);
    return parsed.success && frame.IsObject();
}

// What a new device signs to prove it holds the key it asks to have linked:
// that key, in this pairing and no other.
std::string DeviceProofMessage(const std::vector<uint8_t>& transcript, const std::string& keyBase64) {
    return "chatcube-link-device-v1\n" + UltraCrypt_ToHex(transcript) + "\n" + keyBase64;
}

} // namespace

// ============================================================================
// THE CODE AND THE QR CODE
// ============================================================================

std::string LinkCodeTyped(const std::string& typed) {
    std::string code;
    for (const char c : typed) {
        const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (std::string(kLinkAlphabet).find(upper) != std::string::npos) code += upper;
    }
    return code.size() == kLinkCodeLength ? code : std::string();
}

std::string LinkCodeShown(const std::string& code) {
    const std::string plain = LinkCodeTyped(code);
    return plain.empty() ? code : plain.substr(0, 4) + "-" + plain.substr(4);
}

std::string LinkQr::ToText() const {
    return std::string(kQrPrefix) + linkId + ":" + secret + ":" + commit + ":" + relay;
}

bool LinkQr::FromText(const std::string& text, LinkQr& out) {
    const std::string prefix = kQrPrefix;
    if (text.rfind(prefix, 0) != 0) return false;
    // Three fields without a colon, then the relay's address - which has some.
    std::string fields[3];
    size_t at = prefix.size();
    for (std::string& field : fields) {
        const size_t colon = text.find(':', at);
        if (colon == std::string::npos) return false;
        field = text.substr(at, colon - at);
        at = colon + 1;
    }
    LinkQr qr;
    qr.linkId = fields[0];
    qr.secret = fields[1];
    qr.commit = fields[2];
    qr.relay = text.substr(at);
    if (qr.linkId.empty() || FromBase64(qr.secret).size() != kQrBytes || FromBase64(qr.commit).size() != kQrBytes)
        return false;
    out = std::move(qr);
    return true;
}

JSONValue LinkGrant::ToJson() const {
    JSONValue list = JSONValue::MakeArray();
    for (const DeviceEntry& entry : entries) list.Append(entry.ToJson());
    JSONValue json = JSONValue::MakeObject();
    json.Set("t", JSONValue("grant"));
    json.Set("user", JSONValue(userId));
    json.Set("key", JSONValue(Base64(idKey)));
    json.Set("name", JSONValue(displayName));
    json.Set("relay", JSONValue(relay));
    json.Set("entries", list);
    return json;
}

LinkGrant LinkGrant::FromJson(const JSONValue& json) {
    LinkGrant grant;
    grant.userId = json["user"].GetString();
    grant.idKey = FromBase64(json["key"].GetString());
    grant.displayName = json["name"].GetString();
    grant.relay = json["relay"].GetString();
    for (const auto& entry : json["entries"].GetElements()) grant.entries.push_back(DeviceEntry::FromJson(entry));
    return grant;
}

// ============================================================================
// THE NEW DEVICE
// ============================================================================

bool NewDeviceLink::Fail(const std::string& why, std::string& error) {
    step_ = LinkStep::Failed;
    error = why;
    return false;
}

bool NewDeviceLink::Begin(const Identity& device, const std::string& name, std::string& error) {
    *this = NewDeviceLink();
    if (!device.IsValid()) return Fail("This device has no key of its own yet", error);
    if (!UltraCrypt_GenerateKeyExchangeKeyPair(exchangePublic_, exchangeSecret_) ||
        !UltraCrypt_RandomBytes(nonce_, kNonceBytes) || !UltraCrypt_RandomBytes(secret_, kQrBytes))
        return Fail("No key for the pairing could be made", error);
    commit_ = CommitmentOf(exchangePublic_, nonce_);
    if (commit_.size() != 32) return Fail("No key for the pairing could be made", error);
    device_ = &device;
    name_ = name;
    step_ = LinkStep::Waiting;
    return true;
}

std::string NewDeviceLink::Hello() const {
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("hello"));
    frame.Set("c", JSONValue(Base64(commit_)));
    return UltraCanvas::JSON::Serialize(frame);
}

LinkQr NewDeviceLink::Qr(const std::string& relay, const std::string& linkId) const {
    LinkQr qr;
    qr.relay = relay;
    qr.linkId = linkId;
    qr.secret = Base64(secret_);
    qr.commit = Base64(std::vector<uint8_t>(commit_.begin(), commit_.begin() + static_cast<std::ptrdiff_t>(
                                                                std::min(commit_.size(), kQrBytes))));
    return qr;
}

bool NewDeviceLink::Take(const std::string& text, std::vector<std::string>& out, std::string& error) {
    if (step_ == LinkStep::Failed || step_ == LinkStep::Done) return Fail("This pairing has ended", error);
    JSONValue frame;
    if (!ParseFrame(text, frame)) return Fail("The other device said something that is no pairing", error);
    const std::string type = frame["t"].GetString();

    if (type == "key") {
        // Its key, before ours is shown: it could not choose it to suit ours.
        if (sendKey_.GetSize() != 0) return Fail("The other device sent its key twice", error);
        const std::vector<uint8_t> mainPublic = FromBase64(frame["e"].GetString());
        const std::vector<uint8_t> mainNonce = FromBase64(frame["n"].GetString());
        if (mainPublic.size() != kKeyBytes || mainNonce.size() != kNonceBytes)
            return Fail("The other device's key is no key", error);
        const std::string proof = frame["m"].GetString();
        if (!proof.empty()) {
            // It says it read our QR code: then it knows the code's secret.
            if (!Equal(FromBase64(proof), QrProof(secret_, commit_, mainPublic, mainNonce)))
                return Fail("The other device did not read this device's QR code", error);
            provenByQr_ = true;
        }
        const std::vector<uint8_t> transcript = TranscriptOf(commit_, mainPublic, mainNonce, exchangePublic_, nonce_);
        if (!DeriveKeys(exchangeSecret_, mainPublic, transcript, sendKey_, receiveKey_))
            return Fail("No key could be agreed with the other device", error);
        number_ = NumberOf(transcript);

        JSONValue reveal = JSONValue::MakeObject();
        reveal.Set("t", JSONValue("reveal"));
        reveal.Set("e", JSONValue(Base64(exchangePublic_)));
        reveal.Set("n", JSONValue(Base64(nonce_)));
        out.push_back(UltraCanvas::JSON::Serialize(reveal));

        // Who this device is: its key, and that it holds it.
        const std::string key = Base64(device_->signPublic);
        JSONValue said = JSONValue::MakeObject();
        said.Set("t", JSONValue("device"));
        said.Set("key", JSONValue(key));
        said.Set("name", JSONValue(name_));
        said.Set("proof", JSONValue(Sign(*device_, DeviceProofMessage(transcript, key))));
        const std::string sealed = SealFrame(sendKey_, 'n', 1, said);
        if (sealed.empty()) return Fail("Nothing could be sealed for the other device", error);
        out.push_back(sealed);
        step_ = provenByQr_ ? LinkStep::Agreed : LinkStep::Compare;
        return true;
    }

    if (type == "sealed") {
        if (receiveKey_.GetSize() == 0) return Fail("The other device sealed something before it had a key", error);
        JSONValue said;
        if (!OpenFrame(receiveKey_, 'm', received_ + 1, frame, said))
            return Fail("What the other device sealed does not open", error);
        ++received_;
        if (said["t"].GetString() != "grant") return Fail("The other device said something unexpected", error);
        return TakeGrant(said, error);
    }
    return Fail("The other device said something unexpected", error);
}

bool NewDeviceLink::TakeGrant(const JSONValue& said, std::string& error) {
    if (granted_) return Fail("The other device linked this one twice", error);
    LinkGrant grant = LinkGrant::FromJson(said);
    // Whose device this is now: the list must be that ID's own - every entry
    // signed with its key, from the first - and name this device, with its key.
    DeviceListState list;
    std::string why;
    const std::string own = DeviceIdFor(device_->signPublic);
    if (grant.idKey.size() != 32 || grant.userId != UserIdFor(grant.idKey) ||
        FollowDeviceList(grant.userId, grant.idKey, grant.entries, list, why) != DeviceListStep::Followed ||
        list.seq != static_cast<int64_t>(grant.entries.size()) || !Equal(list.KeyOf(own), device_->signPublic) ||
        list.mainDevice == own)
        return Fail("The other device did not link this one: what it sent is no ChatCube ID's device list "
                    "with this device on it", error);
    grant_ = std::move(grant);
    granted_ = true;
    if (provenByQr_ || confirmed_) step_ = LinkStep::Done;
    return true;
}

void NewDeviceLink::Confirm() {
    if (step_ != LinkStep::Compare) return;
    confirmed_ = true;
    step_ = granted_ ? LinkStep::Done : LinkStep::Agreed;
}

// ============================================================================
// THE MAIN DEVICE
// ============================================================================

bool MainDeviceLink::Fail(const std::string& why, std::string& error) {
    step_ = LinkStep::Failed;
    error = why;
    return false;
}

bool MainDeviceLink::Begin(const LinkQr* qr, std::string& error) {
    *this = MainDeviceLink();
    if (qr) {
        fromQr_ = true;
        qrSecret_ = FromBase64(qr->secret);
        qrCommit_ = FromBase64(qr->commit);
        if (qrSecret_.size() != kQrBytes || qrCommit_.size() != kQrBytes)
            return Fail("That is no ChatCube pairing code", error);
    }
    if (!UltraCrypt_GenerateKeyExchangeKeyPair(exchangePublic_, exchangeSecret_) ||
        !UltraCrypt_RandomBytes(nonce_, kNonceBytes))
        return Fail("No key for the pairing could be made", error);
    step_ = LinkStep::Waiting;
    return true;
}

bool MainDeviceLink::Take(const std::string& text, std::vector<std::string>& out, std::string& error) {
    if (step_ == LinkStep::Failed || step_ == LinkStep::Done) return Fail("This pairing has ended", error);
    JSONValue frame;
    if (!ParseFrame(text, frame)) return Fail("The new device said something that is no pairing", error);
    const std::string type = frame["t"].GetString();

    if (type == "hello") {
        if (keySent_) return Fail("The new device began twice", error);
        commit_ = FromBase64(frame["c"].GetString());
        if (commit_.size() != 32) return Fail("The new device's first word is no commitment", error);
        // Read from its screen: then this is the device whose code that was.
        if (fromQr_ && !Equal(std::vector<uint8_t>(commit_.begin(), commit_.begin() + kQrBytes), qrCommit_))
            return Fail("This is not the device whose QR code was read", error);
        JSONValue key = JSONValue::MakeObject();
        key.Set("t", JSONValue("key"));
        key.Set("e", JSONValue(Base64(exchangePublic_)));
        key.Set("n", JSONValue(Base64(nonce_)));
        if (fromQr_) key.Set("m", JSONValue(Base64(QrProof(qrSecret_, commit_, exchangePublic_, nonce_))));
        out.push_back(UltraCanvas::JSON::Serialize(key));
        keySent_ = true;
        return true;
    }

    if (type == "reveal") {
        if (!keySent_ || sendKey_.GetSize() != 0) return Fail("The new device showed its key out of turn", error);
        const std::vector<uint8_t> newPublic = FromBase64(frame["e"].GetString());
        const std::vector<uint8_t> newNonce = FromBase64(frame["n"].GetString());
        // The key it committed to before it saw ours - and no other.
        if (newPublic.size() != kKeyBytes || newNonce.size() != kNonceBytes ||
            !Equal(CommitmentOf(newPublic, newNonce), commit_))
            return Fail("The new device's key is not the one it began with", error);
        transcript_ = TranscriptOf(commit_, exchangePublic_, nonce_, newPublic, newNonce);
        if (!DeriveKeys(exchangeSecret_, newPublic, transcript_, receiveKey_, sendKey_))
            return Fail("No key could be agreed with the new device", error);
        number_ = NumberOf(transcript_);
        step_ = fromQr_ ? LinkStep::Agreed : LinkStep::Compare;
        return true;
    }

    if (type == "sealed") {
        if (receiveKey_.GetSize() == 0) return Fail("The new device sealed something before it had a key", error);
        JSONValue said;
        if (!OpenFrame(receiveKey_, 'n', received_ + 1, frame, said))
            return Fail("What the new device sealed does not open", error);
        ++received_;
        if (said["t"].GetString() != "device" || HasDevice())
            return Fail("The new device said something unexpected", error);
        LinkedDevice device;
        const std::string key = said["key"].GetString();
        device.key = FromBase64(key);
        device.name = said["name"].GetString();
        // A key it holds: nobody is linked with somebody else's.
        if (device.key.size() != 32 || Base64(device.key) != key ||
            !Verify(device.key, DeviceProofMessage(transcript_, key), said["proof"].GetString()))
            return Fail("The new device did not prove the key it wants linked", error);
        device_ = std::move(device);
        return true;
    }
    return Fail("The new device said something unexpected", error);
}

void MainDeviceLink::Confirm() {
    if (step_ == LinkStep::Compare) {
        confirmed_ = true;
        step_ = LinkStep::Agreed;
    }
}

bool MainDeviceLink::Seal(const LinkGrant& grant, std::string& frame, std::string& error) {
    if (step_ != LinkStep::Agreed || (!fromQr_ && !confirmed_)) {
        error = "The new device is not confirmed yet";
        return false;
    }
    if (!HasDevice()) {
        error = "The new device has not said its key yet";
        return false;
    }
    frame = SealFrame(sendKey_, 'm', 1, grant.ToJson());
    if (frame.empty()) return Fail("Nothing could be sealed for the new device", error);
    step_ = LinkStep::Done;
    return true;
}

} // namespace UltraIMDirect
