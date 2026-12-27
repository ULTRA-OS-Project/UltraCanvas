// ZWaveProtocolSecurity.cpp
// The Z-Wave backend's S0 and S2 security: handing a node its keys as it
// joins, sending its secure command classes encrypted, taking its encrypted
// frames apart, and keeping the network keys.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
//
// Threads. Frames arrive on the controller's receive thread, which decrypts
// them and never sends; a node asking for a nonce is answered on the
// responder thread, which does nothing else, so an answer is never stuck
// behind the worker (which may be waiting for that very node). Encrypted
// sends - from the home's command thread, the worker or the bootstrap - take
// secureSendMutex for the whole exchange (nonce, frame), so the S2 nonce
// generators of both ends stay in step. The bootstrap of a node that just
// joined runs on a thread of its own: it can wait minutes for a PIN.
//
// The order is SDS13783's (S2) and SDS10865's (S0), as zwave-js runs it; the
// timers are the specification's (TA1-TA5 ten seconds, TAI2 four minutes).

#include "ZWaveProtocol.h"
#include "security/ZWaveSecurity.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8 / GetEnvUtf8

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

namespace UltraCanvas {
namespace SmartHome {

namespace {

using Bytes = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;
using ZWaveSecurity::SecurityClass;
using ZWaveSecurity::KeyBit;
using ZWaveSecurity::kClassOrder;
namespace S0 = ZWaveSecurity::S0;
namespace S2 = ZWaveSecurity::S2;
using CC = ZWaveCommandClass;

constexpr int kNonceTimeoutMs = 6000;
constexpr int kStepTimeoutMs = 10000;       // TA1 - TA5, and S0's own
constexpr int kPinSeconds = 240;            // TAI2
constexpr auto kRetryWindow = std::chrono::seconds(3);
constexpr size_t kInboxLimit = 32;
constexpr size_t kMaxFrame = 46;            // what SEND_DATA carries
constexpr size_t kS2Overhead = 12;          // 9F 03, sequence, flags, tag
constexpr size_t kSpanExtensionBytes = 18;
constexpr uint8_t kKeysThisEndGrants = 0x87;   // S2 Unauthenticated, Authenticated, Access Control; S0
constexpr int kErrorSecurity = -41;
constexpr int kWrongPinFailures = 2;          // frames that do not authenticate under the temporary key

std::string Hex(const Bytes& bytes) {
    std::string out;
    char b[3];
    for (uint8_t v : bytes) {
        std::snprintf(b, sizeof b, "%02x", v);
        out += b;
    }
    return out;
}

bool FromHex(const std::string& text, Bytes& out) {
    out.clear();
    if (text.size() % 2) return false;
    for (size_t i = 0; i < text.size(); i += 2) {
        unsigned v = 0;
        if (std::sscanf(text.c_str() + i, "%2x", &v) != 1) return false;
        out.push_back(static_cast<uint8_t>(v));
    }
    return true;
}

// A command class list as a Commands Supported Report carries it: the classes
// the node supports, then 0xEF and those it only controls. Two-byte
// (extended) classes are skipped: nothing here uses one.
std::vector<uint8_t> ParseClassList(const Bytes& data, size_t from) {
    std::vector<uint8_t> out;
    for (size_t i = from; i < data.size(); ++i) {
        const uint8_t cc = data[i];
        if (cc == 0xEF) break;
        if (cc >= 0xF1) { ++i; continue; }
        out.push_back(cc);
    }
    return out;
}

SecurityClass ClassOfBit(uint8_t bit) {
    for (SecurityClass c : kClassOrder) {
        if (KeyBit(c) == bit) return c;
    }
    return SecurityClass::NoClass;
}

int CountBits(uint8_t v) {
    int n = 0;
    for (; v; v &= static_cast<uint8_t>(v - 1)) ++n;
    return n;
}

bool IsKexFail(const Bytes& c) { return c.size() >= 3 && c[0] == S2::CommandClass && c[1] == S2::KexFail; }

std::string DefaultDataDirectory() {
    namespace fs = std::filesystem;
    fs::path root;
    const std::string home = GetEnvUtf8("HOME");
#if defined(_WIN32)
    if (const std::string local = GetEnvUtf8("LOCALAPPDATA"); !local.empty()) root = PathFromUtf8(local);
#elif defined(__APPLE__)
    if (!home.empty()) root = PathFromUtf8(home) / "Library" / "Application Support";
#else
    if (const std::string xdg = GetEnvUtf8("XDG_DATA_HOME"); !xdg.empty()) root = PathFromUtf8(xdg);
    else if (!home.empty()) root = PathFromUtf8(home) / ".local" / "share";
#endif
    if (root.empty()) return std::string();
    return PathToUtf8(root / "ULTRA" / "SmartHome");
}

}  // namespace

// ============================================================================
// SENDING
// ============================================================================

ZWaveProtocol::SecClass ZWaveProtocol::SendClassFor(uint8_t nodeId, const Bytes& command) const {
    if (command.empty()) return SecurityClass::NoClass;
    const uint8_t cc = command[0];
    // The security classes carry themselves; No Operation is a ping.
    if (cc == S0::CommandClass || cc == S2::CommandClass || cc == 0x00) return SecurityClass::NoClass;
    uint8_t granted = 0;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end() || it->second.GrantedKeys == 0) return SecurityClass::NoClass;
        const ZWaveNode& node = it->second;
        // A class the node also takes in the clear (in its node information
        // and not in its secure list) goes as it is.
        if (!node.SecureCommandClasses.empty() && node.SecureCommandClasses.count(static_cast<CC>(cc)) == 0)
            return SecurityClass::NoClass;
        granted = node.GrantedKeys;
    }
    for (SecurityClass c : kClassOrder) {
        if ((granted & KeyBit(c)) && security->HasNetworkKey(c)) return c;
    }
    return SecurityClass::NoClass;
}

