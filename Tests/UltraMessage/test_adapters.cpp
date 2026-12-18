// Tests/UltraMessage/test_adapters.cpp
// UltraMessage Phase 2: the adapter registry as seen through the API, and
// the freedesktop notification adapter driven over a private D-Bus session
// (test_main.cpp starts the daemon): serving org.freedesktop.Notifications,
// the toast -> system.notification translation with its chat and mail
// mirrors, replace / close, actions signalled back, the switch, and monitor
// mode when another server owns the name. The freedesktop-presenter adapter
// against a fake desktop notification server: an application's notification
// shown, its click and close reported back, a dismissal closing it, Silent
// left off screen, and nothing forwarded where UltraMessage is the server;
// every copy saying what shows it (`displayed`). The presenters' shared half
// on every platform (what a notification says, which update shows where,
// what a click publishes, the osascript fallback's arguments), and on macOS
// the macos-presenter listed and switched.
// Version: 0.4.1 - a notification's appIcon: carried, validated and read as appIconFile
// Version: 0.4.0 - the presenters' shared half; macos-presenter
// Version: 0.3.1 - `displayed`
// Version: 0.3.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_helpers.h"

#include <UltraMessage/UltraMessage.h>
#include <UltraMessage/UltraMessageEndpoint.h>
#include "UltraMessageAdapter.h"   // the shared translation helpers (internal)
#include "UltraCanvasNotificationActivation.h"

#include <condition_variable>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using UltraCanvas::JSONValue;
using namespace std::chrono_literals;
using ultramsg_test::Connect;
using ultramsg_test::Scoped;
using ultramsg_test::WaitFor;

namespace {

constexpr const char* kAdapterName = "freedesktop-notifications";

std::vector<UltraMsgAdapterInfo> ListAdapters(UltraMsgHandle endpoint) {
    std::vector<UltraMsgAdapterInfo> adapters;
    UltraMsgResult r = UltraMsg_ListAdapters(endpoint, adapters);
    if (!r) throw ultramsg_test::Failure{"ListAdapters: " + r.message};
    return adapters;
}

const UltraMsgAdapterInfo* Find(const std::vector<UltraMsgAdapterInfo>& adapters, const std::string& name) {
    for (const auto& a : adapters)
        if (a.name == name) return &a;
    return nullptr;
}

} // namespace

TEST(adapters_unknown_name_is_not_found) {
    Scoped ep{Connect("org.test.adapters.unknown")};
    UltraMsgAdapterState state;
    UltraMsgResult r = UltraMsg_GetAdapterState(ep.handle, "no-such-adapter", state);
    REQUIRE(!r);
    REQUIRE(r.code == UltraMsgResultCode::InvalidArgument);
    r = UltraMsg_EnableAdapter(ep.handle, "no-such-adapter", true);
    REQUIRE(!r);
    REQUIRE(r.code == UltraMsgResultCode::InvalidArgument);
}

TEST(adapter_status_names_round_trip) {
    for (UltraMsgAdapterStatus s : {UltraMsgAdapterStatus::Disabled, UltraMsgAdapterStatus::Starting,
                                    UltraMsgAdapterStatus::Running, UltraMsgAdapterStatus::NeedsPermission,
                                    UltraMsgAdapterStatus::Unavailable, UltraMsgAdapterStatus::Error}) {
        UltraMsgAdapterStatus back = UltraMsgAdapterStatus::Error;
        REQUIRE(UltraMsg_AdapterStatusFromName(UltraMsg_AdapterStatusName(s), back));
        REQUIRE(back == s);
    }
    UltraMsgAdapterStatus unknown;
    REQUIRE(!UltraMsg_AdapterStatusFromName("bogus", unknown));
    REQUIRE_EQ(std::string(UltraMsg_AdapterStatusName(UltraMsgAdapterStatus::NeedsPermission)), std::string("needs-permission"));
}

TEST(adapter_app_kind_is_guessed_from_identity) {
    using UltraMessage::Internal::AppKind;
    using UltraMessage::Internal::CategoryForAppKind;
    using UltraMessage::Internal::GuessAppKind;
    REQUIRE(GuessAppKind("org.telegram.desktop", "Telegram") == AppKind::Messenger);
    REQUIRE(GuessAppKind("TelegramMessengerLLP.TelegramDesktop_t4vj0pshhgkwm!Telegram.TelegramDesktop", "Telegram Desktop") ==
            AppKind::Messenger);
    REQUIRE(GuessAppKind("", "Signal") == AppKind::Messenger);
    REQUIRE(GuessAppKind("com.microsoft.teams", "") == AppKind::Messenger);
    REQUIRE(GuessAppKind("Mozilla.Thunderbird", "Thunderbird") == AppKind::Mail);
    REQUIRE(GuessAppKind("microsoft.windowscommunicationsapps_8wekyb3d8bbwe!microsoft.windowslive.mail", "Mail") ==
            AppKind::Mail);
    REQUIRE(GuessAppKind("org.gnome.Evolution", "Evolution") == AppKind::Mail);
    REQUIRE(GuessAppKind("org.ultraos.ultramail", "UltraMail") == AppKind::Mail);
    REQUIRE(GuessAppKind("org.gnome.Calculator", "Calculator") == AppKind::Unknown);
    REQUIRE(GuessAppKind("NAVER.LINEWIN8_8ptj331gd3tyt!LINE", "LINE") == AppKind::Messenger);
    REQUIRE(GuessAppKind("", "LINE") == AppKind::Messenger);
    REQUIRE(GuessAppKind("org.example.pipeline", "Pipeline Online") == AppKind::Unknown);
    REQUIRE(GuessAppKind("", "") == AppKind::Unknown);
    REQUIRE_EQ(CategoryForAppKind(AppKind::Messenger), std::string("im.received"));
    REQUIRE_EQ(CategoryForAppKind(AppKind::Mail), std::string("email.arrived"));
    REQUIRE_EQ(CategoryForAppKind(AppKind::Unknown), std::string(""));
}

// ---- the presenters' shared half (every platform) ---------------------------

namespace {

UltraMsgMessage PostedNotification(const UltraMessage::SystemNotification& n, int processId) {
    UltraMsgMessage m;
    m.envelope.id = "01PRESENTED";
    m.envelope.topic = UltraMsgTopics::SystemNotification;
    m.envelope.from.appId = "org.test.poster";
    m.envelope.from.displayName = "Poster";
    m.envelope.from.processId = processId;
    m.body = UltraMessage::MakeSystemNotification(n);
    return m;
}

// The broker side of an adapter, recording what it publishes.
class RecordingHost final : public UltraMessage::Internal::IAdapterHost {
public:
    struct Published {
        std::string topic;
        JSONValue body;
    };
    std::string Publish(const std::string&, const std::string& topic, const JSONValue& body,
                        const UltraMsgSendOptions& = {}) override {
        published.push_back({topic, body});
        return "01PUBLISHED" + std::to_string(published.size());
    }
    void ReportState(const std::string&, const UltraMsgAdapterState&) override {}
    std::vector<Published> published;
};

std::string Text(const JSONValue& body, const char* key) {
    const JSONValue* v = body.Find(key);
    return v && v->IsString() ? v->GetString() : std::string();
}

} // namespace

TEST(presenter_content_carries_the_sender_process_only_when_verified) {
    // A packaged Windows presenter shows the toast under the poster's own
    // AppUserModelID, which it asks Windows for by process: only a process
    // the broker saw on the connection itself is named.
    using UltraMessage::Internal::PresentedContent;
    using UltraMessage::Internal::ReadPresentedContent;
    UltraMessage::SystemNotification n;
    n.appId = "org.ultraos.ultramail";
    n.summary = "New mail";
    PresentedContent c;

    UltraMsgMessage verified = PostedNotification(n, 5150);
    verified.envelope.from.verified = true;
    REQUIRE(ReadPresentedContent(verified, 4242, c));
    REQUIRE_EQ(c.senderProcessId, 5150);

    UltraMsgMessage claimed = PostedNotification(n, 5150);   // the client's word only
    claimed.envelope.from.verified = false;
    REQUIRE(ReadPresentedContent(claimed, 4242, c));
    REQUIRE_EQ(c.senderProcessId, 0);
}

