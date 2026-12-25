// Tests/UltraIM/DirectDeviceTests.cpp
// ChatCube Direct on several devices, the first step (DirectDevices.h,
// DirectOwnDevices.cpp): every device has a key of its own, and which
// devices belong to an ID is a list the ID signs. What must hold: nobody but
// the ID adds a device - not the relay, not another ID, not a device - a
// device that was taken out stays out, a list is only ever continued, and
// each ChatCube begins its ID's list and keeps it in step with the relay's.
// Version: 0.2.0 - everything is a device's: the ID's key alone signs nobody in; a device the relay made up -
//                  in a list, or shown to a stranger as the main device - gets no copy
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"

#include "DirectDevices.h"
#include "DirectRatchet.h"
#include "DirectShared.h"

#include <initializer_list>
#include <utility>

namespace {

using UltraCanvas::JSONValue;

constexpr int64_t kNow = 1'800'000'000'000;

Identity NewKey() {
    Identity key;
    std::string error;
    CHECK(CreateIdentity(key, error));
    return key;
}

// An ID and its list, as one device follows it.
struct Owner {
    Identity id = NewKey();
    DeviceListState state;
    std::vector<DeviceEntry> entries;
    std::string error;

    bool Take(const DeviceEntry& entry) {
        if (!ApplyDeviceEntry(id.userId, id.signPublic, entry, state, error)) return false;
        entries.push_back(entry);
        return true;
    }
    DeviceEntry Entry(const std::string& action, const Identity& device) {
        DeviceEntry entry;
        CHECK(MakeDeviceEntry(id, state, action, device.signPublic, kNow, entry));
        return entry;
    }
    DeviceEntry Removal(const Identity& device, bool erase = false) {
        DeviceEntry entry;
        CHECK(MakeDeviceRemoval(id, state, DeviceIdFor(device.signPublic), erase, kNow, entry));
        return entry;
    }
    DeviceEntry Leave(const Identity& device) {
        DeviceEntry entry;
        CHECK(MakeDeviceLeave(device, id.userId, state, kNow, entry));
        return entry;
    }
    // The same ID, its list as far as this one's: another device's view of
    // it - or somebody who took the ID's key.
    void Become(const Owner& other) {
        std::string ignored;
        CHECK(IdentityFromSecret(other.id.signSecret, id, ignored));
        state = other.state;
        entries = other.entries;
    }
    bool Main(const Identity& device) { return Take(Entry("main", device)); }
    bool Add(const Identity& device) { return Take(Entry("add", device)); }
    // Whether `entry` is refused, for the reason given, and the list untouched.
    bool Refuses(const DeviceEntry& entry, const std::string& why) {
        const DeviceListState before = state;
        const bool refused = !ApplyDeviceEntry(id.userId, id.signPublic, entry, state, error);
        const bool untouched = state.seq == before.seq && state.head == before.head &&
                               state.devices.size() == before.devices.size() &&
                               state.removed.size() == before.removed.size() && state.mainDevice == before.mainDevice;
        if (refused && error.find(why) == std::string::npos)
            std::fprintf(stderr, "  refused with \"%s\", not \"%s\"\n", error.c_str(), why.c_str());
        return refused && untouched && error.find(why) != std::string::npos;
    }
};

std::string IdOf(const Identity& device) { return DeviceIdFor(device.signPublic); }

// The entry signed again by `signer`, as if they had written it.
DeviceEntry SignedBy(DeviceEntry entry, const Identity& signer, const std::string& userId) {
    entry.signature = Sign(signer, entry.Statement(userId));
    return entry;
}

// ============================================================================
// THE RULES
// ============================================================================

void TestKeysAndIds() {
    const Identity device = NewKey();
    CHECK(IdOf(device).size() == 16 && IdOf(device) == UserIdFor(device.signPublic).substr(0, 16));
    CHECK(DeviceIdFor({}).empty() && DeviceIdFor(std::vector<uint8_t>(31, 1)).empty());
    CHECK(IdOf(device) != IdOf(NewKey()));

    // A certificate is the ID's word for one key, for one ID.
    const Identity id = NewKey(), other = NewKey();
    const std::string cert = MakeDeviceCert(id, device.signPublic);
    CHECK(!cert.empty() && VerifyDeviceCert(id.signPublic, id.userId, device.signPublic, cert));
    CHECK(!VerifyDeviceCert(id.signPublic, id.userId, other.signPublic, cert));         // another key
    CHECK(!VerifyDeviceCert(other.signPublic, other.userId, device.signPublic, cert));  // another ID's list
    CHECK(!VerifyDeviceCert(other.signPublic, id.userId, device.signPublic, cert));     // a key that is not the ID's
    // Somebody signs "this device is that ID's" with a key of their own: it
    // verifies under their key, and says nothing, because the key is not the ID's.
    const std::string theirs = Sign(other, DeviceCertMessage(id.userId, Base64(device.signPublic)));
    CHECK(Verify(other.signPublic, DeviceCertMessage(id.userId, Base64(device.signPublic)), theirs));
    CHECK(!VerifyDeviceCert(other.signPublic, id.userId, device.signPublic, theirs));
    CHECK(!VerifyDeviceCert(id.signPublic, id.userId, device.signPublic, ""));
    CHECK(!VerifyDeviceCert(id.signPublic, id.userId, device.signPublic, MakeDeviceCert(other, device.signPublic)));
    CHECK(MakeDeviceCert(Identity(), device.signPublic).empty());
}

void TestListBeginsAndGrows() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey(), laptop = NewKey();
    CHECK(owner.Main(desk));
    CHECK(owner.state.seq == 1 && owner.state.mainDevice == IdOf(desk) && owner.state.devices.size() == 1);
    CHECK(owner.state.head.size() == 64 && owner.state.removed.empty() && owner.state.Linked().empty());
    const std::string first = owner.state.head;
    CHECK(owner.Add(phone) && owner.Add(laptop));
    CHECK(owner.state.seq == 3 && owner.state.head != first && owner.state.mainDevice == IdOf(desk));
    CHECK(owner.state.Linked() == std::vector<std::string>({IdOf(phone), IdOf(laptop)}));
    CHECK(owner.state.Has(IdOf(phone)) && owner.state.KeyOf(IdOf(phone)) == phone.signPublic);
    CHECK(!owner.state.Has(IdOf(NewKey())) && owner.state.KeyOf("0000000000000000").empty());

