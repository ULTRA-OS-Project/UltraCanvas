// Tests/UltraIM/TelegramTdlibTests.cpp
// The Telegram provider's requests against the real TDLib (libtdjson), with
// no network: a client started, its parameters taken (to the phone number
// step), and every request the provider builds (TelegramRequests.h) handed
// to it - TDLib answers a request it cannot parse at once ("Failed to parse
// JSON object as TDLib request"), so any other answer, or none yet, means
// the names and fields are TDLib's. The library: ULTRAIM_TDJSON_PATH, else
// the one the configure step fetched into Plugins/UltraIM/tdlib; skips with
// neither unless ULTRAIM_TEST_TDLIB_REQUIRED is set (CI). The proxy requests
// are held to more than parsing - TDLib ignores a field it does not know, so
// a wrongly shaped addProxy parses and adds nothing: a proxy told before the
// parameters is the one in use after them, and can be listed, replaced,
// turned off and removed.
// Version: 0.1.13 - setMessageSenderBlockList (the main list, and none), getBlockedMessageSenders
// Version: 0.1.12 - reportChat
// Version: 0.1.11 - banChatMember, unbanning (setChatMemberStatus left), getSupergroupMembers with
//                   supergroupMembersFilterBanned
// Version: 0.1.10 - addMessageReaction, removeMessageReaction (the reaction where TDLib reads it),
//                   getMessageAvailableReactions, getMessage
// Version: 0.1.9 - every file of a media request is where TDLib reads it (a file of a kind TDLib does not
//                 know there is refused): TDLib 1.8.65 reads it inside inputPhoto / inputVideo /
//                 inputDocument / inputVoiceNote, and the provider's earlier layout parsed and failed later
//                 ("400 InputFile is not specified"); the version rule of that layout (NestedMediaFor)
// Version: 0.1.8 - a photo with its width and height
// Version: 0.1.7 - addProxy before the parameters, getProxies, disableProxy, removeProxy, setNetworkType
// Version: 0.1.6 - getSupergroupMembers
// Version: 0.1.5 - the group requests: setChatTitle, addChatMembers, setChatMemberStatus, leaveChat,
//                  deleteChatHistory, getBasicGroupFullInfo
// Version: 0.1.4 - searchChatMessages, with each filter
// Version: 0.1.3 - the media requests: a photo, a video, a document, downloadFile
// Version: 0.1.2 - requestQrCodeAuthentication
// Version: 0.1.1 - the fetched libtdjson by default
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "TdJson.h"
#include "TelegramRequests.h"

#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using namespace UltraIMTelegram;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

bool Parses(const TdObject& answer) {
    return !(TdType(answer) == "error" && answer["message"].GetString().find("Failed to parse") != std::string::npos);
}

bool IsLocalFile(const TdObject& v) {
    return v.IsObject() && v["@type"].IsString() && v["@type"].GetString() == "inputFileLocal";
}

int CountFiles(const TdObject& v) {
    int n = IsLocalFile(v) ? 1 : 0;
    for (const auto& member : v.GetMembers()) n += CountFiles(member.second);
    for (const auto& element : v.GetElements()) n += CountFiles(element);
    return n;
}

// A copy of `v` in which the `n`th local file (depth first, counting down
// as files are passed) is of a kind TDLib does not know.
TdObject WithUnknownFile(const TdObject& v, int& n) {
    if (v.IsObject()) {
        const bool file = IsLocalFile(v);
        const bool chosen = file && n-- == 0;
        TdObject copy = TdObject::MakeObject();
        for (const auto& member : v.GetMembers()) {
            if (chosen && member.first == "@type") copy.Set(member.first, TdObject("inputUnknownFile"));
            else copy.Set(member.first, WithUnknownFile(member.second, n));
        }
        return copy;
    }
    if (v.IsArray()) {
        TdObject copy = TdObject::MakeArray();
        for (const auto& element : v.GetElements()) copy.Append(WithUnknownFile(element, n));
        return copy;
    }
    return v;
}