bool ZWaveProtocol::Transmit(uint8_t nodeId, const Bytes& command) {
    const SecurityClass c = SendClassFor(nodeId, command);
    if (c == SecurityClass::NoClass) return Deliver(nodeId, command);
    if (c == SecurityClass::S0Legacy) return SendS0(nodeId, command);
    return SendS2(nodeId, command, c);
}

bool ZWaveProtocol::RequestS0Nonce(uint8_t nodeId, Bytes& nonce) {
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        s0PeerNonces.erase(nodeId);
        s0NonceWaiting.insert(nodeId);
    }
    const bool asked = Deliver(nodeId, {S0::CommandClass, S0::NonceGet});
    std::unique_lock<std::mutex> lock(securityMutex);
    if (asked) {
        securityEvent.wait_for(lock, std::chrono::milliseconds(kNonceTimeoutMs),
                               [&] { return s0PeerNonces.count(nodeId) > 0 || stopWorker.load(); });
    }
    s0NonceWaiting.erase(nodeId);
    auto it = s0PeerNonces.find(nodeId);
    if (it == s0PeerNonces.end()) return false;
    nonce = it->second;
    s0PeerNonces.erase(it);
    return true;
}

bool ZWaveProtocol::RequestS2Nonce(uint8_t nodeId) {
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        s2NonceArrived.erase(nodeId);
        s2NonceWaiting.insert(nodeId);
    }
    const bool asked = Deliver(nodeId, security->S2NonceGet(nodeId));
    std::unique_lock<std::mutex> lock(securityMutex);
    if (asked) {
        securityEvent.wait_for(lock, std::chrono::milliseconds(kNonceTimeoutMs),
                               [&] { return s2NonceArrived.count(nodeId) > 0 || stopWorker.load(); });
    }
    s2NonceWaiting.erase(nodeId);
    return s2NonceArrived.erase(nodeId) > 0;
}

bool ZWaveProtocol::SendS0(uint8_t nodeId, const Bytes& command, const Bytes* key) {
    if (command.size() > S0::MaxPayload) return false;
    std::lock_guard<std::mutex> one(secureSendMutex);
    Bytes nonce;
    if (!RequestS0Nonce(nodeId, nonce)) return false;
    const Bytes frame = security->S0Encapsulate(nodeId, nonce, command, key);
    return !frame.empty() && Deliver(nodeId, frame);
}

bool ZWaveProtocol::SendS2(uint8_t nodeId, const Bytes& command, SecClass securityClass) {
    if (command.empty() || command.size() + kS2Overhead > kMaxFrame) return false;
    std::lock_guard<std::mutex> one(secureSendMutex);
    // Twice: the node may ask us for a nonce just as we ask it for one, and
    // answering it spends the one it sent.
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (!security->S2CanEncrypt(nodeId, securityClass) && !RequestS2Nonce(nodeId)) return false;
        // A frame that starts a SPAN carries the 18-byte extension too; a
        // longer command goes in the frame after one that carries only that.
        if (security->S2SpanClass(nodeId) != securityClass &&
            command.size() + kS2Overhead + kSpanExtensionBytes > kMaxFrame) {
            const Bytes opener = security->S2Encapsulate(nodeId, {}, securityClass);
            if (opener.empty()) continue;
            if (!Deliver(nodeId, opener)) return false;
        }
        const Bytes frame = security->S2Encapsulate(nodeId, command, securityClass);
        if (frame.empty()) continue;
        {
            std::lock_guard<std::mutex> lock(securityMutex);
            lastSecureSend[nodeId] = LastSecure{command, securityClass, Clock::now(), false};
        }
        return Deliver(nodeId, frame);
    }
    return false;
}

// ============================================================================
// RECEIVING (the controller's receive thread)
// ============================================================================

void ZWaveProtocol::Respond(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(responderMutex);
        if (responderWork.size() >= 64) responderWork.pop_front();
        responderWork.push_back(std::move(task));
    }
    responderReady.notify_all();
}

void ZWaveProtocol::ResponderLoop() {
    while (!stopWorker) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(responderMutex);
            responderReady.wait(lock, [&] { return stopWorker.load() || !responderWork.empty(); });
            if (stopWorker) break;
            task = std::move(responderWork.front());
            responderWork.pop_front();
        }
        if (task) task();
    }
}

void ZWaveProtocol::ToSecurityInbox(uint8_t nodeId, const Bytes& command, SecClass receivedWith) {
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        securityInbox.push_back(InboxEntry{nodeId, command, receivedWith});
        if (securityInbox.size() > kInboxLimit) securityInbox.pop_front();
    }
    securityEvent.notify_all();
}

