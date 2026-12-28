// SmartHome/tests/ZWaveSecurityTest.cpp
// Z-Wave S0 and S2 security without a stick and without a lock.
//
// Three parts.
//  1. The cryptography against published values: AES-CMAC (RFC 4493),
//     X25519 (RFC 7748), and the S0 and S2 key derivations, nonce generator
//     and frames that zwave-js - an implementation written independently of
//     this one - makes from the same inputs.
//  2. The security layer between two ends of its own: S2 frames both ways, a
//     repeated frame, a tampered one, a lost nonce regained, sequence numbers
//     that carry on across a restart, the temporary key of a key exchange; S0
//     frames, under the network key and under the all-zero key a device
//     starts with.
//  3. The whole backend against a fake controller on a pseudo terminal, with
//     fake door locks behind it that join the way real ones do: an S2 lock
//     whose PIN is asked for, gets its keys and is then locked and unlocked
//     encrypted; a report of it in the clear that is not believed; a restart
//     that reads the keys back from their file; an S0 lock; a wrong PIN. A
//     pseudo terminal is POSIX, so on Windows parts 1 and 2 run.
//
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "ZWaveProtocol.h"
#include "ZWaveSecurity.h"
#include "ZWaveSecurityCrypto.h"
#include "ZWaveSerialFrame.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <util.h>
#else
#include <pty.h>
#endif
#define ZWAVE_TEST_HAS_PTY 1
#endif

using namespace UltraCanvas::SmartHome;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
namespace ZS = UltraCanvas::SmartHome::ZWaveSecurity;
using Bytes = std::vector<uint8_t>;
using SecClass = ZS::SecurityClass;
using SecResult = ZS::Result;

static int failures = 0;

static void Check(bool condition, const char* what) {
    if (condition) { std::printf("ok  %s\n", what); }
    else           { std::printf("FAIL %s\n", what); ++failures; }
    std::fflush(stdout);
}

static Bytes H(const char* hex) {
    Bytes out;
    for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) {
        unsigned v = 0;
        std::sscanf(hex + i, "%2x", &v);
        out.push_back(static_cast<uint8_t>(v));
    }
    return out;
}

static Bytes Range(uint8_t first, size_t count) {
    Bytes out;
    for (size_t i = 0; i < count; ++i) out.push_back(static_cast<uint8_t>(first + i));
    return out;
}

// ============================================================================
// 1. THE CRYPTOGRAPHY
// ============================================================================