TEST(presenter_content_is_read_from_the_notification) {
    using UltraMessage::Internal::PresentedContent;
    using UltraMessage::Internal::ReadPresentedContent;
    constexpr int kPresenter = 4242;
    UltraMessage::SystemNotification n;
    n.appId = "org.ultraos.ultramail";
    n.appName = "UltraMail";
    n.summary = "Ada Lovelace";
    n.body = "Are we still on for the engine review?";
    n.icon = "file:///tmp/mail%20icons/new.png";
    n.urgency = "loud";
    n.actions = {{"default", "Open"}, {"reply", "Reply"}, {"archive", ""}, {"later", "Later"}, {"spam", "Spam"}};

    PresentedContent c;
    REQUIRE(ReadPresentedContent(PostedNotification(n, kPresenter + 1), kPresenter, c));
    REQUIRE_EQ(c.notificationId, std::string("01PRESENTED"));
    REQUIRE_EQ(c.replacesId, std::string(""));
    REQUIRE_EQ(c.appId, std::string("org.ultraos.ultramail"));
    REQUIRE_EQ(c.title, std::string("Ada Lovelace"));
    REQUIRE_EQ(c.subtitle, std::string("UltraMail"));   // another process posted it
    REQUIRE_EQ(c.body, n.body);
    REQUIRE_EQ(c.iconFile, std::string("/tmp/mail icons/new.png"));
    REQUIRE_EQ(c.appIconFile, std::string(""));   // none named apart
    REQUIRE_EQ(c.urgency, std::string("normal"));
    REQUIRE(c.hasDefaultAction);
    REQUIRE_EQ(c.buttons.size(), size_t(3));
    REQUIRE_EQ(c.buttons[0].id, std::string("reply"));
    REQUIRE_EQ(c.buttons[1].label, std::string("archive"));   // no label: the id
    REQUIRE_EQ(c.buttons[2].id, std::string("later"));

    // Posted by the presenting process itself: the platform names it already.
    REQUIRE(ReadPresentedContent(PostedNotification(n, kPresenter), kPresenter, c));
    REQUIRE_EQ(c.subtitle, std::string(""));

    // An update names the notification it replaces; a theme icon is no file;
    // no summary: the application's name heads it.
    n.summary.clear();
    n.icon = "mail-unread";
    n.urgency = "critical";
    n.actions = {{"reply", "Reply"}};
    UltraMsgMessage update = PostedNotification(n, kPresenter + 1);
    update.envelope.flags = UltraMsgFlag_Replace;
    update.envelope.replaces = "01EARLIER";
    REQUIRE(ReadPresentedContent(update, kPresenter, c));
    REQUIRE_EQ(c.replacesId, std::string("01EARLIER"));
    REQUIRE_EQ(c.title, std::string("UltraMail"));
    REQUIRE_EQ(c.subtitle, std::string(""));
    REQUIRE_EQ(c.iconFile, std::string(""));
    REQUIRE_EQ(c.urgency, std::string("critical"));
    REQUIRE(!c.hasDefaultAction);
    REQUIRE_EQ(c.buttons.size(), size_t(1));

    // No application name in the body: the sender's.
    n.summary = "Ada Lovelace";
    n.appName.clear();
    REQUIRE(ReadPresentedContent(PostedNotification(n, kPresenter + 1), kPresenter, c));
    REQUIRE_EQ(c.appName, std::string("Poster"));

    UltraMsgMessage notANotification;
    notANotification.body = JSONValue(std::string("hello"));
    REQUIRE(!ReadPresentedContent(notANotification, kPresenter, c));
}

TEST(presenter_button_sets_are_keyed_stably) {
    using UltraMessage::Internal::ButtonSetKey;
    REQUIRE_EQ(ButtonSetKey({}), std::string("plain"));
    const std::string replyArchive = ButtonSetKey({{"reply", "Reply"}, {"archive", "Archive"}});
    REQUIRE(replyArchive.rfind("actions-", 0) == 0);
    REQUIRE_EQ(replyArchive.size(), std::string("actions-").size() + 16);
    REQUIRE_EQ(ButtonSetKey({{"reply", "Reply"}, {"archive", "Archive"}}), replyArchive);
    REQUIRE(ButtonSetKey({{"archive", "Archive"}, {"reply", "Reply"}}) != replyArchive);
    REQUIRE(ButtonSetKey({{"reply", "Answer"}, {"archive", "Archive"}}) != replyArchive);
    // The id and label boundary counts: "ab"+"c" is not "a"+"bc".
    REQUIRE(ButtonSetKey({{"ab", "c"}}) != ButtonSetKey({{"a", "bc"}}));
}

TEST(presenter_book_follows_updates_and_responses) {
    UltraMessage::Internal::PresentedNotifications book;
    REQUIRE_EQ(book.Show("m1", "", "m1"), std::string("m1"));
    // An update shows under the identifier of the one it replaces ...
    REQUIRE_EQ(book.Show("m2", "m1", "m2"), std::string("m1"));
    REQUIRE_EQ(book.Size(), size_t(1));
    REQUIRE_EQ(book.TakeById("m1"), std::string(""));
    // ... and the platform's answer for that identifier is about the update.
    REQUIRE_EQ(book.TakeByNative("m1"), std::string("m2"));
    REQUIRE_EQ(book.Size(), size_t(0));
    REQUIRE_EQ(book.TakeByNative("m1"), std::string(""));

    // Replacing something no longer on screen shows it anew.
    REQUIRE_EQ(book.Show("m3", "gone", "m3"), std::string("m3"));
    REQUIRE_EQ(book.TakeById("m3"), std::string("m3"));
    REQUIRE_EQ(book.TakeById("m3"), std::string(""));

    // The oldest are forgotten past the limit.
    for (int i = 0; i < 300; ++i) book.Show("n" + std::to_string(i), "", "n" + std::to_string(i));
    REQUIRE_EQ(book.Size(), size_t(256));
    REQUIRE_EQ(book.TakeById("n0"), std::string(""));
    REQUIRE_EQ(book.TakeById("n299"), std::string("n299"));
    book.Clear();
    REQUIRE_EQ(book.Size(), size_t(0));
}

TEST(presenter_responses_are_published) {
    using UltraMessage::Internal::PresenterResponse;
    using UltraMessage::Internal::PublishPresenterResponse;
    RecordingHost host;
    REQUIRE(PublishPresenterResponse(host, "test-presenter", "m1", PresenterResponse::Activated, "", true));
    REQUIRE(!PublishPresenterResponse(host, "test-presenter", "m2", PresenterResponse::Activated, "", false));
    REQUIRE(PublishPresenterResponse(host, "test-presenter", "m3", PresenterResponse::Action, "reply", false));
    REQUIRE(!PublishPresenterResponse(host, "test-presenter", "m4", PresenterResponse::Action, "", true));
    REQUIRE(PublishPresenterResponse(host, "test-presenter", "m5", PresenterResponse::Dismissed, "", true));
    REQUIRE(!PublishPresenterResponse(host, "test-presenter", "", PresenterResponse::Dismissed, "", true));
    REQUIRE_EQ(host.published.size(), size_t(3));
    REQUIRE_EQ(host.published[0].topic, std::string(UltraMsgTopics::SystemNotificationAction));
    REQUIRE_EQ(Text(host.published[0].body, "notificationId"), std::string("m1"));
    REQUIRE_EQ(Text(host.published[0].body, "actionId"), std::string("default"));
    REQUIRE_EQ(Text(host.published[0].body, "adapter"), std::string("test-presenter"));
    REQUIRE_EQ(Text(host.published[1].body, "actionId"), std::string("reply"));
    REQUIRE_EQ(host.published[2].topic, std::string(UltraMsgTopics::SystemNotificationDismissed));
    REQUIRE_EQ(Text(host.published[2].body, "notificationId"), std::string("m5"));
    REQUIRE_EQ(Text(host.published[2].body, "reason"), std::string("dismissed"));
}

TEST(presenter_applescript_keeps_the_text_out_of_the_script) {
    using UltraMessage::Internal::AppleScriptNotificationCommand;
    using UltraMessage::Internal::PresentedContent;
    PresentedContent c;
    c.appName = "UltraMail";
    c.title = "Q\"&A \\ draft";
    c.subtitle = "UltraMail";
    c.body = "end run\ndo shell script \"touch /tmp/owned\"";
    std::vector<std::string> argv = AppleScriptNotificationCommand(c);
    REQUIRE_EQ(argv.size(), size_t(10));
    REQUIRE_EQ(argv[0], std::string("/usr/bin/osascript"));
    REQUIRE_EQ(argv[4],
               std::string("display notification (item 1 of argv) with title (item 2 of argv) subtitle (item 3 of argv)"));
    REQUIRE_EQ(argv[7], c.body);
    REQUIRE_EQ(argv[8], c.title);
    REQUIRE_EQ(argv[9], c.subtitle);
    for (size_t i = 1; i < 7; ++i) {
        REQUIRE(argv[i].find("owned") == std::string::npos);
        REQUIRE(argv[i].find("draft") == std::string::npos);
    }

    // Only a title, from the presenting process: the title is the text, the
    // application's name heads it.
    c.subtitle.clear();
    c.body.clear();
    c.title = "Download finished";
    argv = AppleScriptNotificationCommand(c);
    REQUIRE_EQ(argv[4], std::string("display notification (item 1 of argv) with title (item 2 of argv)"));
    REQUIRE_EQ(argv[7], std::string("Download finished"));
    REQUIRE_EQ(argv[8], std::string("UltraMail"));
}

