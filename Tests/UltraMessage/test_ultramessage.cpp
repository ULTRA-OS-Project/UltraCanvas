// Tests/UltraMessage/test_ultramessage.cpp
// UltraMessage Phase 1: codec and topics, schemas, an in-process broker on a
// private bus driven over the real transport by several endpoints —
// subscriptions, recorded delivery with bounce, request/reply, the journal
// and its queries, replay, lifecycle notices, the typed topic helpers.
// Version: 0.1.3 - the bus folder must be this user's alone
// Version: 0.1.2 - a bus on a path longer than a socket's address
// Version: 0.1.1 - the notification it posts is Silent: tests show nothing on screen
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_helpers.h"

#include <UltraMessage/UltraMessage.h>
#include <UltraMessage/UltraMessageEndpoint.h>
#include "UltraMessageBroker.h"   // a broker of the test's own, to stop and start again

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"
#ifndef _WIN32
#  include <sys/stat.h>
#  include <unistd.h>
#endif

using UltraCanvas::JSONValue;
using namespace std::chrono_literals;
using ultramsg_test::Connect;
using ultramsg_test::HeldDispatcher;
using ultramsg_test::Scoped;
using ultramsg_test::TestBusPath;
using ultramsg_test::WaitFor;

namespace {

JSONValue Mail(const std::string& subject, const std::string& snippet = "") {
    UltraMessage::MailMessage m;
    m.account = "test@example.org";
    m.folder = "INBOX";
    m.from = {"Ada", "ada@example.org"};
    m.subject = subject;
    m.snippet = snippet;
    return UltraMessage::MakeMailMessage(m);
}

JSONValue Chat(const std::string& conversation, const std::string& text, const std::string& sender = "Bob") {
    UltraMessage::MessagingMessage m;
    m.service = "telegram";
    m.account = "me";
    m.conversationId = conversation;
    m.conversationTitle = "Chat " + conversation;
    m.sender = {"u1", sender, ""};
    m.text = text;
    return UltraMessage::MakeMessagingMessage(m);
}

} // namespace

// ===========================================================================
// Codec and topics
// ===========================================================================

TEST(topic_validation) {
    REQUIRE(UltraMsg_IsValidTopic("mail.message"));
    REQUIRE(UltraMsg_IsValidTopic("com.example.my-app.thing_1"));
    REQUIRE(!UltraMsg_IsValidTopic(""));
    REQUIRE(!UltraMsg_IsValidTopic("Mail.Message"));
    REQUIRE(!UltraMsg_IsValidTopic("mail..message"));
    REQUIRE(!UltraMsg_IsValidTopic("mail.*"));
    REQUIRE(UltraMsg_IsValidAppId("org.ultraos.ultramail"));
    REQUIRE(UltraMsg_IsValidAppId("UltraMail"));
    REQUIRE(!UltraMsg_IsValidAppId("org ultraos"));
    REQUIRE(!UltraMsg_IsValidAppId(""));
}

TEST(topic_pattern_matching) {
    REQUIRE(UltraMsg_TopicMatches("mail.message", "mail.message"));
    REQUIRE(!UltraMsg_TopicMatches("mail.message", "mail.messages"));
    REQUIRE(UltraMsg_TopicMatches("mail.*", "mail.message"));
    REQUIRE(!UltraMsg_TopicMatches("mail.*", "mail.message.extra"));
    REQUIRE(!UltraMsg_TopicMatches("mail.*", "mail"));
    REQUIRE(UltraMsg_TopicMatches("*.message", "mail.message"));
    REQUIRE(UltraMsg_TopicMatches("*.message", "messaging.message"));
    REQUIRE(!UltraMsg_TopicMatches("*.message", "system.notification"));
    REQUIRE(UltraMsg_TopicMatches("#", "anything.at.all"));
    REQUIRE(UltraMsg_TopicMatches("app.#", "app.command.invoke"));
    REQUIRE(UltraMsg_TopicMatches("app.#", "app.open"));
    REQUIRE(!UltraMsg_TopicMatches("app.#", "app"));
    REQUIRE(!UltraMsg_TopicMatches("app.#", "mail.message"));
}

// ===========================================================================
// Schemas
// ===========================================================================

TEST(well_known_schemas_validate) {
    REQUIRE(UltraMsg_IsPersistentTopic("mail.message"));
    REQUIRE(UltraMsg_IsPersistentTopic("messaging.message"));
    REQUIRE(UltraMsg_IsPersistentTopic("system.notification"));
    REQUIRE(!UltraMsg_IsPersistentTopic("app.open.request"));
    REQUIRE(!UltraMsg_IsPersistentTopic("com.example.unknown"));

    REQUIRE(UltraMsg_Validate("mail.message", Mail("hi")).ok);
    JSONValue missing = JSONValue::MakeObject();
    missing.Set("account", "a");
    UltraMsgResult r = UltraMsg_Validate("mail.message", missing);
    REQUIRE(!r.ok);
    REQUIRE(r.code == UltraMsgResultCode::SchemaViolation);

    JSONValue wrongType = Mail("hi");
    wrongType.Set("read", "yes");
    REQUIRE(!UltraMsg_Validate("mail.message", wrongType).ok);

    // Unknown topics are unconstrained.
    REQUIRE(UltraMsg_Validate("com.example.free", JSONValue(42)).ok);
}

TEST(vendor_schema_registration) {
    UltraMsgTopicSchema schema;
    schema.topic = "com.example.test.*";
    schema.persistent = true;
    schema.fields = {{"value", "integer", true}};
    REQUIRE(UltraMsg_RegisterSchema(schema).ok);
    REQUIRE(UltraMsg_IsPersistentTopic("com.example.test.thing"));
    JSONValue good = JSONValue::MakeObject();
    good.Set("value", 3);
    REQUIRE(UltraMsg_Validate("com.example.test.thing", good).ok);
    JSONValue bad = JSONValue::MakeObject();
    bad.Set("value", "three");
    REQUIRE(!UltraMsg_Validate("com.example.test.thing", bad).ok);

    UltraMsgTopicSchema invalid;
    invalid.topic = "Not Valid";
    REQUIRE(!UltraMsg_RegisterSchema(invalid).ok);
}

// ===========================================================================
// Connecting
// ===========================================================================

TEST(connect_hosts_a_broker_and_lists_endpoints) {
    Scoped a{Connect("org.test.alpha", "Alpha")};
    Scoped b{Connect("org.test.beta", "Beta")};
    REQUIRE(UltraMsg_IsConnected(a.handle));
    REQUIRE(UltraMsg_IsConnected(b.handle));
    REQUIRE(UltraMsg_IsAvailable(TestBusPath()));

    UltraMsgBrokerInfo broker;
    REQUIRE(UltraMsg_GetBrokerInfo(a.handle, broker).ok);
    REQUIRE(broker.inProcess);
    REQUIRE_EQ(broker.busPath, TestBusPath());
    REQUIRE(broker.endpointCount >= 2);

    UltraMsgEndpointInfo self;
    REQUIRE(UltraMsg_GetEndpointInfo(a.handle, self).ok);
    REQUIRE_EQ(self.appId, std::string("org.test.alpha"));
    REQUIRE(!self.instanceId.empty());
#ifndef _WIN32
    REQUIRE(self.verified);
    REQUIRE_EQ(self.processId, static_cast<int>(ULTRAMSG_TEST_GETPID()));
#endif

    std::vector<UltraMsgEndpointInfo> endpoints;
    REQUIRE(UltraMsg_ListEndpoints(a.handle, endpoints).ok);
    bool sawAlpha = false, sawBeta = false;
    for (const auto& e : endpoints) {
        if (e.appId == "org.test.alpha") sawAlpha = true;
        if (e.appId == "org.test.beta" && e.displayName == "Beta") sawBeta = true;
    }
    REQUIRE(sawAlpha);
    REQUIRE(sawBeta);

    std::vector<std::string> instances;
    REQUIRE(UltraMsg_ResolveApp(a.handle, "org.test.beta", instances).ok);
    REQUIRE_EQ(instances.size(), static_cast<size_t>(1));
    REQUIRE(UltraMsg_ResolveApp(a.handle, "org.test.nobody", instances).ok);
    REQUIRE(instances.empty());
}