void ZWaveProtocol::HandleSecurityFrame(uint8_t nodeId, const Bytes& command) {
    if (command.size() < 2) return;
    const uint8_t cmd = command[1];

    if (command[0] == S0::CommandClass) {
        switch (cmd) {
            case S0::NonceGet:
                Respond([this, nodeId] {
                    const Bytes report = security->S0NonceReport(nodeId);
                    if (!report.empty()) Deliver(nodeId, report);
                });
                return;
            case S0::NonceReport:
                if (command.size() >= 10) {
                    {
                        std::lock_guard<std::mutex> lock(securityMutex);
                        s0PeerNonces[nodeId] = Bytes(command.begin() + 2, command.begin() + 10);
                    }
                    securityEvent.notify_all();
                }
                return;
            case S0::Encapsulation:
            case S0::EncapsulationNonceGet: {
                Bytes inner;
                bool wantsNonce = false;
                const auto result = security->S0Decapsulate(nodeId, command, inner, wantsNonce);
                if (wantsNonce) {
                    // It has more to say: the nonce for its next frame.
                    Respond([this, nodeId] {
                        const Bytes report = security->S0NonceReport(nodeId);
                        if (!report.empty()) Deliver(nodeId, report);
                    });
                }
                if (result != ZWaveSecurity::Result::Ok || inner.empty()) return;
                if (inner[0] == S0::CommandClass || inner[0] == S2::CommandClass)
                    ToSecurityInbox(nodeId, inner, SecurityClass::S0Legacy);
                else
                    HandleNodeCommand(nodeId, inner, SecurityClass::S0Legacy);
                return;
            }
            default:
                ToSecurityInbox(nodeId, command, SecurityClass::NoClass);
                return;
        }
    }

    switch (cmd) {
        case S2::NonceGet:
            Respond([this, nodeId] {
                const Bytes report = security->S2NonceReport(nodeId);
                if (!report.empty()) Deliver(nodeId, report);
            });
            return;
        case S2::NonceReport: {
            if (!security->S2HandleNonceReport(nodeId, command)) return;
            std::optional<LastSecure> again;
            {
                std::lock_guard<std::mutex> lock(securityMutex);
                s2NonceArrived.insert(nodeId);
                if (s2NonceWaiting.count(nodeId) == 0) {
                    // Unasked: the node could not decrypt what we sent last.
                    // Once, while it is fresh, it goes again on a new SPAN.
                    auto it = lastSecureSend.find(nodeId);
                    if (it != lastSecureSend.end() && !it->second.Retried &&
                        Clock::now() - it->second.When < kRetryWindow) {
                        it->second.Retried = true;
                        again = it->second;
                    }
                }
            }
            securityEvent.notify_all();
            if (again) {
                const LastSecure resend = *again;
                Post([this, nodeId, resend] { SendS2(nodeId, resend.Command, resend.Class); });
            }
            return;
        }
        case S2::Encapsulation: {
            std::vector<SecurityClass> candidates;
            uint8_t granted = 0;
            {
                std::lock_guard<std::mutex> lock(nodesMutex);
                auto it = nodes.find(nodeId);
                if (it != nodes.end()) granted = it->second.GrantedKeys;
            }
            bool bootstrapPeer = false;
            {
                std::lock_guard<std::mutex> lock(securityMutex);
                if (bootstrapNode == nodeId) {
                    candidates = bootstrapClasses;
                    bootstrapPeer = true;
                }
            }
            if (!bootstrapPeer) {
                for (SecurityClass c : kClassOrder) {
                    // A node we know nothing of (its entry lost): every key.
                    if (granted == 0 || (granted & KeyBit(c))) candidates.push_back(c);
                }
            }
            Bytes inner;
            SecurityClass used = SecurityClass::NoClass;
            const auto result = security->S2Decapsulate(nodeId, command, candidates, inner, used);
            if (result == ZWaveSecurity::Result::Ok) {
                if (inner.empty()) return;   // it only carried the SPAN
                if (inner[0] == S2::CommandClass || inner[0] == S0::CommandClass)
                    ToSecurityInbox(nodeId, inner, used);
                else
                    HandleNodeCommand(nodeId, inner, used);
                return;
            }
            if (result == ZWaveSecurity::Result::Failed || result == ZWaveSecurity::Result::NoNonce) {
                if (bootstrapPeer) {
                    // Before its PIN is in there is no key to read it with:
                    // it repeats the frame until then, so it is not asked to.
                    if (candidates.empty()) return;
                    // A frame that does not authenticate under the temporary
                    // key is a sign of a wrong PIN.
                    if (result == ZWaveSecurity::Result::Failed) {
                        {
                            std::lock_guard<std::mutex> lock(securityMutex);
                            ++bootstrapDecryptFailures;
                        }
                        securityEvent.notify_all();
                    }
                }
                // Out of step, or a frame from before a restart: a fresh
                // nonce, and the node sends it again.
                Respond([this, nodeId] {
                    const Bytes report = security->S2NonceReport(nodeId);
                    if (!report.empty()) Deliver(nodeId, report);
                });
            }
            return;
        }
        default:
            ToSecurityInbox(nodeId, command, SecurityClass::NoClass);
            return;
    }
}