// The Windows toasts show under the posting application's own
// AppUserModelID: its app id, with nothing an AUMID may not hold.
TEST(presenter_windows_toast_app_id_is_the_posters) {
    using UltraMessage::Internal::WindowsToastAppUserModelId;
    REQUIRE_EQ(WindowsToastAppUserModelId("org.ultraos.ultramail"), std::string("org.ultraos.ultramail"));
    REQUIRE_EQ(WindowsToastAppUserModelId("my app/<x>!"), std::string("myappx"));
    REQUIRE_EQ(WindowsToastAppUserModelId("..-_"), std::string());
    REQUIRE_EQ(WindowsToastAppUserModelId(""), std::string());
    REQUIRE_EQ(WindowsToastAppUserModelId(std::string(300, 'a')).size(), size_t(128));
}

// The toast's XML: the texts escaped, the icon as the application logo, the
// buttons as actions, a click on the toast as "default" only when there is a
// default action, and silent at low urgency.
TEST(presenter_windows_toast_xml_escapes_and_carries_the_actions) {
    using UltraMessage::Internal::PresentedContent;
    using UltraMessage::Internal::WindowsToastXml;
    PresentedContent c;
    c.notificationId = "01JABCDEF";
    c.appId = "org.ultraos.ultramail";
    c.appName = "UltraMail";
    c.title = "New mail from <Kickstarter> & \"friends\"";
    c.body = "Everything old is new again";
    c.iconFile = "C:\\Program Files\\ULTRA OS\\media\\appicon\\UltraMail.png";
    c.launch = "account=a1&uid=42";
    c.hasDefaultAction = true;
    c.buttons = {{"archive", "Archive"}, {"reply", "Reply & send"}};
    std::string xml = WindowsToastXml(c);
    // Every activation names its action, the notification and its launch -
    // percent-encoded, then XML-escaped.
    REQUIRE(xml.find("<toast launch=\"action=default&amp;id=01JABCDEF&amp;launch=account%3Da1%26uid%3D42\">") == 0);
    REQUIRE(xml.find("<text>New mail from &lt;Kickstarter&gt; &amp; &quot;friends&quot;</text>") != std::string::npos);
    REQUIRE(xml.find("<text>Everything old is new again</text>") != std::string::npos);
    REQUIRE(xml.find("placement=\"appLogoOverride\" src=\"C:\\Program Files\\ULTRA OS\\media\\appicon\\UltraMail.png\"") !=
            std::string::npos);
    REQUIRE(xml.find("<action content=\"Archive\" arguments=\"action=archive&amp;id=01JABCDEF&amp;launch=") !=
            std::string::npos);
    REQUIRE(xml.find("<action content=\"Reply &amp; send\" arguments=\"action=reply&amp;id=01JABCDEF") !=
            std::string::npos);
    REQUIRE(xml.find("<audio") == std::string::npos);
    REQUIRE(xml.find("Kickstarter>") == std::string::npos);

    // No default action: a click on the toast still says which notification,
    // for the application's own activator, with an empty action.
    c.hasDefaultAction = false;
    c.buttons.clear();
    c.body.clear();
    c.iconFile.clear();
    c.launch.clear();
    c.urgency = "low";
    xml = WindowsToastXml(c);
    REQUIRE(xml.find("<toast launch=\"action=&amp;id=01JABCDEF\">") == 0);
    REQUIRE(xml.find("<actions>") == std::string::npos);
    REQUIRE(xml.find("<image") == std::string::npos);
    REQUIRE(xml.find("<audio silent=\"true\"/>") != std::string::npos);
}

TEST(presenter_windows_toast_arguments_name_the_response) {
    using UltraMessage::Internal::PresenterResponse;
    using UltraMessage::Internal::WindowsToastResponse;
    std::string actionId = "stale";
    REQUIRE(WindowsToastResponse("action=default&id=01J", actionId) == PresenterResponse::Activated);
    REQUIRE(actionId.empty());
    REQUIRE(WindowsToastResponse("action=&id=01J", actionId) == PresenterResponse::Activated);
    REQUIRE(WindowsToastResponse("", actionId) == PresenterResponse::Activated);
    REQUIRE(WindowsToastResponse("action=archive&id=01J&launch=x", actionId) == PresenterResponse::Action);
    REQUIRE_EQ(actionId, std::string("archive"));
}

// The format the presenter writes and an application's activator reads
// (UltraCanvasNotificationActivation.h), header-only so both share it.
TEST(notification_activation_arguments_round_trip) {
    UltraCanvas::NotificationActivation click;
    click.notificationId = "01JABCDEF";
    click.actionId = "reply";
    click.launch = "account=a&b=c d/é%&folder=INBOX";
    const std::string arguments = UltraCanvas::FormatNotificationArguments(click);
    REQUIRE(arguments.find(' ') == std::string::npos);
    const UltraCanvas::NotificationActivation back = UltraCanvas::ParseNotificationArguments(arguments);
    REQUIRE_EQ(back.notificationId, click.notificationId);
    REQUIRE_EQ(back.actionId, click.actionId);
    REQUIRE_EQ(back.launch, click.launch);

    // Arguments in no form of ours (an older toast's "default") are a click
    // on the toast itself.
    const UltraCanvas::NotificationActivation old = UltraCanvas::ParseNotificationArguments("default");
    REQUIRE_EQ(old.actionId, std::string("default"));
    REQUIRE(old.notificationId.empty());
    REQUIRE(UltraCanvas::ParseNotificationArguments("").actionId.empty());

    const auto fields = UltraCanvas::DecodeNotificationQuery("a=1&b&c=%zz&d=%41");
    REQUIRE_EQ(fields.at("a"), std::string("1"));
    REQUIRE(fields.at("b").empty());
    REQUIRE_EQ(fields.at("c"), std::string("%zz"));
    REQUIRE_EQ(fields.at("d"), std::string("A"));
}

// The activator's CLSID: the same for the same ID in every run, different for
// another, and a well-formed version 5 GUID string.
TEST(notification_activator_class_id_is_stable) {
    const std::string mail = UltraCanvas::NotificationActivatorClassId("org.ultraos.ultramail");
    REQUIRE_EQ(mail, UltraCanvas::NotificationActivatorClassId("org.ultraos.ultramail"));
    REQUIRE(mail != UltraCanvas::NotificationActivatorClassId("org.ultraos.ultrafiler"));
    REQUIRE_EQ(mail.size(), size_t(38));
    REQUIRE(mail.front() == '{' && mail.back() == '}');
    REQUIRE(mail[9] == '-' && mail[14] == '-' && mail[19] == '-' && mail[24] == '-');
    REQUIRE(mail[15] == '5');
    REQUIRE(mail[20] == '8' || mail[20] == '9' || mail[20] == 'A' || mail[20] == 'B');
    // Pinned: scripts/make_msix_layout.py derives the same CLSID for the MSIX
    // manifest's activator declaration, and scripts/check_notification_activators.py
    // pins it there too - a change to the derivation has to change both.
    REQUIRE_EQ(mail, std::string("{A8386CF6-5A41-5DB0-A2CF-3E7B3312307E}"));
    REQUIRE(UltraCanvas::IsNotificationActivationArgument("-ToastActivated"));
    REQUIRE(UltraCanvas::IsNotificationActivationArgument("-Embedding"));
    REQUIRE(!UltraCanvas::IsNotificationActivationArgument("mail.eml"));
}

// The application's own icon apart from the picture (a sender's portrait):
// carried, valid on the bus, and read as a file path for the presenters.
TEST(system_notification_carries_app_icon) {
    UltraMessage::SystemNotification n;
    n.appId = "org.ultraos.chatcube";
    n.appName = "ChatCube";
    n.summary = "serge";
    n.icon = "/home/me/.cache/chatcube/avatars/serge.jpg";
    n.appIcon = "file:///opt/ChatCube/media/appicon/Chat%20Cube.png";
    const UltraCanvas::JSONValue body = UltraMessage::MakeSystemNotification(n);
    REQUIRE(UltraMsg_Validate(UltraMsgTopics::SystemNotification, body));
    UltraMessage::SystemNotification back;
    REQUIRE(UltraMessage::ParseSystemNotification(body, back));
    REQUIRE_EQ(back.icon, n.icon);
    REQUIRE_EQ(back.appIcon, n.appIcon);

    UltraMsgMessage message;
    message.envelope.id = "01JAPPICON";
    message.body = body;
    UltraMessage::Internal::PresentedContent content;
    REQUIRE(UltraMessage::Internal::ReadPresentedContent(message, 0, content));
    REQUIRE_EQ(content.iconFile, n.icon);
    REQUIRE_EQ(content.appIconFile, std::string("/opt/ChatCube/media/appicon/Chat Cube.png"));

    // None given: none written, none read.
    n.appIcon.clear();
    const UltraCanvas::JSONValue plain = UltraMessage::MakeSystemNotification(n);
    REQUIRE(plain.Find("appIcon") == nullptr);
    REQUIRE(UltraMessage::ParseSystemNotification(plain, back));
    REQUIRE_EQ(back.appIcon, std::string(""));
}