TEST(connect_rejects_bad_app_id_and_missing_broker) {
    UltraMsgConnectOptions options;
    options.appId = "not valid";
    options.busPath = TestBusPath();
    UltraMsgResult error;
    REQUIRE(UltraMsg_Connect(options, &error) == UltraMsgInvalidHandle);
    REQUIRE(error.code == UltraMsgResultCode::InvalidArgument);

    options.appId = "org.test.lonely";
#ifdef _WIN32
    options.busPath = "\\\\.\\pipe\\UltraMessageTest-nobody-" + std::to_string(ULTRAMSG_TEST_GETPID());
#else
    options.busPath = TestBusPath() + ".nobody";
#endif
    options.startBrokerIfAbsent = false;
    REQUIRE(UltraMsg_Connect(options, &error) == UltraMsgInvalidHandle);
    REQUIRE(error.code == UltraMsgResultCode::BrokerUnavailable);
    REQUIRE(!UltraMsg_IsAvailable(options.busPath));
}

// ===========================================================================
// Reconnection
// ===========================================================================

namespace {

// A bus of its own, served by a broker the test stops and starts, as the
// program that hosts the user's broker ends and another takes over.
std::string ReconnectBusPath(const char* name) {
#ifdef _WIN32
    return "\\\\.\\pipe\\UltraMessageTest-" + std::string(name) + "-" + std::to_string(ULTRAMSG_TEST_GETPID());
#else
    return TestBusPath() + "." + name;
#endif
}

std::unique_ptr<UltraMessage::Internal::Broker> StartBroker(const std::string& bus) {
    auto broker = std::make_unique<UltraMessage::Internal::Broker>();
    UltraMessage::Internal::Broker::Config config;
    config.busPath = bus;
    config.journalPath = ":memory:";
    bool inUse = false;
    if (!broker->Start(config, inUse).ok) throw ultramsg_test::Failure{"the test broker did not start on " + bus};
    return broker;
}

UltraMsgHandle ConnectTo(const std::string& bus, const std::string& appId, bool autoReconnect = true) {
    UltraMsgConnectOptions options;
    options.appId = appId;
    options.busPath = bus;
    options.startBrokerIfAbsent = false;   // the test's broker, not this process's
    options.autoReconnect = autoReconnect;
    UltraMsgResult error;
    const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
    if (handle == UltraMsgInvalidHandle) throw ultramsg_test::Failure{"connect " + appId + " failed: " + error.message};
    return handle;
}

} // namespace

// A Unix socket's address holds a path of 107 bytes on Linux, and the bus lies
// under the user's runtime folder, which can be longer. Such a bus was out of
// reach for the broker and for every endpoint ("bus path too long for a Unix
// socket"), so a second start of a single-instance application could not ask
// the running copy forward and said "already running". On Linux it is now
// reached through its folder; elsewhere the error still says why.
#ifndef _WIN32
TEST(bus_on_a_path_longer_than_a_socket_address) {
    namespace fs = std::filesystem;
    const fs::path folder = UltraCanvas::PathFromUtf8(TestBusPath()).parent_path() / std::string(120, 'r');
    const std::string bus = UltraCanvas::PathToUtf8(folder / "bus.sock");
    REQUIRE(bus.size() > static_cast<size_t>(110));
    struct Cleanup {
        fs::path folder;
        ~Cleanup() {
            std::error_code ec;
            fs::remove_all(folder, ec);
        }
    } cleanup{folder};

    UltraMsgConnectOptions lonely;
    lonely.appId = "org.test.far.lonely";
    lonely.busPath = bus;
    lonely.startBrokerIfAbsent = false;
    UltraMsgResult error;
#if defined(__linux__)
    // Nothing there yet - not even the folder: that is "no broker", as on a
    // short path, not a path that cannot be used.
    REQUIRE(UltraMsg_Connect(lonely, &error) == UltraMsgInvalidHandle);
    REQUIRE(error.code == UltraMsgResultCode::BrokerUnavailable);
    REQUIRE(error.message.find("too long") == std::string::npos);
    REQUIRE(!UltraMsg_IsAvailable(bus));

    auto broker = StartBroker(bus);
    // The socket is where it was asked for, not somewhere shorter.
    std::error_code ec;
    REQUIRE(fs::is_socket(folder / "bus.sock", ec));
    REQUIRE(UltraMsg_IsAvailable(bus));

    // What a second start does: finds the running copy and asks it.
    Scoped running{ConnectTo(bus, "org.test.far.running")};
    Scoped second{ConnectTo(bus, "org.test.far.second")};
    std::vector<std::string> instances;
    REQUIRE(UltraMsg_ResolveApp(second.handle, "org.test.far.running", instances).ok);
    REQUIRE_EQ(instances.size(), static_cast<size_t>(1));
    UltraMsgSubscribeOptions onWorker;
    onWorker.onWorkerThread = true;
    const UltraMsgHandle sub = UltraMsg_Subscribe(running.handle, "org.test.far.show",
        [&](const UltraMsgMessage& request) {
            JSONValue answer = JSONValue::MakeObject();
            answer.Set("page", request.body.Get("page").GetString());
            UltraMsg_Reply(running.handle, request, answer);
        }, onWorker);
    REQUIRE(sub != UltraMsgInvalidHandle);
    JSONValue body = JSONValue::MakeObject();
    body.Set("page", "desktop");
    UltraMsgMessage reply;
    REQUIRE(UltraMsg_Request(second.handle, instances[0], "org.test.far.show", body, 3000, reply).ok);
    REQUIRE_EQ(reply.body.Get("page").GetString(), std::string("desktop"));

    broker->Stop();
    broker.reset();
    REQUIRE(!fs::exists(folder / "bus.sock", ec));   // taken away again, by its full path
#else
    // No /proc to reach it through: the reason is said, to the caller.
    REQUIRE(UltraMsg_Connect(lonely, &error) == UltraMsgInvalidHandle);
    REQUIRE(error.message.find("too long") != std::string::npos);
#endif
}
#endif

