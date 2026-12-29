// SmartHome/tests/MatterHandshakeTest.cpp
// The whole Matter handshake, with no device and no network beyond the
// loopback: MatterController commissions a simulated light (PASE, device
// attestation against the built-in trust store, certificate signing, CASE,
// CommissioningComplete), subscribes to it, switches it, reads and writes it,
// shares it with a second controller through an enhanced commissioning
// window, reconnects from its saved state and removes it again. Then a
// simulated switch is bound to a light (the light's access list, the
// switch's Binding list) and unbound, and a second app's fabric on the light
// is listed and taken away.
//
// Device attestation is checked on its own first: the Matter SDK's published
// test certificates and declarations (MatterTestCredentials.h) against the
// built-in lists and against stores made here, and every way a device can
// fail it.
//
// Author: UltraCanvas Framework

#include "MatterAttestation.h"
#include "MatterController.h"
#include "MatterCrypto.h"
#include "MatterDeviceSimulator.h"
#include "MatterTestCredentials.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

using namespace UltraCanvas::SmartHome;
namespace T = MatterTlv;
using Clock = std::chrono::steady_clock;

static int failures = 0;

static void Check(bool condition, const std::string& what) {
    if (condition) { std::printf("ok  %s\n", what.c_str()); }
    else           { std::printf("FAIL %s\n", what.c_str()); ++failures; }
    std::fflush(stdout);
}
// The condition first, then the message: messages here quote the error the
// condition's calls leave.
#define CHECK(condition, what) do { const bool ok_ = (condition); Check(ok_, (what)); } while (0)

static MatterBytes H(const std::string& hex) {
    MatterBytes out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return out;
}

static MatterBytes FirstDer(const char* pem) {
    auto all = MatterCert::FromPem(pem);
    return all.empty() ? MatterBytes() : all.front();
}

static bool WaitFor(const std::function<bool()>& condition, int ms) {
    const auto until = Clock::now() + std::chrono::milliseconds(ms);
    while (Clock::now() < until) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

static const MatterBytes kTestCdSignerKeyId = H("62fa823359acfaa9963e1cfa140addf504f37160");

// ===== ATTESTATION =====


// A device's answer to an AttestationRequest, as the test DAC signs it.
static MatterAttestationInput MakeInput(uint16_t cdVendor, std::vector<uint16_t> cdProducts, uint8_t certificationType,
                                        const MatterBytes& cdOverride = {}) {
    MatterAttestationInput in;
    in.Dac = FirstDer(MatterTestCredentials::DacPem);
    in.Pai = FirstDer(MatterTestCredentials::PaiPem);
    in.Nonce = MatterCrypto::RandomBytes(32);
    in.Challenge = MatterCrypto::RandomBytes(16);
    in.VendorId = 0xFFF1;
    in.ProductId = 0x8000;
    const MatterBytes cd =
        !cdOverride.empty()
            ? cdOverride
            : MatterCert::MakeCmsSignedData(MatterAttestation::EncodeCertificationDeclaration(
                                                cdVendor, cdProducts, 0x0100, "ZIG20142ZB330001-24", certificationType),
                                            kTestCdSignerKeyId, H(MatterTestCredentials::CdSigningKeyHex));
    in.Elements = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, cd), T::Octets(2, in.Nonce), T::UInt(3, 0)}));
    MatterBytes signedData = in.Elements;
    signedData.insert(signedData.end(), in.Challenge.begin(), in.Challenge.end());
    MatterCrypto::P256::Sign(H(MatterTestCredentials::DacPrivateKeyHex), signedData, in.Signature);
    return in;
}