// `launch` travels with the notification and into what a presenter shows.
TEST(system_notification_carries_launch) {
    UltraMessage::SystemNotification n;
    n.appId = "org.ultraos.ultramail";
    n.appName = "UltraMail";
    n.summary = "New mail";
    n.launch = "account=a1&uid=42";
    const UltraCanvas::JSONValue body = UltraMessage::MakeSystemNotification(n);
    REQUIRE(UltraMsg_Validate(UltraMsgTopics::SystemNotification, body));
    UltraMessage::SystemNotification back;
    REQUIRE(UltraMessage::ParseSystemNotification(body, back));
    REQUIRE_EQ(back.launch, n.launch);

    UltraMsgMessage message;
    message.envelope.id = "01JLAUNCH";
    message.body = body;
    UltraMessage::Internal::PresentedContent content;
    REQUIRE(UltraMessage::Internal::ReadPresentedContent(message, 0, content));
    REQUIRE_EQ(content.launch, n.launch);

    // None given: none written, none read.
    n.launch.clear();
    REQUIRE(UltraMessage::MakeSystemNotification(n).Find("launch") == nullptr);
}

#if defined(ULTRAMESSAGE_HAVE_MACOS_PRESENTER)
// The macos-presenter: listed, starts, and switches. A test binary is no
// application bundle, so it settles on the script fallback (or says why it
// cannot show anything); nothing is put on screen - no notification is sent.
TEST(macos_presenter_adapter_is_listed_and_starts) {
    Scoped ep{Connect("org.test.adapters.macos.presenter")};
    const auto adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, "macos-presenter");
    REQUIRE(info != nullptr);
    REQUIRE_EQ(info->platform, std::string("macos"));
    REQUIRE(info->enabled);
    UltraMsgAdapterState state;
    REQUIRE(WaitFor([&] {
        UltraMsgResult r = UltraMsg_GetAdapterState(ep.handle, "macos-presenter", state);
        return r && state.status != UltraMsgAdapterStatus::Starting;
    }, 8000ms));
    REQUIRE(!state.message.empty());
    REQUIRE(state.mode == "script" || state.mode == "none");
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "macos-presenter", false));
    REQUIRE(UltraMsg_GetAdapterState(ep.handle, "macos-presenter", state));
    REQUIRE(state.status == UltraMsgAdapterStatus::Disabled);
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "macos-presenter", true));
}
#endif

#if defined(ULTRAMESSAGE_HAVE_WINRT)
// Windows only, and only meaningful on a desktop session: the listener is
// listed, and its state is one the user can act on rather than a stall.
TEST(windows_listener_adapter_is_listed_with_an_actionable_state) {
    Scoped ep{Connect("org.test.adapters.windows")};
    const auto adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, "windows-notification-listener");
    REQUIRE(info != nullptr);
    REQUIRE_EQ(info->platform, std::string("windows"));
    REQUIRE(info->enabled);
    UltraMsgAdapterState state;
    REQUIRE(WaitFor([&] {
        UltraMsgResult r = UltraMsg_GetAdapterState(ep.handle, "windows-notification-listener", state);
        return r && state.status != UltraMsgAdapterStatus::Starting;
    }, 8000ms));
    REQUIRE(state.status == UltraMsgAdapterStatus::Running || state.status == UltraMsgAdapterStatus::NeedsPermission ||
            state.status == UltraMsgAdapterStatus::Unavailable || state.status == UltraMsgAdapterStatus::Error);
    REQUIRE(!state.message.empty());
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "windows-notification-listener", false));
    REQUIRE(UltraMsg_GetAdapterState(ep.handle, "windows-notification-listener", state));
    REQUIRE(state.status == UltraMsgAdapterStatus::Disabled);
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "windows-notification-listener", true));
}
#endif

#if defined(_WIN32)
// Every Windows build has the presenter: listed, started on its own thread
// with its hidden window, and switchable. Nothing is posted, so no toast or
// balloon appears.
TEST(windows_presenter_adapter_is_listed_and_starts) {
    Scoped ep{Connect("org.test.adapters.windows.presenter")};
    const auto adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, "windows-presenter");
    REQUIRE(info != nullptr);
    REQUIRE_EQ(info->platform, std::string("windows"));
    REQUIRE(info->enabled);
    UltraMsgAdapterState state;
    REQUIRE(WaitFor([&] {
        UltraMsgResult r = UltraMsg_GetAdapterState(ep.handle, "windows-presenter", state);
        return r && state.status != UltraMsgAdapterStatus::Starting;
    }, 8000ms));
    REQUIRE(state.status == UltraMsgAdapterStatus::Running || state.status == UltraMsgAdapterStatus::Error);
    REQUIRE(!state.message.empty());
    // Toasts on Windows 10 1903 and later in a build with C++/WinRT, balloons
    // elsewhere.
    if (state.status == UltraMsgAdapterStatus::Running)
        REQUIRE(state.mode == "toast" || state.mode == "balloon");
#if !defined(ULTRAMESSAGE_HAVE_WINRT)
    if (state.status == UltraMsgAdapterStatus::Running) REQUIRE_EQ(state.mode, std::string("balloon"));
#endif
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "windows-presenter", false));
    REQUIRE(UltraMsg_GetAdapterState(ep.handle, "windows-presenter", state));
    REQUIRE(state.status == UltraMsgAdapterStatus::Disabled);
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, "windows-presenter", true));
}
#endif

#if defined(ULTRAMESSAGE_HAVE_GIO) && defined(__linux__)

#include <gio/gio.h>

namespace {

constexpr const char* kBusName = "org.freedesktop.Notifications";
constexpr const char* kObjectPath = "/org/freedesktop/Notifications";
constexpr const char* kInterface = "org.freedesktop.Notifications";

void RequireTestBus() {
    const char* flag = std::getenv("ULTRAMSG_TEST_DBUS");
    if (!flag || std::string(flag) != "1") throw ultramsg_test::Skip{"no private dbus-daemon"};
}

struct SignalRecord {
    std::string member;
    guint32 id = 0;
    guint32 reason = 0;
    std::string actionKey;
};

// A desktop application, as far as the bus is concerned: its own connection
// to the private session bus, with signal delivery on a context the test
// pumps.
class BusClient {
public:
    BusClient() {
        const char* address = std::getenv("DBUS_SESSION_BUS_ADDRESS");
        if (!address) throw ultramsg_test::Skip{"no DBUS_SESSION_BUS_ADDRESS"};
        context_ = g_main_context_new();
        g_main_context_push_thread_default(context_);
        GError* error = nullptr;
        connection_ = g_dbus_connection_new_for_address_sync(
            address,
            static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                              G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
            nullptr, nullptr, &error);
        if (!connection_) {
            std::string message = error ? error->message : "unknown";
            if (error) g_error_free(error);
            g_main_context_pop_thread_default(context_);
            g_main_context_unref(context_);
            throw ultramsg_test::Failure{"bus client connect failed: " + message};
        }
        subscription_ = g_dbus_connection_signal_subscribe(connection_, nullptr, kInterface, nullptr, kObjectPath,
                                                           nullptr, G_DBUS_SIGNAL_FLAGS_NONE, &OnSignal, this,
                                                           nullptr);
        g_main_context_pop_thread_default(context_);
    }

    ~BusClient() {
        if (connection_) {
            g_dbus_connection_signal_unsubscribe(connection_, subscription_);
            g_dbus_connection_close_sync(connection_, nullptr, nullptr);
            g_object_unref(connection_);
        }
        if (context_) g_main_context_unref(context_);
    }

    void Pump() {
        g_main_context_push_thread_default(context_);
        while (g_main_context_iteration(context_, FALSE)) {}
        g_main_context_pop_thread_default(context_);
    }

    // Notify() as a desktop application sends it. Returns the assigned id,
    // 0 on error (`error` then holds the reason).
    guint32 Notify(const std::string& appName, guint32 replacesId, const std::string& summary,
                   const std::string& body, const std::vector<std::string>& actions,
                   const std::string& category, const std::string& desktopEntry, int urgency,
                   std::string* error = nullptr) {
        GVariantBuilder actionsBuilder;
        g_variant_builder_init(&actionsBuilder, G_VARIANT_TYPE("as"));
        for (const auto& a : actions) g_variant_builder_add(&actionsBuilder, "s", a.c_str());
        GVariantBuilder hints;
        g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
        if (!category.empty()) g_variant_builder_add(&hints, "{sv}", "category", g_variant_new_string(category.c_str()));
        if (!desktopEntry.empty())
            g_variant_builder_add(&hints, "{sv}", "desktop-entry", g_variant_new_string(desktopEntry.c_str()));
        g_variant_builder_add(&hints, "{sv}", "urgency", g_variant_new_byte(static_cast<guchar>(urgency)));
        g_variant_builder_add(&hints, "{sv}", "sender-pid", g_variant_new_int64(4242));
        GVariant* parameters = g_variant_new("(susssasa{sv}i)", appName.c_str(), replacesId, "dialog-information",
                                             summary.c_str(), body.c_str(), &actionsBuilder, &hints, -1);
        GError* gerror = nullptr;
        GVariant* reply = g_dbus_connection_call_sync(connection_, kBusName, kObjectPath, kInterface, "Notify",
                                                      parameters, G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE,
                                                      3000, nullptr, &gerror);
        if (!reply) {
            if (error) *error = gerror ? gerror->message : "unknown";
            if (gerror) g_error_free(gerror);
            return 0;
        }
        guint32 id = 0;
        g_variant_get(reply, "(u)", &id);
        g_variant_unref(reply);
        return id;
    }

