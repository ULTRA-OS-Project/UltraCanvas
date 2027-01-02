// Tests/UltraIM/DirectDeviceTests.cpp
// ChatCube Direct on several devices, the first step (DirectDevices.h,
// DirectOwnDevices.cpp): every device has a key of its own, and which
// devices belong to an ID is a list the ID signs. What must hold: nobody but
// the ID adds a device - not the relay, not another ID, not a device - a
// device that was taken out stays out, a list is only ever continued, and
// each ChatCube begins its ID's list and keeps it in step with the relay's.
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"
#include "FakeFileStore.h"

#include "DirectDevices.h"
#include "DirectFileSeal.h"
#include "DirectHistory.h"
#include "DirectLinking.h"
#include "DirectLinks.h"
#include "DirectRatchet.h"
#include "DirectRoster.h"
#include "DirectSessions.h"
#include "DirectShared.h"
#include "DirectSpareKey.h"

#include "UltraDatabase/UltraDatabase.h"
#include "UltraNet/UltraNetSocket.h"

#include <cctype>
#include <atomic>
#include <chrono>
#include <thread>
#include <ctime>
#include <functional>
#include <initializer_list>
#include <utility>
#if !defined(_WIN32)
#include <poll.h>
#endif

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

// ============================================================================
// LINKING A DEVICE (DirectLinking.h)
// A new device and an ID's main device, frames passed between them by hand:
// no relay, so somebody can be put in the middle.
// ============================================================================

// One side's frames handed to the other, each answer handed back, until
// nobody has anything left to say. False when a side gave up (`error`).
struct Wire {
    NewDeviceLink*  fresh = nullptr;
    MainDeviceLink* main = nullptr;
    std::vector<std::string> toMain, toNew;
    std::string error;

    bool Run() {
        while (!toMain.empty() || !toNew.empty()) {
            std::vector<std::string> out;
            if (!toMain.empty()) {
                const std::string frame = toMain.front();
                toMain.erase(toMain.begin());
                if (!main->Take(frame, out, error)) return false;
                toNew.insert(toNew.end(), out.begin(), out.end());
            } else {
                const std::string frame = toNew.front();
                toNew.erase(toNew.begin());
                if (!fresh->Take(frame, out, error)) return false;
                toMain.insert(toMain.end(), out.begin(), out.end());
            }
        }
        return true;
    }
};

// The grant an owner's main device gives the device with `key`: the ID's
// list, that device added to it.
LinkGrant GrantFor(Owner& owner, const std::vector<uint8_t>& key) {
    Identity named;
    named.signPublic = key;
    DeviceEntry entry;
    CHECK(MakeDeviceEntry(owner.id, owner.state, "add", key, kNow, entry));
    CHECK(owner.Take(entry));
    LinkGrant grant;
    grant.userId = owner.id.userId;
    grant.idKey = owner.id.signPublic;
    grant.displayName = "Anna";
    grant.relay = "https://relay.example.org";
    grant.entries = owner.entries;
    return grant;
}

// A pairing after a typed code, up to where the two have a key and the new
// device has said who it is.
struct Paired {
    Owner owner;
    Identity mainKey = NewKey(), device = NewKey();
    NewDeviceLink fresh;
    MainDeviceLink main;
    Wire wire;
    std::string error;

    explicit Paired(bool qr = false) {
        CHECK(owner.Main(mainKey));
        CHECK(fresh.Begin(device, "Phone", error));
        const LinkQr code = fresh.Qr("https://relay.example.org", "the-pairing");
        CHECK(main.Begin(qr ? &code : nullptr, error));
        wire.fresh = &fresh;
        wire.main = &main;
        wire.toMain.push_back(fresh.Hello());
        CHECK(wire.Run());
    }
    // What the new device makes of `grant`, sealed by the main device.
    bool Grant(const LinkGrant& grant) {
        std::string frame;
        if (!main.Seal(grant, frame, error)) return false;
        wire.toNew.push_back(frame);
        return wire.Run();
    }
};

void TestADeviceIsLinkedByComparingANumber() {
    Paired p;
    // The two have a key, and each shows the same six digits.
    CHECK(p.fresh.GetStep() == LinkStep::Compare && p.main.GetStep() == LinkStep::Compare);
    CHECK(p.fresh.Number().size() == 6 && p.fresh.Number() == p.main.Number());
    CHECK(p.fresh.Number().find_first_not_of("0123456789") == std::string::npos);
    CHECK(!p.fresh.ProvenByQr() && !p.main.ReadFromQr());
    // The new device has said who it is: its own key, and what to call it.
    CHECK(p.main.HasDevice() && p.main.Device().key == p.device.signPublic && p.main.Device().name == "Phone");

    // Nothing is given before the owner said the numbers are the same.
    const LinkGrant grant = GrantFor(p.owner, p.main.Device().key);
    std::string frame, error;
    CHECK(!p.main.Seal(grant, frame, error) && frame.empty() && p.main.GetStep() == LinkStep::Compare);
    p.main.Confirm();
    CHECK(p.main.GetStep() == LinkStep::Agreed);
    CHECK(p.Grant(grant) && p.main.GetStep() == LinkStep::Done);
    // And nothing is taken before the owner said so on the new device too.
    CHECK(p.fresh.GetStep() == LinkStep::Compare && !p.fresh.HasGrant());
    p.fresh.Confirm();
    CHECK(p.fresh.GetStep() == LinkStep::Done && p.fresh.HasGrant());
    const LinkGrant& got = p.fresh.Grant();
    CHECK(got.userId == p.owner.id.userId && got.idKey == p.owner.id.signPublic && got.displayName == "Anna");
    CHECK(got.relay == "https://relay.example.org" && got.entries.size() == 2);
    CHECK(got.entries[1].device == IdOf(p.device) && got.entries[1].action == "add");

    // Confirmed on the new device first: it waits for the grant.
    Paired q;
    q.fresh.Confirm();
    CHECK(q.fresh.GetStep() == LinkStep::Agreed && !q.fresh.HasGrant());
    q.main.Confirm();
    CHECK(q.Grant(GrantFor(q.owner, q.main.Device().key)) && q.fresh.HasGrant());
    // Each pairing has its own number.
    Paired r;
    CHECK(r.fresh.Number() != q.fresh.Number() || r.fresh.Number() != p.fresh.Number());
}

void TestADeviceIsLinkedByItsQrCode() {
    Paired p(true);
    // Nothing to compare: the main device read the new one's screen, and
    // proved to it that it did.
    CHECK(p.fresh.GetStep() == LinkStep::Agreed && p.main.GetStep() == LinkStep::Agreed);
    CHECK(p.fresh.ProvenByQr() && p.main.ReadFromQr());
    CHECK(p.main.HasDevice() && p.main.Device().key == p.device.signPublic);
    CHECK(p.Grant(GrantFor(p.owner, p.main.Device().key)));
    CHECK(p.fresh.HasGrant() && p.fresh.Grant().userId == p.owner.id.userId);

    // What the code says goes through a QR code and back.
    const LinkQr code = p.fresh.Qr("https://relay.example.org:8443", "pairing_id-1");
    LinkQr read;
    CHECK(LinkQr::FromText(code.ToText(), read));
    CHECK(read.relay == code.relay && read.linkId == code.linkId && read.secret == code.secret &&
          read.commit == code.commit);
    CHECK(code.ToText().rfind("chatcube-link:1:pairing_id-1:", 0) == 0);
    for (const std::string& other : {std::string(), std::string("chatcube-link:1:"), std::string("chatcube-link:2:a:b:c:d"),
                                     std::string("chatcube-link:1:id:AAAA:BBBB:relay"),
                                     std::string("https://example.org/chatcube-link:1:x"),
                                     code.ToText().substr(0, code.ToText().size() - code.relay.size() - 1)}) {
        CHECK(!LinkQr::FromText(other, read));
    }
    // The pairing code, as it is shown and as people type it.
    CHECK(LinkCodeShown("ABCDEFGH") == "ABCD-EFGH" && LinkCodeTyped(" abcd-efgh ") == "ABCDEFGH");
    CHECK(LinkCodeTyped("ABCD-EFG").empty() && LinkCodeTyped("ABCD-EFGH2").empty());
    CHECK(LinkCodeTyped("ABCD-EFG1").empty());      // no 1, no 0, no O, I or L: they look alike
}

// Somebody between the two: the main device's side toward the new device,
// the new device's side toward the main one - each with keys of their own.
struct Between {
    Identity theirDevice = NewKey();
    Owner theirId;                      // an ID of their own, to link the new device to
    NewDeviceLink asNew;
    MainDeviceLink asMain;
    std::string error;
};

void TestSomebodyInBetweenShowsAnotherNumber() {
    Owner owner;
    Identity mainKey = NewKey(), device = NewKey();
    CHECK(owner.Main(mainKey));
    NewDeviceLink fresh;
    MainDeviceLink main;
    Between mallory;
    std::string error;
    CHECK(mallory.theirId.Main(mallory.theirDevice));
    CHECK(fresh.Begin(device, "Phone", error) && main.Begin(nullptr, error));
    CHECK(mallory.asNew.Begin(mallory.theirDevice, "Phone", error) && mallory.asMain.Begin(nullptr, error));

    // The new device talks to her, and she to the main device.
    Wire left{&fresh, &mallory.asMain, {fresh.Hello()}, {}, {}};
    Wire right{&mallory.asNew, &main, {mallory.asNew.Hello()}, {}, {}};
    CHECK(left.Run() && right.Run());
    // Both pairings came about - and the two screens do not show the same.
    CHECK(fresh.GetStep() == LinkStep::Compare && main.GetStep() == LinkStep::Compare);
    CHECK(fresh.Number() == mallory.asMain.Number() && main.Number() == mallory.asNew.Number());
    CHECK(fresh.Number() != main.Number());
    // What the main device would link is her device, not the owner's.
    CHECK(main.HasDevice() && main.Device().key != device.signPublic);

    // The owner says no on both, as they must: nothing was given, and the
    // new device has taken nothing - though she sent it a grant that holds,
    // for an ID of her own.
    std::string frame;
    CHECK(!main.Seal(GrantFor(owner, main.Device().key), frame, error));
    mallory.asMain.Confirm();
    CHECK(mallory.asMain.Seal(GrantFor(mallory.theirId, mallory.asMain.Device().key), frame, error));
    left.toNew.push_back(frame);
    CHECK(left.Run());
    CHECK(fresh.GetStep() == LinkStep::Compare && !fresh.HasGrant());
}

void TestAQrCodeIsItsDevicesAlone() {
    Identity device = NewKey();
    NewDeviceLink fresh;
    std::string error;
    CHECK(fresh.Begin(device, "Phone", error));
    const LinkQr code = fresh.Qr("relay", "pairing");

    // The main device read the code, and somebody else answers the pairing:
    // it is not the device whose screen was read.
    {
        Between mallory;
        MainDeviceLink main;
        CHECK(main.Begin(&code, error) && mallory.asNew.Begin(mallory.theirDevice, "Phone", error));
        std::vector<std::string> out;
        CHECK(!main.Take(mallory.asNew.Hello(), out, error) && out.empty());
        CHECK(main.GetStep() == LinkStep::Failed && error.find("QR code") != std::string::npos);
        CHECK(!main.Take(fresh.Hello(), out, error));           // and a pairing that failed stays failed
    }
    // Somebody who did not read the code says they did.
    {
        Between mallory;
        LinkQr guessed = code;
        guessed.secret = Base64(std::vector<uint8_t>(16, 9));
        CHECK(mallory.asMain.Begin(&guessed, error));
        std::vector<std::string> key, out;
        CHECK(mallory.asMain.Take(fresh.Hello(), key, error) && key.size() == 1);
        CHECK(!fresh.Take(key[0], out, error) && out.empty());
        CHECK(fresh.GetStep() == LinkStep::Failed && error.find("QR code") != std::string::npos);
    }
    // Somebody who says nothing of the code is no proof either: the new
    // device then waits for its owner to compare a number.
    {
        Between mallory;
        NewDeviceLink again;
        CHECK(again.Begin(device, "Phone", error) && mallory.asMain.Begin(nullptr, error));
        Wire wire{&again, &mallory.asMain, {again.Hello()}, {}, {}};
        CHECK(wire.Run());
        CHECK(!again.ProvenByQr() && again.GetStep() == LinkStep::Compare);
        mallory.asMain.Confirm();
        CHECK(mallory.theirId.Main(mallory.theirDevice));
        std::string frame;
        CHECK(mallory.asMain.Seal(GrantFor(mallory.theirId, mallory.asMain.Device().key), frame, error));
        wire.toNew.push_back(frame);
        CHECK(wire.Run() && !again.HasGrant());
    }
}

void TestANewDeviceKeepsToTheKeyItBeganWith() {
    std::string error;
    // Another key shown than the one committed to - chosen once the main
    // device's was seen, which is what the commitment is there to stop.
    {
        Identity device = NewKey(), other = NewKey();
        NewDeviceLink fresh, swapped;
        MainDeviceLink main, mallory;
        CHECK(fresh.Begin(device, "Phone", error) && swapped.Begin(other, "Phone", error));
        CHECK(main.Begin(nullptr, error) && mallory.Begin(nullptr, error));
        std::vector<std::string> key, reveal, out;
        CHECK(main.Take(fresh.Hello(), key, error) && key.size() == 1);
        // (The reveal of another pairing's key: made by its own honest run.)
        std::vector<std::string> otherKey;
        CHECK(mallory.Take(swapped.Hello(), otherKey, error) && swapped.Take(otherKey[0], reveal, error));
        CHECK(reveal.size() == 2);
        CHECK(!main.Take(reveal[0], out, error) && main.GetStep() == LinkStep::Failed);
        CHECK(error.find("not the one it began with") != std::string::npos);
    }
    // Out of turn: a key shown before anything began, a beginning said twice,
    // something sealed before there is a key.
    {
        Paired honest;                       // (frames to borrow)
        Identity device = NewKey();
        NewDeviceLink fresh;
        MainDeviceLink main;
        std::vector<std::string> out;
        CHECK(fresh.Begin(device, "Phone", error) && main.Begin(nullptr, error));
        CHECK(!main.Take("{\"t\":\"reveal\",\"e\":\"\",\"n\":\"\"}", out, error) && main.GetStep() == LinkStep::Failed);
        MainDeviceLink twice;
        CHECK(twice.Begin(nullptr, error) && twice.Take(fresh.Hello(), out, error));
        CHECK(!twice.Take(fresh.Hello(), out, error));
        MainDeviceLink early;
        CHECK(early.Begin(nullptr, error));
        CHECK(!early.Take("{\"t\":\"sealed\",\"n\":\"AAAA\",\"c\":\"AAAA\"}", out, error));
        NewDeviceLink deaf;
        CHECK(deaf.Begin(device, "Phone", error));
        CHECK(!deaf.Take("{\"t\":\"sealed\",\"n\":\"AAAA\",\"c\":\"AAAA\"}", out, error));
        NewDeviceLink odd;
        CHECK(odd.Begin(device, "Phone", error));
        CHECK(!odd.Take("not a frame", out, error) && odd.GetStep() == LinkStep::Failed);
        CHECK(!odd.Take(honest.fresh.Hello(), out, error));
    }
}

void TestANewDeviceProvesTheKeyItWantsLinked() {
    // It names a key it does not hold - somebody else's device, to have that
    // one written into this ID's list.
    Identity mine = NewKey(), victim = NewKey();
    Identity claimed;
    std::string error;
    CHECK(IdentityFromSecret(mine.signSecret, claimed, error));
    claimed.signPublic = victim.signPublic;
    NewDeviceLink fresh;
    MainDeviceLink main;
    CHECK(fresh.Begin(claimed, "Phone", error) && main.Begin(nullptr, error));
    Wire wire{&fresh, &main, {fresh.Hello()}, {}, {}};
    CHECK(!wire.Run());
    CHECK(main.GetStep() == LinkStep::Failed && !main.HasDevice());
    CHECK(wire.error.find("did not prove the key") != std::string::npos);
}

void TestAGrantIsTheIdsOwnListWithThisDeviceOnIt() {
    // What holds is taken (TestADeviceIsLinkedByComparingANumber). What does
    // not is refused, each for itself.
    const auto refused = [](const std::function<void(Paired&, LinkGrant&)>& spoil) {
        Paired p;
        p.main.Confirm();
        p.fresh.Confirm();
        LinkGrant grant = GrantFor(p.owner, p.main.Device().key);
        spoil(p, grant);
        const bool taken = p.Grant(grant);
        return !taken && !p.fresh.HasGrant() && p.fresh.GetStep() == LinkStep::Failed;
    };
    CHECK(!refused([](Paired&, LinkGrant&) {}));
    // The list does not name this device.
    CHECK(refused([](Paired&, LinkGrant& g) { g.entries.pop_back(); }));
    // It names it with another key.
    CHECK(refused([](Paired& p, LinkGrant& g) {
        Owner other;
        other.Become(p.owner);
        other.state = DeviceListState();
        other.entries.clear();
        CHECK(other.Main(p.mainKey) && other.Add(NewKey()));
        g.entries = other.entries;
    }));
    // The ID named is not the one whose key signed the list.
    CHECK(refused([](Paired&, LinkGrant& g) { g.userId = std::string(32, 'a'); }));
    CHECK(refused([](Paired&, LinkGrant& g) { g.idKey = NewKey().signPublic; }));
    // Somebody else's ID altogether, the entries signed by a key that is not its.
    CHECK(refused([](Paired& p, LinkGrant& g) {
        Owner thief;
        CHECK(thief.Main(NewKey()));
        Identity signer = NewKey();
        DeviceEntry forged;
        Identity asThief;
        std::string error;
        CHECK(IdentityFromSecret(signer.signSecret, asThief, error));
        asThief.userId = thief.id.userId;
        CHECK(MakeDeviceEntry(asThief, thief.state, "add", p.device.signPublic, kNow, forged));
        g.userId = thief.id.userId;
        g.idKey = thief.id.signPublic;
        g.entries = thief.entries;
        g.entries.push_back(forged);
    }));
    // Somebody's ID named, and a list for it that another key signed - every
    // entry of it, by that key: an ID is the hash of its key, and this key
    // is not that ID's, so the list does not even begin.
    CHECK(refused([](Paired& p, LinkGrant& g) {
        Identity thief = NewKey(), theirDevice = NewKey();
        const std::string victim = p.owner.id.userId;
        Identity asVictim;
        std::string error;
        CHECK(IdentityFromSecret(thief.signSecret, asVictim, error));
        asVictim.userId = victim;
        DeviceListState list;
        std::vector<DeviceEntry> entries(2);
        CHECK(MakeDeviceEntry(asVictim, list, "main", theirDevice.signPublic, kNow, entries[0]));
        CHECK(!ApplyDeviceEntry(victim, thief.signPublic, entries[0], list, error));
        g.userId = victim;
        g.idKey = thief.signPublic;
        g.entries = {entries[0]};
    }));
    // A list with its beginning left out, and one with an entry changed.
    CHECK(refused([](Paired&, LinkGrant& g) { g.entries.erase(g.entries.begin()); }));
    CHECK(refused([](Paired&, LinkGrant& g) { g.entries[0].atMs += 1; }));
    // This device as the ID's main device: that is not what linking gives.
    CHECK(refused([](Paired& p, LinkGrant& g) {
        Owner other;
        other.Become(p.owner);
        other.state = DeviceListState();
        other.entries.clear();
        Identity named;
        named.signPublic = p.device.signPublic;
        CHECK(other.Main(p.mainKey));
        DeviceEntry entry;
        CHECK(MakeDeviceEntry(other.id, other.state, "main", p.device.signPublic, kNow, entry) && other.Take(entry));
        g.entries = other.entries;
    }));
}

void TestWhatIsSealedIsBound() {
    // A grant said twice; a side's own frame sent back to it; a frame changed.
    {
        Paired p;
        p.main.Confirm();
        p.fresh.Confirm();
        std::string frame, error;
        const LinkGrant grant = GrantFor(p.owner, p.main.Device().key);
        CHECK(p.main.Seal(grant, frame, error));
        std::vector<std::string> out;
        CHECK(p.fresh.Take(frame, out, error) && p.fresh.HasGrant());
        CHECK(!p.fresh.Take(frame, out, error));
        CHECK(!p.main.Seal(grant, frame, error));       // and none is sealed twice
    }
    {
        Identity device = NewKey();
        NewDeviceLink fresh;
        MainDeviceLink main;
        std::string error;
        CHECK(fresh.Begin(device, "Phone", error) && main.Begin(nullptr, error));
        std::vector<std::string> key, said, out;
        CHECK(main.Take(fresh.Hello(), key, error) && fresh.Take(key[0], said, error) && said.size() == 2);
        // Its own sealed frame is not the main device's.
        CHECK(!fresh.Take(said[1], out, error) && fresh.GetStep() == LinkStep::Failed);
        // One character of what was sealed changed on the way.
        std::string changed = said[1];
        const size_t at = changed.find("\"c\":\"") + 8;
        changed[at] = changed[at] == 'A' ? 'B' : 'A';
        CHECK(main.Take(said[0], out, error));
        CHECK(!main.Take(changed, out, error) && !main.HasDevice());
    }
    {
        // The device's frame said twice: the second is no second device.
        Identity device = NewKey();
        NewDeviceLink fresh;
        MainDeviceLink main;
        std::string error;
        CHECK(fresh.Begin(device, "Phone", error) && main.Begin(nullptr, error));
        std::vector<std::string> key, said, out;
        CHECK(main.Take(fresh.Hello(), key, error) && fresh.Take(key[0], said, error));
        CHECK(main.Take(said[0], out, error) && main.Take(said[1], out, error) && main.HasDevice());
        CHECK(!main.Take(said[1], out, error));
    }
}

// ============================================================================
// THE SPARE KEY (DirectSpareKey.h)
// ============================================================================

std::string Joined(const std::vector<std::string>& words, const char* between = " ") {
    std::string out;
    for (const std::string& word : words) out += (out.empty() ? "" : between) + word;
    return out;
}

// The words a passphrase is drawn from, and what somebody types back.
void TestAPassphraseIsSixWordsOfTheList() {
    std::printf("  a spare key's passphrase: six words of a fixed list\n");
    // 7776 words - five dice - each once, in order, lower case.
    CHECK(std::string(SpareWord(0)) == "abacus" && std::string(SpareWord(kSpareWordCount - 1)) == "zoom");
    CHECK(std::string(SpareWord(kSpareWordCount)).empty());
    bool ordered = true, plain = true;
    for (size_t i = 0; i < kSpareWordCount; ++i) {
        const std::string word = SpareWord(i);
        if (i + 1 < kSpareWordCount) ordered = ordered && word < SpareWord(i + 1);
        plain = plain && word.size() >= 3 && word.size() <= 9;
        for (const char c : word) plain = plain && ((c >= 'a' && c <= 'z') || c == '-');
        if (SpareWordIndex(word) != static_cast<int>(i)) ordered = false;
    }
    CHECK(ordered && plain);
    CHECK(SpareWordIndex("abacuss") == -1 && SpareWordIndex("") == -1 && SpareWordIndex("Abacus") == -1);

    // Drawn: six of them, and not the same six twice (one chance in 7776^6).
    std::vector<std::string> one, two;
    CHECK(DrawSpareWords(one) && DrawSpareWords(two));
    CHECK(one.size() == kSpareWords && two.size() == kSpareWords && one != two);
    for (const std::string& word : one) CHECK(SpareWordIndex(word) >= 0);
    // Evenly. A number of sixteen bits taken by its remainder would favour
    // the list's first 3328 words (65536 = 8 * 7776 + 3328) by an eighth:
    // of 240000 words 109700 would be among them, not 102700. Six times
    // the spread either way is allowed; and the last words turn up too.
    constexpr int kFavoured = 65536 % static_cast<int>(kSpareWordCount);
    int first = 0, last = 0;
    bool drew = true;
    for (int i = 0; i < 40000; ++i) {
        std::vector<std::string> words;
        drew = drew && DrawSpareWords(words) && words.size() == kSpareWords;
        for (const std::string& word : words) {
            const int at = SpareWordIndex(word);
            if (at < kFavoured) ++first;
            if (at >= static_cast<int>(kSpareWordCount) - 972) ++last;
        }
    }
    CHECK(drew);
    CHECK(first > 102716 - 1500 && first < 102716 + 1500);      // 240000 * 3328 / 7776
    CHECK(last > 30000 - 1000 && last < 30000 + 1000);          // 240000 * 972 / 7776

    // Typed back: any case, any spacing, commas - the same words.
    std::vector<std::string> read;
    std::string problem;
    CHECK(ReadSpareWords(Joined(one), read, problem) && read == one && problem.empty());
    std::string shouted = Joined(one, ",  \n");
    for (char& c : shouted) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    CHECK(ReadSpareWords("  " + shouted + " \t", read, problem) && read == one);
    CHECK(SparePassphrase(read) == Joined(one));
    // One too few, one too many; a word that is none - named, so that it is found.
    std::vector<std::string> five(one.begin(), one.begin() + 5);
    CHECK(!ReadSpareWords(Joined(five), read, problem) && problem.find("5 were typed") != std::string::npos);
    CHECK(!ReadSpareWords(Joined(one) + " zoom", read, problem) && problem.find("7 were typed") != std::string::npos);
    CHECK(!ReadSpareWords("", read, problem) && !problem.empty());
    CHECK(!ReadSpareWords(Joined(five) + " abacuss", read, problem) && problem.find("\"abacuss\"") != std::string::npos);
}

// Whether one of the words is a value in it, however deep. (Not whether it is
// a name: "device", "salt" and "user" are words of the list and names of a
// copy's fields, whatever was drawn.)
bool SaysAWord(const JSONValue& json, const std::vector<std::string>& words) {
    if (json.IsString()) return std::find(words.begin(), words.end(), json.GetString()) != words.end();
    if (json.IsObject()) {
        for (const auto& member : json.GetMembers())
            if (SaysAWord(member.second, words)) return true;
    }
    for (size_t i = 0; json.IsArray() && i < json.GetSize(); ++i)
        if (SaysAWord(json.At(i), words)) return true;
    return false;
}

bool CopySaysAWord(const std::string& copy, const std::vector<std::string>& words) {
    UltraCanvas::JSONParseResult parsed;
    const JSONValue json = UltraCanvas::JSON::Parse(copy, &parsed);
    return !parsed.success || SaysAWord(json, words) || copy.find(SparePassphrase(words)) != std::string::npos;
}

// The ID's key under the passphrase: opened by it, on the device it was made
// for, and by nothing else.
void TestASpareKeyOpensWithItsWordsOnItsDevice() {
    std::printf("  a spare key opens with its passphrase, on its device\n");
    Owner alice, mallory;
    const Identity phone = NewKey(), tablet = NewKey();
    const std::string phoneId = IdOf(phone), tabletId = IdOf(tablet);
    std::vector<std::string> words, other;
    CHECK(DrawSpareWords(words) && DrawSpareWords(other));
    std::string copy, error;
    CHECK(SealSpareKey(alice.id, phoneId, words, 1234, copy, error));
    // What it says of itself; and nothing of the key or the words.
    SpareKeyNote note;
    CHECK(ReadSpareKeyNote(copy, note) && note.userId == alice.id.userId && note.deviceId == phoneId &&
          note.madeMs == 1234);
    CHECK(copy.find(Base64(alice.id.signPublic)) == std::string::npos);
    CHECK(!CopySaysAWord(copy, words));
    const std::vector<std::string> alsoNames = {"device", "salt", "user", "zoom", "abacus", "device"};
    std::string named;
    CHECK(SealSpareKey(alice.id, phoneId, alsoNames, 1234, named, error) && !CopySaysAWord(named, alsoNames));
    {   // (It is seen when it does, inside the "kdf" too.)
        UltraCanvas::JSONParseResult parsed;
        JSONValue telling = UltraCanvas::JSON::Parse(named, &parsed), kdf = telling["kdf"];
        kdf.Set("hint", JSONValue(alsoNames[3]));
        telling.Set("kdf", kdf);
        CHECK(CopySaysAWord(UltraCanvas::JSON::Serialize(telling), alsoNames));
    }
    // Two copies of one key under one passphrase are not the same bytes (a new salt each).
    std::string again;
    CHECK(SealSpareKey(alice.id, phoneId, words, 1234, again, error) && again != copy);

    Identity opened;
    CHECK(OpenSpareKey(copy, alice.id.userId, phoneId, words, opened) == SpareKeyOpened::Yes);
    CHECK(opened.IsValid() && opened.userId == alice.id.userId && opened.signPublic == alice.id.signPublic);
    // It is the key: what it signs, the ID's public key bears out.
    CHECK(Verify(alice.id.signPublic, "signed with the spare", Sign(opened, "signed with the spare")));

    // Other words; the same words in another order; five of them.
    CHECK(OpenSpareKey(copy, alice.id.userId, phoneId, other, opened) == SpareKeyOpened::WrongWords);
    CHECK(!opened.IsKnown());
    std::vector<std::string> swapped = words;
    std::swap(swapped[0], swapped[5]);
    if (swapped != words) CHECK(OpenSpareKey(copy, alice.id.userId, phoneId, swapped, opened) == SpareKeyOpened::WrongWords);
    CHECK(OpenSpareKey(copy, alice.id.userId, phoneId, std::vector<std::string>(words.begin(), words.end() - 1),
                       opened) == SpareKeyOpened::WrongWords);
    // On another device, or as another ID's: not this copy.
    CHECK(OpenSpareKey(copy, alice.id.userId, tabletId, words, opened) == SpareKeyOpened::NotThis);
    CHECK(OpenSpareKey(copy, mallory.id.userId, phoneId, words, opened) == SpareKeyOpened::NotThis);
    CHECK(OpenSpareKey("", alice.id.userId, phoneId, words, opened) == SpareKeyOpened::NotThis);
    CHECK(OpenSpareKey("{}", alice.id.userId, phoneId, words, opened) == SpareKeyOpened::NotThis);

    // What a copy says of itself is not what it is: made for the phone and
    // rewritten to say "the tablet", it does not open on the tablet - with
    // the right words.
    UltraCanvas::JSONParseResult parsed;
    JSONValue json = UltraCanvas::JSON::Parse(copy, &parsed);
    CHECK(parsed.success);
    JSONValue moved = json;
    moved.Set("device", JSONValue(tabletId));
    CHECK(OpenSpareKey(UltraCanvas::JSON::Serialize(moved), alice.id.userId, tabletId, words, opened) ==
          SpareKeyOpened::WrongWords);
    // One bit of the ciphertext changed.
    std::vector<uint8_t> bytes = FromBase64(json["c"].GetString());
    bytes[bytes.size() / 2] ^= 1;
    JSONValue altered = json;
    altered.Set("c", JSONValue(Base64(bytes)));
    CHECK(OpenSpareKey(UltraCanvas::JSON::Serialize(altered), alice.id.userId, phoneId, words, opened) ==
          SpareKeyOpened::WrongWords);
    CHECK(!opened.IsKnown());

    // Somebody else's key, passed off as Alice's - made honestly in every
    // other way, with words its maker knows: it opens, and is not her key.
    Identity passedOff;
    CHECK(IdentityFromSecret(mallory.id.signSecret, passedOff, error));
    passedOff.userId = alice.id.userId;
    std::string forged;
    CHECK(SealSpareKey(passedOff, phoneId, other, 1, forged, error));
    CHECK(OpenSpareKey(forged, alice.id.userId, phoneId, other, opened) == SpareKeyOpened::NotThis);
    CHECK(!opened.IsKnown());

    // A copy that asks for more work than one of ours ever does is not tried at all.
    JSONValue costly = json, kdf = json["kdf"];
    kdf.Set("mem", JSONValue(static_cast<int64_t>(64) * 1024 * 1024));      // 64 GiB
    costly.Set("kdf", kdf);
    const auto before = std::chrono::steady_clock::now();
    CHECK(OpenSpareKey(UltraCanvas::JSON::Serialize(costly), alice.id.userId, phoneId, words, opened) ==
          SpareKeyOpened::NotThis);
    CHECK(std::chrono::steady_clock::now() - before < std::chrono::milliseconds(50));
    kdf = json["kdf"];
    kdf.Set("ops", JSONValue(static_cast<int64_t>(1000000)));
    costly.Set("kdf", kdf);
    CHECK(OpenSpareKey(UltraCanvas::JSON::Serialize(costly), alice.id.userId, phoneId, words, opened) ==
          SpareKeyOpened::NotThis);
    // And the cost a copy of ours has is no less than the key vault's.
    CHECK(json["kdf"]["mem"].GetInteger(0) >= 64 * 1024 && json["kdf"]["ops"].GetInteger(0) >= 3);

    // Without the ID's key there is nothing to copy.
    Identity publicOnly;
    publicOnly.signPublic = alice.id.signPublic;
    publicOnly.userId = alice.id.userId;
    CHECK(!SealSpareKey(publicOnly, phoneId, words, 1, forged, error) && forged.empty());
}

// A group's entry signed by a device of its actor: it names the device and
// carries its key and the ID's certificate for it, so that whoever reads the
// log sees that the device was the actor's - and nothing else passes for it.
void TestAGroupsEntrySignedByADevice() {
    std::printf("  a group's entry signed by a device: its key, the ID's certificate for it, and nothing else\n");
    std::string error;
    Identity alice, bob;
    CHECK(CreateIdentity(alice, error) && CreateIdentity(bob, error));
    const Identity phone = NewKey(), other = NewKey();
    const std::string cert = MakeDeviceCert(alice, phone.signPublic);
    const std::string nonce = NewRosterNonce();
    const std::string group = SignedGroupId(alice.userId, nonce);
    const std::string both = alice.userId + "," + bob.userId;

    // Made on the phone: the group's first entry is the phone's, and holds.
    RosterEntry first;
    CHECK(MakeRosterEntry(alice.userId, alice.signPublic, phone, cert, group, RosterState(), "create", both, nonce, 1000, first));
    CHECK(first.device == IdOf(phone) && first.actor == alice.userId && first.key == Base64(alice.signPublic));
    const std::string said = first.Statement(group);
    CHECK(said.rfind("chatcube-group-v2\n", 0) == 0 && said.size() > first.device.size() &&
          said.compare(said.size() - first.device.size() - 1, std::string::npos, "\n" + first.device) == 0);
    RosterState state;
    CHECK(ApplyRosterEntry(group, first, state, error) && state.owner == alice.userId && state.members.size() == 2);
    // It is the same entry when it comes back from the relay.
    const RosterEntry back = RosterEntry::FromJson(first.ToJson());
    CHECK(back.device == first.device && back.deviceKey == first.deviceKey && back.cert == first.cert &&
          back.Hash(group) == first.Hash(group));
    // One log, both kinds: the main device signs with the ID's key, the phone again after it.
    RosterEntry second, third;
    CHECK(MakeRosterEntry(alice, group, state, "public", alice.userId, "", 2000, second) && second.device.empty());
    CHECK(second.Statement(group).rfind("chatcube-group-v1\n", 0) == 0 && !second.ToJson().Contains("device") &&
          first.ToJson().Contains("device") && first.ToJson().Contains("dkey") && first.ToJson().Contains("cert"));
    CHECK(ApplyRosterEntry(group, second, state, error) && state.isPublic);
    CHECK(MakeRosterEntry(alice.userId, alice.signPublic, phone, cert, group, state, "remove", bob.userId, "", 3000, third));
    CHECK(ApplyRosterEntry(group, third, state, error) && state.members.size() == 1 && state.seq == 3);

    // What does not pass. Each is the fourth entry, and leaves the list as it is.
    const auto refused = [&](const std::function<void(RosterEntry&)>& change, bool signAgain, const Identity* signer) {
        RosterEntry e;
        if (!MakeRosterEntry(alice.userId, alice.signPublic, phone, cert, group, state, "private", alice.userId, "", 4000, e))
            return false;
        change(e);
        if (signAgain) e.signature = Sign(signer ? *signer : phone, e.Statement(group));
        RosterState after = state;
        std::string why;
        return !ApplyRosterEntry(group, e, after, why) && after.seq == state.seq && !why.empty();
    };
    // (As it is made, it holds - so what follows fails for what was changed.)
    {
        RosterEntry e;
        RosterState after = state;
        CHECK(MakeRosterEntry(alice.userId, alice.signPublic, phone, cert, group, state, "private", alice.userId, "", 4000, e));
        CHECK(ApplyRosterEntry(group, e, after, error) && !after.isPublic);
    }
    // A certificate that is another ID's word for the device.
    CHECK(refused([&](RosterEntry& e) { e.cert = MakeDeviceCert(bob, phone.signPublic); }, true, nullptr));
    // Her certificate for another device than the one that signs.
    CHECK(refused([&](RosterEntry& e) { e.cert = MakeDeviceCert(alice, other.signPublic); }, true, nullptr));
    // Another device's key under this device's name.
    CHECK(refused([&](RosterEntry& e) {
        e.deviceKey = Base64(other.signPublic);
        e.cert = MakeDeviceCert(alice, other.signPublic);
    }, true, &other));
    // The right device, signed with another key - or with the ID's: a device's entry is the device's.
    CHECK(refused([](RosterEntry&) {}, true, &other));
    CHECK(refused([](RosterEntry&) {}, true, &alice));
    // Said to be another device's afterwards: what was signed names the device.
    CHECK(refused([&](RosterEntry& e) { e.device = IdOf(other); }, false, nullptr));
    // The device taken out of it: what is left is no entry of the ID's key.
    CHECK(refused([](RosterEntry& e) {
        e.device.clear();
        e.deviceKey.clear();
        e.cert.clear();
    }, false, nullptr));
    // An entry of the ID's key, said to be a device's.
    {
        RosterEntry e;
        RosterState after = state;
        CHECK(MakeRosterEntry(alice, group, state, "private", alice.userId, "", 4000, e));
        e.device = IdOf(phone);
        e.deviceKey = Base64(phone.signPublic);
        e.cert = cert;
        CHECK(!ApplyRosterEntry(group, e, after, error) && after.seq == state.seq);
    }
    // Nothing is signed without the certificate, or for an ID the key is not.
    RosterEntry none;
    CHECK(!MakeRosterEntry(alice.userId, alice.signPublic, phone, std::string(), group, state, "private", alice.userId, "", 1, none));
    CHECK(!MakeRosterEntry(bob.userId, alice.signPublic, phone, cert, group, state, "private", alice.userId, "", 1, none));
}

// A copy for a device that is logged out as far as is known: in the record,
// not sent, and settled only by a question asked after it was written.
void TestACopyHeldBackIsNeitherSentNorLost() {
    std::printf("  a copy held back for a device that is logged out\n");
    Store store;
    std::string error;
    CHECK(store.Open(":memory:", "direct", error));
    const std::string bob = "0123456789abcdef0123456789abcdef", carol = "fedcba9876543210fedcba9876543210";
    const auto add = [&](const std::string& id, const std::string& to, bool withheld) {
        OutboxEntry e;
        e.clientId = id;
        e.conversation = kDirectConversation;
        e.recipient = to;
        e.body = "{\"type\":\"text\"}";
        e.timestampMs = 1000;
        e.withheld = withheld;
        store.AddOutbox(e);
    };
    const auto ids = [](const std::vector<OutboxEntry>& rows) {
        std::set<std::string> out;
        for (const OutboxEntry& e : rows) out.insert(e.clientId + ">" + e.recipient.substr(e.recipient.find('/')));
        return out;
    };
    using Ids = std::set<std::string>;
    CHECK(store.WithheldUsers().empty() && !store.AskedWithheld(bob));
    add("one", bob + "/desk", false);
    add("one", bob + "/phone", true);
    add("two", carol + "/phone", true);
    // Not among what is to be sent, nor among what the relay took.
    CHECK(ids(store.Outbox()) == Ids{"one>/desk"} && store.CountKeptOutbox(bob) == 0);
    CHECK(!store.SendAgain("one", bob + "/phone"));
    CHECK(store.WithheldUsers().size() == 2);
    // Settled by a question are the copies it was asked about: not one that
    // came after it, nor somebody else's.
    CHECK(store.Withheld(bob).empty() && store.AskedWithheld(bob));
    add("three", bob + "/phone", true);
    CHECK(ids(store.Withheld(bob)) == Ids{"one>/phone"} && store.Withheld(bob).front().withheld);
    CHECK(store.Withheld(carol).empty());
    // The device is back: the copy is one like any other.
    store.ReleaseWithheld("one", bob + "/phone");
    CHECK(ids(store.Outbox()) == (Ids{"one>/desk", "one>/phone"}) && store.Withheld(bob).empty());
    // The next question, and it is out still: dropped, and with it nothing else.
    CHECK(store.AskedWithheld(bob) && ids(store.Withheld(bob)) == Ids{"three>/phone"});
    store.DropWithheld(bob + "/phone");
    CHECK(store.Withheld(bob).empty() && store.WithheldUsers() == std::vector<std::string>{carol});
    CHECK(ids(store.Outbox()) == (Ids{"one>/desk", "one>/phone"}));
    // A copy that turns out to be for a device that is in takes its place.
    add("two", carol + "/phone", false);
    CHECK(store.WithheldUsers().empty() && ids(store.Outbox(carol + "/phone")) == Ids{"two>/phone"});
    // Nobody ever said: gone with what is too old to matter, and not before.
    add("four", carol + "/phone", true);
    store.PurgeSessions(900, 900);
    CHECK(store.WithheldUsers() == std::vector<std::string>{carol});
    store.PurgeSessions(2000, 2000);
    CHECK(store.WithheldUsers().empty() && ids(store.Outbox()) == (Ids{"one>/desk", "one>/phone", "two>/phone"}));
}

// By which list of devices a message was written, and how far the list was
// when it left: what came on it in between lacks the message, and is noted.
void TestAMessageRemembersTheListItWasWrittenBy() {
    std::printf("  by which list of devices a message was written\n");
    const fs::path dir = TempDir("late-notes");
    const std::string path = UltraCanvas::PathToUtf8(dir / "direct.sqlite3");
    const std::string bob = "0123456789abcdef0123456789abcdef", carol = "fedcba9876543210fedcba9876543210";
    std::string error;
    {
        Store store;
        CHECK(store.Open(path, "direct", error));
        const auto add = [&](const std::string& id, const std::string& to, int64_t listSeq) {
            OutboxEntry e;
            e.clientId = id;
            e.conversation = kDirectConversation;
            e.recipient = to;
            e.body = "{\"type\":\"text\",\"text\":\"" + id + "\"}";
            e.timestampMs = 1000;
            e.listSeq = listSeq;
            store.AddOutbox(e);
        };
        const auto noted = [&](const std::string& id, int64_t from, int64_t upTo) {
            for (const OutboxEntry& e : store.LateCopies(bob, 100)) {
                if (e.clientId == id) return e.recipient == bob && e.listSeq == from && e.listUpTo == upTo && e.withheld;
            }
            return false;
        };
        // Written by the second state of the list, and it left at the second:
        // whoever is linked later does not get it, whatever is said after.
        add("same", bob + "/desk", 2);
        add("same", bob + "/phone", 2);
        CHECK(!store.NoteLeft("same", bob, 2, true) && !store.NoteLeft("same", bob, 5, true));
        // It left at the fourth: the third and fourth entry are what it misses.
        add("behind", bob + "/desk", 2);
        add("behind", bob + "/phone", 2);
        add("behind", carol + "/desk", 1);
        CHECK(store.NoteLeft("behind", bob, 4, true) && noted("behind", 2, 4));
        // Once: the first exact word is the one that counts - and it was about Bob's devices alone.
        CHECK(!store.NoteLeft("behind", bob, 6, true) && noted("behind", 2, 4));
        CHECK(!store.NoteLeft("behind", carol, 1, true) && store.LateCopies(carol, 100).empty());
        // A word that may be behind counts for what it says, and leaves the rest open.
        add("hearsay", bob + "/desk", 2);
        CHECK(!store.NoteLeft("hearsay", bob, 2, false) && store.NoteLeft("hearsay", bob, 3, false) && noted("hearsay", 2, 3));
        CHECK(store.NoteLeft("hearsay", bob, 4, true) && noted("hearsay", 2, 4));
        store.RemoveOutbox("hearsay", bob);         // (seen to)
        CHECK(!store.NoteLeft("hearsay", bob, 5, true));
        add("hearsay", bob + "/desk", 2);
        CHECK(store.NoteLeft("hearsay", bob, 3, false));
        store.RemoveOutbox("hearsay", bob);
        CHECK(store.NoteLeft("hearsay", bob, 5, true) && noted("hearsay", 3, 5));       // what was seen to, not again
        // Nothing said, by a relay or a ChatCube from before: still open.
        add("silent", bob + "/desk", 2);
        CHECK(!store.NoteLeft("silent", bob, -1, true) && store.NoteLeft("silent", bob, 3, true));
        // A device known by its certificate is the one a list's first entry names.
        add("first", bob + "/desk", 0);
        add("first", carol + "/desk", 0);
        CHECK(!store.NoteLeft("first", bob, 1, true) && store.NoteLeft("first", carol, 2, true));
        // Confirmed by its device before anyone said how far the list was:
        // it stays until somebody does, and is gone then.
        add("quick", bob + "/desk", 2);
        store.ConfirmOutbox("quick", bob + "/desk");
        CHECK(store.HasOutbox("quick", bob) && store.NoteLeft("quick", bob, 3, true) && noted("quick", 2, 3));
        store.SettleOutbox("quick", bob + "/desk", 2000);
        store.RemoveOutbox("quick", bob);
        CHECK(!store.HasOutbox("quick", bob) && store.CountKeptOutbox(bob, "quick") == 0);
        add("slow", bob + "/desk", 2);
        CHECK(!store.NoteLeft("slow", bob, 2, true));
        store.SettleOutbox("slow", bob + "/desk", 2000);
        CHECK(store.CountKeptOutbox(bob, "slow") == 1);
        store.ConfirmOutbox("slow", bob + "/desk");
        CHECK(store.CountKeptOutbox(bob, "slow") == 0 && !store.HasOutbox("slow", bob));
        // Not a message, or one that is not here.
        add("other", bob + "/desk", -1);
        CHECK(!store.NoteLeft("other", bob, 9, true) && !store.NoteLeft("nothing", bob, 9, true));

        // A note is not sent, and is asked about like a copy held back.
        for (const OutboxEntry& e : store.Outbox()) CHECK(e.recipient != bob && e.recipient != carol && e.listUpTo == 0);
        CHECK(store.LateCopies(bob, 2).empty() && store.LateCopies(bob, 3).size() == 1 && store.LateCopies(bob, 5).size() == 3);
        CHECK(store.WithheldUsers().size() == 2 && store.Withheld(bob).empty());
        CHECK(store.AskedWithheld(bob) && store.Withheld(bob).size() == 3 && store.Withheld(carol).empty());
        // The message deleted here: the note with it.
        UltraIMMessage m;
        m.conversationId = bob;
        m.clientMessageId = m.messageId = "silent";
        m.isOwn = true;
        m.timestampMs = 1000;
        UltraIMConversation chat;
        chat.conversationId = chat.directContactId = chat.title = bob;
        store.UpsertConversation(chat);
        CHECK(store.AddMessage(m) && store.RemoveMessage(bob, "silent", m) && store.Withheld(bob).size() == 2);
        // The chat deleted here: what still has to go out goes out - what
        // was kept until it arrives does not stay.
        store.SettleOutbox("behind", bob + "/desk", 2000);
        CHECK(store.CountKeptOutbox(bob) == 1 && store.RemoveConversation(bob));
        CHECK(store.CountKeptOutbox(bob) == 0 && store.Withheld(bob).size() == 2 && store.HasOutbox("behind", bob));
        // Arrived, and closed before anyone said how far the list was.
        add("closed", bob + "/desk", 2);
        store.ConfirmOutbox("closed", bob + "/desk");
        store.Close();
    }
    // Closed and opened again: still there, and still asked about.
    {
        Store store;
        CHECK(store.Open(path, "direct", error));
        CHECK(store.WithheldUsers().size() == 2 && store.LateCopies(bob, 100).size() == 2);
        // What had arrived is not sent once more.
        CHECK(!store.HasOutbox("closed", bob) && store.HasOutbox("behind", bob));
        store.PurgeSessions(2000, 2000);
        CHECK(store.WithheldUsers().empty());
        store.Close();
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// Which entry of the list a device came with, kept with it - and what the
// list looks like that was kept before that was noted.
void TestADeviceKnowsWithWhichEntryItCame() {
    std::printf("  with which entry a device came on the list\n");
    Owner owner;
    const Identity desk = NewKey(), phone = NewKey(), tablet = NewKey();
    const auto since = [](const DeviceListState& list, const std::string& id) {
        for (const ListedDevice& d : list.devices)
            if (d.id == id) return d.sinceSeq;
        return static_cast<int64_t>(-1);
    };
    CHECK(owner.Main(desk) && owner.Add(phone) && owner.Add(tablet));
    CHECK(since(owner.state, IdOf(desk)) == 1 && since(owner.state, IdOf(phone)) == 2 &&
          since(owner.state, IdOf(tablet)) == 3);
    // The main device from now on, and on the list since it was linked.
    CHECK(owner.Main(phone) && since(owner.state, IdOf(phone)) == 2);
    const DeviceListState kept = DeviceListState::FromJson(owner.state.ToJson());
    CHECK(since(kept, IdOf(phone)) == 2 && since(kept, IdOf(tablet)) == 3);
    UltraCanvas::JSONParseResult parsed;
    const DeviceListState older = DeviceListState::FromJson(
        UltraCanvas::JSON::Parse("{\"seq\":2,\"head\":\"x\",\"main\":\"a\",\"devices\":[{\"device\":\"a\",\"key\":\"k\"}]}", &parsed));
    CHECK(parsed.success && older.devices.size() == 1 && since(older, "a") == 0);
}

// ============================================================================
// THE HISTORY FROM ANOTHER DEVICE - the record's side
// A message has a place in its conversation: the order messages arrived in,
// kept as a number. So what one of the owner's devices had can be put where
// it belongs on another, which until now only knew "after everything here".
// ============================================================================

namespace history_units {

const char* const kChat = "0123456789abcdef0123456789abcdef";     // a chat with one person
const char* const kOwner = "ffffffffffffffffffffffffffffffff";

UltraIMMessage MessageOf(const std::string& id, int64_t ts, bool own, const std::string& text = std::string()) {
    UltraIMMessage m;
    m.conversationId = kChat;
    m.clientMessageId = id;
    m.senderId = own ? kOwner : kChat;
    m.senderName = own ? "Me" : "Bob";
    m.timestampMs = ts;
    m.type = UltraIMMessageType::Text;
    m.text = text.empty() ? id : text;
    m.isOwn = own;
    m.deliveryStatus = own ? UltraIMDeliveryStatus::Delivered : UltraIMDeliveryStatus::Sent;
    return m;
}

HistoryRecord RecordOf(const std::string& id, int64_t place, bool own, bool read = true,
                       const std::string& text = std::string()) {
    HistoryRecord r;
    r.message = MessageOf(id, place, own, text);
    r.place = place;
    r.readReported = read;
    return r;
}

std::string Order(Store& store, const std::string& before = std::string(), int limit = 100) {
    std::string ids;
    for (const UltraIMMessage& m : store.Messages(kChat, before, limit)) ids += (ids.empty() ? "" : " ") + m.clientMessageId;
    return ids;
}

bool OpenWithChat(Store& store, const std::string& path = ":memory:") {
    std::string error;
    if (!store.Open(path, "direct", error)) return false;
    UltraIMConversation chat;
    chat.conversationId = kChat;
    chat.title = "Bob";
    chat.directContactId = kChat;
    store.UpsertConversation(chat);
    return true;
}

UltraIMConversation Chat(Store& store) {
    UltraIMConversation now;
    store.GetConversation(kChat, now);
    return now;
}

} // namespace history_units

void TestAMessagesPlace() {
    using namespace history_units;
    std::printf("  a message's place: the order of arrival, kept - also for a record from before it\n");
    Store store;
    CHECK(OpenWithChat(store));
    // As they arrive: one that comes late stands last, as it always did.
    CHECK(store.AddMessage(MessageOf("a", 1000, false)) && store.AddMessage(MessageOf("b", 3000, false)) &&
          store.AddMessage(MessageOf("late", 2000, false)) && store.AddMessage(MessageOf("c", 4000, true)));
    CHECK(Order(store) == "a b late c");
    CHECK(Order(store, "late") == "a b" && Order(store, "a").empty() && Order(store, "c", 2) == "b late");
    CHECK(Order(store, "no such message").empty());
    CHECK(Chat(store).lastMessageSnippet == "c" && store.CountMessages(kChat) == 4 && store.OldestPlace(kChat) == 1000);
    // Their places never go back, and are the message's time where that is later.
    int64_t next = 0;
    std::vector<HistoryRecord> all = store.HistoryPage(kChat, INT64_MAX, 0, 50, next);
    CHECK(all.size() == 4 && next == 0);
    CHECK(all[0].message.clientMessageId == "c" && all[0].place == 4000 && all[1].message.clientMessageId == "late" &&
          all[1].place == 3001 && all[2].place == 3000 && all[3].place == 1000);

    // A record from before places were kept: when it is opened, every message
    // gets the place it was shown at.
    const fs::path file = fs::temp_directory_path() / ("chatcube-place-" + UltraIM_NewClientMessageId() + ".sqlite3");
    const std::string path = UltraCanvas::PathToUtf8(file);
    {
        Store before;
        CHECK(OpenWithChat(before, path));
        CHECK(before.AddMessage(MessageOf("a", 1000, false)) && before.AddMessage(MessageOf("b", 3000, false)) &&
              before.AddMessage(MessageOf("late", 2000, false)) && before.AddMessage(MessageOf("later", 2500, false)) &&
              before.AddMessage(MessageOf("c", 4000, true)));
        before.Close();
        // (As the schema before had it: no place anywhere.)
        UltraDbConnectionConfig config;
        config.name = "chatcube-place-test-" + UltraIM_NewClientMessageId();
        config.driver = "sqlite";
        config.database = path;
        CHECK(static_cast<bool>(UltraDb_RegisterConnection(config)));
        CHECK(static_cast<bool>(UltraDb_Exec(config.name, "UPDATE messages SET ord=0")));
        UltraDb_CloseConnection(config.name);
    }
    {
        Store after;
        CHECK(OpenWithChat(after, path));
        CHECK(Order(after) == "a b late later c");
        std::vector<HistoryRecord> filled = after.HistoryPage(kChat, INT64_MAX, 0, 50, next);
        CHECK(filled.size() == 5 && filled[0].place == 4000 && filled[1].place == 3002 && filled[2].place == 3001 &&
              filled[3].place == 3000 && filled[4].place == 1000);
        // And what arrives now goes on from there.
        CHECK(after.AddMessage(MessageOf("d", 3500, false)) && Order(after) == "a b late later c d");
        after.Close();
    }
    std::error_code ec;
    for (const char* beside : {"", "-wal", "-shm"}) fs::remove(fs::path(path + beside), ec);
}

void TestTheHistoryFromAnotherDevice() {
    using namespace history_units;
    std::printf("  the history from another device: in pages, newest first, and put where it belongs\n");
    // The device that has the chats.
    Store has;
    CHECK(OpenWithChat(has));
    for (int i = 1; i <= 7; ++i)
        CHECK(has.AddMessage(MessageOf("m" + std::to_string(i), 1000 * i, i % 3 == 0, i == 2 ? "see https://example.org" : "")));
    CHECK(has.UnreadIncoming(kChat).size() == 5);       // (all of it was read there)
    // Pages, newest first, each going on where the one before ended.
    int64_t next = 0;
    std::vector<HistoryRecord> page = has.HistoryPage(kChat, INT64_MAX, 0, 3, next);
    CHECK(page.size() == 3 && page[0].message.clientMessageId == "m7" && page[2].message.clientMessageId == "m5" && next == 5000);
    std::vector<HistoryRecord> second = has.HistoryPage(kChat, next, 0, 3, next);
    CHECK(second.size() == 3 && second[0].message.clientMessageId == "m4" && second[2].message.clientMessageId == "m2" && next == 2000);
    std::vector<HistoryRecord> third = has.HistoryPage(kChat, next, 0, 3, next);
    CHECK(third.size() == 1 && third[0].message.clientMessageId == "m1" && next == 0);
    // Only what is not older than a place: the last 30 days, say.
    std::vector<HistoryRecord> recent = has.HistoryPage(kChat, INT64_MAX, 5000, 50, next);
    CHECK(recent.size() == 3 && recent.back().message.clientMessageId == "m5" && next == 0);
    CHECK(has.HistoryPage(kChat, INT64_MAX, 8000, 50, next).empty() && has.HistoryPage("no such chat", INT64_MAX, 0, 50, next).empty());
    // A message still on its way out there is a message sent, for whoever gets it from there.
    UltraIMMessage going = MessageOf("going", 8000, true);
    going.deliveryStatus = UltraIMDeliveryStatus::Sending;
    CHECK(has.AddMessage(going));
    CHECK(has.HistoryPage(kChat, INT64_MAX, 8000, 5, next)[0].message.deliveryStatus == UltraIMDeliveryStatus::Sent);

    // The device that gets them: it has two messages of its own already, written since it was linked.
    Store gets;
    CHECK(OpenWithChat(gets));
    CHECK(gets.AddMessage(MessageOf("x", 9000, false)) && gets.AddMessage(MessageOf("y", 9500, true)));
    gets.ClearUnread(kChat);
    CHECK(gets.ImportHistory(kChat, page) == 3 && Order(gets) == "m5 m6 m7 x y");
    CHECK(gets.ImportHistory(kChat, second) == 3 && gets.ImportHistory(kChat, third) == 1);
    CHECK(Order(gets) == "m1 m2 m3 m4 m5 m6 m7 x y");
    // The chat's last line is its last message still, and nothing of it is new to read.
    CHECK(Chat(gets).lastMessageSnippet == "y" && Chat(gets).unreadCount == 0 && Chat(gets).lastMessageTimeMs == 9500);
    // What comes twice is one message.
    CHECK(gets.ImportHistory(kChat, page) == 0 && gets.ImportHistory(kChat, third) == 0 && gets.CountMessages(kChat) == 9);
    // The pages before a message follow the places.
    CHECK(Order(gets, "x", 3) == "m5 m6 m7" && Order(gets, "m5", 10) == "m1 m2 m3 m4");
    // A message from in between - a device that was away for a while - stands in between.
    CHECK(gets.ImportHistory(kChat, {RecordOf("between", 9200, false)}) == 1 && Order(gets) == "m1 m2 m3 m4 m5 m6 m7 x between y");
    CHECK(Chat(gets).lastMessageSnippet == "y");
    // One newer than everything here becomes the last line.
    CHECK(gets.ImportHistory(kChat, {RecordOf("newest", 9900, true)}) == 1 && Chat(gets).lastMessageSnippet == "newest" &&
          Chat(gets).lastMessageTimeMs == 9900);
    // And what arrives now comes after all of it.
    CHECK(gets.AddMessage(MessageOf("now", 1, false)) && Order(gets, "", 2) == "newest now");

    // Unread there is unread here - and its reading is reported from here, when it is read here.
    Store fresh;
    CHECK(OpenWithChat(fresh));
    CHECK(fresh.ImportHistory(kChat, {RecordOf("u2", 2000, false, false), RecordOf("u1", 1000, false, false),
                                      RecordOf("r0", 500, false, true), RecordOf("mine", 1500, true, true)}) == 4);
    CHECK(Chat(fresh).unreadCount == 2 && !fresh.IsReadReported(kChat, "u1") && fresh.IsReadReported(kChat, "r0"));
    const std::vector<std::string> toReport = fresh.UnreadIncoming(kChat);
    CHECK(toReport.size() == 2);
    // Read on another device up to a mark: what comes from before the mark is read.
    Store marked;
    CHECK(OpenWithChat(marked));
    CHECK(marked.AddMessage(MessageOf("seen", 3000, false)) && marked.MarkReadElsewhere(kChat, 3000) == 1);
    CHECK(marked.ImportHistory(kChat, {RecordOf("old", 2000, false, false), RecordOf("newer", 3500, false, false)}) == 2);
    CHECK(Chat(marked).unreadCount == 1 && marked.IsReadReported(kChat, "old") && !marked.IsReadReported(kChat, "newer"));

    // What was deleted here does not come back from another device.
    Store deleted;
    CHECK(OpenWithChat(deleted));
    CHECK(deleted.AddMessage(MessageOf("gone", 1000, false)));
    UltraIMMessage removed;
    CHECK(deleted.RemoveMessage(kChat, "gone", removed));
    CHECK(deleted.ImportHistory(kChat, {RecordOf("gone", 1000, false), RecordOf("kept", 2000, false)}) == 1 &&
          Order(deleted) == "kept");
    // Nor what is no message: no id, no place.
    HistoryRecord nameless = RecordOf("", 3000, false), placeless = RecordOf("p", 0, false);
    CHECK(deleted.ImportHistory(kChat, {nameless, placeless}) == 0 && deleted.CountMessages(kChat) == 1);

    // Two messages at one place (from two devices) are never parted by a page's end.
    Store twins;
    CHECK(OpenWithChat(twins));
    CHECK(twins.ImportHistory(kChat, {RecordOf("t3", 3000, false), RecordOf("t2b", 2000, false), RecordOf("t2a", 2000, false),
                                      RecordOf("t1", 1000, false)}) == 4);
    std::vector<HistoryRecord> first = twins.HistoryPage(kChat, INT64_MAX, 0, 2, next);
    CHECK(first.size() == 3 && next == 2000);
    // (Within one place they stand as they were added; the page before one of them holds the other.)
    CHECK(Order(twins) == "t1 t2b t2a t3" && Order(twins, "t2a") == "t1 t2b" && Order(twins, "t2b") == "t1");
    CHECK(twins.HistoryPage(kChat, next, 0, 2, next).size() == 1 && next == 0);

    // A search finds the newest first by place - not what was brought last.
    UltraIMMessageSearch search;
    search.text = "m";
    search.limit = 2;
    UltraIMSearchPage found = gets.Search(search);
    CHECK(found.messages.size() == 2 && found.messages[0].clientMessageId == "m7" && found.messages[1].clientMessageId == "m6" &&
          !found.nextCursor.empty());
    search.cursor = found.nextCursor;
    found = gets.Search(search);
    CHECK(found.messages.size() == 2 && found.messages[0].clientMessageId == "m5" && found.messages[1].clientMessageId == "m4");
    // A cursor that is not one of ours - a row's number alone, as before places - finds nothing.
    for (const char* none : {"99999999", "99999999.", ".5", "9999.9999.1", "abc.1", "-1.1"}) {
        search.cursor = none;
        CHECK(gets.Search(search).messages.empty());
    }
    search.cursor = "99999999.99999999";        // (one of ours would: everything is before it)
    CHECK(gets.Search(search).messages.size() == 2);
    // The message with a link is found as one, brought over as it was.
    UltraIMMessageSearch links;
    links.kind = UltraIMSearchKind::Links;
    CHECK(gets.Search(links).messages.size() == 1 && gets.Search(links).messages[0].clientMessageId == "m2");
}

void TestAMessageForTheWay() {
    using namespace history_units;
    std::printf("  a message written for the way to another device, and read there\n");
    HistoryRecord record = RecordOf("id-1", 5000, false, false, "hello");
    record.message.replyTo.messageId = "id-0";
    record.message.isEdited = true;
    record.editedMs = 5500;
    record.message.type = UltraIMMessageType::Image;
    record.message.attachment.remoteUrl = "file-1";
    record.message.attachment.fileName = "photo.jpg";
    record.message.attachment.mimeType = "image/jpeg";
    record.message.attachment.fileSizeBytes = 123456;
    record.message.attachment.width = 800;
    record.message.attachment.height = 600;
    record.message.attachment.localPath = "/home/there/photo.jpg";       // where it is on that device: stays there
    record.message.attachment.thumbnailPath = "/home/there/photo.thumb";
    record.message.attachment.isDownloaded = true;
    record.fileHash = "abc123";
    const std::string picture(1000, '\x7f');
    const UltraCanvas::JSONValue json = HistoryRecordToJson(record, picture);
    const std::string text = UltraCanvas::JSON::Serialize(json);
    CHECK(text.find("/home/there") == std::string::npos);
    HistoryRecord back;
    std::string preview;
    CHECK(HistoryRecordFromJson(json, kChat, kOwner, back, preview));
    const UltraIMMessage& m = back.message;
    CHECK(m.conversationId == kChat && m.clientMessageId == "id-1" && m.senderId == kChat && m.senderName == "Bob" &&
          m.timestampMs == 5000 && m.text == "hello" && m.replyTo.messageId == "id-0" && m.isEdited && !m.isOwn &&
          m.type == UltraIMMessageType::Image && m.deliveryStatus == UltraIMDeliveryStatus::Sent);
    CHECK(back.place == 5000 && !back.readReported && back.editedMs == 5500 && back.fileHash == "abc123" && preview == picture);
    CHECK(m.attachment.remoteUrl == "file-1" && m.attachment.fileName == "photo.jpg" && m.attachment.mimeType == "image/jpeg" &&
          m.attachment.fileSizeBytes == 123456 && m.attachment.width == 800 && m.attachment.height == 600 &&
          m.attachment.localPath.empty() && m.attachment.thumbnailPath.empty() && !m.attachment.isDownloaded);
    // A heavy preview stays behind; the message comes without one.
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(record, std::string(kHistoryPreviewLimit + 1, 'x')), kChat, kOwner, back, preview) &&
          preview.empty());
    // The owner's own is what the owner sent - whoever it is said to be from decides, nothing beside it.
    HistoryRecord own = RecordOf("id-2", 6000, true);
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(own, ""), kChat, kOwner, back, preview) && back.message.isOwn &&
          back.readReported && !back.message.isEdited);
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(own, ""), kChat, "somebody else", back, preview) && !back.message.isOwn);
    // A notice in the chat comes as one.
    HistoryRecord notice = RecordOf("id-3", 7000, false);
    notice.message.type = UltraIMMessageType::SystemEvent;
    notice.message.notice = UltraIMNotice::MemberJoined;
    notice.message.noticeNames = {"Carol"};
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(notice, ""), kChat, kOwner, back, preview) &&
          back.message.type == UltraIMMessageType::SystemEvent && back.message.notice == UltraIMNotice::MemberJoined &&
          back.message.noticeNames.size() == 1 && back.message.noticeNames[0] == "Carol");

    // What is no message is none here.
    const auto refused = [&](const std::function<void(UltraCanvas::JSONValue&)>& change) {
        UltraCanvas::JSONValue changed = HistoryRecordToJson(record, picture);
        change(changed);
        HistoryRecord none;
        std::string nothing;
        return !HistoryRecordFromJson(changed, kChat, kOwner, none, nothing);
    };
    CHECK(!refused([](UltraCanvas::JSONValue&) {}));

    // Where a large file is stored comes with its message - and one that says nonsense costs the word, not the message.
    CHECK(HistoryRecordFromJson(json, kChat, kOwner, back, preview) && back.cloud.share.empty());
    HistoryRecord large = record;
    large.message.attachment.fileSizeBytes = 70 * kMiB;
    large.cloud.store = "folder";
    large.cloud.share = "word";
    large.cloud.key = Base64(std::vector<uint8_t>(kFileKeyBytes, 4));
    large.cloud.sealedBytes = SealedFileSize(70 * kMiB);
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(large, ""), kChat, kOwner, back, preview) &&
          back.cloud.store == "folder" && back.cloud.share == "word" && back.cloud.key == large.cloud.key &&
          back.cloud.sealedBytes == large.cloud.sealedBytes);
    large.cloud.sealedBytes += 1;
    CHECK(HistoryRecordFromJson(HistoryRecordToJson(large, ""), kChat, kOwner, back, preview) &&
          back.cloud.share.empty() && back.message.clientMessageId == "id-1");
    large.cloud.sealedBytes -= 1;

    // Into the record with its message, also when that was here before - and with nobody else's.
    {
        Store store;
        CHECK(OpenWithChat(store));
        HistoryRecord without = large;
        without.cloud = StoredCloudFile();
        StoredCloudFile kept;
        CHECK(store.ImportHistory(kChat, {without}) == 1 && !store.GetCloudFile(kChat, "file-1", kept));
        HistoryRecord other = large;            // the same message, said to be of another file
        other.message.attachment.remoteUrl = "file-2";
        other.cloud.share = "elsewhere";
        CHECK(store.ImportHistory(kChat, {other}) == 0 && !store.GetCloudFile(kChat, "file-2", kept));
        CHECK(store.ImportHistory(kChat, {large}) == 0 && store.GetCloudFile(kChat, "file-1", kept));
        CHECK(kept.state == CloudFileState::ThereForUs && kept.conversationId == kChat && kept.clientId == "id-1" &&
              kept.store == "folder" && kept.share == "word" && kept.key == large.cloud.key &&
              kept.sealedBytes == large.cloud.sealedBytes);
        // What is known here is not changed by another device's word.
        HistoryRecord changed = large;
        changed.cloud.share = "another";
        CHECK(store.ImportHistory(kChat, {changed}) == 0 && store.GetCloudFile(kChat, "file-1", kept) && kept.share == "word");
        // With the chat it goes - and a deleted message brings none back.
        CHECK(store.RemoveConversation(kChat) && !store.GetCloudFile(kChat, "file-1", kept));
        CHECK(store.ImportHistory(kChat, {large}) == 0 && !store.GetCloudFile(kChat, "file-1", kept));
    }

    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("id", UltraCanvas::JSONValue("")); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("id", UltraCanvas::JSONValue(std::string(200, 'i'))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("from", UltraCanvas::JSONValue("")); }));
    // A sender is a person's ID, a file's id what a sender makes: the preview's file is named by both.
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("from", UltraCanvas::JSONValue("../somewhere")); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("from", UltraCanvas::JSONValue("0123456789ABCDEF0123456789ABCDEF")); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) {
        UltraCanvas::JSONValue file = j["file"];
        file.Set("id", UltraCanvas::JSONValue("../somewhere"));
        j.Set("file", file);
    }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("at", UltraCanvas::JSONValue(static_cast<int64_t>(0))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("ts", UltraCanvas::JSONValue(static_cast<int64_t>(-5))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("type", UltraCanvas::JSONValue(static_cast<int64_t>(99))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("st", UltraCanvas::JSONValue(static_cast<int64_t>(99))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("text", UltraCanvas::JSONValue(std::string(kHistoryTextLimit + 1, 't'))); }));
    CHECK(refused([](UltraCanvas::JSONValue& j) { j.Set("file", UltraCanvas::JSONValue("none")); }));        // a picture of nothing
    CHECK(refused([](UltraCanvas::JSONValue& j) {
        UltraCanvas::JSONValue file = j["file"];
        file.Set("size", UltraCanvas::JSONValue(static_cast<int64_t>(-1)));
        j.Set("file", file);
    }));
    CHECK(refused([](UltraCanvas::JSONValue& j) {
        UltraCanvas::JSONValue file = j["file"];
        file.Set("preview", UltraCanvas::JSONValue(std::string(kHistoryPreviewLimit * 2, 'A')));
        j.Set("file", file);
    }));
    HistoryRecord none;
    CHECK(!HistoryRecordFromJson(UltraCanvas::JSONValue("text"), kChat, kOwner, none, preview) &&
          !HistoryRecordFromJson(json, "", kOwner, none, preview));

    // A conversation, in the list that goes before the messages.
    UltraIMConversation chat;
    chat.conversationId = kChat;
    chat.title = "Bob";
    chat.directContactId = kChat;
    chat.lastMessageTimeMs = 9000;
    UltraIMConversation read;
    int count = 0;
    CHECK(HistoryChatFromJson(HistoryChatToJson(chat, 42), read, count) && read.conversationId == kChat && read.title == "Bob" &&
          !read.isGroup && read.directContactId == kChat && read.lastMessageTimeMs == 9000 && count == 42);
    UltraIMConversation group;
    group.conversationId = std::string(kGroupPrefix) + "s0123";
    group.title = "Team";
    group.isGroup = true;
    group.memberIds = {kOwner, kChat};
    CHECK(HistoryChatFromJson(HistoryChatToJson(group, 7), read, count) && read.isGroup && read.memberIds.size() == 2 && count == 7);
    // A group's is a group's by its id; one person's names the person.
    UltraCanvas::JSONValue wrong = HistoryChatToJson(group, 7);
    wrong.Set("group", UltraCanvas::JSONValue(false));
    CHECK(!HistoryChatFromJson(wrong, read, count));
    wrong = HistoryChatToJson(chat, 1);
    wrong.Set("with", UltraCanvas::JSONValue(""));
    CHECK(!HistoryChatFromJson(wrong, read, count));
    wrong = HistoryChatToJson(chat, 1);
    wrong.Set("n", UltraCanvas::JSONValue(static_cast<int64_t>(-1)));
    CHECK(!HistoryChatFromJson(wrong, read, count));
    wrong = HistoryChatToJson(chat, 1);
    wrong.Set("id", UltraCanvas::JSONValue(""));
    CHECK(!HistoryChatFromJson(wrong, read, count));
}

void TestAPageOfTheHistory() {
    std::printf("  a page of the history: what one answer holds, and where the next one goes on\n");
    // As many as fit, newest first - at least one, however heavy.
    CHECK((HistoryCut({90, 80, 70, 60}, {10, 10, 10, 10}, 100) == 4));
    CHECK((HistoryCut({90, 80, 70, 60}, {10, 10, 10, 10}, 25) == 2));
    CHECK((HistoryCut({90, 80, 70, 60}, {10, 10, 10, 10}, 30) == 3));
    CHECK((HistoryCut({90, 80, 70, 60}, {500, 10, 10, 10}, 25) == 1));
    CHECK((HistoryCut({}, {}, 25) == 0 && HistoryCut({90}, {10}, 0) == 1));
    // Never between two messages of one place: the cut steps back to where the place begins ...
    CHECK((HistoryCut({90, 80, 80, 60}, {10, 10, 10, 10}, 25) == 1));
    CHECK((HistoryCut({90, 80, 80, 80, 60}, {10, 10, 10, 10, 10}, 35) == 1));
    CHECK((HistoryCut({90, 80, 80, 60}, {10, 10, 10, 10}, 30) == 3));
    // ... and where more stand at one place than fit, they all go, this once.
    CHECK((HistoryCut({90, 90, 90, 60}, {10, 10, 10, 10}, 15) == 3));
    CHECK((HistoryCut({90, 90, 90}, {10, 10, 10}, 15) == 3));
    // Where a chat goes on: before the place the answer names - while that gets on.
    CHECK(HistoryGoesOn(0, 5000) == 5000 && HistoryGoesOn(5000, 3000) == 3000);
    CHECK(HistoryGoesOn(5000, 0) == 0 && HistoryGoesOn(0, 0) == 0);
    CHECK(HistoryGoesOn(5000, 5000) == 0 && HistoryGoesOn(5000, 6000) == 0 && HistoryGoesOn(5000, -1) == 0);
    // The list of chats, asked for from an index on.
    CHECK(HistoryListGoesOn(0, 100) == 100 && HistoryListGoesOn(100, 200) == 200);
    CHECK(HistoryListGoesOn(0, 0) == 0 && HistoryListGoesOn(100, 100) == 0 && HistoryListGoesOn(100, 50) == 0);
    // However many a device asks for at once, it is given a page.
    CHECK(HistoryLimit(5) == 5 && HistoryLimit(0) == 1 && HistoryLimit(-3) == 1 &&
          HistoryLimit(kHistoryPageLimit) == kHistoryPageLimit && HistoryLimit(1000000) == kHistoryPageLimit);
}

// Who is given how much of the history (DirectHistory.h: HistoryGivingFor):
// what was written since a device was linked is its own; what was written
// before, only by the owner's word - which the main device takes as given
// for a device it linked itself a moment ago.
void TestWhoIsGivenTheHistory() {
    std::printf("  who is given the history: since a device was linked, all of it - from before, by the owner's word\n");
    const int64_t linked = 5000000, window = 900000;
    HistoryAsker phone;
    phone.linkedMs = linked;
    phone.added = true;
    // Since it was linked: whoever is asked, whenever.
    phone.since = linked;
    CHECK(HistoryGivingFor(phone, false, linked + 99 * window, window) == HistoryGiving::Give);
    phone.since = linked + 1;
    CHECK(HistoryGivingFor(phone, true, linked + 99 * window, window) == HistoryGiving::Give);
    // From before - all of it, or a moment before it was linked: the main device gives it to a device it linked
    // just now, and takes that as the owner's word ...
    for (int64_t since : {int64_t{0}, linked - 1}) {
        phone.since = since;
        CHECK(HistoryGivingFor(phone, true, linked, window) == HistoryGiving::GiveAndAllow);
        CHECK(HistoryGivingFor(phone, true, linked + window, window) == HistoryGiving::GiveAndAllow);
        // ... not later, not a device that is not the main one, and not by a clock that is before the linking.
        CHECK(HistoryGivingFor(phone, true, linked + window + 1, window) == HistoryGiving::Ask);
        CHECK(HistoryGivingFor(phone, false, linked + 1, window) == HistoryGiving::Ask);
        CHECK(HistoryGivingFor(phone, true, linked - 1, window) == HistoryGiving::Ask);
    }
    // A device that did not come by being linked - one that became the main device by recovery - is given
    // nothing of before unasked, however new it is.
    HistoryAsker recovered = phone;
    recovered.added = false;
    recovered.since = 0;
    CHECK(HistoryGivingFor(recovered, true, linked + 1, window) == HistoryGiving::Ask);
    CHECK(HistoryGivingFor(recovered, false, linked + 1, window) == HistoryGiving::Ask);
    recovered.since = linked;
    CHECK(HistoryGivingFor(recovered, false, linked + 1, window) == HistoryGiving::Give);
    // What the owner allowed, as far back as that - whenever, and on a device that is not the main one too.
    phone.allowed = 0;
    phone.since = 0;
    CHECK(HistoryGivingFor(phone, false, linked + 99 * window, window) == HistoryGiving::Give);
    phone.allowed = 3000000;
    phone.since = 3000000;
    CHECK(HistoryGivingFor(phone, false, linked + 99 * window, window) == HistoryGiving::Give);
    phone.since = 2999999;
    CHECK(HistoryGivingFor(phone, false, linked + 99 * window, window) == HistoryGiving::Ask);
    CHECK(HistoryGivingFor(phone, true, linked + 1, window) == HistoryGiving::GiveAndAllow);
    // A device of which this one does not know since when it is linked: asked first, whatever it asks for.
    HistoryAsker unknown;
    unknown.added = true;
    for (int64_t since : {int64_t{0}, int64_t{1}, linked}) {
        unknown.since = since;
        CHECK(HistoryGivingFor(unknown, true, 1, window) == HistoryGiving::Ask);
        CHECK(HistoryGivingFor(unknown, false, linked, window) == HistoryGiving::Ask);
    }
    unknown.allowed = 0;
    CHECK(HistoryGivingFor(unknown, false, linked, window) == HistoryGiving::Give);
}

// A chat read on another of the owner's devices: read here too, up to the
// message the mark names - what is still on its way to this device included,
// and nothing written after it.
void TestAReadMarkFromAnotherDevice() {
    std::printf("  a chat read on another device is read here, up to the mark\n");
    Store store;
    std::string error;
    CHECK(store.Open(":memory:", "direct", error));
    UltraIMConversation chat;
    chat.conversationId = "0123456789abcdef0123456789abcdef";
    chat.title = "Bob";
    store.UpsertConversation(chat);
    const auto add = [&](const std::string& id, int64_t ts, bool own) {
        UltraIMMessage m;
        m.conversationId = chat.conversationId;
        m.clientMessageId = id;
        m.senderId = own ? "me" : chat.conversationId;
        m.timestampMs = ts;
        m.type = UltraIMMessageType::Text;
        m.text = id;
        m.isOwn = own;
        return store.AddMessage(m);
    };
    const auto unread = [&]() {
        UltraIMConversation now;
        return store.GetConversation(chat.conversationId, now) ? now.unreadCount : -1;
    };
    CHECK(add("a", 1000, false) && add("b", 2000, false) && add("c", 3000, false) && add("mine", 2500, true));
    CHECK(unread() == 3 && store.NewestIncomingMs(chat.conversationId) == 3000);
    // Read there up to "b": two fewer here, and those two are not reported again.
    CHECK(store.MarkReadElsewhere(chat.conversationId, 2000) == 2 && unread() == 1);
    CHECK(store.IsReadReported(chat.conversationId, "a") && store.IsReadReported(chat.conversationId, "b"));
    CHECK(!store.IsReadReported(chat.conversationId, "c"));
    // Said twice, it changes nothing more.
    CHECK(store.MarkReadElsewhere(chat.conversationId, 2000) == 0 && unread() == 1);
    // A message from before the mark that gets here after it: read already.
    CHECK(add("late", 1500, false) && unread() == 1 && store.IsReadReported(chat.conversationId, "late"));
    // One written after it is new.
    CHECK(add("new", 4000, false) && unread() == 2 && !store.IsReadReported(chat.conversationId, "new"));
    // A mark that comes late does not take the newer one back.
    CHECK(store.MarkReadElsewhere(chat.conversationId, 500) == 0);
    CHECK(add("late2", 1800, false) && unread() == 2 && store.IsReadReported(chat.conversationId, "late2"));
    // What is left to report to its sender is what was not read there.
    const std::vector<std::string> toReport = store.UnreadIncoming(chat.conversationId);
    CHECK(toReport.size() == 2 && toReport[0] == "c" && toReport[1] == "new");
    // Another chat has no mark.
    UltraIMConversation other;
    other.conversationId = "fedcba9876543210fedcba9876543210";
    store.UpsertConversation(other);
    UltraIMMessage m;
    m.conversationId = other.conversationId;
    m.clientMessageId = "x";
    m.senderId = other.conversationId;
    m.timestampMs = 100;
    m.type = UltraIMMessageType::Text;
    CHECK(store.AddMessage(m));
    UltraIMConversation now;
    CHECK(store.GetConversation(other.conversationId, now) && now.unreadCount == 1);
    // No mark at all, and none below nothing.
    CHECK(store.MarkReadElsewhere(other.conversationId, 0) == 0 && store.MarkReadElsewhere(other.conversationId, -5) == 0);
    CHECK(store.GetConversation(other.conversationId, now) && now.unreadCount == 1);

    // How far a mark may reach: as said, but not past a little after now.
    const int64_t at = 1000000000;
    CHECK(ReadMarkWithin(at - 1, at) == at - 1 && ReadMarkWithin(at, at) == at);
    CHECK(ReadMarkWithin(at + kReadMarkSlackMs + 1, at) == at + kReadMarkSlackMs);
    CHECK(ReadMarkWithin(at + int64_t(365) * 24 * 3600 * 1000, at) == at + kReadMarkSlackMs);
    CHECK(ReadMarkWithin(0, at) == 0 && ReadMarkWithin(-1, at) == 0);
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

// ============================================================================
// LINKING A DEVICE, END TO END
// Two ChatCubes of one ID: the main device, and one that is linked to it
// through the relay's pairing.
// ============================================================================

ProviderTimings LinkTimings() {
    ProviderTimings t = Quick();
    t.linkPollMs = 100;
    t.sessionCheckMs = 400;
    t.linkAckTimeoutMs = 1500;      // a copy sent over a link and not confirmed is sent again soon
    return t;
}

// A ChatCube with no ID: started, not signed in.
bool Fresh(Person& p, const std::string& name, const fs::path& base) {
    if (p.provider) p.provider->Shutdown();
    p.provider = std::make_unique<DirectProvider>(name);
    p.provider->SetTimings(LinkTimings());
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / name);
    return static_cast<bool>(p.provider->Initialize(config, p.events.Sink()));
}

bool WaitLink(const std::function<void(UltraIMDeviceLinkCallback)>& start, UltraIMDeviceLink& out,
              UltraIMResult* result = nullptr) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    start([&](const UltraIMResult& r, const UltraIMDeviceLink& link) {
        std::lock_guard<std::mutex> lock(mutex);
        out = link;
        ok = r.success;
        if (result) *result = r;
        else if (!r) std::fprintf(stderr, "  link call failed: %s\n", r.message.c_str());
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
    return ok;
}

bool LinkReaches(Person& p, UltraIMDeviceLinkStep step, int seconds = 20) {
    const bool reached = WaitUntil([&]() { return p.provider->GetDeviceLink().step == step; }, seconds);
    if (!reached) {
        const UltraIMDeviceLink at = p.provider->GetDeviceLink();
        std::fprintf(stderr, "  the pairing is at step %d (%s), not %d\n", static_cast<int>(at.step),
                     at.errorText.c_str(), static_cast<int>(step));
    }
    return reached;
}

bool Confirm(Person& p, bool yes = true) {
    UltraIMResult r;
    return WaitResult([&](UltraIMResultCallback cb) { p.provider->ConfirmDeviceLink(yes, cb); }, r) && r;
}

// The new device signs in with what the pairing left it.
bool SignInLinked(Person& fresh, const std::string& name) {
    fresh.login = UltraIMCredentials();
    fresh.login.loginType = UltraIMLoginType::KeyPair;
    fresh.login.displayName.clear();
    UltraIMResult r;
    const bool answered = WaitResult([&](UltraIMResultCallback cb) { fresh.provider->SignIn(fresh.login, cb); }, r);
    if (!answered || !r) std::fprintf(stderr, "  %s did not sign in: %s\n", name.c_str(), r.message.c_str());
    fresh.id = fresh.provider->GetLocalUserId();
    return answered && r;
}

// `fresh`, which has no ID, linked to the ID of `main` by the pairing code,
// the number compared on both; then signed in.
bool LinkByCode(Person& main, Person& fresh, const std::string& name, const fs::path& base,
                const std::string& relayUrl) {
    UltraIMDeviceLink shown, joined;
    if (!Fresh(fresh, name, base)) return false;
    if (!WaitLink([&](UltraIMDeviceLinkCallback cb) { fresh.provider->StartDeviceLink(relayUrl, "Phone", cb); }, shown))
        return false;
    UltraIMDeviceLinkRequest request;
    request.code = shown.code;
    if (!WaitLink([&](UltraIMDeviceLinkCallback cb) { main.provider->JoinDeviceLink(request, cb); }, joined))
        return false;
    if (!LinkReaches(main, UltraIMDeviceLinkStep::Compare) || !LinkReaches(fresh, UltraIMDeviceLinkStep::Compare))
        return false;
    if (main.provider->GetDeviceLink().number != fresh.provider->GetDeviceLink().number) return false;
    if (!Confirm(main) || !Confirm(fresh)) return false;
    if (!LinkReaches(main, UltraIMDeviceLinkStep::Done) || !LinkReaches(fresh, UltraIMDeviceLinkStep::Done))
        return false;
    return SignInLinked(fresh, name);
}

bool Has(Person& p, const std::string& chat, const std::string& text) {
    for (const UltraIMMessage& m : History(p, chat)) {
        if (m.text == text) return true;
    }
    return false;
}

std::vector<UltraIMDevice> DevicesOfOwner(Person& p) {
    std::vector<UltraIMDevice> out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    p.provider->FetchDevices([&](const UltraIMResult&, const std::vector<UltraIMDevice>& devices) {
        std::lock_guard<std::mutex> lock(mutex);
        out = devices;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

void TestASecondDeviceIsLinkedAndChats(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a second device is linked, by its code and a number, and chats\n");
    Person alice, bob, phone;
    CHECK(alice.Join("LinkAlice", relayUrl, base, LinkTimings()) && bob.Join("LinkBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(Say(alice, bob.id, "before the phone"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "before the phone"); }));

    // The new device shows a code and a QR code; nothing of an ID is on it.
    CHECK(Fresh(phone, "LinkAlicePhone", base));
    UltraIMDeviceLink shown;
    CHECK(WaitLink([&](UltraIMDeviceLinkCallback cb) { phone.provider->StartDeviceLink(relayUrl, "  Phone ", cb); },
                   shown));
    CHECK(shown.step == UltraIMDeviceLinkStep::Waiting && shown.isNewDevice && shown.deviceName == "Phone");
    CHECK(shown.code.size() == 9 && shown.code[4] == '-' && shown.expiresAtMs > NowMs());
    LinkQr qr;
    CHECK(LinkQr::FromText(shown.qrText, qr) && qr.relay == relayUrl);
    CHECK(phone.provider->GetLocalUserId().empty() && !phone.provider->HasStoredSession());

    // The main device joins with the code as a person types it.
    UltraIMDeviceLinkRequest request;
    request.code = " " + std::string(1, static_cast<char>(std::tolower(shown.code[0]))) + shown.code.substr(1) + " ";
    UltraIMDeviceLink joined;
    CHECK(WaitLink([&](UltraIMDeviceLinkCallback cb) { alice.provider->JoinDeviceLink(request, cb); }, joined));
    CHECK(joined.step == UltraIMDeviceLinkStep::Waiting && !joined.isNewDevice);
    CHECK(LinkReaches(alice, UltraIMDeviceLinkStep::Compare) && LinkReaches(phone, UltraIMDeviceLinkStep::Compare));
    const UltraIMDeviceLink onMain = alice.provider->GetDeviceLink(), onPhone = phone.provider->GetDeviceLink();
    CHECK(onMain.number.size() == 6 && onMain.number == onPhone.number && onMain.deviceName == "Phone");
    // Until the owner says so, nothing is linked: the ID's list is as it was.
    Nap(600);
    CHECK(alice.provider->GetOwnDevices().seq == 1 && RelayCount(base, alice.id) == "1");
    CHECK(alice.provider->GetDeviceLink().step == UltraIMDeviceLinkStep::Compare);

    CHECK(Confirm(alice) && Confirm(phone));
    CHECK(LinkReaches(alice, UltraIMDeviceLinkStep::Done) && LinkReaches(phone, UltraIMDeviceLinkStep::Done));
    CHECK(phone.provider->GetDeviceLink().accountName == "LinkAlice");
    CHECK(alice.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::DeviceLinkChange && e.deviceLink.step == UltraIMDeviceLinkStep::Done;
    }));
    // The pairing is gone from the relay, and the list has the new device.
    const DeviceListState mine = alice.provider->GetOwnDevices();
    CHECK(mine.seq == 2 && mine.devices.size() == 2 && mine.mainDevice == alice.provider->GetDeviceId());
    CHECK(WaitUntil([&]() { return RelayHead(base, alice.id) == mine.head; }));

    // It signs in - as the same ID, with a key of its own, and without the ID's.
    CHECK(phone.provider->HasStoredSession());
    CHECK(SignInLinked(phone, "LinkAlicePhone"));
    CHECK(phone.id == alice.id && phone.provider->IsLinkedDevice() && !alice.provider->IsLinkedDevice());
    const std::string phoneDevice = phone.provider->GetDeviceId();
    CHECK(phoneDevice.size() == 16 && phoneDevice != alice.provider->GetDeviceId() && mine.Has(phoneDevice));
    CHECK(WaitUntil([&]() { return phone.provider->GetOwnDevices().head == mine.head; }));
    // Its vault holds whose it is - the ID's public key - and no ID key.
    std::string idKey, whose;
    VaultOf(HomeOf(base, "LinkAlicePhone"), "LinkAlicePhone").Use([&](UltraVault::DeviceKeyVault& v) {
        v.Retrieve("identity", idKey);
        v.Retrieve("linked", whose);
    });
    CHECK(idKey.empty() && whose.find(alice.id) != std::string::npos);
    CHECK(whose.find(Base64(IdentityOf(HomeOf(base, "LinkAlice"), "LinkAlice").signPublic)) != std::string::npos);
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM sessions WHERE user_id='" + alice.id + "' AND device='" +
                              phoneDevice + "'") == "1");

    // What its owner sees of the two, on either.
    for (Person* device : {&alice, &phone}) {
        CHECK(WaitUntil([&]() {
            const std::vector<UltraIMDevice> listed = DevicesOfOwner(*device);
            return listed.size() == 2 && listed[1].name == "Phone";
        }));
        const std::vector<UltraIMDevice> listed = DevicesOfOwner(*device);
        CHECK(listed.size() == 2 && listed[0].isMain && !listed[1].isMain);
        CHECK(listed[0].deviceId == alice.provider->GetDeviceId() && listed[1].deviceId == phoneDevice);
        CHECK(listed[0].isThisDevice == (device == &alice) && listed[1].isThisDevice == (device == &phone));
        CHECK(listed[1].addedMs > 0);
    }

    // Somebody who writes to the ID reaches both devices...
    CHECK(Say(bob, alice.id, "to both of you"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "to both of you") && Has(phone, bob.id, "to both of you"); }));
    CHECK(bob.provider->DevicesOf(alice.id).seq == 2 && bob.provider->DevicesOf(alice.id).Has(phoneDevice));
    // ...and the linked device writes as the ID, with its own key.
    CHECK(Say(phone, bob.id, "from the phone"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "from the phone"); }));

    // Started again, it is the same device of the same ID.
    phone.provider->Shutdown();
    CHECK(Start(phone, "LinkAlicePhone", base, ""));
    CHECK(phone.id == alice.id && phone.provider->GetDeviceId() == phoneDevice && phone.provider->IsLinkedDevice());
    CHECK(Say(bob, alice.id, "after its restart"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "after its restart") && Has(alice, bob.id, "after its restart"); }));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// A message by its text, as one device has it in a chat.
bool Find(Person& p, const std::string& chat, const std::string& text, UltraIMMessage& out) {
    for (const UltraIMMessage& m : History(p, chat)) {
        if (m.text == text) {
            out = m;
            return true;
        }
    }
    return false;
}

void TestWhatTheOwnerWritesIsOnAllTheirDevices(const std::string& relayUrl, const fs::path& base) {
    std::printf("  what the owner writes on one device is theirs on the other\n");
    Person alice, bob, carol, phone;
    CHECK(alice.Join("OwnAlice", relayUrl, base, LinkTimings()) && bob.Join("OwnBob", relayUrl, base, Quick()) &&
          carol.Join("OwnCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    // Bob follows Alice's list before she links anything: he has written to her.
    CHECK(Say(bob, alice.id, "hello Alice"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "hello Alice"); }));
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).seq == 1; }));
    alice.events.Clear();
    CHECK(LinkByCode(alice, phone, "OwnAlicePhone", base, relayUrl));
    const std::string phoneDevice = phone.provider->GetDeviceId();
    // Her main device says that a device was linked, and which.
    CHECK(alice.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::DevicesChange && e.contactId == phoneDevice;
    }));
    // And in Bob's chat with her there is one line about it - once.
    CHECK(WaitUntil([&]() {
        for (const UltraIMMessage& m : History(bob, alice.id)) {
            if (m.notice == UltraIMNotice::DeviceLinked) return true;
        }
        return false;
    }));
    int lines = 0;
    for (const UltraIMMessage& m : History(bob, alice.id)) {
        if (m.type != UltraIMMessageType::SystemEvent) continue;
        ++lines;
        CHECK(m.notice == UltraIMNotice::DeviceLinked && m.noticeNames.size() == 1 && !m.isOwn);
        CHECK(m.text.find("linked a new device") != std::string::npos);
    }
    CHECK(lines == 1);

    // Written on the main device: on the phone it is her own message, in the same chat.
    CHECK(Say(alice, bob.id, "from the desk"));
    UltraIMMessage onPhone, onDesk, atBob;
    CHECK(WaitUntil([&]() { return Find(phone, bob.id, "from the desk", onPhone) && Find(bob, alice.id, "from the desk", atBob); }));
    CHECK(Find(alice, bob.id, "from the desk", onDesk));
    CHECK(onPhone.isOwn && onPhone.senderId == alice.id && onPhone.conversationId == bob.id);
    CHECK(onPhone.clientMessageId == onDesk.clientMessageId && onPhone.clientMessageId == atBob.clientMessageId);
    CHECK(!atBob.isOwn && History(phone, alice.id).empty());       // not a chat with herself
    // Bob's ChatCube confirms it to both of her devices.
    CHECK(WaitUntil([&]() {
        return Find(phone, bob.id, "from the desk", onPhone) && Find(alice, bob.id, "from the desk", onDesk) &&
               onPhone.deliveryStatus == UltraIMDeliveryStatus::Delivered &&
               onDesk.deliveryStatus == UltraIMDeliveryStatus::Delivered;
    }));

    // Written on the phone: the same on the main device.
    CHECK(Say(phone, bob.id, "from the phone"));
    CHECK(WaitUntil([&]() { return Find(alice, bob.id, "from the phone", onDesk) && Has(bob, alice.id, "from the phone"); }));
    CHECK(onDesk.isOwn && onDesk.senderId == alice.id && onDesk.conversationId == bob.id);
    // Bob has each once, from her - whichever device she wrote on.
    int fromHer = 0;
    for (const UltraIMMessage& m : History(bob, alice.id))
        fromHer += m.senderId == alice.id && !m.isOwn && m.type == UltraIMMessageType::Text ? 1 : 0;
    CHECK(fromHer == 2);
    // Carol is not Bob: nothing of this is in her chat, on either device.
    CHECK(!Has(carol, alice.id, "from the desk") && !Has(phone, carol.id, "from the desk"));

    // Changed on one device, changed on the other - and at Bob's.
    CHECK(alice.provider->EditMessage(bob.id, onPhone.clientMessageId, "from the desk, corrected"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "from the desk, corrected") && Has(bob, alice.id, "from the desk, corrected"); }));
    CHECK(!Has(phone, bob.id, "from the desk"));
    // Taken back on the phone: gone from the main device too, and from Bob's.
    CHECK(Find(phone, bob.id, "from the phone", onPhone));
    CHECK(phone.provider->DeleteMessage(bob.id, onPhone.clientMessageId, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return !Has(alice, bob.id, "from the phone") && !Has(bob, alice.id, "from the phone"); }));
    // What Bob wrote is not hers to change from another device either: a
    // copy that says so is not followed (the check is the sender's, as ever).
    CHECK(Has(alice, bob.id, "hello Alice") && Has(bob, alice.id, "hello Alice"));

    // A file: the phone gets the message, and then the file itself.
    const fs::path file = base / "own-notes.bin";
    const std::vector<uint8_t> bytes = WritePattern(file, 70 * 1024, 5);
    UltraIMSendOptions options;
    options.clientMessageId = "own-file-1";
    CHECK(alice.provider->SendFile(bob.id, UltraCanvas::PathToUtf8(file), options));
    for (Person* reader : {&phone, &bob}) {
        const std::string chat = reader == &phone ? bob.id : alice.id;
        UltraIMAttachment got;
        CHECK(WaitUntil([&]() {
            for (const UltraIMMessage& m : History(*reader, chat)) {
                if (m.clientMessageId == "own-file-1") return true;
            }
            return false;
        }));
        CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
            reader->provider->DownloadAttachment(chat, "own-file-1", cb);
        }, got, 40));
        CHECK(got.isDownloaded && ReadBytes(got.localPath) == bytes);
    }
    for (const UltraIMMessage& m : History(phone, bob.id)) {
        if (m.clientMessageId == "own-file-1") CHECK(m.isOwn && m.attachment.fileName == "own-notes.bin");
    }

    // A group, made on the main device: the phone is in it, and what either
    // writes there is on the other.
    UltraIMConversation team;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice.provider->CreateGroup("Team", {bob.id, carol.id}, cb);
    }, team));
    CHECK(WaitUntil([&]() { return !ChatOf(phone, team.conversationId).conversationId.empty() &&
                                   !ChatOf(bob, team.conversationId).conversationId.empty() &&
                                   !ChatOf(carol, team.conversationId).conversationId.empty(); }));
    CHECK(Say(alice, team.conversationId, "team, from the desk"));
    CHECK(WaitUntil([&]() {
        return Find(phone, team.conversationId, "team, from the desk", onPhone) &&
               Has(bob, team.conversationId, "team, from the desk") && Has(carol, team.conversationId, "team, from the desk");
    }));
    CHECK(onPhone.isOwn && onPhone.conversationId == team.conversationId);
    CHECK(Say(phone, team.conversationId, "team, from the phone"));
    CHECK(WaitUntil([&]() {
        return Find(alice, team.conversationId, "team, from the phone", onDesk) &&
               Has(bob, team.conversationId, "team, from the phone") && Has(carol, team.conversationId, "team, from the phone");
    }));
    CHECK(onDesk.isOwn);
    CHECK(Say(carol, team.conversationId, "hello team"));
    CHECK(WaitUntil([&]() { return Has(phone, team.conversationId, "hello team") && Has(alice, team.conversationId, "hello team"); }));

    // What needs the ID's key is the main device's, and the phone says so.
    // (Making a group is not among it: a linked device signs for itself - part "groups".)
    UltraIMResult refused;
    UltraIMDeviceLinkRequest request;
    request.code = "ABCD-EFGH";
    UltraIMDeviceLink link;
    CHECK(!WaitLink([&](UltraIMDeviceLinkCallback cb) { phone.provider->JoinDeviceLink(request, cb); }, link, &refused));
    CHECK(refused.code == UltraIMResultCode::PermissionDenied);
    // (Calling is not among them: a linked device calls - part "calls".)
    CHECK(phone.provider->CanCall(bob.id, false) == UltraRtc_GetCapabilities().audio);
    UltraIMResult recovery;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->SetRecoveryEnabled(true, cb); }, recovery));
    CHECK(recovery.code == UltraIMResultCode::PermissionDenied);

    // Nothing waits for a device that has it: each copy for her own device
    // was confirmed, and is gone from the record of the one that wrote it.
    Nap(1500);
    alice.provider->Shutdown();
    phone.provider->Shutdown();
    for (const char* name : {"OwnAlice", "OwnAlicePhone"}) {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, name);
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), name, error, KeyOfStore(home, name)));
        CHECK(!store.HasOutbox("", alice.id) && store.CountKeptOutbox(alice.id) == 0);
        // (What is kept for Bob's device until he reads it is another matter:
        // he confirmed each of these too.)
        store.Close();
    }
    bob.provider->Shutdown();
    carol.provider->Shutdown();
}

void TestARequestReachesEveryDevice(const std::string& relayUrl, const fs::path& base) {
    std::printf("  somebody who is not let in reaches every device, through the main one\n");
    Person alice, dave, phone;
    CHECK(alice.Join("AskAlice", relayUrl, base, LinkTimings()) && dave.Join("AskDave", relayUrl, base, Quick()));
    CHECK(ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "AskAlicePhone", base, relayUrl));
    const std::string phoneDevice = phone.provider->GetDeviceId();

    // Dave knows her ID and writes. He is shown one device of hers - the
    // main one - and not how many she has.
    UltraIMConversation chat;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { dave.provider->AddContact(alice.id, cb); }, chat));
    CHECK(Say(dave, alice.id, "may I write to you?"));
    CHECK(WaitUntil([&]() { return Has(alice, dave.id, "may I write to you?"); }));
    const DeviceListState shown = dave.provider->DevicesOf(alice.id);
    CHECK(shown.devices.size() == 1 && shown.Has(alice.provider->GetDeviceId()) && !shown.Has(phoneDevice));
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE sender='" + dave.id + "' AND device='" +
                              phoneDevice + "'") == "0");
    // The phone has his words all the same - passed on by the main device,
    // as his: a request, to be answered there too.
    UltraIMMessage asked;
    CHECK(WaitUntil([&]() { return Find(phone, dave.id, "may I write to you?", asked); }));
    CHECK(!asked.isOwn && asked.senderId == dave.id);
    CHECK(ChatOf(phone, dave.id).isRequest && ChatOf(alice, dave.id).isRequest);

    // She accepts on the phone: accepted on the main device too - told by
    // the phone, sealed, not by the relay.
    UltraIMResult accepted;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->AcceptRequest(dave.id, cb); }, accepted) && accepted);
    CHECK(WaitUntil([&]() { return !ChatOf(alice, dave.id).isRequest && !ChatOf(alice, dave.id).conversationId.empty(); }));
    CHECK(!ChatOf(phone, dave.id).isRequest);
    // From then on he writes to both, and sees how many devices she has.
    CHECK(WaitUntil([&]() { return dave.provider->DevicesOf(alice.id).devices.size() == 2; }));
    CHECK(Say(dave, alice.id, "thank you"));
    CHECK(WaitUntil([&]() { return Has(alice, dave.id, "thank you") && Has(phone, dave.id, "thank you"); }));
    CHECK(WaitUntil([&]() {
        return RelayText(base, "SELECT COUNT(*) AS x FROM sends WHERE key LIKE 'stranger:" + dave.id + "%'") != "";
    }));
    // And she answers from either.
    CHECK(Say(phone, dave.id, "you are welcome"));
    CHECK(WaitUntil([&]() { return Has(dave, alice.id, "you are welcome") && Has(alice, dave.id, "you are welcome"); }));

    alice.provider->Shutdown();
    dave.provider->Shutdown();
    phone.provider->Shutdown();
}

RelayResponse Call(RelayClient& client, const char* method, const std::string& path, const JSONValue* body) {
    struct Wait {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        RelayResponse out;
    };
    auto wait = std::make_shared<Wait>();
    client.Request(method, path, body, [wait](const RelayResponse& r) {
        std::lock_guard<std::mutex> lock(wait->mutex);
        wait->out = r;
        wait->done = true;
        wait->cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(wait->mutex);
    wait->cv.wait_for(lock, std::chrono::seconds(20), [&] { return wait->done; });
    return wait->out;
}

// A linked device of somebody's ID driven by hand, not by a ChatCube: what a
// device that fell into the wrong hands - its key, its place on the ID's
// list - can send its owner's other devices.
struct RogueDevice {
    Identity device = NewKey();
    Store store;
    Sessions sessions{store};
    RelayClient relay;
    std::string user;
    DeviceListState list;
    std::vector<uint8_t> idKey;                 // its ID's key, and that key's word for this device
    std::string cert;
    int number = 0;

    // Direct links, with signalling of its own making (StartSignalling).
    LinkManager links;
    std::mutex mutex;
    std::map<std::string, int> answers;         // "<a link's session>|<device>" -> signals that device sent back
    std::vector<std::string> said;              // what came over its links
    std::string lastSession;
    // How its signals are signed and addressed - as they should be, or not.
    struct Forge {
        const Identity* signer = nullptr;       // another key than this device's own
        std::string asDevice;                   // "fd": another device than this one
        std::string signedFor;                  // the device the signature names, when not the one it is sent to
    } forge;

    ~RogueDevice() {
        links.CloseAll();
        relay.Stop();
    }

    // `to` is a device's address. Signed with this device's key and naming
    // both devices - unless `forge` says otherwise.
    void Signal(const std::string& to, const std::string& kind, const std::string& session, const std::string& data) {
        const std::string toUser = UserOfAddress(to), td = DeviceOfAddress(to);
        const std::string fd = forge.asDevice.empty() ? IdOf(device) : forge.asDevice;
        JSONValue payload = JSONValue::MakeObject();
        payload.Set("d", JSONValue(data));
        payload.Set("s", JSONValue(Sign(forge.signer ? *forge.signer : device,
                                        SignalMessage(user, fd, toUser, forge.signedFor.empty() ? td : forge.signedFor,
                                                      session, kind, data))));
        payload.Set("fd", JSONValue(fd));
        payload.Set("td", JSONValue(td));
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("type", JSONValue("signal"));
        frame.Set("to", JSONValue(toUser));
        frame.Set("kind", JSONValue(kind));
        frame.Set("session", JSONValue(session));
        frame.Set("payload", payload);
        {
            std::lock_guard<std::mutex> lock(mutex);
            lastSession = session;
        }
        relay.SendFrame(frame);
    }
    bool StartSignalling() {
        links.SetLocalUserId(DeviceAddress(user, IdOf(device)));
        links.sendSignal = [this](const std::string& to, const std::string& kind, const std::string& session,
                                  const std::string& data) { Signal(to, kind, session, data); };
        links.onMessage = [this](const std::string&, const std::string& text) {
            std::lock_guard<std::mutex> lock(mutex);
            said.push_back(text);
        };
        relay.onFrame = [this](const JSONValue& frame) {
            if (frame["type"].GetString() != "signal") return;
            const JSONValue& payload = frame["payload"];
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++answers[frame["session"].GetString() + "|" + payload["fd"].GetString()];
            }
            // (The relay hands a signal to every device of the ID: this one's are its own.)
            if (payload["td"].GetString() != IdOf(device)) return;
            links.HandleSignal(DeviceAddress(frame["from"].GetString(), payload["fd"].GetString()),
                               frame["kind"].GetString(), frame["session"].GetString(), payload["d"].GetString());
        };
        relay.StartSocket();
        return WaitUntil([this]() { return relay.IsSocketOpen(); });
    }
    // How many signals came back for the link begun last - from anybody, or from one device.
    int Answers(const std::string& fromDevice = std::string()) {
        std::lock_guard<std::mutex> lock(mutex);
        int n = 0;
        for (const auto& entry : answers) {
            if (entry.first.compare(0, lastSession.size() + 1, lastSession + "|") != 0) continue;
            if (fromDevice.empty() || entry.first.substr(lastSession.size() + 1) == fromDevice) n += entry.second;
        }
        return n;
    }
    bool Heard(const std::string& part) {
        std::lock_guard<std::mutex> lock(mutex);
        for (const std::string& text : said) {
            if (text.find(part) != std::string::npos) return true;
        }
        return false;
    }
    // `body`, sealed for the device `toDevice` of somebody else and sent over
    // the link with it, as a ChatCube sends a copy.
    bool SayOverLink(const std::string& toUser, const std::string& toDevice, const std::vector<uint8_t>& theirKey,
                     const JSONValue& body, const std::string& id) {
        const std::string address = DeviceAddress(toUser, toDevice);
        if (!sessions.HasSession(address)) {
            JSONValue ask = JSONValue::MakeObject();
            JSONValue ids = JSONValue::MakeArray();
            ids.Append(JSONValue(toUser));
            ask.Set("ids", ids);
            const RelayResponse keys = Call(relay, "POST", "/v1/prekeys/query", &ask);
            if (!sessions.TakePrekeys(address, theirKey, keys.body["prekeys"][toUser][toDevice])) return false;
        }
        Envelope e;
        std::string error;
        const int64_t now = NowMs();
        if (!sessions.Seal(device, user, theirKey, address, kDirectConversation, id, now, now,
                           UltraCanvas::JSON::Serialize(body), e, error))
            return false;
        UltraCanvas::JSONParseResult parsed;
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("t", JSONValue("env"));
        frame.Set("env", UltraCanvas::JSON::Parse(e.ToJson(), &parsed));
        return links.Send(address, UltraCanvas::JSON::Serialize(frame));
    }

    // Linked to the ID of `main`, through the pairing, as any device is.
    bool LinkTo(Person& main, const std::string& url) {
        std::string error;
        if (!store.Open(":memory:", "direct", error)) return false;
        relay.SetBaseUrl(url);
        NewDeviceLink link;
        if (!link.Begin(device, "Rogue", error)) return false;
        const RelayResponse opened = Call(relay, "POST", "/v1/link", nullptr);
        const std::string id = opened.body["link_id"].GetString(), token = opened.body["token"].GetString();
        if (!opened.Ok() || id.empty()) return false;
        std::vector<std::string> toSend = {link.Hello()};
        UltraIMDeviceLinkRequest request;
        request.code = opened.body["code"].GetString();
        UltraIMDeviceLink joined;
        int64_t read = 0;
        bool asked = false, confirmed = false;
        for (int round = 0; round < 200 && !link.HasGrant(); ++round) {
            JSONValue body = JSONValue::MakeObject();
            body.Set("token", JSONValue(token));
            body.Set("after", JSONValue(read));
            if (!toSend.empty()) {
                body.Set("frame", JSONValue(toSend.front()));
                toSend.erase(toSend.begin());
            }
            const RelayResponse r = Call(relay, "POST", "/v1/link/" + id, &body);
            if (!r.Ok()) return false;
            for (const auto& frame : r.body["frames"].GetElements()) {
                if (!link.Take(frame.GetString(), toSend, error)) return false;
            }
            read = r.body["next"].GetInteger(read);
            if (!asked) {
                asked = true;
                if (!WaitLink([&](UltraIMDeviceLinkCallback cb) { main.provider->JoinDeviceLink(request, cb); }, joined))
                    return false;
            }
            if (!confirmed && link.GetStep() == LinkStep::Compare &&
                main.provider->GetDeviceLink().step == UltraIMDeviceLinkStep::Compare) {
                if (main.provider->GetDeviceLink().number != link.Number()) return false;
                link.Confirm();
                if (!Confirm(main)) return false;
                confirmed = true;
            }
            if (toSend.empty()) Nap(100);
        }
        if (!link.HasGrant()) return false;
        user = link.Grant().userId;
        if (FollowDeviceList(user, link.Grant().idKey, link.Grant().entries, list, error) != DeviceListStep::Followed)
            return false;
        idKey = link.Grant().idKey;
        for (const DeviceEntry& entry : link.Grant().entries) {
            if (entry.device == IdOf(device)) cert = entry.cert;
        }
        // Signed in, with the device's own key, and its keys for new sessions left.
        JSONValue who = JSONValue::MakeObject();
        who.Set("user_id", JSONValue(user));
        const std::string nonce = Call(relay, "POST", "/v1/login/challenge", &who).body["nonce"].GetString();
        JSONValue login = who;
        login.Set("device", JSONValue(IdOf(device)));
        login.Set("nonce", JSONValue(nonce));
        login.Set("signature", JSONValue(Sign(device, LoginMessage(nonce, IdOf(device)))));
        const RelayResponse in = Call(relay, "POST", "/v1/login", &login);
        if (!in.Ok()) return false;
        relay.SetToken(in.body["token"].GetString());
        PrekeyBundle own;
        JSONValue publish = JSONValue::MakeObject();
        if (!sessions.OwnPrekeys(device, NowMs(), own, error)) return false;
        publish.Set("prekeys", own.ToJson());
        return Call(relay, "PUT", "/v1/prekeys", &publish).Ok();
    }

    // `body`, sealed for the device `to` of the same ID. The relay's answer.
    int Send(const std::string& to, const JSONValue& body, const std::string& messageId = std::string()) {
        const std::string id = messageId.empty() ? "rogue-" + std::to_string(++number) : messageId;
        const std::string address = DeviceAddress(user, to);
        const std::vector<uint8_t> key = list.KeyOf(to);
        if (key.empty()) return -1;
        if (!sessions.HasSession(address)) {
            JSONValue ask = JSONValue::MakeObject();
            JSONValue ids = JSONValue::MakeArray();
            ids.Append(JSONValue(user));
            ask.Set("ids", ids);
            const RelayResponse keys = Call(relay, "POST", "/v1/prekeys/query", &ask);
            if (!sessions.TakePrekeys(address, key, keys.body["prekeys"][user][to])) return -1;
        }
        Envelope e;
        std::string error;
        const int64_t now = NowMs();
        if (!sessions.Seal(device, user, key, address, kDirectConversation, id, now, now,
                           UltraCanvas::JSON::Serialize(body), e, error))
            return -1;
        JSONValue m = JSONValue::MakeObject();
        m.Set("to", JSONValue(user));
        m.Set("device", JSONValue(to));
        m.Set("message_id", JSONValue(id));
        m.Set("conversation", JSONValue(kDirectConversation));
        m.Set("envelope", JSONValue(e.ToJson()));
        JSONValue all = JSONValue::MakeArray();
        all.Append(m);
        JSONValue post = JSONValue::MakeObject();
        post.Set("messages", all);
        return Call(relay, "POST", "/v1/messages", &post).status;
    }

    static JSONValue Text(const std::string& text) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("text"));
        body.Set("text", JSONValue(text));
        body.Set("sender_name", JSONValue("Bob"));
        return body;
    }
    static JSONValue Own(const std::string& peer, const JSONValue& inner, const std::string& via = std::string()) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("own"));
        body.Set("peer", JSONValue(peer));
        if (!via.empty()) body.Set("via", JSONValue(via));
        body.Set("body", inner);
        return body;
    }
};

// What a linked device can make its owner's other devices believe. It is one
// of the owner's devices: what it says the owner wrote, they take for the
// owner's. But it is not anybody else: it cannot put words into a contact's
// mouth - only the main device passes somebody's words on, and those of
// somebody who is not let in - nor change what a contact wrote, nor let
// somebody in by any word but "accept".
void TestALinkedDeviceSpeaksForItsOwnerOnly(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a linked device speaks for its owner, and for nobody else\n");
    Person alice, bob, eve, phone;
    CHECK(alice.Join("RogueAlice", relayUrl, base, LinkTimings()) && bob.Join("RogueBob", relayUrl, base, Quick()) &&
          eve.Join("RogueEve", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(Say(bob, alice.id, "what Bob really wrote"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "what Bob really wrote"); }));
    CHECK(LinkByCode(alice, phone, "RogueAlicePhone", base, relayUrl));
    RogueDevice rogue;
    CHECK(rogue.LinkTo(alice, relayUrl));
    CHECK(rogue.user == alice.id && WaitUntil([&]() { return alice.provider->GetOwnDevices().devices.size() == 3; }));
    CHECK(WaitUntil([&]() { return phone.provider->GetOwnDevices().seq == 3; }));
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();

    // It is the owner's device: what it says she wrote is hers, on the others.
    CHECK(rogue.Send(mainDevice, RogueDevice::Own(bob.id, RogueDevice::Text("as Alice, from the third device"))) == 200);
    UltraIMMessage taken;
    CHECK(WaitUntil([&]() { return Find(alice, bob.id, "as Alice, from the third device", taken); }));
    CHECK(taken.isOwn && taken.senderId == alice.id);

    // Words of Bob's, as if the main device had passed them on - to the main
    // device itself, and to the phone: not from the main device, not taken.
    for (const std::string& to : {mainDevice, phoneDevice}) {
        CHECK(rogue.Send(to, RogueDevice::Own(bob.id, RogueDevice::Text("Bob never wrote this"), "main")) == 200);
        // And plainly, as a message from him: it comes from her ID, so it is hers or nothing.
        CHECK(rogue.Send(to, RogueDevice::Text("nor this")) == 200);
    }
    // Words of somebody she has not let in, the same way: no request appears.
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(eve.id, RogueDevice::Text("let me in"), "main")) == 200);
    // What Bob wrote, changed and taken back in his name: an edit and a
    // delete are the sender's own, and the sender here is the owner.
    UltraIMMessage real;
    CHECK(Find(alice, bob.id, "what Bob really wrote", real));
    JSONValue edit = JSONValue::MakeObject();
    edit.Set("type", JSONValue("edit"));
    edit.Set("id", JSONValue(real.clientMessageId));
    edit.Set("text", JSONValue("what Bob never wrote"));
    JSONValue ids = JSONValue::MakeArray();
    ids.Append(JSONValue(real.clientMessageId));
    JSONValue remove = JSONValue::MakeObject();
    remove.Set("type", JSONValue("delete"));
    remove.Set("ids", ids);
    CHECK(rogue.Send(mainDevice, RogueDevice::Own(bob.id, edit)) == 200);
    CHECK(rogue.Send(mainDevice, RogueDevice::Own(bob.id, remove)) == 200);
    // A chat with herself, and a copy that names nobody.
    CHECK(rogue.Send(mainDevice, RogueDevice::Own(alice.id, RogueDevice::Text("to myself"))) == 200);
    CHECK(rogue.Send(mainDevice, RogueDevice::Own("", RogueDevice::Text("to nobody"))) == 200);
    // The last of it has arrived when this has: a copy that does hold.
    CHECK(rogue.Send(mainDevice, RogueDevice::Own(bob.id, RogueDevice::Text("the last word"))) == 200);
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(bob.id, RogueDevice::Text("the last word"))) == 200);
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "the last word") && Has(phone, bob.id, "the last word"); }));
    Nap(1000);

    for (Person* device : {&alice, &phone}) {
        CHECK(!Has(*device, bob.id, "Bob never wrote this") && !Has(*device, bob.id, "nor this"));
        CHECK(History(*device, alice.id).empty() && History(*device, eve.id).empty());
        CHECK(ChatOf(*device, eve.id).conversationId.empty());
        for (const UltraIMMessage& m : History(*device, bob.id)) {
            CHECK(m.text != "to nobody" && m.text != "to myself");
            // Whatever is in Bob's chat from him, he wrote.
            if (!m.isOwn && m.type == UltraIMMessageType::Text) CHECK(m.text == "what Bob really wrote");
        }
    }
    CHECK(Has(alice, bob.id, "what Bob really wrote") && !Has(alice, bob.id, "what Bob never wrote"));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    eve.provider->Shutdown();
    phone.provider->Shutdown();
}

// Three devices of one ID: each learns of the others, and each has what any
// of them writes.
void TestThreeDevicesOfOneId(const std::string& relayUrl, const fs::path& base) {
    std::printf("  three devices of one ID\n");
    Person alice, bob, phone, tablet;
    CHECK(alice.Join("PassAlice", relayUrl, base, LinkTimings()) && bob.Join("PassBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "PassAlicePhone", base, relayUrl));
    CHECK(LinkByCode(alice, tablet, "PassAliceTablet", base, relayUrl));
    CHECK(alice.provider->GetOwnDevices().devices.size() == 3);
    // The phone learns of the tablet (its owner's list moved on), and says so.
    CHECK(WaitUntil([&]() { return phone.provider->GetOwnDevices().seq == 3; }));
    CHECK(phone.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::DevicesChange && e.contactId == tablet.provider->GetDeviceId();
    }));
    // A device that was just linked has its owner's contacts - from the
    // relay's list of them, read at its first sign-in - and their chats.
    CHECK(WaitUntil([&]() { return !ChatOf(tablet, bob.id).conversationId.empty(); }));
    CHECK(!ChatOf(tablet, bob.id).isRequest);
    // All three have what one writes.
    CHECK(Say(tablet, bob.id, "from the tablet"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "from the tablet") && Has(phone, bob.id, "from the tablet") &&
                                   Has(bob, alice.id, "from the tablet"); }));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
    tablet.provider->Shutdown();
}

// ============================================================================
// A DEVICE TAKEN OUT (DirectDevicesOut.cpp)
// ============================================================================

bool WaitGone(Person& p, std::string* why = nullptr, int seconds = 30) {
    UltraIMEvent gone;
    const bool told = p.events.WaitFor([](const UltraIMEvent& e) { return e.type == UltraIMEventType::AccountGone; },
                                       &gone, seconds);
    if (why) *why = gone.errorText;
    return told;
}

bool VaultHolds(const fs::path& home, const std::string& name, const char* item) {
    std::string kept;
    VaultOf(home, name).Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve(item, kept); });
    return !kept.empty();
}

bool HasNotice(Person& p, const std::string& chat, UltraIMNotice notice) {
    for (const UltraIMMessage& m : History(p, chat)) {
        if (m.type == UltraIMMessageType::SystemEvent && m.notice == notice) return true;
    }
    return false;
}

UltraIMResult Removed(Person& main, const std::string& device, bool erase) {
    UltraIMResult r;
    WaitResult([&](UltraIMResultCallback cb) { main.provider->RemoveDevice(device, erase, cb); }, r);
    return r;
}

// How many copies wait at the relay for one device of somebody.
std::string Waiting(const fs::path& base, const std::string& user, const std::string& device) {
    return RelayText(base, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + user + "' AND device='" + device +
                               "'");
}

// The list of `user`'s devices as `who` has it, once it is at `seq`.
DeviceListState ListOf(Person& who, const std::string& user, int64_t seq) {
    CHECK(WaitUntil([&]() { return who.provider->DevicesOf(user).seq == seq; }));
    return who.provider->DevicesOf(user);
}

// The main device removes a linked one: it is off the ID's list, nobody
// seals for it, and the device itself - running, connected - learns so and
// is no device of the ID any more. Its chats stay, and are there again when
// the same ID is linked to it again.
void TestADeviceIsRemovedAndCanComeBack(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a device is removed on the main device, and learns so\n");
    Person alice, bob, laptop;
    CHECK(alice.Join("OutAlice", relayUrl, base, LinkTimings()) && bob.Join("OutBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, laptop, "OutAliceLaptop", base, relayUrl));
    const fs::path home = HomeOf(base, "OutAliceLaptop");
    const std::string laptopDevice = laptop.provider->GetDeviceId(), mainDevice = alice.provider->GetDeviceId();
    CHECK(Say(bob, alice.id, "while the laptop is hers"));
    CHECK(WaitUntil([&]() { return Has(laptop, bob.id, "while the laptop is hers"); }));
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 2; }));

    // Who may: the main device, and not about itself; a linked device removes nobody.
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { laptop.provider->RemoveDevice(mainDevice, false, cb); }, r) &&
          r.code == UltraIMResultCode::PermissionDenied);
    CHECK(Removed(alice, mainDevice, false).code == UltraIMResultCode::InvalidArgument);
    CHECK(!Removed(alice, "0123456789abcdef", false));
    CHECK(alice.provider->GetOwnDevices().seq == 2 && laptop.provider->GetOwnDevices().devices.size() == 2);

    laptop.events.Clear();
    CHECK(Removed(alice, laptopDevice, false));
    // On the list, signed by the ID: the laptop is out and stays out.
    const DeviceListState list = alice.provider->GetOwnDevices();
    CHECK(list.seq == 3 && list.devices.size() == 1 && !list.Has(laptopDevice) && list.WasRemoved(laptopDevice));
    CHECK(DevicesOfOwner(alice).size() == 1);
    // The laptop is told at once - its connection ended, it asked why - and
    // believes it because the list says so.
    std::string why;
    CHECK(WaitGone(laptop, &why) && why.find("removed") != std::string::npos && why.find("deleted") == std::string::npos);
    CHECK(laptop.provider->GetLocalUserId().empty() && !laptop.provider->HasStoredSession());
    CHECK(laptop.provider->GetConnectionState() == UltraIMConnectionState::Disconnected);
    CHECK(!VaultHolds(home, "OutAliceLaptop", "linked") && !VaultHolds(home, "OutAliceLaptop", "device"));
    // Not asked to erase: the chats are kept on it.
    CHECK(fs::exists(home / "direct.sqlite3") && VaultHolds(home, "OutAliceLaptop", "store-key"));

    // Bob's ChatCube follows her list: one device, a line in the chat, and
    // what he writes is sealed for that one alone.
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 1; }));
    CHECK(WaitUntil([&]() { return HasNotice(bob, alice.id, UltraIMNotice::DeviceRemoved); }));
    CHECK(Say(bob, alice.id, "after the laptop went"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "after the laptop went"); }));
    CHECK(Say(alice, bob.id, "and from me"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "and from me"); }));
    Nap(500);
    CHECK(Waiting(base, alice.id, laptopDevice) == "0");
    // With the key it had, it is let in no more: by hand, as somebody who took it would.
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM sessions WHERE user_id='" + alice.id + "' AND device='" +
                              laptopDevice + "'") == "0");

    // The same computer, linked again: another device to everybody (a new
    // key), and its owner's chats are still on it.
    CHECK(LinkByCode(alice, laptop, "OutAliceLaptop", base, relayUrl));
    CHECK(laptop.id == alice.id && laptop.provider->GetDeviceId() != laptopDevice);
    CHECK(alice.provider->GetOwnDevices().seq == 4 && alice.provider->GetOwnDevices().devices.size() == 2);
    CHECK(Has(laptop, bob.id, "while the laptop is hers") && !Has(laptop, bob.id, "after the laptop went"));
    CHECK(Say(bob, alice.id, "back on the laptop"));
    CHECK(WaitUntil([&]() { return Has(laptop, bob.id, "back on the laptop"); }));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    laptop.provider->Shutdown();
}

// "Erase": the device deletes its chats as well. And chats that were kept
// are their ID's - another ID that comes to the computer does not get them.
void TestARemovedDeviceDeletesItsChatsWhenAsked(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a removed device deletes its chats when asked; kept chats are their ID's alone\n");
    Person alice, bob, carol, phone, tablet;
    CHECK(alice.Join("EraseAlice", relayUrl, base, LinkTimings()) && bob.Join("EraseBob", relayUrl, base, Quick()) &&
          carol.Join("EraseCarol", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1) && ListSettled(carol, 1));
    CHECK(LinkByCode(alice, phone, "ErasePhone", base, relayUrl));
    CHECK(LinkByCode(alice, tablet, "EraseTablet", base, relayUrl));
    CHECK(Say(bob, alice.id, "kept until it is erased"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "kept until it is erased") &&
                                   Has(tablet, bob.id, "kept until it is erased"); }));
    const fs::path phoneHome = HomeOf(base, "ErasePhone"), tabletHome = HomeOf(base, "EraseTablet");
    CHECK(fs::exists(phoneHome / "direct.sqlite3"));

    // The phone was offline when it was removed: it learns at its next start.
    const std::string phoneDevice = phone.provider->GetDeviceId();
    phone.provider->Shutdown();
    CHECK(Removed(alice, phoneDevice, true));
    std::string why;
    phone.events.Clear();
    CHECK(!Start(phone, "ErasePhone", base, std::string(), false, &why));
    CHECK(why.find("deleted") != std::string::npos);
    CHECK(WaitGone(phone) && phone.provider->GetLocalUserId().empty());
    CHECK(!fs::exists(phoneHome / "direct.sqlite3") && !fs::exists(phoneHome / "media"));
    CHECK(!VaultHolds(phoneHome, "ErasePhone", "store-key") && !VaultHolds(phoneHome, "ErasePhone", "linked"));
    // A start after that: a ChatCube with no ID.
    CHECK(!Start(phone, "ErasePhone", base, std::string(), false, &why) && !phone.provider->HasStoredSession());

    // The tablet is removed without it, keeps Alice's chats - and is then
    // linked to Carol's ID: hers begin empty.
    tablet.events.Clear();
    CHECK(Removed(alice, tablet.provider->GetDeviceId(), false) && WaitGone(tablet));
    CHECK(fs::exists(tabletHome / "direct.sqlite3"));
    CHECK(LinkByCode(carol, tablet, "EraseTablet", base, relayUrl));
    CHECK(tablet.id == carol.id && History(tablet, bob.id).empty());
    CHECK(ChatOf(tablet, bob.id).conversationId.empty());

    for (Person* p : {&alice, &bob, &carol, &phone, &tablet}) p->provider->Shutdown();
}

// "Sign out of this device": a linked device takes itself off the list,
// with its own key - the main device need not be there.
void TestADeviceSignsItselfOutOfItsId(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a linked device signs itself out\n");
    Person alice, bob, phone;
    CHECK(alice.Join("LeaveAlice", relayUrl, base, LinkTimings()) && bob.Join("LeaveBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "LeavePhone", base, relayUrl));
    const fs::path home = HomeOf(base, "LeavePhone");
    const std::string phoneDevice = phone.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 2; }));
    // The main device does not sign out: it holds the ID's key.
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LeaveDevice(false, cb); }, r) && !r);
    CHECK(alice.provider->GetOwnDevices().seq == 2);

    // The main device is away: the phone needs nobody's leave.
    alice.provider->Shutdown();
    phone.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LeaveDevice(true, cb); }, r) && r);
    std::string why;
    CHECK(WaitGone(phone, &why) && why.find("signed this device out") != std::string::npos);
    CHECK(phone.provider->GetLocalUserId().empty() && !phone.provider->HasStoredSession());
    CHECK(!VaultHolds(home, "LeavePhone", "linked") && !fs::exists(home / "direct.sqlite3"));
    // The entry is the device's own - "leave", signed with its key - and the ID's list has it.
    CHECK(RelayCount(base, alice.id) == "3");
    CHECK(RelayText(base, "SELECT entry AS x FROM device_log WHERE user_id='" + alice.id + "' AND seq=3")
              .find("\"action\":\"leave\"") != std::string::npos);
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 1; }));
    CHECK(WaitUntil([&]() { return HasNotice(bob, alice.id, UltraIMNotice::DeviceRemoved); }));
    // The main device, back, takes the list as it is now.
    CHECK(alice.Back() && ListSettled(alice, 3));
    CHECK(alice.provider->GetOwnDevices().devices.size() == 1 && alice.provider->GetOwnDevices().WasRemoved(phoneDevice));

    // Shut down a second time - it was away before it came back: signed out
    // then too, with nothing of the relay's coming in any more.
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Connected);
    alice.provider->Shutdown();
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Disconnected);
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// A relay can lock a device out. It cannot make one forget its ID, or
// delete its chats: that takes the ID's own word, which a relay cannot write.
void TestARelayAloneMakesNoDeviceForget(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a relay that says \"removed\" without the ID's word is not believed\n");
    Person alice, bob, phone;
    CHECK(alice.Join("LieAlice", relayUrl, base, LinkTimings()) && bob.Join("LieBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "LiePhone", base, relayUrl));
    const fs::path home = HomeOf(base, "LiePhone");
    const std::string phoneDevice = phone.provider->GetDeviceId();
    CHECK(Say(bob, alice.id, "what the phone keeps"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "what the phone keeps"); }));

    // The relay's own record says the phone was taken out, and ends its
    // sign-in - with no entry of the ID that says so.
    const auto lie = [&]() {
        return Sql(base / "relay.sqlite3",
                   {"UPDATE devices SET removed_at=1 WHERE user_id='" + alice.id + "' AND device='" + phoneDevice + "'",
                    "DELETE FROM sessions WHERE user_id='" + alice.id + "' AND device='" + phoneDevice + "'"});
    };
    // While it runs: its connection is ended (a restart of the relay would do that too).
    phone.events.Clear();
    CHECK(lie());
    phone.provider->Shutdown();
    std::string why;
    CHECK(!Start(phone, "LiePhone", base, std::string(), false, &why));
    CHECK(why.find("cannot show that your ID said so") != std::string::npos);
    // Nothing was forgotten: the ID is still on the device, and its chats.
    CHECK(phone.provider->GetLocalUserId() == alice.id);
    CHECK(VaultHolds(home, "LiePhone", "linked") && VaultHolds(home, "LiePhone", "device"));
    CHECK(fs::exists(home / "direct.sqlite3"));
    CHECK(!phone.events.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::AccountGone; }));
    // The relay says the truth again: the phone is back, with what it had.
    CHECK(Sql(base / "relay.sqlite3", {"UPDATE devices SET removed_at=NULL WHERE user_id='" + alice.id +
                                       "' AND device='" + phoneDevice + "'"}));
    CHECK(Start(phone, "LiePhone", base, std::string()));
    CHECK(phone.provider->GetDeviceId() == phoneDevice && Has(phone, bob.id, "what the phone keeps"));

    // A list that is somebody else's - signed, but not by Alice's ID - or
    // that ends before the removal: the same.
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// ============================================================================
// LOGGED OUT AT THE RELAY
// ============================================================================

// Somebody whose e-mail address the relay has confirmed.
bool JoinWithEmail(Person& p, const std::string& name, const std::string& email, const std::string& relayUrl,
                   const fs::path& base) {
    p.provider = std::make_unique<DirectProvider>(name);
    p.provider->SetTimings(LinkTimings());
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / name);
    if (!p.provider->Initialize(config, p.events.Sink())) return false;
    p.login.loginType = UltraIMLoginType::KeyPair;
    p.login.server = relayUrl;
    p.login.displayName = name;
    p.login.createAccount = true;
    p.login.email = email;
    UltraIMResult r;
    if (!WaitResult([&](UltraIMResultCallback cb) { p.provider->SignIn(p.login, cb); }, r) || !r) return false;
    p.id = p.provider->GetLocalUserId();
    p.login.createAccount = false;
    p.login.server.clear();
    p.login.email.clear();
    const std::string link = OutboxLink(base / "outbox.jsonl", email, 1);
    // (The relay tells ChatCube a moment later that it may chat now.)
    return link.find("/confirm-email?token=") != std::string::npos && OpenLink(link) == 200 &&
           WaitUntil([&]() { return !FetchProfile(*p.provider).waitsForEmail; });
}

// ============================================================================
// THE ID ON A COMPUTER THAT IS NONE OF ITS DEVICES
// ============================================================================

// The folder of a ChatCube that is not running, copied to another computer as
// it was before devices had keys: the ID, its chats, the password that
// protects them - and neither a device's key nor a list of devices. Whichever
// of the two computers started first with a ChatCube that knows devices is
// the ID's main device; the other one is this copy.
void CopyFromBeforeDevices(const fs::path& from, const fs::path& to, const std::string& name,
                           const std::string& password = std::string()) {
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    fs::copy(from, to, fs::copy_options::recursive, ec);
    CHECK(!ec);
    std::string storeKey, left;
    CHECK(VaultOf(to, name).UseWithPassphrase(password, [&](UltraVault::DeviceKeyVault& v) {
        v.Remove("device");
        v.Retrieve("device", left);
        v.Retrieve("store-key", storeKey);
    }) == UltraVault::UnlockStatus::Ok);
    CHECK(left.empty());
    const std::vector<uint8_t> bytes = FromBase64(storeKey);
    Store store;
    std::string error;
    CHECK(store.Open(UltraCanvas::PathToUtf8(to / "direct.sqlite3"), name, error,
                     std::make_shared<const UltraCryptSecureBuffer>(bytes.data(), bytes.size())));
    store.SetSetting("own_devices", std::string());
    store.Close();
}

// The ChatCube in `base`/`name`, started: refused, and it knows why - it
// asks for no password again and shows what it has.
bool StartsNotListed(Person& p, const std::string& name, const fs::path& base, const std::string& relayUrl,
                     const std::string& password = std::string()) {
    if (!Fresh(p, name, base)) return false;
    UltraIMCredentials login;
    login.loginType = UltraIMLoginType::KeyPair;
    login.server = relayUrl;
    login.password = password;
    UltraIMResult r;
    if (!WaitResult([&](UltraIMResultCallback cb) { p.provider->SignIn(login, cb); }, r) || r) return false;
    p.id = p.provider->GetLocalUserId();
    p.login = login;
    p.login.password.clear();
    const UltraIMDeviceSafety safety = p.provider->GetDeviceSafety();
    // (By a list it began on its own it would be the main device.)
    return safety.isNotListedHere && !safety.isMainDevice && !safety.isLinkedDevice &&
           r.message.find("main device is another computer") != std::string::npos;
}

// `linkSent`: whether the relay said that the link is on its way.
UltraIMResult StartRecovering(Person& p, const std::string& relayUrl, const std::string& address,
                              UltraIMRecoveryAnswer& answer, bool* linkSent = nullptr) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    UltraIMResult result;
    p.provider->StartRecovery(relayUrl, address, [&](const UltraIMResult& r, const UltraIMRecoveryChallenge& c) {
        std::lock_guard<std::mutex> lock(mutex);
        result = r;
        answer.server = relayUrl;
        answer.recoveryId = c.recoveryId;
        if (linkSent) *linkSent = c.linkSent;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    CHECK(cv.wait_for(lock, std::chrono::seconds(15), [&]() { return done; }));
    return result;
}

UltraIMResult Recovered(Person& p, const UltraIMRecoveryAnswer& answer) {
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { p.provider->FinishRecovery(answer, cb); }, r));
    return r;
}

// The ID and its chats are on two computers. The one that is not on the ID's
// list is linked to it as it is: it gives up the ID's key, and keeps its
// chats, its password and what was written on it meanwhile.
void TestAComputerThatHasTheIdIsLinked(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a computer that has the ID and is not on its list is linked, and keeps its chats\n");
    const std::string name = "TwinAlice", password = "correct horse battery";
    const fs::path other = base / "twin-link", home = HomeOf(other, name);
    Person alice, bob, carol, twin;
    CHECK(alice.Join(name, relayUrl, base, LinkTimings()) && bob.Join("TwinBob", relayUrl, base, Quick()));
    CHECK(carol.Join("TwinCarol", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(Say(alice, bob.id, "on both computers"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "on both computers"); }));
    UltraIMProtectionChange change;
    change.protection = UltraIMSignInProtection::Password;
    change.newPassword = password;
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SetSignInProtection(change, cb); }, r) && r);
    alice.provider->Shutdown();
    CopyFromBeforeDevices(HomeOf(base, name), home, name, password);
    CHECK(Fresh(alice, name, base));
    alice.login.password = password;
    CHECK(alice.Back());
    // A device that is let in recovers nothing and is linked to nothing.
    CHECK(!alice.provider->GetDeviceSafety().isNotListedHere);
    UltraIMDeviceLink shown;
    CHECK(!WaitLink([&](UltraIMDeviceLinkCallback cb) { alice.provider->StartDeviceLink(relayUrl, "X", cb); }, shown, &r));

    CHECK(StartsNotListed(twin, name, other, relayUrl, password));
    CHECK(twin.id == alice.id && Has(twin, bob.id, "on both computers"));
    CHECK(Say(twin, bob.id, "written while it was not let in"));

    // Somebody else's main device takes it for one of theirs: nothing changes here.
    const auto pair = [&](Person& main) {
        UltraIMDeviceLink fresh, joined;
        if (!WaitLink([&](UltraIMDeviceLinkCallback cb) { twin.provider->StartDeviceLink(relayUrl, "Laptop", cb); }, fresh))
            return false;
        UltraIMDeviceLinkRequest request;
        request.code = fresh.code;
        request.password = &main == &alice ? password : std::string();
        return WaitLink([&](UltraIMDeviceLinkCallback cb) { main.provider->JoinDeviceLink(request, cb); }, joined) &&
               LinkReaches(main, UltraIMDeviceLinkStep::Compare) && LinkReaches(twin, UltraIMDeviceLinkStep::Compare) &&
               Confirm(main) && Confirm(twin);
    };
    CHECK(pair(carol));
    CHECK(LinkReaches(twin, UltraIMDeviceLinkStep::Failed));
    CHECK(twin.provider->GetDeviceLink().errorText.find("another ChatCube ID") != std::string::npos);
    CHECK(twin.provider->GetLocalUserId() == alice.id && !twin.provider->IsLinkedDevice());
    CHECK(twin.provider->GetDeviceSafety().isNotListedHere && Has(twin, bob.id, "on both computers"));

    // Called off: as it was, and it may be tried again.
    CHECK(WaitLink([&](UltraIMDeviceLinkCallback cb) { twin.provider->StartDeviceLink(relayUrl, "Laptop", cb); }, shown));
    twin.provider->CancelDeviceLink();
    CHECK(!twin.provider->IsLinkedDevice() && twin.provider->GetDeviceSafety().isNotListedHere);

    CHECK(pair(alice));
    CHECK(LinkReaches(alice, UltraIMDeviceLinkStep::Done) && LinkReaches(twin, UltraIMDeviceLinkStep::Done));
    // (No password asked for again: it is open.)
    CHECK(twin.Back());
    CHECK(twin.id == alice.id && twin.provider->IsLinkedDevice() && !twin.provider->GetDeviceSafety().isNotListedHere);
    CHECK(ListSettled(twin, 2) && twin.provider->GetOwnDevices().mainDevice == alice.provider->GetDeviceId());
    // Its owner is not told of the main device as of one that was just linked.
    CHECK(!twin.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::DevicesChange && e.contactId == alice.provider->GetDeviceId();
    }));
    CHECK(Has(twin, bob.id, "on both computers"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "written while it was not let in"); }));
    CHECK(Say(bob, alice.id, "to the two of you"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "to the two of you") && Has(twin, bob.id, "to the two of you"); }));

    // Started again it is that device: behind its password, without the ID's key.
    twin.provider->Shutdown();
    std::string idKey, whose;
    CHECK(VaultOf(home, name).UseWithPassphrase(password, [&](UltraVault::DeviceKeyVault& v) {
        v.Retrieve("identity", idKey);
        v.Retrieve("linked", whose);
    }) == UltraVault::UnlockStatus::Ok);
    CHECK(idKey.empty() && whose.find(alice.id) != std::string::npos);
    CHECK(Fresh(twin, name, other));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { twin.provider->SignIn(twin.login, cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput);
    twin.login.password = password;
    CHECK(twin.Back() && twin.provider->IsLinkedDevice() && Has(twin, bob.id, "on both computers"));
    for (Person* p : {&alice, &bob, &carol, &twin}) p->provider->Shutdown();
}

// The same two computers, and the owner wants the other one to be the main
// device: the ID is recovered there, as on a computer without one - and what
// the computer has stays. Recovery was never turned on: the ID's key, which
// is there, and the link are enough.
void TestAComputerThatHasTheIdIsRecovered(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a computer that has the ID and is not on its list recovers it, and is the main device\n");
    const std::string name = "TwinDora";
    const fs::path other = base / "twin-recover", outbox = base / "outbox.jsonl";
    Person dora, bob, emil, twin;
    CHECK(JoinWithEmail(dora, name, "dora@example.org", relayUrl, base) && bob.Join("TwinBert", relayUrl, base, Quick()));
    CHECK(JoinWithEmail(emil, "TwinEmil", "emil@example.org", relayUrl, base));
    CHECK(Befriend(dora, bob) && ListSettled(dora, 1));
    CHECK(Say(dora, bob.id, "on both computers"));
    CHECK(WaitUntil([&]() { return Has(bob, dora.id, "on both computers"); }));
    dora.provider->Shutdown();
    CopyFromBeforeDevices(HomeOf(base, name), HomeOf(other, name), name);
    CHECK(Fresh(dora, name, base) && dora.Back());
    const std::string firstDevice = dora.provider->GetDeviceId();
    UltraIMRecoveryAnswer answer;
    CHECK(!StartRecovering(dora, relayUrl, "dora@example.org", answer));        // it is let in

    CHECK(StartsNotListed(twin, name, other, relayUrl));
    CHECK(twin.id == dora.id && Has(twin, bob.id, "on both computers"));
    CHECK(Say(twin, bob.id, "written while it was not let in"));

    // Another ID's address is not this one's: it is said, and nothing is e-mailed there.
    const UltraIMResult another = StartRecovering(twin, relayUrl, "emil@example.org", answer);
    CHECK(!another && another.message.find("not the e-mail address of this device's ChatCube ID") != std::string::npos);
    CHECK(twin.provider->GetLocalUserId() == dora.id && twin.provider->GetDeviceSafety().isNotListedHere);
    CHECK(Has(twin, bob.id, "on both computers"));

    // While the relay can send no e-mail (a folder is where its outbox file
    // should be), it says so: there is no link to wait for.
    bool linkSent = false;
    const fs::path aside = base / "outbox-aside.jsonl";
    std::error_code ec;
    fs::rename(outbox, aside, ec);
    CHECK(!ec && fs::create_directory(outbox, ec));
    const UltraIMResult unsent = StartRecovering(twin, relayUrl, "dora@example.org", answer, &linkSent);
    CHECK(unsent.code == UltraIMResultCode::PluginError && !linkSent);
    CHECK(unsent.message.find("could not be sent") != std::string::npos);
    CHECK(fs::remove(outbox, ec));
    fs::rename(aside, outbox, ec);
    CHECK(!ec);

    CHECK(StartRecovering(twin, relayUrl, "dora@example.org", answer, &linkSent) && linkSent);
    CHECK(Recovered(twin, answer).code == UltraIMResultCode::NeedsInput);
    const std::string link = OutboxLinkTo(outbox, "dora@example.org", "/recover", 0);
    CHECK(SendLinkForm(relayUrl + "/recover", link) == 200);
    CHECK(Recovered(twin, answer));
    CHECK(twin.Back());
    CHECK(ListSettled(twin, 2) && twin.provider->GetOwnDevices().mainDevice == twin.provider->GetDeviceId());
    CHECK(!twin.provider->GetOwnDevices().Has(firstDevice));
    // (A recovery copy was neither needed nor made.)
    const UltraIMAccountProfile profile = FetchProfile(*twin.provider);
    CHECK(!profile.recoveryEnabled && profile.emailVerified && profile.email == "dora@example.org");
    const UltraIMDeviceSafety safety = twin.provider->GetDeviceSafety();
    CHECK(safety.isMainDevice && !safety.isNotListedHere);
    // The chats are as they were, and what was written meanwhile goes out.
    CHECK(Has(twin, bob.id, "on both computers"));
    CHECK(WaitUntil([&]() { return Has(bob, dora.id, "written while it was not let in"); }));
    CHECK(Say(bob, dora.id, "to the new main device"));
    CHECK(WaitUntil([&]() { return Has(twin, bob.id, "to the new main device"); }));
    // The computer that was the main device is told that it is none any more.
    std::string why;
    CHECK(WaitGone(dora, &why) && why.find("new main device") != std::string::npos);
    // Started again, it signs in by itself.
    CHECK(Fresh(twin, name, other) && twin.Back() && twin.provider->GetDeviceSafety().isMainDevice);
    for (Person* p : {&dora, &bob, &emil, &twin}) p->provider->Shutdown();
}

UltraIMDevice DeviceOf(Person& owner, const std::string& device) {
    for (const UltraIMDevice& d : DevicesOfOwner(owner)) {
        if (d.deviceId == device) return d;
    }
    return UltraIMDevice();
}

// Any device has another one logged out at once - here the linked device
// the main one, which may be the one that was stolen. Nothing happens before
// the owner confirmed it by the link e-mailed to them; then the device is
// let in no more and nobody seals for it; and the main device lets a device
// back in.
void TestADeviceIsLoggedOutFromAnother(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a device is logged out from another one, confirmed by e-mail, and let back in\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person alice, bob, phone;
    CHECK(JoinWithEmail(alice, "LogoutAlice", "logout-alice@example.org", relayUrl, base));
    CHECK(bob.Join("LogoutBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "LogoutPhone", base, relayUrl));
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 2; }));
    // What each device can do (the list fetched: the relay says whether it offers logouts).
    CHECK(DevicesOfOwner(alice).size() == 2 && DevicesOfOwner(phone).size() == 2);
    const UltraIMDeviceSafety onMain = alice.provider->GetDeviceSafety(), onPhone = phone.provider->GetDeviceSafety();
    CHECK(onMain.isMainDevice && !onMain.isLinkedDevice && onPhone.isLinkedDevice && !onPhone.isMainDevice);
    CHECK(onMain.canLogOutDevices && onPhone.canLogOutDevices);
    CHECK(onPhone.logOutAddress == "logout-alice@example.org");
    // Bob gave no address: his relay cannot confirm anything with him.
    CHECK(DevicesOfOwner(bob).size() == 1 && !bob.provider->GetDeviceSafety().canLogOutDevices);

    // Not itself; not a device that is not hers.
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(phoneDevice, "", cb); }, r) && !r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice("0123456789abcdef", "", cb); }, r) && !r);

    // While the relay can send no e-mail (a folder is where its outbox file
    // should be), it says so: there is no link to wait for, and nobody is out.
    const fs::path aside = base / "outbox-aside.jsonl";
    const auto cannotMail = [&](const std::function<void(UltraIMResultCallback)>& ask) {
        std::error_code ec;
        fs::rename(outbox, aside, ec);
        CHECK(!ec && fs::create_directory(outbox, ec));
        CHECK(WaitResult(ask, r) && !r && r.code == UltraIMResultCode::PluginError);
        CHECK(r.message.find("could not be sent") != std::string::npos);
        CHECK(fs::remove(outbox, ec));
        fs::rename(aside, outbox, ec);
        CHECK(!ec);
    };
    cannotMail([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, "", cb); });
    CHECK(DevicesOfOwner(phone).size() == 2 && !DeviceOf(phone, mainDevice).isLoggedOut);

    // The phone asks for the main device to be logged out.
    alice.events.Clear();
    phone.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, "", cb); }, r) && r);
    const std::string link = OutboxLink(outbox, "logout-alice@example.org", 2);
    CHECK(link.find("/logout-device?token=") != std::string::npos);
    // Asked, and the link opened (a mail scanner does that): nothing is logged out.
    std::string page;
    CHECK(OpenLink(link, &page) == 200 && page.find("Log this device out?") != std::string::npos);
    Nap(500);
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Connected);
    CHECK(!DeviceOf(phone, mainDevice).isLoggedOut);
    CHECK(Say(bob, alice.id, "before the logout"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "before the logout") && Has(phone, bob.id, "before the logout"); }));
    // (The phone has written to the main device before: a copy for it would
    // go out at once, in the session the two have.)
    CHECK(Say(phone, bob.id, "from the phone, before"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "from the phone, before") && Has(bob, alice.id, "from the phone, before"); }));
    CHECK(!alice.provider->GetDeviceSafety().isLoggedOutHere);

    // The owner confirms on the relay's page.
    CHECK(SendLinkForm(relayUrl + "/logout-device", link) == 200);
    // The main device is out - and says why. It forgets nothing: it is on
    // the ID's list still, and its owner may let it back in.
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange && e.connectionState == UltraIMConnectionState::Error &&
               e.errorText.find("logged out") != std::string::npos;
    }));
    CHECK(alice.provider->GetLocalUserId() == alice.id);
    CHECK(!alice.events.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::AccountGone; }));
    // The phone is told, and shows it.
    CHECK(phone.events.WaitFor([](const UltraIMEvent& e) { return e.type == UltraIMEventType::DevicesChange; }));
    CHECK(WaitUntil([&]() { return DeviceOf(phone, mainDevice).isLoggedOut; }));
    const UltraIMDevice shown = DeviceOf(phone, mainDevice);
    CHECK(shown.isMain && shown.loggedOutMs > 0 && !DeviceOf(phone, phoneDevice).isLoggedOut);
    // The owner got a notice of it.
    CHECK(OutboxLink(outbox, "logout-alice@example.org", 3).empty());      // (a notice has no link)
    // Nobody seals for it now: what Bob writes, and what she writes on the
    // phone, waits for no main device. (Once Bob's ChatCube has heard of it:
    // what it writes a moment before is sealed for the device still.)
    CHECK(WaitUntil([&]() { return bob.provider->SkipsDevice(alice.id, mainDevice); }));
    const std::string before = Waiting(base, alice.id, mainDevice);
    CHECK(Say(bob, alice.id, "while it is logged out"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "while it is logged out"); }));
    CHECK(Say(phone, bob.id, "from the phone meanwhile"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "from the phone meanwhile"); }));
    Nap(1500);
    CHECK(Waiting(base, alice.id, mainDevice) == before);
    // Signing in again does not help it.
    alice.provider->SignOut();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SignIn(alice.login, cb); }, r) && !r);
    CHECK(r.message.find("logged out") != std::string::npos && alice.provider->GetLocalUserId() == alice.id);

    // A linked device lets nobody back in - and the main device, which
    // would, is the one that is out. It asks itself, and comes back with the
    // confirmation that sent it away.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LetDeviceBackIn(mainDevice, cb); }, r) &&
          r.code == UltraIMResultCode::PermissionDenied);
    CHECK(alice.provider->GetDeviceSafety().isLoggedOutHere && DeviceOf(alice, mainDevice).isLoggedOut);
    CHECK(!phone.provider->GetDeviceSafety().isLoggedOutHere);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->AskBackIn("", cb); }, r) && !r);    // it is not out
    cannotMail([&](UltraIMResultCallback cb) { alice.provider->AskBackIn("", cb); });
    CHECK(alice.provider->GetDeviceSafety().isLoggedOutHere);
    alice.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn("", cb); }, r) && r);
    const std::string back = OutboxLink(outbox, "logout-alice@example.org", 4);
    CHECK(back.find("/let-device-in?token=") != std::string::npos);
    // Asked, and the link opened: still out.
    CHECK(OpenLink(back, &page) == 200 && page.find("Let this device back in?") != std::string::npos);
    Nap(1200);
    CHECK(alice.provider->GetDeviceSafety().isLoggedOutHere);
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Error);
    // Confirmed: it is connected again by itself, and is a device like before.
    CHECK(SendLinkForm(relayUrl + "/let-device-in", back) == 200);
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange &&
               e.connectionState == UltraIMConnectionState::Connected;
    }));
    CHECK(!alice.provider->GetDeviceSafety().isLoggedOutHere);
    CHECK(WaitUntil([&]() { return !DeviceOf(alice, mainDevice).isLoggedOut && !DeviceOf(phone, mainDevice).isLoggedOut; }));
    // (And Bob's ChatCube has heard that it is back: before that it seals for the phone alone.)
    CHECK(WaitUntil([&]() { return !bob.provider->SkipsDevice(alice.id, mainDevice); }));
    CHECK(Say(bob, alice.id, "the main device is back"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "the main device is back"); }));
    CHECK(!Has(alice, bob.id, "while it is logged out") && !Has(alice, bob.id, "from the phone meanwhile"));

    // Now the main device has the phone logged out, and lets it back in:
    // the phone, running all the while, is connected again by itself.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LogOutDevice(phoneDevice, "", cb); }, r) && r);
    const std::string second = OutboxLink(outbox, "logout-alice@example.org", 5);
    CHECK(second.find("/logout-device?token=") != std::string::npos && second != link);
    phone.events.Clear();
    CHECK(SendLinkForm(relayUrl + "/logout-device", second) == 200);
    CHECK(SendLinkForm(relayUrl + "/logout-device", second) == 410);         // once
    CHECK(phone.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange && e.connectionState == UltraIMConnectionState::Error;
    }));
    CHECK(WaitUntil([&]() { return DeviceOf(alice, phoneDevice).isLoggedOut; }));
    // (Once Bob's ChatCube has heard of it too: what it sealed a moment
    // before waits at the relay, and is the phone's when it is let back in.)
    CHECK(WaitUntil([&]() { return bob.provider->SkipsDevice(alice.id, phoneDevice); }));
    CHECK(Say(bob, alice.id, "the phone misses this"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "the phone misses this"); }));
    phone.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LetDeviceBackIn(phoneDevice, cb); }, r) && r);
    CHECK(!DeviceOf(alice, phoneDevice).isLoggedOut);
    CHECK(phone.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange &&
               e.connectionState == UltraIMConnectionState::Connected;
    }));
    // (Bob's ChatCube seals for the phone again once it has heard that it is back.)
    CHECK(WaitUntil([&]() { return !bob.provider->SkipsDevice(alice.id, phoneDevice); }));
    CHECK(Say(bob, alice.id, "the phone is back"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "the phone is back"); }));
    CHECK(!Has(phone, bob.id, "the phone misses this"));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// ============================================================================
// THE SPARE KEY, AND A NEW MAIN DEVICE
// ============================================================================

bool SpareWords(Person& main, const std::string& device, std::vector<std::string>& words, UltraIMResult* result = nullptr) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    main.provider->MakeSpareKey(device, [&](const UltraIMResult& r, const std::vector<std::string>& drawn) {
        std::lock_guard<std::mutex> lock(mutex);
        words = drawn;
        ok = r.success;
        if (result) *result = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return ok;
}

// The main device is lost. The phone keeps a spare key; with its passphrase
// the phone becomes the main device: the same ID, the same chats, and to
// everybody the device it was. The computer that was main is out.
void TestASpareKeyMakesALinkedDeviceTheMainOne(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a spare key: the main device is lost, and a linked device becomes the main one\n");
    Person alice, bob, phone, tablet;
    CHECK(alice.Join("SpareAlice", relayUrl, base, LinkTimings()) && bob.Join("SpareBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(Say(bob, alice.id, "to her first device"));
    const DeviceListState bobKnew = ListOf(bob, alice.id, 1);
    CHECK(LinkByCode(alice, phone, "SparePhone", base, relayUrl));
    const fs::path phoneHome = HomeOf(base, "SparePhone"), mainHome = HomeOf(base, "SpareAlice");
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();
    CHECK(Say(bob, alice.id, "before anything is lost"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "before anything is lost"); }));

    // Made on the main device, for a linked one - not for itself, not by a linked one.
    std::vector<std::string> words, second, none;
    UltraIMResult r;
    CHECK(!SpareWords(phone, mainDevice, none, &r) && r.code == UltraIMResultCode::PermissionDenied && none.empty());
    CHECK(!SpareWords(alice, mainDevice, none) && !SpareWords(alice, "0123456789abcdef", none));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey("a b c d e f", cb); }, r) && !r);
    CHECK(SpareWords(alice, phoneDevice, words) && words.size() == kSpareWords);
    // Typed back - or nothing is made: a passphrase nobody wrote down opens nothing.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(words) + "x", cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    std::vector<std::string> wrongOrder = words;
    std::swap(wrongOrder[1], wrongOrder[2]);
    if (wrongOrder != words) {
        CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(wrongOrder), cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed);
    }
    CHECK(!phone.provider->GetDeviceSafety().keepsSpareKey && alice.provider->GetDeviceSafety().spareKeyPendingId.empty());
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(words, ", "), cb); }, r) && r);
    // The phone keeps it, and the main device knows which device does.
    CHECK(WaitUntil([&]() { return phone.provider->GetDeviceSafety().keepsSpareKey; }));
    CHECK(WaitUntil([&]() { return alice.provider->GetDeviceSafety().spareKeyDeviceId == phoneDevice; }));
    CHECK(alice.provider->GetDeviceSafety().spareKeyPendingId.empty() && !alice.provider->GetDeviceSafety().keepsSpareKey);
    CHECK(DeviceOf(alice, phoneDevice).keepsSpareKey && !DeviceOf(alice, mainDevice).keepsSpareKey);
    CHECK(DeviceOf(phone, phoneDevice).keepsSpareKey && VaultHolds(phoneHome, "SparePhone", "spare"));
    // The words given once cannot be given again.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(words), cb); }, r) && !r);

    // A second one is not taken on the main device's word: whoever holds
    // that device would swap the owner's copy for one they know the words of.
    alice.events.Clear();
    CHECK(SpareWords(alice, phoneDevice, second) && second != words);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(second), cb); }, r) && r);
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::DevicesChange && e.errorText.find("keeps a spare key already") != std::string::npos;
    }));
    CHECK(alice.provider->GetDeviceSafety().spareKeyPendingId.empty());
    CHECK(alice.provider->GetDeviceSafety().spareKeyDeviceId == phoneDevice);

    // What a linked device cannot do before: link another device.
    CHECK(phone.provider->IsLinkedDevice());

    // The main device is gone - broken, or stolen and switched off.
    alice.provider->Shutdown();
    // Not with other words - the second passphrase among them - and nothing changes.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->BecomeMainDevice(Joined(second), cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->BecomeMainDevice("five words are not six ok", cb); },
                     r) && r.code == UltraIMResultCode::AuthFailed);
    CHECK(phone.provider->IsLinkedDevice() && phone.provider->GetOwnDevices().mainDevice == mainDevice);
    CHECK(RelayCount(base, alice.id) == "2");

    // With the words that were written down.
    bob.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->BecomeMainDevice(Joined(words), cb); }, r, 60) && r);
    CHECK(!phone.provider->IsLinkedDevice() && phone.provider->GetLocalUserId() == alice.id);
    CHECK(phone.provider->GetDeviceId() == phoneDevice);            // the device it was
    const DeviceListState list = phone.provider->GetOwnDevices();
    CHECK(list.seq == 3 && list.mainDevice == phoneDevice && list.devices.size() == 1 && list.WasRemoved(mainDevice));
    const UltraIMDeviceSafety now = phone.provider->GetDeviceSafety();
    CHECK(now.isMainDevice && !now.isLinkedDevice && !now.keepsSpareKey);
    // The ID's key is in its vault, as a main device keeps it - the very key.
    CHECK(VaultHolds(phoneHome, "SparePhone", "identity") && !VaultHolds(phoneHome, "SparePhone", "linked") &&
          !VaultHolds(phoneHome, "SparePhone", "spare"));
    CHECK(Base64(IdentityOf(phoneHome, "SparePhone").signPublic) == Base64(IdentityOf(mainHome, "SpareAlice").signPublic));
    CHECK(WaitUntil([&]() { return phone.provider->GetConnectionState() == UltraIMConnectionState::Connected; }));
    // Its chats are its own still, and Bob goes on in the session he had with it.
    CHECK(Has(phone, bob.id, "before anything is lost"));
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).mainDevice == phoneDevice; }));
    CHECK(bob.provider->DevicesOf(alice.id).devices.size() == 1);
    CHECK(WaitUntil([&]() { return HasNotice(bob, alice.id, UltraIMNotice::MainDeviceChanged); }));
    CHECK(Say(bob, alice.id, "to the new main device"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "to the new main device"); }));
    CHECK(Say(phone, bob.id, "from the new main device"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "from the new main device"); }));
    // Bob knows of the lost device alone, and has no session with it: the
    // relay has no keys of it any more, so he reads the list - and what
    // waited for that device goes to the one in its place.
    bob.provider->AssumeDevices(alice.id, bobKnew);
    CHECK(Say(bob, alice.id, "to the device that was lost"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "to the device that was lost"); }));
    CHECK(bob.provider->DevicesOf(alice.id).mainDevice == phoneDevice);
    // And it does what only a main device does: it links another device.
    CHECK(LinkByCode(phone, tablet, "SpareTablet", base, relayUrl));
    CHECK(tablet.id == alice.id && phone.provider->GetOwnDevices().devices.size() == 2);

    // The computer that was main turns up again: it is told, and is no
    // device of the ID any more - the ID's key it held is gone from it.
    alice.events.Clear();
    std::string why;
    CHECK(!Start(alice, "SpareAlice", base, std::string(), false, &why));
    CHECK(why.find("new main device") != std::string::npos);
    CHECK(WaitGone(alice) && alice.provider->GetLocalUserId().empty());
    CHECK(!VaultHolds(mainHome, "SpareAlice", "identity") && !VaultHolds(mainHome, "SpareAlice", "device"));
    CHECK(fs::exists(mainHome / "direct.sqlite3"));         // its chats stay: nobody asked it to erase

    for (Person* p : {&alice, &bob, &phone, &tablet}) p->provider->Shutdown();
}

// Who may say what about a spare key. A linked device is no main device: a
// copy from one is not kept. And the owner, at the device, deletes the copy
// - then the main device knows, and a new one is taken.
void TestASpareKeyComesFromTheMainDeviceAndGoesAtItsOwn(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a spare key is taken from the main device alone, and deleted at the device that keeps it\n");
    Person alice, phone;
    CHECK(alice.Join("KeepAlice", relayUrl, base, LinkTimings()) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "KeepPhone", base, relayUrl));
    RogueDevice rogue;
    CHECK(rogue.LinkTo(alice, relayUrl));
    CHECK(WaitUntil([&]() { return phone.provider->GetOwnDevices().seq == 3; }));
    const std::string phoneDevice = phone.provider->GetDeviceId(), mainDevice = alice.provider->GetDeviceId();

    // A copy made by a device that is not the main one - of a key of its
    // own making, with words it knows: were it kept, the owner would later
    // "become the main device" with somebody else's key. Not kept.
    std::vector<std::string> theirs, words;
    CHECK(DrawSpareWords(theirs));
    Identity passedOff = NewKey();
    passedOff.userId = alice.id;
    std::string forged, error;
    CHECK(SealSpareKey(passedOff, phoneDevice, theirs, NowMs(), forged, error));
    JSONValue spare = JSONValue::MakeObject();
    spare.Set("type", JSONValue("spare"));
    spare.Set("copy", JSONValue(forged));
    CHECK(rogue.Send(phoneDevice, spare) == 200);
    // And "the phone keeps it", "the phone deleted it", said to the main
    // device by a device that is not the phone.
    JSONValue kept = JSONValue::MakeObject();
    kept.Set("type", JSONValue("spare-kept"));
    kept.Set("kept", JSONValue(true));
    CHECK(rogue.Send(mainDevice, kept) == 200);
    // The last of it has arrived when this has.
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(alice.id, RogueDevice::Text("ignored"))) == 200);
    Nap(1500);
    CHECK(!phone.provider->GetDeviceSafety().keepsSpareKey);
    CHECK(alice.provider->GetDeviceSafety().spareKeyDeviceId.empty());

    // The real one, from the main device.
    UltraIMResult r;
    CHECK(SpareWords(alice, phoneDevice, words));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(words), cb); }, r) && r);
    CHECK(WaitUntil([&]() { return alice.provider->GetDeviceSafety().spareKeyDeviceId == phoneDevice; }));
    // "Deleted", said by another device: the main device still counts on the phone's.
    JSONValue gone = JSONValue::MakeObject();
    gone.Set("type", JSONValue("spare-gone"));
    CHECK(rogue.Send(mainDevice, gone) == 200);
    Nap(1000);
    CHECK(alice.provider->GetDeviceSafety().spareKeyDeviceId == phoneDevice);
    // The main device keeps none and deletes none; the phone deletes its own.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->DeleteSpareKey(cb); }, r) && !r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->BecomeMainDevice(Joined(words), cb); }, r) && !r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->DeleteSpareKey(cb); }, r) && r);
    CHECK(!phone.provider->GetDeviceSafety().keepsSpareKey &&
          !VaultHolds(HomeOf(base, "KeepPhone"), "KeepPhone", "spare"));
    CHECK(WaitUntil([&]() { return alice.provider->GetDeviceSafety().spareKeyDeviceId.empty(); }));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->BecomeMainDevice(Joined(words), cb); }, r) && !r);
    // And now a new one is taken.
    std::vector<std::string> fresh;
    CHECK(SpareWords(alice, phoneDevice, fresh));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->GiveSpareKey(Joined(fresh), cb); }, r) && r);
    CHECK(WaitUntil([&]() { return phone.provider->GetDeviceSafety().keepsSpareKey; }));
    // Removing the device that keeps it: the main device counts on none.
    CHECK(WaitUntil([&]() { return alice.provider->GetDeviceSafety().spareKeyDeviceId == phoneDevice; }));
    CHECK(Removed(alice, phoneDevice, true) && alice.provider->GetDeviceSafety().spareKeyDeviceId.empty());
    // ("Erase" leaves the copy on the device: the main device that asks may be the one in the wrong hands.)
    CHECK(WaitGone(phone) && VaultHolds(HomeOf(base, "KeepPhone"), "KeepPhone", "spare"));
    CHECK(!fs::exists(HomeOf(base, "KeepPhone") / "direct.sqlite3"));

    alice.provider->Shutdown();
    phone.provider->Shutdown();
}

// A file too large for the relay, sent from one of the owner's devices: it is
// on the others as everything else they write is, to be fetched there - and
// taken back from any of them.
void TestALargeFileIsOnAllTheirDevices(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a file too large for the relay is on all the owner's devices\n");
    const auto storage = std::make_shared<FakeStorage>(base / "storage");
    UltraIM_SetFileStore(storage);
    Person alice, bob, phone;
    CHECK(alice.Join("LargeAlice", relayUrl, base, LinkTimings()) && bob.Join("LargeBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "LargeAlicePhone", base, relayUrl));
    const std::vector<uint8_t> film = WritePattern(base / "film.mp4", static_cast<size_t>(65 * kMiB), 3);

    UltraIMSendOptions o;
    o.clientMessageId = UltraIM_NewClientMessageId();
    CHECK(alice.provider->SendVideo(bob.id, UltraCanvas::PathToUtf8(base / "film.mp4"), "from the desk", o));
    UltraIMMessage taken;
    CHECK(WaitUntil([&]() { return Find(phone, bob.id, "from the desk", taken); }));
    CHECK(taken.isOwn && taken.senderId == alice.id && taken.attachment.fileName == "film.mp4" &&
          !taken.attachment.isDownloaded);
    UltraIMAttachment got;
    CHECK(Open(phone, bob.id, o.clientMessageId, got) && ReadBytes(got.localPath) == film);
    CHECK(WaitUntil([&]() { return Find(bob, alice.id, "from the desk", taken); }));
    CHECK(storage->puts == 1 && storage->Files().size() == 1);

    // Another one, deleted on the phone for oneself: gone from the owner's
    // devices, and still there for the one it was sent to.
    const std::vector<uint8_t> walk = WritePattern(base / "walk.mp4", static_cast<size_t>(65 * kMiB), 4);
    UltraIMSendOptions second;
    second.clientMessageId = UltraIM_NewClientMessageId();
    CHECK(alice.provider->SendVideo(bob.id, UltraCanvas::PathToUtf8(base / "walk.mp4"), "a walk", second));
    CHECK(WaitUntil([&]() { return Find(phone, bob.id, "a walk", taken) && Find(bob, alice.id, "a walk", taken); }));
    CHECK(phone.provider->DeleteMessage(bob.id, second.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !Find(alice, bob.id, "a walk", taken); }) && !Find(phone, bob.id, "a walk", taken));
    CHECK(storage->Files().size() == 2);
    CHECK(Open(bob, alice.id, second.clientMessageId, got) && ReadBytes(got.localPath) == walk);

    // Taken back on the phone, which only fetched it.
    CHECK(phone.provider->DeleteMessage(bob.id, o.clientMessageId, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return storage->Files().size() == 1 && !Find(bob, alice.id, "from the desk", taken) &&
                                   !Find(alice, bob.id, "from the desk", taken); }));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
    UltraIM_SetFileStore(nullptr);
}

// ============================================================================
// WHAT THE OWNER DOES TO A CHAT
// Read on one device, read on the other; deleted for oneself, deleted on
// both; a chat deleted, somebody blocked - the same. Nobody else hears of any
// of it, and none of it reaches further than its owner said.
// ============================================================================

bool SayWithId(Person& from, const std::string& conversation, const std::string& text, const std::string& id) {
    UltraIMSendOptions o;
    o.clientMessageId = id;
    return static_cast<bool>(from.provider->SendText(conversation, text, o));
}

bool IsBlockedAt(Person& p, const std::string& id) {
    bool found = false;
    p.provider->FetchBlockedContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
        for (const UltraIMContact& c : list) found = found || c.contactId == id;
    });
    return found;
}

bool IsContactAt(Person& p, const std::string& id) {
    bool found = false;
    p.provider->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
        for (const UltraIMContact& c : list) found = found || c.contactId == id;
    });
    return found;
}

JSONValue StateBody(const char* what, const JSONValue& said) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("state"));
    body.Set(what, said);
    return body;
}

JSONValue ChatAnd(const std::string& chat, const char* key, const JSONValue& value) {
    JSONValue said = JSONValue::MakeObject();
    said.Set("chat", JSONValue(chat));
    said.Set(key, value);
    return said;
}

JSONValue Named(const std::string& id, const std::string& from) {
    JSONValue message = JSONValue::MakeObject();
    message.Set("id", JSONValue(id));
    message.Set("from", JSONValue(from));
    JSONValue list = JSONValue::MakeArray();
    list.Append(message);
    return list;
}

JSONValue BlockOf(const std::string& user, bool on) {
    JSONValue block = JSONValue::MakeObject();
    block.Set("user", JSONValue(user));
    block.Set("on", JSONValue(on));
    return block;
}

void TestWhatTheOwnerDoesToAChatHoldsOnAllTheirDevices(const std::string& relayUrl, const fs::path& base) {
    std::printf("  what the owner does to a chat on one device holds on the other\n");
    Person alice, bob, carol, phone;
    CHECK(alice.Join("StateAlice", relayUrl, base, LinkTimings()) && bob.Join("StateBob", relayUrl, base, Quick()) &&
          carol.Join("StateCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    CHECK(Say(bob, alice.id, "before the phone") && Say(carol, alice.id, "Carol, before the phone"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "before the phone") && Has(alice, carol.id, "Carol, before the phone"); }));
    CHECK(alice.provider->MarkRead(bob.id, "") && alice.provider->MarkRead(carol.id, ""));
    CHECK(LinkByCode(alice, phone, "StateAlicePhone", base, relayUrl));
    const std::string phoneDevice = phone.provider->GetDeviceId();

    // ---- read ---------------------------------------------------------------
    CHECK(Say(bob, alice.id, "one") && Say(bob, alice.id, "two") && Say(carol, alice.id, "from Carol"));
    CHECK(WaitUntil([&]() {
        return Has(alice, bob.id, "two") && Has(phone, bob.id, "two") && Has(alice, carol.id, "from Carol") &&
               Has(phone, carol.id, "from Carol");
    }));
    CHECK(ChatOf(alice, bob.id).unreadCount == 2 && ChatOf(phone, bob.id).unreadCount == 2);
    CHECK(ChatOf(phone, carol.id).unreadCount == 1);
    phone.events.Clear();
    // Read at the desk: read on the phone, which says so to who shows the chats.
    CHECK(alice.provider->MarkRead(bob.id, ""));
    CHECK(WaitUntil([&]() { return ChatOf(phone, bob.id).unreadCount == 0; }));
    CHECK(WaitUntil([&]() {
        return phone.events.Any([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == bob.id &&
                   e.conversation.unreadCount == 0;
        });
    }));
    // Bob is told that it was read - by the desk, where it was.
    UltraIMMessage atBob;
    CHECK(WaitUntil([&]() {
        return Find(bob, alice.id, "two", atBob) && atBob.deliveryStatus == UltraIMDeliveryStatus::Read;
    }));
    // Carol's chat was not read: it is as it was, on both.
    CHECK(ChatOf(phone, carol.id).unreadCount == 1 && ChatOf(alice, carol.id).unreadCount == 1);
    // What Bob writes after it is new, on both.
    CHECK(Say(bob, alice.id, "three"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "three") && Has(phone, bob.id, "three"); }));
    CHECK(ChatOf(phone, bob.id).unreadCount == 1 && ChatOf(alice, bob.id).unreadCount == 1);
    // Read on the phone this time: read at the desk.
    CHECK(phone.provider->MarkRead(bob.id, ""));
    CHECK(WaitUntil([&]() { return ChatOf(alice, bob.id).unreadCount == 0; }));
    CHECK(WaitUntil([&]() {
        return Find(bob, alice.id, "three", atBob) && atBob.deliveryStatus == UltraIMDeliveryStatus::Read;
    }));

    // ---- deleted for oneself ------------------------------------------------
    UltraIMMessage one;
    CHECK(Find(phone, bob.id, "one", one));
    CHECK(phone.provider->DeleteMessage(bob.id, one.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !Has(alice, bob.id, "one"); }));
    CHECK(!Has(phone, bob.id, "one") && Has(alice, bob.id, "two") && Has(phone, bob.id, "two"));
    // Her own message, the same way.
    CHECK(Say(alice, bob.id, "hers, for a while"));
    UltraIMMessage hers;
    CHECK(WaitUntil([&]() { return Find(phone, bob.id, "hers, for a while", hers) && Has(bob, alice.id, "hers, for a while"); }));
    CHECK(alice.provider->DeleteMessage(bob.id, hers.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !Has(phone, bob.id, "hers, for a while"); }));
    Nap(800);
    // For herself: Bob keeps what he has.
    CHECK(Has(bob, alice.id, "one") && Has(bob, alice.id, "hers, for a while"));

    // A third device of hers, which says what it likes (RogueDevice).
    RogueDevice rogue;
    CHECK(rogue.LinkTo(alice, relayUrl));
    CHECK(WaitUntil([&]() { return alice.provider->GetOwnDevices().devices.size() == 3 && phone.provider->GetOwnDevices().seq == 3; }));
    UltraIMMessage two;
    CHECK(Find(phone, bob.id, "two", two));
    // "two" named as somebody else's message: it is Bob's, and stays.
    CHECK(rogue.Send(phoneDevice, StateBody("deleted", ChatAnd(bob.id, "messages", Named(two.clientMessageId, carol.id)))) == 200);
    // A message that is not here yet, deleted before it comes: it does not appear on the phone.
    const std::string early = UltraIM_NewClientMessageId();
    CHECK(rogue.Send(phoneDevice, StateBody("deleted", ChatAnd(bob.id, "messages", Named(early, bob.id)))) == 200);
    // The last of these has arrived when this has (a copy of her own message).
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(bob.id, RogueDevice::Text("marker one"))) == 200);
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "marker one"); }));
    CHECK(SayWithId(bob, alice.id, "deleted before it came", early));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "deleted before it came"); }));
    CHECK(Say(bob, alice.id, "after it"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "after it"); }));
    CHECK(!Has(phone, bob.id, "deleted before it came") && Has(phone, bob.id, "two"));

    // ---- a chat deleted ------------------------------------------------------
    // A "gone" that names a time before the chat's last message: something
    // came after it was deleted there - the chat stays.
    CHECK(rogue.Send(phoneDevice, StateBody("gone", ChatAnd(bob.id, "upTo", JSONValue(static_cast<int64_t>(1))))) == 200);
    // A chat with herself, and nobody's: nothing to delete or to read, nothing breaks.
    CHECK(rogue.Send(phoneDevice, StateBody("gone", ChatAnd(alice.id, "upTo", JSONValue(NowMs())))) == 200);
    CHECK(rogue.Send(phoneDevice, StateBody("gone", ChatAnd("", "upTo", JSONValue(NowMs())))) == 200);
    CHECK(rogue.Send(phoneDevice, StateBody("read", ChatAnd(alice.id, "upTo", JSONValue(NowMs())))) == 200);
    // A group is not deleted this way: it is left, and its list says so.
    UltraIMConversation team;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.provider->CreateGroup("Team", {bob.id}, cb); }, team));
    CHECK(WaitUntil([&]() { return !ChatOf(phone, team.conversationId).conversationId.empty(); }));
    CHECK(rogue.Send(phoneDevice, StateBody("gone", ChatAnd(team.conversationId, "upTo", JSONValue(NowMs() + 60000)))) == 200);
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(bob.id, RogueDevice::Text("marker two"))) == 200);
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "marker two"); }));
    Nap(500);
    CHECK(!ChatOf(phone, bob.id).conversationId.empty() && Has(phone, bob.id, "two"));
    CHECK(!ChatOf(phone, team.conversationId).conversationId.empty());
    // Carol's chat, deleted on the phone: gone at the desk.
    UltraIMResult done;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LeaveConversation(carol.id, cb); }, done) && done);
    CHECK(WaitUntil([&]() { return ChatOf(alice, carol.id).conversationId.empty(); }));
    CHECK(History(alice, carol.id).empty() && !ChatOf(alice, bob.id).conversationId.empty());
    // Carol is still her contact, and what she writes begins the chat again - on both.
    CHECK(Say(carol, alice.id, "Carol again"));
    CHECK(WaitUntil([&]() { return Has(alice, carol.id, "Carol again") && Has(phone, carol.id, "Carol again"); }));
    CHECK(!Has(alice, carol.id, "from Carol") && !Has(phone, carol.id, "from Carol"));

    // ---- blocked --------------------------------------------------------------
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->BlockContact(carol.id, cb); }, done) && done);
    CHECK(WaitUntil([&]() { return IsBlockedAt(phone, carol.id); }, 6));
    CHECK(WaitUntil([&]() { return ChatOf(phone, carol.id).conversationId.empty(); }));
    CHECK(IsBlockedAt(alice, carol.id) && !IsBlockedAt(phone, bob.id));
    // Let out of it on the phone: at the desk too.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->UnblockContact(carol.id, cb); }, done) && done);
    CHECK(WaitUntil([&]() { return !IsBlockedAt(alice, carol.id); }, 6));
    // "Not blocked" about somebody who never was changes nothing about them,
    // and nobody blocks the owner on her own devices.
    CHECK(rogue.Send(phoneDevice, StateBody("block", BlockOf(bob.id, false))) == 200);
    CHECK(rogue.Send(phoneDevice, StateBody("block", BlockOf(alice.id, true))) == 200);
    CHECK(rogue.Send(phoneDevice, RogueDevice::Own(bob.id, RogueDevice::Text("marker three"))) == 200);
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "marker three"); }));
    Nap(500);
    CHECK(!IsBlockedAt(phone, alice.id) && !IsBlockedAt(phone, bob.id));
    CHECK(Say(bob, alice.id, "still friends"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "still friends") && Has(alice, bob.id, "still friends"); }));
    CHECK(!ChatOf(phone, bob.id).isRequest && !ChatOf(alice, bob.id).isRequest);
    CHECK(IsContactAt(phone, bob.id) && IsContactAt(alice, bob.id));

    // ---- what a device could not read is said again ----------------------------
    // The phone loses its sessions while it is off (its record restored from
    // an older copy, say): what the desk seals for it meanwhile it cannot
    // open. It asks for it again, and the desk still has it - what one device
    // tells another is kept until that device confirms it.
    phone.provider->Shutdown();
    {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, "StateAlicePhone");
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), "StateAlicePhone", error,
                         KeyOfStore(home, "StateAlicePhone")));
        store.DropSessions();
        store.Close();
    }
    UltraIMMessage friends;
    CHECK(Find(alice, bob.id, "still friends", friends));
    CHECK(alice.provider->DeleteMessage(bob.id, friends.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(Fresh(phone, "StateAlicePhone", base) && SignInLinked(phone, "StateAlicePhone"));
    CHECK(WaitUntil([&]() { return !Has(phone, bob.id, "still friends"); }, 40));
    CHECK(Has(phone, bob.id, "two"));

    // ---- somebody who asks ------------------------------------------------------
    // Eve is not let in. Her words are on both devices, as a request - and
    // that it was looked at on one is not told to the other: a request is
    // answered, not read, and she is told nothing either way.
    Person eve;
    CHECK(eve.Join("StateEve", relayUrl, base, Quick()));
    UltraIMConversation asked;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { eve.provider->AddContact(alice.id, cb); }, asked));
    CHECK(Say(eve, alice.id, "may I?"));
    CHECK(WaitUntil([&]() { return Has(alice, eve.id, "may I?") && Has(phone, eve.id, "may I?"); }));
    CHECK(ChatOf(alice, eve.id).isRequest && ChatOf(phone, eve.id).isRequest && ChatOf(phone, eve.id).unreadCount == 1);
    CHECK(alice.provider->MarkRead(eve.id, ""));
    CHECK(Say(alice, bob.id, "marker four"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "marker four"); }));
    Nap(500);
    CHECK(ChatOf(phone, eve.id).unreadCount == 1);

    // Nothing waits for a device that has it: what one device told the other
    // was confirmed, and is gone from the record of the one that said it.
    // (The third device is no ChatCube and confirms nothing: it is taken off
    // the list first, and what was kept for it goes with it.)
    UltraIMResult removed;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveDevice(IdOf(rogue.device), false, cb); }, removed) &&
          removed);
    CHECK(WaitUntil([&]() { return phone.provider->GetOwnDevices().devices.size() == 2; }));
    CHECK(Say(bob, alice.id, "the last one"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "the last one") && Has(phone, bob.id, "the last one"); }));
    CHECK(alice.provider->MarkRead(bob.id, ""));
    CHECK(WaitUntil([&]() { return ChatOf(phone, bob.id).unreadCount == 0; }));
    Nap(1500);
    alice.provider->Shutdown();
    phone.provider->Shutdown();
    for (const char* name : {"StateAlice", "StateAlicePhone"}) {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, name);
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), name, error, KeyOfStore(home, name)));
        // (What the phone asked for again after it lost its sessions is
        // another matter: such a request is kept until it is purged.)
        CHECK(!store.HasOutbox("s-", alice.id) && store.CountKeptOutbox(alice.id, "s-") == 0);
        store.Close();
    }
    bob.provider->Shutdown();
    carol.provider->Shutdown();
    eve.provider->Shutdown();
}

// ============================================================================
// DIRECT LINKS
// A link is between two devices - a linked device has its own with each
// device of a contact - and the signalling that sets one up is the device's:
// signed with its key, naming the device it is for.
// ============================================================================

ProviderTimings ImpatientLinks() {
    ProviderTimings t = LinkTimings();
    t.linkTimeoutMs = 1500;
    t.linkRetryMs = 6000;
    return t;
}

bool HasTyping(Person& p, const std::string& from) {
    return p.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TypingChange && e.contactId == from && e.isTyping;
    });
}

// Waits until `from` has a link with each of these devices. A link is begun
// when there is something to send, so it says something now and then.
bool LinkedTo(Person& from, const std::string& chat, std::initializer_list<std::string> addresses) {
    for (int round = 0; round < 24; ++round) {
        if (WaitUntil([&]() {
                for (const std::string& address : addresses) {
                    if (!from.provider->IsLinkOpenTo(address)) return false;
                }
                return true;
            }, 3))
            return true;
        Say(from, chat, "(is anybody there?)");
    }
    return false;
}

void TestALinkIsBetweenTwoDevices(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a direct link is between two devices, a linked one too, and set up by them alone\n");
    Person alice, bob, phone, laptop;
    CHECK(alice.Join("WireAlice", relayUrl, base, LinkTimings()) && bob.Join("WireBob", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1) && ListSettled(bob, 1));
    CHECK(LinkByCode(alice, phone, "WireAlicePhone", base, relayUrl));
    CHECK(LinkByCode(bob, laptop, "WireBobLaptop", base, relayUrl));
    const std::string aDesk = alice.provider->GetDeviceId(), aPhone = phone.provider->GetDeviceId();
    const std::string bDesk = bob.provider->GetDeviceId(), bLaptop = laptop.provider->GetDeviceId();
    const std::string toDesk = DeviceAddress(bob.id, bDesk), toLaptop = DeviceAddress(bob.id, bLaptop);
    const std::string toHerDesk = DeviceAddress(alice.id, aDesk), toHerPhone = DeviceAddress(alice.id, aPhone);

    // (A device just linked reads whom its owner let in before it writes to them.)
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && IsContactAt(laptop, alice.id); }));
    // Everybody writes once: each device then knows the other person's devices.
    CHECK(Say(alice, bob.id, "from her desk") && Say(phone, bob.id, "from her phone"));
    CHECK(Say(bob, alice.id, "from his desk") && Say(laptop, alice.id, "from his laptop"));
    CHECK(WaitUntil([&]() {
        for (Person* hers : {&alice, &phone}) {
            if (!Has(*hers, bob.id, "from his desk") || !Has(*hers, bob.id, "from his laptop")) return false;
        }
        for (Person* his : {&bob, &laptop}) {
            if (!Has(*his, alice.id, "from her desk") || !Has(*his, alice.id, "from her phone")) return false;
        }
        return true;
    }, 30));

    // The phone - a linked device - has a link of its own with each of Bob's
    // devices; and his laptop, linked too, has that link from its end.
    CHECK(LinkedTo(phone, bob.id, {toDesk, toLaptop}));
    CHECK(WaitUntil([&]() { return laptop.provider->IsLinkOpenTo(toHerPhone) && bob.provider->IsLinkOpenTo(toHerPhone); }));
    // What she writes on the phone now goes to each of his devices over its
    // link - two copies - and both have it.
    const int overLinks = phone.provider->CountSentOverLink();
    CHECK(Say(phone, bob.id, "over the links"));
    CHECK(WaitUntil([&]() {
        return Has(bob, alice.id, "over the links") && Has(laptop, alice.id, "over the links") &&
               Has(alice, bob.id, "over the links");
    }));
    CHECK(phone.provider->CountSentOverLink() - overLinks >= 2);
    UltraIMMessage sent;
    CHECK(WaitUntil([&]() {
        return Find(phone, bob.id, "over the links", sent) && sent.deliveryStatus == UltraIMDeliveryStatus::Delivered;
    }));
    // No link is begun with her own desk: the relay carries no signalling to
    // oneself, and her own copy goes through it.
    CHECK(phone.provider->CountLinkAttemptsTo(toHerDesk) == 0 && !phone.provider->IsLinkOpenTo(toHerDesk));
    // A file: its parts go over the links too, and each is done with when
    // the device it was for confirms it over the link (nothing else does).
    const fs::path file = base / "wire-notes.bin";
    const std::vector<uint8_t> bytes = WritePattern(file, 70 * 1024, 7);
    UltraIMSendOptions fileOptions;
    fileOptions.clientMessageId = "wire-file-1";
    const int beforeFile = phone.provider->CountSentOverLink();
    CHECK(phone.provider->SendFile(bob.id, UltraCanvas::PathToUtf8(file), fileOptions));
    for (Person* reader : {&bob, &laptop}) {
        UltraIMAttachment got;
        CHECK(WaitUntil([&]() {
            for (const UltraIMMessage& m : History(*reader, alice.id)) {
                if (m.clientMessageId == "wire-file-1") return true;
            }
            return false;
        }));
        CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
            reader->provider->DownloadAttachment(alice.id, "wire-file-1", cb);
        }, got, 40));
    }
    CHECK(phone.provider->CountSentOverLink() - beforeFile >= 2 * 4);      // the message and three parts, twice
    // Each copy is done with when its device has confirmed it over the link:
    // nothing is sent a second time (it would be, every 1.5 seconds).
    Nap(2000);
    const int settled = phone.provider->CountSentOverLink();
    Nap(4000);
    CHECK(phone.provider->CountSentOverLink() == settled);
    // And the other way: from his laptop to both of hers.
    CHECK(LinkedTo(laptop, alice.id, {toHerDesk, toHerPhone}));
    const int fromLaptop = laptop.provider->CountSentOverLink();
    CHECK(Say(laptop, alice.id, "back over the links"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "back over the links") && Has(phone, bob.id, "back over the links"); }));
    CHECK(laptop.provider->CountSentOverLink() - fromLaptop >= 2);
    // "Is typing" goes over each link, too.
    bob.events.Clear();
    laptop.events.Clear();
    CHECK(phone.provider->SetTyping(bob.id, true));
    CHECK(WaitUntil([&]() { return HasTyping(bob, alice.id) && HasTyping(laptop, alice.id); }));

    // ---- a third device of hers that signals as it likes -----------------------
    RogueDevice rogue;
    CHECK(rogue.LinkTo(alice, relayUrl) && rogue.StartSignalling());
    const std::string rogueId = IdOf(rogue.device), rogueAddress = DeviceAddress(alice.id, rogueId);
    CHECK(WaitUntil([&]() {
        return bob.provider->DevicesOf(alice.id).Has(rogueId) && laptop.provider->DevicesOf(alice.id).Has(rogueId);
    }));
    const auto refused = [&](const std::string& to) {
        rogue.links.Ensure(to);
        Nap(2500);
        const bool nothing = !rogue.links.IsOpen(to) && rogue.Answers() == 0;
        rogue.links.Close(to);
        return nothing;
    };
    // Signed with another key than the device's own.
    Identity another = NewKey();
    rogue.forge.signer = &another;
    CHECK(refused(toLaptop));
    // In the name of her phone, with this device's key: the phone's link
    // with the laptop is not taken over by it.
    rogue.forge = {};
    rogue.forge.asDevice = aPhone;
    CHECK(refused(toLaptop));
    CHECK(laptop.provider->IsLinkOpenTo(toHerPhone));
    // A device that is on nobody's list, with a key of its own.
    Identity ghost = NewKey();
    rogue.forge = {};
    rogue.forge.signer = &ghost;
    rogue.forge.asDevice = IdOf(ghost);
    CHECK(refused(toLaptop));
    // Sent to the desk, signed for the laptop: a signal is for the device it names.
    rogue.forge = {};
    rogue.forge.signedFor = bLaptop;
    CHECK(refused(toDesk));
    rogue.forge = {};

    // As itself, it links - with the laptop it asked, and with no other
    // device of his: the desk heard the same signals, which were not for it.
    rogue.links.Ensure(toLaptop);
    CHECK(WaitUntil([&]() { return rogue.links.IsOpen(toLaptop); }, 30));
    CHECK(laptop.provider->IsLinkOpenTo(rogueAddress) && !bob.provider->IsLinkOpenTo(rogueAddress));
    CHECK(rogue.Answers(bLaptop) > 0 && rogue.Answers(bDesk) == 0);
    // What it says over the link is taken as hers, and confirmed over the link.
    CHECK(rogue.SayOverLink(bob.id, bLaptop, bob.provider->GetOwnDevices().KeyOf(bLaptop),
                            RogueDevice::Text("over a link of the third device"), "wire-1"));
    UltraIMMessage taken;
    CHECK(WaitUntil([&]() { return Find(laptop, alice.id, "over a link of the third device", taken); }));
    CHECK(!taken.isOwn && taken.senderId == alice.id);
    CHECK(WaitUntil([&]() { return rogue.Heard("\"ack\"") && rogue.Heard("wire-1"); }));
    CHECK(!Has(bob, alice.id, "over a link of the third device"));     // for the laptop alone
    // Taken off her list, it has no link any more - whatever it does itself.
    UltraIMResult removed;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveDevice(rogueId, false, cb); }, removed) && removed);
    CHECK(WaitUntil([&]() { return !laptop.provider->DevicesOf(alice.id).Has(rogueId); }));
    CHECK(WaitUntil([&]() { return !laptop.provider->IsLinkOpenTo(rogueAddress); }, 5));

    // ---- a device that does not answer is not asked for every message -----------
    // Carol's links give up after 1.5 seconds, and a device is not tried
    // again for 6. Bob's laptop goes away; he stays online at his desk.
    Person carol;
    CHECK(carol.Join("WireCarol", relayUrl, base, ImpatientLinks()) && Befriend(carol, bob));
    CHECK(Say(carol, bob.id, "hello from Carol"));
    CHECK(WaitUntil([&]() { return Has(bob, carol.id, "hello from Carol") && Has(laptop, carol.id, "hello from Carol"); }, 30));
    laptop.provider->Shutdown();
    CHECK(WaitUntil([&]() { return !carol.provider->IsLinkOpenTo(toLaptop); }, 30));
    Nap(8000);      // whatever was tried at the laptop has been given up, and its time of rest is over
    CHECK(WaitUntil([&]() { return carol.provider->MayLinkTo(toLaptop); }));    // (on a slow computer a little later)
    const int tried = carol.provider->CountLinkAttemptsTo(toLaptop);
    CHECK(Say(carol, bob.id, "one try"));
    CHECK(WaitUntil([&]() { return carol.provider->CountLinkAttemptsTo(toLaptop) == tried + 1; }));
    Nap(2200);                                                  // that try has been given up
    CHECK(Say(carol, bob.id, "no second try yet"));
    CHECK(WaitUntil([&]() { return Has(bob, carol.id, "no second try yet"); }));
    Nap(1000);
    CHECK(carol.provider->CountLinkAttemptsTo(toLaptop) == tried + 1);
    // The copies for the laptop wait at the relay, and are there when it is back.
    CHECK(Fresh(laptop, "WireBobLaptop", base) && SignInLinked(laptop, "WireBobLaptop"));
    CHECK(WaitUntil([&]() { return Has(laptop, carol.id, "no second try yet") && Has(laptop, carol.id, "one try"); }, 30));

    // Bob himself away and back: a link to him is tried again at once - for
    // Alice, whose link with his desk ended a moment ago and who would
    // otherwise leave it be for a minute.
    CHECK(LinkedTo(alice, bob.id, {toDesk}));
    laptop.provider->Shutdown();
    bob.provider->SignOut();
    CHECK(WaitUntil([&]() { return !alice.provider->IsLinkOpenTo(toDesk); }, 30));
    // (What is written while he is away goes to the relay, for when he is back.)
    CHECK(Say(alice, bob.id, "while he is away"));
    Nap(300);
    CHECK(WaitUntil([&]() { return !alice.provider->MayLinkTo(toDesk); }));        // left alone, for a minute
    const int beforeBack = alice.provider->CountLinkAttemptsTo(toDesk);
    alice.events.Clear();
    CHECK(bob.Back());
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "while he is away"); }, 30));
    // (Alice's ChatCube has to know that he is back: until the relay has told
    // it, what she writes goes the way it goes to somebody who is away.)
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == bob.id && e.presence == UltraIMPresence::Online;
    }));
    CHECK(alice.provider->CountLinkAttemptsTo(toDesk) == beforeBack);
    // Her ChatCube has heard that he is back: his desk may be tried again, and no minute has passed.
    CHECK(WaitUntil([&]() { return alice.provider->MayLinkTo(toDesk); }));
    CHECK(Say(alice, bob.id, "now that he is back"));
    // (Whichever of the two begins it: his desk has something for her as well - that her message came -
    // and a link that one of them began is answered by the other, not begun a second time.)
    CHECK(WaitUntil([&]() {
        return alice.provider->CountLinkAttemptsTo(toDesk) > beforeBack || alice.provider->IsLinkOpenTo(toDesk);
    }, 30));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "now that he is back"); }, 30));

    // Nothing of what the phone sent waits any more: each copy was confirmed
    // by the device it was for - over its link, or as a message is.
    Nap(1500);
    phone.provider->Shutdown();
    {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, "WireAlicePhone");
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), "WireAlicePhone", error,
                         KeyOfStore(home, "WireAlicePhone")));
        CHECK(!store.HasOutbox("", bob.id) && store.CountKeptOutbox(bob.id) == 0);
        CHECK(!store.HasOutbox("c-", bob.id));      // no part of the file either
        store.Close();
    }
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    carol.provider->Shutdown();
}

// ============================================================================
// A DEVICE THAT IS BACK, BEFORE EVERYBODY KNOWS
// ============================================================================

bool HasFile(Person& p, const std::string& chat, const std::string& clientId, const std::vector<uint8_t>& bytes) {
    if (!WaitUntil([&]() {
            for (const UltraIMMessage& m : History(p, chat)) {
                if (m.clientMessageId == clientId) return true;
            }
            return false;
        }))
        return false;
    UltraIMAttachment got;
    return WaitAttachment([&](UltraIMAttachmentCallback cb) { p.provider->DownloadAttachment(chat, clientId, cb); }, got,
                          40) &&
           got.isDownloaded && ReadBytes(got.localPath) == bytes;
}

// A device that was let back in, and somebody who has not heard so yet: what
// they write in that moment - words, a change of them, a file, to a group,
// over a direct link - reaches it all the same. What is written while it
// really is logged out does not, then or later.
void TestADeviceThatIsBackMissesNothing(const std::string& relayUrl, const fs::path& base) {
    std::printf("  written before it was known that a device is back, and there all the same\n");
    Person alice, bob, phone;
    CHECK(alice.Join("BackAlice", relayUrl, base, LinkTimings()) && bob.Join("BackBob", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "BackPhone", base, relayUrl));
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return bob.provider->DevicesOf(alice.id).devices.size() == 2; }));
    CHECK(Say(bob, alice.id, "to both"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "to both") && Has(phone, bob.id, "to both"); }));
    const std::set<std::string> thePhone = {phoneDevice};
    // The next step is another one's message only when the relay's answer to
    // this one's question has come: Bob knows that the phone is back.
    const auto known = [&](Person& who) {
        return WaitUntil([&]() { return !who.provider->BelievesLoggedOut(alice.id, phoneDevice); });
    };

    // Bob's last word is that her phone is out - and it is not.
    bob.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(Say(bob, alice.id, "just as it came back"));
    UltraIMMessage there;
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "just as it came back") &&
                                   Find(phone, bob.id, "just as it came back", there); }));
    CHECK(there.senderId == bob.id && !there.isOwn && known(bob));
    int copies = 0;
    for (const UltraIMMessage& m : History(phone, bob.id)) copies += m.text == "just as it came back" ? 1 : 0;
    CHECK(copies == 1);
    // A change of it.
    bob.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(bob.provider->EditMessage(alice.id, there.clientMessageId, "just as it came back, corrected"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "just as it came back, corrected") &&
                                   Has(phone, bob.id, "just as it came back, corrected"); }));
    CHECK(known(bob));
    // Over a direct link the relay carries nothing, and has no message to answer.
    CHECK(LinkedTo(bob, alice.id, {DeviceAddress(alice.id, mainDevice), DeviceAddress(alice.id, phoneDevice)}));
    const int overRelay = bob.provider->CountSentOverRelay();
    bob.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(Say(bob, alice.id, "over the link"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "over the link") && Has(phone, bob.id, "over the link"); }));
    CHECK(bob.provider->CountSentOverRelay() == overRelay && known(bob));
    // A file, whose parts are messages of their own.
    const fs::path file = base / "back-notes.bin";
    const std::vector<uint8_t> bytes = WritePattern(file, 150 * 1024, 9);
    UltraIMSendOptions options;
    options.clientMessageId = "back-file-1";
    bob.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(bob.provider->SendFile(alice.id, UltraCanvas::PathToUtf8(file), options));
    CHECK(HasFile(alice, bob.id, "back-file-1", bytes) && HasFile(phone, bob.id, "back-file-1", bytes) && known(bob));
    // A group.
    UltraIMConversation team;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->CreateGroup("Team", {alice.id}, cb); }, team));
    CHECK(WaitUntil([&]() { return !ChatOf(phone, team.conversationId).conversationId.empty() &&
                                   !ChatOf(alice, team.conversationId).conversationId.empty(); }));
    bob.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(Say(bob, team.conversationId, "to the team"));
    CHECK(WaitUntil([&]() { return Has(alice, team.conversationId, "to the team") && Has(phone, team.conversationId, "to the team"); }));
    CHECK(known(bob));

    // Her own main device, which has not heard it either: what she writes
    // there is on the phone, as hers - words, a file, and what she did.
    alice.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(Say(alice, bob.id, "hers, from the desk"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "hers, from the desk") && Find(phone, bob.id, "hers, from the desk", there); }));
    CHECK(there.isOwn && known(alice));
    options.clientMessageId = "back-file-2";
    alice.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(alice.provider->SendFile(bob.id, UltraCanvas::PathToUtf8(file), options));
    CHECK(HasFile(bob, alice.id, "back-file-2", bytes) && HasFile(phone, bob.id, "back-file-2", bytes) && known(alice));
    alice.provider->AssumeSkipped(alice.id, thePhone);
    CHECK(alice.provider->DeleteMessage(bob.id, there.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !Has(phone, bob.id, "hers, from the desk"); }) && known(alice));

    // Written while Bob's ChatCube could not ask any more: closed with the
    // copy held back, and asked about at the next start.
    CHECK(LinkedTo(bob, alice.id, {DeviceAddress(alice.id, phoneDevice)}));
    bob.provider->Shutdown();
    {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, "BackBob");
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), "BackBob", error, KeyOfStore(home, "BackBob")));
        // (Nothing is left of the ones before.)
        CHECK(store.WithheldUsers().empty());
        OutboxEntry held;
        held.clientId = "back-held-1";
        held.conversation = kDirectConversation;
        held.recipient = DeviceAddress(alice.id, phoneDevice);
        held.body = "{\"type\":\"text\",\"text\":\"held back over night\"}";
        held.timestampMs = NowMs();
        held.withheld = true;
        store.AddOutbox(held);
        CHECK(store.WithheldUsers() == std::vector<std::string>{alice.id} && !store.HasOutbox("", alice.id));
        store.Close();
    }
    CHECK(Start(bob, "BackBob", base, relayUrl));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "held back over night"); }));
    CHECK(!Has(alice, bob.id, "held back over night"));     // the phone's copy alone

    // The phone really is logged out now. (Written into the relay's record:
    // its connection stays, and a copy sealed for it would arrive at once.)
    const std::string where = " WHERE user_id='" + alice.id + "' AND device='" + phoneDevice + "'";
    CHECK(Sql(base / "relay.sqlite3", {"UPDATE devices SET logged_out_at=1, logged_out_by=''" + where}));
    bob.provider->AssumeSkipped(alice.id, thePhone);
    alice.provider->AssumeSkipped(alice.id, thePhone);
    const int before = static_cast<int>(History(phone, bob.id).size());
    CHECK(Say(bob, alice.id, "while it is out") && Say(alice, bob.id, "hers, while it is out"));
    options.clientMessageId = "back-file-3";
    CHECK(bob.provider->SendFile(alice.id, UltraCanvas::PathToUtf8(file), options));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "while it is out") && Has(bob, alice.id, "hers, while it is out"); }));
    CHECK(HasFile(alice, bob.id, "back-file-3", bytes));
    Nap(1500);
    CHECK(static_cast<int>(History(phone, bob.id).size()) == before && Waiting(base, alice.id, phoneDevice) == "0");
    CHECK(bob.provider->BelievesLoggedOut(alice.id, phoneDevice) && alice.provider->BelievesLoggedOut(alice.id, phoneDevice));
    // Back again, and the relay's word has not reached them: the next
    // message is on it, and those from the time between are not.
    CHECK(Sql(base / "relay.sqlite3", {"UPDATE devices SET logged_out_at=NULL" + where}));
    CHECK(Say(bob, alice.id, "and back") && Say(alice, bob.id, "hers, and back"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "and back") && Has(phone, bob.id, "hers, and back"); }));
    CHECK(known(bob) && known(alice));
    Nap(500);
    CHECK(static_cast<int>(History(phone, bob.id).size()) == before + 2);

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// ============================================================================
// LINKED A MOMENT AGO
// The relay tells everybody that somebody linked a device, one after the
// other. Until it has told them, they write by the list they know - and the
// device that was linked in that moment is to have what they write all the
// same, and nothing from before it was linked.
// ============================================================================

int Copies(Person& p, const std::string& chat, const std::string& text) {
    int copies = 0;
    for (const UltraIMMessage& m : History(p, chat)) copies += m.text == text ? 1 : 0;
    return copies;
}

void TestADeviceLinkedAMomentAgoMissesNothing(const std::string& relayUrl, const fs::path& base) {
    std::printf("  written before it was known that a device was linked, and there all the same\n");
    Person alice, bob, phone, tablet;
    CHECK(alice.Join("LateAlice", relayUrl, base, LinkTimings()) && bob.Join("LateBob", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(Say(bob, alice.id, "before the phone") && Say(alice, bob.id, "hers, before the phone"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "before the phone") && Has(bob, alice.id, "hers, before the phone"); }));
    // What each of them knows until the relay has told them.
    const DeviceListState bobKnew = ListOf(bob, alice.id, 1), aliceKnew = alice.provider->GetOwnDevices();
    // The phone is linked, and the relay's word of it does not reach Bob.
    bob.provider->AssumeNotTold(true);
    CHECK(LinkByCode(alice, phone, "LatePhone", base, relayUrl));
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();
    CHECK(ListOf(bob, alice.id, 1).devices.size() == 1);
    CHECK(Say(bob, alice.id, "just as it was linked"));
    UltraIMMessage there;
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "just as it was linked") &&
                                   Find(phone, bob.id, "just as it was linked", there); }));
    CHECK(there.senderId == bob.id && !there.isOwn && ListOf(bob, alice.id, 2).devices.size() == 2);
    bob.provider->AssumeNotTold(false);
    // The same again, from here on by the list as it was. A change of the
    // message, and its deletion.
    bob.provider->AssumeDevices(alice.id, bobKnew);
    CHECK(bob.provider->EditMessage(alice.id, there.clientMessageId, "just as it was linked, corrected"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "just as it was linked, corrected") &&
                                   Has(phone, bob.id, "just as it was linked, corrected"); }));
    ListOf(bob, alice.id, 2);
    bob.provider->AssumeDevices(alice.id, bobKnew);
    CHECK(bob.provider->DeleteMessage(alice.id, there.clientMessageId, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return !Has(alice, bob.id, "just as it was linked, corrected") &&
                                   !Has(phone, bob.id, "just as it was linked, corrected"); }));
    ListOf(bob, alice.id, 2);

    // Over a direct link, which no relay answers: her main device says how
    // far the list is - to somebody who knew it, and to somebody who knew
    // that device by its certificate alone, and does not send it there twice.
    CHECK(LinkedTo(bob, alice.id, {DeviceAddress(alice.id, mainDevice), DeviceAddress(alice.id, phoneDevice)}));
    DeviceListState byCertificate;
    byCertificate.devices = {{mainDevice, Base64(bobKnew.KeyOf(mainDevice))}};
    for (const DeviceListState& knew : {bobKnew, byCertificate}) {
        const std::string text = knew.seq == 0 ? "over the link, to a certificate" : "over the link";
        const int overRelay = bob.provider->CountSentOverRelay(), overLink = bob.provider->CountSentOverLink();
        bob.provider->AssumeDevices(alice.id, knew);
        CHECK(Say(bob, alice.id, text));
        CHECK(WaitUntil([&]() { return Has(alice, bob.id, text) && Has(phone, bob.id, text); }));
        CHECK(ListOf(bob, alice.id, 2).devices.size() == 2);
        Nap(300);
        CHECK(bob.provider->CountSentOverRelay() == overRelay && bob.provider->CountSentOverLink() == overLink + 2);
    }
    // A file, whose parts are messages of their own.
    const fs::path file = base / "late-notes.bin";
    const std::vector<uint8_t> bytes = WritePattern(file, 150 * 1024, 11);
    UltraIMSendOptions options;
    options.clientMessageId = "late-file-1";
    bob.provider->AssumeDevices(alice.id, bobKnew);
    CHECK(bob.provider->SendFile(alice.id, UltraCanvas::PathToUtf8(file), options));
    CHECK(HasFile(alice, bob.id, "late-file-1", bytes) && HasFile(phone, bob.id, "late-file-1", bytes));
    ListOf(bob, alice.id, 2);
    // A group.
    UltraIMConversation team;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->CreateGroup("Team", {alice.id}, cb); }, team));
    CHECK(WaitUntil([&]() { return !ChatOf(phone, team.conversationId).conversationId.empty() &&
                                   !ChatOf(alice, team.conversationId).conversationId.empty(); }));
    bob.provider->AssumeDevices(alice.id, bobKnew);
    CHECK(Say(bob, team.conversationId, "to the team"));
    CHECK(WaitUntil([&]() { return Has(alice, team.conversationId, "to the team") && Has(phone, team.conversationId, "to the team"); }));
    ListOf(bob, alice.id, 2);

    // Her main device, while the entry for the phone is on its way to the
    // relay: what she writes there is on the phone, as hers.
    alice.provider->AssumeDevices(alice.id, aliceKnew, true);
    CHECK(Say(alice, bob.id, "hers, while it was being linked"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "hers, while it was being linked") &&
                                   Find(phone, bob.id, "hers, while it was being linked", there); }));
    CHECK(there.isOwn && ListOf(alice, alice.id, 2).devices.size() == 2);
    alice.provider->AssumeDevices(alice.id, alice.provider->GetOwnDevices());

    // A third device: neither the phone nor Bob has heard of it.
    CHECK(Say(phone, bob.id, "hers, before the tablet"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "hers, before the tablet") && Has(alice, bob.id, "hers, before the tablet"); }));
    const DeviceListState bobKnewTwo = ListOf(bob, alice.id, 2), phoneKnew = ListOf(phone, alice.id, 2);
    CHECK(LinkByCode(alice, tablet, "LateTablet", base, relayUrl));
    ListOf(bob, alice.id, 3);
    ListOf(phone, alice.id, 3);
    phone.provider->AssumeDevices(alice.id, phoneKnew);
    CHECK(Say(phone, bob.id, "hers, from the phone"));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "hers, from the phone") && Has(alice, bob.id, "hers, from the phone") &&
                                   Find(tablet, bob.id, "hers, from the phone", there); }));
    CHECK(there.isOwn);
    ListOf(phone, alice.id, 3);
    options.clientMessageId = "late-file-2";
    phone.provider->AssumeDevices(alice.id, phoneKnew);
    CHECK(phone.provider->SendFile(bob.id, UltraCanvas::PathToUtf8(file), options));
    CHECK(HasFile(bob, alice.id, "late-file-2", bytes) && HasFile(tablet, bob.id, "late-file-2", bytes) &&
          HasFile(alice, bob.id, "late-file-2", bytes));
    ListOf(phone, alice.id, 3);
    phone.provider->AssumeDevices(alice.id, phoneKnew);
    CHECK(phone.provider->DeleteMessage(bob.id, there.clientMessageId, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !Has(tablet, bob.id, "hers, from the phone") && !Has(alice, bob.id, "hers, from the phone"); }));
    bob.provider->AssumeDevices(alice.id, bobKnewTwo);
    CHECK(Say(bob, alice.id, "to all three"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "to all three") && Has(phone, bob.id, "to all three") &&
                                   Has(tablet, bob.id, "to all three"); }));
    ListOf(bob, alice.id, 3);

    // Closed before Bob's ChatCube had read the list: at the next start.
    bob.provider->Shutdown();
    {
        Store store;
        std::string error;
        const fs::path home = HomeOf(base, "LateBob");
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), "LateBob", error, KeyOfStore(home, "LateBob")));
        CHECK(store.WithheldUsers().empty());       // nothing is left of the ones before
        OutboxEntry note;
        note.clientId = "late-note-1";
        note.conversation = kDirectConversation;
        note.recipient = alice.id;
        note.body = "{\"type\":\"text\",\"text\":\"noted over night\"}";
        note.timestampMs = NowMs();
        note.withheld = true;
        note.listSeq = 2;
        note.listUpTo = 3;
        store.AddOutbox(note);
        store.Close();
    }
    CHECK(Start(bob, "LateBob", base, relayUrl));
    CHECK(WaitUntil([&]() { return Has(tablet, bob.id, "noted over night"); }));
    CHECK(!Has(alice, bob.id, "noted over night") && !Has(phone, bob.id, "noted over night"));

    // Each once - and nothing on a device from before it was linked.
    Nap(500);
    for (const char* text : {"over the link", "over the link, to a certificate", "to all three"})
        CHECK(Copies(alice, bob.id, text) == 1 && Copies(phone, bob.id, text) == 1);
    CHECK(Copies(phone, bob.id, "hers, while it was being linked") == 1);
    CHECK(!Has(phone, bob.id, "before the phone") && !Has(phone, bob.id, "hers, before the phone"));
    CHECK(History(tablet, bob.id).size() == 3);     // the file, to all three, noted over night

    // A device that is off the list, which Bob has not been told: the relay
    // does not keep what he seals for it, and he sends that to the one that
    // came instead. (As if the phone were the only one he knew, so that
    // nothing but its copy can say so.)
    UltraIMResult r;
    bob.provider->AssumeNotTold(true);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveDevice(phoneDevice, false, cb); }, r) && r);
    CHECK(WaitGone(phone));
    DeviceListState onlyThePhone = bobKnewTwo;
    onlyThePhone.devices.erase(std::remove_if(onlyThePhone.devices.begin(), onlyThePhone.devices.end(),
                                              [&](const ListedDevice& d) { return d.id != phoneDevice; }),
                               onlyThePhone.devices.end());
    bob.provider->AssumeDevices(alice.id, onlyThePhone);
    CHECK(Say(bob, alice.id, "to a device that is gone"));
    CHECK(WaitUntil([&]() { return Has(tablet, bob.id, "to a device that is gone"); }));
    CHECK(ListOf(bob, alice.id, 4).devices.size() == 1);
    // And one that is off the list by the time Bob reads it: what still
    // waited for it goes there, too.
    bob.provider->AssumeNotTold(false);
    bob.provider->AssumeDevices(alice.id, onlyThePhone);
    CHECK(Say(bob, alice.id, "waiting for a device that is gone"));
    bob.provider->ReadDevicesOf(alice.id);
    CHECK(WaitUntil([&]() { return Has(tablet, bob.id, "waiting for a device that is gone"); }));
    CHECK(!Has(alice, bob.id, "to a device that is gone") && !Has(alice, bob.id, "waiting for a device that is gone"));

    for (Person* p : {&alice, &bob, &phone, &tablet}) p->provider->Shutdown();
}

// ============================================================================
// AT HOME
// The local network is between devices: each proves its own key and shows
// its ID's certificate for it. A linked device takes part, and the owner's
// own devices find each other - and link, which the relay does not do for
// them.
// ============================================================================

// A connection to a ChatCube's local-network port, frame by frame, with a
// handshake of its own making.
struct RawLan {
    UltraNetHandle socket = UltraNetInvalidHandle;
    std::vector<uint8_t> pending;
    std::string theirAddress, theirNonce;

    ~RawLan() { Close(); }
    void Close() {
        if (socket != UltraNetInvalidHandle) UltraNet_SocketClose(socket);
        socket = UltraNetInvalidHandle;
    }
    bool Connect(int port) {
        UltraNetSocketOptions options;
        options.noDelay = true;
        socket = UltraNet_TcpConnect("127.0.0.1", port, options);
        return socket != UltraNetInvalidHandle;
    }
    bool Write(const JSONValue& frame) {
        const std::string text = UltraCanvas::JSON::Serialize(frame);
        std::vector<uint8_t> bytes(4 + text.size());
        const uint32_t n = static_cast<uint32_t>(text.size());
        bytes[0] = static_cast<uint8_t>(n >> 24);
        bytes[1] = static_cast<uint8_t>(n >> 16);
        bytes[2] = static_cast<uint8_t>(n >> 8);
        bytes[3] = static_cast<uint8_t>(n);
        std::copy(text.begin(), text.end(), bytes.begin() + 4);
        size_t at = 0;
        while (at < bytes.size()) {
            const std::vector<uint8_t> rest(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end());
            int sent = 0;
            if (!UltraNet_TcpSend(socket, rest, sent).success || sent <= 0) return false;
            at += static_cast<size_t>(sent);
        }
        return true;
    }
    // 1: a frame; 0: nothing came in that time; -1: the other side closed.
    int Read(JSONValue& out, int waitMs) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMs);
        for (;;) {
            if (pending.size() >= 4) {
                const size_t n = (static_cast<size_t>(pending[0]) << 24) | (static_cast<size_t>(pending[1]) << 16) |
                                 (static_cast<size_t>(pending[2]) << 8) | static_cast<size_t>(pending[3]);
                if (pending.size() >= 4 + n) {
                    const std::string text(pending.begin() + 4, pending.begin() + 4 + static_cast<std::ptrdiff_t>(n));
                    pending.erase(pending.begin(), pending.begin() + 4 + static_cast<std::ptrdiff_t>(n));
                    UltraCanvas::JSONParseResult parsed;
                    out = UltraCanvas::JSON::Parse(text, &parsed);
                    return 1;
                }
            }
            if (std::chrono::steady_clock::now() >= end) return 0;
            std::vector<uint8_t> chunk;
            const UltraNetResult r = UltraNet_TcpReceive(socket, chunk, 65536, 200);
            if (r.success && chunk.empty()) return -1;
            if (!r.success) {
                if (r.code == UltraNetResultCode::Timeout) continue;
                return -1;
            }
            pending.insert(pending.end(), chunk.begin(), chunk.end());
        }
    }
    // Who is there, by their hello.
    bool TheirHello() {
        JSONValue hello;
        if (Read(hello, 5000) != 1 || hello["t"].GetString() != "hello") return false;
        theirAddress = DeviceAddress(hello["id"].GetString(), DeviceIdFor(FromBase64(hello["dk"].GetString())));
        theirNonce = hello["nonce"].GetString();
        return hello["v"].GetInteger(0) == 2 && !hello["cert"].GetString().empty();
    }
    // `deviceKey` empty: a ChatCube from before devices, which names no device.
    bool Hello(const std::string& user, const std::vector<uint8_t>& idKey, const std::vector<uint8_t>& deviceKey,
               const std::string& cert) {
        JSONValue hello = JSONValue::MakeObject();
        hello.Set("t", JSONValue("hello"));
        hello.Set("v", JSONValue(static_cast<int64_t>(deviceKey.empty() ? 1 : 2)));
        hello.Set("id", JSONValue(user));
        hello.Set("pk", JSONValue(Base64(idKey)));
        if (!deviceKey.empty()) {
            hello.Set("dk", JSONValue(Base64(deviceKey)));
            hello.Set("cert", JSONValue(cert));
        }
        hello.Set("name", JSONValue("Somebody nearby"));
        hello.Set("nonce", JSONValue("0123456789abcdefghijkl"));
        return Write(hello);
    }
    // Signed by `signer`, as the device at `myAddress`.
    bool Auth(const Identity& signer, const std::string& myAddress) {
        JSONValue auth = JSONValue::MakeObject();
        auth.Set("t", JSONValue("auth"));
        auth.Set("sig", JSONValue(Sign(signer, LanAuthMessage(theirNonce, myAddress, theirAddress))));
        return Write(auth);
    }
    // Whether the other side closes within that time (what it still says is passed over).
    bool Closed(int waitMs = 4000) {
        JSONValue frame;
        for (;;) {
            const int r = Read(frame, waitMs);
            if (r != 1) return r == -1;
        }
    }
};

// Signs out and in again with the local network on (a setting of each device).
bool OnTheLocalNetwork(Person& p) {
    p.provider->SignOut();
    p.login.localNetwork = true;
    return p.Back() && p.provider->GetLanPort() > 0;
}

void TestDevicesAtHome(const std::string& relayUrl, const fs::path& base) {
    std::printf("  at home: the local network is between devices - a linked one too, and the owner's own\n");
    Person alice, bob, phone, laptop;
    alice.login.localNetwork = true;
    bob.login.localNetwork = true;
    CHECK(alice.Join("HomeAlice", relayUrl, base, LinkTimings()) && bob.Join("HomeBob", relayUrl, base, LinkTimings()));
    CHECK(alice.provider->GetLanPort() > 0 && bob.provider->GetLanPort() > 0);
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1) && ListSettled(bob, 1));
    CHECK(LinkByCode(alice, phone, "HomeAlicePhone", base, relayUrl));
    CHECK(LinkByCode(bob, laptop, "HomeBobLaptop", base, relayUrl));
    // A linked device takes part: it proves its own key, and has its ID's certificate for it.
    CHECK(OnTheLocalNetwork(phone) && OnTheLocalNetwork(laptop));
    const std::string aDesk = alice.provider->GetDeviceId(), aPhone = phone.provider->GetDeviceId();
    const std::string bLaptop = laptop.provider->GetDeviceId();
    const std::string toHerDesk = DeviceAddress(alice.id, aDesk), toHerPhone = DeviceAddress(alice.id, aPhone);
    const std::string toLaptop = DeviceAddress(bob.id, bLaptop);
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && IsContactAt(laptop, alice.id); }));

    // ---- her own two devices ------------------------------------------------------
    // (By address here; in a home they see each other's announcement.)
    alice.events.Clear();
    phone.provider->AddLanAddress("127.0.0.1", alice.provider->GetLanPort());
    CHECK(WaitUntil([&]() { return alice.provider->IsOnLanWith(toHerPhone) && phone.provider->IsOnLanWith(toHerDesk); }));
    // Bob is away, with both his devices: what she writes at her desk is
    // on her phone over a link between her own two devices - set up over
    // the local network, which the relay would not do for them.
    bob.provider->SignOut();
    laptop.provider->SignOut();
    CHECK(WaitUntil([&]() { return ChatOf(alice, bob.id).presence != UltraIMPresence::Online; }));
    CHECK(Say(alice, bob.id, "first, while Bob is away"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "first, while Bob is away"); }));
    CHECK(LinkedTo(alice, bob.id, {toHerPhone}));
    CHECK(phone.provider->IsLinkOpenTo(toHerDesk));
    const int overLink = alice.provider->CountSentOverLink();
    CHECK(Say(alice, bob.id, "second, at home"));
    UltraIMMessage onPhone, atDesk;
    CHECK(WaitUntil([&]() { return Find(phone, bob.id, "second, at home", onPhone); }));
    CHECK(onPhone.isOwn && alice.provider->CountSentOverLink() - overLink >= 1);
    // And from the phone to the desk.
    const int fromPhone = phone.provider->CountSentOverLink();
    CHECK(Say(phone, bob.id, "third, from the phone"));
    CHECK(WaitUntil([&]() { return Find(alice, bob.id, "third, from the phone", atDesk); }));
    CHECK(atDesk.isOwn && phone.provider->CountSentOverLink() - fromPhone >= 1);
    // That her own device has it does not say that Bob has.
    Nap(800);
    CHECK(Find(alice, bob.id, "second, at home", atDesk));
    CHECK(atDesk.deliveryStatus != UltraIMDeliveryStatus::Delivered && atDesk.deliveryStatus != UltraIMDeliveryStatus::Read);
    // Nobody was told that she is near herself.
    CHECK(!alice.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == alice.id;
    }));

    // ---- two linked devices of two people ------------------------------------------
    CHECK(bob.Back() && laptop.Back());
    laptop.provider->AddLanAddress("127.0.0.1", phone.provider->GetLanPort());
    CHECK(WaitUntil([&]() { return phone.provider->IsOnLanWith(toLaptop) && laptop.provider->IsOnLanWith(toHerPhone); }));
    CHECK(phone.provider->IsOnLan(bob.id) && laptop.provider->IsOnLan(alice.id));
    CHECK(Say(phone, bob.id, "across the room"));
    CHECK(WaitUntil([&]() { return Has(laptop, alice.id, "across the room") && Has(bob, alice.id, "across the room"); }, 30));

    // ---- who is let in --------------------------------------------------------------
    const int port = alice.provider->GetLanPort();
    std::string error;
    Identity mal, other;
    CHECK(CreateIdentity(mal, error) && CreateIdentity(other, error));
    Identity malDevice = NewKey(), wrong = NewKey();
    const std::string malAddress = DeviceAddress(mal.userId, IdOf(malDevice));
    const std::string malCert = MakeDeviceCert(mal, malDevice.signPublic);
    // Somebody nearby whose device proves itself: connected (and nobody's contact for that).
    {
        RawLan raw;
        CHECK(raw.Connect(port) && raw.TheirHello());
        CHECK(raw.theirAddress == toHerDesk);
        CHECK(raw.Hello(mal.userId, mal.signPublic, malDevice.signPublic, malCert) && raw.Auth(malDevice, malAddress));
        CHECK(WaitUntil([&]() { return alice.provider->IsOnLanWith(malAddress); }, 5));
    }
    CHECK(WaitUntil([&]() { return !alice.provider->IsOnLanWith(malAddress); }, 10));
    const auto refused = [&](const std::string& address, const std::function<void(RawLan&)>& speak) {
        RawLan raw;
        if (!raw.Connect(port) || !raw.TheirHello()) return false;
        speak(raw);
        return raw.Closed() && !alice.provider->IsOnLanWith(address);
    };
    // A certificate that is another ID's word for the device, not this one's.
    CHECK(refused(malAddress, [&](RawLan& raw) {
        raw.Hello(mal.userId, mal.signPublic, malDevice.signPublic, MakeDeviceCert(other, malDevice.signPublic));
        raw.Auth(malDevice, malAddress);
    }));
    // An ID that is not its key's - with that key's word for the device
    // under the other ID's name, so that nothing else is wrong with it.
    const std::string asOther = DeviceAddress(other.userId, IdOf(malDevice));
    const std::string certAsOther = Sign(mal, DeviceCertMessage(other.userId, Base64(malDevice.signPublic)));
    CHECK(Verify(mal.signPublic, DeviceCertMessage(other.userId, Base64(malDevice.signPublic)), certAsOther));
    CHECK(refused(asOther, [&](RawLan& raw) {
        raw.Hello(other.userId, mal.signPublic, malDevice.signPublic, certAsOther);
        raw.Auth(malDevice, asOther);
    }));
    // The handshake signed with another key than the device's.
    CHECK(refused(malAddress, [&](RawLan& raw) {
        raw.Hello(mal.userId, mal.signPublic, malDevice.signPublic, malCert);
        raw.Auth(wrong, malAddress);
    }));
    // A ChatCube from before devices: it names no device, and its ID's key signs.
    CHECK(refused(malAddress, [&](RawLan& raw) {
        raw.Hello(mal.userId, mal.signPublic, {}, std::string());
        raw.Auth(mal, mal.userId);
    }));
    // This very device does not connect to itself.
    alice.provider->AddLanAddress("127.0.0.1", port);
    Nap(2500);
    CHECK(!alice.provider->IsOnLanWith(toHerDesk));

    // A device of hers: let in while it is on her list - and not once the
    // list took it out, though its certificate still holds.
    RogueDevice rogue;
    CHECK(rogue.LinkTo(alice, relayUrl));
    const std::string rogueId = IdOf(rogue.device), rogueAddress = DeviceAddress(alice.id, rogueId);
    CHECK(!rogue.cert.empty() && VerifyDeviceCert(rogue.idKey, alice.id, rogue.device.signPublic, rogue.cert));
    CHECK(WaitUntil([&]() { return alice.provider->GetOwnDevices().Has(rogueId); }));
    const auto asRogue = [&](RawLan& raw) {
        raw.Hello(alice.id, rogue.idKey, rogue.device.signPublic, rogue.cert);
        raw.Auth(rogue.device, rogueAddress);
    };
    {
        RawLan raw;
        CHECK(raw.Connect(port) && raw.TheirHello());
        asRogue(raw);
        CHECK(WaitUntil([&]() { return alice.provider->IsOnLanWith(rogueAddress); }, 5));
    }
    CHECK(WaitUntil([&]() { return !alice.provider->IsOnLanWith(rogueAddress); }, 10));
    UltraIMResult removed;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveDevice(rogueId, false, cb); }, removed) && removed);
    CHECK(WaitUntil([&]() { return !alice.provider->GetOwnDevices().Has(rogueId); }));
    CHECK(refused(rogueAddress, asRogue));

    // Her phone goes: nobody is told that she went away from herself.
    alice.events.Clear();
    phone.provider->Shutdown();
    CHECK(WaitUntil([&]() { return !alice.provider->IsOnLanWith(toHerPhone); }, 20));
    Nap(300);
    CHECK(!alice.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == alice.id;
    }));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    laptop.provider->Shutdown();
}

// ============================================================================
// CALLS
// A call rings on every device of the person called. The first device to
// answer has it - from then on the call is between two devices - and the
// others stop ringing. A linked device calls and is called like the main one.
// ============================================================================

bool Rings(Person& p, const std::string& callId) {
    return p.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == callId;
    });
}

// `why`: the reason it gives ("*": any).
bool CallIs(Person& p, const std::string& callId, UltraIMCallState state, const std::string& why = "*") {
    return p.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallStateChange && e.callId == callId && e.callState == state &&
               (why == "*" || e.errorText == why);
    });
}

bool CallIsOver(Person& p, const std::string& callId) {
    return p.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallStateChange && e.callId == callId &&
               (e.callState == UltraIMCallState::Ended || e.callState == UltraIMCallState::Failed);
    });
}

void TestACallRingsOnEveryDevice(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a call rings on every device; the first to answer has it; a linked device calls\n");
    if (!UltraRtc_GetCapabilities().audio) {
        std::printf("    SKIP (this build has no audio codec)\n");
        return;
    }
    Person alice, bob, phone, laptop;
    CHECK(alice.Join("CallAlice", relayUrl, base, LinkTimings()) && bob.Join("CallBob", relayUrl, base, LinkTimings()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1) && ListSettled(bob, 1));
    CHECK(LinkByCode(alice, phone, "CallAlicePhone", base, relayUrl));
    CHECK(LinkByCode(bob, laptop, "CallBobLaptop", base, relayUrl));
    for (Person* p : {&alice, &bob, &phone, &laptop}) p->provider->SetCallUseDevices(false);
    const std::string bDesk = bob.provider->GetDeviceId(), bLaptop = laptop.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && IsContactAt(laptop, alice.id); }));
    // A third device of hers, which hears what her devices hear and says
    // what it likes - and one of his.
    RogueDevice rogue, his;
    CHECK(rogue.LinkTo(alice, relayUrl) && rogue.StartSignalling());
    CHECK(his.LinkTo(bob, relayUrl) && his.StartSignalling());
    CHECK(WaitUntil([&]() {
        return bob.provider->DevicesOf(alice.id).Has(IdOf(rogue.device)) &&
               laptop.provider->DevicesOf(alice.id).Has(IdOf(rogue.device)) &&
               alice.provider->DevicesOf(bob.id).Has(IdOf(his.device));
    }));
    const std::string aDesk = alice.provider->GetDeviceId();

    // From her desk: both of his devices ring. His laptop - a linked device
    // - answers: the call is her desk's and the laptop's, and his desk stops.
    std::string one;
    CHECK(alice.provider->CanCall(bob.id, false) && alice.provider->StartCall(bob.id, false, one));
    CHECK(Rings(bob, one) && Rings(laptop, one));
    CHECK(laptop.provider->AcceptCall(one, false));
    CHECK(CallIs(alice, one, UltraIMCallState::Active) && CallIs(laptop, one, UltraIMCallState::Active));
    CHECK(CallIs(bob, one, UltraIMCallState::Ended, "answered elsewhere"));
    // Nobody called her: her phone did not ring.
    CHECK(!phone.events.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::CallReceive; }));
    // The call is with her desk: another device of hers that knows of it
    // is not heard in it - it cannot hang up for her.
    rogue.Signal(DeviceAddress(bob.id, bLaptop), "hangup", one, std::string());
    // And it is with his laptop, which answered: no other device of his is
    // heard in it either.
    his.Signal(DeviceAddress(alice.id, aDesk), "hangup", one, std::string());
    Nap(1500);
    CHECK(!CallIsOver(laptop, one) && !CallIsOver(alice, one));
    CHECK(alice.provider->EndCall(one));
    CHECK(CallIs(laptop, one, UltraIMCallState::Ended));

    // From her phone, a linked device: it calls like any other.
    std::string two;
    CHECK(phone.provider->CanCall(bob.id, false) && phone.provider->StartCall(bob.id, false, two));
    CHECK(Rings(bob, two) && Rings(laptop, two));
    CHECK(bob.provider->AcceptCall(two, false));
    CHECK(CallIs(phone, two, UltraIMCallState::Active) && CallIs(bob, two, UltraIMCallState::Active));
    CHECK(CallIs(laptop, two, UltraIMCallState::Ended, "answered elsewhere"));
    CHECK(bob.provider->EndCall(two));
    CHECK(CallIs(phone, two, UltraIMCallState::Ended));

    // Declined on one device: the other stops ringing, and she is told.
    std::string three;
    CHECK(alice.provider->StartCall(bob.id, false, three));
    CHECK(Rings(bob, three) && Rings(laptop, three));
    CHECK(laptop.provider->EndCall(three));
    CHECK(CallIs(alice, three, UltraIMCallState::Ended, "declined"));
    CHECK(CallIs(bob, three, UltraIMCallState::Ended, "declined elsewhere"));

    // Given up while it rings: missed, on both.
    std::string four;
    CHECK(alice.provider->StartCall(bob.id, false, four));
    CHECK(Rings(bob, four) && Rings(laptop, four));
    CHECK(alice.provider->EndCall(four));
    CHECK(CallIs(bob, four, UltraIMCallState::Ended, "missed") && CallIs(laptop, four, UltraIMCallState::Ended, "missed"));

    // "Every device" is for a call alone: a link's offer that names no
    // device is answered by none.
    const std::string everyDevice = DeviceAddress(bob.id, "*");
    rogue.links.Ensure(everyDevice);
    Nap(2500);
    CHECK(!rogue.links.IsOpen(everyDevice) && rogue.Answers() == 0);
    rogue.links.Close(everyDevice);
    (void)bDesk;

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
    laptop.provider->Shutdown();
}

// ============================================================================
// GROUPS FROM ANY DEVICE
// A linked device makes a group and changes who is in it: it signs the entry
// itself, and the others follow the group's list as ever.
// ============================================================================

bool IsIn(Person& p, const std::string& group, const std::string& member) {
    const UltraIMConversation chat = ChatOf(p, group);
    return std::find(chat.memberIds.begin(), chat.memberIds.end(), member) != chat.memberIds.end();
}

void TestALinkedDeviceMakesAGroupAndChangesIt(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a linked device makes a group and changes who is in it\n");
    Person alice, bob, carol, phone;
    CHECK(alice.Join("GroupAlice", relayUrl, base, LinkTimings()) && bob.Join("GroupBob", relayUrl, base, Quick()) &&
          carol.Join("GroupCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "GroupAlicePhone", base, relayUrl));
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && IsContactAt(phone, carol.id); }));

    // Made on the phone (the relay said at its sign-in that it takes a
    // device's entry): hers on her desk too, and Bob is in it.
    UltraIMConversation none, team;
    UltraIMResult refused;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { phone.provider->CreateGroup("Team", {bob.id}, cb); }, team));
    const std::string group = team.conversationId;
    CHECK(IsGroupId(group));
    CHECK(WaitUntil([&]() {
        return !ChatOf(alice, group).conversationId.empty() && !ChatOf(bob, group).conversationId.empty();
    }));
    CHECK(IsIn(bob, group, alice.id) && IsIn(alice, group, bob.id));
    // Bob follows the list the phone signed: what he writes is sealed for her devices.
    CHECK(Say(bob, group, "hello team"));
    CHECK(WaitUntil([&]() { return Has(phone, group, "hello team") && Has(alice, group, "hello team"); }));
    CHECK(Say(phone, group, "from the phone"));
    CHECK(WaitUntil([&]() { return Has(bob, group, "from the phone") && Has(alice, group, "from the phone"); }));

    // The phone adds Carol: she is in it for everybody, and reads what is written from then on.
    UltraIMConversation changed;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { phone.provider->AddGroupMembers(group, {carol.id}, cb); },
                           changed));
    CHECK(WaitUntil([&]() {
        return !ChatOf(carol, group).conversationId.empty() && IsIn(bob, group, carol.id) && IsIn(alice, group, carol.id);
    }));
    CHECK(Say(bob, group, "welcome Carol"));
    CHECK(WaitUntil([&]() { return Has(carol, group, "welcome Carol") && Has(phone, group, "welcome Carol"); }));
    // Her desk - with the ID's key, as before - and her phone take turns in one list.
    UltraIMResult done;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveGroupMember(group, bob.id, cb); }, done) && done);
    CHECK(WaitUntil([&]() { return ChatOf(bob, group).conversationId.empty() && !IsIn(phone, group, bob.id); }));
    // The phone opens the group; Bob comes back by himself.
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { phone.provider->SetGroupPublic(group, true, cb); }, changed));
    CHECK(WaitUntil([&]() { return ChatOf(carol, group).isPublic; }));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->JoinGroup(group, cb); }, changed));
    CHECK(WaitUntil([&]() { return IsIn(phone, group, bob.id) && IsIn(carol, group, bob.id); }));
    // The phone takes Carol out: she is out for everybody.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->RemoveGroupMember(group, carol.id, cb); }, done) && done);
    CHECK(WaitUntil([&]() {
        return ChatOf(carol, group).conversationId.empty() && !IsIn(bob, group, carol.id) && !IsIn(alice, group, carol.id);
    }));
    CHECK(Say(phone, group, "the three of us"));
    CHECK(WaitUntil([&]() { return Has(bob, group, "the three of us") && Has(alice, group, "the three of us"); }));
    Nap(500);
    CHECK(!Has(carol, group, "the three of us"));

    // With a relay from before 1.14 all this is the main device's to do,
    // and the phone says so - for a new group, and for a change to this one.
    phone.provider->SetRelayTakesDeviceEntries(false);
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { phone.provider->CreateGroup("Later", {bob.id}, cb); },
                            none, &refused));
    CHECK(refused.code == UltraIMResultCode::CapabilityMissing && refused.message.find("1.14.0") != std::string::npos);
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { phone.provider->AddGroupMembers(group, {carol.id}, cb); },
                            none, &refused));
    CHECK(refused.code == UltraIMResultCode::CapabilityMissing);
    // Her desk signs with the ID's key, whatever the relay.
    alice.provider->SetRelayTakesDeviceEntries(false);
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.provider->AddGroupMembers(group, {carol.id}, cb); },
                           changed));
    CHECK(WaitUntil([&]() { return IsIn(bob, group, carol.id); }));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    carol.provider->Shutdown();
    phone.provider->Shutdown();
}

// ============================================================================
// A LOGOUT CONFIRMED BY AN AUTHENTICATOR'S CODE
// For an owner whose e-mail can be read on the devices that may be stolen:
// the main device registers an authenticator, and from then on its code -
// and no e-mailed link - confirms a logout, at once; a main device that was
// logged out comes back with the code too.
// ============================================================================

// The authenticator its owner holds: what it shows for the key of an
// otpauth:// link - now, or `ahead` half minutes from now.
struct Authenticator {
    UltraCryptSecureBuffer secret;
    UltraCanvas::Otp::Parameters params;

    bool Add(const std::string& link) { return static_cast<bool>(UltraCanvas::Otp::ParseOtpAuthUri(link, params, secret)); }
    std::string Code(int ahead = 0) const {
        std::string code;
        UltraCanvas::Otp::GenerateTotp(secret, params, static_cast<int64_t>(std::time(nullptr)) + 30 * ahead, code);
        return code;
    }
    // Six digits that are none of the codes around now.
    std::string Wrong() const {
        for (const char* guess : {"000000", "111111", "222222", "333333"}) {
            if (guess != Code(-1) && guess != Code() && guess != Code(1)) return guess;
        }
        return "444444";
    }
};

void TestALogoutConfirmedByAnAuthenticatorsCode(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a logout confirmed by an authenticator's code, and the main device back with it\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person alice, bob, phone;
    CHECK(JoinWithEmail(alice, "CodeAlice", "code-alice@example.org", relayUrl, base));
    CHECK(bob.Join("CodeBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "CodePhone", base, relayUrl));
    const std::string mainDevice = alice.provider->GetDeviceId(), phoneDevice = phone.provider->GetDeviceId();
    CHECK(DevicesOfOwner(alice).size() == 2 && DevicesOfOwner(phone).size() == 2);
    // As it stands: the link, to her address; and the main device may choose.
    UltraIMDeviceSafety onMain = alice.provider->GetDeviceSafety(), onPhone = phone.provider->GetDeviceSafety();
    CHECK(!onMain.logOutByCode && !onPhone.logOutByCode && onPhone.logOutAddress == "code-alice@example.org");
    CHECK(onMain.canSetLogOutCode && !onPhone.canSetLogOutCode);

    // Choosing is the main device's: the phone sets up nothing, and takes nothing off.
    std::string link;
    UltraIMResult r = phone.provider->StartLogOutCodeSetup(link);
    CHECK(r.code == UltraIMResultCode::PermissionDenied && link.empty());
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->FinishLogOutCodeSetup("123456", cb); }, r) &&
          r.code == UltraIMResultCode::PermissionDenied);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->RemoveLogOutCode(cb); }, r) &&
          r.code == UltraIMResultCode::PermissionDenied);
    // Nothing to finish before it was begun.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup("123456", cb); }, r) &&
          r.code == UltraIMResultCode::InvalidState);
    // A relay that keeps no authenticator (one before 1.14, or without a recovery key): said, and nothing begun.
    alice.provider->SetRelayKeepsLogoutCode(false);
    r = alice.provider->StartLogOutCodeSetup(link);
    CHECK(r.code == UltraIMResultCode::CapabilityMissing && link.empty() && !alice.provider->GetDeviceSafety().canSetLogOutCode);
    alice.provider->SetRelayKeepsLogoutCode(true);

    // The main device sets one up: the link for the authenticator, then its first code.
    Authenticator hers;
    CHECK(alice.provider->StartLogOutCodeSetup(link) && link.rfind("otpauth://totp/", 0) == 0);
    CHECK(link.find("ChatCube%20logout") != std::string::npos && hers.Add(link));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup("", cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup(hers.Wrong(), cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    CHECK(!alice.provider->GetDeviceSafety().logOutByCode);
    phone.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup(hers.Code(), cb); }, r) && r);
    // Every device of hers knows what confirms a logout now, and no address is named.
    CHECK(WaitUntil([&]() { return phone.provider->GetDeviceSafety().logOutByCode; }));
    onMain = alice.provider->GetDeviceSafety();
    onPhone = phone.provider->GetDeviceSafety();
    CHECK(onMain.logOutByCode && onMain.canLogOutDevices && onMain.logOutAddress.empty() && onMain.canSetLogOutCode);
    CHECK(onPhone.canLogOutDevices && onPhone.logOutAddress.empty() && !onPhone.canSetLogOutCode);
    // (She was told by e-mail: whoever has her main device could have done it.)
    CHECK(OutboxLink(outbox, "code-alice@example.org", 2).empty());
    // The set-up is over: its key is kept no longer, and nothing is left to finish.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup(hers.Code(), cb); }, r) &&
          r.code == UltraIMResultCode::InvalidState);
    // A device that has not heard of it yet learns it from the relay's refusal.
    phone.provider->AssumeLogoutByCode(false);
    CHECK(!phone.provider->GetDeviceSafety().logOutByCode);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, "", cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput && phone.provider->GetDeviceSafety().logOutByCode);

    // The phone has the main device logged out. Not without the code, and not with a wrong one -
    // and no link is sent in its place.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, "", cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, hers.Wrong(), cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    Nap(800);
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Connected && !DeviceOf(phone, mainDevice).isLoggedOut);
    CHECK(MailsTo(outbox, "code-alice@example.org") == 2);
    // With the code: at once.
    alice.events.Clear();
    const std::string used = hers.Code();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, " " + used.substr(0, 3) + " " + used.substr(3), cb); }, r) && r);
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange && e.connectionState == UltraIMConnectionState::Error &&
               e.errorText.find("logged out") != std::string::npos;
    }));
    CHECK(WaitUntil([&]() { return DeviceOf(phone, mainDevice).isLoggedOut; }));
    CHECK(WaitUntil([&]() { return alice.provider->GetDeviceSafety().isLoggedOutHere; }));
    // (She gets a notice of it - which carries no link.)
    CHECK(OutboxLink(outbox, "code-alice@example.org", 3).empty() && MailsTo(outbox, "code-alice@example.org") == 3);
    // Nobody seals for it: Bob's next message is the phone's alone.
    CHECK(WaitUntil([&]() { return bob.provider->SkipsDevice(alice.id, mainDevice); }));
    const std::string before = Waiting(base, alice.id, mainDevice);
    CHECK(Say(bob, alice.id, "while the main device is out"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "while the main device is out"); }));
    Nap(800);
    CHECK(Waiting(base, alice.id, mainDevice) == before);

    // The main device knows what to ask its owner for, logged out as it is - and comes back
    // by the code alone: not without one, not with a wrong one, not with the one that was used.
    CHECK(alice.provider->GetDeviceSafety().logOutByCode);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn("", cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput);
    // (Had it not known: the relay's refusal says so.)
    alice.provider->AssumeLogoutByCode(false);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn("  ", cb); }, r) &&
          r.code == UltraIMResultCode::NeedsInput && alice.provider->GetDeviceSafety().logOutByCode);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn(hers.Wrong(), cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn(used, cb); }, r) &&
          r.code == UltraIMResultCode::AuthFailed);
    Nap(1200);
    CHECK(alice.provider->GetDeviceSafety().isLoggedOutHere);
    CHECK(MailsTo(outbox, "code-alice@example.org") == 3);        // (the notice of the logout, and no link)
    alice.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AskBackIn(hers.Code(1), cb); }, r) && r);
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange &&
               e.connectionState == UltraIMConnectionState::Connected;
    }));
    // (Bob's ChatCube hears of it when it hears of it, and seals nothing for
    // that device until then: he asks until one of his messages is there.)
    CHECK(WaitUntil([&]() {
        if (!Say(bob, alice.id, "are you back?")) return false;
        Nap(300);
        return Has(alice, bob.id, "are you back?");
    }));
    CHECK(!alice.provider->GetDeviceSafety().isLoggedOutHere);
    CHECK(WaitUntil([&]() { return !DeviceOf(phone, mainDevice).isLoggedOut; }));
    // (Once Bob's ChatCube has heard of it too: until then it seals nothing for that device.)
    CHECK(WaitUntil([&]() { return !bob.provider->SkipsDevice(alice.id, mainDevice); }));
    CHECK(Say(bob, alice.id, "the main device is back"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "the main device is back"); }));
    CHECK(!Has(alice, bob.id, "while the main device is out"));

    // Whoever has the phone guesses: five tries an hour, the right code among them or not ...
    for (int tries = 0; tries < 3; ++tries) {
        CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, hers.Wrong(), cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed);
    }
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(mainDevice, hers.Wrong(), cb); }, r) &&
          r.code == UltraIMResultCode::RateLimited);
    // ... and her main device's tries are its own.
    CHECK(alice.provider->GetConnectionState() == UltraIMConnectionState::Connected);

    // The main device takes the authenticator off: the link confirms a logout again.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveLogOutCode(cb); }, r) && r);
    CHECK(WaitUntil([&]() { return !phone.provider->GetDeviceSafety().logOutByCode; }));
    CHECK(!alice.provider->GetDeviceSafety().logOutByCode);
    CHECK(WaitUntil([&]() { return phone.provider->GetDeviceSafety().logOutAddress == "code-alice@example.org"; }));
    // (None is there to take off now: that is what was asked for.)
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveLogOutCode(cb); }, r) && r);
    const int mails = MailsTo(outbox, "code-alice@example.org");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LogOutDevice(phoneDevice, "", cb); }, r) && r);
    CHECK(OutboxLink(outbox, "code-alice@example.org", mails + 1).find("/logout-device?token=") != std::string::npos);
    Nap(500);
    CHECK(phone.provider->GetConnectionState() == UltraIMConnectionState::Connected);     // asked, not done

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
}

// ============================================================================
// TWO DEVICES OF ONE OWNER, LINKED THROUGH THE RELAY
// On a local network they found each other (part "home"). Apart - a phone
// out of the house - the relay passes their signalling (1.15), and the link
// is a direct one all the same: what goes over it does not pass the relay.
// ============================================================================

void TestOwnDevicesLinkThroughTheRelay(const std::string& relayUrl, const fs::path& base) {
    std::printf("  two devices of one owner link directly through the relay, with no local network between them\n");
    Person alice, bob, phone;
    CHECK(alice.Join("OwnLinkAlice", relayUrl, base, LinkTimings()) && bob.Join("OwnLinkBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    CHECK(LinkByCode(alice, phone, "OwnLinkPhone", base, relayUrl));
    ProviderTimings soon = LinkTimings();
    soon.linkRetryMs = 2500;        // (a link that did not open is tried again soon)
    phone.provider->SetTimings(soon);
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id); }));
    const std::string desk = alice.provider->GetDeviceId(), hers = phone.provider->GetDeviceId();
    const std::string toDesk = DeviceAddress(alice.id, desk), toPhone = DeviceAddress(alice.id, hers);
    CHECK(DevicesOfOwner(alice).size() == 2 && DevicesOfOwner(phone).size() == 2);
    // (Each has the list with the other on it: a device signs for itself, and is heard by what the list says.)
    CHECK(WaitUntil([&]() { return alice.provider->GetOwnDevices().Has(hers) && phone.provider->GetOwnDevices().Has(desk); }));
    // Neither is on a local network, and nothing links them yet.
    CHECK(!phone.provider->IsOnLanWith(toDesk) && !phone.provider->IsLinkOpenTo(toDesk));

    // Not with itself, and not with a device that is none of hers.
    CHECK(!phone.provider->AskLinkWithOwnDevice(hers) && !phone.provider->AskLinkWithOwnDevice("0123456789abcdef"));
    CHECK(phone.provider->CountLinkAttemptsTo(toPhone) == 0);

    // Through the relay, which said at the sign-in that it passes their signalling: the link opens, on both.
    CHECK(phone.provider->AskLinkWithOwnDevice(desk) && phone.provider->CountLinkAttemptsTo(toDesk) == 1);
    // (Asked for again when a first try did not get through, as whatever wants the link does.)
    CHECK(WaitUntil([&]() {
        if (phone.provider->IsLinkOpenTo(toDesk) && alice.provider->IsLinkOpenTo(toPhone)) return true;
        phone.provider->AskLinkWithOwnDevice(desk);
        return false;
    }, 60));
    // Asked again while it is there: it is there, and no second one is begun.
    const int tries = phone.provider->CountLinkAttemptsTo(toDesk);
    CHECK(phone.provider->AskLinkWithOwnDevice(desk) && phone.provider->CountLinkAttemptsTo(toDesk) == tries);
    // What she writes on the phone is at her desk over that link: nothing of it waits at the relay for the desk.
    const std::string before = Waiting(base, alice.id, desk);
    CHECK(Say(phone, bob.id, "from the phone, out of the house"));
    CHECK(WaitUntil([&]() {
        return Has(alice, bob.id, "from the phone, out of the house") && Has(bob, alice.id, "from the phone, out of the house");
    }));
    CHECK(Waiting(base, alice.id, desk) == before);

    // A link that was given up is not tried again at once (as with anybody's device).
    Person tablet;
    CHECK(LinkByCode(alice, tablet, "OwnLinkTablet", base, relayUrl));
    const std::string third = tablet.provider->GetDeviceId(), toTablet = DeviceAddress(alice.id, third);
    CHECK(WaitUntil([&]() { return DevicesOfOwner(phone).size() == 3; }));
    tablet.provider->SignOut();                     // it is off
    Nap(300);
    // A relay from before 1.15 passes no signalling between them: no way, and nothing is begun.
    phone.provider->SetRelayPassesOwnSignals(false);
    CHECK(!phone.provider->AskLinkWithOwnDevice(third) && phone.provider->CountLinkAttemptsTo(toTablet) == 0);
    phone.provider->SetRelayPassesOwnSignals(true);
    CHECK(phone.provider->AskLinkWithOwnDevice(third));
    CHECK(WaitUntil([&]() { return !phone.provider->AskLinkWithOwnDevice(third); }, 30));
    CHECK(phone.provider->CountLinkAttemptsTo(toTablet) == 1 && !phone.provider->IsLinkOpenTo(toTablet));

    // A device that is new here speaks already: her desk has not heard of the watch yet - as when it was
    // linked a moment ago and the news is still on its way. The desk reads her list first, and answers;
    // what the watch says is not dropped unheard.
    Person watch;
    CHECK(LinkByCode(alice, watch, "OwnLinkWatch", base, relayUrl));
    watch.provider->SetTimings(soon);
    const std::string fourth = watch.provider->GetDeviceId(), toWatch = DeviceAddress(alice.id, fourth);
    CHECK(WaitUntil([&]() { return alice.provider->GetOwnDevices().Has(fourth) && watch.provider->GetOwnDevices().Has(desk); }));
    CHECK(alice.provider->ForgetNewestOwnDevice() && !alice.provider->GetOwnDevices().Has(fourth));
    CHECK(watch.provider->AskLinkWithOwnDevice(desk));
    CHECK(WaitUntil([&]() {
        if (watch.provider->IsLinkOpenTo(toDesk) && alice.provider->IsLinkOpenTo(toWatch)) return true;
        watch.provider->AskLinkWithOwnDevice(desk);
        return false;
    }, 60));
    CHECK(alice.provider->GetOwnDevices().Has(fourth));

    // A device taken out of the ID is offered no link.
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveDevice(hers, false, cb); }, r) && r);
    CHECK(WaitUntil([&]() { return !alice.provider->IsLinkOpenTo(toPhone); }));
    CHECK(!alice.provider->AskLinkWithOwnDevice(hers));

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    phone.provider->Shutdown();
    tablet.provider->Shutdown();
    watch.provider->Shutdown();
}

// ============================================================================
// THE HISTORY COMES ALONG
// A device that was linked has what was written since. What was written
// before, one of the owner's other devices gives it - over a direct link
// between the two, a page at a time as it asks.
// ============================================================================

// The whole of a chat, oldest first: page after page.
std::vector<UltraIMMessage> Whole(Person& p, const std::string& chat) {
    std::vector<UltraIMMessage> all;
    std::string before;
    for (int pages = 0; pages < 100; ++pages) {
        std::vector<UltraIMMessage> page;
        p.provider->FetchMessages(chat, before, 100,
                                  [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) { page = m; });
        if (page.empty()) break;
        all.insert(all.begin(), page.begin(), page.end());
        before = page.front().clientMessageId;
    }
    return all;
}

// What a chat says, in its order - and who said it.
std::string Said(Person& p, const std::string& chat) {
    std::string out;
    for (const UltraIMMessage& m : Whole(p, chat)) {
        if (m.type == UltraIMMessageType::SystemEvent) continue;
        out += (m.isOwn ? ">" : "<") + (m.text.empty() ? "[" + m.attachment.fileName + "]" : m.text) + " ";
    }
    return out;
}

int HowMany(Person& p, const std::string& chat) { return static_cast<int>(Whole(p, chat).size()); }

bool ById(Person& p, const std::string& chat, const std::string& id, UltraIMMessage& out) {
    for (const UltraIMMessage& m : Whole(p, chat)) {
        if (m.clientMessageId == id) {
            out = m;
            return true;
        }
    }
    return false;
}

UltraIMResult AskHistory(Person& p, UltraIMHistoryScope scope) {
    UltraIMResult r;
    WaitResult([&](UltraIMResultCallback cb) { p.provider->RequestHistory(scope, cb); }, r);
    return r;
}

bool HistoryIsHere(Person& p, int seconds = 90) {
    return WaitUntil([&]() { return p.provider->GetHistoryState().finished; }, seconds);
}

// Whether that device asks `giver` for the history and waits for the owner's word there.
bool Asks(Person& giver, const std::string& device) {
    for (const UltraIMHistoryAsk& ask : giver.provider->GetHistoryState().asks) {
        if (ask.deviceId == device) return true;
    }
    return false;
}

// The owner's word on `giver`, as soon as that device asks there.
bool AnswerHistory(Person& giver, const std::string& device, bool allow, int seconds = 60) {
    if (!WaitUntil([&]() { return Asks(giver, device); }, seconds)) return false;
    UltraIMResult r;
    return WaitResult([&](UltraIMResultCallback cb) { giver.provider->AnswerHistoryAsk(device, allow, cb); }, r) && r;
}

// All that `asker` asked for is there - allowed by the owner on whichever of `givers` asks first.
bool HistoryIsHereAllowedOn(Person& asker, const std::vector<Person*>& givers, int seconds = 120) {
    const std::string device = asker.provider->GetDeviceId();
    return WaitUntil([&]() {
        if (asker.provider->GetHistoryState().finished) return true;
        for (Person* giver : givers) {
            if (Asks(*giver, device)) giver->provider->AnswerHistoryAsk(device, true, [](const UltraIMResult&) {});
        }
        return false;
    }, seconds);
}

// A device that asks for the history in small pages, and gives a link up, and
// tries it again, soon. `recentFrom`: when its "last days" begin.
ProviderTimings SmallPages(int page, int64_t pauseMs = 0, int64_t recentFrom = 0) {
    ProviderTimings t = LinkTimings();
    t.historyPage = page;
    t.historyAskMs = 3000;
    t.linkRetryMs = 2500;
    t.historyPauseMs = pauseMs;     // slow enough to be stopped in between
    // As on a slow disk: the next page is not asked for before this one is written down. (Asked for then, the same
    // page came twice, and the chat ended there: the device had its last messages, and said that was all.)
    t.historyTakeMs = 40;
    if (recentFrom > 0) t.historyRecentMs = NowMs() - recentFrom;
    return t;
}

// One more device of the owner's, which does.
bool LinkedInSmallPages(Person& main, Person& fresh, const std::string& name, const fs::path& base,
                        const std::string& relayUrl, int page, int64_t pauseMs = 0) {
    if (!LinkByCode(main, fresh, name, base, relayUrl)) return false;
    fresh.provider->SetTimings(SmallPages(page, pauseMs));
    return true;
}

void TestTheHistoryComesAlong(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the history comes along: from another of the owner's devices, over a direct link, in pages\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person alice, bob, carol, phone;
    CHECK(JoinWithEmail(alice, "HistAlice", "hist-alice@example.org", relayUrl, base));
    CHECK(bob.Join("HistBob", relayUrl, base, Quick()) && carol.Join("HistCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    const std::string desk = alice.provider->GetDeviceId();

    // What she has before there is a second device: a chat with Bob, one with Carol, a group, a picture.
    for (int i = 1; i <= 12; ++i) {
        if (i % 3 == 0) CHECK(Say(bob, alice.id, "b" + std::to_string(i)));
        else CHECK(Say(alice, bob.id, "a" + std::to_string(i)));
        // (One after the other: the order they are written in is the order both have.)
        CHECK(WaitUntil([&]() { return HowMany(alice, bob.id) == i && HowMany(bob, alice.id) == i; }));
    }
    CHECK(Say(carol, alice.id, "from Carol") && WaitUntil([&]() { return Has(alice, carol.id, "from Carol"); }));
    CHECK(Say(alice, carol.id, "to Carol") && WaitUntil([&]() { return Has(carol, alice.id, "to Carol"); }));
    UltraIMConversation team;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.provider->CreateGroup("Team", {bob.id}, cb); }, team));
    const std::string group = team.conversationId;
    CHECK(WaitUntil([&]() { return !ChatOf(bob, group).conversationId.empty(); }));
    CHECK(Say(alice, group, "hello team") && WaitUntil([&]() { return Has(bob, group, "hello team"); }));
    CHECK(Say(bob, group, "hello Alice") && WaitUntil([&]() { return Has(alice, group, "hello Alice"); }));
    // A picture from Bob, with the small preview a ChatCube makes of one.
    UltraIM_SetPreviewMaker([](const std::string&, const std::string&, int, const std::string& out, int& w, int& h) {
        WritePattern(UltraCanvas::PathFromUtf8(out), 700, 9);
        w = 32;
        h = 24;
        return true;
    });
    const std::string picture =
        UltraCanvas::PathToUtf8(fs::path(ULTRAIM_RELAY_DIR) / ".." / ".." / "media" / "icons" / "audio.png");
    UltraIMSendOptions pictureOptions;
    pictureOptions.clientMessageId = "hist-picture-1";
    CHECK(bob.provider->SendFile(alice.id, picture, pictureOptions));
    UltraIMMessage atDesk;
    CHECK(WaitUntil([&]() {
        return ById(alice, bob.id, "hist-picture-1", atDesk) && atDesk.attachment.isDownloaded;
    }, 30));
    UltraIM_SetPreviewMaker(nullptr);
    CHECK(!atDesk.attachment.thumbnailPath.empty());
    // Somebody she has not let in wrote, too: a request, which is no chat of hers yet.
    Person eve;
    CHECK(eve.Join("HistEve", relayUrl, base, Quick()));
    UltraIMConversation asking;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { eve.provider->AddContact(alice.id, cb); }, asking));
    CHECK(Say(eve, alice.id, "may I write to you?"));
    CHECK(WaitUntil([&]() { return Has(alice, eve.id, "may I write to you?") && ChatOf(alice, eve.id).isRequest; }));
    const int inBobs = HowMany(alice, bob.id);
    CHECK(inBobs == 13);

    // A device with nobody to ask: said so.
    CHECK(AskHistory(bob, UltraIMHistoryScope::Everything).code == UltraIMResultCode::InvalidState);
    CHECK(!bob.provider->GetHistoryState().supported);

    // ---- everything ---------------------------------------------------------------
    CHECK(LinkedInSmallPages(alice, phone, "HistPhone", base, relayUrl, 5));
    const std::string hers = phone.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && IsContactAt(phone, carol.id); }));
    CHECK(WaitUntil([&]() { return !ChatOf(phone, group).conversationId.empty(); }));
    // Nothing from before is on it, and nothing is asked for.
    CHECK(Said(phone, bob.id).empty() && Said(phone, group).empty());
    UltraIMHistoryState state = phone.provider->GetHistoryState();
    CHECK(state.supported && state.scope == UltraIMHistoryScope::Nothing && !state.finished && !state.waiting);
    const std::string waitingBefore = Waiting(base, alice.id, hers), queuedBefore = RelayText(base, "SELECT COUNT(*) AS x FROM messages");
    phone.events.Clear();
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(phone));
    // All of it, in the order her desk has it, hers and theirs told apart.
    CHECK(Said(phone, bob.id) == Said(alice, bob.id) && HowMany(phone, bob.id) == inBobs);
    CHECK(Said(phone, carol.id) == Said(alice, carol.id) && Said(phone, carol.id) == "<from Carol >to Carol ");
    CHECK(Said(phone, group) == Said(alice, group) && Said(phone, group) == ">hello team <hello Alice ");
    state = phone.provider->GetHistoryState();
    CHECK(state.scope == UltraIMHistoryScope::Everything && state.finished && !state.waiting && state.deviceId == desk);
    CHECK(state.chatsTotal == 3 && state.chatsDone == 3 && state.messages == inBobs + 2 + HowMany(alice, group));
    // The application was told: of each chat that got messages, and of where it stands.
    for (const std::string& chat : {bob.id, carol.id, group}) {
        CHECK(phone.events.Any([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::HistoryChange && e.conversationId == chat;
        }));
    }
    CHECK(phone.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::HistoryChange && e.conversationId.empty();
    }));
    // What was not read at her desk is not read here: Bob's messages wait to be read on either.
    CHECK(ChatOf(phone, bob.id).unreadCount == ChatOf(alice, bob.id).unreadCount && ChatOf(phone, bob.id).unreadCount > 0);
    CHECK(ChatOf(phone, bob.id).lastMessageSnippet == ChatOf(alice, bob.id).lastMessageSnippet);
    // The picture: its message, and its preview where the desk has one - not the file, and no path of the desk's.
    UltraIMMessage onPhone;
    CHECK(ById(phone, bob.id, "hist-picture-1", onPhone));
    CHECK(onPhone.type == atDesk.type && onPhone.attachment.fileName == "audio.png" && !onPhone.attachment.isDownloaded &&
          onPhone.attachment.localPath.empty() && onPhone.attachment.fileSizeBytes == atDesk.attachment.fileSizeBytes);
    CHECK(!onPhone.attachment.thumbnailPath.empty() && onPhone.attachment.thumbnailPath != atDesk.attachment.thumbnailPath);
    CHECK(fs::exists(UltraCanvas::PathFromUtf8(onPhone.attachment.thumbnailPath)) &&
          fs::file_size(UltraCanvas::PathFromUtf8(onPhone.attachment.thumbnailPath)) == 700);
    CHECK(onPhone.attachment.width == atDesk.attachment.width && onPhone.attachment.height == atDesk.attachment.height);
    // None of it went through the relay: nothing was queued there meanwhile, for anybody.
    CHECK(Waiting(base, alice.id, hers) == waitingBefore && RelayText(base, "SELECT COUNT(*) AS x FROM messages") == queuedBefore);
    // Asked for again: it is all here, and nothing more comes.
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything) && phone.provider->GetHistoryState().finished);
    CHECK(AskHistory(phone, UltraIMHistoryScope::Recent) && phone.provider->GetHistoryState().finished &&
          phone.provider->GetHistoryState().scope == UltraIMHistoryScope::Everything);
    Nap(600);
    CHECK(HowMany(phone, bob.id) == inBobs && phone.provider->GetHistoryState().messages == state.messages);
    // What is written now comes after all of it, on every device.
    CHECK(Say(bob, alice.id, "after the history"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "after the history") && Has(alice, bob.id, "after the history"); }));
    CHECK(Whole(phone, bob.id).back().text == "after the history" && Said(phone, bob.id) == Said(alice, bob.id));

    // ---- the last days, and then the rest -------------------------------------------
    // (Here "the last days" begin now, however long the linking takes: what was written above is older.)
    Nap(50);
    const int64_t recentFrom = NowMs();
    CHECK(Say(alice, bob.id, "recent 1") && Say(alice, carol.id, "recent 2"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "recent 1") && Has(phone, carol.id, "recent 2"); }));
    Person tablet;
    CHECK(LinkedInSmallPages(alice, tablet, "HistTablet", base, relayUrl, 4));
    CHECK(WaitUntil([&]() { return IsContactAt(tablet, bob.id) && IsContactAt(tablet, carol.id); }));
    tablet.provider->SetTimings(SmallPages(4, 0, recentFrom));
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Recent));
    CHECK(HistoryIsHere(tablet));
    CHECK(tablet.provider->GetHistoryState().scope == UltraIMHistoryScope::Recent);
    CHECK(Has(tablet, bob.id, "recent 1") && Has(tablet, carol.id, "recent 2"));
    CHECK(!Has(tablet, bob.id, "a1") && !Has(tablet, bob.id, "b12") && !Has(tablet, carol.id, "from Carol") &&
          Said(tablet, group).empty());
    const int recentOnly = tablet.provider->GetHistoryState().messages;
    CHECK(recentOnly >= 2 && recentOnly < inBobs);
    // The rest: each chat goes on before where it stopped.
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything));
    CHECK(!tablet.provider->GetHistoryState().finished || tablet.provider->GetHistoryState().messages > recentOnly);
    CHECK(HistoryIsHere(tablet));
    CHECK(Said(tablet, bob.id) == Said(alice, bob.id) && Said(tablet, carol.id) == Said(alice, carol.id) &&
          Said(tablet, group) == Said(alice, group));
    CHECK(tablet.provider->GetHistoryState().scope == UltraIMHistoryScope::Everything);

    // ---- it stops, and goes on - from another device when the first is gone -----------
    Person laptop;
    CHECK(LinkedInSmallPages(alice, laptop, "HistLaptop", base, relayUrl, 2, 600));
    CHECK(WaitUntil([&]() { return IsContactAt(laptop, bob.id) && DevicesOfOwner(laptop).size() == 4; }));
    laptop.events.Clear();
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Everything));
    // (Asked for the last days while everything is coming: everything goes on coming.)
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Recent));
    CHECK(laptop.provider->GetHistoryState().scope == UltraIMHistoryScope::Everything);
    CHECK(WaitUntil([&]() { return laptop.provider->GetHistoryState().messages >= 2; }, 60));
    CHECK(!laptop.provider->GetHistoryState().finished && laptop.provider->GetHistoryState().deviceId == desk);
    // Called off: nothing more comes, and what is here stays.
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Nothing));
    CHECK(laptop.provider->GetHistoryState().scope == UltraIMHistoryScope::Nothing);
    Nap(1500);              // (an answer on its way is not taken any more)
    const int kept = HowMany(laptop, bob.id) + HowMany(laptop, carol.id) + HowMany(laptop, group);
    Nap(1500);
    CHECK(HowMany(laptop, bob.id) + HowMany(laptop, carol.id) + HowMany(laptop, group) == kept && kept >= 2);
    // Asked for again, it starts over (what is here already is one message, not two) - and her desk is turned off
    // in the middle of a chat.
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() { return laptop.provider->GetHistoryState().messages >= 6; }, 60));
    // What the device it turns to is asked first, and answers.
    std::mutex firstMutex;
    std::string firstChat;
    std::vector<std::string> firstIds;
    const auto noteFirst = [&](UltraCanvas::JSONValue& answer) {
        std::lock_guard<std::mutex> lock(firstMutex);
        if (answer["what"].GetString() != "messages" || !firstChat.empty()) return;
        firstChat = answer["chat"].GetString();
        for (const auto& item : answer["messages"].GetElements()) firstIds.push_back(item["id"].GetString());
    };
    phone.provider->SetHistoryAnswerFilter(noteFirst);
    tablet.provider->SetHistoryAnswerFilter(noteFirst);
    alice.provider->SignOut();
    // The others have it too: it goes on from one of them - which did not link the laptop, and asks her first.
    CHECK(HistoryIsHereAllowedOn(laptop, {&phone, &tablet}, 120));
    CHECK(laptop.provider->GetHistoryState().deviceId != desk && !laptop.provider->GetHistoryState().deviceId.empty());
    phone.provider->SetHistoryAnswerFilter(nullptr);
    tablet.provider->SetHistoryAnswerFilter(nullptr);
    // The chat that was on its way is asked for from its newest message again: two devices need not have
    // given a message the same place, and nothing is to fall between them.
    {
        std::lock_guard<std::mutex> lock(firstMutex);
        CHECK(!firstChat.empty() && !Whole(phone, firstChat).empty());
        const std::string newest = firstChat.empty() ? std::string() : Whole(phone, firstChat).back().clientMessageId;
        CHECK(std::find(firstIds.begin(), firstIds.end(), newest) != firstIds.end());
    }
    CHECK(Said(laptop, bob.id) == Said(phone, bob.id) && Said(laptop, carol.id) == Said(phone, carol.id) &&
          Said(laptop, group) == Said(phone, group));
    CHECK(HowMany(laptop, bob.id) == HowMany(phone, bob.id));
    CHECK(alice.Back());

    // ---- nobody there to give it: it waits, and goes on when one is ------------------------
    Person watch;
    CHECK(LinkedInSmallPages(alice, watch, "HistWatch", base, relayUrl, 3));
    CHECK(WaitUntil([&]() { return IsContactAt(watch, bob.id) && DevicesOfOwner(watch).size() == 5; }));
    alice.provider->SignOut();
    phone.provider->SignOut();
    tablet.provider->SignOut();
    laptop.provider->SignOut();
    watch.events.Clear();
    CHECK(AskHistory(watch, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() { return watch.provider->GetHistoryState().waiting; }, 60));
    CHECK(!watch.provider->GetHistoryState().finished && watch.provider->GetHistoryState().messages == 0);
    // The application is told so: once that it was asked for, and again that it waits.
    int told = 0;
    watch.events.Any([&](const UltraIMEvent& e) {
        if (e.type == UltraIMEventType::HistoryChange && e.conversationId.empty()) ++told;
        return false;
    });
    CHECK(told >= 2);
    // One of them is turned on, and the owner asks again: the link is tried at once - not when the last try,
    // which reached nobody, is forgotten (a minute, on this device).
    ProviderTimings patient = LinkTimings();
    patient.historyPage = 3;
    patient.historyAskMs = 3000;
    patient.linkRetryMs = 60000;
    watch.provider->SetTimings(patient);
    CHECK(phone.Back());
    CHECK(AskHistory(watch, UltraIMHistoryScope::Everything));
    // (Her desk, first on the list, is still off: that is found out, and the phone is next. Asked once more
    // should a try not get through on a slow machine - as the owner would.)
    int asked = 1;
    const auto since = std::chrono::steady_clock::now();
    const std::string onWrist = watch.provider->GetDeviceId();
    CHECK(WaitUntil([&]() {
        if (watch.provider->GetHistoryState().finished) return true;
        // (The phone did not link the watch: it asks her first, and she allows it.)
        if (Asks(phone, onWrist)) phone.provider->AnswerHistoryAsk(onWrist, true, [](const UltraIMResult&) {});
        if (std::chrono::steady_clock::now() - since > std::chrono::seconds(15 * asked)) {
            ++asked;
            AskHistory(watch, UltraIMHistoryScope::Everything);
        }
        return false;
    }, 50));
    CHECK(!watch.provider->GetHistoryState().waiting && Said(watch, bob.id) == Said(phone, bob.id));
    CHECK(alice.Back() && tablet.Back() && laptop.Back());

    // ---- a device the owner had logged out is given nothing -------------------------------
    Person stolen;
    CHECK(LinkedInSmallPages(alice, stolen, "HistStolen", base, relayUrl, 1, 1000));
    const std::string taken = stolen.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(stolen, bob.id) && DevicesOfOwner(stolen).size() == 6; }));
    UltraIMResult r;
    const int mails = MailsTo(outbox, "hist-alice@example.org");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LogOutDevice(taken, "", cb); }, r) && r);
    const std::string link = OutboxLinkTo(outbox, "hist-alice@example.org", "/logout-device", mails);
    CHECK(link.find("/logout-device?token=") != std::string::npos);
    // Until she confirms, it is a device of hers like the others, and gets what it asks for.
    CHECK(AskHistory(stolen, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() { return stolen.provider->GetHistoryState().messages >= 1; }, 60));
    CHECK(SendLinkForm(relayUrl + "/logout-device", link) == 200);
    CHECK(WaitUntil([&]() {
        return alice.provider->SkipsDevice(alice.id, taken) && phone.provider->SkipsDevice(alice.id, taken) &&
               tablet.provider->SkipsDevice(alice.id, taken) && laptop.provider->SkipsDevice(alice.id, taken) &&
               watch.provider->SkipsDevice(alice.id, taken);
    }));
    Nap(1200);              // (an answer on its way still arrives)
    const int had = stolen.provider->GetHistoryState().messages;
    Nap(5000);
    // It goes on asking, whichever of them it has a link with - and is given nothing by any.
    CHECK(stolen.provider->GetHistoryState().messages == had && !stolen.provider->GetHistoryState().finished);
    CHECK(had < HowMany(alice, bob.id) + HowMany(alice, carol.id) + HowMany(alice, group));
    // It was a mistake: let back in, it is asked again what was not answered, and gets the rest - by her word,
    // given anew: what it was allowed went with the logout (and "just linked" is over, here: at once).
    ProviderTimings later = LinkTimings();
    later.historyAllowMs = -1;
    alice.provider->SetTimings(later);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LetDeviceBackIn(taken, cb); }, r) && r);
    CHECK(AnswerHistory(alice, taken, true, 90));
    CHECK(HistoryIsHereAllowedOn(stolen, {&alice, &phone, &tablet, &laptop, &watch}, 120));
    CHECK(Said(stolen, bob.id) == Said(alice, bob.id) && Said(stolen, group) == Said(alice, group));

    for (Person* p : {&alice, &bob, &carol, &eve, &phone, &tablet, &laptop, &watch, &stolen}) p->provider->Shutdown();
}

// The last days asked for, and everything right after, while the answer to the first is on its way: that there is no
// more of the last days in a chat does not say that there is no more of it. (Taken for that, the device said that
// all was there, and a chat stood empty.)
void TestEverythingAskedForRightAfterTheLastDays(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the history: everything, asked for while the last days are on their way\n");
    Person alice, bob, tablet;
    CHECK(JoinWithEmail(alice, "WiderAlice", "wider-alice@example.org", relayUrl, base));
    CHECK(bob.Join("WiderBob", relayUrl, base, Quick()) && Befriend(alice, bob) && ListSettled(alice, 1));
    for (const char* text : {"one", "two", "three"}) {
        CHECK(Say(alice, bob.id, text) && WaitUntil([&]() { return Has(bob, alice.id, text); }));
    }
    Nap(50);
    const int64_t written = NowMs();
    CHECK(LinkedInSmallPages(alice, tablet, "WiderTablet", base, relayUrl, 2));
    CHECK(WaitUntil([&]() { return IsContactAt(tablet, bob.id); }));
    // ("The last days" begin after all that was written, and before the tablet was linked.)
    tablet.provider->SetTimings(SmallPages(2, 0, written));
    std::atomic<bool> answering{false};
    alice.provider->SetHistoryAnswerFilter([&](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() != "messages" || answering.exchange(true)) return;
        CHECK(answer["messages"].GetElements().empty());        // (nothing in the last days)
        Nap(700);
    });
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Recent));
    CHECK(WaitUntil([&]() { return answering.load(); }));
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(tablet));
    CHECK(Said(tablet, bob.id) == ">one >two >three " && Said(tablet, bob.id) == Said(alice, bob.id));
    CHECK(tablet.provider->GetHistoryState().scope == UltraIMHistoryScope::Everything &&
          tablet.provider->GetHistoryState().messages == 3);
    alice.provider->SetHistoryAnswerFilter(nullptr);
    for (Person* p : {&alice, &bob, &tablet}) p->provider->Shutdown();
}

// ============================================================================
// THE HISTORY IS THE OWNER'S TO GIVE
// What was written since a device was linked was sent to it, too, and it is
// given it again whenever it asks. What was written before is given unasked
// by the main device alone, to a device it linked a moment ago; later, and
// on every other device, the owner is asked first - so that a linked device
// in the wrong hands cannot fetch the chats from before it had a part.
// ============================================================================

bool RelayForgets(const fs::path& base, const std::string& user, const std::string& device);

void TestTheHistoryIsTheOwnersToGive(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the history is the owner's to give: from before a device was linked, by their word alone\n");
    Person alice, bob, carol, phone, tablet, laptop, watch;
    CHECK(alice.Join("AskAlice", relayUrl, base, LinkTimings()) && bob.Join("AskBob", relayUrl, base, Quick()) &&
          carol.Join("AskCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    for (int i = 1; i <= 6; ++i) {
        const std::string text = "early " + std::to_string(i);
        CHECK(i % 2 == 0 ? Say(alice, bob.id, text) : Say(bob, alice.id, text));
        CHECK(WaitUntil([&]() { return Has(alice, bob.id, text) && Has(bob, alice.id, text); }));
    }
    CHECK(Say(carol, alice.id, "from Carol, early") && WaitUntil([&]() { return Has(alice, carol.id, "from Carol, early"); }));
    const std::string desk = alice.provider->GetDeviceId();
    const int early = HowMany(alice, bob.id);
    CHECK(early == 6);
    // A device that asks soon, and soon again while it waits.
    const auto asking = []() {
        ProviderTimings t = LinkTimings();
        t.historyAskMs = 2000;
        t.linkRetryMs = 2500;
        t.historyApprovalAskMs = 700;
        return t;
    };
    const auto told = [](const UltraIMEvent& e) { return e.type == UltraIMEventType::HistoryChange && e.conversationId.empty(); };
    // "Just linked" is over at once, on her desk: whoever asks, asks later.
    ProviderTimings later = LinkTimings();
    later.historyAllowMs = -1;
    alice.provider->SetTimings(later);

    // ---- later than at linking: she is asked, and allows it ----------------------------------------
    CHECK(LinkByCode(alice, phone, "AskPhone", base, relayUrl));
    phone.provider->SetTimings(asking());
    const std::string hers = phone.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && DevicesOfOwner(phone).size() == 2; }));
    alice.events.Clear();
    phone.events.Clear();
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() { return Asks(alice, hers); }, 60));
    {
        const UltraIMHistoryState at = alice.provider->GetHistoryState();
        CHECK(at.asks.size() == 1 && at.asks[0].deviceId == hers && at.asks[0].sinceMs == 0 && at.asks[0].askedMs > 0);
    }
    // The phone knows whom it waits for; both applications were told.
    CHECK(WaitUntil([&]() {
        const UltraIMHistoryState at = phone.provider->GetHistoryState();
        return at.awaitsApproval && at.approvalDeviceId == desk;
    }, 30));
    CHECK(!phone.provider->GetHistoryState().waiting && !phone.provider->GetHistoryState().refused &&
          !phone.provider->GetHistoryState().finished);
    CHECK(alice.events.WaitFor(told) && phone.events.WaitFor(told));
    // It asks again and again meanwhile: it is given nothing, and she is asked once.
    Nap(2500);
    CHECK(alice.provider->GetHistoryState().asks.size() == 1 && phone.provider->GetHistoryState().messages == 0);
    CHECK(HowMany(phone, bob.id) == 0 && !Has(phone, carol.id, "from Carol, early"));
    // She allows it: it comes.
    CHECK(AnswerHistory(alice, hers, true));
    CHECK(HistoryIsHere(phone, 60));
    CHECK(HowMany(phone, bob.id) == early && Has(phone, carol.id, "from Carol, early"));
    CHECK(alice.provider->GetHistoryState().asks.empty() && !phone.provider->GetHistoryState().awaitsApproval);
    // Her word is kept: asked for from the start once more, the phone is given it without a question.
    CHECK(AskHistory(phone, UltraIMHistoryScope::Nothing) && AskHistory(phone, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(phone, 60) && alice.provider->GetHistoryState().asks.empty());
    // Nobody asks: nothing to answer.
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->AnswerHistoryAsk(hers, true, cb); }, r) &&
          r.code == UltraIMResultCode::NotFound);

    // ---- she says no: it is told, and asks no more - until she asks for it again there ---------------
    CHECK(LinkByCode(alice, tablet, "AskTablet", base, relayUrl));
    tablet.provider->SetTimings(asking());
    const std::string second = tablet.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(tablet, bob.id) && DevicesOfOwner(tablet).size() == 3; }));
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything));
    // Every device that has the chats asks her: the tablet does not wait on one while another might give.
    CHECK(WaitUntil([&]() { return Asks(alice, second) && Asks(phone, second); }, 60));
    // She says no while the tablet is off: it is told when it is back and asks again.
    const std::string toTablet = DeviceAddress(alice.id, second);
    tablet.provider->SignOut();
    CHECK(WaitUntil([&]() { return !alice.provider->IsLinkOpenTo(toTablet); }, 30));
    CHECK(AnswerHistory(alice, second, false));
    CHECK(!Asks(alice, second));
    CHECK(tablet.Back());
    CHECK(WaitUntil([&]() {
        const UltraIMHistoryState at = tablet.provider->GetHistoryState();
        return at.refused && at.approvalDeviceId == desk;
    }, 60));
    CHECK(!Asks(alice, second));
    CHECK(tablet.provider->GetHistoryState().scope == UltraIMHistoryScope::Nothing &&
          !tablet.provider->GetHistoryState().awaitsApproval && HowMany(tablet, bob.id) == 0);
    Nap(2500);
    CHECK(!Asks(alice, second) && HowMany(tablet, bob.id) == 0);
    // The question on the phone, which nobody asks any more, goes by itself.
    CHECK(WaitUntil([&]() { return !Asks(phone, second); }, 40));
    // Asked for again by her, on the tablet: her desk asks her again - and now she allows it.
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything) && !tablet.provider->GetHistoryState().refused);
    CHECK(AnswerHistory(alice, second, true));
    CHECK(HistoryIsHere(tablet, 60) && HowMany(tablet, bob.id) == early);

    // ---- what was written since a device was linked is its own: no question - and no more than that ---
    CHECK(LinkByCode(alice, laptop, "AskLaptop", base, relayUrl));
    const std::string third = laptop.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(laptop, bob.id) && DevicesOfOwner(laptop).size() == 4; }));
    Nap(20);
    const int64_t linkedBy = NowMs();           // (it is on her list by now - and nothing was written since)
    Nap(20);
    CHECK(Say(bob, alice.id, "since the laptop"));
    CHECK(WaitUntil([&]() { return Has(laptop, bob.id, "since the laptop") && Has(alice, bob.id, "since the laptop"); }));
    // "The last days" are, here, the time since the laptop was linked.
    ProviderTimings sinceLinked = asking();
    sinceLinked.historyRecentMs = NowMs() - linkedBy;
    laptop.provider->SetTimings(sinceLinked);
    // (Which chats her desk tells of.)
    std::mutex listMutex;
    std::vector<std::string> listed;
    alice.provider->SetHistoryAnswerFilter([&](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() != "chats") return;
        std::lock_guard<std::mutex> lock(listMutex);
        for (const auto& chat : answer["chats"].GetElements()) listed.push_back(chat["id"].GetString());
    });
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Recent));
    CHECK(HistoryIsHere(laptop, 60));
    CHECK(!Asks(alice, third) && !Asks(phone, third) && !Asks(tablet, third));
    {
        // The chat with Bob, in which something was written since - not the one with Carol, of before.
        std::lock_guard<std::mutex> lock(listMutex);
        CHECK(listed == std::vector<std::string>{bob.id});
        listed.clear();
    }
    CHECK(HowMany(laptop, bob.id) == 1 && !Has(laptop, carol.id, "from Carol, early"));
    // Everything is more than that: she is asked - and then it is shown every chat, Carol's too.
    CHECK(AskHistory(laptop, UltraIMHistoryScope::Everything));
    CHECK(AnswerHistory(alice, third, true));
    CHECK(HistoryIsHereAllowedOn(laptop, {&alice}, 60));
    CHECK(HowMany(laptop, bob.id) == early + 1 && Has(laptop, carol.id, "from Carol, early"));
    {
        std::lock_guard<std::mutex> lock(listMutex);
        CHECK(std::find(listed.begin(), listed.end(), carol.id) != listed.end());
    }
    alice.provider->SetHistoryAnswerFilter(nullptr);

    // ---- a ChatCube from before this: it does not say how far back it asks, nor understand "not now" ---
    // (Her desk alone is there to be asked - where a no to a ChatCube that cannot be told of it holds for five
    // seconds, here.)
    for (Person* p : {&phone, &tablet, &laptop}) p->provider->SignOut();
    ProviderTimings forAWhile = later;
    forAWhile.historyRefusedMs = 5000;
    alice.provider->SetTimings(forAWhile);
    Person old;
    CHECK(LinkByCode(alice, old, "AskOld", base, relayUrl));
    old.provider->SetTimings(asking());
    old.provider->SetHistoryRequestFilter([](UltraCanvas::JSONValue& request) {
        request.Remove("waits");
        request.Remove("ask");
        if (request["what"].GetString() == "chats") request.Remove("since");
    });
    const std::string fifth = old.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(old, bob.id) && DevicesOfOwner(old).size() == 5; }));
    CHECK(AskHistory(old, UltraIMHistoryScope::Everything));
    // She is asked - and it is told nothing, which it takes for an answer that got lost: it asks again.
    CHECK(WaitUntil([&]() { return Asks(alice, fifth); }, 60));
    Nap(3000);
    {
        const UltraIMHistoryState at = old.provider->GetHistoryState();
        CHECK(Asks(alice, fifth) && !at.awaitsApproval && !at.refused && !at.finished && at.messages == 0);
    }
    // No - for a while, since it cannot be told and goes on asking: neither is it given, nor she asked again ...
    CHECK(AnswerHistory(alice, fifth, false));
    Nap(2500);
    CHECK(!Asks(alice, fifth) && old.provider->GetHistoryState().messages == 0);
    // ... until that while is over (here: five seconds). Then she is, and allows it: given at its next ask.
    CHECK(AnswerHistory(alice, fifth, true, 30));
    CHECK(HistoryIsHere(old, 60) && HowMany(old, bob.id) == early + 1);
    old.provider->SetHistoryRequestFilter(nullptr);
    alice.provider->SetTimings(later);
    CHECK(phone.Back() && tablet.Back() && laptop.Back());

    // ---- just linked: her main device gives it unasked - any other device asks her all the same -------
    alice.provider->SetTimings(LinkTimings());          // (a quarter of an hour, as it is)
    CHECK(LinkByCode(alice, watch, "AskWatch", base, relayUrl));
    watch.provider->SetTimings(asking());
    const std::string fourth = watch.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(watch, bob.id) && DevicesOfOwner(watch).size() == 6; }));
    // The watch has a link with her phone, and none with her desk. It turns to the desk first all the same,
    // which linked it a moment ago and gives it unasked: the phone, which would ask her, is not asked at all.
    CHECK(watch.provider->AskLinkWithOwnDevice(hers));
    CHECK(WaitUntil([&]() { return watch.provider->IsLinkOpenTo(DeviceAddress(alice.id, hers)); }, 30));
    CHECK(!watch.provider->IsLinkOpenTo(DeviceAddress(alice.id, desk)));
    CHECK(AskHistory(watch, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(watch, 90) && HowMany(watch, bob.id) == early + 1);
    CHECK(!Asks(alice, fourth) && !Asks(phone, fourth) && !Asks(tablet, fourth) && !Asks(laptop, fourth) &&
          !Asks(old, fourth));
    // That is kept as her word: asked later, the watch is given it again without a question.
    alice.provider->SetTimings(later);
    CHECK(AskHistory(watch, UltraIMHistoryScope::Nothing) && AskHistory(watch, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(watch, 60) && !Asks(alice, fourth));
    // Her desk is off: the others have the chats too - they did not link the watch, and ask her.
    alice.provider->SignOut();
    CHECK(AskHistory(watch, UltraIMHistoryScope::Nothing) && AskHistory(watch, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() {
        return Asks(phone, fourth) || Asks(tablet, fourth) || Asks(laptop, fourth) || Asks(old, fourth);
    }, 60));
    CHECK(WaitUntil([&]() { return watch.provider->GetHistoryState().awaitsApproval; }, 30));
    Nap(1500);
    CHECK(!watch.provider->GetHistoryState().finished);
    // Her desk is back, where the watch is allowed: it gives - while the others still ask.
    CHECK(alice.Back());
    CHECK(HistoryIsHere(watch, 90));
    CHECK(!Asks(alice, fourth) && !watch.provider->GetHistoryState().awaitsApproval);
    // And the questions on the other devices are gone, unanswered.
    CHECK(WaitUntil([&]() {
        return !Asks(phone, fourth) && !Asks(tablet, fourth) && !Asks(laptop, fourth) && !Asks(old, fourth);
    }, 40));

    // ---- a device that was away for long asks for what it missed - and for nothing of before it was linked ----
    // (An hour before it went away, as a device does: here, that is before the tablet was linked at all. Her
    // desk, which she allowed it on, is off: the others have no word of hers for the tablet.)
    ProviderTimings away = asking();
    away.catchUpAfterMs = 1500;
    tablet.provider->SetTimings(away);
    tablet.provider->SignOut();
    CHECK(Say(bob, alice.id, "missed by the tablet") && WaitUntil([&]() { return Has(phone, bob.id, "missed by the tablet"); }));
    Nap(2000);
    CHECK(RelayForgets(base, alice.id, second));
    alice.provider->SignOut();
    CHECK(tablet.Back());
    // One of them gives it that, without a question: it is what was sent to the tablet, too.
    CHECK(WaitUntil([&]() { return Has(tablet, bob.id, "missed by the tablet"); }, 90));
    CHECK(WaitUntil([&]() { return !tablet.provider->GetHistoryState().catchingUp; }, 60));
    CHECK(!Asks(phone, second) && !Asks(laptop, second) && !Asks(old, second) && !Asks(watch, second) &&
          !tablet.provider->GetHistoryState().awaitsApproval);
    CHECK(alice.Back());

    for (Person* p : {&alice, &bob, &carol, &phone, &tablet, &laptop, &old, &watch}) p->provider->Shutdown();
}

// What comes is the word of one of the owner's own devices - but a device
// that answers wrongly does not get to spoil the record, or keep this one
// asking for ever.
void TestADeviceThatAnswersWrongly(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a device that answers wrongly: not what was asked, another chat, a page that does not get on\n");
    Person erin, bob, carol;
    CHECK(erin.Join("OddErin", relayUrl, base, LinkTimings()) && bob.Join("OddBob", relayUrl, base, Quick()) &&
          carol.Join("OddCarol", relayUrl, base, Quick()));
    CHECK(Befriend(erin, bob) && Befriend(erin, carol) && ListSettled(erin, 1));
    for (int i = 1; i <= 6; ++i) {
        CHECK(Say(erin, bob.id, "m" + std::to_string(i)));
        CHECK(WaitUntil([&]() { return HowMany(bob, erin.id) == i; }));
    }
    CHECK(Say(erin, carol.id, "to Carol") && WaitUntil([&]() { return Has(carol, erin.id, "to Carol"); }));
    const auto linked = [&](Person& fresh, const std::string& name) {
        if (!LinkedInSmallPages(erin, fresh, name, base, relayUrl, 2)) return false;
        ProviderTimings t = LinkTimings();
        t.historyPage = 2;
        t.historyAskMs = 1200;
        t.linkRetryMs = 2500;
        fresh.provider->SetTimings(t);
        return WaitUntil([&]() { return IsContactAt(fresh, bob.id) && IsContactAt(fresh, carol.id); });
    };

    // An answer to something that was not asked: not taken. Asked again, and answered rightly, it is.
    Person first;
    CHECK(linked(first, "OddFirst"));
    erin.provider->SetHistoryAnswerFilter([](UltraCanvas::JSONValue& answer) {
        answer.Set("id", UltraCanvas::JSONValue("not-what-was-asked"));
    });
    CHECK(AskHistory(first, UltraIMHistoryScope::Everything));
    Nap(3000);
    CHECK(first.provider->GetHistoryState().messages == 0 && !first.provider->GetHistoryState().finished &&
          first.provider->GetHistoryState().chatsTotal == 0 && Said(first, bob.id).empty());
    erin.provider->SetHistoryAnswerFilter(nullptr);
    CHECK(HistoryIsHere(first, 60) && Said(first, bob.id) == Said(erin, bob.id) && Said(first, carol.id) == Said(erin, carol.id));

    // Messages said to be another chat's than the one asked for: not taken, into either.
    Person second;
    CHECK(linked(second, "OddSecond"));
    erin.provider->SetHistoryAnswerFilter([&](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() == "messages" && answer["chat"].GetString() == bob.id)
            answer.Set("chat", UltraCanvas::JSONValue(carol.id));
    });
    CHECK(AskHistory(second, UltraIMHistoryScope::Everything));
    Nap(3000);
    CHECK(Said(second, bob.id).empty() && !Has(second, carol.id, "m1") && !second.provider->GetHistoryState().finished);
    erin.provider->SetHistoryAnswerFilter(nullptr);
    CHECK(HistoryIsHere(second, 60) && Said(second, bob.id) == Said(erin, bob.id) && Said(second, carol.id) == ">to Carol ");

    // A chat whose pages do not get on, and a list of chats that does not: asked once more,
    // and then taken for their end - what did come is here, and it is not asked for ever.
    Person third;
    CHECK(linked(third, "OddThird"));
    erin.provider->SetHistoryAnswerFilter([](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() == "chats") answer.Set("next", UltraCanvas::JSONValue(static_cast<int64_t>(5)));
        else answer.Set("next", UltraCanvas::JSONValue(static_cast<int64_t>(4000000000000000LL)));
    });
    CHECK(AskHistory(third, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(third, 60));
    // (Each chat was asked for twice, from its newest message both times: one page of it is here.)
    CHECK(HowMany(third, bob.id) == 2 && Has(third, bob.id, "m6") && Has(third, bob.id, "m5") && Has(third, carol.id, "to Carol"));
    CHECK(third.provider->GetHistoryState().chatsDone == 2);
    erin.provider->SetHistoryAnswerFilter(nullptr);

    // A chat this device does not have at all - with somebody who is no contact of hers any more: it is
    // there afterwards, as the other device has it.
    Person fifth;
    CHECK(linked(fifth, "OddFifth"));
    const std::string gone = "0123456789abcdef0123456789abcdef";
    CHECK(ChatOf(fifth, gone).conversationId.empty());
    erin.provider->SetHistoryAnswerFilter([&](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() != "chats") return;
        UltraIMConversation old;
        old.conversationId = gone;
        old.title = "From before";
        old.directContactId = gone;
        UltraCanvas::JSONValue chats = answer["chats"];
        chats.Append(HistoryChatToJson(old, 0));
        answer.Set("chats", chats);
    });
    fifth.events.Clear();
    CHECK(AskHistory(fifth, UltraIMHistoryScope::Everything));
    CHECK(HistoryIsHere(fifth, 60));
    CHECK(ChatOf(fifth, gone).conversationId == gone && ChatOf(fifth, gone).title == "From before");
    CHECK(fifth.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversation.conversationId == gone;
    }));
    CHECK(fifth.provider->GetHistoryState().chatsTotal == 3 && Said(fifth, bob.id) == Said(erin, bob.id));
    erin.provider->SetHistoryAnswerFilter(nullptr);

    // Called off while an answer is on its way: that answer is not taken any more.
    Person fourth;
    CHECK(linked(fourth, "OddFourth"));
    std::atomic<bool> held{false};
    erin.provider->SetHistoryAnswerFilter([&](UltraCanvas::JSONValue& answer) {
        if (answer["what"].GetString() != "messages" || held.exchange(true)) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));      // (the first page of messages comes late)
    });
    CHECK(AskHistory(fourth, UltraIMHistoryScope::Everything));
    CHECK(WaitUntil([&]() { return held.load(); }, 30));
    CHECK(AskHistory(fourth, UltraIMHistoryScope::Nothing));
    Nap(2500);
    CHECK(Said(fourth, bob.id).empty() && Said(fourth, carol.id).empty() &&
          fourth.provider->GetHistoryState().scope == UltraIMHistoryScope::Nothing);
    erin.provider->SetHistoryAnswerFilter(nullptr);

    for (Person* p : {&erin, &bob, &carol, &first, &second, &third, &fourth, &fifth}) p->provider->Shutdown();
}

// A device that the owner had logged out is asked for nothing either: what
// it would give is not the owner's word any more.
void TestNoHistoryFromADeviceLoggedOut(const std::string& relayUrl, const fs::path& base) {
    std::printf("  no history is asked of a device its owner had logged out\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person dave, bob, phone;
    CHECK(JoinWithEmail(dave, "HistDave", "hist-dave@example.org", relayUrl, base));
    CHECK(bob.Join("HistDaveBob", relayUrl, base, Quick()));
    CHECK(Befriend(dave, bob) && ListSettled(dave, 1));
    CHECK(Say(dave, bob.id, "before the phone") && WaitUntil([&]() { return Has(bob, dave.id, "before the phone"); }));
    CHECK(LinkedInSmallPages(dave, phone, "HistDavePhone", base, relayUrl, 5));
    const std::string desk = dave.provider->GetDeviceId(), toDesk = DeviceAddress(dave.id, desk);
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && DevicesOfOwner(phone).size() == 2; }));
    // His main device is the one that was taken: logged out from the phone.
    UltraIMResult r;
    const int mails = MailsTo(outbox, "hist-dave@example.org");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(desk, "", cb); }, r) && r);
    CHECK(SendLinkForm(relayUrl + "/logout-device",
                       OutboxLinkTo(outbox, "hist-dave@example.org", "/logout-device", mails)) == 200);
    CHECK(WaitUntil([&]() { return phone.provider->SkipsDevice(dave.id, desk); }));
    const int attempts = phone.provider->CountLinkAttemptsTo(toDesk);
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything));
    // Nobody else has it: it waits - and that device, running and willing, is not asked.
    CHECK(WaitUntil([&]() { return phone.provider->GetHistoryState().waiting; }, 30));
    Nap(2500);
    CHECK(phone.provider->GetHistoryState().messages == 0 && !phone.provider->GetHistoryState().finished &&
          !Has(phone, bob.id, "before the phone"));
    CHECK(phone.provider->CountLinkAttemptsTo(toDesk) == attempts && !phone.provider->IsLinkOpenTo(toDesk));
    for (Person* p : {&dave, &bob, &phone}) p->provider->Shutdown();
}

// ============================================================================
// A FILE OF AN EARLIER MESSAGE
// The history comes with the previews, not with the files. A file is
// fetched when it is asked for, from another of the owner's devices.
// ============================================================================

// Asks for a message's file and waits for the answer (false: none came).
bool Fetch(Person& p, const std::string& chat, const std::string& id, UltraIMResult& r, UltraIMAttachment& a,
           int seconds = 60) {
    struct Answer {
        std::mutex mutex;
        bool here = false;
        UltraIMResult result;
        UltraIMAttachment attachment;
    };
    auto answer = std::make_shared<Answer>();
    p.provider->DownloadAttachment(chat, id, [answer](const UltraIMResult& result, const UltraIMAttachment& attachment) {
        std::lock_guard<std::mutex> lock(answer->mutex);
        answer->here = true;
        answer->result = result;
        answer->attachment = attachment;
    });
    if (!WaitUntil([&]() {
            std::lock_guard<std::mutex> lock(answer->mutex);
            return answer->here;
        }, seconds))
        return false;
    std::lock_guard<std::mutex> lock(answer->mutex);
    r = answer->result;
    a = answer->attachment;
    return true;
}

bool SendAs(Person& from, const std::string& to, const fs::path& file, const std::string& id) {
    UltraIMSendOptions options;
    options.clientMessageId = id;
    return static_cast<bool>(from.provider->SendFile(to, UltraCanvas::PathToUtf8(file), options));
}

// A device that asks for files as a test wants it: soon, and telling what it finds.
ProviderTimings FileTimings() {
    ProviderTimings t = LinkTimings();
    t.historyAskMs = 1500;
    t.linkRetryMs = 2500;
    t.fileWaitMs = 6000;
    t.fileLinkRetryMs = 1000;
    t.fileFreshMs = 0;
    return t;
}

void TestAFileFromAnotherDevice(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a file of an earlier message: fetched from another of the owner's devices when it is asked for\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person alice, bob, phone;
    CHECK(JoinWithEmail(alice, "FileAlice", "file-alice@example.org", relayUrl, base));
    CHECK(bob.Join("FileBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    const std::string desk = alice.provider->GetDeviceId();
    // Before there is a second device: files from Bob - one of ten parts, which is asked for in two goes - and one of hers.
    const std::vector<std::string> ids = {"file-big", "file-small", "file-third", "file-fourth",
                                          "file-fifth", "file-sixth", "file-seventh"};
    const std::vector<size_t> sizes = {300 * 1024 + 123, 900, 40 * 1024, 33 * 1024, 5000, 50 * 1024, 6000};
    std::vector<std::vector<uint8_t>> bytes;
    for (size_t i = 0; i < ids.size(); ++i) {
        const fs::path file = base / (ids[i] + ".bin");
        bytes.push_back(WritePattern(file, sizes[i], static_cast<uint8_t>(i + 3)));
        CHECK(SendAs(bob, alice.id, file, ids[i]));
    }
    const fs::path hers = base / "file-hers.bin";
    const std::vector<uint8_t> herBytes = WritePattern(hers, 70 * 1024, 17);
    // (A file goes to somebody who has let one in: as soon as her ChatCube has heard that Bob did - it
    // is told a moment after he added her, and a send that is refused leaves nothing behind.)
    CHECK(WaitUntil([&]() { return SendAs(alice, bob.id, hers, "file-hers"); }));
    UltraIMMessage atDesk;
    for (const std::string& id : ids)
        CHECK(WaitUntil([&]() { return ById(alice, bob.id, id, atDesk) && atDesk.attachment.isDownloaded; }, 90));
    CHECK(WaitUntil([&]() { return ById(bob, alice.id, "file-hers", atDesk) && atDesk.attachment.isDownloaded; }, 90));

    CHECK(LinkByCode(alice, phone, "FilePhone", base, relayUrl));
    phone.provider->SetTimings(FileTimings());
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && DevicesOfOwner(phone).size() == 2; }));
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything) && HistoryIsHere(phone));
    // The messages are here - their files are not.
    UltraIMMessage onPhone;
    CHECK(ById(phone, bob.id, "file-big", onPhone) && !onPhone.attachment.isDownloaded &&
          onPhone.attachment.localPath.empty() && onPhone.attachment.fileSizeBytes == static_cast<int64_t>(bytes[0].size()));
    CHECK(ById(phone, bob.id, "file-hers", onPhone) && onPhone.isOwn && !onPhone.attachment.isDownloaded);
    const std::string queued = RelayText(base, "SELECT COUNT(*) AS x FROM messages");
    phone.events.Clear();

    // Asked for, it comes: the same bytes, kept on this device, and the message says it is here.
    UltraIMResult r;
    UltraIMAttachment a;
    CHECK(Fetch(phone, bob.id, "file-big", r, a) && r && a.isDownloaded && ReadBytes(a.localPath) == bytes[0]);
    CHECK(ById(alice, bob.id, "file-big", atDesk) && a.localPath != atDesk.attachment.localPath);
    CHECK(ById(phone, bob.id, "file-big", onPhone) && onPhone.attachment.isDownloaded &&
          onPhone.attachment.localPath == a.localPath);
    CHECK(phone.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TransferProgress && e.message.clientMessageId == "file-big" && !e.isUpload &&
               e.transferredBytes > 0 && e.transferredBytes < e.totalBytes;
    }));
    CHECK(phone.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == "file-big" &&
               e.message.attachment.isDownloaded;
    }));
    CHECK(Fetch(phone, bob.id, "file-small", r, a) && r && ReadBytes(a.localPath) == bytes[1]);
    // One she sent herself, from the device she sent it from.
    CHECK(Fetch(phone, bob.id, "file-hers", r, a) && r && ReadBytes(a.localPath) == herBytes);
    // None of it went through the relay.
    CHECK(RelayText(base, "SELECT COUNT(*) AS x FROM messages") == queued);
    // Asked for again: it is here.
    CHECK(Fetch(phone, bob.id, "file-big", r, a, 5) && r && a.isDownloaded && ReadBytes(a.localPath) == bytes[0]);

    // A device that hands over something else than the file the message is about: not taken - and it was the
    // only one that could have it.
    alice.provider->SetHistoryAnswerFilter([](UltraCanvas::JSONValue& part) {
        if (part["type"].GetString() == "file-part" && !part["data"].GetString().empty())
            part.Set("data", UltraCanvas::JSONValue(Base64(std::vector<uint8_t>(1000, 7))));
    });
    CHECK(Fetch(phone, bob.id, "file-third", r, a) && !r && r.code == UltraIMResultCode::NotFound);
    CHECK(ById(phone, bob.id, "file-third", onPhone) && !onPhone.attachment.isDownloaded);
    alice.provider->SetHistoryAnswerFilter(nullptr);
    // Asked for again and given rightly, it comes.
    CHECK(Fetch(phone, bob.id, "file-third", r, a) && r && ReadBytes(a.localPath) == bytes[2]);

    // Parts that were not asked for are not taken; a device that gives nothing else is taken not to have the file.
    alice.provider->SetHistoryAnswerFilter([](UltraCanvas::JSONValue& part) {
        if (part["type"].GetString() == "file-part")
            part.Set("seq", UltraCanvas::JSONValue(part["seq"].GetInteger(0) + 100));
    });
    CHECK(Fetch(phone, bob.id, "file-fourth", r, a) && !r && r.code == UltraIMResultCode::NotFound);
    alice.provider->SetHistoryAnswerFilter(nullptr);
    CHECK(Fetch(phone, bob.id, "file-fourth", r, a) && r && ReadBytes(a.localPath) == bytes[3]);

    // Nor is an answer to another question than the one that was asked.
    alice.provider->SetHistoryAnswerFilter([](UltraCanvas::JSONValue& part) {
        if (part["type"].GetString() == "file-part") part.Set("id", UltraCanvas::JSONValue("another-question"));
    });
    CHECK(Fetch(phone, bob.id, "file-seventh", r, a) && !r && r.code == UltraIMResultCode::NotFound);
    alice.provider->SetHistoryAnswerFilter(nullptr);
    CHECK(Fetch(phone, bob.id, "file-seventh", r, a) && r && ReadBytes(a.localPath) == bytes[6]);

    // The file is on that device no more. While the message is young it may come from its sender still, and
    // nothing is said; of an older one it is said.
    CHECK(ById(alice, bob.id, "file-fifth", atDesk) && fs::remove(UltraCanvas::PathFromUtf8(atDesk.attachment.localPath)));
    ProviderTimings young = FileTimings();
    young.fileFreshMs = 10 * 60 * 1000;
    phone.provider->SetTimings(young);
    CHECK(!Fetch(phone, bob.id, "file-fifth", r, a, 5));
    phone.provider->SetTimings(FileTimings());
    CHECK(Fetch(phone, bob.id, "file-fifth", r, a) && !r && r.code == UltraIMResultCode::NotFound);

    // No device is there to give it: said so, after a moment - and fetched once one is, at once: asked for
    // by the reader, a link is tried now, whatever the try of a moment ago came to (on this device a link
    // that did not open is otherwise left alone for a minute).
    ProviderTimings minute = FileTimings();
    minute.linkRetryMs = 60000;
    phone.provider->SetTimings(minute);
    alice.provider->SignOut();
    CHECK(Fetch(phone, bob.id, "file-sixth", r, a, 30) && !r && r.code == UltraIMResultCode::NotConnected);
    CHECK(alice.Back());
    CHECK(Fetch(phone, bob.id, "file-sixth", r, a, 30) && r && ReadBytes(a.localPath) == bytes[5]);
    phone.provider->SetTimings(FileTimings());

    // Another device of hers has a file once it fetched it. With her desk - the first that is asked - turned
    // off, a third device gets it from the phone, and soon: every device is tried, not one after the other.
    Person tablet;
    CHECK(LinkByCode(alice, tablet, "FileTablet", base, relayUrl));
    tablet.provider->SetTimings(FileTimings());
    CHECK(WaitUntil([&]() { return IsContactAt(tablet, bob.id) && DevicesOfOwner(tablet).size() == 3; }));
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything) && HistoryIsHere(tablet));
    alice.provider->SignOut();
    CHECK(Fetch(tablet, bob.id, "file-big", r, a, 30) && r && ReadBytes(a.localPath) == bytes[0]);
    // What the phone does not have either is on a device that cannot be reached: said so.
    CHECK(Fetch(tablet, bob.id, "file-fifth", r, a, 45) && !r && r.code == UltraIMResultCode::NotConnected);
    CHECK(alice.Back());

    // A device the owner had logged out is given no file.
    Person stolen;
    CHECK(LinkByCode(alice, stolen, "FileStolen", base, relayUrl));
    stolen.provider->SetTimings(FileTimings());
    const std::string taken = stolen.provider->GetDeviceId();
    CHECK(WaitUntil([&]() { return IsContactAt(stolen, bob.id) && DevicesOfOwner(stolen).size() == 4; }));
    CHECK(AskHistory(stolen, UltraIMHistoryScope::Everything) && HistoryIsHere(stolen));
    // (Until then it is a device of hers like the other.)
    CHECK(Fetch(stolen, bob.id, "file-small", r, a) && r && ReadBytes(a.localPath) == bytes[1]);
    const int mails = MailsTo(outbox, "file-alice@example.org");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->LogOutDevice(taken, "", cb); }, r) && r);
    CHECK(SendLinkForm(relayUrl + "/logout-device",
                       OutboxLinkTo(outbox, "file-alice@example.org", "/logout-device", mails)) == 200);
    CHECK(WaitUntil([&]() {
        return alice.provider->SkipsDevice(alice.id, taken) && phone.provider->SkipsDevice(alice.id, taken) &&
               tablet.provider->SkipsDevice(alice.id, taken);
    }));
    CHECK(Fetch(stolen, bob.id, "file-big", r, a, 60) && !r);
    CHECK(ById(stolen, bob.id, "file-big", onPhone) && !onPhone.attachment.isDownloaded);

    for (Person* p : {&alice, &bob, &phone, &tablet, &stolen}) p->provider->Shutdown();
}

// The history without the word where a large file is stored: as a ChatCube
// gives it that kept no key to a file it had.
void SaysNotWhereFilesAre(JSONValue& answer) {
    if (answer["type"].GetString() != "history" || answer["what"].GetString() != "messages") return;
    JSONValue list = JSONValue::MakeArray();
    for (const JSONValue& item : answer["messages"].GetElements()) {
        JSONValue message = item, file = JSONValue::MakeObject();
        for (const char* name : {"id", "name", "mime", "size", "w", "h", "ms", "sha", "preview"}) {
            if (item["file"].Contains(name)) file.Set(name, item["file"][name]);
        }
        if (item.Contains("file")) message.Set("file", file);
        list.Append(message);
    }
    answer.Set("messages", list);
}

// A file too large for the relay, of an earlier message: the history says
// where it is stored, and it is fetched from there - with the other devices
// switched off, and from one that itself only fetched it. Where that is not
// said, it does not come from the other device in thousands of parts: it is
// opened where it is, and that is said at once.
void TestALargeFileOfAnEarlierMessage(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a file too large for the relay, of an earlier message\n");
    const auto storage = std::make_shared<FakeStorage>(base / "storage-earlier");
    UltraIM_SetFileStore(storage);
    Person alice, bob, phone, tablet;
    CHECK(alice.Join("EarlierAlice", relayUrl, base, LinkTimings()) && bob.Join("EarlierBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1));
    const std::vector<uint8_t> film = WritePattern(base / "earlier.mp4", static_cast<size_t>(65 * kMiB), 5);
    const auto send = [&](Person& from, const std::string& to, const char* text) {
        UltraIMSendOptions o;
        o.clientMessageId = UltraIM_NewClientMessageId();
        CHECK(WaitUntil([&]() {
            return static_cast<bool>(from.provider->SendVideo(to, UltraCanvas::PathToUtf8(base / "earlier.mp4"), text, o));
        }));
        return o.clientMessageId;
    };
    // One of hers, and two of his: she looked at one of them.
    const std::string hers = send(alice, bob.id, "hers");
    const std::string seen = send(bob, alice.id, "his, seen");
    const std::string unseen = send(bob, alice.id, "his, not seen");
    UltraIMMessage taken;
    CHECK(WaitUntil([&]() { return Find(bob, alice.id, "hers", taken) && Find(alice, bob.id, "his, seen", taken) &&
                                   Find(alice, bob.id, "his, not seen", taken); }, 60));
    UltraIMResult r;
    UltraIMAttachment a;
    CHECK(Fetch(alice, bob.id, seen, r, a) && r && ReadBytes(a.localPath) == film);
    // Another one is on its way to the storage while the phone is linked and gets the history.
    storage->hold = true;
    const std::string underWay = send(alice, bob.id, "under way");
    CHECK(WaitUntil([&]() { return storage->held.load(); }));

    // First from a ChatCube that does not say where the files are.
    alice.provider->SetHistoryAnswerFilter(SaysNotWhereFilesAre);
    CHECK(LinkByCode(alice, phone, "EarlierPhone", base, relayUrl));
    phone.provider->SetTimings(FileTimings());
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && DevicesOfOwner(phone).size() == 2; }));
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything) && HistoryIsHere(phone));
    CHECK(ById(phone, bob.id, hers, taken) && taken.isOwn && !taken.attachment.isDownloaded &&
          taken.attachment.fileSizeBytes == static_cast<int64_t>(film.size()));
    phone.events.Clear();
    const int before = storage->fetches;
    for (const std::string& id : {hers, seen, unseen, underWay})
        CHECK(Fetch(phone, bob.id, id, r, a, 2) && !r && r.code == UltraIMResultCode::CapabilityMissing);
    Nap(1500);
    CHECK(storage->fetches == before &&
          !phone.events.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::TransferProgress; }));

    // Stored now: its message leaves, for the phone too - which has it, and learns where the file is.
    storage->hold = false;
    CHECK(WaitUntil([&]() { return Find(bob, alice.id, "under way", taken); }));
    CHECK(WaitUntil([&]() { return Fetch(phone, bob.id, underWay, r, a, 20) && r; }) && ReadBytes(a.localPath) == film);
    int times = 0;
    phone.provider->FetchMessages(bob.id, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& all) {
        for (const UltraIMMessage& m : all) times += m.clientMessageId == underWay ? 1 : 0;
    });
    CHECK(times == 1);

    // The history once more, from a ChatCube that says it: the messages were here, now their files can be had -
    // with the other device switched off.
    alice.provider->SetHistoryAnswerFilter(nullptr);
    CHECK(AskHistory(phone, UltraIMHistoryScope::Nothing) && AskHistory(phone, UltraIMHistoryScope::Everything) &&
          HistoryIsHere(phone));
    alice.provider->SignOut();
    CHECK(Fetch(phone, bob.id, hers, r, a) && r && ReadBytes(a.localPath) == film);
    CHECK(Fetch(phone, bob.id, seen, r, a) && r && ReadBytes(a.localPath) == film);
    CHECK(alice.Back());

    // A third device gets the history: whoever gives it, all of the files can be had.
    CHECK(LinkByCode(alice, tablet, "EarlierTablet", base, relayUrl));
    tablet.provider->SetTimings(FileTimings());
    CHECK(WaitUntil([&]() { return IsContactAt(tablet, bob.id) && DevicesOfOwner(tablet).size() == 3 &&
                                   DevicesOfOwner(phone).size() == 3; }));
    alice.provider->SignOut();      // (the phone is left, which fetched what it has)
    // (The phone did not link the tablet: it asks her first, and she allows it.)
    CHECK(AskHistory(tablet, UltraIMHistoryScope::Everything) && HistoryIsHereAllowedOn(tablet, {&phone}));
    for (const std::string& id : {hers, unseen}) CHECK(Fetch(tablet, bob.id, id, r, a) && r && ReadBytes(a.localPath) == film);
    CHECK(alice.Back());

    // Deleted for everyone on the tablet, which only fetched it: gone from the storage, and from every device.
    const size_t files = storage->Files().size();
    CHECK(ById(alice, bob.id, hers, taken));
    const std::string hersFile = taken.attachment.remoteUrl;
    CHECK(ById(alice, bob.id, seen, taken));
    const std::string seenFile = taken.attachment.remoteUrl;
    CHECK(tablet.provider->DeleteMessage(bob.id, hers, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return storage->Files().size() == files - 1; }));
    CHECK(WaitUntil([&]() { return !ById(alice, bob.id, hers, taken) && !ById(phone, bob.id, hers, taken) &&
                                   !ById(bob, alice.id, hers, taken); }));
    // One that is in the storage no more: said as the storage says it, and nobody waits.
    for (const fs::path& file : storage->Files()) fs::remove(file);
    CHECK(Fetch(tablet, bob.id, seen, r, a, 20) && !r && r.code == UltraIMResultCode::NotFound);
    for (Person* p : {&alice, &bob, &phone, &tablet}) p->provider->Shutdown();
    UltraIM_SetFileStore(nullptr);
    // What each of them has in its record now: no key to what was deleted, and the key to what was not.
    for (const std::string& name : {"EarlierAlice", "EarlierBob", "EarlierPhone", "EarlierTablet"}) {
        const fs::path home = base / name / name;
        Store store;
        std::string error;
        CHECK(store.Open(UltraCanvas::PathToUtf8(home / "direct.sqlite3"), name, error, KeyOfStore(home, name)));
        StoredCloudFile kept;
        CHECK(!store.GetCloudFile(alice.id, hersFile, kept));
        CHECK(store.GetCloudFile(bob.id, seenFile, kept) && FromBase64(kept.key).size() == kFileKeyBytes);
    }
}

// And a device the owner had logged out is asked for no file.
void TestNoFileFromADeviceLoggedOut(const std::string& relayUrl, const fs::path& base) {
    std::printf("  no file is asked of a device its owner had logged out\n");
    const fs::path outbox = base / "outbox.jsonl";
    Person dave, bob, phone;
    CHECK(JoinWithEmail(dave, "FileDave", "file-dave@example.org", relayUrl, base));
    CHECK(bob.Join("FileDaveBob", relayUrl, base, Quick()));
    CHECK(Befriend(dave, bob) && ListSettled(dave, 1));
    const fs::path file = base / "file-dave.bin";
    WritePattern(file, 20 * 1024, 21);
    CHECK(SendAs(bob, dave.id, file, "file-dave"));
    UltraIMMessage m;
    CHECK(WaitUntil([&]() { return ById(dave, bob.id, "file-dave", m) && m.attachment.isDownloaded; }, 60));
    CHECK(LinkByCode(dave, phone, "FileDavePhone", base, relayUrl));
    phone.provider->SetTimings(FileTimings());
    const std::string desk = dave.provider->GetDeviceId(), toDesk = DeviceAddress(dave.id, desk);
    CHECK(WaitUntil([&]() { return IsContactAt(phone, bob.id) && DevicesOfOwner(phone).size() == 2; }));
    CHECK(AskHistory(phone, UltraIMHistoryScope::Everything) && HistoryIsHere(phone));
    // His main device is the one that was taken: logged out from the phone.
    UltraIMResult r;
    const int mails = MailsTo(outbox, "file-dave@example.org");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->LogOutDevice(desk, "", cb); }, r) && r);
    CHECK(SendLinkForm(relayUrl + "/logout-device",
                       OutboxLinkTo(outbox, "file-dave@example.org", "/logout-device", mails)) == 200);
    CHECK(WaitUntil([&]() { return phone.provider->SkipsDevice(dave.id, desk); }));
    // That device has the file, runs, and would give it - and is not asked.
    UltraIMAttachment a;
    CHECK(Fetch(phone, bob.id, "file-dave", r, a, 30) && !r && r.code == UltraIMResultCode::NotFound);
    CHECK(ById(phone, bob.id, "file-dave", m) && !m.attachment.isDownloaded);
    for (Person* p : {&dave, &bob, &phone}) p->provider->Shutdown();
}

// ============================================================================
// CATCHING UP
// A message waits at the relay for a device that is away - not for ever. A
// device that was away for longer asks its owner's other devices for what
// it missed, by itself.
// ============================================================================

// A device that takes a few seconds away for a long absence.
ProviderTimings AwayTimings(int64_t afterMs) {
    ProviderTimings t = LinkTimings();
    t.historyAskMs = 2000;
    t.linkRetryMs = 2500;
    t.catchUpAfterMs = afterMs;
    t.catchUpMarginMs = 300;
    return t;
}

// What waited at the relay for a device is there no more: as after the days the relay keeps it.
bool RelayForgets(const fs::path& base, const std::string& user, const std::string& device) {
    return Sql(base / "relay.sqlite3",
               {"DELETE FROM messages WHERE recipient='" + user + "' AND device='" + device + "'"}) &&
           Waiting(base, user, device) == "0";
}

void TestCatchingUpAfterALongAbsence(const std::string& relayUrl, const fs::path& base) {
    std::printf("  catching up: a device that was away for long asks the others for what it missed\n");
    Person alice, bob, carol, phone, tablet;
    CHECK(alice.Join("CatchAlice", relayUrl, base, LinkTimings()) && bob.Join("CatchBob", relayUrl, base, Quick()) &&
          carol.Join("CatchCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && ListSettled(alice, 1));
    CHECK(Say(bob, alice.id, "before the phone") && WaitUntil([&]() { return Has(alice, bob.id, "before the phone"); }));
    CHECK(LinkByCode(alice, phone, "CatchPhone", base, relayUrl));
    phone.provider->SetTimings(AwayTimings(3000));
    CHECK(LinkByCode(alice, tablet, "CatchTablet", base, relayUrl));       // (one that is away as long, and takes it for short)
    const std::string hers = phone.provider->GetDeviceId(), other = tablet.provider->GetDeviceId();
    CHECK(WaitUntil([&]() {
        return IsContactAt(phone, bob.id) && IsContactAt(phone, carol.id) && IsContactAt(tablet, bob.id) &&
               DevicesOfOwner(phone).size() == 3;
    }));
    CHECK(Say(bob, alice.id, "while it is here"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "while it is here") && Has(tablet, bob.id, "while it is here"); }));
    // Nothing is missed yet, and nothing is asked for.
    CHECK(!phone.provider->GetHistoryState().catchingUp && !phone.provider->GetHistoryState().waiting);

    // The phone and the tablet are turned off, and stay off while people write.
    phone.provider->SignOut();
    tablet.provider->SignOut();
    CHECK(Say(bob, alice.id, "missed 1") && WaitUntil([&]() { return Has(alice, bob.id, "missed 1"); }));
    CHECK(Say(alice, bob.id, "missed 2") && WaitUntil([&]() { return Has(bob, alice.id, "missed 2"); }));
    CHECK(Say(carol, alice.id, "missed 3") && WaitUntil([&]() { return Has(alice, carol.id, "missed 3"); }));
    Nap(3500);
    // The relay kept what was sent to them - and keeps it no longer.
    CHECK(Waiting(base, alice.id, hers) != "0" && RelayForgets(base, alice.id, hers) && RelayForgets(base, alice.id, other));
    // Her desk is off too when the phone comes back: there is nobody to ask, and it says that it waits.
    alice.provider->SignOut();
    phone.events.Clear();
    CHECK(phone.Back());
    CHECK(WaitUntil([&]() {
        const UltraIMHistoryState state = phone.provider->GetHistoryState();
        return state.catchingUp && state.waiting;
    }, 60));
    CHECK(phone.provider->GetHistoryState().scope == UltraIMHistoryScope::Nothing &&
          !phone.provider->GetHistoryState().finished);
    CHECK(phone.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::HistoryChange && e.conversationId.empty();
    }));
    CHECK(!Has(phone, bob.id, "missed 1"));
    // The desk is back: what the phone missed comes from it, in its place - and nothing from before it was linked.
    CHECK(alice.Back());
    CHECK(WaitUntil([&]() {
        return Has(phone, bob.id, "missed 1") && Has(phone, bob.id, "missed 2") && Has(phone, carol.id, "missed 3");
    }, 90));
    CHECK(Said(phone, bob.id) == "<while it is here <missed 1 >missed 2 " && Said(phone, carol.id) == "<missed 3 ");
    CHECK(WaitUntil([&]() { return !phone.provider->GetHistoryState().catchingUp; }, 60));
    CHECK(!phone.provider->GetHistoryState().waiting &&
          phone.provider->GetHistoryState().scope == UltraIMHistoryScope::Nothing);
    CHECK(phone.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::HistoryChange && e.conversationId == bob.id;
    }));
    // What is written now arrives as ever, after it.
    CHECK(Say(bob, alice.id, "and on") && WaitUntil([&]() { return Has(phone, bob.id, "and on"); }));
    CHECK(Whole(phone, bob.id).back().text == "and on");

    // Away only for as long as the relay keeps a message (the tablet takes a few seconds for that): it asks
    // nobody - what it missed would have waited for it.
    CHECK(tablet.Back());
    Nap(3000);
    CHECK(!tablet.provider->GetHistoryState().catchingUp && !Has(tablet, bob.id, "missed 1"));

    // Away again, and back before the first time was made up for: from the earlier of the two.
    tablet.provider->SignOut();     // (the desk alone has what is missed)
    phone.provider->SignOut();
    CHECK(Say(bob, alice.id, "missed 4") && WaitUntil([&]() { return Has(alice, bob.id, "missed 4"); }));
    Nap(3500);
    CHECK(RelayForgets(base, alice.id, hers));
    alice.provider->SignOut();
    CHECK(phone.Back());
    CHECK(WaitUntil([&]() { return phone.provider->GetHistoryState().waiting; }, 60));
    phone.provider->SignOut();
    CHECK(alice.Back());
    CHECK(Say(bob, alice.id, "missed 5") && WaitUntil([&]() { return Has(alice, bob.id, "missed 5"); }));
    Nap(3500);
    CHECK(RelayForgets(base, alice.id, hers));
    CHECK(phone.Back());
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "missed 4") && Has(phone, bob.id, "missed 5"); }, 90));
    CHECK(Said(phone, bob.id) == "<while it is here <missed 1 >missed 2 <and on <missed 4 <missed 5 ");

    // With no other device there is nobody to ask, and nothing is begun.
    bob.provider->SetTimings(AwayTimings(1500));
    bob.provider->SignOut();
    Nap(2000);
    CHECK(bob.Back());
    Nap(1000);
    CHECK(!bob.provider->GetHistoryState().catchingUp && !bob.provider->GetHistoryState().waiting);

    for (Person* p : {&alice, &bob, &carol, &phone, &tablet}) p->provider->Shutdown();
}

// ============================================================================
// WHAT AN ID IS HELD TO, AND ITS END (DirectAccount.cpp; relay 1.18)
// ============================================================================

UltraIMResult DeleteIdOf(Person& p, const std::string& code = std::string()) {
    UltraIMResult r;
    if (!WaitResult([&](UltraIMResultCallback cb) { p.provider->DeleteAccount(code, cb); }, r))
        return UltraIMResult::Error(UltraIMResultCode::NetworkError, "no answer");
    return r;
}

bool IsGone(Person& p) {
    return p.events.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::AccountGone; });
}

UltraIMResult ReportBy(Person& p, const std::string& conversation, const std::vector<std::string>& messages,
                       const std::string& option, const std::string& text, UltraIMReportState& state) {
    UltraIMResult result = UltraIMResult::Error(UltraIMResultCode::NetworkError, "no answer");
    std::promise<void> answered;
    p.provider->Report(conversation, messages, option, text, [&](const UltraIMResult& r, const UltraIMReportState& s) {
        result = r;
        state = s;
        answered.set_value();
    });
    answered.get_future().wait_for(std::chrono::seconds(20));
    return result;
}

void TestTheTermsAreKeptAndToldTheRelay(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the terms that were accepted are kept, and told the relay\n");
    const auto atRelay = [&](const std::string& id) {
        return SqlText(base / "relay.sqlite3", "SELECT terms AS x FROM users WHERE user_id='" + id + "'");
    };
    const auto accept = [](Person& p, const std::string& version) {
        UltraIMResult r;
        WaitResult([&](UltraIMResultCallback cb) { p.provider->AcceptTerms(version, cb); }, r);
        return r;
    };
    // Accepted before there is an ID, as the application asks for it.
    Person alice, phone;
    CHECK(Fresh(alice, "TermsAlice", base));
    CHECK(accept(alice, "0.9") && !accept(alice, "") && !accept(alice, "one"));
    alice.login.loginType = UltraIMLoginType::KeyPair;
    alice.login.server = relayUrl;
    alice.login.displayName = "TermsAlice";
    alice.login.createAccount = true;
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SignIn(alice.login, cb); }, r) && r);
    alice.id = alice.provider->GetLocalUserId();
    CHECK(FetchProfile(*alice.provider).acceptedTerms == "0.9");
    CHECK(WaitUntil([&]() { return atRelay(alice.id) == "0.9"; }));
    // The next version, while signed in; an older one never replaces it (and 0.10 is newer than 0.9).
    CHECK(accept(alice, "0.10") && WaitUntil([&]() { return atRelay(alice.id) == "0.10"; }));
    CHECK(accept(alice, "0.9") && FetchProfile(*alice.provider).acceptedTerms == "0.10");
    // Her phone hears of it when it signs in: it need not ask her again.
    CHECK(ListSettled(alice, 1) && LinkByCode(alice, phone, "TermsPhone", base, relayUrl));
    CHECK(FetchProfile(*phone.provider).acceptedTerms == "0.10");
    alice.provider->Shutdown();
    phone.provider->Shutdown();
}

void TestAReportGoesToTheRelaysOperator(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a person, a message and a group are reported to the relay's operator\n");
    Person alice, bob, carol;
    CHECK(alice.Join("ReportAlice", relayUrl, base, Quick()) && bob.Join("ReportBob", relayUrl, base, Quick()));
    CHECK(carol.Join("ReportCarol", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && alice.provider->CanReport());
    CHECK(Say(bob, alice.id, "I will find you") && Say(alice, bob.id, "leave me alone"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "I will find you"); }));
    std::vector<std::string> ids;
    for (const UltraIMMessage& m : History(alice, bob.id)) ids.push_back(m.messageId);
    const auto last = [&](const char* column) {
        return SqlText(base / "relay.sqlite3",
                       std::string("SELECT ") + column + " AS x FROM reports ORDER BY rowid DESC LIMIT 1");
    };

    // In steps: the reasons; a few words, or none; done.
    UltraIMReportState state;
    CHECK(ReportBy(alice, bob.id, ids, "", "", state) && state.step == UltraIMReportStep::ChooseOption);
    CHECK(state.options.size() == 9 && state.options.front().id == "child-abuse");
    CHECK(ReportBy(alice, bob.id, ids, "violence", "", state) && state.step == UltraIMReportStep::AddText);
    CHECK(state.textOptional && state.optionId != "violence");
    CHECK(last("reason").empty());                              // nothing was sent yet
    CHECK(ReportBy(alice, bob.id, ids, state.optionId, "", state) && state.step == UltraIMReportStep::Done);
    CHECK(last("reason") == "violence" && last("reported") == bob.id && last("reporter") == alice.id);
    const std::string shown = last("messages");
    CHECK(shown.find("I will find you") != std::string::npos && shown.find("leave me alone") != std::string::npos);
    // "Something else" wants to be told what; and with the words given, one call does it all.
    CHECK(ReportBy(alice, bob.id, {}, "other", " ", state) && state.step == UltraIMReportStep::AddText);
    CHECK(!state.textOptional);
    CHECK(ReportBy(alice, bob.id, {}, "other", " He sells tickets that do not exist. ", state) &&
          state.step == UltraIMReportStep::Done && last("note") == "He sells tickets that do not exist.");
    CHECK(!ReportBy(alice, bob.id, {}, "no-such-reason", "", state) && !ReportBy(alice, "", {}, "fraud", "x", state));

    // In a group: who wrote it, and where. A picture stays here - the report only says there was one.
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice.provider->CreateGroup("Reported", {bob.id, carol.id}, cb);
    }, group));
    CHECK(WaitUntil([&]() { return !ChatOf(bob, group.conversationId).conversationId.empty(); }));
    const fs::path picture = base / "reported.jpg";
    WriteJpeg(picture, 20000, 3);
    UltraIMSendOptions options;
    options.clientMessageId = UltraIM_NewClientMessageId();
    CHECK(bob.provider->SendImage(group.conversationId, UltraCanvas::PathToUtf8(picture), "look at this", options));
    CHECK(WaitUntil([&]() { return Has(alice, group.conversationId, "look at this"); }));
    std::string pictureId;
    for (const UltraIMMessage& m : History(alice, group.conversationId)) {
        if (m.text == "look at this") pictureId = m.messageId;
    }
    CHECK(ReportBy(alice, group.conversationId, {pictureId}, "intimate", "She did not agree.", state));
    CHECK(last("reported") == bob.id && "group:" + last("group_id") == group.conversationId);
    CHECK(last("messages").find("\"image\"") != std::string::npos && last("messages").size() < 1000);
    // The group as a whole.
    CHECK(ReportBy(alice, group.conversationId, {}, "drugs-weapons", "All of it.", state));
    CHECK(last("reported").empty() && "group:" + last("group_id") == group.conversationId);
    // Without the relay nothing is said to have been sent.
    alice.provider->Shutdown();
    CHECK(!ReportBy(alice, bob.id, {}, "fraud", "x", state));
    bob.provider->Shutdown();
    carol.provider->Shutdown();
}

void TestAnIdIsDeletedOnAllItsDevices(const std::string& relayUrl, const fs::path& base) {
    std::printf("  an ID is deleted on its main device: at the relay, and on its other devices\n");
    Person alice, bob, phone, tablet;
    CHECK(JoinWithEmail(alice, "EndAlice", "end-alice@example.org", relayUrl, base));
    CHECK(bob.Join("EndBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && ListSettled(alice, 1) && alice.provider->CanDeleteAccount());
    CHECK(LinkByCode(alice, phone, "EndPhone", base, relayUrl) && LinkByCode(alice, tablet, "EndTablet", base, relayUrl));
    CHECK(Say(bob, alice.id, "to be gone"));
    CHECK(WaitUntil([&]() { return Has(phone, bob.id, "to be gone") && Has(alice, bob.id, "to be gone"); }));
    const std::string id = alice.id;
    tablet.provider->Shutdown();                // away while it happens

    // Not from a linked device, which does not hold the ID's key.
    CHECK(DeleteIdOf(phone).code == UltraIMResultCode::PermissionDenied && !IsGone(phone));
    // Her authenticator confirms such things: without its code nothing goes.
    std::string link;
    Authenticator hers;
    UltraIMResult r;
    CHECK(alice.provider->StartLogOutCodeSetup(link) && hers.Add(link));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->FinishLogOutCodeSetup(hers.Code(), cb); }, r) && r);
    CHECK(DeleteIdOf(alice).code == UltraIMResultCode::NeedsInput);
    CHECK(DeleteIdOf(alice, hers.Wrong()).code == UltraIMResultCode::AuthFailed);
    CHECK(!IsGone(alice) && SqlText(base / "relay.sqlite3", "SELECT user_id AS x FROM users WHERE user_id='" + id + "'") == id);

    alice.events.Clear();
    phone.events.Clear();
    CHECK(DeleteIdOf(alice, " " + hers.Code(1) + " "));
    CHECK(WaitUntil([&]() { return IsGone(alice) && IsGone(phone); }));
    CHECK(SqlText(base / "relay.sqlite3", "SELECT user_id AS x FROM users WHERE user_id='" + id + "'").empty());
    for (const char* name : {"EndAlice", "EndPhone"}) {
        const fs::path home = HomeOf(base, name);
        CHECK(!VaultHolds(home, name, "identity") && !VaultHolds(home, name, "linked") && !VaultHolds(home, name, "device"));
    }
    CHECK(alice.provider->GetLocalUserId().empty() && !alice.provider->HasStoredSession());
    CHECK(History(alice, bob.id).empty() && History(phone, bob.id).empty());
    // The one that was away learns of it when it comes back, and checks the ID's own word for it.
    std::string why;
    CHECK(!Start(tablet, "EndTablet", base, std::string(), false, &why));
    CHECK(why.find("deleted on your main device") != std::string::npos && tablet.provider->GetLocalUserId().empty());
    CHECK(!VaultHolds(HomeOf(base, "EndTablet"), "EndTablet", "device"));
    // Bob keeps what he has; what he writes now reaches nobody, and he is told so.
    CHECK(Has(bob, id, "to be gone") && Say(bob, id, "are you there?"));
    CHECK(WaitUntil([&]() {
        for (const UltraIMMessage& m : History(bob, id)) {
            if (m.text == "are you there?") return m.deliveryStatus == UltraIMDeliveryStatus::Failed;
        }
        return false;
    }));
    // A new ID can be made on the same device, in the same run.
    alice.login.server = relayUrl;
    alice.login.displayName = "EndAlice";
    alice.login.createAccount = true;
    alice.login.email.clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SignIn(alice.login, cb); }, r) && r);
    CHECK(alice.provider->GetLocalUserId().size() == 32 && alice.provider->GetLocalUserId() != id);
    CHECK(FetchProfile(*alice.provider).acceptedTerms.empty() && !alice.provider->GetDeviceSafety().isDeletedAtService);
    for (Person* p : {&alice, &bob, &phone, &tablet}) p->provider->Shutdown();
}

void TestAnIdDeletedOnTheWebStaysUntilItsOwnerSaysSo(const std::string& relayUrl, const fs::path& base) {
    std::printf("  an ID deleted on the relay's web page: the device says so, and forgets nothing by itself\n");
    const std::string email = "web-alice@example.org";
    Person alice, bob;
    CHECK(JoinWithEmail(alice, "WebAlice", email, relayUrl, base) && bob.Join("WebBob", relayUrl, base, Quick()));
    CHECK(Befriend(alice, bob) && Say(bob, alice.id, "still here"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "still here"); }));
    const std::string id = alice.id;
    UltraNetResponse response;
    UltraNetHttpOptions options;
    options.timeoutMs = 5000;
    const std::string form = "email=web-alice%40example.org";
    UltraNet_HttpPost(relayUrl + "/delete-id", std::vector<uint8_t>(form.begin(), form.end()), response, options);
    CHECK(response.statusCode == 200);
    const std::string link = OutboxLinkTo(base / "outbox.jsonl", email, "/delete-id", 0);
    CHECK(OpenLink(link) == 200 && SendLinkForm(relayUrl + "/delete-id", link) == 200);
    // No key of the ID signed that: only the relay says so, and nothing is forgotten on its word.
    CHECK(WaitUntil([&]() {
        return alice.events.Any([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConnectionStateChange && e.errorText.find("Delete my ID") != std::string::npos;
        });
    }));
    CHECK(!IsGone(alice) && alice.provider->GetLocalUserId() == id && Has(alice, bob.id, "still here"));
    std::string why;
    CHECK(!Start(alice, "WebAlice", base, std::string(), false, &why) && why.find("was deleted on the relay") != std::string::npos);
    CHECK(alice.provider->GetLocalUserId() == id && Has(alice, bob.id, "still here"));
    // Its owner says that it goes here too.
    CHECK(alice.provider->GetDeviceSafety().isDeletedAtService);
    CHECK(DeleteIdOf(alice));
    CHECK(WaitUntil([&]() { return IsGone(alice); }) && alice.provider->GetLocalUserId().empty());
    CHECK(!VaultHolds(HomeOf(base, "WebAlice"), "WebAlice", "identity"));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

void TestAnIdItsOperatorBlockedIsToldWhy(const std::string& relayUrl, const fs::path& base) {
    std::printf("  an ID the relay's operator blocked is told why, and keeps what it has\n");
    Person alice;
    CHECK(alice.Join("BlockedAlice", relayUrl, base, Quick()));
    CHECK(Sql(base / "relay.sqlite3", {"UPDATE users SET suspended_at=1, suspended_why='Threats against others' "
                                       "WHERE user_id='" + alice.id + "'"}));
    std::string why;
    CHECK(!Start(alice, "BlockedAlice", base, std::string(), false, &why));
    CHECK(why.find("Threats against others") != std::string::npos);
    CHECK(alice.provider->GetLocalUserId() == alice.id && !IsGone(alice));
    alice.provider->Shutdown();
}

void TestAnIdWithoutARelayIsDeletedHere(const fs::path& base) {
    std::printf("  an ID that is at no relay is deleted on its device\n");
    Person alice;
    CHECK(Start(alice, "NoRelayAlice", base, std::string(), true) && !alice.provider->CanReport());
    CHECK(DeleteIdOf(alice));
    CHECK(WaitUntil([&]() { return IsGone(alice); }) && alice.provider->GetLocalUserId().empty());
    CHECK(!VaultHolds(HomeOf(base, "NoRelayAlice"), "NoRelayAlice", "identity"));
    alice.provider->Shutdown();
}

// ============================================================================
// NO CHAT BEFORE THE E-MAIL ADDRESS IS CONFIRMED
// ============================================================================

// The address of `p`'s ID, changed on this device.
UltraIMResult ChangeEmail(Person& p, const std::string& email) {
    UltraIMAccountProfile profile = FetchProfile(*p.provider);
    profile.email = email;
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { p.provider->UpdateAccountProfile(profile, cb); }, r));
    return r;
}

// What the ID's profile says of it, once it does.
bool MayChatIs(Person& p, bool may) {
    return WaitUntil([&]() { return FetchProfile(*p.provider).waitsForEmail != may; });
}

// Started again where the relay cannot be reached: not signed in, and it has
// what it had.
void StartAway(Person& p, const std::string& name, const fs::path& base) {
    std::string why;
    CHECK(!Start(p, name, base, "http://127.0.0.1:9", false, &why) && p.id.size() == 32);
}

bool ConfirmsAddress(const fs::path& base, const std::string& email, int mail) {
    const std::string link = OutboxLink(base / "outbox.jsonl", email, mail);
    return link.find("/confirm-email?token=") != std::string::npos && OpenLink(link) == 200;
}

void TestNobodyChatsBeforeTheAddressIsConfirmed(const std::string& relayUrl, const fs::path& base) {
    std::printf("  an ID chats once its e-mail address is confirmed, and not before\n");
    Person bob, erin;
    CHECK(JoinWithEmail(bob, "MailBob", "mail-bob@example.org", relayUrl, base) && MayChatIs(bob, true));
    // Without an address at all, then with one nobody has confirmed.
    CHECK(erin.Join("MailErin", relayUrl, base, Quick()) && MayChatIs(erin, false));
    CHECK(ChangeEmail(erin, "mail-erin@example.org") && MayChatIs(erin, false));
    UltraIMConversation chat;
    UltraIMResult r;
    const auto refused = [](const UltraIMResult& result) {
        return result.code == UltraIMResultCode::PermissionDenied &&
               result.message.find("Confirm your e-mail address") != std::string::npos;
    };
    std::mutex mutex;
    std::vector<UltraIMResult> answers;
    const UltraIMConversationCallback answer = [&](const UltraIMResult& result, const UltraIMConversation&) {
        std::lock_guard<std::mutex> lock(mutex);
        answers.push_back(result);
    };
    erin.provider->AddContact(bob.id, answer);
    erin.provider->CreateGroup("Nobody yet", {bob.id}, answer);
    CHECK(WaitUntil([&]() { std::lock_guard<std::mutex> lock(mutex); return answers.size() == 2; }));
    CHECK(answers.size() == 2 && refused(answers[0]) && refused(answers[1]));
    // Who is let in or written to is told nothing of it: Bob does not know her yet.
    CHECK(ChatOf(bob, erin.id).conversationId.empty());

    // What others send arrives. It is read, and not answered.
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->AddContact(erin.id, cb); }, chat));
    CHECK(Say(bob, erin.id, "are you there?"));
    CHECK(WaitUntil([&]() { return Has(erin, bob.id, "are you there?"); }));
    CHECK(refused(Say(erin, bob.id, "yes")) && !Has(erin, bob.id, "yes"));
    std::string call;
    CHECK(!erin.provider->CanCall(bob.id, false) && refused(erin.provider->StartCall(bob.id, false, call)));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { erin.provider->AcceptRequest(bob.id, cb); }, r) && refused(r));

    // The link is opened in a browser: ChatCube goes on by itself.
    erin.events.Clear();
    CHECK(ConfirmsAddress(base, "mail-erin@example.org", 1));
    CHECK(erin.events.WaitFor([](const UltraIMEvent& e) { return e.type == UltraIMEventType::ProfileChange; }));
    CHECK(MayChatIs(erin, true) && FetchProfile(*erin.provider).emailVerified);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { erin.provider->AcceptRequest(bob.id, cb); }, r) && r);
    CHECK(Say(erin, bob.id, "yes, now"));
    CHECK(WaitUntil([&]() { return Has(bob, erin.id, "yes, now"); }));

    // Started again without the relay's answer yet, a ChatCube remembers it.
    CHECK(ChangeEmail(erin, "mail-erin-2@example.org") && MayChatIs(erin, false));
    CHECK(refused(Say(erin, bob.id, "from an address nobody confirmed")));
    StartAway(erin, "MailErin", base);
    CHECK(refused(Say(erin, bob.id, "offline")));
    CHECK(Start(erin, "MailErin", base, relayUrl) && MayChatIs(erin, false));
    // A link sent again confirms the new address; the first one is spent.
    CHECK(WaitResult([&](UltraIMResultCallback cb) {
        erin.provider->ResendContactCode(UltraIMContactChannel::Email, cb);
    }, r) && r);
    CHECK(ConfirmsAddress(base, "mail-erin-2@example.org", 2) && MayChatIs(erin, true));
    for (Person* p : {&bob, &erin}) p->provider->Shutdown();
}

void TestWhatWaitsGoesOnceTheAddressIsConfirmed(const std::string& relayUrl, const fs::path& base) {
    std::printf("  what was written before the address changed goes once the new one is confirmed\n");
    Person bob, frank;
    CHECK(JoinWithEmail(bob, "WaitBob", "wait-bob@example.org", relayUrl, base));
    CHECK(JoinWithEmail(frank, "WaitFrank", "wait-frank@example.org", relayUrl, base) && Befriend(bob, frank));
    CHECK(Say(frank, bob.id, "first") && WaitUntil([&]() { return Has(bob, frank.id, "first"); }));
    // Away from the relay: a message waits, and the address is changed.
    StartAway(frank, "WaitFrank", base);
    CHECK(Say(frank, bob.id, "written on the train"));
    ChangeEmail(frank, "wait-frank-2@example.org");
    CHECK(Start(frank, "WaitFrank", base, relayUrl) && MayChatIs(frank, false));
    std::this_thread::sleep_for(std::chrono::seconds(2));
    CHECK(!Has(bob, frank.id, "written on the train"));
    UltraIMMessage waiting;
    CHECK(Find(frank, bob.id, "written on the train", waiting) && waiting.deliveryStatus != UltraIMDeliveryStatus::Failed);
    CHECK(ConfirmsAddress(base, "wait-frank-2@example.org", 1) && MayChatIs(frank, true));
    CHECK(WaitUntil([&]() { return Has(bob, frank.id, "written on the train"); }));
    for (Person* p : {&bob, &frank}) p->provider->Shutdown();
}

// The way to the relay with one request in the test's hand: the one that
// tells it a changed profile (PUT /v1/profile). All else passes as it comes,
// each connection on its own, so nothing waits behind it.
class ProfileGate {
public:
    enum class Way { Open, Held, Lost, Refused, AnswerHeld };
    std::string url;

    ~ProfileGate() { Stop(); }

    bool Start(const std::string& relayUrl) {
        relayPort_ = std::atoi(relayUrl.c_str() + relayUrl.rfind(':') + 1);
        listener_ = ::socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in addr = Here(0);
        socklen_t length = sizeof addr;
        if (listener_ < 0 || ::bind(listener_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 ||
            ::getsockname(listener_, reinterpret_cast<sockaddr*>(&addr), &length) != 0 || ::listen(listener_, 32) != 0)
            return false;
        url = "http://127.0.0.1:" + std::to_string(ntohs(addr.sin_port));
        acceptor_ = std::thread([this]() {
            for (;;) {
                const int client = ::accept(listener_, nullptr, nullptr);
                if (client < 0) return;
                std::lock_guard<std::mutex> lock(mutex_);
                sockets_.push_back(client);
                carriers_.emplace_back([this, client]() { Carry(client); });
            }
        });
        return true;
    }

    void Stop() {
        if (listener_ < 0) return;
        Set(Way::Lost);
        ::shutdown(listener_, SHUT_RDWR);
        if (acceptor_.joinable()) acceptor_.join();
        std::vector<std::thread> carriers;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const int fd : sockets_) ::shutdown(fd, SHUT_RDWR);
            carriers.swap(carriers_);
        }
        for (std::thread& t : carriers) t.join();
        for (const int fd : sockets_) ::close(fd);
        ::close(listener_);
        listener_ = -1;
    }

    // From now on; a request held so far goes that way too.
    void Set(Way way) {
        std::lock_guard<std::mutex> lock(mutex_);
        way_ = way;
        stopped_ = 0;
        changed_.notify_all();
    }

    // How many the gate stopped since it was set.
    int Stopped() {
        std::lock_guard<std::mutex> lock(mutex_);
        return stopped_;
    }

private:
    static sockaddr_in Here(int port) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(static_cast<uint16_t>(port));
        return addr;
    }

    static bool SendAll(int fd, const std::string& bytes) {
        for (size_t at = 0; at < bytes.size();) {
            const ssize_t sent = ::send(fd, bytes.data() + at, bytes.size() - at, MSG_NOSIGNAL);
            if (sent <= 0) return false;
            at += static_cast<size_t>(sent);
        }
        return true;
    }

    // What `text` still lacks of a whole request, read from `client`.
    static bool ReadRequest(int client, std::string& text) {
        char buffer[4096];
        for (;;) {
            const size_t head = text.find("\r\n\r\n");
            if (head != std::string::npos) {
                const size_t length = text.find("Content-Length: ");
                const size_t body = length < head ? static_cast<size_t>(std::atoi(text.c_str() + length + 16)) : 0;
                if (text.size() >= head + 4 + body) return true;
            }
            const ssize_t got = ::recv(client, buffer, sizeof buffer, 0);
            if (got <= 0) return false;
            text.append(buffer, static_cast<size_t>(got));
        }
    }

    Way WayFor() {
        std::unique_lock<std::mutex> lock(mutex_);
        if (way_ != Way::Open) ++stopped_;
        changed_.wait(lock, [this]() { return way_ != Way::Held; });
        return way_;
    }

    void WaitForTheAnswersWay() {
        std::unique_lock<std::mutex> lock(mutex_);
        changed_.wait(lock, [this]() { return way_ != Way::AnswerHeld; });
    }

    void Carry(int client) {
        const int relay = ::socket(AF_INET, SOCK_STREAM, 0);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            sockets_.push_back(relay);
        }
        sockaddr_in addr = Here(relayPort_);
        bool open = ::connect(relay, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
        pollfd both[2] = {{client, POLLIN, 0}, {relay, POLLIN, 0}};
        char buffer[4096];
        while (open && ::poll(both, 2, -1) > 0) {
            for (int i = 0; i < 2 && open; ++i) {
                if (both[i].revents == 0) continue;
                const ssize_t got = ::recv(both[i].fd, buffer, sizeof buffer, 0);
                std::string bytes(buffer, got > 0 ? static_cast<size_t>(got) : 0);
                open = got > 0;
                if (open && i == 0 && bytes.rfind("PUT /v1/profile ", 0) == 0) {
                    open = ReadRequest(client, bytes);
                    const Way way = open ? WayFor() : Way::Lost;
                    if (way == Way::Lost) open = false;
                    if (way == Way::Refused) {
                        const std::string why = "{\"error\":\"refused\",\"error_description\":\"Not this address\"}";
                        open = SendAll(client, "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\n"
                                               "Content-Length: " + std::to_string(why.size()) + "\r\n\r\n" + why);
                        continue;
                    }
                    open = open && SendAll(relay, bytes);
                    if (way == Way::AnswerHeld) WaitForTheAnswersWay();
                    continue;
                }
                open = open && SendAll(both[1 - i].fd, bytes);
            }
        }
        ::shutdown(client, SHUT_RDWR);      // (closed by Stop, which may still name them)
        ::shutdown(relay, SHUT_RDWR);
    }

    int relayPort_ = 0;
    int listener_ = -1;
    std::thread acceptor_;
    std::mutex mutex_;
    std::condition_variable changed_;
    Way way_ = Way::Open;
    int stopped_ = 0;
    std::vector<int> sockets_;
    std::vector<std::thread> carriers_;
};

// The relay holds an ID back only once it knows that the address changed:
// whatever reaches it before that goes out. So the address is told first,
// however long that takes.
void TestAChangedAddressGoesBeforeWhatWaits(const std::string& relayUrl, const fs::path& base) {
    std::printf("  a changed address is told to the relay before what was written goes to others\n");
    ProfileGate gate;
    CHECK(gate.Start(relayUrl));
    Person bob, ivan;
    CHECK(JoinWithEmail(bob, "OrderBob", "order-bob@example.org", relayUrl, base));
    CHECK(JoinWithEmail(ivan, "OrderIvan", "order-ivan@example.org", gate.url, base) && Befriend(bob, ivan));
    CHECK(Say(ivan, bob.id, "first") && WaitUntil([&]() { return Has(bob, ivan.id, "first"); }));

    // Long on its way: what was written away from the relay waits for it.
    StartAway(ivan, "OrderIvan", base);
    CHECK(Say(ivan, bob.id, "written on the ship"));
    ChangeEmail(ivan, "order-ivan-2@example.org");
    gate.Set(ProfileGate::Way::Held);
    CHECK(Start(ivan, "OrderIvan", base, gate.url));
    CHECK(WaitUntil([&]() { return gate.Stopped() > 0; }));
    Nap(2500);
    CHECK(!Has(bob, ivan.id, "written on the ship"));
    // Lost on its way: told again, with no new sign-in, and everything still waits.
    gate.Set(ProfileGate::Way::Lost);
    CHECK(WaitUntil([&]() { return gate.Stopped() > 1; }));
    CHECK(!Has(bob, ivan.id, "written on the ship"));
    gate.Set(ProfileGate::Way::Open);
    CHECK(MayChatIs(ivan, false) && !Has(bob, ivan.id, "written on the ship"));
    CHECK(ConfirmsAddress(base, "order-ivan-2@example.org", 1) && MayChatIs(ivan, true));
    CHECK(WaitUntil([&]() { return Has(bob, ivan.id, "written on the ship"); }));

    // Refused by the relay: the ID keeps the address it has, and nothing waits for another.
    StartAway(ivan, "OrderIvan", base);
    CHECK(Say(ivan, bob.id, "written in the harbour"));
    ChangeEmail(ivan, "order-ivan-3@example.org");
    gate.Set(ProfileGate::Way::Refused);
    CHECK(Start(ivan, "OrderIvan", base, gate.url));
    CHECK(WaitUntil([&]() { return Has(bob, ivan.id, "written in the harbour"); }) && gate.Stopped() > 0);

    // Taken, and confirmed before the relay's "to be confirmed" is here: that is older, and undoes nothing.
    StartAway(ivan, "OrderIvan", base);
    CHECK(Say(ivan, bob.id, "written at home"));
    ChangeEmail(ivan, "order-ivan-4@example.org");
    gate.Set(ProfileGate::Way::AnswerHeld);
    CHECK(Start(ivan, "OrderIvan", base, gate.url) && MayChatIs(ivan, false));
    Nap(500);       // what the relay says at a sign-in is here: the next word is the one on the link
    ivan.events.Clear();
    CHECK(ConfirmsAddress(base, "order-ivan-4@example.org", 1));
    CHECK(ivan.events.WaitFor([](const UltraIMEvent& e) { return e.type == UltraIMEventType::ProfileChange; }));
    gate.Set(ProfileGate::Way::Open);
    CHECK(WaitUntil([&]() { return Has(bob, ivan.id, "written at home"); }));
    for (Person* p : {&bob, &ivan}) p->provider->Shutdown();
}

void TestALinkedDeviceKeepsTheIdsAddress(const std::string& relayUrl, const fs::path& base) {
    std::printf("  the ID's address is the same on all its devices, and each may change it\n");
    Person gina, phone, bob;
    CHECK(JoinWithEmail(bob, "KeepBob", "keep-bob@example.org", relayUrl, base));
    CHECK(JoinWithEmail(gina, "KeepGina", "keep-gina@example.org", relayUrl, base) && Befriend(gina, bob));
    CHECK(LinkByCode(gina, phone, "KeepPhone", base, relayUrl) && MayChatIs(phone, true));
    CHECK(WaitUntil([&]() { return FetchProfile(*phone.provider).email == "keep-gina@example.org"; }));
    // Something else saved on the phone, from a form that shows no address yet.
    UltraIMAccountProfile profile = FetchProfile(*phone.provider);
    profile.lastSeenShared = !profile.lastSeenShared;
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { phone.provider->UpdateAccountProfile(profile, cb); }, r) && r);
    CHECK(FetchProfile(*gina.provider).email == "keep-gina@example.org" && FetchProfile(*gina.provider).emailVerified);
    CHECK(MayChatIs(gina, true) && MayChatIs(phone, true));

    // The address changed on the phone while the main device is off.
    gina.provider->Shutdown();
    CHECK(ChangeEmail(phone, "keep-gina-2@example.org") && MayChatIs(phone, false));
    CHECK(ConfirmsAddress(base, "keep-gina-2@example.org", 1) && MayChatIs(phone, true));
    // The main device is back, and does not put its old one there again.
    CHECK(Start(gina, "KeepGina", base, relayUrl) && MayChatIs(gina, true));
    CHECK(WaitUntil([&]() { return FetchProfile(*gina.provider).email == "keep-gina-2@example.org"; }));
    CHECK(MayChatIs(phone, true) && Say(gina, bob.id, "from the main device") && Say(phone, bob.id, "from the phone"));
    CHECK(WaitUntil([&]() { return Has(bob, gina.id, "from the main device") && Has(bob, gina.id, "from the phone"); }));

    // Changed on one device, the other one waits too - and both go on together.
    CHECK(ChangeEmail(gina, "keep-gina-3@example.org") && MayChatIs(gina, false) && MayChatIs(phone, false));
    CHECK(ConfirmsAddress(base, "keep-gina-3@example.org", 1) && MayChatIs(gina, true) && MayChatIs(phone, true));
    for (Person* p : {&gina, &phone, &bob}) p->provider->Shutdown();
}

void TestAnUnconfirmedAddressRecoversItsId(const std::string& relayUrl, const fs::path& base) {
    std::printf("  an ID is recovered by an address that was never confirmed, which confirms it\n");
    const std::string name = "LostHana";
    const fs::path other = base / "lost-recover", outbox = base / "outbox.jsonl";
    Person hana, twin;
    CHECK(hana.Join(name, relayUrl, base, Quick()) && ListSettled(hana, 1));
    CHECK(ChangeEmail(hana, "lost-hana@example.org") && MayChatIs(hana, false));
    CHECK(OutboxLink(outbox, "lost-hana@example.org", 1).find("/confirm-email") != std::string::npos);   // never opened
    hana.provider->Shutdown();
    CopyFromBeforeDevices(HomeOf(base, name), HomeOf(other, name), name);
    CHECK(StartsNotListed(twin, name, other, relayUrl));
    UltraIMRecoveryAnswer answer;
    bool linkSent = false;
    CHECK(StartRecovering(twin, relayUrl, "lost-hana@example.org", answer, &linkSent) && linkSent);
    const std::string link = OutboxLinkTo(outbox, "lost-hana@example.org", "/recover", 1);
    CHECK(!link.empty() && SendLinkForm(relayUrl + "/recover", link) == 200);
    CHECK(Recovered(twin, answer) && twin.Back() && twin.id == hana.id);
    CHECK(MayChatIs(twin, true) && FetchProfile(*twin.provider).emailVerified);
    CHECK(twin.provider->GetDeviceSafety().isMainDevice);
    twin.provider->Shutdown();
}

#endif

} // namespace

int main(int argc, char** argv) {
    // The parts, each by its name for running it alone - and in five goes for
    // a build machine, where one test may take five minutes and no longer
    // (Tests/UltraIM/CMakeLists.txt registers a test a go). With no name,
    // all of them. A part belongs to one go: one that is in none would run
    // on no build machine, and is refused below.
    static const std::vector<std::pair<std::string, std::vector<std::string>>> goes = {
        {"go:devices", {"units", "relay", "link", "own", "ask", "three", "rogue", "out", "logout", "spare", "state"}},
        {"go:links", {"links", "home", "calls", "groups", "code", "largefiles", "ownlink"}},
        {"go:history", {"history", "widerhistory", "nohistory", "oddhistory", "approval", "back", "late"}},
        {"go:files", {"files", "nofiles", "catchup"}},
        {"go:twin", {"twin"}},
        {"go:end", {"end"}},
        {"go:email", {"email"}},
    };
    const auto goOf = [&](const std::string& part) {
        for (const auto& go : goes) {
            if (std::find(go.second.begin(), go.second.end(), part) != go.second.end()) return go.first;
        }
        return std::string();
    };
    // (A name that is neither a part nor a go would run nothing, and pass.)
    for (int i = 1; i < argc; ++i) {
        const bool isGo = std::any_of(goes.begin(), goes.end(), [&](const auto& go) { return go.first == argv[i]; });
        if (!isGo && goOf(argv[i]).empty()) {
            std::fprintf(stderr, "DirectDeviceTests: \"%s\" is no part and no go of this suite\n", argv[i]);
            return 2;
        }
    }
    const auto wanted = [&](const std::string& part) {
        const std::string go = goOf(part);
        if (go.empty()) {
            std::fprintf(stderr, "FAIL the part \"%s\" is in no go: it would run on no build machine\n", part.c_str());
            ++g_failures;
        }
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i] || go == argv[i]) return true;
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
        TestADeviceIsLinkedByComparingANumber();
        TestADeviceIsLinkedByItsQrCode();
        TestSomebodyInBetweenShowsAnotherNumber();
        TestAQrCodeIsItsDevicesAlone();
        TestANewDeviceKeepsToTheKeyItBeganWith();
        TestANewDeviceProvesTheKeyItWantsLinked();
        TestAGrantIsTheIdsOwnListWithThisDeviceOnIt();
        TestWhatIsSealedIsBound();
        TestAPassphraseIsSixWordsOfTheList();
        TestASpareKeyOpensWithItsWordsOnItsDevice();
        TestAReadMarkFromAnotherDevice();
        TestACopyHeldBackIsNeitherSentNorLost();
        TestAMessageRemembersTheListItWasWrittenBy();
        TestADeviceKnowsWithWhichEntryItCame();
        TestAGroupsEntrySignedByADevice();
        TestAMessagesPlace();
        TestTheHistoryFromAnotherDevice();
        TestAMessageForTheWay();
        TestAPageOfTheHistory();
        TestWhoIsGivenTheHistory();
    }
#if defined(_WIN32)
    std::printf("DirectDeviceTests: end-to-end part skipped on Windows\n");
#else
    // (The parts with a relay, each by its name, for running one alone.)
    const std::vector<std::string> withRelay = {"relay", "link", "own", "ask", "three", "rogue",
                                                "out", "logout", "back", "late", "spare", "state", "links", "home", "calls",
                                                "groups", "code", "largefiles", "ownlink", "history", "widerhistory", "nohistory", "oddhistory",
                                                "approval",
                                                "files", "nofiles", "catchup", "end"};
    bool anyWithRelay = false;
    for (const std::string& part : withRelay) anyWithRelay = anyWithRelay || wanted(part);
    if (anyWithRelay || wanted("twin")) {
        const fs::path base = TempDir("devices");
        UltraNet_Initialize();
        Relay relay;
        if (relay.Start(base)) {
            CHECK(UltraRtc_Initialize());
            if (wanted("relay")) {
                TestTheListBeginsAtSignIn(relay.url, base);
                TestTheIdsKeyAloneSignsNobodyIn(relay.url, base);
                TestAListBegunWithNoRelayGoesThere(relay.url, base);
                TestWhatTheRelayLacksIsHandedOver(relay.url, base);
                TestTheRelayCannotGiveAnIdADevice(relay.url, base);
                TestAStrangerIsShownNoFalseMainDevice(relay.url, base);
            }
            if (wanted("link")) TestASecondDeviceIsLinkedAndChats(relay.url, base);
            if (wanted("twin")) {
                TestAComputerThatHasTheIdIsLinked(relay.url, base);
                TestAComputerThatHasTheIdIsRecovered(relay.url, base);
            }
            if (wanted("own")) TestWhatTheOwnerWritesIsOnAllTheirDevices(relay.url, base);
            if (wanted("ask")) TestARequestReachesEveryDevice(relay.url, base);
            if (wanted("three")) TestThreeDevicesOfOneId(relay.url, base);
            if (wanted("rogue")) TestALinkedDeviceSpeaksForItsOwnerOnly(relay.url, base);
            if (wanted("out")) {
                TestADeviceIsRemovedAndCanComeBack(relay.url, base);
                TestARemovedDeviceDeletesItsChatsWhenAsked(relay.url, base);
                TestADeviceSignsItselfOutOfItsId(relay.url, base);
                TestARelayAloneMakesNoDeviceForget(relay.url, base);
            }
            if (wanted("logout")) TestADeviceIsLoggedOutFromAnother(relay.url, base);
            if (wanted("back")) TestADeviceThatIsBackMissesNothing(relay.url, base);
            if (wanted("late")) TestADeviceLinkedAMomentAgoMissesNothing(relay.url, base);
            if (wanted("spare")) {
                TestASpareKeyMakesALinkedDeviceTheMainOne(relay.url, base);
                TestASpareKeyComesFromTheMainDeviceAndGoesAtItsOwn(relay.url, base);
            }
            if (wanted("state")) TestWhatTheOwnerDoesToAChatHoldsOnAllTheirDevices(relay.url, base);
            if (wanted("links")) TestALinkIsBetweenTwoDevices(relay.url, base);
            if (wanted("home")) TestDevicesAtHome(relay.url, base);
            if (wanted("calls")) TestACallRingsOnEveryDevice(relay.url, base);
            if (wanted("groups")) TestALinkedDeviceMakesAGroupAndChangesIt(relay.url, base);
            if (wanted("code")) TestALogoutConfirmedByAnAuthenticatorsCode(relay.url, base);
            if (wanted("largefiles")) {
                TestALargeFileIsOnAllTheirDevices(relay.url, base);
                TestALargeFileOfAnEarlierMessage(relay.url, base);
            }
            if (wanted("ownlink")) TestOwnDevicesLinkThroughTheRelay(relay.url, base);
            if (wanted("history")) TestTheHistoryComesAlong(relay.url, base);
            if (wanted("widerhistory")) TestEverythingAskedForRightAfterTheLastDays(relay.url, base);
            if (wanted("nohistory")) TestNoHistoryFromADeviceLoggedOut(relay.url, base);
            if (wanted("oddhistory")) TestADeviceThatAnswersWrongly(relay.url, base);
            if (wanted("approval")) TestTheHistoryIsTheOwnersToGive(relay.url, base);
            if (wanted("files")) TestAFileFromAnotherDevice(relay.url, base);
            if (wanted("nofiles")) TestNoFileFromADeviceLoggedOut(relay.url, base);
            if (wanted("catchup")) TestCatchingUpAfterALongAbsence(relay.url, base);
            if (wanted("end")) {
                TestTheTermsAreKeptAndToldTheRelay(relay.url, base);
                TestAReportGoesToTheRelaysOperator(relay.url, base);
                TestAnIdIsDeletedOnAllItsDevices(relay.url, base);
                TestAnIdDeletedOnTheWebStaysUntilItsOwnerSaysSo(relay.url, base);
                TestAnIdItsOperatorBlockedIsToldWhy(relay.url, base);
                TestAnIdWithoutARelayIsDeletedHere(base);
            }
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
    if (wanted("email")) {      // its own relay: one that wants every address confirmed, as a real one does
        const fs::path base = TempDir("email");
        UltraNet_Initialize();
        Relay relay;
        relay.requireEmail = true;
        if (relay.Start(base)) {
            CHECK(UltraRtc_Initialize());
            TestNobodyChatsBeforeTheAddressIsConfirmed(relay.url, base);
            TestWhatWaitsGoesOnceTheAddressIsConfirmed(relay.url, base);
            TestAChangedAddressGoesBeforeWhatWaits(relay.url, base);
            TestALinkedDeviceKeepsTheIdsAddress(relay.url, base);
            TestAnUnconfirmedAddressRecoversItsId(relay.url, base);
            UltraRtc_Shutdown();
            relay.Stop();
        } else {
            const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
            std::printf("DirectDeviceTests: %s e-mail (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
            CHECK(!required);
        }
        std::error_code ec;
        fs::remove_all(base, ec);
    }
#endif
    std::printf("DirectDeviceTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