static void TestTrustStore() {
    const MatterTrustStore& official = MatterTrustStore::Official();
    CHECK(official.PaaCount(true) == MatterTrustStoreData::ProductionPaaCount && official.PaaCount(true) >= 50,
          "every built-in production PAA reads (" + std::to_string(official.PaaCount(true)) + ")");
    CHECK(official.CdSignerCount(true) == MatterTrustStoreData::ProductionCdSignersCount &&
              official.CdSignerCount(true) >= 1,
          "every built-in CSA declaration signing key reads (" + std::to_string(official.CdSignerCount(true)) + ")");
    CHECK(official.PaaCount(false) == MatterTrustStoreData::DevelopmentPaaCount &&
              official.CdSignerCount(false) == MatterTrustStoreData::DevelopmentCdSignersCount,
          "the Matter SDK's test roots and declaration key read");

    // Each production root is a self-signed CA: the list was copied whole.
    int selfSigned = 0;
    const auto start = Clock::now();
    for (size_t i = 0; i < MatterTrustStoreData::ProductionPaaCount; ++i) {
        MatterX509Info info;
        const MatterBytes der = FirstDer(MatterTrustStoreData::ProductionPaa[i].Pem);
        if (MatterCert::ParseX509Info(der, info) && info.IsCa && info.Issuer == info.Subject &&
            MatterCrypto::P256::Verify(info.PublicKey, info.Tbs, info.Signature))
            ++selfSigned;
        else
            std::printf("     not a self-signed root: %s\n", MatterTrustStoreData::ProductionPaa[i].FileName);
    }
    const long long ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    CHECK(selfSigned == static_cast<int>(MatterTrustStoreData::ProductionPaaCount),
          "every production PAA is a self-signed root whose signature checks out (" + std::to_string(ms) + " ms)");

    // The test chain reads as the SDK made it.
    MatterX509Info dac, pai, paa;
    CHECK(MatterCert::ParseX509Info(FirstDer(MatterTestCredentials::DacPem), dac) && dac.VendorId == 0xFFF1 &&
              dac.ProductId == 0x8000 && !dac.IsCa && dac.CommonName == "Matter Test DAC 0000",
          "the test DAC: vendor FFF1, product 8000, not a CA");
    CHECK(MatterCert::ParseX509Info(FirstDer(MatterTestCredentials::PaiPem), pai) && pai.IsCa && pai.PathLength == 0 &&
              pai.SubjectKeyId == dac.AuthorityKeyId,
          "the test PAI is a CA with path length 0 and the DAC's authority key id");
    CHECK(MatterCert::ParseX509Info(FirstDer(MatterTestCredentials::PaaPem), paa) && paa.SubjectKeyId == pai.AuthorityKeyId &&
              official.FindPaa(pai.AuthorityKeyId, pai.Issuer) && !official.FindPaa(pai.AuthorityKeyId, pai.Issuer)->Production,
          "the test PAI's root is in the built-in store, as a test root");
    CHECK(dac.NotAfter > dac.NotBefore && dac.NotBefore == 1624890223, "certificate times read (2021-06-28 14:23:43)");

    // A declaration the SDK made, read and checked here.
    MatterBytes content, signer, signature;
    const MatterBytes chipCd(std::begin(MatterTestCredentials::CdFff28001), std::end(MatterTestCredentials::CdFff28001));
    const MatterTrustAnchor* cdKey = official.FindCdSigner(kTestCdSignerKeyId);
    T::Element declaration;
    uint64_t vendor = 0;
    CHECK(MatterCert::ParseCmsSignedData(chipCd, content, signer, signature) && signer == kTestCdSignerKeyId && cdKey &&
              MatterCrypto::P256::Verify(cdKey->PublicKey, content, signature) && T::Decode(content, declaration) &&
              declaration.GetUInt(1, vendor) && vendor == 0xFFF2 && declaration.Find(2) &&
              declaration.Find(2)->Items.size() == 1 && declaration.Find(2)->Items[0].UInt == 0x8001,
          "the SDK's test declaration FFF2/8001: read, signed by the test key");
    MatterBytes again, againSigner, againSignature;
    const MatterBytes made = MatterCert::MakeCmsSignedData(content, kTestCdSignerKeyId, H(MatterTestCredentials::CdSigningKeyHex));
    CHECK(MatterCert::ParseCmsSignedData(made, again, againSigner, againSignature) && again == content &&
              MatterCrypto::P256::Verify(cdKey->PublicKey, again, againSignature),
          "a declaration made here reads back and checks out");
}