// The bus is one user's, and so is the folder it lies in: whoever holds the
// folder decides which broker an application meets there. Without
// XDG_RUNTIME_DIR the bus lies in /tmp/ultramessage-<uid>, a name another
// account can make first - and its broker then read what this user's
// applications posted. The bus is now hosted and joined only in a folder
// that is this user's alone. (A folder of ANOTHER user's needs a second
// account, which a test does not have; the same check refuses it.) Root is
// let through - it joins a user's bus on purpose - so this runs as a user.
#ifndef _WIN32
namespace {

// Whether a broker starts on `bus`, and what it said when it did not.
bool BrokerStarts(const std::string& bus, std::string& why) {
    UltraMessage::Internal::Broker broker;
    UltraMessage::Internal::Broker::Config config;
    config.busPath = bus;
    config.journalPath = ":memory:";
    bool inUse = false;
    const UltraMsgResult started = broker.Start(config, inUse);
    why = started.message;
    if (started.ok) broker.Stop();
    return started.ok;
}

// Whether an endpoint gets as far as looking for a broker on `bus`.
bool ClientIsRefused(const std::string& bus, std::string& why) {
    UltraMsgConnectOptions options;
    options.appId = "org.test.careful";
    options.busPath = bus;
    options.startBrokerIfAbsent = false;
    UltraMsgResult error;
    const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
    if (handle != UltraMsgInvalidHandle) UltraMsg_Disconnect(handle);
    why = error.message;
    return handle == UltraMsgInvalidHandle && why.find("not this user's alone") != std::string::npos;
}

} // namespace

TEST(bus_folder_must_be_this_users_alone) {
    namespace fs = std::filesystem;
    if (::geteuid() == 0) throw ultramsg_test::Skip{"root is let through; run as a user"};
    const fs::path root = UltraCanvas::PathFromUtf8(TestBusPath()).parent_path() / "folders";
    struct Cleanup {
        fs::path root;
        ~Cleanup() {
            std::error_code ec;
            fs::remove_all(root, ec);
        }
    } cleanup{root};
    std::error_code ec;
    fs::create_directories(root, ec);
    const auto mode = [](const fs::path& p) {
        struct stat st{};
        return ::stat(p.c_str(), &st) == 0 ? static_cast<int>(st.st_mode & 0777) : -1;
    };
    std::string why;

    // A folder of this user's that others may write to: no endpoint joins a
    // bus there; the broker makes it owner-only and hosts.
    const fs::path loose = root / "loose";
    fs::create_directories(loose, ec);
    REQUIRE(::chmod(loose.c_str(), 0777) == 0);
    const std::string looseBus = UltraCanvas::PathToUtf8(loose / "bus.sock");
    REQUIRE(ClientIsRefused(looseBus, why));
    REQUIRE(why.find("others may write to it") != std::string::npos);
    REQUIRE(BrokerStarts(looseBus, why));
    REQUIRE_EQ(mode(loose), 0700);

    // A link in the folder's place - to a folder that would pass.
    const fs::path real = root / "real";
    fs::create_directories(real, ec);
    REQUIRE(::chmod(real.c_str(), 0700) == 0);
    const fs::path link = root / "link";
    fs::create_directory_symlink(real, link, ec);
    REQUIRE(!ec);
    const std::string linkBus = UltraCanvas::PathToUtf8(link / "bus.sock");
    REQUIRE(ClientIsRefused(linkBus, why));
    REQUIRE(why.find("a link or a file") != std::string::npos);
    REQUIRE(!BrokerStarts(linkBus, why));
    REQUIRE(why.find("not this user's alone") != std::string::npos);
    REQUIRE(!fs::exists(real / "bus.sock.lock", ec));   // nothing was written through it

    // A private folder in one everyone may write to, with no sticky bit:
    // anyone could take it away and put another in its place.
    const fs::path open = root / "open";
    const fs::path inside = open / "bus";
    fs::create_directories(inside, ec);
    REQUIRE(::chmod(inside.c_str(), 0700) == 0);
    REQUIRE(::chmod(open.c_str(), 0777) == 0);
    const std::string insideBus = UltraCanvas::PathToUtf8(inside / "bus.sock");
    REQUIRE(ClientIsRefused(insideBus, why));
    REQUIRE(why.find("everyone may write to the folder above it") != std::string::npos);
    REQUIRE(!BrokerStarts(insideBus, why));
    // The same folder with the sticky bit is /tmp's kind: an entry there is
    // its owner's to rename.
    REQUIRE(::chmod(open.c_str(), 01777) == 0);
    REQUIRE(BrokerStarts(insideBus, why));

    // Every folder the broker makes on the way is owner-only, not only the
    // last: the fallback place is two deep in /tmp.
    const fs::path deep = root / "made" / "ultramessage";
    REQUIRE(BrokerStarts(UltraCanvas::PathToUtf8(deep / "bus.sock"), why));
    REQUIRE_EQ(mode(deep), 0700);
    REQUIRE_EQ(mode(root / "made"), 0700);
}
#endif

TEST(endpoint_reconnects_and_keeps_its_subscriptions_when_the_broker_returns) {
    const std::string bus = ReconnectBusPath("reconnect");
    auto broker = StartBroker(bus);
    Scoped listener{ConnectTo(bus, "org.test.listener")};
    Scoped sender{ConnectTo(bus, "org.test.sender")};
    std::atomic<int> got{0};
    UltraMsgSubscribeOptions onWorker;
    onWorker.onWorkerThread = true;
    const UltraMsgHandle sub = UltraMsg_Subscribe(listener.handle, "mail.*",
                                                  [&](const UltraMsgMessage&) { ++got; }, onWorker);
    REQUIRE(sub != UltraMsgInvalidHandle);
    REQUIRE(UltraMsg_Post(sender.handle, "mail.message", Mail("Before")).ok);
    REQUIRE(WaitFor([&] { return got.load() == 1; }));

    // The broker's host ends: both endpoints lose the bus...
    broker->Stop();
    broker.reset();
    REQUIRE(WaitFor([&] { return !UltraMsg_IsConnected(listener.handle) && !UltraMsg_IsConnected(sender.handle); }));
    REQUIRE(!UltraMsg_Post(sender.handle, "mail.message", Mail("Nobody")).ok);

    // ...and are back on the next broker by themselves, the subscription with them.
    broker = StartBroker(bus);
    REQUIRE(WaitFor([&] { return UltraMsg_IsConnected(listener.handle) && UltraMsg_IsConnected(sender.handle); },
                    std::chrono::milliseconds(8000)));
    // The subscription is registered right after the handshake: post until it arrives.
    REQUIRE(WaitFor([&] {
        if (got.load() < 2) UltraMsg_Post(sender.handle, "mail.message", Mail("After"));
        return got.load() >= 2;
    }, std::chrono::milliseconds(5000)));

    // Unsubscribing after the reconnection reaches the new broker: no more.
    REQUIRE(UltraMsg_Unsubscribe(sub).ok);
    const int before = got.load();
    REQUIRE(UltraMsg_Post(sender.handle, "mail.message", Mail("Unsubscribed")).ok);
    std::this_thread::sleep_for(200ms);
    REQUIRE_EQ(got.load(), before);
}

TEST(endpoint_without_auto_reconnect_stays_off_the_bus) {
    const std::string bus = ReconnectBusPath("noreconnect");
    auto broker = StartBroker(bus);
    Scoped endpoint{ConnectTo(bus, "org.test.once", false)};
    broker->Stop();
    broker.reset();
    REQUIRE(WaitFor([&] { return !UltraMsg_IsConnected(endpoint.handle); }));
    broker = StartBroker(bus);
    std::this_thread::sleep_for(1500ms);
    REQUIRE(!UltraMsg_IsConnected(endpoint.handle));
}

// ===========================================================================
// Notices and subscriptions
// ===========================================================================

