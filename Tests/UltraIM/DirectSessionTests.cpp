// Tests/UltraIM/DirectSessionTests.cpp
// ChatCube Direct's sessions (DirectRatchet.h, DirectSessions.h,
// DirectKeys.cpp): every message has a key of its own, so whoever recorded
// what was sent and takes a device or an identity key later reads none of it;
// and nothing gets lost for that - messages out of order, both writing first,
// a record that is gone, a relay that has no prekeys or keeps them back.
// Version: 0.2.1 - a confirmation may still wait to go out when a ChatCube is closed
// Version: 0.2.0 - a session is between two devices: TestACopyIsOneDevices; nothing is sealed under the two IDs'
//                  one key (TestPrekeysKeptBack: the message waits for the keys)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"

#include "DirectSessions.h"
#include "DirectShared.h"

#include <random>

namespace {

using UltraCanvas::JSONValue;
using Opened = Sessions::Opened;

constexpr int64_t kStart = 1'800'000'000'000;
constexpr int64_t kHour = 3600 * 1000;
constexpr int64_t kDay = 24 * kHour;

// ============================================================================
// ONE SESSION
// ============================================================================

struct Side {
    Identity me;
    RatchetSession session;
};

struct Sent {
    RatchetHeader header;
    std::vector<uint8_t> key;
};

std::vector<uint8_t> BytesOf(const UltraCryptSecureBuffer& b) {
    return std::vector<uint8_t>(b.Data(), b.Data() + b.GetSize());
}

// The key every turn builds on, from the packed session (version, id, flags, root).
std::vector<uint8_t> RootOf(const RatchetSession& session) {
    const std::vector<uint8_t> packed = session.Pack();
    const std::ptrdiff_t at = 8 + 8 + 32 + 8 + 8;
    return std::vector<uint8_t>(packed.begin() + at, packed.begin() + at + 32);
}

// As it comes back from the record.
void Reload(RatchetSession& session) {
    RatchetSession back;
    CHECK(RatchetSession::Unpack(session.Pack(), back) && back.Pack() == session.Pack());
    session = std::move(back);
}

bool Next(Side& from, int64_t now, Sent& out) {
    UltraCryptSecureBuffer key;
    if (!from.session.NextKey(now, out.header, key)) return false;
    out.key = BytesOf(key);
    Reload(from.session);
    return out.key.size() == 32;
}

bool Reads(Side& to, const Sent& sent, int64_t now, std::map<std::string, std::vector<uint8_t>>& missing) {
    const auto name = [](const std::string& chain, uint32_t number) { return chain + "/" + std::to_string(number); };
    const auto passed = missing.find(name(sent.header.ratchetKey, sent.header.number));
    if (passed != missing.end()) {
        const bool same = passed->second == sent.key;
        missing.erase(passed);
        return same;
    }
    UltraCryptSecureBuffer key;
    std::vector<SkippedKey> skipped;
    if (!to.session.KeyFor(sent.header, now, key, skipped)) return false;
    for (const SkippedKey& s : skipped) missing[name(s.ratchetKey, s.number)] = BytesOf(s.key);
    Reload(to.session);
    return BytesOf(key) == sent.key;
}

// Alice begins with Bob's prekeys; both have the session then.
bool Begin(Side& alice, Side& bob, Sent& first, PrekeyBundle& bundle, PrekeySecret& secret) {
    std::string error;
    return CreateIdentity(alice.me, error) && CreateIdentity(bob.me, error) &&
           CreatePrekeys(bob.me, kStart, bundle, secret, error) && bundle.IsFrom(bob.me.signPublic) &&
           RatchetSession::Start(alice.me, bob.me.signPublic, bundle, alice.session, error) &&
           Next(alice, kStart, first) &&
           RatchetSession::Accept(bob.me, alice.me.signPublic, first.header, bundle, secret, bob.session, error) &&
           alice.session.Id() == bob.session.Id() && alice.session.Id().size() == 32;
}

void TestPrekeys() {
    Identity bob, mal;
    std::string error;
    PrekeyBundle bundle, back;
    PrekeySecret secret, secretBack;
    CHECK(CreateIdentity(bob, error) && CreateIdentity(mal, error) && CreatePrekeys(bob, kStart, bundle, secret, error));
    CHECK(PrekeyBundle::FromJson(bundle.ToJson(), back) && back.IsFrom(bob.signPublic) && !back.IsFrom(mal.signPublic));
    CHECK(PrekeySecret::Unpack(secret.Pack(), secretBack) && secretBack.Pack() == secret.Pack());
    CHECK(!PrekeySecret::Unpack({1, 2, 3}, secretBack));
    // Nothing in it can be exchanged for something else.
    PrekeyBundle other;
    PrekeySecret otherSecret;
    CHECK(CreatePrekeys(mal, kStart, other, otherSecret, error));
    back = bundle;
    back.kemKey = other.kemKey;
    CHECK(!back.IsFrom(bob.signPublic));
    back = bundle;
    back.exchangeKey = other.exchangeKey;
    CHECK(!back.IsFrom(bob.signPublic));
    back = bundle;
    ++back.createdMs;
    CHECK(!back.IsFrom(bob.signPublic));
    CHECK(!PrekeyBundle::FromJson(JSONValue::MakeObject(), back) && !PrekeyBundle::FromJson(JSONValue("x"), back));
}

void TestRatchet() {
    Side alice, bob;
    Sent first;
    PrekeyBundle bundle;
    PrekeySecret secret;
    std::map<std::string, std::vector<uint8_t>> forAlice, forBob;
    CHECK(Begin(alice, bob, first, bundle, secret));
    CHECK(alice.session.IsUnanswered() && !bob.session.IsUnanswered());
    CHECK(Reads(bob, first, kStart, forBob));

    // How it began is said with every message until there is an answer, and
    // the answer brings an ML-KEM secret of its own.
    Sent second, answer;
    CHECK(Next(alice, kStart, second) && !second.header.prekeyId.empty() && !second.header.offer.empty());
    CHECK(second.key != first.key && second.header.number == 1 && second.header.ratchetKey == first.header.ratchetKey);
    // Each turn's secret, the ML-KEM one too, is in all that follows it.
    const std::vector<uint8_t> before = RootOf(bob.session);
    CHECK(before == RootOf(alice.session));
    CHECK(Next(bob, kStart, answer) && !answer.header.answer.empty() && answer.header.prekeyId.empty());
    CHECK(RootOf(bob.session) != before && RootOf(alice.session) == before);
    CHECK(Reads(alice, answer, kStart, forAlice) && !alice.session.IsUnanswered());
    CHECK(RootOf(bob.session) == RootOf(alice.session));
    CHECK(Next(alice, kStart + kHour, second) && second.header.prekeyId.empty() && second.header.offer.empty() &&
          second.header.ratchetKey != first.header.ratchetKey && second.header.previous == 2);
    CHECK(Reads(bob, second, kStart, forBob) && forBob.size() == 1);

    // Both write as it comes; messages overtake each other, some never come.
    std::mt19937 dice(7);
    std::vector<Sent> toBob, toAlice;
    std::vector<std::vector<uint8_t>> keys;
    int read = 0, lost = 0, offers = 0;
    bool all = true;
    for (int i = 0; i < 1500; ++i) {
        const int64_t now = kStart + i * 10 * 60 * 1000;      // ten days
        const bool mine = dice() % 2 == 0;
        if (dice() % 2 == 0) {
            Sent s;
            all = all && Next(mine ? alice : bob, now, s);
            if (!s.header.offer.empty() && s.header.number == 0) ++offers;
            keys.push_back(s.key);
            (mine ? toBob : toAlice).push_back(s);
        } else {
            std::vector<Sent>& queue = mine ? toAlice : toBob;
            if (queue.empty()) continue;
            const size_t at = dice() % std::min<size_t>(queue.size(), 6);
            const Sent s = queue[at];
            queue.erase(queue.begin() + static_cast<std::ptrdiff_t>(at));
            if (dice() % 20 == 0) {
                ++lost;
                continue;
            }
            all = all && Reads(mine ? alice : bob, s, now, mine ? forAlice : forBob);
            ++read;
        }
    }
    CHECK(all && read > 500 && lost > 10);
    CHECK(offers >= 5 && offers <= 12);         // about one a day
    std::sort(keys.begin(), keys.end());
    CHECK(std::adjacent_find(keys.begin(), keys.end()) == keys.end());
}

// What does not fit moves nothing: the real message is read after it.
void TestWrongHeaders() {
    Side alice, bob;
    Sent first;
    PrekeyBundle bundle;
    PrekeySecret secret;
    std::string error;
    CHECK(Begin(alice, bob, first, bundle, secret));
    UltraCryptSecureBuffer key;
    std::vector<SkippedKey> skipped;
    const auto refused = [&](const std::function<void(RatchetHeader&)>& change) {
        RatchetSession copy;
        RatchetHeader h = first.header;
        change(h);
        return RatchetSession::Unpack(bob.session.Pack(), copy) &&
               (!copy.KeyFor(h, kStart, key, skipped) || BytesOf(key) != first.key);
    };
    CHECK(!refused([](RatchetHeader&) {}));
    CHECK(refused([](RatchetHeader& h) { h.number = RatchetSession::kMaxSkip + 1; }));
    CHECK(refused([](RatchetHeader& h) { h.number = 1; }));
    CHECK(refused([](RatchetHeader& h) { h.answer = h.ciphertext; }));
    CHECK(refused([](RatchetHeader& h) { h.ratchetKey = h.ephemeral; }));
    CHECK(refused([](RatchetHeader& h) { h.ratchetKey = "AAAA"; }));
    CHECK(refused([](RatchetHeader& h) { h.ratchetKey = Base64(std::vector<uint8_t>(32, 0)); }));

    // Another beginning is another session, or none.
    const auto accepts = [&](const RatchetHeader& h, const Identity& from, const PrekeySecret& with) {
        RatchetSession s;
        return RatchetSession::Accept(bob.me, from.signPublic, h, bundle, with, s, error) &&
               s.KeyFor(h, kStart, key, skipped) && BytesOf(key) == first.key;
    };
    Identity mal;
    CHECK(CreateIdentity(mal, error));
    CHECK(accepts(first.header, alice.me, secret) && !accepts(first.header, mal, secret));
    RatchetHeader h = first.header;
    std::vector<uint8_t> bytes = FromBase64(h.ciphertext);
    bytes[100] ^= 1;
    h.ciphertext = Base64(bytes);
    CHECK(!accepts(h, alice.me, secret));
    h = first.header;
    h.ephemeral = bundle.exchangeKey;
    CHECK(!accepts(h, alice.me, secret));

    // Someone with a quantum computer has every X25519 secret there is - the
    // identities', the prekey's - and still not the ML-KEM one: no key.
    PrekeySecret broken;
    broken.exchange = secret.exchange.Clone();
    CHECK(UltraCrypt_RandomSecureBuffer(64, broken.kemSeed));
    CHECK(!accepts(first.header, alice.me, broken));
    // Nor is the ML-KEM secret enough alone.
    CHECK(UltraCrypt_RandomSecureBuffer(32, broken.exchange));
    broken.kemSeed = secret.kemSeed.Clone();
    CHECK(!accepts(first.header, alice.me, broken));

    RatchetSession none;
    CHECK(!RatchetSession::Unpack({}, none) && !RatchetSession::Unpack(std::vector<uint8_t>(400, 9), none));
    std::vector<uint8_t> packed = bob.session.Pack();
    packed.resize(packed.size() / 2);
    CHECK(!RatchetSession::Unpack(packed, none));
}

// ============================================================================
// THE SESSIONS OF A DEVICE
// ============================================================================

// One device of one person: `me` is the device's own key - the only one a
// session sees - and `user` the person it belongs to.
struct Device {
    Identity me;
    std::string user;
    Store store;
    std::unique_ptr<Sessions> sessions = std::make_unique<Sessions>(store);
    int64_t now = kStart;
    int sent = 0;