    // An entry as it travels, and a list as the device keeps it.
    const DeviceEntry back = DeviceEntry::FromJson(owner.entries[1].ToJson());
    CHECK(back.Hash(owner.id.userId) == owner.entries[1].Hash(owner.id.userId) && back.cert == owner.entries[1].cert);
    const DeviceListState kept = DeviceListState::FromJson(owner.state.ToJson());
    CHECK(kept.seq == 3 && kept.head == owner.state.head && kept.mainDevice == IdOf(desk) &&
          kept.Linked() == owner.state.Linked() && kept.KeyOf(IdOf(laptop)) == laptop.signPublic);
}

void TestNothingBeforeTheMainDevice() {
    const Identity phone = NewKey();
    Owner owner;
    CHECK(owner.Refuses(owner.Entry("add", phone), "no beginning"));
    CHECK(owner.Refuses(owner.Removal(phone), "no beginning"));
    CHECK(owner.Refuses(owner.Leave(phone), "no beginning"));
}

void TestAnEntryFollowsTheLastOne() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey();
    CHECK(owner.Main(desk));
    const DeviceEntry second = owner.Entry("add", phone);
    CHECK(owner.Take(second));
    CHECK(owner.Refuses(second, "does not follow"));                    // said twice
    DeviceListState empty;
    std::string error;
    CHECK(!ApplyDeviceEntry(owner.id.userId, owner.id.signPublic, second, empty, error) && empty.seq == 0);
    DeviceEntry elsewhere = owner.Entry("add", NewKey());
    elsewhere.prev = std::string(64, '0');
    CHECK(owner.Refuses(SignedBy(elsewhere, owner.id, owner.id.userId), "does not follow"));
}

void TestOnlyTheIdAddsADevice() {
    Owner owner, thief;
    const Identity desk = NewKey(), phone = NewKey();
    CHECK(owner.Main(desk));
    const DeviceEntry honest = owner.Entry("add", phone);
    // Signed by another ID's key, by the device itself, by the main device.
    for (const Identity* signer : std::initializer_list<const Identity*>{&thief.id, &phone, &desk})
        CHECK(owner.Refuses(SignedBy(honest, *signer, owner.id.userId), "signature does not hold"));
    // Another ID's entry, whole: its certificate is not this ID's.
    thief.state = owner.state;
    CHECK(owner.Refuses(thief.Entry("add", phone), "certificate does not hold"));
    // This ID's entry in another ID's list; a key that is not the list's ID's.
    DeviceListState theirs = owner.state;
    std::string error;
    CHECK(!ApplyDeviceEntry(thief.id.userId, thief.id.signPublic, honest, theirs, error));
    CHECK(!ApplyDeviceEntry(owner.id.userId, thief.id.signPublic, honest, theirs, error) &&
          error == "the key is not the ID's");
    CHECK(theirs.seq == 1);
    // And only the ID makes a device the main one: not the device that wants to be it.
    CHECK(owner.Add(phone));
    CHECK(owner.Refuses(SignedBy(owner.Entry("main", phone), phone, owner.id.userId), "signature does not hold"));
}