static void CryptoTests() {
    // RFC 4493, examples 1 and 2.
    const Bytes cmacKey = H("2b7e151628aed2a6abf7158809cf4f3c");
    Check(ZS::AesCmac(cmacKey, {}) == H("bb1d6929e95937287fa37d129b756746"), "AES-CMAC of nothing (RFC 4493)");
    Check(ZS::AesCmac(cmacKey, H("6bc1bee22e409f96e93d7e117393172a")) == H("070a16b46b4d4144f79bdd9dd04a287c"),
          "AES-CMAC of one block (RFC 4493)");

    // RFC 7748, section 6.1: Alice and Bob.
    const Bytes alicePrivate = H("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
    const Bytes alicePublic = H("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a");
    const Bytes bobPrivate = H("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb");
    const Bytes bobPublic = H("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f");
    const Bytes sharedExpected = H("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
    Check(ZS::X25519PublicKey(alicePrivate) == alicePublic, "X25519: Alice's public key (RFC 7748)");
    Check(ZS::X25519PublicKey(bobPrivate) == bobPublic, "X25519: Bob's public key (RFC 7748)");
    Bytes shared1, shared2;
    Check(ZS::X25519(alicePrivate, bobPublic, shared1) && shared1 == sharedExpected, "X25519: Alice's shared secret");
    Check(ZS::X25519(bobPrivate, alicePublic, shared2) && shared2 == sharedExpected, "X25519: Bob's is the same");
    Bytes zeroShared;
    Check(!ZS::X25519(alicePrivate, Bytes(32, 0x00), zeroShared), "X25519 refuses a key that gives an all-zero secret");

    // S2 key derivations (zwave-js computePRK, deriveTempKeys, deriveNetworkKeys).
    const Bytes prk = ZS::ComputePrk(sharedExpected, alicePublic, bobPublic);
    Check(prk == H("c7219805a4bd07bbe45915e8530c5975"), "S2: the key exchange's PRK (zwave-js)");
    const ZS::S2Keys temp = ZS::DeriveTempKeys(prk);
    Check(temp.KeyCcm == H("7dd067ed9c4fa4e9db2ef5bb0ad9a7b2"), "S2: the temporary CCM key (zwave-js)");
    Check(temp.PersonalizationString == H("d62e2993be086f2ad3aba4d45cef3418533fe70df5139984871b5cc2d6d2c6df"),
          "S2: the temporary personalization string (zwave-js)");
    const Bytes networkKey = H("00112233445566778899aabbccddeeff");
    const ZS::S2Keys keys = ZS::DeriveNetworkKeys(networkKey);
    Check(keys.KeyCcm == H("337c964551f40fa5603c6624b9994377"), "S2: a network key's CCM key (zwave-js)");
    Check(keys.PersonalizationString == H("56bc28eb41b0bdd779ee9e4added35e45482e0d8fb466843112e70cd61d53b20"),
          "S2: its personalization string (zwave-js)");
    Check(keys.KeyMpan == H("c5e73d42a21b576d0141f41b1d363937"), "S2: its multicast key (zwave-js)");

    // The SPAN: both halves of the entropy, then the generator's nonces.
    const Bytes sei = Range(0x01, 16), rei = Range(0xA0, 16);
    const Bytes noncePrk = ZS::ComputeNoncePrk(sei, rei);
    Check(noncePrk == H("40325f536e2081bfd5a12ee46e3ee55d"), "S2: the nonce PRK (zwave-js)");
    const Bytes mei = ZS::DeriveMei(noncePrk);
    Check(mei == H("cd38b0f76fd70d8dd86c65b6a5168ca4a23afee4f6ba2ea9fba3a851297f1dbb"), "S2: the mixed entropy (zwave-js)");
    ZS::CtrDrbg drbg;
    drbg.Init(mei, keys.PersonalizationString);
    Check(drbg.Generate(16) == H("b8c24f90e8e242162568e0f951230908"), "S2: the first nonce of the SPAN (zwave-js)");
    Check(drbg.Generate(16) == H("b15c0f6c9ff37b9b20e86d3c1093bd52"), "S2: the second (zwave-js)");
    Check(drbg.Generate(16) == H("d25c67352c9a3bf30fae2363981de8a2"), "S2: the third (zwave-js)");

    // The DSK a person compares: the first 16 bytes of the public key.
    Check(ZS::DskToString(Bytes(bobPublic.begin(), bobPublic.begin() + 16)) ==
              "56990-56189-31613-49588-54107-25026-60644-13623",
          "S2: a public key's DSK text (zwave-js)");

    // S0: the two keys, OFB and the MAC.
    const Bytes s0Key = Range(0x01, 16);
    const ZS::S0Keys s0 = ZS::DeriveS0Keys(s0Key);
    Check(s0.Authentication == H("c5fe1ca17d36c992731a0c0c468c1ef9"), "S0: the authentication key (zwave-js)");
    Check(s0.Encryption == H("0a75a51776b28912f3ebe5da139f21ee"), "S0: the encryption key (zwave-js)");
    const Bytes iv = H("11121314151617182122232425262728");
    const Bytes ciphertext = ZS::AesOfb(s0.Encryption, iv, H("00620103ff"));
    Check(ciphertext == H("6d7487acb0"), "S0: AES-OFB (zwave-js)");
    Check(ZS::AesOfb(s0.Encryption, iv, ciphertext) == H("00620103ff"), "S0: OFB decrypts what it encrypted");
    Bytes authData = iv;
    authData.insert(authData.end(), {0x81, 0x01, 0x05, static_cast<uint8_t>(ciphertext.size())});
    authData.insert(authData.end(), ciphertext.begin(), ciphertext.end());
    Check(ZS::S0Mac(s0.Authentication, authData) == H("5f0503d7e9a36516"), "S0: the MAC (zwave-js)");
}

// ============================================================================
// 2. THE SECURITY LAYER, BETWEEN TWO ENDS
// ============================================================================

static void LayerTests() {
    const uint32_t home = 0xC0FFEE01;
    const Bytes accessKey = H("00112233445566778899aabbccddeeff");

    // Frames made by zwave-js: node 1 to node 5 with the Access Control key,
    // after node 5 handed out the receiver entropy a0..af. The first carries
    // the sender's half (01..10) and a Door Lock Operation Set; the second
    // rides on the SPAN with a Door Lock Operation Get.
    {
        ZS::SecurityManager lock;
        lock.SetIdentity(5, home);
        lock.SetNetworkKey(SecClass::S2AccessControl, accessKey);
        const Bytes rei = Range(0xA0, 16);
        const Bytes report = lock.S2NonceReport(1, &rei);
        Check(report.size() == 20 && report[0] == 0x9F && report[1] == 0x02 && (report[3] & 0x01),
              "S2 Nonce Report: 9F 02, sequence, SOS, 16 bytes of entropy");
        Bytes command;
        SecClass used = SecClass::NoClass;
        const Bytes first = H("9f032a0112410102030405060708090a0b0c0d0e0f10f48c56dee9c39624de4d07");
        Check(lock.S2Decapsulate(1, first, {SecClass::S2AccessControl}, command, used) == SecResult::Ok &&
                  command == H("6201ff") && used == SecClass::S2AccessControl,
              "a zwave-js S2 frame that starts a SPAN decrypts to Door Lock Set (S2 Access Control)");
        Check(lock.S2Decapsulate(1, H("9f032b00f72b46d580cb22beb235"), {SecClass::S2AccessControl}, command, used) ==
                      SecResult::Ok && command == H("6202"),
              "the next zwave-js frame decrypts on the same SPAN to Door Lock Get");
        Check(lock.S2Decapsulate(1, H("9f032b00f72b46d580cb22beb235"), {SecClass::S2AccessControl}, command, used) ==
                  SecResult::Duplicate,
              "the same frame again is a repeat, not a new command");
    }

    // Two ends of this implementation.
    ZS::SecurityManager controller, node;
    controller.SetIdentity(1, home);
    node.SetIdentity(5, home);
    controller.SetNetworkKey(SecClass::S2AccessControl, accessKey);
    node.SetNetworkKey(SecClass::S2AccessControl, accessKey);
    const std::vector<SecClass> access{SecClass::S2AccessControl};

    Check(!controller.S2CanEncrypt(5, SecClass::S2AccessControl), "no nonce yet: nothing can be encrypted");
    Check(controller.S2Encapsulate(5, {0x62, 0x02}, SecClass::S2AccessControl).empty(), "so nothing is");
    Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "the node's nonce is taken");
    Check(controller.S2CanEncrypt(5, SecClass::S2AccessControl), "with it the controller can encrypt");
    Check(!controller.S2CanEncrypt(5, SecClass::S2Authenticated), "but not with a key it does not have");

    bool allOk = true;
    Bytes command;
    SecClass used = SecClass::NoClass;
    Bytes lastToNode;
    for (int i = 0; i < 5; ++i) {
        const Bytes out{0x62, 0x01, static_cast<uint8_t>(i)};
        const Bytes frame = controller.S2Encapsulate(5, out, SecClass::S2AccessControl);
        if (i == 0) Check(frame.size() == 2 + 2 + 18 + 3 + 8 && (frame[3] & 0x01), "the first frame carries the SPAN extension");
        if (i == 1) Check(frame.size() == 2 + 2 + 3 + 8 && frame[3] == 0x00, "later frames do not");
        allOk = allOk && node.S2Decapsulate(1, frame, access, command, used) == SecResult::Ok && command == out &&
                used == SecClass::S2AccessControl;
        const Bytes back{0x62, 0x03, static_cast<uint8_t>(i)};
        allOk = allOk && controller.S2Decapsulate(5, node.S2Encapsulate(1, back, SecClass::S2AccessControl), access,
                                                  command, used) == SecResult::Ok && command == back;
        lastToNode = frame;
    }
    Check(allOk, "five commands each way on one SPAN, in turn");
    Check(node.S2Decapsulate(1, lastToNode, access, command, used) == SecResult::Duplicate, "a repeated frame is a repeat");

    // A frame changed on the way does not authenticate; the receiver drops
    // the SPAN, the sender gets a fresh nonce and the next frame goes through.
    Bytes tampered = controller.S2Encapsulate(5, {0x62, 0x01, 0xFF}, SecClass::S2AccessControl);
    tampered[tampered.size() - 9] ^= 0x01;
    Check(node.S2Decapsulate(1, tampered, access, command, used) == SecResult::Failed, "a tampered frame is refused");
    const Bytes afterTamper = controller.S2Encapsulate(5, {0x62, 0x02}, SecClass::S2AccessControl);
    Check(node.S2Decapsulate(1, afterTamper, access, command, used) == SecResult::NoNonce,
          "after it the node has no SPAN: the next frame asks for a nonce");
    Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "it sends one");
    const Bytes resent = controller.S2Encapsulate(5, {0x62, 0x02}, SecClass::S2AccessControl);
    Check(node.S2Decapsulate(1, resent, access, command, used) == SecResult::Ok && command == H("6202"),
          "and the frame sent again on a new SPAN decrypts");

    // The SPAN extension takes 18 bytes of a 46-byte frame: a command too
    // long to share a frame with it follows one that carries only that.
    Check(controller.S2Encapsulate(5, Bytes(35, 0x20), SecClass::S2AccessControl).empty(), "35 bytes do not fit at all");
    Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "a new nonce");
    const Bytes opener = controller.S2Encapsulate(5, {}, SecClass::S2AccessControl);
    Check(opener.size() == 2 + 2 + 18 + 8, "an opener carries only the SPAN extension");
    Check(node.S2Decapsulate(1, opener, access, command, used) == SecResult::Ok && command.empty(),
          "it decrypts to nothing");
    const Bytes longCommand(30, 0x21);
    Check(node.S2Decapsulate(1, controller.S2Encapsulate(5, longCommand, SecClass::S2AccessControl), access, command,
                             used) == SecResult::Ok && command == longCommand,
          "and a 30-byte command follows on the SPAN it opened");
    Check(controller.S2Encapsulate(5, {}, SecClass::S2AccessControl).empty(), "an empty command needs a SPAN to start");

    // A controller that starts again carries on past the sequence numbers
    // the node still remembers. Started on a random one instead, it sent one
    // of the node's last ten now and then, and the node dropped that frame as
    // a repeat without answering (1 in 26 restarts in the end-to-end test).
    {
        ZS::SecurityManager restarted;
        restarted.SetIdentity(1, home);
        restarted.SetNetworkKey(SecClass::S2AccessControl, accessKey);
        uint8_t last = 0, none = 0;
        Check(controller.S2LastSequence(5, last), "the number last sent to a node is known, to be saved");
        Check(!restarted.S2LastSequence(5, none), "a new run has sent nothing yet");
        restarted.S2ContinueSequence(5, last);
        const Bytes nonceGet = restarted.S2NonceGet(5);
        const uint8_t ahead = static_cast<uint8_t>(nonceGet.size() == 3 ? nonceGet[2] - last : 0);
        Check(ahead > 10 && ahead < 128, "after a restart the numbers carry on past every one the node keeps");
        Check(restarted.S2HandleNonceReport(5, node.S2NonceReport(1)), "the restarted controller gets a nonce");
        Check(node.S2Decapsulate(1, restarted.S2Encapsulate(5, {0x62, 0x01, 0xFF}, SecClass::S2AccessControl), access,
                                 command, used) == SecResult::Ok && command == H("6201ff"),
              "and the node takes its first frame, the one that opens the SPAN");
        Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "the first controller gets a nonce back");
    }

    // A key the frame was not made with: the SPAN does not start.
    Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "a new nonce");
    node.SetNetworkKey(SecClass::S2Authenticated, Range(0x40, 16));
    const Bytes wrongClass = controller.S2Encapsulate(5, {0x62, 0x02}, SecClass::S2AccessControl);
    Check(node.S2Decapsulate(1, wrongClass, {SecClass::S2Authenticated}, command, used) == SecResult::Failed,
          "a frame tried only with another class's key is refused");

    // The temporary key of a key exchange is a class of its own.
    const ZS::S2Keys temp = ZS::DeriveTempKeys(Range(0x70, 16));
    controller.S2SetTemporaryKeys(5, temp);
    node.S2SetTemporaryKeys(1, temp);
    Check(controller.S2HandleNonceReport(5, node.S2NonceReport(1)), "a nonce for the temporary key");
    const Bytes kexSet{0x9F, 0x06, 0x01, 0x02, 0x01, 0x84};
    Check(node.S2Decapsulate(1, controller.S2Encapsulate(5, kexSet, SecClass::Temporary),
                             {SecClass::Temporary, SecClass::S2AccessControl}, command, used) == SecResult::Ok &&
              command == kexSet && used == SecClass::Temporary,
          "a frame under the temporary key decrypts as Temporary");
    controller.S2ClearTemporaryKeys(5);
    Check(!controller.S2CanEncrypt(5, SecClass::Temporary), "cleared, the temporary key is gone with its SPAN");

    // S0: a frame zwave-js made from node 1 to node 5 with the nonce node 5
    // handed out (21..28), the sender's own nonce 11..18, key 01..10.
    {
        ZS::SecurityManager lock;
        lock.SetIdentity(5, home);
        lock.SetNetworkKey(SecClass::S0Legacy, Range(0x01, 16));
        const Bytes nonce = Range(0x21, 8);
        const Bytes report = lock.S0NonceReport(1, &nonce);
        Check(report == H("98802122232425262728"), "S0 Nonce Report: 98 80 and the nonce");
        const Bytes frame = H("9881" "1112131415161718" "6d7487acb0" "21" "5f0503d7e9a36516");
        Bytes inner;
        bool more = false;
        Check(lock.S0Decapsulate(1, frame, inner, more) == SecResult::Ok && inner == H("620103ff") && !more,
              "a zwave-js S0 frame decrypts to its command");
        Check(lock.S0Decapsulate(1, frame, inner, more) == SecResult::NoNonce, "its nonce is spent: once only");
    }
    {
        ZS::SecurityManager s0Controller, s0Node;
        s0Controller.SetIdentity(1, home);
        s0Node.SetIdentity(5, home);
        const Bytes key = Range(0x51, 16);
        s0Controller.SetNetworkKey(SecClass::S0Legacy, key);
        s0Node.SetNetworkKey(SecClass::S0Legacy, key);
        const Bytes nonceReport = s0Node.S0NonceReport(1);
        const Bytes nonce(nonceReport.begin() + 2, nonceReport.end());
        const Bytes frame = s0Controller.S0Encapsulate(5, nonce, {0x62, 0x01, 0xFF});
        Bytes inner;
        bool more = false;
        Check(s0Node.S0Decapsulate(1, frame, inner, more) == SecResult::Ok && inner == H("6201ff"),
              "S0 round trip under the network key");

        // The network key itself goes under the all-zero key.
        const Bytes zero(16, 0x00);
        const Bytes report2 = s0Node.S0NonceReport(1);
        Bytes keySet{0x98, 0x06};
        keySet.insert(keySet.end(), key.begin(), key.end());
        const Bytes zeroFrame = s0Controller.S0Encapsulate(5, Bytes(report2.begin() + 2, report2.end()), keySet, &zero);
        Check(s0Node.S0Decapsulate(1, zeroFrame, inner, more, &zero) == SecResult::Ok && inner == keySet,
              "S0 Network Key Set under the all-zero key");

        const Bytes report3 = s0Node.S0NonceReport(1);
        Bytes bad = s0Controller.S0Encapsulate(5, Bytes(report3.begin() + 2, report3.end()), {0x62, 0x01, 0x00});
        bad.back() ^= 0x80;
        Check(s0Node.S0Decapsulate(1, bad, inner, more) == SecResult::Failed, "an S0 frame with a wrong MAC is refused");
        Check(s0Controller.S0Encapsulate(5, nonce, Bytes(27, 0x20)).empty(), "an S0 command over 26 bytes is refused");
    }
}