static void TestAttestation() {
    const MatterTrustStore& official = MatterTrustStore::Official();
    MatterAttestationResult result;
    std::string error;

    MatterAttestationInput in = MakeInput(0xFFF1, {0x8000}, 0);
    CHECK(MatterAttestation::Verify(in, official, result, error) && result.Level == MatterAttestationLevel::Development &&
              result.Authority == "Matter Test PAA" && result.VendorId == 0xFFF1 && result.ProductId == 0x8000,
          "a test device against the built-in lists: a test device of Matter Test PAA (" + result.Note + ")");

    MatterTrustStore certifiedStore;
    certifiedStore.AddPaa(FirstDer(MatterTestCredentials::PaaPem), true);
    certifiedStore.AddCdSigner(FirstDer(MatterTestCredentials::CdSignerPem), true);
    in = MakeInput(0xFFF1, {0x8000, 0x8001}, 2);
    CHECK(MatterAttestation::Verify(in, certifiedStore, result, error) && result.Level == MatterAttestationLevel::Certified &&
              result.Note.empty(),
          "with its root and declaration key trusted as production: certified");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    CHECK(MatterAttestation::Verify(in, certifiedStore, result, error) && result.Level == MatterAttestationLevel::Development,
          "a declaration for development and test only: a test device");

    MatterTrustStore empty;
    CHECK(MatterAttestation::Verify(in, empty, result, error) && result.Level == MatterAttestationLevel::UnknownMaker &&
              result.Note.find("not on the CSA's list") != std::string::npos,
          "a root on no list: commissioned, maker not confirmed (" + result.Note + ")");

    auto refused = [&](MatterAttestationInput input, const std::string& expect, const std::string& what) {
        std::string e;
        MatterAttestationResult r;
        const bool ok = MatterAttestation::Verify(input, official, r, e);
        CHECK(!ok && e.find(expect) != std::string::npos, what + " (" + e + ")");
    };
    in = MakeInput(0xFFF1, {0x8000}, 0);
    in.Nonce = MatterCrypto::RandomBytes(32);
    refused(in, "could not prove", "refused: the elements answer another nonce");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    in.Challenge = MatterCrypto::RandomBytes(16);
    refused(in, "could not prove", "refused: signed for another session");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    in.Pai = FirstDer(MatterTestCredentials::PaaPem);
    refused(in, "not signed by its product authority", "refused: the DAC is not from the PAI it presents");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    std::swap(in.Dac, in.Pai);
    refused(in, "not a device and an authority", "refused: the certificates in the wrong roles");
    in = MakeInput(0xFFF1, {0x8001}, 0);
    in.ProductId = 0x8001;
    refused(in, "another product than its certification declaration", "refused: the DAC's product is not declared");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    in.ProductId = 0x8001;
    refused(in, "for another product", "refused: the device says it is another product");
    in = MakeInput(0, {}, 0, MatterBytes(std::begin(MatterTestCredentials::CdFff28001),
                                         std::end(MatterTestCredentials::CdFff28001)));
    refused(in, "for another product", "refused: another vendor's declaration (the SDK's FFF2/8001)");
    in = MakeInput(0xFFF1, {0x8000}, 0);
    {
        // A declaration signed by another key under the test key's id.
        MatterBytes other, otherPublic;
        MatterCrypto::P256::GenerateKey(other, otherPublic);
        in = MakeInput(0, {}, 0,
                       MatterCert::MakeCmsSignedData(MatterAttestation::EncodeCertificationDeclaration(
                                                         0xFFF1, {0x8000}, 0x0100, "ZIG20142ZB330001-24", 2),
                                                     kTestCdSignerKeyId, other));
        refused(in, "not signed by the key it names", "refused: a forged declaration");
    }
}

// ===== THE HANDSHAKE =====