    // Notify() without waiting for anybody to answer: what a monitor sees.
    void NotifyNoReply(const std::string& appName, const std::string& summary, const std::string& body) {
        GVariantBuilder actionsBuilder;
        g_variant_builder_init(&actionsBuilder, G_VARIANT_TYPE("as"));
        GVariantBuilder hints;
        g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
        GVariant* parameters = g_variant_new("(susssasa{sv}i)", appName.c_str(), 0u, "", summary.c_str(),
                                             body.c_str(), &actionsBuilder, &hints, -1);
        GDBusMessage* message = g_dbus_message_new_method_call(kBusName, kObjectPath, kInterface, "Notify");
        g_dbus_message_set_body(message, parameters);
        g_dbus_message_set_flags(message, G_DBUS_MESSAGE_FLAGS_NO_REPLY_EXPECTED);
        g_dbus_connection_send_message(connection_, message, G_DBUS_SEND_MESSAGE_FLAGS_NONE, nullptr, nullptr);
        g_object_unref(message);
        g_dbus_connection_flush_sync(connection_, nullptr, nullptr);
    }

    bool CloseNotification(guint32 id) {
        GVariant* reply = g_dbus_connection_call_sync(connection_, kBusName, kObjectPath, kInterface,
                                                      "CloseNotification", g_variant_new("(u)", id), nullptr,
                                                      G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, nullptr);
        if (!reply) return false;
        g_variant_unref(reply);
        return true;
    }

    std::string ServerName() {
        GVariant* reply = g_dbus_connection_call_sync(connection_, kBusName, kObjectPath, kInterface,
                                                      "GetServerInformation", nullptr, G_VARIANT_TYPE("(ssss)"),
                                                      G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, nullptr);
        if (!reply) return "";
        const gchar* name = nullptr;
        g_variant_get(reply, "(&s&s&s&s)", &name, nullptr, nullptr, nullptr);
        std::string result = name ? name : "";
        g_variant_unref(reply);
        return result;
    }

    // RequestName / ReleaseName straight at the daemon, synchronously.
    bool OwnName() {
        GVariant* reply = g_dbus_connection_call_sync(connection_, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                      "org.freedesktop.DBus", "RequestName",
                                                      g_variant_new("(su)", kBusName, 0u), G_VARIANT_TYPE("(u)"),
                                                      G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, nullptr);
        if (!reply) return false;
        guint32 code = 0;
        g_variant_get(reply, "(u)", &code);
        g_variant_unref(reply);
        return code == 1;   // DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER
    }

    void ReleaseName() {
        GVariant* reply = g_dbus_connection_call_sync(connection_, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                      "org.freedesktop.DBus", "ReleaseName",
                                                      g_variant_new("(s)", kBusName), G_VARIANT_TYPE("(u)"),
                                                      G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, nullptr);
        if (reply) g_variant_unref(reply);
    }

    std::vector<SignalRecord> Signals() {
        Pump();
        std::lock_guard<std::mutex> lock(mutex_);
        return signals_;
    }

    bool WaitForSignal(const std::string& member, guint32 id, SignalRecord* out = nullptr) {
        return WaitFor([&] {
            for (const auto& s : Signals())
                if (s.member == member && s.id == id) {
                    if (out) *out = s;
                    return true;
                }
            return false;
        });
    }

private:
    static void OnSignal(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* signalName,
                         GVariant* parameters, gpointer userData) {
        auto* self = static_cast<BusClient*>(userData);
        SignalRecord record;
        record.member = signalName ? signalName : "";
        if (record.member == "ActionInvoked") {
            const gchar* key = nullptr;
            g_variant_get(parameters, "(u&s)", &record.id, &key);
            record.actionKey = key ? key : "";
        } else if (record.member == "NotificationClosed") {
            g_variant_get(parameters, "(uu)", &record.id, &record.reason);
        }
        std::lock_guard<std::mutex> lock(self->mutex_);
        self->signals_.push_back(record);
    }

    GMainContext* context_ = nullptr;
    GDBusConnection* connection_ = nullptr;
    guint subscription_ = 0;
    std::mutex mutex_;
    std::vector<SignalRecord> signals_;
};

// A feed-side observer of one topic.
struct Collector {
    std::mutex mutex;
    std::vector<UltraMsgMessage> messages;
    UltraMsgHandle subscription = UltraMsgInvalidHandle;

    void Subscribe(UltraMsgHandle endpoint, const std::string& pattern) {
        UltraMsgResult error;
        subscription = UltraMsg_Subscribe(
            endpoint, pattern,
            [this](const UltraMsgMessage& m) {
                std::lock_guard<std::mutex> lock(mutex);
                messages.push_back(m);
            },
            {}, &error);
        if (subscription == UltraMsgInvalidHandle)
            throw ultramsg_test::Failure{"subscribe " + pattern + ": " + error.message};
    }
    ~Collector() {
        if (subscription != UltraMsgInvalidHandle) UltraMsg_Unsubscribe(subscription);
    }

    // The first message whose body field `key` equals `value`.
    bool Find(const std::string& key, const std::string& value, UltraMsgMessage& out) {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& m : messages) {
            const JSONValue* v = m.body.Find(key);
            if (v && v->IsString() && v->GetString() == value) {
                out = m;
                return true;
            }
        }
        return false;
    }
    bool WaitForField(const std::string& key, const std::string& value, UltraMsgMessage& out) {
        return WaitFor([&] { return Find(key, value, out); }, 5000ms);
    }
};

UltraMsgAdapterState WaitForStatus(UltraMsgHandle endpoint, UltraMsgAdapterStatus status,
                                   const std::string& mode = "") {
    UltraMsgAdapterState state;
    WaitFor([&] {
        UltraMsgResult r = UltraMsg_GetAdapterState(endpoint, kAdapterName, state);
        return r && state.status == status && (mode.empty() || state.mode == mode);
    }, 8000ms);
    return state;
}

std::string Str(const JSONValue& body, const char* key) {
    const JSONValue* v = body.Find(key);
    return v && v->IsString() ? v->GetString() : std::string();
}

int64_t Int(const JSONValue& body, const char* key) {
    const JSONValue* v = body.Find(key);
    return v && v->IsNumber() ? v->GetInteger() : 0;
}

} // namespace

TEST(freedesktop_adapter_serves_the_notification_name) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.list")};
    const auto adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, kAdapterName);
    REQUIRE(info != nullptr);
    REQUIRE(info->enabled);
    REQUIRE_EQ(info->platform, std::string("linux"));
    REQUIRE(!info->description.empty());

    const UltraMsgAdapterState state = WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    REQUIRE_EQ(UltraMsg_AdapterStatusName(state.status), std::string("running"));
    REQUIRE_EQ(state.mode, std::string("server"));

    BusClient app;
    REQUIRE_EQ(app.ServerName(), std::string("UltraMessage"));
}

TEST(freedesktop_notify_becomes_system_notification_with_chat_mirror) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.notify")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    Collector toasts, chats;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    chats.Subscribe(ep.handle, UltraMsgTopics::MessagingMessage);

    BusClient app;
    std::string error;
    const guint32 id = app.Notify("TestChat", 0, "Alice", "hello from the bus", {"reply", "Reply"}, "im.received",
                                  "org.example.testchat.desktop", 2, &error);
    REQUIRE(id > 0);

    UltraMsgMessage toast;
    REQUIRE(toasts.WaitForField("summary", "Alice", toast));
    REQUIRE_EQ(toast.envelope.topic, std::string(UltraMsgTopics::SystemNotification));
    REQUIRE_EQ(toast.envelope.from.appId, std::string("org.ultraos.ultramessage.adapter.") + kAdapterName);
    REQUIRE(toast.envelope.from.verified);
    REQUIRE(toast.envelope.flags & UltraMsgFlag_Urgent);
    UltraMessage::SystemNotification n;
    REQUIRE(UltraMessage::ParseSystemNotification(toast.body, n));
    REQUIRE_EQ(n.appName, std::string("TestChat"));
    REQUIRE_EQ(n.appId, std::string("org.example.testchat"));
    REQUIRE_EQ(n.category, std::string("im.received"));
    REQUIRE_EQ(n.body, std::string("hello from the bus"));
    REQUIRE_EQ(n.urgency, std::string("critical"));
    REQUIRE_EQ(n.origin, std::string("freedesktop"));
    REQUIRE_EQ(n.actions.size(), size_t(1));
    REQUIRE_EQ(n.actions[0].id, std::string("reply"));
    REQUIRE_EQ(n.actions[0].label, std::string("Reply"));
    REQUIRE_EQ(Str(toast.body, "adapter"), std::string(kAdapterName));
    REQUIRE_EQ(Int(toast.body, "nativeId"), int64_t(id));
    REQUIRE_EQ(Int(toast.body, "senderPid"), int64_t(4242));
    // Served, not watched: nothing has drawn it, so a toast host would.
    REQUIRE(toast.body.Find("displayed") == nullptr);

    UltraMsgMessage chat;
    REQUIRE(chats.WaitForField("mirrorOf", toast.envelope.id, chat));
    UltraMessage::MessagingMessage m;
    REQUIRE(UltraMessage::ParseMessagingMessage(chat.body, m));
    REQUIRE_EQ(m.service, std::string("org.example.testchat"));
    REQUIRE_EQ(m.sender.name, std::string("Alice"));
    REQUIRE_EQ(m.text, std::string("hello from the bus"));
    REQUIRE(m.incoming);
    REQUIRE_EQ(chat.envelope.conversation, UltraMessage::ConversationKey(m));

    // Both are journaled under the adapter's identity.
    UltraMsgQuery query;
    query.appId = toast.envelope.from.appId;
    query.topics = {"*.message"};
    std::vector<UltraMsgMessage> rows;
    REQUIRE(UltraMsg_Query(ep.handle, query, rows));
    bool journaled = false;
    for (const auto& r : rows) journaled = journaled || r.envelope.id == chat.envelope.id;
    REQUIRE(journaled);
}