#ifdef ZWAVE_TEST_HAS_PTY

// ============================================================================
// 3. THE BACKEND, WITH LOCKS THAT JOIN
// ============================================================================

static bool WaitFor(const std::function<bool()>& condition, int ms = 5000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

// A door lock as it joins a network and is then used. `wants` are the S2
// keys it asks for (bit 0 Unauthenticated, 1 Authenticated, 2 Access
// Control, 7 S0); 0 makes it an S0-only lock. Its end of the encryption is
// the backend's own SecurityManager; what it says when, waiting for nonces,
// repeating its echo of the grant until the controller can read it, and
// taking Door Lock commands only encrypted, is written here from the
// specification, as a lock's firmware does it.
class FakeLock {
public:
    using Sender = std::function<void(uint8_t node, const Bytes& command)>;

    FakeLock(uint8_t nodeId, uint32_t homeId, uint8_t wantsKeys) : id(nodeId), wants(wantsKeys) {
        security.SetIdentity(nodeId, homeId);
        ZS::X25519KeyPair(privateKey, publicKey);
    }
    ~FakeLock() { Stop(); }

    void Start(Sender send) {
        sender = std::move(send);
        worker = std::thread([this] { Run(); });
    }
    void Stop() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        wake.notify_all();
        if (worker.joinable()) worker.join();
    }

    uint8_t Id() const { return id; }
    // Its node information: S2 locks list 9F, S0 locks 98; Door Lock is
    // among its secure classes, not here.
    Bytes Classes() const { return {0x5E, 0x72, 0x86, static_cast<uint8_t>(wants ? 0x9F : 0x98)}; }
    std::string Dsk() const { return ZS::DskToString(Bytes(publicKey.begin(), publicKey.begin() + 16)); }
    std::string Pin() const { return Dsk().substr(0, 5); }
    std::string WrongPin() const {
        char text[8];
        std::snprintf(text, sizeof text, "%05u", (static_cast<unsigned>(std::stoul(Pin())) + 1u) % 65536u);
        return text;
    }

    bool Done() const { return state == State::Done; }
    bool Failed() const { return state == State::Failed; }
    uint8_t Held() const { return held; }
    bool Locked() const { return locked; }
    int PlainLockCommands() const { return plainLockCommands; }

    // Its Door Lock Operation Report, sent on its own (someone turned the
    // knob): encrypted as it does, or in the clear as an impostor would.
    void Report(bool isLocked, bool encrypted) {
        const Bytes report{0x62, 0x03, static_cast<uint8_t>(isLocked ? 0xFF : 0x00), 0x00, 0x00, 0xFE, 0xFE};
        if (!encrypted) {
            Send(report);
            return;
        }
        Queue(Item{report, SecClass::NoClass, Item::Kind::SendOwnReport});
    }

    // A frame from the controller, on the stick's thread: nonces are
    // answered here at once; everything else goes to the lock's own thread,
    // which may have to wait for a nonce itself.
    void Receive(const Bytes& c) {
        if (c.size() < 2) return;
        if (c[0] == ZS::S2::CommandClass) {
            switch (c[1]) {
                case ZS::S2::NonceGet:
                    Send(security.S2NonceReport(1));
                    return;
                case ZS::S2::NonceReport: {
                    if (!security.S2HandleNonceReport(1, c)) return;
                    bool unasked = false;
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        if (waitingNonce) nonceArrived = true;
                        else unasked = true;
                    }
                    if (unasked) Queue(Item{{}, SecClass::NoClass, Item::Kind::Resend});
                    else wake.notify_all();
                    return;
                }
                case ZS::S2::Encapsulation: {
                    Bytes inner;
                    SecClass used = SecClass::NoClass;
                    const SecResult r = security.S2Decapsulate(
                        1, c,
                        {SecClass::Temporary, SecClass::S2AccessControl, SecClass::S2Authenticated,
                         SecClass::S2Unauthenticated, SecClass::S0Legacy},
                        inner, used);
                    if (r == SecResult::Ok && !inner.empty()) Queue(Item{inner, used, Item::Kind::Command});
                    else if (r == SecResult::Failed || r == SecResult::NoNonce) Send(security.S2NonceReport(1));
                    return;
                }
                default:
                    break;
            }
        } else if (c[0] == ZS::S0::CommandClass) {
            switch (c[1]) {
                case ZS::S0::NonceGet:
                    Send(security.S0NonceReport(1));
                    return;
                case ZS::S0::NonceReport:
                    if (c.size() >= 10) {
                        {
                            std::lock_guard<std::mutex> lock(mutex);
                            s0Nonce.assign(c.begin() + 2, c.begin() + 10);
                        }
                        wake.notify_all();
                    }
                    return;
                case ZS::S0::Encapsulation:
                case ZS::S0::EncapsulationNonceGet: {
                    Bytes inner;
                    bool more = false;
                    const Bytes zero(16, 0x00);
                    const SecResult r = security.S0Decapsulate(1, c, inner, more, hasS0 ? nullptr : &zero);
                    if (more) Send(security.S0NonceReport(1));
                    if (r == SecResult::Ok) Queue(Item{inner, SecClass::S0Legacy, Item::Kind::Command});
                    return;
                }
                default:
                    break;
            }
        }
        Queue(Item{c, SecClass::NoClass, Item::Kind::Command});
    }