TEST(post_reaches_matching_subscribers_only) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    std::vector<UltraMsgMessage> gotMail;
    std::vector<UltraMsgMessage> gotAll;
    int ownCount = 0;
    UltraMsgResult error;
    UltraMsgHandle subMail = UltraMsg_Subscribe(a.handle, "mail.*", [&](const UltraMsgMessage& m) { gotMail.push_back(m); }, {}, &error);
    REQUIRE(subMail != UltraMsgInvalidHandle);
    UltraMsgHandle subAll = UltraMsg_Subscribe(a.handle, "#", [&](const UltraMsgMessage& m) { gotAll.push_back(m); });
    REQUIRE(subAll != UltraMsgInvalidHandle);
    // B's own subscription must not see B's own post (includeOwn is off).
    UltraMsgHandle subOwn = UltraMsg_Subscribe(b.handle, "mail.message", [&](const UltraMsgMessage&) { ++ownCount; });
    REQUIRE(subOwn != UltraMsgInvalidHandle);

    std::string id;
    REQUIRE(UltraMsg_Post(b.handle, "mail.message", Mail("Invoice"), {}, &id).ok);
    REQUIRE_EQ(id.size(), static_cast<size_t>(26));
    REQUIRE(UltraMsg_Post(b.handle, "system.notification", JSONValue::MakeObject(), {}).ok == false); // schema: appName, summary required

    JSONValue notification = JSONValue::MakeObject();
    notification.Set("appName", "Test");
    notification.Set("summary", "Hello");
    // Silent: the broker's presenter would otherwise show it on the screen of
    // whoever runs the tests (a Windows balloon; Linux has a private bus).
    UltraMsgSendOptions silent;
    silent.flags = UltraMsgFlag_Silent;
    REQUIRE(UltraMsg_Post(b.handle, "system.notification", notification, silent).ok);

    REQUIRE(WaitFor([&] { return gotMail.size() == 1 && gotAll.size() >= 2; }));
    REQUIRE_EQ(gotMail[0].envelope.id, id);
    REQUIRE_EQ(gotMail[0].envelope.topic, std::string("mail.message"));
    REQUIRE_EQ(gotMail[0].envelope.from.appId, std::string("org.test.beta"));
    REQUIRE(gotMail[0].envelope.kind == UltraMsgKind::Notice);
    REQUIRE(gotMail[0].envelope.timestampMs > 0);
    REQUIRE_EQ(gotMail[0].body.Get("subject").GetString(), std::string("Invoice"));
    std::this_thread::sleep_for(50ms);
    UltraMsg_ProcessPending();
    REQUIRE_EQ(ownCount, 0);

    REQUIRE(UltraMsg_Unsubscribe(subMail).ok);
    REQUIRE(UltraMsg_Post(b.handle, "mail.message", Mail("After unsubscribe")).ok);
    REQUIRE(WaitFor([&] { return gotAll.size() >= 3; }));
    REQUIRE_EQ(gotMail.size(), static_cast<size_t>(1));
    REQUIRE(!UltraMsg_Unsubscribe(subMail).ok);
    UltraMsg_Unsubscribe(subAll);
    UltraMsg_Unsubscribe(subOwn);
}

TEST(include_own_and_targeted_posts) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    int aCount = 0, bCount = 0;
    UltraMsgSubscribeOptions own;
    own.includeOwn = true;
    UltraMsgHandle subA = UltraMsg_Subscribe(a.handle, "com.test.ping", [&](const UltraMsgMessage&) { ++aCount; }, own);
    UltraMsgHandle subB = UltraMsg_Subscribe(b.handle, "com.test.ping", [&](const UltraMsgMessage&) { ++bCount; });
    REQUIRE(subA != UltraMsgInvalidHandle && subB != UltraMsgInvalidHandle);

    REQUIRE(UltraMsg_Post(a.handle, "com.test.ping", JSONValue::MakeObject()).ok);
    REQUIRE(WaitFor([&] { return aCount == 1 && bCount == 1; }));

    UltraMsgSendOptions toB;
    toB.to = "org.test.beta";
    REQUIRE(UltraMsg_Post(a.handle, "com.test.ping", JSONValue::MakeObject(), toB).ok);
    REQUIRE(WaitFor([&] { return bCount == 2; }));
    std::this_thread::sleep_for(50ms);
    UltraMsg_ProcessPending();
    REQUIRE_EQ(aCount, 1);
    UltraMsg_Unsubscribe(subA);
    UltraMsg_Unsubscribe(subB);
}

TEST(worker_thread_delivery_needs_no_pump) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    std::atomic<int> count{0};
    UltraMsgSubscribeOptions options;
    options.onWorkerThread = true;
    UltraMsgHandle sub = UltraMsg_Subscribe(a.handle, "com.test.worker", [&](const UltraMsgMessage&) { ++count; }, options);
    REQUIRE(sub != UltraMsgInvalidHandle);
    REQUIRE(UltraMsg_Post(b.handle, "com.test.worker", JSONValue::MakeObject()).ok);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (count.load() == 0 && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(5ms);
    REQUIRE_EQ(count.load(), 1);
    UltraMsg_Unsubscribe(sub);
}

// A delivery handed to the UI dispatcher runs later. If the subscriber
// unsubscribed (or disconnected) in between, the callback must not run: it
// usually captures an object that is gone by then. The Message Centre on the
// demo page crashed this way when it was replaced while its seeded messages
// were still queued.
TEST(unsubscribe_cancels_deliveries_already_queued) {
    HeldDispatcher ui;
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    int dropped = 0, kept = 0;
    UltraMsgHandle drop = UltraMsg_Subscribe(a.handle, "com.test.queued", [&](const UltraMsgMessage&) { ++dropped; });
    UltraMsgHandle keep = UltraMsg_Subscribe(a.handle, "com.test.queued", [&](const UltraMsgMessage&) { ++kept; });
    REQUIRE(drop != UltraMsgInvalidHandle && keep != UltraMsgInvalidHandle);

    const size_t before = ui.Count();
    REQUIRE(UltraMsg_Post(b.handle, "com.test.queued", JSONValue::MakeObject()).ok);
    REQUIRE(ui.WaitForCount(before + 2));   // one delivery per subscription, both queued
    REQUIRE(UltraMsg_Unsubscribe(drop).ok);
    ui.RunAll();
    REQUIRE_EQ(dropped, 0);
    REQUIRE_EQ(kept, 1);
    UltraMsg_Unsubscribe(keep);
}

TEST(disconnect_cancels_deliveries_already_queued) {
    HeldDispatcher ui;
    Scoped b{Connect("org.test.beta")};
    UltraMsgHandle a = Connect("org.test.alpha");
    int count = 0;
    REQUIRE(UltraMsg_Subscribe(a, "com.test.queued", [&](const UltraMsgMessage&) { ++count; }) != UltraMsgInvalidHandle);

    const size_t before = ui.Count();
    REQUIRE(UltraMsg_Post(b.handle, "com.test.queued", JSONValue::MakeObject()).ok);
    REQUIRE(ui.WaitForCount(before + 1));
    REQUIRE(UltraMsg_Disconnect(a).ok);
    ui.RunAll();
    REQUIRE_EQ(count, 0);
}

TEST(post_validates_topic_and_schema) {
    Scoped a{Connect("org.test.alpha")};
    REQUIRE(UltraMsg_Post(a.handle, "Bad Topic", JSONValue::MakeObject()).code == UltraMsgResultCode::InvalidArgument);
    REQUIRE(UltraMsg_Post(a.handle, "ultramessage.control.hello", JSONValue::MakeObject()).code == UltraMsgResultCode::InvalidArgument);
    REQUIRE(UltraMsg_Post(a.handle, "mail.message", JSONValue::MakeObject()).code == UltraMsgResultCode::SchemaViolation);
    UltraMsgSendOptions big;
    UltraMsgAttachment attachment;
    attachment.name = "big.bin";
    attachment.bytes.assign(UltraMsgMaxInlineAttachment + 1, 0);
    big.attachments.push_back(attachment);
    REQUIRE(UltraMsg_Post(a.handle, "com.test.big", JSONValue::MakeObject(), big).code == UltraMsgResultCode::TooLarge);
    REQUIRE(UltraMsg_Post(UltraMsgInvalidHandle, "com.test.x", JSONValue::MakeObject()).code == UltraMsgResultCode::NotConnected);
}