TEST(freedesktop_guesses_the_category_from_the_application) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.guess")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    Collector toasts, chats;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    chats.Subscribe(ep.handle, UltraMsgTopics::MessagingMessage);

    BusClient app;
    // No category hint, as most messengers send none: the desktop entry decides.
    const guint32 id = app.Notify("Signal", 0, "Carol", "see you at 9", {}, "", "org.signal.Signal", 1);
    REQUIRE(id > 0);
    UltraMsgMessage toast;
    REQUIRE(toasts.WaitForField("summary", "Carol", toast));
    REQUIRE_EQ(Str(toast.body, "category"), std::string("im.received"));
    UltraMsgMessage chat;
    REQUIRE(chats.WaitForField("mirrorOf", toast.envelope.id, chat));
    REQUIRE_EQ(Str(chat.body, "service"), std::string("org.signal.signal"));
    REQUIRE_EQ(Str(chat.body, "text"), std::string("see you at 9"));
}

TEST(freedesktop_mail_toast_mirrors_to_mail_message) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.mail")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    Collector mails;
    mails.Subscribe(ep.handle, UltraMsgTopics::MailMessage);

    BusClient app;
    const guint32 id = app.Notify("Thunderbird", 0, "Ada Lovelace", "Analytical engine\nThe notes are attached.",
                                  {}, "email.arrived", "", 1);
    REQUIRE(id > 0);

    UltraMsgMessage mail;
    REQUIRE(WaitFor([&] {
        std::lock_guard<std::mutex> lock(mails.mutex);
        for (const auto& m : mails.messages)
            if (Str(m.body, "subject") == "Analytical engine") { mail = m; return true; }
        return false;
    }, 5000ms));
    UltraMessage::MailMessage m;
    REQUIRE(UltraMessage::ParseMailMessage(mail.body, m));
    REQUIRE_EQ(m.from.name, std::string("Ada Lovelace"));
    REQUIRE_EQ(m.account, std::string("Thunderbird"));
    REQUIRE(!Str(mail.body, "mirrorOf").empty());
}

TEST(freedesktop_replace_and_close_notification) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.replace")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    Collector toasts, dismissed;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    dismissed.Subscribe(ep.handle, UltraMsgTopics::SystemNotificationDismissed);

    BusClient app;
    const guint32 id = app.Notify("Downloader", 0, "Download 10%", "", {}, "transfer", "", 1);
    REQUIRE(id > 0);
    UltraMsgMessage first;
    REQUIRE(toasts.WaitForField("summary", "Download 10%", first));

    const guint32 again = app.Notify("Downloader", id, "Download 90%", "", {}, "transfer", "", 1);
    REQUIRE_EQ(again, id);
    UltraMsgMessage second;
    REQUIRE(toasts.WaitForField("summary", "Download 90%", second));
    REQUIRE(second.envelope.flags & UltraMsgFlag_Replace);
    REQUIRE_EQ(second.envelope.replaces, first.envelope.id);

    REQUIRE(app.CloseNotification(id));
    SignalRecord closed;
    REQUIRE(app.WaitForSignal("NotificationClosed", id, &closed));
    REQUIRE_EQ(closed.reason, guint32(3));
    UltraMsgMessage gone;
    REQUIRE(dismissed.WaitForField("notificationId", second.envelope.id, gone));
    // Exactly one close for the id: the adapter's own dismissed notice must
    // not come back as a second NotificationClosed.
    WaitFor([] { return false; }, 200ms);
    int closes = 0;
    for (const auto& s : app.Signals()) closes += (s.member == "NotificationClosed" && s.id == id) ? 1 : 0;
    REQUIRE_EQ(closes, 1);
}

TEST(freedesktop_feed_action_is_signalled_to_the_application) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.action")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    Collector toasts;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);

    BusClient app;
    const guint32 id = app.Notify("TestChat", 0, "Bob", "call me", {"default", "Open", "reply", "Reply"},
                                  "im.received", "org.example.testchat", 1);
    REQUIRE(id > 0);
    UltraMsgMessage toast;
    REQUIRE(toasts.WaitForField("summary", "Bob", toast));

    // The feed invokes an action: the adapter must raise ActionInvoked and
    // then close the toast on the application's side.
    JSONValue action = JSONValue::MakeObject();
    action.Set("notificationId", toast.envelope.id);
    action.Set("actionId", "reply");
    REQUIRE(UltraMsg_Post(ep.handle, UltraMsgTopics::SystemNotificationAction, action));
    SignalRecord invoked;
    REQUIRE(app.WaitForSignal("ActionInvoked", id, &invoked));
    REQUIRE_EQ(invoked.actionKey, std::string("reply"));
    SignalRecord closed;
    REQUIRE(app.WaitForSignal("NotificationClosed", id, &closed));
    REQUIRE_EQ(closed.reason, guint32(2));

    // An action on a notification nobody produced is ignored, not an error.
    JSONValue stray = JSONValue::MakeObject();
    stray.Set("notificationId", "01ARZ3NDEKTSV4RRFFQ69G5FAV");
    stray.Set("actionId", "x");
    REQUIRE(UltraMsg_Post(ep.handle, UltraMsgTopics::SystemNotificationAction, stray));
}

TEST(freedesktop_switch_and_monitor_mode) {
    RequireTestBus();
    Scoped ep{Connect("org.test.adapters.monitor")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");

    // Off: the name is released and the switch reads back.
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, false));
    UltraMsgAdapterState state = WaitForStatus(ep.handle, UltraMsgAdapterStatus::Disabled);
    REQUIRE(state.status == UltraMsgAdapterStatus::Disabled);
    std::vector<UltraMsgAdapterInfo> adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, kAdapterName);
    REQUIRE(info != nullptr);
    REQUIRE(!info->enabled);

    // Another notification server takes the name; on again, the adapter can
    // only watch.
    BusClient rival;
    REQUIRE(WaitFor([&] { return rival.OwnName(); }));
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, true));
    state = WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "monitor");
    if (state.status == UltraMsgAdapterStatus::NeedsPermission) {
        rival.ReleaseName();
        throw ultramsg_test::Skip{"the bus refused monitor mode: " + state.message};
    }
    REQUIRE(state.status == UltraMsgAdapterStatus::Running);
    REQUIRE_EQ(state.mode, std::string("monitor"));
    adapters = ListAdapters(ep.handle);
    info = Find(adapters, kAdapterName);
    REQUIRE(info != nullptr);
    REQUIRE(info->enabled);

    Collector toasts;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    BusClient app;
    app.NotifyNoReply("Watched", "Seen passively", "the rival server never answers");
    UltraMsgMessage toast;
    REQUIRE(toasts.WaitForField("summary", "Seen passively", toast));
    REQUIRE_EQ(Str(toast.body, "origin"), std::string("freedesktop-monitor"));
    REQUIRE_EQ(Int(toast.body, "nativeId"), int64_t(0));
    REQUIRE_EQ(Str(toast.body, "displayed"), std::string(kAdapterName));   // the rival drew it
    // A second one proves the monitor stayed connected (a monitor that
    // answered the first call would have been dropped by the daemon).
    app.NotifyNoReply("Watched", "Still watching", "");
    REQUIRE(toasts.WaitForField("summary", "Still watching", toast));

    // The rival goes away: a restart of the adapter serves the name again.
    rival.ReleaseName();
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, false));
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Disabled);
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, true));
    state = WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    REQUIRE_EQ(state.mode, std::string("server"));
}


// ---------------------------------------------------------------------------
// The presenter
// ---------------------------------------------------------------------------