private:
    enum class State { Idle, Asked, PublicKey, Echo, Keys, Done, Failed };
    struct Item {
        enum class Kind { Command, Resend, SendOwnReport };
        Bytes Command;
        SecClass With = SecClass::NoClass;
        Kind What = Kind::Command;
    };
    using Clock = std::chrono::steady_clock;

    void Send(const Bytes& frame) {
        if (!frame.empty() && sender) sender(id, frame);
    }
    void Queue(Item item) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            inbox.push_back(std::move(item));
        }
        wake.notify_all();
    }

    void Run() {
        for (;;) {
            std::optional<Item> item;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock, std::chrono::milliseconds(100), [&] { return stopping || !inbox.empty(); });
                if (stopping) return;
                if (!inbox.empty()) {
                    item = std::move(inbox.front());
                    inbox.pop_front();
                }
            }
            if (item) Handle(*item);
            // Until the controller can read it - it may still be waiting for
            // the person to type the PIN - the echo goes out again and again.
            if (state == State::Echo && Clock::now() - lastEcho > std::chrono::milliseconds(1500)) SendEcho();
        }
    }

    // ---- sending, encrypted ----

    bool SendS2(const Bytes& command, SecClass c) {
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (!security.S2CanEncrypt(1, c)) {
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    waitingNonce = true;
                    nonceArrived = false;
                }
                Send(security.S2NonceGet(1));
                bool got = false;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    wake.wait_for(lock, std::chrono::seconds(3), [&] { return nonceArrived || stopping; });
                    got = nonceArrived;
                    waitingNonce = false;
                }
                if (!got) return false;
            }
            const Bytes frame = security.S2Encapsulate(1, command, c);
            if (frame.empty()) continue;
            last = Item{command, c, Item::Kind::Command};
            lastResent = false;
            Send(frame);
            return true;
        }
        return false;
    }

    bool SendS0(const Bytes& command) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            s0Nonce.clear();
        }
        Send({ZS::S0::CommandClass, ZS::S0::NonceGet});
        Bytes nonce;
        {
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait_for(lock, std::chrono::seconds(3), [&] { return !s0Nonce.empty() || stopping; });
            nonce = s0Nonce;
        }
        if (nonce.size() != 8) return false;
        Send(security.S0Encapsulate(1, nonce, command));
        return true;
    }

    // An answer goes back the way the question came.
    void Reply(const Bytes& command, SecClass with) {
        if (with == SecClass::S0Legacy && !wants) SendS0(command);
        else if (with != SecClass::NoClass) SendS2(command, with);
        else Send(command);
    }

    SecClass Highest() const {
        for (SecClass c : ZS::kClassOrder)
            if (held & ZS::KeyBit(c)) return c;
        return SecClass::NoClass;
    }

    void SendEcho() {
        lastEcho = Clock::now();
        SendS2({ZS::S2::CommandClass, ZS::S2::KexSet, 0x01, 0x02, 0x01, granted}, SecClass::Temporary);
    }

    void RequestNextKey() {
        for (int bit = 0; bit < 8; ++bit) {
            const uint8_t mask = static_cast<uint8_t>(1u << bit);
            if (pending & mask) {
                SendS2({ZS::S2::CommandClass, ZS::S2::NetworkKeyGet, mask}, SecClass::Temporary);
                return;
            }
        }
    }

    // ---- taking commands, on the lock's thread ----

    void Handle(const Item& item) {
        if (item.What == Item::Kind::Resend) {
            // A nonce it did not ask for: the controller could not read the
            // last frame. Once, it goes again on the new SPAN.
            if (last && !lastResent && state != State::Failed) {
                const Item again = *last;
                SendS2(again.Command, again.With);
                lastResent = true;
            }
            return;
        }
        if (item.What == Item::Kind::SendOwnReport) {
            if (wants) SendS2(item.Command, Highest());
            else SendS0(item.Command);
            return;
        }
        const Bytes& c = item.Command;
        const SecClass with = item.With;
        if (c.size() < 2) return;
        switch (c[0]) {
            case ZS::S2::CommandClass: HandleS2(c, with); return;
            case ZS::S0::CommandClass: HandleS0(c, with); return;
            case 0x62:   // Door Lock
                if (with == SecClass::NoClass) {
                    ++plainLockCommands;   // a lock takes these encrypted only
                    return;
                }
                if (c[1] == 0x01 && c.size() >= 3) locked = c[2] == 0xFF;
                if (c[1] == 0x02) Reply({0x62, 0x03, static_cast<uint8_t>(locked ? 0xFF : 0x00), 0x00, 0x00, 0xFE, 0xFE}, with);
                return;
            case 0x72:   // Manufacturer Specific Get
                if (c[1] == 0x04) Reply({0x72, 0x05, 0x00, 0x3B, 0x00, 0x01, 0x00, 0x02}, with);
                return;
            default:
                return;
        }
    }

    void HandleS2(const Bytes& c, SecClass with) {
        namespace S2 = ZS::S2;
        if (c[1] == S2::KexFail) {
            state = State::Failed;
            return;
        }
        if (with == SecClass::NoClass) {
            if (c[1] == S2::KexGet) {
                state = State::Asked;
                Send({S2::CommandClass, S2::KexReport, 0x00, 0x02, 0x01, wants});
            } else if (c[1] == S2::KexSet && state == State::Asked && c.size() >= 6 && !(c[2] & 0x01)) {
                granted = c[5];
                // Authenticated keys need the PIN: it leaves those two bytes out.
                Bytes shown = publicKey;
                if (granted & 0x06) shown[0] = shown[1] = 0x00;
                Bytes report{S2::CommandClass, S2::PublicKeyReport, 0x00};
                report.insert(report.end(), shown.begin(), shown.end());
                state = State::PublicKey;
                Send(report);
            } else if (c[1] == S2::PublicKeyReport && state == State::PublicKey && c.size() >= 35 && (c[2] & 0x01)) {
                const Bytes theirs(c.begin() + 3, c.begin() + 35);
                Bytes shared;
                if (!ZS::X25519(privateKey, theirs, shared)) {
                    state = State::Failed;
                    return;
                }
                security.S2SetTemporaryKeys(1, ZS::DeriveTempKeys(ZS::ComputePrk(shared, theirs, publicKey)));
                state = State::Echo;
                SendEcho();
            }
            return;
        }
        if (with == SecClass::Temporary) {
            if (c[1] == S2::KexReport && state == State::Echo && c.size() >= 6 && (c[2] & 0x01) && c[5] == wants) {
                pending = granted;
                state = State::Keys;
                RequestNextKey();
            } else if (c[1] == S2::NetworkKeyReport && state == State::Keys && c.size() >= 19) {
                const uint8_t bit = c[2];
                SecClass cls = SecClass::NoClass;
                for (SecClass k : ZS::kClassOrder)
                    if (ZS::KeyBit(k) == bit) cls = k;
                if (cls == SecClass::NoClass || !(pending & bit)) return;
                security.SetNetworkKey(cls, Bytes(c.begin() + 3, c.begin() + 19));
                pending = static_cast<uint8_t>(pending & ~bit);
                held = static_cast<uint8_t>(held | bit);
                // It proves it has the key by using it.
                SendS2({S2::CommandClass, S2::NetworkKeyVerify}, cls);
            } else if (c[1] == S2::TransferEnd && state == State::Keys && c.size() >= 3 && (c[2] & 0x02)) {
                if (pending) {
                    RequestNextKey();
                } else {
                    SendS2({S2::CommandClass, S2::TransferEnd, 0x01}, SecClass::Temporary);
                    security.S2ClearTemporaryKeys(1);
                    state = State::Done;
                }
            }
            return;
        }
        if (c[1] == S2::CommandsSupportedGet) Reply({S2::CommandClass, S2::CommandsSupportedReport, 0x62}, with);
    }

    void HandleS0(const Bytes& c, SecClass with) {
        namespace S0 = ZS::S0;
        if (with == SecClass::NoClass) {
            if (c[1] == S0::SchemeGet) Send({S0::CommandClass, S0::SchemeReport, 0x00});
            return;
        }
        if (c[1] == S0::NetworkKeySet && c.size() >= 18 && !hasS0) {
            security.SetNetworkKey(SecClass::S0Legacy, Bytes(c.begin() + 2, c.begin() + 18));
            hasS0 = true;
            held = 0x80;
            SendS0({S0::CommandClass, S0::NetworkKeyVerify});
            state = State::Done;
        } else if (c[1] == S0::CommandsSupportedGet) {
            SendS0({S0::CommandClass, S0::CommandsSupportedReport, 0x00, 0x62});
        }
    }

    const uint8_t id;
    const uint8_t wants;
    ZS::SecurityManager security;
    Bytes privateKey, publicKey;
    Sender sender;
    std::thread worker;

    std::mutex mutex;
    std::condition_variable wake;
    bool stopping = false;
    std::deque<Item> inbox;
    bool waitingNonce = false;
    bool nonceArrived = false;
    Bytes s0Nonce;

    // The lock's thread only.
    uint8_t granted = 0;
    uint8_t pending = 0;
    std::optional<Item> last;
    bool lastResent = false;
    Clock::time_point lastEcho;

    std::atomic<State> state{State::Idle};
    std::atomic<uint8_t> held{0};
    std::atomic<bool> hasS0{false};
    std::atomic<bool> locked{false};
    std::atomic<int> plainLockCommands{0};
};