static MatterDeviceSimulator::Options DeviceOptions() {
    MatterDeviceSimulator::Options o;
    o.DacPem = MatterTestCredentials::DacPem;
    o.PaiPem = MatterTestCredentials::PaiPem;
    o.DacPrivateKey = H(MatterTestCredentials::DacPrivateKeyHex);
    o.CdSigningKey = H(MatterTestCredentials::CdSigningKeyHex);
    o.CdSignerKeyId = kTestCdSignerKeyId;
    return o;
}

struct Watch {
    std::mutex mutex;
    int onOffReports = 0;
    bool lastOnOff = false;
    std::map<uint64_t, bool> online;
};

static void Attach(MatterController& controller, Watch& watch) {
    controller.SetAttributeCallback([&watch](uint64_t, const MatterAttributeReport& r) {
        if (r.Path.Endpoint == 1 && r.Path.Cluster == MatterCluster::OnOff && r.Path.Attribute == 0) {
            std::lock_guard<std::mutex> lock(watch.mutex);
            ++watch.onOffReports;
            watch.lastOnOff = r.Data.Boolean;
        }
    });
    controller.SetNodeCallback([&watch](uint64_t node, bool online) {
        std::lock_guard<std::mutex> lock(watch.mutex);
        watch.online[node] = online;
    });
}