namespace {

constexpr const char* kPresenterName = "freedesktop-presenter";

UltraMsgAdapterState WaitForAdapter(UltraMsgHandle endpoint, const std::string& name, UltraMsgAdapterStatus status,
                                    const std::string& mode = "") {
    UltraMsgAdapterState state;
    WaitFor([&] {
        UltraMsgResult r = UltraMsg_GetAdapterState(endpoint, name, state);
        return r && state.status == status && (mode.empty() || state.mode == mode);
    }, 8000ms);
    return state;
}

struct NotifyCall {
    std::string appName;
    guint32 replacesId = 0;
    std::string icon;
    std::string summary;
    std::string body;
    std::vector<std::string> actions;
    std::map<std::string, std::string> hints;   // the string hints
    int urgency = -1;
    gint64 senderPid = 0;
    guint32 id = 0;
};

// A desktop's notification server (GNOME Shell, dunst, ...) as far as the
// bus can tell: owns org.freedesktop.Notifications, answers Notify with ids,
// records CloseNotification, and raises ActionInvoked / NotificationClosed
// when told to. Serves on a thread of its own.
class FakeNotificationServer {
public:
    FakeNotificationServer() {
        thread_ = std::thread([this] { Run(); });
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait_for(lock, 5s, [&] { return started_; });
    }

    ~FakeNotificationServer() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (loop_) g_main_context_invoke(context_, &Quit, loop_);
        }
        if (thread_.joinable()) thread_.join();
    }

    bool Owns() {
        std::lock_guard<std::mutex> lock(mutex_);
        return owns_;
    }

    std::vector<NotifyCall> Calls() {
        std::lock_guard<std::mutex> lock(mutex_);
        return calls_;
    }

    std::vector<guint32> Closed() {
        std::lock_guard<std::mutex> lock(mutex_);
        return closed_;
    }

    bool WaitForCall(const std::string& summary, NotifyCall& out) {
        return WaitFor([&] {
            for (const auto& c : Calls())
                if (c.summary == summary) { out = c; return true; }
            return false;
        }, 5000ms);
    }

    void EmitActionInvoked(guint32 id, const std::string& key) {
        Emit("ActionInvoked", g_variant_new("(us)", id, key.c_str()));
    }
    void EmitClosed(guint32 id, guint32 reason) { Emit("NotificationClosed", g_variant_new("(uu)", id, reason)); }

private:
    static gboolean Quit(gpointer loop) {
        g_main_loop_quit(static_cast<GMainLoop*>(loop));
        return G_SOURCE_REMOVE;
    }

    void Emit(const char* member, GVariant* parameters) {
        g_dbus_connection_emit_signal(connection_, nullptr, kObjectPath, kInterface, member, parameters, nullptr);
        g_dbus_connection_flush_sync(connection_, nullptr, nullptr);
    }

    void Run() {
        GMainContext* context = g_main_context_new();
        g_main_context_push_thread_default(context);
        GMainLoop* loop = g_main_loop_new(context, FALSE);
        const char* address = std::getenv("DBUS_SESSION_BUS_ADDRESS");
        connection_ = address ? g_dbus_connection_new_for_address_sync(
                                    address,
                                    static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                                                      G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
                                    nullptr, nullptr, nullptr)
                              : nullptr;
        guint registration = 0;
        bool owns = false;
        if (connection_) {
            static const char* xml =
                "<node><interface name='org.freedesktop.Notifications'>"
                "<method name='Notify'><arg type='s' direction='in'/><arg type='u' direction='in'/>"
                "<arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/>"
                "<arg type='as' direction='in'/><arg type='a{sv}' direction='in'/><arg type='i' direction='in'/>"
                "<arg type='u' direction='out'/></method>"
                "<method name='CloseNotification'><arg type='u' direction='in'/></method>"
                "<method name='GetCapabilities'><arg type='as' direction='out'/></method>"
                "<method name='GetServerInformation'><arg type='s' direction='out'/><arg type='s' direction='out'/>"
                "<arg type='s' direction='out'/><arg type='s' direction='out'/></method>"
                "<signal name='NotificationClosed'><arg type='u'/><arg type='u'/></signal>"
                "<signal name='ActionInvoked'><arg type='u'/><arg type='s'/></signal>"
                "</interface></node>";
            GDBusNodeInfo* node = g_dbus_node_info_new_for_xml(xml, nullptr);
            static const GDBusInterfaceVTable vtable = {&OnMethodCall, nullptr, nullptr, {nullptr}};
            registration = g_dbus_connection_register_object(connection_, kObjectPath, node->interfaces[0], &vtable,
                                                             this, nullptr, nullptr);
            g_dbus_node_info_unref(node);
            GVariant* reply = g_dbus_connection_call_sync(
                connection_, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName",
                g_variant_new("(su)", kBusName, 4u /* DO_NOT_QUEUE */), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE,
                3000, nullptr, nullptr);
            if (reply) {
                guint32 code = 0;
                g_variant_get(reply, "(u)", &code);
                g_variant_unref(reply);
                owns = code == 1;
            }
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            context_ = context;
            loop_ = loop;
            owns_ = owns;
            started_ = true;
        }
        cv_.notify_all();
        if (connection_) g_main_loop_run(loop);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            loop_ = nullptr;
        }
        if (connection_) {
            if (registration) g_dbus_connection_unregister_object(connection_, registration);
            g_dbus_connection_close_sync(connection_, nullptr, nullptr);
            g_object_unref(connection_);
        }
        g_main_loop_unref(loop);
        g_main_context_pop_thread_default(context);
        g_main_context_unref(context);
    }

    static void OnMethodCall(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method,
                             GVariant* parameters, GDBusMethodInvocation* invocation, gpointer userData) {
        auto* self = static_cast<FakeNotificationServer*>(userData);
        const std::string name = method ? method : "";
        if (name == "Notify") {
            NotifyCall call;
            const gchar *appName = nullptr, *icon = nullptr, *summary = nullptr, *body = nullptr;
            GVariantIter* actions = nullptr;
            GVariantIter* hints = nullptr;
            gint32 timeout = 0;
            g_variant_get(parameters, "(&su&s&s&sasa{sv}i)", &appName, &call.replacesId, &icon, &summary, &body,
                          &actions, &hints, &timeout);
            call.appName = appName ? appName : "";
            call.icon = icon ? icon : "";
            call.summary = summary ? summary : "";
            call.body = body ? body : "";
            const gchar* item = nullptr;
            while (g_variant_iter_next(actions, "&s", &item)) call.actions.emplace_back(item ? item : "");
            g_variant_iter_free(actions);
            const gchar* key = nullptr;
            GVariant* value = nullptr;
            while (g_variant_iter_next(hints, "{&sv}", &key, &value)) {
                if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
                    call.hints[key] = g_variant_get_string(value, nullptr);
                else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BYTE) && g_strcmp0(key, "urgency") == 0)
                    call.urgency = g_variant_get_byte(value);
                else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64) && g_strcmp0(key, "sender-pid") == 0)
                    call.senderPid = g_variant_get_int64(value);
                g_variant_unref(value);
            }
            g_variant_iter_free(hints);
            {
                std::lock_guard<std::mutex> lock(self->mutex_);
                call.id = call.replacesId ? call.replacesId : self->nextId_++;
                self->calls_.push_back(call);
            }
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(u)", call.id));
        } else if (name == "CloseNotification") {
            guint32 id = 0;
            g_variant_get(parameters, "(u)", &id);
            {
                std::lock_guard<std::mutex> lock(self->mutex_);
                self->closed_.push_back(id);
            }
            g_dbus_method_invocation_return_value(invocation, nullptr);
        } else if (name == "GetCapabilities") {
            GVariantBuilder builder;
            g_variant_builder_init(&builder, G_VARIANT_TYPE("as"));
            for (const char* capability : {"body", "actions", "body-markup"})
                g_variant_builder_add(&builder, "s", capability);
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(as)", &builder));
        } else if (name == "GetServerInformation") {
            g_dbus_method_invocation_return_value(invocation,
                                                  g_variant_new("(ssss)", "FakeShell", "Test", "1.0", "1.2"));
        } else {
            g_dbus_method_invocation_return_dbus_error(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "");
        }
    }

    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool started_ = false;
    bool owns_ = false;
    GMainContext* context_ = nullptr;
    GMainLoop* loop_ = nullptr;
    GDBusConnection* connection_ = nullptr;
    guint32 nextId_ = 100;
    std::vector<NotifyCall> calls_;
    std::vector<guint32> closed_;
};

UltraMessage::SystemNotification AppNotification(const std::string& summary, const std::string& body) {
    UltraMessage::SystemNotification n;
    n.appName = "UltraMail";
    n.appId = "org.ultraos.ultramail";
    n.category = "email.arrived";
    n.summary = summary;
    n.body = body;
    n.actions = {{"default", "Open"}};
    return n;
}

// True when an adapter published a system.notification with `summary`: the
// reader must not read the presenter's Notify back onto the bus.
bool AdapterRepublished(Collector& toasts, const std::string& summary) {
    std::lock_guard<std::mutex> lock(toasts.mutex);
    for (const auto& m : toasts.messages)
        if (Str(m.body, "summary") == summary && m.envelope.from.appId.rfind("org.ultraos.ultramessage.adapter.", 0) == 0)
            return true;
    return false;
}

} // namespace