    Device() {
        std::string error;
        Identity person;
        CHECK(CreateIdentity(me, error) && CreateIdentity(person, error) && store.Open(":memory:", "direct", error));
        user = person.userId;
    }
    // The same device of the same person, and nothing of the record.
    explicit Device(const Device& before) : user(before.user), now(before.now) {
        std::string error;
        CHECK(IdentityFromSecret(before.me.signSecret, me, error) && store.Open(":memory:", "direct", error));
    }
    // Where others' sessions with this device are kept.
    std::string Address() const { return DeviceAddress(user, DeviceIdFor(me.signPublic)); }
    // What a relay would hand out.
    JSONValue Prekeys() {
        PrekeyBundle bundle;
        std::string error;
        CHECK(sessions->OwnPrekeys(me, now, bundle, error));
        return bundle.ToJson();
    }
    bool Meet(Device& other) {
        return sessions->TakePrekeys(other.Address(), other.me.signPublic, other.Prekeys());
    }
    Envelope Write(const Device& to, const std::string& text, bool* ok = nullptr) {
        Envelope e, wire;
        std::string error;
        const bool sealed = sessions->Seal(me, user, to.me.signPublic, to.Address(), "dm",
                                           "m" + std::to_string(++sent), now, now, text, e, error);
        if (ok) *ok = sealed;
        else CHECK(sealed);
        if (sealed) CHECK(Envelope::FromJson(e.ToJson(), wire) && wire.version == 2);
        return wire;
    }
    Opened Read(const Device& from, const Envelope& e, std::string& text, bool done = true) {
        text.clear();
        const Opened opened = sessions->Open(me, user, from.me.signPublic, e, now, text);
        if (done && opened == Opened::Yes) sessions->Done(e);
        return opened;
    }
    bool Reads(const Device& from, const Envelope& e, const std::string& text) {
        std::string got;
        return Read(from, e, got) == Opened::Yes && got == text;
    }
    // Started again.
    void Restart() { sessions = std::make_unique<Sessions>(store); }
};

// A copy is one device's. Another device of the same person - the same user,
// a key of its own - reads none of it; and where a copy is from and for is
// part of what is sealed, so one that was readdressed on the way is no copy.
void TestACopyIsOneDevices() {
    Device alice, phone, laptop;
    laptop.user = phone.user;               // two devices of one person
    CHECK(alice.Meet(phone) && alice.Meet(laptop));
    const std::string phoneId = DeviceIdFor(phone.me.signPublic), laptopId = DeviceIdFor(laptop.me.signPublic);
    const Envelope forPhone = alice.Write(phone, "for the phone");
    CHECK(forPhone.from == alice.user && forPhone.fromDevice == DeviceIdFor(alice.me.signPublic));
    CHECK(forPhone.to == phone.user && forPhone.toDevice == phoneId);
    std::string text;
    // The other device of the same person: this is not its copy.
    CHECK(laptop.Read(alice, forPhone, text) == Opened::No && text.empty());
    // Readdressed to it on the way.
    Envelope moved = forPhone;
    moved.toDevice = laptopId;
    CHECK(laptop.Read(alice, moved, text) == Opened::No && phone.Read(alice, moved, text) == Opened::No);
    moved.toDevice.clear();                 // or to nobody's device, as before there were devices
    CHECK(phone.Read(alice, moved, text) == Opened::No);
    // Said to come from another device, or from another person.
    Envelope other = forPhone;
    other.fromDevice = laptopId;
    CHECK(phone.Read(alice, other, text) == Opened::No && phone.Read(laptop, other, text) == Opened::No);
    other = forPhone;
    other.from = laptop.user;
    CHECK(phone.Read(alice, other, text) == Opened::No && text.empty());
    // Untouched, the device it is for reads it.
    CHECK(phone.Reads(alice, forPhone, "for the phone"));

    // Each device has its own session: the laptop's copy is another envelope.
    const Envelope forLaptop = alice.Write(laptop, "for the laptop");
    CHECK(forLaptop.toDevice == laptopId && forLaptop.ratchet.session != forPhone.ratchet.session);
    CHECK(phone.Read(alice, forLaptop, text) == Opened::No && laptop.Reads(alice, forLaptop, "for the laptop"));
    CHECK(alice.sessions->HasSession(phone.Address()) && alice.sessions->HasSession(laptop.Address()));
    CHECK(!alice.sessions->HasSession(phone.user));

    // A key that is not the key of the device the address names seals
    // nothing, nor does an address that names no device; and one device's
    // prekeys are not taken for another's.
    Envelope e;
    std::string error;
    CHECK(!alice.sessions->Seal(alice.me, alice.user, laptop.me.signPublic, phone.Address(), "dm", "x", kStart, kStart,
                                "{}", e, error));
    CHECK(!alice.sessions->Seal(alice.me, alice.user, phone.me.signPublic, phone.user, "dm", "x", kStart, kStart, "{}",
                                e, error));
    CHECK(!alice.sessions->TakePrekeys(phone.Address(), laptop.me.signPublic, laptop.Prekeys()));
    CHECK(!alice.sessions->TakePrekeys(phone.user, phone.me.signPublic, phone.Prekeys()));

    // The two devices are sealed in with the rest of the envelope: even the
    // message's own key opens it only as it was addressed.
    const std::vector<uint8_t> bytes(32, 7);
    const UltraCryptSecureBuffer key(bytes.data(), bytes.size());
    Envelope sealed;
    sealed.version = 2;
    sealed.id = "a";
    sealed.from = alice.user;
    sealed.fromDevice = DeviceIdFor(alice.me.signPublic);
    sealed.to = phone.user;
    sealed.toDevice = phoneId;
    sealed.ratchet.session = "s";
    sealed.ratchet.ratchetKey = "k";
    CHECK(SealWith(key, "{}", sealed));
    for (std::string Envelope::*field : {&Envelope::fromDevice, &Envelope::toDevice}) {
        Envelope changed = sealed;
        changed.*field = laptopId;
        CHECK(!OpenWith(key, changed, text));
        changed.*field = std::string();
        CHECK(!OpenWith(key, changed, text));
    }
    CHECK(OpenWith(key, sealed, text) && text == "{}");
}

void TestSessionsTalk() {
    Device alice, bob;
    bool ok = true;
    alice.Write(bob, "too early", &ok);
    CHECK(!ok && !alice.sessions->HasPrekeys(bob.Address()) && !alice.sessions->KnowsSessions(bob.Address()));
    CHECK(alice.Meet(bob) && alice.sessions->HasPrekeys(bob.Address()) && !alice.sessions->HasSession(bob.Address()));
    // Someone else's keys are not taken for Bob's.
    CHECK(!alice.sessions->TakePrekeys(bob.Address(), bob.me.signPublic, alice.Prekeys()));
    CHECK(!alice.sessions->TakePrekeys(bob.Address(), alice.me.signPublic, alice.Prekeys()));

    const Envelope one = alice.Write(bob, "one"), two = alice.Write(bob, "two"), three = alice.Write(bob, "three");
    std::string text;
    // The last first; read once, and a copy of it is known for what it is.
    CHECK(bob.Reads(alice, three, "three") && bob.Read(alice, three, text) == Opened::Before && text.empty());
    // Not dealt with before the program ended: it is read once more.
    CHECK(bob.Read(alice, one, text, false) == Opened::Yes);
    bob.Restart();
    CHECK(bob.Reads(alice, one, "one") && bob.Read(alice, one, text) == Opened::Before);
    CHECK(bob.sessions->HasSession(alice.Address()) && bob.sessions->KnowsSessions(alice.Address()));
    CHECK(alice.Reads(bob, bob.Write(alice, "and back"), "and back"));
    alice.Restart();
    CHECK(bob.Reads(alice, alice.Write(bob, "again"), "again"));
    CHECK(bob.Reads(alice, two, "two"));        // from the turn before last

    // Not a byte of an envelope can be changed, and a changed one does not
    // stand in the real one's way.
    const Envelope real = alice.Write(bob, "as it was written");
    const std::vector<std::function<void(Envelope&)>> changes = {
        [](Envelope& e) { e.id = "other"; },
        [](Envelope& e) { e.conversation = "group:1"; },
        [](Envelope& e) { ++e.timestampMs; },
        [](Envelope& e) { ++e.ratchet.number; },
        [](Envelope& e) { ++e.ratchet.previous; },
        [](Envelope& e) { e.ratchet.offer = "AAAA"; },
        [](Envelope& e) { e.ratchet.answer = "AAAA"; },
        [](Envelope& e) { e.ratchet.session = std::string(32, 'a'); },
        [](Envelope& e) { e.ratchet.prekeyId = "aaaaaaaaaaaaaaaa"; },
        [](Envelope& e) { e.nonce = Base64(std::vector<uint8_t>(24, 1)); },
        [](Envelope& e) { e.ciphertext = Base64(std::vector<uint8_t>(40, 1)); },
        [](Envelope& e) { e.version = 1; },
    };
    for (const auto& change : changes) {
        Envelope e = real;
        change(e);
        CHECK(bob.Read(alice, e, text) == Opened::No && text.empty());
    }
    CHECK(bob.Reads(alice, real, "as it was written"));
    // A ChatCube from before there were sessions has one key for everything,
    // and cannot be made to take the one for the other.
    KeyRing ring;
    std::string error;
    CHECK(!ring.Open(bob.me, alice.me.signPublic, real, text, error));
    Envelope old;
    CHECK(ring.Seal(alice.me, bob.me.signPublic, bob.me.userId, "dm", "v1", kStart, "old", old, error) &&
          old.version == 1 && bob.Read(alice, old, text) == Opened::No);

    // The largest part of a file, with all a first message says, fits the relay.
    Device carol;
    CHECK(carol.Meet(alice));
    const std::string part = "{\"type\":\"chunk\",\"file\":\"" + std::string(64, 'f') +
                             "\",\"seq\":2047,\"parts\":2048,\"data\":\"" +
                             Base64(std::vector<uint8_t>(32 * 1024, 7)) + "\"}";
    CHECK(carol.Write(alice, part).ToJson().size() < 64 * 1024);
}

// Whoever kept every sealed message and then gets the whole device - its
// identity, its open record - reads nothing that was read before; and once
// both have written again, nothing of what follows.
void TestStolenDevice() {
    Device alice, bob;
    CHECK(alice.Meet(bob));
    std::vector<Envelope> toBob, toAlice;
    for (int i = 0; i < 12; ++i) {
        alice.now = bob.now = kStart + i * kHour;
        toBob.push_back(alice.Write(bob, "secret " + std::to_string(i)));
        CHECK(bob.Reads(alice, toBob.back(), "secret " + std::to_string(i)));
        if (i % 3 != 0) continue;
        toAlice.push_back(bob.Write(alice, "answer"));
        CHECK(alice.Reads(bob, toAlice.back(), "answer"));
    }
    const Envelope waiting = alice.Write(bob, "still on its way");

    // The thief works with Bob's own store: all there is on the device.
    const auto thiefReads = [](Device& device, const Identity& from, const Identity& to, const Envelope& e) {
        std::string text;
        Sessions theirs(device.store);
        if (theirs.Open(to, device.user, from.signPublic, e, device.now, text) == Opened::Yes) return true;
        // By hand, too: every session kept, every prekey, with this header.
        std::vector<uint8_t> state;
        RatchetSession session;
        UltraCryptSecureBuffer key;
        std::vector<SkippedKey> skipped;
        if (device.store.GetSession(from.userId, e.ratchet.session, state) && RatchetSession::Unpack(state, session) &&
            session.KeyFor(e.ratchet, device.now, key, skipped) && OpenWith(key, e, text))
            return true;
        StoredMessageKey kept;
        return device.store.GetMessageKey(from.userId, e.ratchet.session, e.ratchet.ratchetKey, e.ratchet.number, kept) &&
               !kept.key.empty();
    };
    for (const Envelope& e : toBob) CHECK(!thiefReads(bob, alice.me, bob.me, e));
    for (const Envelope& e : toAlice) CHECK(!thiefReads(alice, bob.me, alice.me, e));
    // Nor does the sender's device open what it sent, its own identity least.
    KeyRing ring;
    std::string text, error;
    for (const Envelope& e : toBob) {
        CHECK(!thiefReads(alice, bob.me, alice.me, e));
        CHECK(!ring.Open(bob.me, alice.me.signPublic, e, text, error));
    }

    // What the thief has in hand reads what is on its way - and stops there:
    // Bob answers with a new key, Alice with hers, and the copy is behind.
    std::vector<uint8_t> state;
    RatchetSession copy;
    CHECK(bob.store.GetSession(alice.Address(), waiting.ratchet.session, state) && RatchetSession::Unpack(state, copy));
    UltraCryptSecureBuffer key;
    std::vector<SkippedKey> skipped;
    CHECK(copy.KeyFor(waiting.ratchet, bob.now, key, skipped) && OpenWith(key, waiting, text) &&
          text == "still on its way");
    CHECK(bob.Reads(alice, waiting, "still on its way"));
    CHECK(alice.Reads(bob, bob.Write(alice, "back"), "back"));
    const Envelope after = alice.Write(bob, "closed again");
    CHECK(!copy.KeyFor(after.ratchet, bob.now, key, skipped) || !OpenWith(key, after, text));
    CHECK(bob.Reads(alice, after, "closed again"));

    // The prekeys the first message was sealed for are gone in five weeks,
    // whatever was said since.
    bob.sessions->Purge(bob.now);
    StoredPrekeys prekeys;
    CHECK(bob.store.GetPrekeys(toBob.front().ratchet.prekeyId, prekeys));
    bob.now += 8 * kDay;
    bob.Prekeys();                              // new ones
    CHECK(bob.store.GetPrekeys(toBob.front().ratchet.prekeyId, prekeys));
    bob.now += 36 * kDay;
    bob.Prekeys();
    bob.sessions->Purge(bob.now);
    CHECK(!bob.store.GetPrekeys(toBob.front().ratchet.prekeyId, prekeys));
}

void TestBothBegin() {
    for (int round = 0; round < 6; ++round) {
        Device alice, bob;
        CHECK(alice.Meet(bob) && bob.Meet(alice));
        const Envelope a1 = alice.Write(bob, "a1"), b1 = bob.Write(alice, "b1");
        CHECK(a1.ratchet.session != b1.ratchet.session);
        const Envelope a2 = alice.Write(bob, "a2");
        if (round % 2 == 0) {
            CHECK(alice.Reads(bob, b1, "b1") && bob.Reads(alice, a1, "a1") && bob.Reads(alice, a2, "a2"));
        } else {
            // Bob has read one and answers before Alice reads anything.
            CHECK(bob.Reads(alice, a1, "a1"));
            const Envelope b2 = bob.Write(alice, "b2");
            CHECK(alice.Reads(bob, b1, "b1") && alice.Reads(bob, b2, "b2") && bob.Reads(alice, a2, "a2"));
        }
        // Both go on in the same one.
        const Envelope a3 = alice.Write(bob, "a3");
        CHECK(bob.Reads(alice, a3, "a3"));
        const Envelope b3 = bob.Write(alice, "b3");
        CHECK(alice.Reads(bob, b3, "b3") && a3.ratchet.session == b3.ratchet.session);
        CHECK(alice.Write(bob, "a4").ratchet.session == a3.ratchet.session);
    }
}

// Bob's record is gone; or it is an old one, brought back from a copy.
void TestLostRecord() {
    Device alice, before;
    std::string text;
    CHECK(alice.Meet(before));
    CHECK(before.Reads(alice, alice.Write(before, "one"), "one"));
    CHECK(alice.Reads(before, before.Write(alice, "two"), "two"));

    Device bob(before);
    const Envelope unread = alice.Write(bob, "three");
    CHECK(bob.Read(alice, unread, text) == Opened::No);
    // He begins anew, once: what comes in the same moment does not begin more.
    CHECK(bob.sessions->BeginAnew(alice.Address(), bob.now) && bob.Meet(alice));
    const Envelope ask = bob.Write(alice, "resend");
    CHECK(!bob.sessions->BeginAnew(alice.Address(), bob.now + 1000));
    CHECK(alice.Reads(bob, ask, "resend"));
    alice.sessions->Use(bob.Address(), ask.ratchet.session, alice.now);
    const Envelope again = alice.Write(bob, "three");
    CHECK(again.ratchet.session == ask.ratchet.session && bob.Reads(alice, again, "three"));
    CHECK(bob.Read(alice, unread, text) == Opened::No);
    // One that never was cannot be chosen.
    alice.sessions->Use(bob.Address(), std::string(32, 'a'), alice.now);
    CHECK(alice.Write(bob, "four").ratchet.session == ask.ratchet.session);

    // The old copy: Bob writes in a place Alice has read already. She must not
    // take that for the message she knows.
    std::vector<uint8_t> state;
    CHECK(bob.store.GetSession(alice.Address(), ask.ratchet.session, state));
    CHECK(alice.Reads(bob, bob.Write(alice, "five"), "five"));
    CHECK(bob.store.PutSession(alice.Address(), ask.ratchet.session, state, bob.now, {}, nullptr));
    bob.Restart();
    const Envelope twice = bob.Write(alice, "six");
    CHECK(alice.Read(bob, twice, text) == Opened::No);
    alice.now += kHour;
    CHECK(alice.sessions->BeginAnew(bob.Address(), alice.now) && alice.Meet(bob));
    CHECK(bob.Reads(alice, alice.Write(bob, "resend"), "resend"));
    CHECK(alice.Reads(bob, bob.Write(alice, "six"), "six"));
}

void TestKeptAndPurged() {
    Device alice, bob;
    std::string text;
    CHECK(alice.Meet(bob));
    const JSONValue first = bob.Prekeys();
    CHECK(bob.Prekeys()["id"].GetString() == first["id"].GetString());
    const Envelope slow = alice.Write(bob, "slow"), quick = alice.Write(bob, "quick");
    bob.now += 8 * kDay;
    CHECK(bob.Prekeys()["id"].GetString() != first["id"].GetString());
    // Four weeks in the relay's queue, for prekeys replaced since: read.
    bob.now = kStart + 28 * kDay;
    bob.Prekeys();
    bob.sessions->Purge(bob.now);
    CHECK(bob.Reads(alice, quick, "quick"));
    bob.now += 10 * kDay;
    bob.sessions->Purge(bob.now);
    CHECK(bob.Reads(alice, slow, "slow"));
    // Its key is gone at last, and what comes later is not mistaken for more.
    const Envelope never = alice.Write(bob, "never came"), next = alice.Write(bob, "next");
    CHECK(bob.Reads(alice, next, "next"));
    bob.now += 36 * kDay;
    bob.sessions->Purge(bob.now);
    CHECK(bob.Read(alice, never, text) == Opened::No);
    CHECK(bob.Reads(alice, alice.Write(bob, "last"), "last"));
    CHECK(alice.Reads(bob, bob.Write(alice, "answered"), "answered"));

    // A session nobody writes in any more: its keys go, and a late copy of its
    // first message does not begin it once more.
    bob.now += kHour;
    CHECK(bob.sessions->BeginAnew(alice.Address(), bob.now) && bob.Meet(alice));
    const Envelope anew = bob.Write(alice, "anew");
    std::vector<uint8_t> state;
    CHECK(alice.Reads(bob, anew, "anew"));
    bob.now += 36 * kDay;
    bob.sessions->Purge(bob.now);
    CHECK(bob.store.GetSession(alice.Address(), quick.ratchet.session, state) && state.empty());
    CHECK(bob.store.GetSession(alice.Address(), anew.ratchet.session, state) && !state.empty());
    CHECK(bob.Read(alice, quick, text) == Opened::No && text.empty());
    CHECK(!bob.store.GetSession(alice.Address(), std::string(32, 'a'), state));
    CHECK(bob.Reads(alice, alice.Write(bob, "goes on"), "goes on"));

    // Copies wait for "arrived", and go out once more when they are asked for.
    OutboxEntry copy;
    copy.clientId = "w1";
    copy.recipient = "bob";
    copy.conversation = "dm";
    copy.timestampMs = kStart;
    copy.body = "{}";
    alice.store.AddOutbox(copy);
    alice.store.SettleOutbox("w1", "bob", kStart);
    CHECK(alice.store.Outbox("bob").empty() && !alice.store.SendAgain("w2", "bob") && !alice.store.SendAgain("w1", "eve"));
    for (int i = 0; i < 5; ++i) {
        CHECK(alice.store.SendAgain("w1", "bob") && alice.store.Outbox("bob").size() == 1);
        alice.store.SettleOutbox("w1", "bob", kStart);
    }
    CHECK(!alice.store.SendAgain("w1", "bob"));
    copy.clientId = "w3";
    alice.store.AddOutbox(copy);
    alice.store.SettleOutbox("w3", "bob", kStart);
    alice.store.PurgeSessions(kStart - 1, kStart - 1);
    CHECK(alice.store.SendAgain("w3", "bob"));
    alice.store.SettleOutbox("w3", "bob", kStart);
    alice.store.PurgeSessions(kStart - 1, kStart + 1);      // no message of the record: an edit, a deletion
    CHECK(!alice.store.SendAgain("w3", "bob"));
}

// How a relay from before there were prekeys answers (FastAPI's own words, or a
// web server's in front of it), and how it refuses.
void TestOlderRelay() {
    RelayResponse r;
    r.status = 404;
    CHECK(RelayLacksIt(r));
    r.body = UltraCanvas::JSON::Parse("{\"detail\":\"Not Found\"}");
    CHECK(RelayLacksIt(r));
    r.body = UltraCanvas::JSON::Parse("{\"error\":\"unknown_user\",\"error_description\":\"No such user\"}");
    CHECK(!RelayLacksIt(r));
    r.status = 405;
    CHECK(RelayLacksIt(r));
    r.status = 500;
    CHECK(!RelayLacksIt(r));
}

// ============================================================================
// END TO END
// ============================================================================

#if !defined(_WIN32)

bool Has(Person& p, const std::string& chat, const std::string& text) {
    for (const UltraIMMessage& m : History(p, chat)) {
        if (m.text == text) return true;
    }
    return false;
}

// Where a person's provider keeps its record.
fs::path HomeOf(const fs::path& base, const std::string& name) { return base / name / name; }

// The record is gone (the vault with the identity is not), and ChatCube
// started again.
bool LoseRecord(Person& p, const std::string& name, const fs::path& base) {
    std::error_code ec;
    if (!fs::remove(HomeOf(base, name) / "direct.sqlite3", ec)) return false;
    for (const char* end : {"-wal", "-shm"}) fs::remove(HomeOf(base, name) / (std::string("direct.sqlite3") + end), ec);
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / name);
    p.provider = std::make_unique<DirectProvider>(name);
    p.provider->SetTimings(Quick());
    p.events.Clear();
    return p.provider->Initialize(config, p.events.Sink()) && p.Back();
}