void TestWhatAnEntrySaysCannotBeChanged() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey(), other = NewKey();
    CHECK(owner.Main(desk));
    const DeviceEntry entry = owner.Entry("add", phone);
    DeviceEntry changed = entry;
    changed.atMs += 1;
    CHECK(owner.Refuses(changed, "signature does not hold"));
    changed = entry;
    changed.action = "main";
    CHECK(owner.Refuses(changed, "signature does not hold"));
    changed = entry;
    changed.note = "erase";
    CHECK(owner.Refuses(changed, "more than it may"));
    // Another device's key under this entry's signature, with a certificate of its own.
    changed = entry;
    changed.device = IdOf(other);
    changed.key = Base64(other.signPublic);
    changed.cert = MakeDeviceCert(owner.id, other.signPublic);
    CHECK(owner.Refuses(changed, "signature does not hold"));
    // A key that is not the named device's; no certificate; one for another key.
    changed = entry;
    changed.key = Base64(other.signPublic);
    CHECK(owner.Refuses(changed, "not the device's"));
    changed = entry;
    changed.cert.clear();
    CHECK(owner.Refuses(changed, "certificate does not hold"));
    changed.cert = MakeDeviceCert(owner.id, other.signPublic);
    CHECK(owner.Refuses(changed, "certificate does not hold"));
    // A key spelt another way - the same bytes, the spare bits of the last
    // character set - signed and certified as it is spelt: everything about
    // it holds but the spelling, and the relay refuses it as this does.
    changed = entry;
    const std::string alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    CHECK(changed.key.size() == 44 && changed.key[43] == '=' && changed.key[42] != '=');
    changed.key[42] = alphabet[alphabet.find(changed.key[42]) | 1];
    CHECK(changed.key != entry.key && FromBase64(changed.key) == phone.signPublic);
    changed.cert = Sign(owner.id, DeviceCertMessage(owner.id.userId, changed.key));
    CHECK(owner.Refuses(SignedBy(changed, owner.id, owner.id.userId), "no usable key"));
    changed.key = Base64({1, 2, 3});
    CHECK(owner.Refuses(changed, "no usable key"));
    // What is signed names the ID: an entry, its hash and a certificate say
    // nothing for another one.
    const std::string a(32, 'a'), b(32, 'b');
    CHECK(entry.Statement(a) != entry.Statement(b) && entry.Hash(a) != entry.Hash(b));
    CHECK(DeviceCertMessage(a, entry.key) != DeviceCertMessage(b, entry.key));
    changed = entry;
    changed.device = "MAIN";
    CHECK(owner.Refuses(changed, "names no device"));
    changed = entry;
    changed.action = "promote";
    CHECK(owner.Refuses(SignedBy(changed, owner.id, owner.id.userId), "nothing known"));
    // Untouched, it holds.
    CHECK(owner.Take(entry));
}

void TestADeviceIsListedOnce() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey();
    CHECK(owner.Main(desk) && owner.Add(phone));
    CHECK(owner.Refuses(owner.Entry("add", phone), "on the list already"));
    CHECK(owner.Refuses(owner.Entry("add", desk), "on the list already"));
    CHECK(owner.Refuses(owner.Entry("main", desk), "main device already"));
}

void TestARemovedDeviceStaysOut() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey();
    CHECK(owner.Main(desk) && owner.Add(phone));
    // Not the device's own doing under that name, nor the main device's.
    for (const Identity* signer : std::initializer_list<const Identity*>{&phone, &desk})
        CHECK(owner.Refuses(SignedBy(owner.Removal(phone), *signer, owner.id.userId), "signature does not hold"));
    DeviceEntry odd = owner.Removal(phone);
    odd.note = "burn";
    CHECK(owner.Refuses(SignedBy(odd, owner.id, owner.id.userId), "more than it may"));
    const DeviceEntry removal = owner.Removal(phone, true);
    CHECK(removal.note == "erase" && owner.Take(removal));
    CHECK(owner.state.devices.size() == 1 && owner.state.WasRemoved(IdOf(phone)) && !owner.state.Has(IdOf(phone)));
    CHECK(owner.Refuses(owner.Entry("add", phone), "stays out"));
    CHECK(owner.Refuses(owner.Entry("main", phone), "stays out"));
    CHECK(owner.Refuses(owner.Removal(phone), "not on the list"));
}

void TestADeviceSignsItselfOut() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey(), laptop = NewKey();
    CHECK(owner.Main(desk) && owner.Add(phone) && owner.Add(laptop));
    // A device cannot sign another one out, and the ID's key is not the device's.
    const DeviceEntry leave = owner.Leave(phone);
    for (const Identity* signer : std::initializer_list<const Identity*>{&laptop, &owner.id, &desk})
        CHECK(owner.Refuses(SignedBy(leave, *signer, owner.id.userId), "signature does not hold"));
    DeviceEntry odd = leave;
    odd.note = "erase";
    CHECK(owner.Refuses(SignedBy(odd, phone, owner.id.userId), "more than it may"));
    CHECK(owner.Take(leave));
    CHECK(owner.state.Linked() == std::vector<std::string>({IdOf(laptop)}) && owner.state.WasRemoved(IdOf(phone)));
    CHECK(owner.Refuses(owner.Entry("add", phone), "stays out"));
}