// A controller stick that starts with only itself and adds the lock it is
// given when the backend starts an inclusion.
class SecureStick {
public:
    bool Start(std::string& slaveName) {
        int slave = -1;
        char name[256] = {};
        if (openpty(&master, &slave, name, nullptr, nullptr) != 0) return false;
        slaveName = name;
        keepSlave = slave;
        thread = std::thread([this] { Loop(); });
        return true;
    }
    void Stop() {
        stop = true;
        if (thread.joinable()) thread.join();
        if (inclusion.joinable()) inclusion.join();
        std::lock_guard<std::mutex> lock(writeMutex);
        if (keepSlave >= 0) close(keepSlave);
        if (master >= 0) close(master);
        keepSlave = master = -1;
    }

    // The lock that joins at the next inclusion.
    void Join(FakeLock* lock) {
        lock->Start([this](uint8_t node, const Bytes& command) { FromNode(node, command); });
        std::lock_guard<std::mutex> guard(mutex);
        joining = lock;
    }

    void FromNode(uint8_t node, const Bytes& command) {
        Bytes payload{0x00, node, static_cast<uint8_t>(command.size())};
        payload.insert(payload.end(), command.begin(), command.end());
        Send(ZWaveSerial::FrameType::Request, ZWaveSerial::Function::ApplicationCommandHandler, payload);
    }

private:
    void Send(ZWaveSerial::FrameType type, uint8_t function, const Bytes& payload) {
        const Bytes frame = ZWaveSerial::Encode(type, function, payload);
        std::lock_guard<std::mutex> lock(writeMutex);
        if (master >= 0) (void)!write(master, frame.data(), frame.size());
    }
    void Respond(uint8_t function, const Bytes& payload) { Send(ZWaveSerial::FrameType::Response, function, payload); }