TEST(attachments_travel_inline) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    UltraMsgMessage received;
    bool got = false;
    UltraMsgHandle sub = UltraMsg_Subscribe(a.handle, "com.test.attach", [&](const UltraMsgMessage& m) { received = m; got = true; });
    UltraMsgSendOptions options;
    UltraMsgAttachment attachment;
    attachment.name = "note.txt";
    attachment.mimeType = "text/plain";
    attachment.bytes = {'h', 'e', 'l', 'l', 'o', 0, 255};
    options.attachments.push_back(attachment);
    REQUIRE(UltraMsg_Post(b.handle, "com.test.attach", JSONValue::MakeObject(), options).ok);
    REQUIRE(WaitFor([&] { return got; }));
    REQUIRE_EQ(received.attachments.size(), static_cast<size_t>(1));
    REQUIRE_EQ(received.attachments[0].name, std::string("note.txt"));
    REQUIRE(received.attachments[0].bytes == attachment.bytes);
    UltraMsg_Unsubscribe(sub);
}

// ===========================================================================
// Recorded delivery
// ===========================================================================

TEST(recorded_notice_bounces_without_subscriber) {
    Scoped a{Connect("org.test.alpha")};
    bool bounced = false;
    std::string bouncedId;
    std::string id;
    UltraMsgResult r = UltraMsg_PostRecorded(a.handle, "com.test.nobody-listens", JSONValue::MakeObject(), {},
                                             [&](const UltraMsgMessage& original) {
                                                 bounced = true;
                                                 bouncedId = original.envelope.id;
                                                 REQUIRE(original.envelope.kind == UltraMsgKind::Bounce);
                                             },
                                             &id);
    REQUIRE(r.ok);
    REQUIRE(WaitFor([&] { return bounced; }));
    REQUIRE_EQ(bouncedId, id);
}

TEST(recorded_notice_acknowledged_automatically) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    int received = 0;
    bool bounced = false;
    UltraMsgHandle sub = UltraMsg_Subscribe(b.handle, "com.test.recorded", [&](const UltraMsgMessage& m) {
        REQUIRE(m.envelope.kind == UltraMsgKind::RecordedNotice);
        ++received;
    });
    UltraMsgSendOptions options;
    options.ttlSeconds = 1;
    REQUIRE(UltraMsg_PostRecorded(a.handle, "com.test.recorded", JSONValue::MakeObject(), options,
                                  [&](const UltraMsgMessage&) { bounced = true; }).ok);
    REQUIRE(WaitFor([&] { return received == 1; }));
    // Past the ttl: no bounce, because the callback's return acknowledged it.
    REQUIRE(!WaitFor([&] { return bounced; }, 1500ms));
    UltraMsg_Unsubscribe(sub);
}

TEST(recorded_notice_bounces_when_not_acknowledged) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    int received = 0;
    bool bounced = false;
    UltraMsgSubscribeOptions manual;
    manual.manualAck = true;
    UltraMsgHandle sub = UltraMsg_Subscribe(b.handle, "com.test.recorded2", [&](const UltraMsgMessage&) { ++received; }, manual);
    UltraMsgSendOptions options;
    options.ttlSeconds = 1;
    REQUIRE(UltraMsg_PostRecorded(a.handle, "com.test.recorded2", JSONValue::MakeObject(), options,
                                  [&](const UltraMsgMessage&) { bounced = true; }).ok);
    REQUIRE(WaitFor([&] { return received == 1; }));
    REQUIRE(WaitFor([&] { return bounced; }, 3000ms));
    UltraMsg_Unsubscribe(sub);
}

TEST(recorded_notice_manual_ack_prevents_bounce) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    bool bounced = false;
    UltraMsgMessage seen;
    bool got = false;
    UltraMsgSubscribeOptions manual;
    manual.manualAck = true;
    UltraMsgHandle sub = UltraMsg_Subscribe(b.handle, "com.test.recorded3", [&](const UltraMsgMessage& m) { seen = m; got = true; }, manual);
    UltraMsgSendOptions options;
    options.ttlSeconds = 1;
    REQUIRE(UltraMsg_PostRecorded(a.handle, "com.test.recorded3", JSONValue::MakeObject(), options,
                                  [&](const UltraMsgMessage&) { bounced = true; }).ok);
    REQUIRE(WaitFor([&] { return got; }));
    REQUIRE(UltraMsg_Acknowledge(b.handle, seen).ok);
    REQUIRE(!WaitFor([&] { return bounced; }, 1500ms));
    UltraMsg_Unsubscribe(sub);
}

// ===========================================================================
// Request / reply
// ===========================================================================

TEST(request_reply_blocking_and_async) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    UltraMsgSubscribeOptions worker;
    worker.onWorkerThread = true;   // the handler replies without a pump
    UltraMsgHandle sub = UltraMsg_Subscribe(b.handle, "app.command.invoke", [&](const UltraMsgMessage& request) {
        REQUIRE(request.envelope.kind == UltraMsgKind::Request);
        JSONValue result = JSONValue::MakeObject();
        result.Set("echo", request.body.Get("verb").GetString());
        result.Set("n", request.body.Get("args").Get("n").GetInteger() * 2);
        UltraMsg_Reply(b.handle, request, result);
    }, worker);
    REQUIRE(sub != UltraMsgInvalidHandle);

    JSONValue body = JSONValue::MakeObject();
    body.Set("verb", "double");
    JSONValue args = JSONValue::MakeObject();
    args.Set("n", 21);
    body.Set("args", args);

    UltraMsgMessage reply;
    UltraMsgResult r = UltraMsg_Request(a.handle, "org.test.beta", "app.command.invoke", body, 3000, reply);
    REQUIRE(r.ok);
    REQUIRE(reply.envelope.kind == UltraMsgKind::Reply);
    REQUIRE_EQ(reply.body.Get("echo").GetString(), std::string("double"));
    REQUIRE_EQ(reply.body.Get("n").GetInteger(), static_cast<int64_t>(42));
    REQUIRE_EQ(reply.envelope.from.appId, std::string("org.test.beta"));

    bool done = false;
    UltraMsgResult asyncResult;
    UltraMsgMessage asyncReply;
    REQUIRE(UltraMsg_RequestAsync(a.handle, "org.test.beta", "app.command.invoke", body, 3000,
                                  [&](const UltraMsgResult& res, const UltraMsgMessage& m) {
                                      asyncResult = res;
                                      asyncReply = m;
                                      done = true;
                                  }).ok);
    REQUIRE(WaitFor([&] { return done; }));
    REQUIRE(asyncResult.ok);
    REQUIRE_EQ(asyncReply.body.Get("n").GetInteger(), static_cast<int64_t>(42));
    UltraMsg_Unsubscribe(sub);
}