void TestTheMainDeviceIsReplacedNotRemoved() {
    const Identity desk = NewKey(), phone = NewKey(), fresh = NewKey();
    Owner owner;
    CHECK(owner.Main(desk) && owner.Add(phone));
    CHECK(owner.Refuses(owner.Removal(desk), "replaced, not taken out"));
    CHECK(owner.Refuses(owner.Leave(desk), "replaced, not taken out"));

    // A linked device becomes the main one and keeps its key; the old one is out.
    Owner promoted;
    promoted.Become(owner);
    CHECK(promoted.Main(phone));
    CHECK(promoted.state.mainDevice == IdOf(phone) && promoted.state.devices.size() == 1 &&
          promoted.state.KeyOf(IdOf(phone)) == phone.signPublic && promoted.state.WasRemoved(IdOf(desk)));

    // A new computer becomes the main one; the linked device stays.
    CHECK(owner.Main(fresh));
    CHECK(owner.state.mainDevice == IdOf(fresh) && owner.state.Linked() == std::vector<std::string>({IdOf(phone)}) &&
          owner.state.WasRemoved(IdOf(desk)));
    // The replaced one does not come back, as main or as anything.
    CHECK(owner.Refuses(owner.Entry("main", desk), "stays out"));
    CHECK(owner.Refuses(owner.Entry("add", desk), "stays out"));
}

void TestAListHoldsOnlySoMany() {
    Owner owner;
    CHECK(owner.Main(NewKey()));
    for (size_t i = 1; i < kMaxListedDevices; ++i) CHECK(owner.Add(NewKey()));
    CHECK(owner.state.devices.size() == kMaxListedDevices);
    CHECK(owner.Refuses(owner.Entry("add", NewKey()), "full"));
}

// What a relay shows of a list, against what a device holds of it.
void TestAListIsOnlyEverContinued() {
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey(), laptop = NewKey();
    CHECK(owner.Main(desk) && owner.Add(phone) && owner.Add(laptop));
    const std::string& user = owner.id.userId;
    std::string error;

    // From nothing: the whole list; shown again: nothing new.
    DeviceListState held;
    CHECK(FollowDeviceList(user, owner.id.signPublic, owner.entries, held, error) == DeviceListStep::Followed);
    CHECK(held.seq == 3 && held.head == owner.state.head);
    CHECK(FollowDeviceList(user, owner.id.signPublic, owner.entries, held, error) == DeviceListStep::Same);
    CHECK(FollowDeviceList(user, owner.id.signPublic, {}, held, error) == DeviceListStep::Same);

    // Behind by two: only the new ones are looked at.
    DeviceListState behind;
    CHECK(FollowDeviceList(user, owner.id.signPublic, {owner.entries[0]}, behind, error) == DeviceListStep::Followed);
    CHECK(FollowDeviceList(user, owner.id.signPublic, owner.entries, behind, error) == DeviceListStep::Followed &&
          behind.head == owner.state.head);

    // Somebody with the ID's key writes another second entry: a device that
    // holds the real one is not moved by it.
    Owner forger;
    forger.Become(owner);
    forger.state = DeviceListState();
    forger.entries.clear();
    CHECK(forger.Take(owner.entries[0]));
    const Identity theirs = NewKey();
    CHECK(forger.Add(theirs) && forger.Add(laptop));
    DeviceListState two;
    CHECK(FollowDeviceList(user, owner.id.signPublic, {owner.entries[0], owner.entries[1]}, two, error) ==
          DeviceListStep::Followed);
    const std::string before = two.head;
    CHECK(FollowDeviceList(user, owner.id.signPublic, forger.entries, two, error) == DeviceListStep::Forked);
    CHECK(two.seq == 2 && two.head == before && !two.Has(IdOf(theirs)));

    // An entry left out in between, and one nobody signed.
    DeviceListState gap;
    CHECK(FollowDeviceList(user, owner.id.signPublic, {owner.entries[0], owner.entries[2]}, gap, error) ==
          DeviceListStep::Refused);
    CHECK(gap.seq == 1);
    DeviceEntry invented = owner.Entry("add", theirs);
    invented.signature = Base64(std::vector<uint8_t>(64, 7));
    std::vector<DeviceEntry> shown = owner.entries;
    shown.push_back(invented);
    DeviceListState honest = held;
    CHECK(FollowDeviceList(user, owner.id.signPublic, shown, honest, error) == DeviceListStep::Refused);
    CHECK(honest.seq == 3 && !honest.Has(IdOf(theirs)));
}

#if !defined(_WIN32)
// ============================================================================
// WITH A RELAY
// ============================================================================

fs::path HomeOf(const fs::path& base, const std::string& name) { return base / name / name; }

// What the relay keeps of someone's list, read from its own database.
std::string RelayText(const fs::path& base, const std::string& query) {
    return SqlText(base / "relay.sqlite3", query);
}

std::string RelayHead(const fs::path& base, const std::string& user) {
    return RelayText(base, "SELECT device_head AS x FROM users WHERE user_id='" + user + "'");
}

std::string RelayCount(const fs::path& base, const std::string& user) {
    return RelayText(base, "SELECT COUNT(*) AS x FROM device_log WHERE user_id='" + user + "'");
}