    FakeLock* Lock(uint8_t node) {
        std::lock_guard<std::mutex> guard(mutex);
        auto it = locks.find(node);
        return it == locks.end() ? nullptr : it->second;
    }

    void Loop() {
        ZWaveSerial::Reader reader;
        uint8_t buffer[256];
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(master, &set);
            timeval tv{0, 50000};
            if (select(master + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            const ssize_t n = read(master, buffer, sizeof buffer);
            if (n <= 0) continue;
            for (const auto& event : reader.Feed(buffer, static_cast<size_t>(n))) {
                if (event.Kind != ZWaveSerial::EventKind::Frame) continue;
                {
                    const uint8_t ack = ZWaveSerial::kAck;
                    std::lock_guard<std::mutex> lock(writeMutex);
                    (void)!write(master, &ack, 1);
                }
                Handle(event.Data);
            }
        }
    }

    void Handle(const ZWaveSerial::Frame& frame) {
        namespace F = ZWaveSerial::Function;
        const Bytes& p = frame.Payload;
        switch (frame.Function) {
            case F::GetVersion: Respond(F::GetVersion, {'Z', '-', 'W', 'a', 'v', 'e', ' ', '6', '.', '0', '7', 0x00, 0x01}); return;
            case F::MemoryGetId: Respond(F::MemoryGetId, {0xC0, 0xFF, 0xEE, 0x01, 0x01}); return;
            case F::GetCapabilities: {
                Bytes r = {0x01, 0x02, 0x00, 0x86, 0x00, 0x01, 0x00, 0x5A};
                r.resize(8 + 32, 0xFF);
                Respond(F::GetCapabilities, r);
                return;
            }
            case F::GetControllerCapabilities: Respond(F::GetControllerCapabilities, {0x08}); return;
            case F::GetInitData: {
                Bytes mask(29, 0x00);
                mask[0] = 0x01;   // itself
                {
                    std::lock_guard<std::mutex> guard(mutex);
                    for (const auto& [node, lock] : locks) mask[(node - 1) / 8] |= static_cast<uint8_t>(1u << ((node - 1) % 8));
                }
                Bytes r = {0x05, 0x08, 29};
                r.insert(r.end(), mask.begin(), mask.end());
                r.push_back(0x05);
                r.push_back(0x00);
                Respond(F::GetInitData, r);
                return;
            }
            case F::GetNodeProtocolInfo: {
                const uint8_t node = p.empty() ? 0 : p[0];
                // Listening and routing; a routing slave, Entry Control, secure keypad door lock.
                if (Lock(node)) Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x04, 0x40, 0x03});
                else Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x02, 0x02, 0x07});
                return;
            }
            case F::IsFailedNode: Respond(F::IsFailedNode, {0x00}); return;
            case F::GetRoutingInfo: Respond(F::GetRoutingInfo, Bytes(29, 0x00)); return;
            case F::RequestNodeInfo: {
                const uint8_t node = p.empty() ? 0 : p[0];
                FakeLock* lock = Lock(node);
                Respond(F::RequestNodeInfo, {static_cast<uint8_t>(lock ? 0x01 : 0x00)});
                if (!lock) return;
                const Bytes classes = lock->Classes();
                Bytes update = {0x84, node, static_cast<uint8_t>(3 + classes.size()), 0x04, 0x40, 0x03};
                update.insert(update.end(), classes.begin(), classes.end());
                Send(ZWaveSerial::FrameType::Request, F::ApplicationUpdate, update);
                return;
            }
            case F::AddNodeToNetwork: {
                if (p.empty()) return;
                const uint8_t mode = p[0] & 0x0F;
                const uint8_t callbackId = p.size() > 1 ? p.back() : 0;
                if (mode == 0x01) {
                    FakeLock* lock = nullptr;
                    {
                        std::lock_guard<std::mutex> guard(mutex);
                        lock = joining;
                        joining = nullptr;
                    }
                    if (!lock) return;
                    if (inclusion.joinable()) inclusion.join();
                    // A moment later someone presses the lock's button.
                    inclusion = std::thread([this, lock, callbackId] {
                        std::this_thread::sleep_for(std::chrono::milliseconds(150));
                        const uint8_t node = lock->Id();
                        const Bytes classes = lock->Classes();
                        Send(ZWaveSerial::FrameType::Request, F::AddNodeToNetwork, {callbackId, 0x01, 0x00, 0x00});
                        Send(ZWaveSerial::FrameType::Request, F::AddNodeToNetwork, {callbackId, 0x02, 0x00, 0x00});
                        {
                            std::lock_guard<std::mutex> guard(mutex);
                            locks[node] = lock;
                            added = node;
                        }
                        Bytes found = {callbackId, 0x03, node, static_cast<uint8_t>(3 + classes.size()), 0x04, 0x40, 0x03};
                        found.insert(found.end(), classes.begin(), classes.end());
                        Send(ZWaveSerial::FrameType::Request, F::AddNodeToNetwork, found);
                        Send(ZWaveSerial::FrameType::Request, F::AddNodeToNetwork, {callbackId, 0x05, node, 0x00});
                    });
                } else if (mode == 0x05 && callbackId != 0) {
                    uint8_t node = 0;
                    {
                        std::lock_guard<std::mutex> guard(mutex);
                        node = added;
                        added = 0;
                    }
                    if (node) Send(ZWaveSerial::FrameType::Request, F::AddNodeToNetwork, {callbackId, 0x06, node, 0x00});
                }
                return;
            }
            case F::SendData: {
                if (p.size() < 4) return;
                const uint8_t node = p[0];
                const size_t length = p[1];
                if (p.size() < 2 + length + 2) return;
                const Bytes command(p.begin() + 2, p.begin() + 2 + static_cast<std::ptrdiff_t>(length));
                const uint8_t callbackId = p[2 + length + 1];
                FakeLock* lock = Lock(node);
                Respond(F::SendData, {0x01});
                Send(ZWaveSerial::FrameType::Request, F::SendData,
                     {callbackId, static_cast<uint8_t>(lock ? 0x00 : 0x01), 0x00, 0x02});
                if (lock) lock->Receive(command);
                return;
            }
            default:
                Respond(frame.Function, {0x00});
                return;
        }
    }

    int master = -1;
    int keepSlave = -1;
    std::thread thread;
    std::thread inclusion;
    std::atomic<bool> stop{false};
    std::mutex writeMutex;
    std::mutex mutex;
    std::map<uint8_t, FakeLock*> locks;
    FakeLock* joining = nullptr;
    uint8_t added = 0;
};