// TDLib 1.8.65 moved a media message's file into an object of its own; the
// requests follow the library's version.
void TestMediaLayout() {
    CHECK(!Request::NestedMediaFor("1.8.64"));
    CHECK(!Request::NestedMediaFor("1.8.0"));
    CHECK(!Request::NestedMediaFor("1.7.99"));
    CHECK(Request::NestedMediaFor("1.8.65"));
    CHECK(Request::NestedMediaFor("1.8.69"));
    CHECK(Request::NestedMediaFor("1.8.100"));
    CHECK(Request::NestedMediaFor("1.9.0"));
    CHECK(Request::NestedMediaFor("2.0.0"));
    CHECK(Request::NestedMediaFor(""));             // unknown: the layout of the TDLib the build ships
    CHECK(Request::NestedMediaFor("unknown"));

    const bool was = Request::NestedMedia();
    Request::SetNestedMedia(true);
    TdObject photo = Request::SendPhoto(777000, "/tmp/picture.jpg", "a caption", 0, 2560, 1920)["input_message_content"];
    CHECK(TdType(photo["photo"]) == "inputPhoto");
    CHECK(photo["photo"]["photo"]["path"].GetString() == "/tmp/picture.jpg");
    CHECK(TdInt(photo["photo"]["width"]) == 2560 && TdInt(photo["photo"]["height"]) == 1920);
    CHECK(photo["caption"]["text"].GetString() == "a caption");
    TdObject voice = Request::SendVoiceNote(777000, "/tmp/voice.ogg", 3, 0)["input_message_content"];
    CHECK(TdType(voice["voice_note"]) == "inputVoiceNote");
    CHECK(TdInt(voice["voice_note"]["duration"]) == 3);
    TdObject document = Request::SendDocument(777000, "/tmp/notes.pdf", "", 0,
                                              Request::Thumbnail{"/tmp/notes.jpg", 200, 260})["input_message_content"];
    CHECK(TdType(document["document"]) == "inputDocument");
    CHECK(document["document"]["thumbnail"]["thumbnail"]["path"].GetString() == "/tmp/notes.jpg");

    Request::SetNestedMedia(false);
    photo = Request::SendPhoto(777000, "/tmp/picture.jpg", "a caption", 0, 2560, 1920)["input_message_content"];
    CHECK(TdType(photo["photo"]) == "inputFileLocal");
    CHECK(photo["photo"]["path"].GetString() == "/tmp/picture.jpg");
    CHECK(TdInt(photo["width"]) == 2560);
    TdObject video = Request::SendVideo(777000, "/tmp/clip.mp4", "", 0,
                                        Request::Thumbnail{"/tmp/clip.jpg", 320, 180})["input_message_content"];
    CHECK(TdType(video["video"]) == "inputFileLocal");
    CHECK(video["thumbnail"]["thumbnail"]["path"].GetString() == "/tmp/clip.jpg");
    Request::SetNestedMedia(was);
}