bool ZWaveProtocol::WaitSecurityMessage(uint8_t nodeId, const std::function<bool(const Bytes&, SecClass)>& match,
                                        int ms, Bytes& command, SecClass* receivedWith,
                                        const std::function<bool()>& giveUp) {
    const auto deadline = Clock::now() + std::chrono::milliseconds(ms);
    std::unique_lock<std::mutex> lock(securityMutex);
    for (;;) {
        for (auto it = securityInbox.begin(); it != securityInbox.end(); ++it) {
            if (it->Node != nodeId || !match(it->Command, it->ReceivedWith)) continue;
            command = it->Command;
            if (receivedWith) *receivedWith = it->ReceivedWith;
            securityInbox.erase(it);
            return true;
        }
        if (stopWorker || (giveUp && giveUp())) return false;
        if (securityEvent.wait_until(lock, deadline) == std::cv_status::timeout) {
            for (auto it = securityInbox.begin(); it != securityInbox.end(); ++it) {
                if (it->Node != nodeId || !match(it->Command, it->ReceivedWith)) continue;
                command = it->Command;
                if (receivedWith) *receivedWith = it->ReceivedWith;
                securityInbox.erase(it);
                return true;
            }
            return false;
        }
    }
}

// ============================================================================
// THE BOOTSTRAP (its own thread)
// ============================================================================

void ZWaveProtocol::RunSecureBootstrap(uint8_t nodeId) {
    ZWaveNode node;
    if (!CopyNode(nodeId, node)) return;
    const bool s2 = node.CommandClasses.count(CC::Security2) > 0;
    const bool s0 = node.CommandClasses.count(CC::Security) > 0;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        bootstrapNode = nodeId;
        bootstrapClasses.clear();
        bootstrapDecryptFailures = 0;
        securityInbox.erase(std::remove_if(securityInbox.begin(), securityInbox.end(),
                                           [&](const InboxEntry& e) { return e.Node == nodeId; }),
                            securityInbox.end());
    }
    security->ForgetPeer(nodeId);

    uint8_t granted = 0;
    std::string error;
    bool ok = false;
    if (s2) {
        ok = BootstrapS2(nodeId, granted, error);
    } else if (s0) {
        ok = BootstrapS0(nodeId, error);
        if (ok) granted = KeyBit(SecurityClass::S0Legacy);
    }

    {
        std::lock_guard<std::mutex> lock(securityMutex);
        bootstrapNode = 0;
        bootstrapClasses.clear();
    }
    security->S2ClearTemporaryKeys(nodeId);
    security->S2ResetSpan(nodeId);

    if (!ok) {
        if (onError) {
            onError(kErrorSecurity, "Z-Wave: node " + std::to_string(nodeId) +
                                        " joined without security, so its secure functions (a lock's) cannot be "
                                        "used: " + error);
        }
        return;
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            it->second.GrantedKeys = granted;
            it->second.Security = (granted & KeyBit(SecurityClass::S2AccessControl)) ? ZWaveSecurityLevel::S2AccessControl
                                : (granted & KeyBit(SecurityClass::S2Authenticated)) ? ZWaveSecurityLevel::S2Authenticated
                                : (granted & KeyBit(SecurityClass::S2Unauthenticated)) ? ZWaveSecurityLevel::S2Unauthenticated
                                : ZWaveSecurityLevel::S0;
            node = it->second;
        }
    }
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        StoredSecurity& stored = storedSecurity[nodeId];
        stored.Granted = granted;
        stored.Secure.clear();
        stored.Dsk = node.Dsk;
    }
    SaveSecurityState();
    QuerySecureClasses(nodeId);
}