TEST(freedesktop_presenter_draws_nothing_where_ultramessage_serves) {
    RequireTestBus();
    Scoped ep{Connect("org.test.presenter.none")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    const auto adapters = ListAdapters(ep.handle);
    const UltraMsgAdapterInfo* info = Find(adapters, kPresenterName);
    REQUIRE(info != nullptr);
    REQUIRE(info->enabled);
    REQUIRE_EQ(info->platform, std::string("linux"));

    // The name's owner is UltraMessage itself: nothing on this desktop draws
    // a notification, and the presenter says so rather than forwarding.
    UltraMsgAdapterState state = WaitForAdapter(ep.handle, kPresenterName, UltraMsgAdapterStatus::Running, "none");
    REQUIRE_EQ(state.mode, std::string("none"));
    REQUIRE(!state.remedy.empty());

    Collector toasts;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    Scoped app{Connect("org.test.presenter.none.app")};
    // An application cannot claim it is on screen: only the broker says so.
    JSONValue claimed = UltraMessage::MakeSystemNotification(AppNotification("Feed only", "no screen here"));
    claimed.Set("displayed", "my-own-toast");
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification, claimed));
    UltraMsgMessage posted;
    REQUIRE(toasts.WaitForField("summary", "Feed only", posted));
    REQUIRE_EQ(posted.envelope.from.appId, std::string("org.test.presenter.none.app"));
    // Nothing shows it: a toast host (the ULTRA OS desktop) is to draw it.
    REQUIRE(posted.body.Find("displayed") == nullptr);
    WaitFor([] { return false; }, 300ms);
    REQUIRE(!AdapterRepublished(toasts, "Feed only"));
}

TEST(freedesktop_presenter_shows_application_notifications) {
    RequireTestBus();
    Scoped ep{Connect("org.test.presenter.show")};
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");

    // A desktop with its own notification server: the reader hands the name
    // over and watches; the presenter forwards to that server.
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, false));
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Disabled);
    auto server = std::make_unique<FakeNotificationServer>();
    REQUIRE(WaitFor([&] { return server->Owns(); }));
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, true));
    UltraMsgAdapterState state = WaitForAdapter(ep.handle, kPresenterName, UltraMsgAdapterStatus::Running, "forward");
    REQUIRE_EQ(state.mode, std::string("forward"));
    REQUIRE(state.message.find("FakeShell") != std::string::npos);
    // The reader watches in monitor mode where the bus allows it, which is
    // what would read the presenter's Notify back without its hint.
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "monitor");

    Collector toasts, actions, dismissals;
    toasts.Subscribe(ep.handle, UltraMsgTopics::SystemNotification);
    actions.Subscribe(ep.handle, UltraMsgTopics::SystemNotificationAction);
    dismissals.Subscribe(ep.handle, UltraMsgTopics::SystemNotificationDismissed);
    Scoped app{Connect("org.test.presenter.show.app", "UltraMail")};

    // 1. Posted on the bus -> Notify on the desktop's server, text intact
    //    (escaped for a body-markup server), with the hints it needs.
    UltraMessage::SystemNotification n = AppNotification("New mail from Ada", "Q&A <draft>\nada@example.org");
    JSONValue body = UltraMessage::MakeSystemNotification(n);
    body.Set("desktopEntry", "UltraMail");
    std::string id;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification, body, {}, &id));
    REQUIRE(!id.empty());
    NotifyCall call;
    REQUIRE(server->WaitForCall("New mail from Ada", call));
    // Every copy on the bus says what shows it.
    UltraMsgMessage onBus;
    REQUIRE(toasts.WaitForField("summary", "New mail from Ada", onBus));
    REQUIRE_EQ(Str(onBus.body, "displayed"), std::string(kPresenterName));
    REQUIRE_EQ(call.appName, std::string("UltraMail"));
    REQUIRE_EQ(call.body, std::string("Q&amp;A &lt;draft&gt;\nada@example.org"));
    REQUIRE_EQ(call.actions.size(), size_t(2));
    REQUIRE_EQ(call.actions[0], std::string("default"));
    REQUIRE_EQ(call.actions[1], std::string("Open"));
    REQUIRE_EQ(call.hints["category"], std::string("email.arrived"));
    REQUIRE_EQ(call.hints["desktop-entry"], std::string("UltraMail"));
    REQUIRE_EQ(call.hints["x-ultramessage-id"], id);
    REQUIRE_EQ(call.urgency, 1);
    REQUIRE(call.senderPid > 0);
    REQUIRE_EQ(call.replacesId, guint32(0));

    // ...and it is on the bus once: the reader does not read it back.
    WaitFor([] { return false; }, 300ms);
    REQUIRE(!AdapterRepublished(toasts, "New mail from Ada"));

    // 2. A click on it comes back to the application as an action.
    server->EmitActionInvoked(call.id, "default");
    UltraMsgMessage clicked;
    REQUIRE(actions.WaitForField("notificationId", id, clicked));
    REQUIRE_EQ(Str(clicked.body, "actionId"), std::string("default"));
    REQUIRE_EQ(clicked.envelope.from.appId, std::string("org.ultraos.ultramessage.adapter.") + kPresenterName);
    // The server's own close after the click is not a second report.
    server->EmitClosed(call.id, 2);
    WaitFor([] { return false; }, 200ms);
    UltraMsgMessage unexpected;
    REQUIRE(!dismissals.Find("notificationId", id, unexpected));
    // The adapter's action notice must not close it on screen again.
    for (guint32 closed : server->Closed()) REQUIRE(closed != call.id);

    // 3. The user closing it is reported as dismissed.
    std::string second;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification,
                          UltraMessage::MakeSystemNotification(AppNotification("Closed by the user", "")), {},
                          &second));
    NotifyCall secondCall;
    REQUIRE(server->WaitForCall("Closed by the user", secondCall));
    WaitFor([] { return false; }, 100ms);   // the reply that maps the server's id
    server->EmitClosed(secondCall.id, 2);
    UltraMsgMessage dismissed;
    REQUIRE(dismissals.WaitForField("notificationId", second, dismissed));
    REQUIRE_EQ(Str(dismissed.body, "reason"), std::string("dismissed"));

    // 4. The application withdrawing it closes it on screen.
    std::string third;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification,
                          UltraMessage::MakeSystemNotification(AppNotification("Read elsewhere", "")), {}, &third));
    NotifyCall thirdCall;
    REQUIRE(server->WaitForCall("Read elsewhere", thirdCall));
    WaitFor([] { return false; }, 100ms);
    JSONValue withdraw = JSONValue::MakeObject();
    withdraw.Set("notificationId", third);
    withdraw.Set("reason", "read");
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotificationDismissed, withdraw));
    REQUIRE(WaitFor([&] {
        for (guint32 closed : server->Closed())
            if (closed == thirdCall.id) return true;
        return false;
    }, 5000ms));

    // 5. A replacement updates the notification on screen.
    std::string fourth;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification,
                          UltraMessage::MakeSystemNotification(AppNotification("2 new messages", "")), {}, &fourth));
    NotifyCall fourthCall;
    REQUIRE(server->WaitForCall("2 new messages", fourthCall));
    WaitFor([] { return false; }, 100ms);
    UltraMsgSendOptions replace;
    replace.flags = UltraMsgFlag_Replace;
    replace.replaces = fourth;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification,
                          UltraMessage::MakeSystemNotification(AppNotification("3 new messages", "")), replace));
    NotifyCall fifthCall;
    REQUIRE(server->WaitForCall("3 new messages", fifthCall));
    REQUIRE_EQ(fifthCall.replacesId, fourthCall.id);

    // 6. Silent stays off screen.
    UltraMsgSendOptions silent;
    silent.flags = UltraMsgFlag_Silent;
    REQUIRE(UltraMsg_Post(app.handle, UltraMsgTopics::SystemNotification,
                          UltraMessage::MakeSystemNotification(AppNotification("Quietly", "")), silent));
    UltraMsgMessage quiet;
    REQUIRE(toasts.WaitForField("summary", "Quietly", quiet));
    WaitFor([] { return false; }, 300ms);
    for (const auto& c : server->Calls()) REQUIRE(c.summary != "Quietly");

    // The desktop's server leaves: UltraMessage serves the name again, and
    // the presenter notices nothing draws notifications any more.
    server.reset();
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, false));
    WaitForStatus(ep.handle, UltraMsgAdapterStatus::Disabled);
    REQUIRE(UltraMsg_EnableAdapter(ep.handle, kAdapterName, true));
    state = WaitForStatus(ep.handle, UltraMsgAdapterStatus::Running, "server");
    REQUIRE_EQ(state.mode, std::string("server"));
    state = WaitForAdapter(ep.handle, kPresenterName, UltraMsgAdapterStatus::Running, "none");
    REQUIRE_EQ(state.mode, std::string("none"));
}

#endif // ULTRAMESSAGE_HAVE_GIO && __linux__