bool ListSettled(Person& p, int64_t seq) {
    return WaitUntil([&]() { return p.provider->GetOwnDevices().seq == seq; });
}

// A ChatCube started on the folder `base`/`name` - again, when it ran
// already: with the relay, or ("") with none; `create` makes the ID.
// `why`: what it said when it did not sign in - which then is no surprise.
bool Start(Person& p, const std::string& name, const fs::path& base, const std::string& relayUrl,
           bool create = false, std::string* why = nullptr) {
    if (p.provider) p.provider->Shutdown();
    p.provider = std::make_unique<DirectProvider>(name);
    p.provider->SetTimings(Quick());
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / name);
    if (!p.provider->Initialize(config, p.events.Sink())) return false;
    UltraIMCredentials login;
    login.loginType = UltraIMLoginType::KeyPair;
    login.server = relayUrl;
    login.displayName = name;
    login.createAccount = create;
    UltraIMResult r;
    const bool answered = WaitResult([&](UltraIMResultCallback cb) { p.provider->SignIn(login, cb); }, r);
    p.id = p.provider->GetLocalUserId();
    if (why) *why = r.message;
    else if (!answered || !r) std::fprintf(stderr, "  %s did not start: %s\n", name.c_str(), r.message.c_str());
    return answered && r && p.id.size() == 32;
}

UltraVault::DeviceKeyVault VaultOf(const fs::path& home, const std::string& name) {
    return UltraVault::DeviceKeyVault(UltraCanvas::PathToUtf8(home),
                                      {"direct.vault", "com.cloverleaf.chatcube." + name + "."});
}

// The ID's key, as its vault keeps it.
Identity IdentityOf(const fs::path& home, const std::string& name) {
    std::string secret, error;
    VaultOf(home, name).Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("identity", secret); });
    const std::vector<uint8_t> bytes = FromBase64(secret);
    Identity id;
    CHECK(IdentityFromSecret(UltraCryptSecureBuffer(bytes.data(), bytes.size()), id, error));
    return id;
}

// The owner's device list as a ChatCube that is not running keeps it in its
// record: the entries, as they were signed.
std::vector<DeviceEntry> KeptList(const fs::path& home, const std::string& name) {
    std::vector<DeviceEntry> out;
    Store store;
    std::string error;
    CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), name, error, KeyOfStore(home, name)));
    UltraCanvas::JSONParseResult parsed;
    const JSONValue kept = UltraCanvas::JSON::Parse(store.GetSetting("own_devices"), &parsed);
    for (const auto& entry : kept["entries"].GetElements()) out.push_back(DeviceEntry::FromJson(entry));
    store.Close();
    return out;
}

void KeepList(const fs::path& home, const std::string& name, const std::vector<DeviceEntry>& entries) {
    JSONValue list = JSONValue::MakeArray();
    for (const DeviceEntry& entry : entries) list.Append(entry.ToJson());
    JSONValue kept = JSONValue::MakeObject();
    kept.Set("entries", list);
    Store store;
    std::string error;
    CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), name, error, KeyOfStore(home, name)));
    store.SetSetting("own_devices", UltraCanvas::JSON::Serialize(kept));
    store.Close();
}

// The ID's key, and nothing else, carried to another computer: what a
// recovery leaves there.
bool CarryIdentity(const fs::path& from, const fs::path& to, const std::string& name) {
    std::string secret;
    VaultOf(from, name).Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("identity", secret); });
    std::error_code ec;
    fs::create_directories(to, ec);
    bool stored = false;
    VaultOf(to, name).Use([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("identity", secret); });
    return !secret.empty() && stored;
}

// Every ChatCube begins its ID's list, with itself as the main device, and
// the relay has the same one.
void TestTheListBeginsAtSignIn(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a ChatCube begins its ID's device list\n");
    Person alice;
    CHECK(alice.Join("DevAlice", relayUrl, base, Quick()));
    CHECK(ListSettled(alice, 1));
    const std::string device = alice.provider->GetDeviceId();
    const DeviceListState mine = alice.provider->GetOwnDevices();
    CHECK(device.size() == 16 && mine.mainDevice == device && mine.devices.size() == 1 && mine.Linked().empty());
    // This device's key is not the ID's.
    CHECK(mine.KeyOf(device).size() == 32 && UserIdFor(mine.KeyOf(device)) != alice.id);
    // The relay took it: the same entry, by the same rules, hashed the same way.
    CHECK(WaitUntil([&]() { return RelayHead(base, alice.id) == mine.head; }));
    CHECK(RelayCount(base, alice.id) == "1");
    CHECK(RelayText(base, "SELECT device AS x FROM devices WHERE main=1 AND user_id='" + alice.id + "'") == device);

    // Started again: the same device, the same list - nothing is written twice.
    CHECK(Start(alice, "DevAlice", base, relayUrl));
    CHECK(alice.provider->GetDeviceId() == device);
    CHECK(ListSettled(alice, 1) && alice.provider->GetOwnDevices().head == mine.head);
    Nap(500);
    CHECK(RelayCount(base, alice.id) == "1" && RelayHead(base, alice.id) == mine.head);
    alice.provider->Shutdown();
}