bool ZWaveProtocol::BootstrapS2(uint8_t nodeId, uint8_t& granted, std::string& error) {
    const auto failWith = [&](uint8_t kexFail, const std::string& why) {
        if (kexFail) Deliver(nodeId, {S2::CommandClass, S2::KexFail, kexFail});
        error = why;
        return false;
    };
    const auto plainOr = [](uint8_t command) {
        return [command](const Bytes& c, SecClass with) {
            return IsKexFail(c) || (with == SecurityClass::NoClass && c.size() >= 2 && c[0] == S2::CommandClass &&
                                    c[1] == command);
        };
    };
    const auto encryptedOr = [](uint8_t command, SecClass expected) {
        return [command, expected](const Bytes& c, SecClass with) {
            return IsKexFail(c) || (with == expected && c.size() >= 2 && c[0] == S2::CommandClass && c[1] == command);
        };
    };
    const auto kexFailText = [](const Bytes& c) {
        return "the device cancelled the key exchange (KEX Fail " + std::to_string(c.size() > 2 ? c[2] : 0) + ")";
    };

    // 1. What it wants.
    if (!Deliver(nodeId, {S2::CommandClass, S2::KexGet})) return failWith(0, "it did not answer");
    Bytes report;
    if (!WaitSecurityMessage(nodeId, plainOr(S2::KexReport), kStepTimeoutMs, report) || report.size() < 6)
        return failWith(0, "it did not say which keys it wants");
    if (IsKexFail(report)) return failWith(0, kexFailText(report));
    const uint8_t flags = report[2], schemes = report[3], curves = report[4], requested = report[5];
    if (flags & 0x01) return failWith(S2::FailCancel, "its key request was malformed");
    if (!(schemes & 0x02)) return failWith(S2::FailScheme, "it offers no key exchange scheme this controller knows");
    if (!(curves & 0x01)) return failWith(S2::FailCurves, "it offers no curve this controller knows");
    if (flags & 0x02) return failWith(S2::FailCancel, "it asks for client-side authentication, which is not supported");
    uint8_t keys = 0;
    for (SecurityClass c : kClassOrder) {
        if ((requested & KeyBit(c) & kKeysThisEndGrants) && security->HasNetworkKey(c)) keys |= KeyBit(c);
    }
    if (!keys) return failWith(S2::FailKey, "it asks for no key this controller has");

    // 2. Grant them, and swap public keys.
    if (!Deliver(nodeId, {S2::CommandClass, S2::KexSet, 0x00, 0x02, 0x01, keys}))
        return failWith(0, "it did not answer");
    Bytes theirs;
    if (!WaitSecurityMessage(nodeId, plainOr(S2::PublicKeyReport), kStepTimeoutMs, theirs))
        return failWith(0, "it sent no public key");
    if (IsKexFail(theirs)) return failWith(0, kexFailText(theirs));
    if (theirs.size() < 3 + 32 || (theirs[2] & 0x01)) return failWith(S2::FailCancel, "its public key was malformed");
    Bytes nodeKey(theirs.begin() + 3, theirs.begin() + 35);
    Bytes privateKey, publicKey;
    ZWaveSecurity::X25519KeyPair(privateKey, publicKey);
    if (publicKey.size() != 32) return failWith(S2::FailCancel, "this computer gave no random numbers for a key");
    Bytes ours{S2::CommandClass, S2::PublicKeyReport, 0x01};
    ours.insert(ours.end(), publicKey.begin(), publicKey.end());
    if (!Deliver(nodeId, ours)) return failWith(0, "it did not answer");
    const auto pinStart = Clock::now();

    // 3. Authenticated and Access Control keys need the PIN: the first five
    // digits of its key, which it left out of what it sent.
    const std::string dsk = ZWaveSecurity::DskToString(Bytes(nodeKey.begin(), nodeKey.begin() + 16));
    const uint8_t authenticated = KeyBit(SecurityClass::S2Authenticated) | KeyBit(SecurityClass::S2AccessControl);
    if (keys & authenticated) {
        std::string pin;
        {
            std::lock_guard<std::mutex> lock(securityMutex);
            pin = presetPin;
            presetPin.clear();
        }
        if (pin.empty()) pin = AskForPin(nodeId, dsk.size() > 6 ? dsk.substr(6) : dsk, kPinSeconds);
        unsigned value = 0;
        const bool digits = pin.size() == 5 && std::all_of(pin.begin(), pin.end(), [](char ch) {
            return std::isdigit(static_cast<unsigned char>(ch)) != 0;
        });
        if (digits) value = static_cast<unsigned>(std::stoul(pin));
        if (!digits || value > 0xFFFF) return failWith(S2::FailCancel, "no PIN was entered for it");
        nodeKey[0] = static_cast<uint8_t>(value >> 8);
        nodeKey[1] = static_cast<uint8_t>(value & 0xFF);
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end())
            it->second.Dsk = ZWaveSecurity::DskToString(Bytes(nodeKey.begin(), nodeKey.begin() + 16));
    }

    // 4. The temporary key both ends now share. The node has been sending its
    // echo of the grant under it since it had our public key, and sends it
    // again every few seconds; from now on those frames can be read.
    Bytes shared;
    if (!ZWaveSecurity::X25519(privateKey, nodeKey, shared))
        return failWith(S2::FailCancel, "its public key is not a usable key");
    security->S2SetTemporaryKeys(nodeId, ZWaveSecurity::DeriveTempKeys(
                                             ZWaveSecurity::ComputePrk(shared, publicKey, nodeKey)));
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        bootstrapClasses = {SecurityClass::Temporary};
        bootstrapDecryptFailures = 0;
    }

    // 5. It echoes the grant under the temporary key; a wrong PIN shows here,
    // as frames that do not authenticate (twice: one may be a frame that
    // crossed a nonce on the way).
    const int elapsed = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - pinStart).count());
    const int echoWait = std::max(kStepTimeoutMs, kPinSeconds * 1000 - elapsed);
    Bytes echo;
    const auto wrongPin = [this] { return bootstrapDecryptFailures >= kWrongPinFailures; };   // under securityMutex
    if (!WaitSecurityMessage(nodeId, encryptedOr(S2::KexSet, SecurityClass::Temporary), echoWait, echo, nullptr,
                             wrongPin)) {
        bool pinWrong = false;
        {
            std::lock_guard<std::mutex> lock(securityMutex);
            pinWrong = bootstrapDecryptFailures >= kWrongPinFailures;
        }
        if (pinWrong) return failWith(S2::FailDecrypt, "the PIN was wrong");
        return failWith(0, "it did not confirm the keys it was granted");
    }
    if (IsKexFail(echo)) return failWith(0, kexFailText(echo));
    if (echo.size() < 6 || !(echo[2] & 0x01) || echo[5] != keys)
        return failWith(S2::FailAuth, "it confirmed other keys than it was granted");
    Bytes reportEcho(report.begin(), report.begin() + 6);
    reportEcho[2] |= 0x01;
    if (!SendS2(nodeId, reportEcho, SecurityClass::Temporary)) return failWith(0, "it did not take the confirmation");

    // 6. Each key, as it asks for it; it proves it has one by using it.
    uint8_t sent = 0;
    for (int i = 0; i < CountBits(keys); ++i) {
        Bytes get;
        if (!WaitSecurityMessage(nodeId, encryptedOr(S2::NetworkKeyGet, SecurityClass::Temporary), kStepTimeoutMs, get))
            return failWith(0, "it did not ask for its keys");
        if (IsKexFail(get)) return failWith(0, kexFailText(get));
        const uint8_t bit = get.size() >= 3 ? get[2] : 0;
        const SecurityClass c = ClassOfBit(bit);
        if (CountBits(bit) != 1 || !(keys & bit) || (sent & bit) || c == SecurityClass::NoClass)
            return failWith(S2::FailKeyGet, "it asked for a key it was not granted");
        const Bytes key = security->NetworkKey(c);
        {
            std::lock_guard<std::mutex> lock(securityMutex);
            bootstrapClasses = {SecurityClass::Temporary, c};
        }
        Bytes keyReport{S2::CommandClass, S2::NetworkKeyReport, bit};
        keyReport.insert(keyReport.end(), key.begin(), key.end());
        if (!SendS2(nodeId, keyReport, SecurityClass::Temporary)) return failWith(0, "it did not take its key");
        sent |= bit;
        Bytes verify;
        if (!WaitSecurityMessage(nodeId, encryptedOr(S2::NetworkKeyVerify, c), kStepTimeoutMs, verify))
            return failWith(S2::FailKeyVerify, "it did not prove it holds its key");
        if (IsKexFail(verify)) return failWith(0, kexFailText(verify));
        security->S2ResetSpan(nodeId);
        {
            std::lock_guard<std::mutex> lock(securityMutex);
            bootstrapClasses = {SecurityClass::Temporary};
        }
        if (!SendS2(nodeId, {S2::CommandClass, S2::TransferEnd, 0x02}, SecurityClass::Temporary))
            return failWith(0, "it did not take the key confirmation");
    }

    // 7. It says it has them all.
    Bytes end;
    const auto transferEnd = [](const Bytes& c, SecClass with) {
        return IsKexFail(c) || (with != SecurityClass::NoClass && c.size() >= 3 && c[0] == S2::CommandClass &&
                                c[1] == S2::TransferEnd);
    };
    if (!WaitSecurityMessage(nodeId, transferEnd, kStepTimeoutMs, end))
        return failWith(0, "it did not finish the key exchange");
    if (IsKexFail(end)) return failWith(0, kexFailText(end));
    if (!(end[2] & 0x01)) return failWith(S2::FailCancel, "it did not finish the key exchange");
    granted = keys;
    return true;
}