// Every envelope the relay ever took, kept aside: what someone who listens has.
bool Record(const fs::path& db) {
    return Sql(db, {"CREATE TABLE taped AS SELECT * FROM messages WHERE 0",
                    "CREATE TRIGGER tape AFTER INSERT ON messages BEGIN "
                    "INSERT INTO taped SELECT * FROM messages WHERE id=NEW.id; END"});
}

std::string Taped(const fs::path& db, const std::string& what) {
    return SqlText(db, "SELECT COUNT(*) AS x FROM taped WHERE " + what);
}

// Everything over the relay (nobody signs in while the other is there, but
// for a moment), so the tape has it.
void TestOverTheRelay(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    Person alice, bob;
    CHECK(alice.Join("Alice", url, base, Quick()) && bob.Join("Bob", url, base, Quick()));
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM prekeys") == "2"; }));
    CHECK(Befriend(alice, bob) && Record(db));
    bob.provider->SignOut();
    CHECK(WaitUntil([&]() { return ChatOf(alice, bob.id).presence != UltraIMPresence::Online; }));

    CHECK(Say(alice, bob.id, "one") && Say(alice, bob.id, "two"));
    CHECK(WaitUntil([&]() { return Taped(db, "recipient='" + bob.id + "'") >= "2"; }));
    CHECK(Taped(db, "envelope LIKE '%\"v\":1,%' OR envelope LIKE '%\"v\":1}%'") == "0");
    CHECK(bob.Back());
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "one") && Has(bob, alice.id, "two"); }));
    // "Arrived" came back, so Alice keeps no copy to send again.
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.deliveryStatus == UltraIMDeliveryStatus::Delivered;
    }));
    CHECK(Say(bob, alice.id, "three"));
    CHECK(WaitUntil([&]() { return Has(alice, bob.id, "three"); }));

    // Bob's record is lost - a new computer, a disk that failed - but not his
    // identity. While he is away Alice writes, and sends a file.
    bob.provider->Shutdown();
    CHECK(WaitUntil([&]() { return ChatOf(alice, bob.id).presence != UltraIMPresence::Online; }));
    CHECK(Say(alice, bob.id, "four") && Say(alice, bob.id, "five"));
    const std::vector<uint8_t> bytes = WritePattern(base / "plan.pdf", 90000, 5);
    CHECK(alice.provider->SendFile(bob.id, UltraCanvas::PathToUtf8(base / "plan.pdf"), {}));
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + bob.id + "'") >= "6"; }));
    CHECK(LoseRecord(bob, "Bob", base));
    CHECK(WaitUntil([&]() { return Has(bob, alice.id, "four") && Has(bob, alice.id, "five"); }, 30));
    CHECK(!Has(bob, alice.id, "one"));
    UltraIMEvent file;
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.attachment.isDownloaded;
    }, &file, 40));
    CHECK(ReadBytes(file.message.attachment.localPath) == bytes);
    CHECK(Say(bob, alice.id, "here again") && WaitUntil([&]() { return Has(alice, bob.id, "here again"); }));
    CHECK(Say(alice, bob.id, "good") && WaitUntil([&]() { return Has(bob, alice.id, "good"); }));
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM messages") == "0"; }));
    CHECK(Taped(db, "envelope NOT LIKE '%\"v\":2%'") == "0");

    // Both devices taken, both records open: the tape stays shut.
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    int tried = 0;
    for (Person* p : {&alice, &bob}) {
        const fs::path dir = HomeOf(base, p == &alice ? "Alice" : "Bob");
        const std::string& from = p == &alice ? bob.id : alice.id;
        Store store;
        std::string error;
        CHECK(store.Open(UltraCanvas::PathToUtf8(dir / "direct.sqlite3"), "direct", error,
                         KeyOfStore(dir, p == &alice ? "Alice" : "Bob")));
        // Everything the vault has: the ID's key, and this device's own.
        Identity me, device;
        UltraVault::DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir),
                                         {"direct.vault", std::string("com.cloverleaf.chatcube.") +
                                                              (p == &alice ? "Alice" : "Bob") + "."});
        std::string secret, deviceSecret;
        vault.Use([&](UltraVault::DeviceKeyVault& v) {
            v.Retrieve("identity", secret);
            v.Retrieve("device", deviceSecret);
        });
        const std::vector<uint8_t> key = FromBase64(secret), deviceBytes = FromBase64(deviceSecret);
        CHECK(IdentityFromSecret(UltraCryptSecureBuffer(key.data(), key.size()), me, error) && me.userId == p->id);
        CHECK(IdentityFromSecret(UltraCryptSecureBuffer(deviceBytes.data(), deviceBytes.size()), device, error));
        StoredContact other;
        CHECK(store.GetContact(from, other));
        const std::vector<uint8_t> theirKey = FromBase64(other.publicKey);
        CHECK(theirKey.size() == 32);
        // The other's devices, as this record followed their list.
        UltraCanvas::JSONParseResult parsedList;
        const DeviceListState theirs = DeviceListState::FromJson(
            UltraCanvas::JSON::Parse(store.GetSetting("devices:" + from), &parsedList));
        CHECK(parsedList.success && theirs.devices.size() == 1);
        Sessions sessions(store);
        KeyRing ring;
        const int count = std::atoi(Taped(db, "recipient='" + p->id + "'").c_str());
        for (int i = 0; i < count; ++i) {
            Envelope e;
            std::string text;
            CHECK(Envelope::FromJson(SqlText(db, "SELECT envelope AS x FROM taped WHERE recipient='" + p->id +
                                                     "' LIMIT 1 OFFSET " + std::to_string(i)), e));
            CHECK(e.toDevice == DeviceIdFor(device.signPublic) && theirs.Has(e.fromDevice));
            CHECK(sessions.Open(device, p->id, theirs.KeyOf(e.fromDevice), e, e.timestampMs, text) != Opened::Yes &&
                  text.empty());
            // Nor with the two IDs' keys, which once opened everything.
            CHECK(!ring.Open(me, theirKey, e, text, error) && text.empty());
            ++tried;
        }
        // No message still waits to go out. (Bob's confirmation of the last
        // one may: he takes it from the relay first and confirms it then, and
        // between the two the relay is empty, which is what was waited for.)
        for (const OutboxEntry& left : store.Outbox()) CHECK(left.clientId.rfind("r-", 0) == 0);
    }
    CHECK(tried >= 8);
    std::printf("  %d recorded envelopes: none opens with both devices in hand\n", tried);
}