TEST(request_errors_no_target_not_handled_timeout) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    UltraMsgMessage reply;

    UltraMsgResult r = UltraMsg_Request(a.handle, "org.test.nobody", "com.test.anything", JSONValue::MakeObject(), 2000, reply);
    REQUIRE(!r.ok);
    REQUIRE(r.code == UltraMsgResultCode::NoSuchTarget);

    r = UltraMsg_Request(a.handle, "org.test.beta", "com.test.unhandled", JSONValue::MakeObject(), 2000, reply);
    REQUIRE(!r.ok);
    REQUIRE(r.code == UltraMsgResultCode::NotHandled);

    r = UltraMsg_Request(a.handle, "*", "com.test.x", JSONValue::MakeObject(), 2000, reply);
    REQUIRE(r.code == UltraMsgResultCode::InvalidArgument);

    // A handler that never answers: the requester times out.
    UltraMsgSubscribeOptions worker;
    worker.onWorkerThread = true;
    UltraMsgHandle sub = UltraMsg_Subscribe(b.handle, "com.test.silent", [](const UltraMsgMessage&) {}, worker);
    r = UltraMsg_Request(a.handle, "org.test.beta", "com.test.silent", JSONValue::MakeObject(), 300, reply);
    REQUIRE(r.code == UltraMsgResultCode::Timeout);

    bool done = false;
    UltraMsgResult asyncResult;
    REQUIRE(UltraMsg_RequestAsync(a.handle, "org.test.beta", "com.test.silent", JSONValue::MakeObject(), 300,
                                  [&](const UltraMsgResult& res, const UltraMsgMessage&) { asyncResult = res; done = true; }).ok);
    REQUIRE(WaitFor([&] { return done; }, 3000ms));
    REQUIRE(asyncResult.code == UltraMsgResultCode::Timeout);

    // An error reply carries its code.
    UltraMsgHandle sub2 = UltraMsg_Subscribe(b.handle, "com.test.refuse", [&](const UltraMsgMessage& request) {
        UltraMsg_ReplyError(b.handle, request, "Refused", "not today");
    }, worker);
    r = UltraMsg_Request(a.handle, "org.test.beta", "com.test.refuse", JSONValue::MakeObject(), 2000, reply);
    REQUIRE(!r.ok);
    REQUIRE_EQ(r.message, std::string("not today"));
    REQUIRE_EQ(reply.body.Get("error").Get("code").GetString(), std::string("Refused"));
    UltraMsg_Unsubscribe(sub);
    UltraMsg_Unsubscribe(sub2);
}

TEST(request_to_instance_id_and_target_disconnect) {
    Scoped a{Connect("org.test.alpha")};
    UltraMsgHandle b = Connect("org.test.beta");
    UltraMsgEndpointInfo bInfo;
    REQUIRE(UltraMsg_GetEndpointInfo(b, bInfo).ok);
    UltraMsgSubscribeOptions worker;
    worker.onWorkerThread = true;
    UltraMsgHandle sub = UltraMsg_Subscribe(b, "com.test.byinstance", [&](const UltraMsgMessage& request) {
        UltraMsg_Reply(b, request, JSONValue("ok"));
    }, worker);
    UltraMsgMessage reply;
    REQUIRE(UltraMsg_Request(a.handle, bInfo.instanceId, "com.test.byinstance", JSONValue::MakeObject(), 2000, reply).ok);
    REQUIRE_EQ(reply.body.GetString(), std::string("ok"));

    // A pending request whose target leaves fails instead of hanging.
    UltraMsgHandle silent = UltraMsg_Subscribe(b, "com.test.leave", [&](const UltraMsgMessage&) {
        std::thread([b] { std::this_thread::sleep_for(100ms); UltraMsg_Disconnect(b); }).detach();
    }, worker);
    (void)silent;
    UltraMsgResult r = UltraMsg_Request(a.handle, "org.test.beta", "com.test.leave", JSONValue::MakeObject(), 3000, reply);
    REQUIRE(!r.ok);
    REQUIRE(r.code == UltraMsgResultCode::NoSuchTarget);
    (void)sub;
}

// ===========================================================================
// Journal
// ===========================================================================

TEST(permissions_are_granted_by_the_target_and_taken_back) {
    Scoped caller{Connect("org.example.editor.instance", "Editor")};
    Scoped target{Connect("org.example.painter.instance", "Painter")};
    UltraMsgEndpointInfo callerInfo;
    REQUIRE(UltraMsg_GetEndpointInfo(caller.handle, callerInfo));

    bool allowed = true;
    UltraMsgPermission asked;
    REQUIRE(UltraMsg_CheckPermission(target.handle, callerInfo.instanceId, allowed, asked));
    REQUIRE(!allowed);
    REQUIRE(asked.caller == std::string("org.example.editor"));       // the endpoint's ".instance" is not part of it
    REQUIRE(asked.callerName == std::string("Editor"));
    REQUIRE(asked.target == std::string("org.example.painter"));
#if defined(__linux__) || defined(_WIN32) || defined(__APPLE__)
    REQUIRE(asked.callerProgram.find("UltraMessageTests") != std::string::npos);
#endif

    REQUIRE(UltraMsg_GrantPermission(target.handle, callerInfo.instanceId));
    REQUIRE(UltraMsg_CheckPermission(target.handle, callerInfo.instanceId, allowed, asked));
    REQUIRE(allowed);
    // One way only, and for this caller only.
    UltraMsgEndpointInfo targetInfo;
    REQUIRE(UltraMsg_GetEndpointInfo(target.handle, targetInfo));
    REQUIRE(UltraMsg_CheckPermission(caller.handle, targetInfo.instanceId, allowed, asked));
    REQUIRE(!allowed);
    {
        Scoped other{Connect("org.example.other", "Other")};
        UltraMsgEndpointInfo otherInfo;
        REQUIRE(UltraMsg_GetEndpointInfo(other.handle, otherInfo));
        REQUIRE(UltraMsg_CheckPermission(target.handle, otherInfo.instanceId, allowed, asked));
        REQUIRE(!allowed);
        // Another endpoint of the same program is the same application.
        Scoped second{Connect("org.example.editor", "Editor")};
        UltraMsgEndpointInfo secondInfo;
        REQUIRE(UltraMsg_GetEndpointInfo(second.handle, secondInfo));
        REQUIRE(UltraMsg_CheckPermission(target.handle, secondInfo.instanceId, allowed, asked));
        REQUIRE(allowed);
    }

    std::vector<UltraMsgPermission> all;
    REQUIRE(UltraMsg_ListPermissions(caller.handle, all));
    REQUIRE(all.size() == size_t{1});
    REQUIRE(all[0].target == std::string("org.example.painter"));
    REQUIRE(all[0].callerName == std::string("Editor"));
    REQUIRE(all[0].targetName == std::string("Painter"));              // also when it does not run any more
    REQUIRE(all[0].grantedAtMs > 0);
    REQUIRE(UltraMsg_RevokePermission(caller.handle, "org.example.editor", "org.example.painter"));
    REQUIRE(UltraMsg_CheckPermission(target.handle, callerInfo.instanceId, allowed, asked));
    REQUIRE(!allowed);
    REQUIRE(UltraMsg_ListPermissions(caller.handle, all));
    REQUIRE(all.empty());

    const UltraMsgResult nobody = UltraMsg_CheckPermission(target.handle, "i-nobody", allowed, asked);
    REQUIRE(!nobody);
    REQUIRE(nobody.code == UltraMsgResultCode::NoSuchTarget);
}