static void TestHandshake() {
    MatterDeviceSimulator device(DeviceOptions());
    std::string error;
    CHECK(device.Start(error), "the simulated light listens on 127.0.0.1:" + std::to_string(device.Port()));
    const MatterAddress address{"127.0.0.1", device.Port()};

    MatterBytes saved;
    std::mutex savedMutex;
    Watch watch;
    MatterController controller;
    Attach(controller, watch);
    CHECK(controller.Start({}, [&](const MatterBytes& s) { std::lock_guard<std::mutex> l(savedMutex); saved = s; }, error),
          "a controller starts with a new fabric");

    MatterSetupPayload code;
    code.Passcode = 20202021;
    code.Discriminator = 3840;
    MatterNodeRecord node;
    std::vector<std::string> steps;
    const auto started = Clock::now();
    const bool commissioned =
        controller.Commission(code, &address, 60, node, error, [&](const std::string& s) { steps.push_back(s); });
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
    CHECK(commissioned, "commissioned: PASE, attestation, CSR, NOC, CASE, CommissioningComplete (" +
                            std::to_string(ms) + " ms)" + (commissioned ? "" : ": " + error));
    if (!commissioned) return;
    CHECK(node.Attestation == MatterAttestationLevel::Development && node.AttestationAuthority == "Matter Test PAA",
          "its maker checked: a test device of Matter Test PAA");
    CHECK(node.VendorName == "UltraCanvas Test Vendor" && node.ProductName == "Simulated light" &&
              node.VendorId == 0xFFF1 && node.ProductId == 0x8000 && node.SerialNumber == "SIM-0001",
          "Basic Information read during commissioning");
    bool lightEndpoint = false;
    for (const auto& ep : node.Endpoints) {
        if (ep.Endpoint != 1) continue;
        for (uint32_t t : ep.DeviceTypes) lightEndpoint = lightEndpoint || t == MatterDeviceType::OnOffLight;
        bool onOff = false;
        for (uint32_t c : ep.Clusters) onOff = onOff || c == MatterCluster::OnOff;
        lightEndpoint = lightEndpoint && onOff;
    }
    CHECK(lightEndpoint, "endpoint 1 is an on/off light with the On/Off cluster");
    CHECK(device.FabricCount() == 1 && !device.CommissioningWindowOpen(),
          "the device holds one fabric and closed its commissioning window");
    CHECK(node.FabricIndex == 1, "the fabric index the device gave is kept");
    bool stepsSeen = false;
    for (const auto& s : steps) stepsSeen = stepsSeen || s.find("Not a certified product") != std::string::npos;
    CHECK(stepsSeen, "commissioning says it is not a certified product");

    // The subscription's priming report.
    T::Element value;
    CHECK(WaitFor([&] { return controller.GetAttribute(node.NodeId, 1, MatterCluster::OnOff, 0, value); }, 5000) &&
              value.ElementType == T::Type::Boolean && !value.Boolean,
          "subscribed: the light's state is known (off)");
    CHECK(WaitFor([&] { std::lock_guard<std::mutex> l(watch.mutex); return watch.online[node.NodeId]; }, 5000),
          "the node is online");

    // Commands and reports.
    const int before = [&] { std::lock_guard<std::mutex> l(watch.mutex); return watch.onOffReports; }();
    CHECK(controller.Invoke(node.NodeId, 1, MatterCluster::OnOff, 1, T::Struct(T::Anonymous), nullptr, error) &&
              device.IsOn(),
          "On: the light is on");
    CHECK(WaitFor([&] { std::lock_guard<std::mutex> l(watch.mutex); return watch.onOffReports > before && watch.lastOnOff; }, 5000),
          "its subscription reports it on");
    device.SetOn(false);
    CHECK(WaitFor([&] { std::lock_guard<std::mutex> l(watch.mutex); return !watch.lastOnOff; }, 5000) &&
              controller.GetAttribute(node.NodeId, 1, MatterCluster::OnOff, 0, value) && !value.Boolean,
          "switched off at the device: reported, and the cache follows");
    CHECK(!controller.Invoke(node.NodeId, 1, 0x0300, 0x06, T::Struct(T::Anonymous), nullptr, error) &&
              error.find("cluster") != std::string::npos,
          "a command to a cluster it does not have is refused (" + error + ")");
    CHECK(controller.Invoke(node.NodeId, 1, 0x0003, 0x00, T::Struct(T::Anonymous, {T::UInt(0, 5)}), nullptr, error),
          "Identify");

    // Write and read.
    CHECK(controller.Write(node.NodeId, 0, MatterCluster::BasicInformation, 5, T::Str(T::Anonymous, "Desk lamp"), error) &&
              device.NodeLabel() == "Desk lamp",
          "NodeLabel written");
    std::vector<MatterAttributeReport> read;
    MatterPath label;
    label.Endpoint = 0;
    label.Cluster = MatterCluster::BasicInformation;
    label.Attribute = 5;
    MatterPath missing = label;
    missing.Attribute = 0x77;
    CHECK(controller.Read(node.NodeId, {label, missing}, read, error) && read.size() == 2 &&
              read[0].Data.Text() == "Desk lamp" && read[1].StatusCode == 0x86,
          "read back, with a status for an attribute it does not have");
    CHECK(!controller.Write(node.NodeId, 1, MatterCluster::OnOff, 0, T::Boolean(T::Anonymous, true), error),
          "a read-only attribute is not written (" + error + ")");

    // Multi-admin: a second controller joins through an enhanced window.
    MatterSetupPayload shared;
    CHECK(controller.OpenCommissioningWindow(node.NodeId, 180, shared, error) && device.CommissioningWindowOpen(),
          "an enhanced commissioning window opens (timed command)");
    {
        Watch watch2;
        MatterController second;
        Attach(second, watch2);
        second.SetFabricLabel("Second admin");
        MatterNodeRecord node2;
        CHECK(second.Start({}, nullptr, error) && second.Commission(shared, &address, 60, node2, error),
              "a second controller commissions it with the window's code" + (error.empty() ? "" : ": " + error));
        CHECK(device.FabricCount() == 2 && node2.FabricIndex == 2, "the device holds two fabrics");
        T::Element roots, nocs;
        CHECK(WaitFor([&] { return second.GetAttribute(node2.NodeId, 0, MatterCluster::OperationalCredentials, 4, roots); },
                      5000) &&
                  roots.ElementType == T::Type::Array && roots.Items.size() == 2,
              "a list sent in chunks (the device's two trusted roots) arrives whole");
        CHECK(second.GetAttribute(node2.NodeId, 0, MatterCluster::OperationalCredentials, 0, nocs) &&
                  nocs.Items.size() == 1,
              "a fabric-scoped list (the NOCs) comes filtered: only the reader's own");
        CHECK(second.Invoke(node2.NodeId, 1, MatterCluster::OnOff, 2, T::Struct(T::Anonymous), nullptr, error) &&
                  device.IsOn(),
              "the second controller toggles it on");
        CHECK(WaitFor([&] { std::lock_guard<std::mutex> l(watch.mutex); return watch.lastOnOff; }, 5000),
              "the first controller hears of it through its own subscription");
        std::string removeError;
        CHECK(second.RemoveNode(node2.NodeId, false, removeError) && device.FabricCount() == 1 && second.Nodes().empty(),
              "the second controller leaves: its fabric is removed from the device");
        second.Stop();
    }

    // From the saved state: CASE again at the recorded address, no mDNS.
    controller.Stop();
    MatterBytes state;
    {
        std::lock_guard<std::mutex> l(savedMutex);
        state = saved;
    }
    Watch watch3;
    MatterController again;
    Attach(again, watch3);
    CHECK(!state.empty() && again.Start(state, nullptr, error) && again.Nodes().size() == 1 &&
              again.Nodes()[0].Attestation == MatterAttestationLevel::Development,
          "a controller restarts from the saved state, the attestation result with it");
    CHECK(WaitFor([&] { std::lock_guard<std::mutex> l(watch3.mutex); return watch3.online[node.NodeId]; }, 15000),
          "it reconnects (CASE) and subscribes again");
    CHECK(again.Invoke(node.NodeId, 1, MatterCluster::OnOff, 2, T::Struct(T::Anonymous), nullptr, error) && !device.IsOn(),
          "Toggle: the light is off");
    CHECK(again.RemoveNode(node.NodeId, false, error) && device.FabricCount() == 0 && again.Nodes().empty(),
          "removed: the device holds no fabric");
    again.Stop();
    device.Stop();
}