// The ID's key comes to another computer - copied there, with no recovery its
// owner approved. That computer has a device key of its own, which is not on
// the ID's list: it does not sign in, and the list stays as it is. Having the
// ID's key is not enough to be one of the ID's devices.
void TestTheIdsKeyAloneSignsNobodyIn(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the ID's key on another computer signs nobody in\n");
    Person first;
    CHECK(first.Join("DevBob", relayUrl, base, Quick()));
    CHECK(ListSettled(first, 1));
    const DeviceListState list = first.provider->GetOwnDevices();
    const std::string firstDevice = first.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return RelayHead(base, first.id) == list.head; }));
    first.provider->Shutdown();

    const fs::path elsewhere = base / "elsewhere";
    CHECK(CarryIdentity(HomeOf(base, "DevBob"), HomeOf(elsewhere, "DevBob"), "DevBob"));
    Person second;
    std::string why;
    CHECK(!Start(second, "DevBob", elsewhere, relayUrl, false, &why));
    CHECK(second.id == first.id && second.provider->GetDeviceId() != firstDevice);
    CHECK(why.find("main device is another computer") != std::string::npos);
    CHECK(second.provider->GetConnectionState() != UltraIMConnectionState::Connected);
    CHECK(RelayCount(base, first.id) == "1" && RelayHead(base, first.id) == list.head);
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM sessions WHERE user_id='" + first.id + "' AND device<>'" +
                              firstDevice + "'") == "0");
    second.provider->Shutdown();

    // Nor does a list it began on its own, with no relay in reach, change
    // that: the relay has the ID's list, and this device is not on it.
    const fs::path offline = base / "offline";
    CHECK(CarryIdentity(HomeOf(base, "DevBob"), HomeOf(offline, "DevBob"), "DevBob"));
    Person third;
    CHECK(Start(third, "DevBob", offline, ""));
    const DeviceListState own = third.provider->GetOwnDevices();
    CHECK(own.seq == 1 && own.mainDevice == third.provider->GetDeviceId() && own.head != list.head);
    CHECK(!Start(third, "DevBob", offline, relayUrl, false, &why));
    CHECK(why.find("main device is another computer") != std::string::npos);
    CHECK(RelayCount(base, first.id) == "1" && RelayHead(base, first.id) == list.head);
    third.provider->Shutdown();

    // The first computer is the ID's device as before.
    CHECK(Start(first, "DevBob", base, relayUrl));
    CHECK(first.provider->GetDeviceId() == firstDevice && first.provider->GetOwnDevices().head == list.head);
    first.provider->Shutdown();
}

// A ChatCube that began on the local network alone has a list already when
// it first meets a relay: the relay gets that one - its first entry with
// nobody signed in, for nobody could be.
void TestAListBegunWithNoRelayGoesThere(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a list begun with no relay goes to the relay\n");
    Person carol;
    CHECK(Start(carol, "DevCarol", base, "", true));
    const DeviceListState begun = carol.provider->GetOwnDevices();
    CHECK(begun.seq == 1 && begun.mainDevice == carol.provider->GetDeviceId());
    CHECK(RelayHead(base, carol.id).empty());               // the relay has not heard of her
    CHECK(Start(carol, "DevCarol", base, relayUrl));
    CHECK(WaitUntil([&]() { return RelayHead(base, carol.id) == begun.head; }));
    CHECK(RelayCount(base, carol.id) == "1" && carol.provider->GetOwnDevices().head == begun.head);
    carol.provider->Shutdown();
}

// What this device has more of than the relay - a relay brought back from an
// older copy - is handed over, entry by entry, and the relay takes it: an
// "add" made here holds by the relay's rules too.
void TestWhatTheRelayLacksIsHandedOver(const std::string& relayUrl, const fs::path& base) {
    std::printf("  what the relay lacks of the list is handed over\n");
    Person erin;
    CHECK(erin.Join("DevErin", relayUrl, base, Quick()));
    CHECK(ListSettled(erin, 1));
    DeviceListState state = erin.provider->GetOwnDevices();
    CHECK(WaitUntil([&]() { return RelayHead(base, erin.id) == state.head; }));
    erin.provider->Shutdown();

    const fs::path home = HomeOf(base, "DevErin");
    const Identity id = IdentityOf(home, "DevErin");
    const Identity phone = NewKey();
    DeviceEntry added;
    std::string error;
    CHECK(id.userId == erin.id && MakeDeviceEntry(id, state, "add", phone.signPublic, kNow, added) &&
          ApplyDeviceEntry(id.userId, id.signPublic, added, state, error));
    std::vector<DeviceEntry> kept = KeptList(home, "DevErin");
    CHECK(kept.size() == 1);
    kept.push_back(added);
    KeepList(home, "DevErin", kept);
    CHECK(Start(erin, "DevErin", base, relayUrl));
    CHECK(erin.provider->GetOwnDevices().seq == 2);
    CHECK(WaitUntil([&]() { return RelayHead(base, erin.id) == state.head; }));
    CHECK(RelayCount(base, erin.id) == "2");
    CHECK(RelayText(base, "SELECT public_key AS x FROM devices WHERE main=0 AND user_id='" + erin.id + "'") ==
          Base64(phone.signPublic));
    erin.provider->Shutdown();
}