bool ZWaveProtocol::BootstrapS0(uint8_t nodeId, std::string& error) {
    if (!security->HasNetworkKey(SecurityClass::S0Legacy)) {
        error = "there is no S0 key";
        return false;
    }
    if (!Deliver(nodeId, {S0::CommandClass, S0::SchemeGet, 0x00})) {
        error = "it did not answer";
        return false;
    }
    Bytes scheme;
    const auto schemeReport = [](const Bytes& c, SecClass) {
        return c.size() >= 2 && c[0] == S0::CommandClass && c[1] == S0::SchemeReport;
    };
    if (!WaitSecurityMessage(nodeId, schemeReport, kStepTimeoutMs, scheme)) {
        error = "it did not report its security scheme";
        return false;
    }
    // The network key, under the all-zero key every S0 device starts with.
    const Bytes zero(16, 0x00);
    Bytes keySet{S0::CommandClass, S0::NetworkKeySet};
    const Bytes key = security->NetworkKey(SecurityClass::S0Legacy);
    keySet.insert(keySet.end(), key.begin(), key.end());
    if (!SendS0(nodeId, keySet, &zero)) {
        error = "it did not take the network key";
        return false;
    }
    Bytes verify;
    const auto keyVerify = [](const Bytes& c, SecClass with) {
        return with == SecurityClass::S0Legacy && c.size() >= 2 && c[0] == S0::CommandClass &&
               c[1] == S0::NetworkKeyVerify;
    };
    if (!WaitSecurityMessage(nodeId, keyVerify, kStepTimeoutMs, verify)) {
        error = "it did not prove it holds the network key";
        return false;
    }
    return true;
}