static std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

struct Observed {
    std::mutex mutex;
    std::vector<SmartHomePairingInput> asks;
    std::vector<std::string> errors;
    size_t Asks() {
        std::lock_guard<std::mutex> lock(mutex);
        return asks.size();
    }
    bool ErrorContains(const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& e : errors)
            if (e.find(text) != std::string::npos) return true;
        return false;
    }
};

static void Watch(ZWaveProtocol& zwave, Observed& seen) {
    zwave.SetOnPairingInput([&seen](const SmartHomePairingInput& request) {
        std::lock_guard<std::mutex> lock(seen.mutex);
        seen.asks.push_back(request);
    });
    zwave.SetOnError([&seen](int, const std::string& message) {
        std::lock_guard<std::mutex> lock(seen.mutex);
        seen.errors.push_back(message);
    });
}

static bool NodeHas(ZWaveProtocol& zwave, uint8_t id, uint8_t keys, bool doorLockSecure) {
    ZWaveNode node;
    return zwave.CopyNode(id, node) && node.GrantedKeys == keys &&
           node.SecureCommandClasses.count(ZWaveCommandClass::DoorLock) == (doorLockSecure ? 1u : 0u);
}

static void EndToEndTests() {
    namespace fs = std::filesystem;
    // The keys go to a directory of the test's own, never the user's.
    const fs::path directory =
        fs::temp_directory_path() / ("ultracanvas-zwave-security-test-" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(directory, ec);
    fs::create_directories(directory, ec);
    const uint32_t home = 0xC0FFEE01;

    SecureStick stick;
    std::string port;
    if (!stick.Start(port)) {
        Check(false, "a pseudo terminal for the fake controller");
        return;
    }
    FakeLock s2Lock(2, home, 0x84);   // S2 Access Control, and S0 for older controllers
    FakeLock s0Lock(3, home, 0x00);
    FakeLock wrongPinLock(4, home, 0x04);
    const fs::path keysFile = directory / "zwave-C0FFEE01.keys";

    // ---- an S2 lock joins; its PIN is asked for ----
    {
        Observed seen;   // outlives the backend that reports to it
        ZWaveProtocol zwave;
        Watch(zwave, seen);
        zwave.SetUserPath(PathToUtf8(directory));
        zwave.SetControllerPath(port);
        Check(zwave.Initialize(), "Initialize talks to the controller");
        Check(PathFromUtf8(zwave.GetSecurityFilePath()) == keysFile, "the keys file is in the chosen directory");
        Check(!fs::exists(keysFile), "no keys file while no device holds a key");

        stick.Join(&s2Lock);
        Check(zwave.PairDevice("", {}), "inclusion starts");
        Check(WaitFor([&] { return seen.Asks() > 0; }, 15000), "the backend asks for the lock's PIN");
        SmartHomePairingInput ask;
        {
            std::lock_guard<std::mutex> lock(seen.mutex);
            if (!seen.asks.empty()) ask = seen.asks.front();
        }
        Check(ask.Kind == "zwave-s2-pin" && ask.Protocol == SmartHomeProtocolType::ZWave &&
                  ask.DeviceId == "zwave-c0ffee01-2" && ask.TimeoutSeconds > 0,
              "the request names the lock and how long it waits");
        Check(ask.Detail == s2Lock.Dsk().substr(6), "it shows the rest of the lock's key, to compare with its label");
        // The person takes a moment; the lock keeps repeating meanwhile.
        std::this_thread::sleep_for(std::chrono::milliseconds(1800));
        Check(zwave.ProvidePairingInput(" " + s2Lock.Pin() + "-"), "the PIN is taken (spaces and a dash around it are fine)");
        Check(!zwave.ProvidePairingInput(s2Lock.Pin()), "a second answer finds nothing waiting");
        Check(WaitFor([&] { return s2Lock.Done(); }, 20000), "the lock gets its keys");
        Check(s2Lock.Held() == 0x84, "it holds S2 Access Control and S0");
        Check(WaitFor([&] { return NodeHas(zwave, 2, 0x84, true); }, 15000),
              "the backend has it with those keys, and its Door Lock class as a secure one");
        ZWaveNode node;
        zwave.CopyNode(2, node);
        Check(node.Security == ZWaveSecurityLevel::S2AccessControl, "its security level is S2 Access Control");
        Check(node.Dsk == s2Lock.Dsk(), "its whole DSK is kept");

        // The backend knows the lock's secure classes a moment before it has
        // written them: the file is waited for, not read once.
        std::string saved;
        Check(WaitFor([&] {
                  saved = ReadFile(keysFile);
                  return saved.find("node 2 granted 84 secure 62 dsk " + s2Lock.Dsk()) != std::string::npos;
              }),
              "the file has the lock's keys, its secure class and its DSK");
        Check(fs::exists(keysFile), "now the keys are saved");
        Check(saved.find("key 2 ") != std::string::npos && saved.find("key 7 ") != std::string::npos,
              "and the network keys");
        struct stat info{};
        Check(::stat(keysFile.c_str(), &info) == 0 && (info.st_mode & 0077) == 0, "only its owner can read it");

        std::shared_ptr<ISmartLock> lockDevice;
        Check(WaitFor([&] {
                  lockDevice = std::dynamic_pointer_cast<ISmartLock>(zwave.GetDevice("zwave-c0ffee01-2"));
                  return lockDevice != nullptr;
              }),
              "it is a lock in the home");
        if (lockDevice) {
            Check(lockDevice->Lock(), "Lock is sent");
            Check(WaitFor([&] { return s2Lock.Locked(); }), "the lock locked: the command reached it encrypted");
            Check(lockDevice->Unlock() && WaitFor([&] { return !s2Lock.Locked(); }), "Unlock reaches it the same way");
            Check(s2Lock.PlainLockCommands() == 0, "no Door Lock command went in the clear");
            Check(WaitFor([&] { return !lockDevice->IsLocked(); }), "the home shows it unlocked");
            std::this_thread::sleep_for(std::chrono::milliseconds(1200));   // the backend's own confirming Get

            // Somebody near the door sends a report in the clear: not believed.
            s2Lock.Report(true, false);
            std::this_thread::sleep_for(std::chrono::milliseconds(600));
            Check(!lockDevice->IsLocked(), "a Door Lock report sent in the clear is ignored");
            // The lock itself reports, encrypted: believed.
            s2Lock.Report(true, true);
            Check(WaitFor([&] { return lockDevice->IsLocked(); }), "the lock's own encrypted report is believed");
        }
        Check(!seen.ErrorContains("joined without security"), "no security error on the way");
        zwave.Shutdown();
    }
    Check(ReadFile(keysFile).find(" sequence ") != std::string::npos,
          "shutdown saves the S2 sequence number the lock last had, for the next start to carry on from");

    // ---- after a restart, the keys come from the file ----
    {
        Observed seen;
        ZWaveProtocol zwave;
        Watch(zwave, seen);
        zwave.SetUserPath(PathToUtf8(directory));
        zwave.SetControllerPath(port);
        Check(zwave.Initialize(), "a second start");
        Check(NodeHas(zwave, 2, 0x84, true), "the lock's keys and secure classes are read back");
        auto lockDevice = std::dynamic_pointer_cast<ISmartLock>(zwave.GetDevice("zwave-c0ffee01-2"));
        Check(lockDevice && lockDevice->Lock() && WaitFor([&] { return s2Lock.Locked(); }),
              "and it is locked with the same keys as before");

        // ---- an S0 lock: no PIN ----
        const size_t asksBefore = seen.Asks();
        stick.Join(&s0Lock);
        Check(zwave.PairDevice("", {}), "a second inclusion");
        Check(WaitFor([&] { return s0Lock.Done(); }, 20000), "the S0 lock gets the network key");
        Check(WaitFor([&] { return NodeHas(zwave, 3, 0x80, true); }, 15000), "the backend has it with S0");
        Check(seen.Asks() == asksBefore, "S0 needs no PIN");
        std::shared_ptr<ISmartLock> s0Device;
        Check(WaitFor([&] {
                  s0Device = std::dynamic_pointer_cast<ISmartLock>(zwave.GetDevice("zwave-c0ffee01-3"));
                  return s0Device != nullptr;
              }),
              "it is a lock in the home");
        if (s0Device) {
            Check(s0Device->Lock() && WaitFor([&] { return s0Lock.Locked(); }), "it is locked over S0");
            Check(s0Lock.PlainLockCommands() == 0, "not in the clear");
        }
        Check(ReadFile(keysFile).find("node 3 granted 80") != std::string::npos, "it is saved too");

        // ---- a wrong PIN ----
        stick.Join(&wrongPinLock);
        Check(WaitFor([&] { return zwave.PairDevice("", {{"pin", wrongPinLock.WrongPin()}}); }, 10000),
              "a third inclusion, with a PIN given in advance");
        Check(WaitFor([&] { return seen.ErrorContains("the PIN was wrong"); }, 25000),
              "a wrong PIN is told apart from a device that does not answer");
        Check(WaitFor([&] { return wrongPinLock.Failed(); }, 5000), "the lock is told the exchange failed");
        Check(wrongPinLock.Held() == 0 && NodeHas(zwave, 4, 0x00, false), "and nobody holds a key for it");
        Check(seen.Asks() == asksBefore, "a PIN given in advance is not asked for again");
        zwave.Shutdown();
    }
    stick.Stop();
    fs::remove_all(directory, ec);
}

#endif

int main() {
    CryptoTests();
    LayerTests();
#ifdef ZWAVE_TEST_HAS_PTY
    EndToEndTests();
#else
    std::printf("skip the fake controller: no pseudo terminal on this platform\n");
#endif
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