// Whoever runs the relay - or breaks into it - writes a device of their own
// into somebody's list, to be sent a copy of what is written to them. Nobody
// signed it with the ID's key: the owner's ChatCube does not follow it, and
// whoever writes to the owner seals nothing for it.
void TestTheRelayCannotGiveAnIdADevice(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a device the relay made up is not followed, and gets no copy\n");
    Person frank, gina;
    CHECK(frank.Join("DevFrank", relayUrl, base, Quick()) && gina.Join("DevGina", relayUrl, base, Quick()));
    CHECK(ListSettled(frank, 1) && Befriend(frank, gina));
    const DeviceListState honest = frank.provider->GetOwnDevices();
    CHECK(WaitUntil([&]() { return RelayHead(base, frank.id) == honest.head; }));
    frank.provider->Shutdown();

    // As good as the relay can make it: the right number, the right hash
    // before it, a real key with a certificate - signed by a key of its own.
    const Identity relaysOwn = NewKey(), spy = NewKey();
    DeviceEntry forged;
    CHECK(MakeDeviceEntry(relaysOwn, honest, "add", spy.signPublic, kNow, forged));
    const std::string text = UltraCanvas::JSON::Serialize(forged.ToJson());
    CHECK(text.find('\'') == std::string::npos);
    CHECK(Sql(base / "relay.sqlite3",
              {"INSERT INTO device_log(user_id, seq, entry) VALUES('" + frank.id + "', 2, '" + text + "')",
               "INSERT INTO devices(user_id, device, public_key, added_at) VALUES('" + frank.id + "', '" +
                   DeviceIdFor(spy.signPublic) + "', '" + Base64(spy.signPublic) + "', 1)",
               "UPDATE users SET device_seq=2, device_head='" + forged.Hash(frank.id) + "' WHERE user_id='" +
                   frank.id + "'"}));
    CHECK(RelayCount(base, frank.id) == "2");

    // Gina writes to Frank. The relay shows her two devices of his; hers
    // is a ChatCube, which follows what his ID signed and no more.
    const std::string spyDevice = DeviceIdFor(spy.signPublic);
    CHECK(Say(gina, frank.id, "for Frank alone"));
    CHECK(WaitUntil([&]() {
        return RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + frank.id + "' AND device='" +
                                   frank.provider->GetDeviceId() + "'") != "0";
    }));
    const DeviceListState seen = gina.provider->DevicesOf(frank.id);
    CHECK(seen.seq == 1 && seen.head == honest.head && seen.Has(frank.provider->GetDeviceId()) && !seen.Has(spyDevice));
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + frank.id + "' AND device='" +
                              spyDevice + "'") == "0");
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + frank.id + "'") == "1");

    CHECK(Start(frank, "DevFrank", base, relayUrl));
    // And what was written to him reaches him.
    CHECK(WaitUntil([&]() {
        for (const UltraIMMessage& m : History(frank, gina.id)) {
            if (m.text == "for Frank alone") return true;
        }
        return false;
    }));
    Nap(1500);                              // the relay's list was read by now
    const DeviceListState after = frank.provider->GetOwnDevices();
    CHECK(after.seq == 1 && after.head == honest.head && !after.Has(DeviceIdFor(spy.signPublic)));
    frank.provider->Shutdown();
    // Nor is it kept: what is in the record is what the ID signed, so a
    // later start - or a device this one hands the list to - has no more.
    CHECK(KeptList(HomeOf(base, "DevFrank"), "DevFrank").size() == 1);

    // And the record itself is no more believed than the relay: an entry
    // nobody signed, written into it, is not there at the next start - the
    // list is the relay's again, which the ID did sign.
    std::vector<DeviceEntry> tampered = KeptList(HomeOf(base, "DevFrank"), "DevFrank");
    tampered.push_back(forged);
    KeepList(HomeOf(base, "DevFrank"), "DevFrank", tampered);
    CHECK(Sql(base / "relay.sqlite3",
              {"DELETE FROM device_log WHERE seq=2 AND user_id='" + frank.id + "'",
               "DELETE FROM devices WHERE device='" + DeviceIdFor(spy.signPublic) + "'",
               "UPDATE users SET device_seq=1, device_head='" + honest.head + "' WHERE user_id='" + frank.id + "'"}));
    CHECK(Start(frank, "DevFrank", base, relayUrl));
    const DeviceListState again = frank.provider->GetOwnDevices();
    CHECK(again.seq == 1 && again.head == honest.head && !again.Has(DeviceIdFor(spy.signPublic)));
    frank.provider->Shutdown();
    gina.provider->Shutdown();
    CHECK(KeptList(HomeOf(base, "DevFrank"), "DevFrank").size() == 1);
}