void ZWaveProtocol::QuerySecureClasses(uint8_t nodeId) {
    ZWaveNode node;
    if (!CopyNode(nodeId, node) || node.GrantedKeys == 0) return;
    SecurityClass c = SecurityClass::NoClass;
    for (SecurityClass k : kClassOrder) {
        if ((node.GrantedKeys & KeyBit(k)) && security->HasNetworkKey(k)) { c = k; break; }
    }
    if (c == SecurityClass::NoClass) return;

    std::vector<uint8_t> classes;
    bool answered = false;
    if (c == SecurityClass::S0Legacy) {
        if (!SendS0(nodeId, {S0::CommandClass, S0::CommandsSupportedGet})) return;
        const auto report = [](const Bytes& m, SecClass with) {
            return with == SecurityClass::S0Legacy && m.size() >= 3 && m[0] == S0::CommandClass &&
                   m[1] == S0::CommandsSupportedReport;
        };
        // It may take several reports; the first byte counts those to come.
        for (int part = 0; part < 8; ++part) {
            Bytes m;
            if (!WaitSecurityMessage(nodeId, report, kStepTimeoutMs, m)) break;
            const auto more = ParseClassList(m, 3);
            classes.insert(classes.end(), more.begin(), more.end());
            answered = true;
            if (m[2] == 0) break;
        }
    } else {
        if (!SendS2(nodeId, {S2::CommandClass, S2::CommandsSupportedGet}, c)) return;
        const auto report = [c](const Bytes& m, SecClass with) {
            return with == c && m.size() >= 2 && m[0] == S2::CommandClass && m[1] == S2::CommandsSupportedReport;
        };
        Bytes m;
        if (WaitSecurityMessage(nodeId, report, kStepTimeoutMs, m)) {
            classes = ParseClassList(m, 2);
            answered = true;
        }
    }
    if (!answered) return;

    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            it->second.SecureCommandClasses.clear();
            for (uint8_t cc : classes) {
                it->second.SecureCommandClasses.insert(static_cast<CC>(cc));
                it->second.CommandClasses.insert(static_cast<CC>(cc));
            }
        }
    }
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        storedSecurity[nodeId].Secure = classes;
    }
    SaveSecurityState();
}

// ============================================================================
// THE PIN
// ============================================================================

std::string ZWaveProtocol::AskForPin(uint8_t nodeId, const std::string& dskRest, int seconds) {
    OnProtocolPairingInput ask = onPairingInput;
    if (!ask) return std::string();   // nobody to ask
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        pinWaiting = true;
        pinAnswered = false;
        pinValue.clear();
    }
    SmartHomePairingInput request;
    request.Protocol = SmartHomeProtocolType::ZWave;
    request.Kind = "zwave-s2-pin";
    request.DeviceId = MakeDeviceId(nodeId);
    request.Detail = dskRest;
    request.TimeoutSeconds = seconds;
    ask(request);
    std::unique_lock<std::mutex> lock(securityMutex);
    securityEvent.wait_for(lock, std::chrono::seconds(seconds), [&] { return pinAnswered || stopWorker.load(); });
    pinWaiting = false;
    return pinAnswered ? pinValue : std::string();
}

void ZWaveProtocol::SetOnPairingInput(OnProtocolPairingInput callback) {
    onPairingInput = std::move(callback);
}

bool ZWaveProtocol::ProvidePairingInput(const std::string& value) {
    std::string pin;
    for (char ch : value) {
        const auto c = static_cast<unsigned char>(ch);
        if (std::isdigit(c)) pin += ch;
        else if (pin.empty() && std::isspace(c)) continue;
        else if (ch == '-' || std::isspace(c)) break;   // a whole key typed: its first group is the PIN
        else { pin.clear(); break; }
    }
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        if (!pinWaiting) return false;
        pinWaiting = false;   // one answer
        pinValue = pin;
        pinAnswered = true;
    }
    securityEvent.notify_all();
    return true;
}

// ============================================================================
// THE KEYS ON DISK
// ============================================================================

void ZWaveProtocol::SetSecurityStoragePath(const std::string& directory) {
    if (initialized) return;
    std::lock_guard<std::mutex> lock(securityMutex);
    securityDirectory = directory;
}

std::string ZWaveProtocol::GetSecurityFilePath() const {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        directory = securityDirectory;
    }
    if (directory.empty()) directory = DefaultDataDirectory();
    if (directory.empty() || homeId == 0) return std::string();
    char name[32];
    std::snprintf(name, sizeof name, "zwave-%08X.keys", homeId.load());
    return PathToUtf8(PathFromUtf8(directory) / PathFromUtf8(name));
}