void TestRequests() {
    std::string path = UltraCanvas::GetEnvUtf8("ULTRAIM_TDJSON_PATH");
    if (path.empty()) path = ULTRAIM_TEST_TDJSON_DEFAULT;
    const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_TDLIB_REQUIRED").empty();
    std::string error;
    if (path.empty() || !TdJsonLibrary::Instance().Load({path}, error)) {
        std::printf("TelegramTdlibTests: %s (no libtdjson fetched at configure time; set ULTRAIM_TDJSON_PATH to one)%s%s\n",
                    required ? "FAIL" : "SKIP", error.empty() ? "" : "\n", error.c_str());
        CHECK(!required);
        return;
    }
    const std::string version = TdJsonLibrary::Instance().GetVersion();
    std::printf("  TDLib %s from %s\n", version.c_str(), TdJsonLibrary::Instance().GetPath().c_str());
    // The media requests in this library's layout, as the provider builds them.
    Request::SetNestedMedia(Request::NestedMediaFor(version));

    std::mutex mutex;
    std::condition_variable cv;
    std::string state;
    TdClient client;
    CHECK(client.Open([&](const TdObject& update) {
        if (TdType(update) != "updateAuthorizationState") return;
        std::lock_guard<std::mutex> lock(mutex);
        state = TdType(update["authorization_state"]);
        cv.notify_all();
    }, error));
    auto waitState = [&](const std::string& want) {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(lock, std::chrono::seconds(20), [&]() { return state == want; });
    };
    // A bad request is refused as unparsable - the check below can tell.
    TdObject bad = TdObject::MakeObject();
    bad.Set("@type", TdObject("sendMessage"));
    bad.Set("chat_id", TdObject("not a number"));
    CHECK(!Parses(client.Await(bad, 5000)));

    CHECK(TdType(client.Await(Request::GetVersion(), 10000)) == "optionValueString");
    CHECK(waitState("authorizationStateWaitTdlibParameters"));
    // The proxy before the parameters, as the provider tells it: TDLib keeps
    // the request and answers once they are in.
    Request::Proxy socks;
    socks.kind = Request::Proxy::Kind::Socks5;
    socks.server = "127.0.0.1";
    socks.port = 10808;
    TdObject early;
    bool earlyAnswered = false;
    client.Send(Request::AddProxy(socks), [&](const TdObject& answer) {
        std::lock_guard<std::mutex> lock(mutex);
        early = answer;
        earlyAnswered = true;
        cv.notify_all();
    });
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / ("ultraim-tdlib-" + std::to_string(::rand()));
    Request::Parameters p;
    p.useTestDc = true;
    p.databaseDirectory = UltraCanvas::PathToUtf8(dir / "td");
    p.filesDirectory = UltraCanvas::PathToUtf8(dir / "files");
    p.databaseKey = std::string(32, '\x5a');
    p.apiId = 12345;
    p.apiHash = "0123456789abcdef0123456789abcdef";
    p.systemVersion = "Linux";
    p.applicationVersion = "test";
    const TdObject taken = client.Await(Request::SetTdlibParameters(p), 10000);
    CHECK(TdType(taken) == "ok");
    CHECK(waitState("authorizationStateWaitPhoneNumber"));

    // The proxy told before the parameters is in use, under an id.
    {
        std::unique_lock<std::mutex> lock(mutex);
        CHECK(cv.wait_for(lock, std::chrono::seconds(20), [&]() { return earlyAnswered; }));
    }
    const int64_t socksId = TdInt(early["id"]);
    if (TdType(early) == "error") std::fprintf(stderr, "  addProxy: %s\n", early["message"].GetString().c_str());
    CHECK(TdType(early) != "error" && socksId != 0);
    // An entry of getProxies' answer: the proxy itself is inside it (TDLib
    // 1.8.69) or the entry (earlier ones).
    auto described = [](const TdObject& entry) { return entry["proxy"].IsObject() ? entry["proxy"] : entry; };
    auto inUse = [&](TdObject& out) {
        const TdObject list = client.Await(Request::GetProxies(), 10000);
        for (const auto& entry : list["proxies"].GetElements()) {
            if (!entry["is_enabled"].GetBoolean(false)) continue;
            out = entry;
            return true;
        }
        return false;
    };
    TdObject entry;
    CHECK(inUse(entry));
    CHECK(TdInt(entry["id"]) == socksId);
    CHECK(described(entry)["server"].GetString() == "127.0.0.1" && TdInt(described(entry)["port"]) == 10808);
    CHECK(TdType(described(entry)["type"]) == "proxyTypeSocks5");
    // The same one again is the one already there.
    CHECK(TdInt(client.Await(Request::AddProxy(socks), 10000)["id"]) == socksId);
    // An HTTP proxy with a sign-in takes its place.
    Request::Proxy http;
    http.kind = Request::Proxy::Kind::Http;
    http.server = "proxy.example";
    http.port = 3128;
    http.username = "user";
    http.password = "secret";
    const TdObject added = client.Await(Request::AddProxy(http), 10000);
    const int64_t httpId = TdInt(added["id"]);
    CHECK(TdType(added) != "error" && httpId != 0 && httpId != socksId);
    CHECK(inUse(entry));
    CHECK(TdInt(entry["id"]) == httpId);
    CHECK(described(entry)["server"].GetString() == "proxy.example" && TdInt(described(entry)["port"]) == 3128);
    CHECK(TdType(described(entry)["type"]) == "proxyTypeHttp");
    CHECK(described(entry)["type"]["username"].GetString() == "user");
    CHECK(described(entry)["type"]["password"].GetString() == "secret");
    CHECK(!described(entry)["type"]["http_only"].GetBoolean(true));
    // Turned off, both stay in the database until they are removed.
    CHECK(TdType(client.Await(Request::DisableProxy(), 10000)) == "ok");
    CHECK(!inUse(entry));
    CHECK(client.Await(Request::GetProxies(), 10000)["proxies"].GetElements().size() == 2);
    CHECK(TdType(client.Await(Request::RemoveProxy(static_cast<int32_t>(socksId)), 10000)) == "ok");
    CHECK(TdType(client.Await(Request::RemoveProxy(static_cast<int32_t>(httpId)), 10000)) == "ok");
    CHECK(client.Await(Request::GetProxies(), 10000)["proxies"].GetElements().empty());
    // Off the network and back on it.
    CHECK(TdType(client.Await(Request::SetNetworkAvailable(false), 10000)) == "ok");
    CHECK(TdType(client.Await(Request::SetNetworkAvailable(true), 10000)) == "ok");

    // Every request the provider sends. Without a network or a session TDLib
    // answers most "Unauthorized", or waits for the network - both after
    // parsing them.
    const std::vector<std::pair<const char*, TdObject>> requests = {
        {"getMe", Request::GetMe()},
        {"loadChats", Request::LoadChats(100)},
        {"getChat", Request::GetChat(777000)},
        {"getChatHistory", Request::GetChatHistory(777000, 1048576, 50)},
        {"sendMessage", Request::SendText(777000, "hello", 0)},
        {"sendMessage (reply)", Request::SendText(777000, "hello", 1048576)},
        {"sendMessage (photo)", Request::SendPhoto(777000, "/tmp/picture.jpg", "a caption", 0)},
        {"sendMessage (photo with its size)", Request::SendPhoto(777000, "/tmp/picture.jpg", "a caption", 0, 2560, 1920)},
        {"sendMessage (video)", Request::SendVideo(777000, "/tmp/clip.mp4", "", 1048576)},
        {"sendMessage (video with a preview)", Request::SendVideo(777000, "/tmp/clip.mp4", "", 0, Request::Thumbnail{"/tmp/clip.jpg", 320, 180})},
        {"sendMessage (document with a preview)", Request::SendDocument(777000, "/tmp/notes.pdf", "", 0, Request::Thumbnail{"/tmp/notes.jpg", 200, 260})},
        {"sendMessage (document)", Request::SendDocument(777000, "/tmp/notes.pdf", "", 0)},
        {"sendMessage (voice note)", Request::SendVoiceNote(777000, "/tmp/voice.ogg", 3, 1048576)},
        {"downloadFile", Request::DownloadFile(1, 32)},
        {"editMessageText", Request::EditText(777000, 1048576, "edited")},
        {"editMessageCaption", Request::EditCaption(777000, 1048576, "edited")},
        {"editMessageCaption (none)", Request::EditCaption(777000, 1048576, "")},
        {"addMessageReaction", Request::AddReaction(777000, 1048576, "\xF0\x9F\x91\x8D")},
        {"removeMessageReaction", Request::RemoveReaction(777000, 1048576, "\xF0\x9F\x91\x8D")},
        {"getMessageAvailableReactions", Request::GetAvailableReactions(777000, 1048576, 8)},
        {"getMessage", Request::ReadMessage(777000, 1048576)},
        {"deleteMessages", Request::DeleteMessages(777000, {1048576, 2097152}, true)},
        {"viewMessages", Request::ViewMessages(777000, {1048576})},
        {"sendChatAction typing", Request::SendTyping(777000, true)},
        {"sendChatAction cancel", Request::SendTyping(777000, false)},
        {"searchChatMessages", Request::SearchChatMessages(777000, "hello", 0, 50, "searchMessagesFilterEmpty")},
        {"searchChatMessages (photos, a page on)", Request::SearchChatMessages(777000, "", 1048576, 100, "searchMessagesFilterPhoto")},
        {"searchChatMessages (videos)", Request::SearchChatMessages(777000, "", 0, 50, "searchMessagesFilterVideo")},
        {"searchChatMessages (photos and videos)", Request::SearchChatMessages(777000, "", 0, 50, "searchMessagesFilterPhotoAndVideo")},
        {"searchChatMessages (documents)", Request::SearchChatMessages(777000, "", 0, 50, "searchMessagesFilterDocument")},
        {"searchChatMessages (links)", Request::SearchChatMessages(777000, "", 0, 50, "searchMessagesFilterUrl")},
        {"searchPublicChat", Request::SearchPublicChat("telegram")},
        {"searchUserByPhoneNumber", Request::SearchUserByPhone("15550001")},
        {"createPrivateChat", Request::CreatePrivateChat(777000)},
        {"createNewBasicGroupChat", Request::CreateBasicGroup({777000}, "Team")},
        {"setChatTitle", Request::SetChatTitle(-4000, "Crew")},
        {"addChatMembers", Request::AddChatMembers(-4000, {777000})},
        {"setChatMemberStatus left", Request::RemoveChatMember(-4000, 777000)},
        {"leaveChat", Request::LeaveChat(-4000)},
        {"deleteChatHistory", Request::DeleteChatHistory(777000)},
        {"getBasicGroupFullInfo", Request::GetBasicGroupFullInfo(4000)},
        {"getSupergroupMembers", Request::GetSupergroupMembers(4000, 0, 200)},
        {"banChatMember", Request::BanChatMember(-4000, 777000)},
        {"setChatMemberStatus left (unban)", Request::UnbanChatMember(-1004000, 777000)},
        {"getSupergroupMembers banned", Request::GetBannedSupergroupMembers(4000, 0, 200)},
        {"setMessageSenderBlockList (blocked)", Request::SetUserBlocked(777000, true)},
        {"setMessageSenderBlockList (unblocked)", Request::SetUserBlocked(777000, false)},
        {"getBlockedMessageSenders", Request::GetBlockedUsers(0, 100)},
        {"reportChat", Request::ReportChat(777000, "", {}, "")},
        {"reportChat (messages, words)", Request::ReportChat(777000, "c3BhbQ==", {1048576}, "spam")},
        {"checkAuthenticationCode", Request::CheckCode("12345")},
        {"resendAuthenticationCode", Request::ResendCode()},
        {"checkAuthenticationPassword", Request::CheckPassword("x")},
        {"registerUser", Request::RegisterUser("Carol", "Smith")},
        {"setAuthenticationPhoneNumber", Request::SetPhoneNumber("+15550001")},
        {"requestQrCodeAuthentication", Request::RequestQrCode()},
    };
    for (const auto& request : requests) {
        const TdObject answer = client.Await(request.second, 3000);
        const bool ok = Parses(answer);
        if (!ok) std::fprintf(stderr, "  %s: %s\n", request.first, answer["message"].GetString().c_str());
        CHECK(ok);
    }

    // The reaction is where TDLib reads it: of a kind it does not know, the
    // request no longer parses (a field it does not know, it ignores).
    for (TdObject request : {Request::AddReaction(777000, 1048576, "\xF0\x9F\x91\x8D"),
                             Request::RemoveReaction(777000, 1048576, "\xF0\x9F\x91\x8D")}) {
        TdObject kind = request["reaction_type"];
        CHECK(TdType(kind) == "reactionTypeEmoji");
        kind.Set("@type", TdObject("reactionTypeNoSuchThing"));
        request.Set("reaction_type", kind);
        CHECK(!Parses(client.Await(request, 3000)));
    }

    // Every file a media request names is where TDLib reads it: made a kind
    // of file TDLib does not know, the request no longer parses. Parsing
    // alone proves nothing here - TDLib ignores a field it does not know, so
    // a file where it reads none parses, and the message fails later: 1.8.65
    // moved the file into an object of its own (inputPhoto ...), and every
    // photo, video, file and voice note sent in the earlier layout came back
    // "400 InputFile is not specified".
    const std::vector<std::pair<const char*, TdObject>> media = {
        {"photo", Request::SendPhoto(777000, "/tmp/picture.jpg", "a caption", 0, 2560, 1920)},
        {"video with a preview", Request::SendVideo(777000, "/tmp/clip.mp4", "", 0, Request::Thumbnail{"/tmp/clip.jpg", 320, 180})},
        {"document with a preview", Request::SendDocument(777000, "/tmp/notes.pdf", "", 0, Request::Thumbnail{"/tmp/notes.jpg", 200, 260})},
        {"voice note", Request::SendVoiceNote(777000, "/tmp/voice.ogg", 3, 0)},
    };
    for (const auto& request : media) {
        const int files = CountFiles(request.second);
        CHECK(files >= 1);
        for (int i = 0; i < files; ++i) {
            int n = i;
            const TdObject answer = client.Await(WithUnknownFile(request.second, n), 3000);
            const bool read = !Parses(answer) && answer["message"].GetString().find("inputUnknownFile") != std::string::npos;
            if (!read) std::fprintf(stderr, "  %s: file %d of %d is not where TDLib %s reads it\n", request.first, i + 1,
                                    files, version.c_str());
            CHECK(read);
        }
    }
    client.Close(15000);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

} // namespace

int main() {
    TestMediaLayout();
    TestRequests();
    std::printf("TelegramTdlibTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