// A relay that keeps the prekeys back: nothing leaves under any other key.
// The message waits until the keys are there, and goes in a session then.
void TestPrekeysKeptBack(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    CHECK(Sql(db, {"DELETE FROM prekeys", "CREATE TRIGGER keep_back AFTER INSERT ON prekeys BEGIN DELETE FROM prekeys; END"}));
    Person carl, dora;
    CHECK(carl.Join("Carl", url, base, Quick()) && dora.Join("Dora", url, base, Quick()));
    CHECK(Befriend(carl, dora));
    CHECK(Sql(db, {"DELETE FROM taped"}));
    dora.provider->SignOut();
    CHECK(WaitUntil([&]() { return ChatOf(carl, dora.id).presence != UltraIMPresence::Online; }));
    CHECK(Say(carl, dora.id, "first"));
    Nap(3000);
    CHECK(Taped(db, "recipient='" + dora.id + "'") == "0");
    CHECK(SqlText(db, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + dora.id + "'") == "0");
    // The relay hands them out again; she publishes hers when she signs in.
    CHECK(Sql(db, {"DROP TRIGGER keep_back"}));
    CHECK(dora.Back() && WaitUntil([&]() { return Has(dora, carl.id, "first"); }, 30));
    CHECK(Taped(db, "envelope NOT LIKE '%\"v\":2%'") == "0");
    carl.provider->Shutdown();
    dora.provider->Shutdown();
    std::printf("  prekeys kept back: the message waits, and goes in a session once they are there\n");
}