// Bindings and the fabrics on a device: a switch bound to a light (the
// light's access list and the switch's Binding list), and a second app's
// fabric listed and taken away.
static void TestBindingsAndFabrics() {
    MatterDeviceSimulator::Options switchOptions = DeviceOptions();
    switchOptions.OnOffClient = true;
    switchOptions.ProductName = "Simulated switch";
    switchOptions.SerialNumber = "SIM-0002";
    MatterDeviceSimulator light(DeviceOptions()), wallSwitch(switchOptions);
    std::string error;
    CHECK(light.Start(error) && wallSwitch.Start(error), "a light and a switch listen");
    const MatterAddress lightAddress{"127.0.0.1", light.Port()}, switchAddress{"127.0.0.1", wallSwitch.Port()};
    MatterController controller;
    CHECK(controller.Start({}, nullptr, error), "a controller starts");
    MatterSetupPayload code;
    code.Passcode = 20202021;
    code.Discriminator = 3840;
    MatterNodeRecord lightNode, switchNode;
    const bool both = controller.Commission(code, &lightAddress, 60, lightNode, error) &&
                      controller.Commission(code, &switchAddress, 60, switchNode, error);
    CHECK(both, "both commissioned" + (both ? std::string() : ": " + error));
    if (!both) return;
    const uint8_t fabric = lightNode.FabricIndex;
    const uint64_t me = controller.Fabric().NodeId;
    CHECK(light.AccessEntries(fabric) == 1 && light.Grants(fabric, me, 5, 0, MatterCluster::AccessControl),
          "commissioning made this controller the light's administrator");

    CHECK(controller.Bind(switchNode.NodeId, 1, lightNode.NodeId, 1, {MatterCluster::OnOff}, error),
          "Bind: the switch to the light" + (error.empty() ? "" : ": " + error));
    CHECK(light.Grants(fabric, switchNode.NodeId, 3, 1, MatterCluster::OnOff) &&
              !light.Grants(fabric, switchNode.NodeId, 3, 1, MatterCluster::LevelControl) &&
              !light.Grants(fabric, switchNode.NodeId, 5, 0, MatterCluster::AccessControl),
          "the light lets the switch operate On/Off on endpoint 1, and nothing more");
    CHECK(light.AccessEntries(fabric) == 2 && light.Grants(fabric, me, 5, 0, MatterCluster::AccessControl),
          "the administrator entry is kept");
    auto targets = wallSwitch.BindingTargets();
    CHECK(targets.size() == 1 && std::get<0>(targets[0]) == lightNode.NodeId && std::get<1>(targets[0]) == 1 &&
              std::get<2>(targets[0]) == MatterCluster::OnOff,
          "the switch's Binding list names the light's On/Off");
    CHECK(controller.Invoke(lightNode.NodeId, 1, MatterCluster::OnOff, 1, T::Struct(T::Anonymous), nullptr, error) &&
              light.IsOn(),
          "the controller still operates the light");
    T::Element cached;
    CHECK(WaitFor([&] {
              return controller.GetAttribute(switchNode.NodeId, 1, MatterCluster::Binding, 0, cached) &&
                     MatterController::ParseBindings(cached).size() == 1;
          }, 5000),
          "the switch's subscription reports its binding");
    CHECK(controller.Bind(switchNode.NodeId, 1, lightNode.NodeId, 1, {MatterCluster::OnOff}, error) &&
              light.AccessEntries(fabric) == 2 && wallSwitch.BindingTargets().size() == 1,
          "binding again replaces what was bound");
    CHECK(!controller.Bind(lightNode.NodeId, 1, switchNode.NodeId, 1, {MatterCluster::OnOff}, error) &&
              wallSwitch.AccessEntries(fabric) == 1,
          "the light has no Binding cluster: refused, and the switch's access entry taken back (" + error + ")");
    CHECK(controller.Unbind(switchNode.NodeId, 1, lightNode.NodeId, 1, error) && light.AccessEntries(fabric) == 1 &&
              wallSwitch.BindingTargets().empty() && !light.Grants(fabric, switchNode.NodeId, 3, 1, MatterCluster::OnOff),
          "Unbind: the binding and the access entry are gone");
    CHECK(!controller.Unbind(switchNode.NodeId, 1, lightNode.NodeId, 1, error) && error == "they are not bound",
          "unbinding again: they are not bound");

    // A second app shares the light; this one lists it and takes it away.
    MatterSetupPayload shared;
    CHECK(controller.OpenCommissioningWindow(lightNode.NodeId, 180, shared, error), "a commissioning window opens");
    MatterController other;
    other.SetFabricLabel("Other app");
    MatterNodeRecord otherNode;
    CHECK(other.Start({}, nullptr, error) && other.Commission(shared, &lightAddress, 60, otherNode, error),
          "another app adds the light" + (error.empty() ? "" : ": " + error));
    std::vector<MatterFabricDescriptor> fabrics;
    CHECK(controller.ReadFabrics(lightNode.NodeId, fabrics, error) && fabrics.size() == 2 &&
              fabrics[0].FabricIndex == fabric && fabrics[1].FabricIndex == otherNode.FabricIndex &&
              fabrics[1].Label == "Other app" && fabrics[0].NodeId == lightNode.NodeId,
          "ReadFabrics: both apps, unfiltered");
    T::Element own;
    CHECK(controller.GetAttribute(lightNode.NodeId, 0, MatterCluster::OperationalCredentials, 1, own) &&
              own.Items.size() == 1,
          "the cached Fabrics list stays the filtered one");
    CHECK(!controller.RemoveFabricFromNode(lightNode.NodeId, fabric, error) && light.FabricCount() == 2,
          "this controller's own fabric is refused (" + error + ")");
    CHECK(controller.RemoveFabricFromNode(lightNode.NodeId, otherNode.FabricIndex, error) && light.FabricCount() == 1 &&
              light.AccessEntries(otherNode.FabricIndex) == 0,
          "the other app's fabric is removed, its access entries with it");
    CHECK(!other.Invoke(otherNode.NodeId, 1, MatterCluster::OnOff, 2, T::Struct(T::Anonymous), nullptr, error),
          "and the other app can no longer control the light (" + error + ")");
    other.Stop();

    // A real device does not protect its administrator: an access list
    // written without it locks this controller out.
    CHECK(controller.Write(lightNode.NodeId, 0, MatterCluster::AccessControl, 0,
                           T::Array(T::Anonymous, {T::Struct(T::Anonymous, {T::UInt(1, 3), T::UInt(2, 2),
                                                                            T::Array(3, {T::UInt(T::Anonymous, 0x1234)}),
                                                                            T::Null(4)})}),
                           error) &&
              !controller.Invoke(lightNode.NodeId, 1, MatterCluster::OnOff, 2, T::Struct(T::Anonymous), nullptr, error),
          "an access list without the administrator locks the controller out, as Bind takes care it never does");
    controller.RemoveNode(lightNode.NodeId, true, error);
    controller.RemoveNode(switchNode.NodeId, false, error);
    controller.Stop();
    light.Stop();
    wallSwitch.Stop();
}