// Somebody who has not been let in is shown one device of the person they
// write to: the main one, by its certificate. A relay that shows a device of
// its own instead - a real key, a certificate it signed itself, keys to begin
// a session with - is not believed: nothing is sealed for that device.
void TestAStrangerIsShownNoFalseMainDevice(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a false main device, shown to a stranger, gets no copy\n");
    Person ivy, hank;
    CHECK(ivy.Join("DevIvy", relayUrl, base, Quick()) && hank.Join("DevHank", relayUrl, base, Quick()));
    CHECK(ListSettled(ivy, 1));
    const DeviceListState honest = ivy.provider->GetOwnDevices();
    CHECK(WaitUntil([&]() { return RelayHead(base, ivy.id) == honest.head; }));
    CHECK(WaitUntil([&]() {
        return RelayText(base, "SELECT COUNT(*) AS x FROM prekeys WHERE user_id='" + ivy.id + "'") == "1";
    }));
    ivy.provider->Shutdown();

    const Identity relaysOwn = NewKey(), spy = NewKey();
    const std::string spyDevice = DeviceIdFor(spy.signPublic);
    DeviceEntry forged;
    PrekeyBundle bundle;
    PrekeySecret secret;
    std::string error;
    CHECK(MakeDeviceEntry(relaysOwn, DeviceListState(), "main", spy.signPublic, kNow, forged));
    forged.cert = Sign(relaysOwn, DeviceCertMessage(ivy.id, Base64(spy.signPublic)));
    CHECK(CreatePrekeys(spy, NowMs(), bundle, secret, error) && bundle.IsFrom(spy.signPublic));
    const std::string entry = UltraCanvas::JSON::Serialize(forged.ToJson());
    const std::string keys = UltraCanvas::JSON::Serialize(bundle.ToJson());
    CHECK(entry.find('\'') == std::string::npos && keys.find('\'') == std::string::npos);
    CHECK(Sql(base / "relay.sqlite3",
              {"UPDATE device_log SET entry='" + entry + "' WHERE seq=1 AND user_id='" + ivy.id + "'",
               "UPDATE devices SET device='" + spyDevice + "', public_key='" + Base64(spy.signPublic) +
                   "' WHERE user_id='" + ivy.id + "'",
               "DELETE FROM prekeys WHERE user_id='" + ivy.id + "'",
               "INSERT INTO prekeys(user_id, device, prekeys, updated_at) VALUES('" + ivy.id + "','" + spyDevice +
                   "','" + keys + "',1)"}));

    // Hank knows Ivy's ID and writes to her: she has not let him in, so the
    // relay shows him her main device alone - its own, here.
    UltraIMConversation chat;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { hank.provider->AddContact(ivy.id, cb); }, chat));
    Say(hank, ivy.id, "is this Ivy?");
    Nap(4000);
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + ivy.id + "'") == "0");
    CHECK(!hank.provider->DevicesOf(ivy.id).Has(spyDevice));
    hank.provider->Shutdown();
}

#endif

} // namespace

int main(int argc, char** argv) {
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    if (wanted("units")) {
        TestKeysAndIds();
        TestListBeginsAndGrows();
        TestNothingBeforeTheMainDevice();
        TestAnEntryFollowsTheLastOne();
        TestOnlyTheIdAddsADevice();
        TestWhatAnEntrySaysCannotBeChanged();
        TestADeviceIsListedOnce();
        TestARemovedDeviceStaysOut();
        TestADeviceSignsItselfOut();
        TestTheMainDeviceIsReplacedNotRemoved();
        TestAListHoldsOnlySoMany();
        TestAListIsOnlyEverContinued();
    }
#if defined(_WIN32)
    std::printf("DirectDeviceTests: end-to-end part skipped on Windows\n");
#else
    if (wanted("relay")) {
        const fs::path base = TempDir("devices");
        UltraNet_Initialize();
        Relay relay;
        if (relay.Start(base)) {
            CHECK(UltraRtc_Initialize());
            TestTheListBeginsAtSignIn(relay.url, base);
            TestTheIdsKeyAloneSignsNobodyIn(relay.url, base);
            TestAListBegunWithNoRelayGoesThere(relay.url, base);
            TestWhatTheRelayLacksIsHandedOver(relay.url, base);
            TestTheRelayCannotGiveAnIdADevice(relay.url, base);
            TestAStrangerIsShownNoFalseMainDevice(relay.url, base);
            UltraRtc_Shutdown();
            relay.Stop();
        } else {
            // CI sets the variable: there a skip would read as a pass.
            const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
            std::printf("DirectDeviceTests: %s end to end (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
            CHECK(!required);
        }
        std::error_code ec;
        fs::remove_all(base, ec);
    }
#endif
    std::printf("DirectDeviceTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