TEST(journal_stores_persistent_topics_and_queries) {
    // The in-process broker and its journal live for the whole test run, so
    // this test filters everything on its own sender.
    Scoped a{Connect("org.test.journal-reader")};
    Scoped b{Connect("org.test.journal-writer")};
    std::string mailId, chatId;
    REQUIRE(UltraMsg_Post(b.handle, "mail.message", Mail("Quarterly report", "Numbers attached"), {}, &mailId).ok);
    UltraMsgSendOptions chatOptions;
    chatOptions.conversation = "telegram:journal-42";
    REQUIRE(UltraMsg_Post(b.handle, "messaging.message", Chat("journal-42", "Lunch at noon?"), chatOptions, &chatId).ok);
    REQUIRE(UltraMsg_Post(b.handle, "messaging.message", Chat("journal-42", "Or later"), chatOptions).ok);
    // Not persistent: no schema says so and no flag.
    REQUIRE(UltraMsg_Post(b.handle, "com.test.ephemeral", JSONValue::MakeObject()).ok);
    // Persistent by flag.
    UltraMsgSendOptions flagged;
    flagged.flags = UltraMsgFlag_Persistent;
    std::string flaggedId;
    REQUIRE(UltraMsg_Post(b.handle, "com.test.kept", JSONValue::MakeObject(), flagged, &flaggedId).ok);

    // The journal writes before fan-out, but the endpoint's Post returns
    // before the broker has processed it: wait until the count settles.
    UltraMsgQuery all;
    all.appId = "org.test.journal-writer";
    int64_t count = 0;
    REQUIRE(WaitFor([&] { return UltraMsg_Count(a.handle, all, count).ok && count >= 4; }));
    REQUIRE_EQ(count, static_cast<int64_t>(4));

    std::vector<UltraMsgMessage> messages;
    UltraMsgQuery mail = all;
    mail.topics = {"mail.*"};
    REQUIRE(UltraMsg_Query(a.handle, mail, messages).ok);
    REQUIRE_EQ(messages.size(), static_cast<size_t>(1));
    REQUIRE_EQ(messages[0].envelope.id, mailId);
    REQUIRE_EQ(messages[0].body.Get("subject").GetString(), std::string("Quarterly report"));
    REQUIRE(!messages[0].read);

    UltraMsgQuery text = all;
    text.textContains = "noon";
    REQUIRE(UltraMsg_Query(a.handle, text, messages).ok);
    REQUIRE_EQ(messages.size(), static_cast<size_t>(1));
    REQUIRE_EQ(messages[0].envelope.id, chatId);

    UltraMsgQuery byService = all;
    byService.service = "telegram";
    REQUIRE(UltraMsg_Count(a.handle, byService, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(2));

    UltraMsgQuery byApp;
    byApp.appId = "org.test.journal-reader";
    REQUIRE(UltraMsg_Count(a.handle, byApp, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(0));

    UltraMsgMessage one;
    REQUIRE(UltraMsg_GetMessage(a.handle, flaggedId, one).ok);
    REQUIRE_EQ(one.envelope.topic, std::string("com.test.kept"));
    REQUIRE(!UltraMsg_GetMessage(a.handle, "nope", one).ok);

    // Read state, dismissal, deletion.
    REQUIRE(UltraMsg_MarkRead(a.handle, {mailId}).ok);
    UltraMsgQuery unread = all;
    unread.unreadOnly = true;
    REQUIRE(UltraMsg_Count(a.handle, unread, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(3));
    REQUIRE(UltraMsg_MarkUnread(a.handle, {mailId}).ok);
    REQUIRE(UltraMsg_Count(a.handle, unread, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(4));

    REQUIRE(UltraMsg_Dismiss(a.handle, {chatId}).ok);
    REQUIRE(UltraMsg_Count(a.handle, all, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(3));
    UltraMsgQuery withDismissed = all;
    withDismissed.includeDismissed = true;
    REQUIRE(UltraMsg_Count(a.handle, withDismissed, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(4));

    REQUIRE(UltraMsg_Delete(a.handle, {flaggedId}).ok);
    REQUIRE(!UltraMsg_GetMessage(a.handle, flaggedId, one).ok);

    // Conversations.
    std::vector<UltraMsgConversation> conversations;
    UltraMsgQuery byConversation;
    byConversation.conversation = "telegram:journal-42";
    REQUIRE(UltraMsg_ListConversations(a.handle, byConversation, conversations).ok);
    REQUIRE_EQ(conversations.size(), static_cast<size_t>(1));
    REQUIRE_EQ(conversations[0].id, std::string("telegram:journal-42"));
    REQUIRE_EQ(conversations[0].service, std::string("telegram"));
    REQUIRE_EQ(conversations[0].title, std::string("Chat journal-42"));
    REQUIRE_EQ(conversations[0].messageCount, 1);   // one dismissed
    REQUIRE_EQ(conversations[0].unreadCount, 1);

    // Export. To a file in the temporary folder, not beside the bus: on
    // Windows the bus path is a named pipe (\\.\pipe\...), and a name
    // under it is in the pipe namespace, where no file can be made.
    std::error_code tempError;
    const std::string path = UltraCanvas::PathToUtf8(
        std::filesystem::temp_directory_path(tempError) /
        ("ultramsg-test-export-" + std::to_string(ULTRAMSG_TEST_GETPID()) + ".jsonl"));
    int64_t exported = 0;
    REQUIRE(UltraMsg_Export(a.handle, all, path, &exported).ok);
    REQUIRE_EQ(exported, static_cast<int64_t>(2));   // one dismissed, one deleted
    std::ifstream file(UltraCanvas::PathFromUtf8(path));
    int lines = 0;
    std::string line;
    while (std::getline(file, line)) if (!line.empty()) ++lines;
    REQUIRE_EQ(lines, 2);
    file.close();
    std::filesystem::remove(UltraCanvas::PathFromUtf8(path), tempError);

    REQUIRE(UltraMsg_SetRetention(a.handle, "mail.*", 30, 1000).ok);
    REQUIRE(!UltraMsg_SetRetention(a.handle, "bad pattern", 30, 1000).ok);
}

TEST(journal_replace_and_no_journal_flags) {
    Scoped a{Connect("org.test.journal-replacer")};
    std::string first;
    REQUIRE(UltraMsg_Post(a.handle, "mail.message", Mail("Draft v1"), {}, &first).ok);
    UltraMsgSendOptions replace;
    replace.flags = UltraMsgFlag_Replace;
    replace.replaces = first;
    std::string second;
    UltraMsgQuery mail;
    mail.topics = {"mail.message"};
    mail.appId = "org.test.journal-replacer";
    int64_t count = 0;
    REQUIRE(WaitFor([&] { return UltraMsg_Count(a.handle, mail, count).ok && count == 1; }));
    REQUIRE(UltraMsg_Post(a.handle, "mail.message", Mail("Draft v2"), replace, &second).ok);
    std::vector<UltraMsgMessage> messages;
    REQUIRE(WaitFor([&] {
        return UltraMsg_Query(a.handle, mail, messages).ok && messages.size() == 1 && messages[0].envelope.id == second;
    }));

    UltraMsgSendOptions skip;
    skip.flags = UltraMsgFlag_NoJournal;
    REQUIRE(UltraMsg_Post(a.handle, "mail.message", Mail("Never stored"), skip).ok);
    std::this_thread::sleep_for(100ms);
    REQUIRE(UltraMsg_Count(a.handle, mail, count).ok);
    REQUIRE_EQ(count, static_cast<int64_t>(1));
}

TEST(subscribe_with_replay_delivers_history_first) {
    Scoped a{Connect("org.test.alpha")};
    Scoped b{Connect("org.test.beta")};
    const int64_t since = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch()).count() - 60000;
    // A topic of this test's own, journaled by flag, so earlier tests' mail
    // is not replayed into it.
    UltraMsgSendOptions keep;
    keep.flags = UltraMsgFlag_Persistent;
    REQUIRE(UltraMsg_Post(b.handle, "com.test.replay", Mail("Old one"), keep).ok);
    UltraMsgQuery mine;
    mine.topics = {"com.test.replay"};
    int64_t count = 0;
    REQUIRE(WaitFor([&] { return UltraMsg_Count(a.handle, mine, count).ok && count >= 1; }));

    std::vector<std::string> subjects;
    UltraMsgSubscribeOptions options;
    options.replaySinceMs = since;
    UltraMsgHandle sub = UltraMsg_Subscribe(a.handle, "com.test.replay", [&](const UltraMsgMessage& m) {
        subjects.push_back(m.body.Get("subject").GetString());
    }, options);
    REQUIRE(sub != UltraMsgInvalidHandle);
    REQUIRE(UltraMsg_Post(b.handle, "com.test.replay", Mail("New one"), keep).ok);
    REQUIRE(WaitFor([&] { return subjects.size() >= 2; }));
    REQUIRE_EQ(subjects.front(), std::string("Old one"));
    REQUIRE_EQ(subjects.back(), std::string("New one"));
    UltraMsg_Unsubscribe(sub);
}

// ===========================================================================
// Lifecycle and disconnect
// ===========================================================================

TEST(lifecycle_notices_and_endpoint_removal) {
    Scoped a{Connect("org.test.alpha")};
    std::vector<std::string> events;
    UltraMsgHandle sub = UltraMsg_Subscribe(a.handle, "app.lifecycle.*", [&](const UltraMsgMessage& m) {
        if (m.body.Get("appId").GetString() == "org.test.gamma") events.push_back(m.envelope.topic);
    });
    UltraMsgHandle c = Connect("org.test.gamma");
    REQUIRE(WaitFor([&] { return events.size() == 1; }));
    REQUIRE_EQ(events[0], std::string("app.lifecycle.started"));
    REQUIRE(UltraMsg_Disconnect(c).ok);
    REQUIRE(WaitFor([&] { return events.size() == 2; }));
    REQUIRE_EQ(events[1], std::string("app.lifecycle.stopping"));
    REQUIRE(!UltraMsg_IsConnected(c));
    REQUIRE(!UltraMsg_Disconnect(c).ok);

    std::vector<UltraMsgEndpointInfo> endpoints;
    REQUIRE(UltraMsg_ListEndpoints(a.handle, endpoints).ok);
    for (const auto& e : endpoints) REQUIRE(e.appId != "org.test.gamma");
    UltraMsg_Unsubscribe(sub);
}

// ===========================================================================
// C++ layer and typed helpers
// ===========================================================================

TEST(cpp_endpoint_layer) {
    UltraMsgConnectOptions options;
    options.appId = "org.test.cpp";
    options.busPath = TestBusPath();
    options.journalPath = ":memory:";
    auto a = UltraMessage::Endpoint::Connect(options);
    REQUIRE(a != nullptr);
    options.appId = "org.test.cpp2";
    auto b = UltraMessage::Endpoint::Connect(options);
    REQUIRE(b != nullptr);

    int got = 0;
    UltraMsgSubscribeOptions worker;
    worker.onWorkerThread = true;
    UltraMessage::Subscription sub = b->Subscribe("com.test.cpp", [&](const UltraMsgMessage& m) {
        ++got;
        if (m.envelope.kind == UltraMsgKind::Request) b->Reply(m, JSONValue("pong"));
    }, worker);
    REQUIRE(sub.IsActive());

    REQUIRE(a->Post("com.test.cpp", JSONValue::MakeObject()).ok);
    std::future<UltraMsgMessage> future = a->Request("org.test.cpp2", "com.test.cpp", JSONValue::MakeObject(), 2s);
    REQUIRE(future.wait_for(3s) == std::future_status::ready);
    UltraMsgMessage reply = future.get();
    REQUIRE_EQ(reply.body.GetString(), std::string("pong"));

    std::future<UltraMsgMessage> failed = a->Request("org.test.nobody", "com.test.cpp", JSONValue::MakeObject(), 2s);
    REQUIRE(failed.wait_for(3s) == std::future_status::ready);
    REQUIRE_EQ(failed.get().body.Get("error").Get("code").GetString(), std::string("NoSuchTarget"));

    sub.Cancel();
    REQUIRE(!sub.IsActive());
    b.reset();
    REQUIRE(a->IsConnected());
    a->Disconnect();
    REQUIRE(!a->IsConnected());
}

TEST(typed_helpers_round_trip) {
    UltraMessage::MessagingMessage chat;
    chat.service = "signal";
    chat.account = "+4915";
    chat.conversationId = "grp1";
    chat.conversationTitle = "Family";
    chat.isGroup = true;
    chat.sender = {"u9", "Eve", "avatar.png"};
    chat.text = "Dinner?";
    chat.incoming = false;
    chat.externalId = "x1";
    chat.attachments.push_back({"pic.jpg", "image/jpeg", 1234, "/tmp/pic.jpg"});
    JSONValue body = UltraMessage::MakeMessagingMessage(chat);
    REQUIRE(UltraMsg_Validate("messaging.message", body).ok);
    UltraMessage::MessagingMessage parsed;
    REQUIRE(UltraMessage::ParseMessagingMessage(body, parsed));
    REQUIRE_EQ(parsed.service, std::string("signal"));
    REQUIRE_EQ(parsed.conversationTitle, std::string("Family"));
    REQUIRE(parsed.isGroup);
    REQUIRE_EQ(parsed.sender.name, std::string("Eve"));
    REQUIRE(!parsed.incoming);
    REQUIRE_EQ(parsed.attachments.size(), static_cast<size_t>(1));
    REQUIRE_EQ(parsed.attachments[0].size, static_cast<int64_t>(1234));
    REQUIRE_EQ(UltraMessage::ConversationKey(chat), std::string("signal:grp1"));

    UltraMessage::MailMessage mail;
    mail.account = "a@b.c";
    mail.from = {"A", "a@b.c"};
    mail.to = {{"B", "b@b.c"}, {"", "c@b.c"}};
    mail.subject = "S";
    mail.flagged = true;
    JSONValue mailBody = UltraMessage::MakeMailMessage(mail);
    REQUIRE(UltraMsg_Validate("mail.message", mailBody).ok);
    UltraMessage::MailMessage mailParsed;
    REQUIRE(UltraMessage::ParseMailMessage(mailBody, mailParsed));
    REQUIRE_EQ(mailParsed.to.size(), static_cast<size_t>(2));
    REQUIRE(mailParsed.flagged);

    UltraMessage::SystemNotification n;
    n.appName = "Signal";
    n.category = "im.received";
    n.summary = "Eve";
    n.body = "Dinner?";
    n.actions.push_back({"reply", "Reply"});
    JSONValue nBody = UltraMessage::MakeSystemNotification(n);
    REQUIRE(UltraMsg_Validate("system.notification", nBody).ok);
    UltraMessage::SystemNotification nParsed;
    REQUIRE(UltraMessage::ParseSystemNotification(nBody, nParsed));
    REQUIRE_EQ(nParsed.category, std::string("im.received"));
    REQUIRE_EQ(nParsed.actions.size(), static_cast<size_t>(1));
    REQUIRE_EQ(nParsed.urgency, std::string("normal"));
}