static void TestRefusals() {
    std::string error;
    {
        MatterDeviceSimulator device(DeviceOptions());
        device.Start(error);
        const MatterAddress address{"127.0.0.1", device.Port()};
        MatterController controller;
        controller.Start({}, nullptr, error);
        MatterSetupPayload code;
        code.Passcode = 20202022;
        code.Discriminator = 3840;
        MatterNodeRecord node;
        CHECK(!controller.Commission(code, &address, 30, node, error) &&
                  error == "the setup code is not this device's" && device.FabricCount() == 0,
              "a wrong setup code is refused (" + error + ")");

        code.Passcode = 20202021;
        controller.SetMinimumAttestation(MatterAttestationLevel::Certified);
        CHECK(!controller.Commission(code, &address, 30, node, error) &&
                  error.find("maker could not be confirmed") != std::string::npos && device.FabricCount() == 0,
              "a test device is refused where only certified products are allowed (" + error + ")");
        controller.Stop();
    }
    {
        // The same device, its root and declaration key trusted as production
        // and its declaration an official one: certified.
        MatterDeviceSimulator::Options options = DeviceOptions();
        options.CertificationType = 2;
        MatterDeviceSimulator device(options);
        device.Start(error);
        const MatterAddress address{"127.0.0.1", device.Port()};
        MatterTrustStore store;
        store.AddPaa(FirstDer(MatterTestCredentials::PaaPem), true);
        store.AddCdSigner(FirstDer(MatterTestCredentials::CdSignerPem), true);
        MatterController controller;
        controller.SetTrustStore(&store);
        controller.SetMinimumAttestation(MatterAttestationLevel::Certified);
        controller.Start({}, nullptr, error);
        MatterSetupPayload code;
        code.Passcode = 20202021;
        code.Discriminator = 3840;
        MatterNodeRecord node;
        CHECK(controller.Commission(code, &address, 30, node, error) &&
                  node.Attestation == MatterAttestationLevel::Certified,
              "with a store that trusts its root: commissioned as certified" + (error.empty() ? "" : ": " + error));
        controller.Stop();
    }
    {
        // A device whose declaration names another product.
        MatterDeviceSimulator::Options options = DeviceOptions();
        options.CdProductIds = {0x8001};
        MatterDeviceSimulator device(options);
        device.Start(error);
        const MatterAddress address{"127.0.0.1", device.Port()};
        MatterController controller;
        controller.Start({}, nullptr, error);
        MatterSetupPayload code;
        code.Passcode = 20202021;
        code.Discriminator = 3840;
        MatterNodeRecord node;
        CHECK(!controller.Commission(code, &address, 30, node, error) && device.FabricCount() == 0,
              "a device whose declaration is for another product is not commissioned (" + error + ")");
        controller.Stop();
    }
}

int main() {
    TestTrustStore();
    TestAttestation();
    TestHandshake();
    TestBindingsAndFabrics();
    TestRefusals();
    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