void ZWaveProtocol::LoadSecurityState() {
    const std::string path = GetSecurityFilePath();
    std::map<SecurityClass, Bytes> keys;
    std::map<uint8_t, StoredSecurity> stored;
    if (!path.empty()) {
        std::ifstream in(PathFromUtf8(path));
        std::string line;
        while (in && std::getline(in, line)) {
            std::istringstream words(line);
            std::string kind;
            words >> kind;
            if (kind == "key") {
                unsigned number = 0;
                std::string hex;
                Bytes key;
                if (words >> number >> hex && FromHex(hex, key) && key.size() == 16) {
                    const SecurityClass c = ClassOfBit(static_cast<uint8_t>(1u << (number & 7)));
                    if (c != SecurityClass::NoClass && number < 8) keys[c] = key;
                }
            } else if (kind == "node") {
                unsigned id = 0;
                if (!(words >> id) || id == 0 || id > 232) continue;
                StoredSecurity entry;
                std::string field;
                while (words >> field) {
                    std::string value;
                    if (!(words >> value)) break;
                    if (field == "granted") {
                        entry.Granted = static_cast<uint8_t>(std::strtoul(value.c_str(), nullptr, 16));
                    } else if (field == "secure") {
                        std::istringstream list(value);
                        std::string cc;
                        while (std::getline(list, cc, ','))
                            if (!cc.empty()) entry.Secure.push_back(static_cast<uint8_t>(std::strtoul(cc.c_str(), nullptr, 16)));
                    } else if (field == "dsk") {
                        entry.Dsk = value;
                    } else if (field == "sequence") {
                        entry.Sequence = static_cast<int>(std::strtoul(value.c_str(), nullptr, 16) & 0xFF);
                    }
                }
                stored[static_cast<uint8_t>(id)] = entry;
            }
        }
    }
    // A network without a file gets keys of its own, kept once a node holds one.
    for (SecurityClass c : kClassOrder) {
        if (!keys.count(c)) keys[c] = ZWaveSecurity::RandomBytes(16);
        security->SetNetworkKey(c, keys[c]);
    }
    // Carry on past the numbers the nodes may still remember from the last run.
    for (const auto& [id, entry] : stored)
        if (entry.Sequence >= 0) security->S2ContinueSequence(id, static_cast<uint8_t>(entry.Sequence));
    std::lock_guard<std::mutex> lock(securityMutex);
    storedSecurity = std::move(stored);
}

void ZWaveProtocol::SaveSecurityState() {
    namespace fs = std::filesystem;
    const std::string path = GetSecurityFilePath();
    if (path.empty()) return;
    std::ostringstream text;
    char home[16];
    std::snprintf(home, sizeof home, "%08X", homeId.load());
    text << "# UltraCanvas SmartHome: the Z-Wave security keys of network " << home << ".\n"
         << "# Whoever has this file can control the network's secure devices, its locks\n"
         << "# among them: keep it private. Without it those devices have to be added again.\n";
    for (SecurityClass c : kClassOrder) {
        const Bytes key = security->NetworkKey(c);
        if (key.size() == 16) text << "key " << static_cast<unsigned>(c) << ' ' << Hex(key) << '\n';
    }
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        for (const auto& [id, entry] : storedSecurity) {
            if (entry.Granted == 0) continue;
            char granted[4];
            std::snprintf(granted, sizeof granted, "%02x", entry.Granted);
            text << "node " << static_cast<unsigned>(id) << " granted " << granted;
            if (!entry.Secure.empty()) {
                text << " secure ";
                for (size_t i = 0; i < entry.Secure.size(); ++i) {
                    char cc[4];
                    std::snprintf(cc, sizeof cc, "%02x", entry.Secure[i]);
                    text << (i ? "," : "") << cc;
                }
            }
            if (!entry.Dsk.empty()) text << " dsk " << entry.Dsk;
            uint8_t sequence = 0;
            if (security->S2LastSequence(id, sequence)) {
                char number[4];
                std::snprintf(number, sizeof number, "%02x", sequence);
                text << " sequence " << number;
            }
            text << '\n';
        }
    }

    const fs::path file = PathFromUtf8(path);
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
#if !defined(_WIN32)
        ::chmod(file.parent_path().c_str(), S_IRWXU);
#endif
    }
    // Whole or not at all, and readable by its owner only.
    fs::path temporary = file;
    temporary += ".new";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (onError) onError(kErrorSecurity, "Z-Wave: the security keys cannot be saved to " + path);
            return;
        }
#if !defined(_WIN32)
        ::chmod(temporary.c_str(), S_IRUSR | S_IWUSR);
#endif
        const std::string body = text.str();
        out.write(body.data(), static_cast<std::streamsize>(body.size()));
        out.flush();
        if (!out) {
            if (onError) onError(kErrorSecurity, "Z-Wave: the security keys cannot be saved to " + path);
            return;
        }
    }
    fs::rename(temporary, file, ec);
    if (ec && onError) onError(kErrorSecurity, "Z-Wave: the security keys cannot be saved to " + path + ": " + ec.message());
}

void ZWaveProtocol::ApplySecurityState() {
    std::lock_guard<std::mutex> nodesLock(nodesMutex);
    std::lock_guard<std::mutex> lock(securityMutex);
    for (auto& [id, node] : nodes) {
        auto it = storedSecurity.find(id);
        if (it == storedSecurity.end()) continue;
        const StoredSecurity& entry = it->second;
        node.GrantedKeys = entry.Granted;
        node.Dsk = entry.Dsk;
        node.SecureCommandClasses.clear();
        for (uint8_t cc : entry.Secure) {
            node.SecureCommandClasses.insert(static_cast<CC>(cc));
            node.CommandClasses.insert(static_cast<CC>(cc));
        }
        const uint8_t g = entry.Granted;
        node.Security = (g & KeyBit(SecurityClass::S2AccessControl)) ? ZWaveSecurityLevel::S2AccessControl
                      : (g & KeyBit(SecurityClass::S2Authenticated)) ? ZWaveSecurityLevel::S2Authenticated
                      : (g & KeyBit(SecurityClass::S2Unauthenticated)) ? ZWaveSecurityLevel::S2Unauthenticated
                      : (g & KeyBit(SecurityClass::S0Legacy)) ? ZWaveSecurityLevel::S0
                      : ZWaveSecurityLevel::NoSecurity;
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