// A group: every member's copy in that member's session; one whose record is
// lost gets what waited for them.
void TestGroup(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    Person emil, fay, gus;
    CHECK(emil.Join("Emil", url, base, Quick()) && fay.Join("Fay", url, base, Quick()) &&
          gus.Join("Gus", url, base, Quick()));
    CHECK(Befriend(emil, fay) && Befriend(emil, gus));
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { emil.provider->CreateGroup("Trip", {fay.id, gus.id}, cb); },
                           group));
    CHECK(WaitUntil([&]() { return !ChatOf(gus, group.conversationId).conversationId.empty() &&
                                   !ChatOf(fay, group.conversationId).conversationId.empty(); }));
    CHECK(Sql(db, {"DELETE FROM taped"}));
    CHECK(Say(emil, group.conversationId, "who comes along?"));
    CHECK(WaitUntil([&]() { return Has(fay, group.conversationId, "who comes along?") &&
                                   Has(gus, group.conversationId, "who comes along?"); }));
    // Fay and Gus are no contacts of each other.
    CHECK(Say(fay, group.conversationId, "I do"));
    CHECK(WaitUntil([&]() { return Has(emil, group.conversationId, "I do") && Has(gus, group.conversationId, "I do"); }));

    gus.provider->Shutdown();
    CHECK(WaitUntil([&]() { return ChatOf(emil, gus.id).presence != UltraIMPresence::Online; }));
    CHECK(Say(fay, group.conversationId, "on Friday") && Say(emil, group.conversationId, "at nine"));
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + gus.id + "'") >= "2"; }));
    CHECK(LoseRecord(gus, "Gus", base));
    CHECK(WaitUntil([&]() { return Has(gus, group.conversationId, "on Friday") && Has(gus, group.conversationId, "at nine"); }, 30));
    CHECK(Taped(db, "envelope NOT LIKE '%\"v\":2%'") == "0");
    emil.provider->Shutdown();
    fay.provider->Shutdown();
    gus.provider->Shutdown();
    std::printf("  a group: a member whose record was lost reads what waited\n");
}
#endif

} // namespace

// With names, only those parts run ("units", "relay").
int main(int argc, char** argv) {
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    if (wanted("units")) {
        TestPrekeys();
        TestRatchet();
        TestWrongHeaders();
        TestSessionsTalk();
        TestACopyIsOneDevices();
        TestStolenDevice();
        TestBothBegin();
        TestLostRecord();
        TestKeptAndPurged();
        TestOlderRelay();
    }
#if defined(_WIN32)
    std::printf("DirectSessionTests: end-to-end part skipped on Windows\n");
#else
    if (wanted("relay")) {
        const fs::path base = TempDir("sessions");
        UltraNet_Initialize();
        Relay relay;
        if (relay.Start(base)) {
            CHECK(UltraRtc_Initialize());
            TestOverTheRelay(relay.url, base);
            TestPrekeysKeptBack(relay.url, base);
            TestGroup(relay.url, base);
            UltraRtc_Shutdown();
            relay.Stop();
        } else {
            // CI sets the variable: there a skip would read as a pass.
            const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
            std::printf("DirectSessionTests: %s end to end (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
            CHECK(!required);
        }
        std::error_code ec;
        fs::remove_all(base, ec);
    }
#endif
    std::printf("DirectSessionTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
