// Tests/UltraIM/FakeTdJson.cpp
// A stand-in for libtdjson for TelegramProviderTests: TDLib's C interface
// (td_create_client_id, td_send, td_receive, td_execute) over a small
// Telegram kept in memory - accounts, sign-in with code and two-step
// password, registration, private chats and basic groups, messages sent,
// edited, deleted and read, typing, history, the session kept per database
// directory - answering with TDLib's JSON objects (td_api.tl names), so that
// several providers in one process can talk to each other through it.
// Files: a photo, a video, a document or a voice note sent (inputMessagePhoto /
// Video / Document / VoiceNote, the inputFileLocal inside its inputPhoto /
// inputVideo / inputDocument / inputVoiceNote, as TDLib 1.8.65 and later
// read it - a file elsewhere is "400 InputFile is not specified", as TDLib
// answers; its version is "fake", which the provider takes as the latest
// layout) is kept as a file the sender has and the
// others download (downloadFile: the file object back, and updateFile), as
// is a profile photo (fakeAddAccount's photo), so avatars and attachments
// work as with TDLib - paths only, no file is read or written.
// Test-only requests through td_execute: fakeAddAccount; and the other
// device of a sign-in by QR code - fakeScanLoginToken (link, phone: the
// signed-in app that scans it) and fakeRefreshLoginToken (link: a fresh one
// in its place, as Telegram sends before the last expires). For trying an
// application on it, FAKE_TDJSON_ACCOUNTS seeds accounts
// ("phone:First:username:password;..."), and an account called "echobot"
// answers every message with "echo: <text>" (the word "reactions" with
// several people's reactions on it). The code is always 12345.
// The number +1 555 9999 is never answered (a network that is down), for the
// provider's step timeout.
// The proxy: addProxy (the `proxy` object, as TDLib 1.8.69 takes it),
// disableProxy, getProxies, removeProxy and setNetworkType, kept per database
// directory as TDLib keeps them in its database, and held until the
// parameters are in when they come before them. A proxy on port 1 is refused
// (a TDLib that does not take one). fakeProxyState (td_execute, a database
// directory) says what is kept; a signed-in client is told the connection
// state that follows (connecting to the proxy, ready, waiting for the network).
// fakeFailDownloads (td_execute, count): that many downloadFile requests
// from now are answered with an error and download nothing.
// A photo (inputMessagePhoto) is refused as Telegram refuses one. By the
// numbers handed over: a width and height that sum to more than 10000, or a
// shape of more than 20 to 1, fail with PHOTO_INVALID_DIMENSIONS once the
// message was made (updateMessageSendFailed). And when asked to -
// fakeRefusePhotos (td_execute: how "answer" | "update" | "", count, -1 for
// every one) or FAKE_TDJSON_REFUSE_PHOTOS=answer|update for an application:
// "answer" fails sendMessage itself, as TDLib's own check of the file does
// ("... is too big for a photo"); "update" fails it afterwards, as the
// server does.
// Reports: reportChat as Telegram leads one - no option yet: the reasons
// (Spam, Other); Spam needs the messages, and with them is made; Other asks
// for words (required). fakeLastReport (td_execute) gives the last one made:
// its chat (in the reporter's view), option, message ids and text.
// Reactions: fakeSetReactions (td_execute: message_id, reactions - each
// {emoji, count}, an emoji of "paid" for Telegram's paid star, of "custom"
// for a custom emoji) puts them on a message, kept in its interaction_info,
// and tells every member (updateMessageInteractionInfo), as a channel's
// readers reacting do. An account reacts itself with addMessageReaction and
// removeMessageReaction: one reaction each, a new one in the place of the
// last (as without Premium), is_chosen on its own, and refused as TDLib
// refuses them - the paid star, and an emoji that is neither on the message
// nor among those getMessageAvailableReactions lists.
// Version: 0.1.16 - editMessageCaption; editMessageText refuses a media message, as Telegram does
// Version: 0.1.15 - the main block list: setMessageSenderBlockList, getBlockedMessageSenders
// Version: 0.1.14 - reportChat in Telegram's steps (a reason, a text, the messages); fakeLastReport
// Version: 0.1.13 - bans: banChatMember (the creator's; a supergroup keeps the banned), getSupergroupMembers
//                   with supergroupMembersFilterBanned, setChatMemberStatus left unbanning
// Version: 0.1.12 - addMessageReaction, removeMessageReaction, getMessageAvailableReactions, getMessage
// Version: 0.1.11 - reactions: fakeSetReactions, interaction_info and updateMessageInteractionInfo
// Version: 0.1.10 - a media message's file and details read where TDLib 1.8.65 and later read them, inside
//                   inputPhoto / inputVideo / inputDocument / inputVoiceNote; anywhere else the file is
//                   missing ("400 InputFile is not specified", as TDLib 1.8.69 answered ChatCube)
// Version: 0.1.9 - a photo refused as Telegram refuses one: by its numbers (a width and height that sum
//                  to more than 10000, or more than 20 to 1), and when asked to - fakeRefusePhotos
//                  (td_execute: how, count) or FAKE_TDJSON_REFUSE_PHOTOS - at once ("answer": TDLib's
//                  own check) or after the message was made ("update": updateMessageSendFailed)
// Version: 0.1.8 - fakeFailDownloads (td_execute, count): the next downloadFile requests fail, as a
//                  connection that dropped
// Version: 0.1.7 - the proxy requests and setNetworkType; fakeProxyState
// Version: 0.1.6 - supergroups: fakeCreateSupergroup (td_execute), chatTypeSupergroup with TDLib's -100... ids,
//                  getSupergroupMembers a page at a time, updateSupergroupFullInfo with the member count
// Version: 0.1.5 - a basic group after it is made: setChatTitle, addChatMembers, setChatMemberStatus (left;
//                  the creator alone takes others out), leaveChat, deleteChatHistory (the chat off the
//                  deleter's list; the history stays), getBasicGroupFullInfo and updateBasicGroupFullInfo
// Version: 0.1.4 - files: profile photos, photos, videos and documents sent, downloadFile and updateFile
// Version: 0.1.3 - sign-in by QR code (requestQrCodeAuthentication, scanned and refreshed through td_execute)
// Version: 0.1.2 - the code to the app first, by SMS on resendAuthenticationCode (as Telegram does)
// Version: 0.1.1 - a phone number whose code never comes
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#if defined(_WIN32)
#define FAKE_TD_EXPORT extern "C" __declspec(dllexport)
#else
#define FAKE_TD_EXPORT extern "C" __attribute__((visibility("default")))
#endif

using UltraCanvas::JSONValue;

namespace {

const char* const kCode = "12345";

// The reactions a message takes, the most used first (as TDLib writes them:
// the heart without the variation selector that makes it a coloured one).
const std::vector<const char*> kAvailableReactions = {
    "\xF0\x9F\x91\x8D", "\xE2\x9D\xA4", "\xF0\x9F\x94\xA5", "\xF0\x9F\xA5\xB0", "\xF0\x9F\x91\x8F",
    "\xF0\x9F\x98\x81", "\xF0\x9F\xA4\x94", "\xF0\x9F\x98\xB1", "\xF0\x9F\x91\x8E", "\xF0\x9F\xA4\xAF",
    "\xF0\x9F\xA4\xAC", "\xF0\x9F\x98\xA2", "\xF0\x9F\x8E\x89", "\xF0\x9F\xA4\xA9", "\xF0\x9F\xA4\xAE",
    "\xF0\x9F\x92\xA9", "\xF0\x9F\x99\x8F", "\xF0\x9F\x91\x8C", "\xF0\x9F\x95\x8A", "\xF0\x9F\xA4\xA1",
    "\xF0\x9F\x8E\x83", "\xF0\x9F\x8D\x8C", "\xE2\x9C\x8D", "\xE2\x9A\xA1"};

struct Account {
    int64_t     id = 0;
    std::string phone;          // digits only
    std::string firstName;
    std::string lastName;
    std::string username;
    std::string password;       // "" = no two-step verification
    int32_t     photoFile = 0;  // the profile photo's file; 0 = none
    std::vector<int64_t> blocked;   // the main block list (setMessageSenderBlockList), oldest first
};

// A file Telegram holds: its path on the sender's disk, which is where a
// download "puts" it too (nothing is copied).
struct FileRec {
    int32_t     id = 0;
    std::string path;
    int64_t     size = 0;
    std::set<int64_t> downloadedBy; // the users whose devices have it (TDLib's database keeps it per account)
};

struct Message {
    int64_t     id = 0;
    int64_t     sender = 0;
    int64_t     date = 0;
    int64_t     editDate = 0;
    int64_t     replyTo = 0;
    std::string text;           // the text, or a media message's caption
    std::string service;        // "" = text; else the content's @type
    std::string title;
    std::string media;          // "" = text; messagePhoto / messageVideo / messageDocument
    std::string fileName;
    int32_t     file = 0;       // the media's file
    int32_t     thumbnail = 0;  // a video's preview picture
    int64_t     duration = 0;   // a voice note's seconds
    int64_t     width = 0;      // a photo's size as its sender gave it (0: the fake's own 800 x 600)
    int64_t     height = 0;
    std::vector<std::pair<std::string, int64_t>> reactions; // emoji ("paid", "custom") -> how many
    std::map<int64_t, std::string> reacted;                 // account -> the one of them it gave
};

struct ChatRec {
    int64_t     groupId = 0;    // 0 = private
    int64_t     creator = 0;    // a group's
    bool        super = false;  // a supergroup (its chat id -100..., getSupergroupMembers), not a basic group
    std::string title;
    std::vector<int64_t> members;
    std::vector<int64_t> banned;            // a supergroup's (banChatMember): kept out until unbanned
    std::vector<Message> messages;          // oldest first
    std::map<int64_t, int64_t> lastRead;    // member -> read up to
};

// A proxy TDLib's database keeps (addProxy).
struct ProxyRec {
    int32_t     id = 0;
    std::string server;
    int64_t     port = 0;
    std::string type;           // proxyTypeSocks5 / proxyTypeHttp
    std::string username;
    std::string password;
    bool        enabled = false;
};

// What a database directory keeps of the network: the proxies, and - for the
// tests - how it was last told.
struct NetworkRec {
    std::vector<ProxyRec> proxies;
    int32_t     nextProxy = 1;
    bool        early = false;  // the last addProxy / disableProxy came before the parameters
    int         tellings = 0;   // addProxy and disableProxy so far
    std::string type = "networkTypeOther";
};

struct Client {
    int         id = 0;
    bool        started = false;
    bool        closed = false;
    bool        codeBySms = false;       // after resendAuthenticationCode
    std::string loginToken;              // the QR code's, while authorizationStateWaitOtherDeviceConfirmation
    std::string state;
    std::string databaseDir;
    std::string databaseKey;
    std::string phone;
    int64_t     user = 0;
    std::set<int64_t> knownUsers;
    std::set<int64_t> announced;            // chat ids (in its view) it has had updateNewChat for
    bool        allLoaded = false;
    std::vector<JSONValue> early;           // the network's requests that came before the parameters
};

struct Server {
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<std::string> out;
    std::map<int64_t, Account> accounts;
    std::map<std::string, std::pair<std::string, int64_t>> sessions;    // database dir -> key, user
    std::map<std::string, NetworkRec> networks;                         // database dir -> its proxies
    std::map<std::string, ChatRec> chats;   // "p:<low>:<high>" or "g:<id>"
    std::map<int, Client> clients;
    std::map<int32_t, FileRec> files;
    int32_t nextFile = 1;
    int failDownloads = 0;      // downloadFile requests still to be refused (fakeFailDownloads)
    JSONValue lastReport;       // the last report made (fakeLastReport)
    std::string refusePhotos;   // "answer" / "update": how photos are refused (fakeRefusePhotos), "" not at all
    int refusePhotosLeft = 0;   // how many more (-1: every one)
    int nextClient = 1;
    int64_t nextUser = 1000;
    int64_t nextMessage = 1;
    int64_t nextTemp = 1;
    int64_t nextGroup = 500;
    int64_t nextToken = 1;
    int64_t clock = 1700000000;
};

void Seed(Server& server);

Server& S() {
    static Server server;
    static bool seeded = (Seed(server), true);
    (void)seeded;
    return server;
}

JSONValue Obj(const char* type) {
    JSONValue o = JSONValue::MakeObject();
    o.Set("@type", JSONValue(type));
    return o;
}

std::string Digits(const std::string& s) {
    std::string d;
    for (char c : s) {
        if (c >= '0' && c <= '9') d += c;
    }
    return d;
}

std::string BaseName(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// ---- files (server mutex held) ---------------------------------------------------

int32_t NewFile(const std::string& path, int64_t size, int64_t owner) {
    FileRec f;
    f.id = S().nextFile++;
    f.path = path;
    f.size = size;
    if (owner) f.downloadedBy.insert(owner);
    S().files[f.id] = f;
    return f.id;
}

// The file as TDLib describes it to `viewer`: the path once that account has it.
JSONValue FileObject(int32_t id, int64_t viewer) {
    JSONValue o = Obj("file");
    auto it = S().files.find(id);
    if (it == S().files.end()) return o;
    const FileRec& f = it->second;
    const bool here = viewer && f.downloadedBy.count(viewer);
    o.Set("id", JSONValue(f.id));
    o.Set("size", JSONValue(f.size));
    o.Set("expected_size", JSONValue(f.size));
    JSONValue local = Obj("localFile");
    local.Set("path", JSONValue(here ? f.path : std::string()));
    local.Set("can_be_downloaded", JSONValue(true));
    local.Set("can_be_deleted", JSONValue(here));
    local.Set("is_downloading_active", JSONValue(false));
    local.Set("is_downloading_completed", JSONValue(here));
    local.Set("download_offset", JSONValue(0));
    local.Set("downloaded_prefix_size", JSONValue(here ? f.size : 0));
    local.Set("downloaded_size", JSONValue(here ? f.size : 0));
    o.Set("local", local);
    JSONValue remote = Obj("remoteFile");
    remote.Set("id", JSONValue("remote-" + std::to_string(f.id)));
    remote.Set("unique_id", JSONValue("unique-" + std::to_string(f.id)));
    remote.Set("is_uploading_active", JSONValue(false));
    remote.Set("is_uploading_completed", JSONValue(true));
    remote.Set("uploaded_size", JSONValue(f.size));
    o.Set("remote", remote);
    return o;
}

JSONValue PhotoInfo(const char* type, int32_t file, int64_t viewer) {
    JSONValue p = Obj(type);
    p.Set("small", FileObject(file, viewer));
    p.Set("big", FileObject(file, viewer));
    p.Set("has_animation", JSONValue(false));
    p.Set("is_personal", JSONValue(false));
    return p;
}

JSONValue Formatted(const std::string& text) {
    JSONValue t = Obj("formattedText");
    t.Set("text", JSONValue(text));
    t.Set("entities", JSONValue::MakeArray());
    return t;
}

void Seed(Server& server) {
    if (const char* refuse = std::getenv("FAKE_TDJSON_REFUSE_PHOTOS")) {
        server.refusePhotos = refuse;
        server.refusePhotosLeft = -1;
    }
    const char* env = std::getenv("FAKE_TDJSON_ACCOUNTS");
    std::string list = env ? env : "";
    size_t at = 0;
    while (at < list.size()) {
        size_t end = list.find(';', at);
        if (end == std::string::npos) end = list.size();
        std::vector<std::string> f;
        size_t from = at;
        for (size_t i = at; i <= end; ++i) {
            if (i == end || list[i] == ':') {
                f.push_back(list.substr(from, i - from));
                from = i + 1;
            }
        }
        if (f.size() >= 2) {
            Account a;
            a.id = server.nextUser++;
            a.phone = Digits(f[0]);
            a.firstName = f[1];
            a.username = f.size() > 2 ? f[2] : std::string();
            a.password = f.size() > 3 ? f[3] : std::string();
            server.accounts[a.id] = a;
        }
        at = end + 1;
    }
}

// ---- server mutex held ----------------------------------------------------------

void Push(Client& c, JSONValue o) {
    if (c.closed) return;
    o.Set("@client_id", JSONValue(c.id));
    S().out.push_back(UltraCanvas::JSON::Serialize(o));
    S().ready.notify_all();
}

void Answer(Client& c, const std::string& extra, JSONValue o) {
    if (!extra.empty()) o.Set("@extra", JSONValue(extra));
    Push(c, std::move(o));
}

JSONValue Error(int code, const std::string& message) {
    JSONValue e = Obj("error");
    e.Set("code", JSONValue(code));
    e.Set("message", JSONValue(message));
    return e;
}

void State(Client& c, const char* state, JSONValue extra = JSONValue()) {
    c.state = state;
    JSONValue s = extra.IsObject() ? extra : JSONValue::MakeObject();
    s.Set("@type", JSONValue(state));
    JSONValue u = Obj("updateAuthorizationState");
    u.Set("authorization_state", s);
    Push(c, u);
}

std::vector<Client*> ClientsOf(int64_t user) {
    std::vector<Client*> out;
    for (auto& entry : S().clients) {
        if (entry.second.user == user && !entry.second.closed && entry.second.state == "authorizationStateReady")
            out.push_back(&entry.second);
    }
    return out;
}

JSONValue UserObject(const Account& a, int64_t viewer) {
    JSONValue u = Obj("user");
    u.Set("id", JSONValue(a.id));
    u.Set("first_name", JSONValue(a.firstName));
    u.Set("last_name", JSONValue(a.lastName));
    if (a.photoFile) {
        JSONValue photo = PhotoInfo("profilePhoto", a.photoFile, viewer);
        photo.Set("id", JSONValue(static_cast<int64_t>(a.photoFile)));
        u.Set("profile_photo", photo);
    }
    JSONValue names = Obj("usernames");
    JSONValue active = JSONValue::MakeArray();
    if (!a.username.empty()) active.Append(JSONValue(a.username));
    names.Set("active_usernames", active);
    names.Set("disabled_usernames", JSONValue::MakeArray());
    names.Set("editable_username", JSONValue(a.username));
    u.Set("usernames", names);
    u.Set("phone_number", JSONValue(a.phone));
    JSONValue status = Obj(ClientsOf(a.id).empty() ? "userStatusOffline" : "userStatusOnline");
    if (ClientsOf(a.id).empty()) status.Set("was_online", JSONValue(S().clock));
    else status.Set("expires", JSONValue(S().clock + 300));
    u.Set("status", status);
    u.Set("type", Obj("userTypeRegular"));
    return u;
}

void KnowUser(Client& c, int64_t user) {
    if (c.knownUsers.count(user) || !S().accounts.count(user)) return;
    c.knownUsers.insert(user);
    JSONValue u = Obj("updateUser");
    u.Set("user", UserObject(S().accounts[user], c.user));
    Push(c, u);
}

std::string PrivateKey(int64_t a, int64_t b) {
    return "p:" + std::to_string(std::min(a, b)) + ":" + std::to_string(std::max(a, b));
}

// The chat's id as `viewer` sees it: the other person's id, or -group.
// TDLib's supergroup and channel chat ids are -100 followed by the supergroup's id.
constexpr int64_t kSupergroupBase = 1000000000000LL;

int64_t ViewId(const ChatRec& chat, int64_t viewer) {
    if (chat.groupId) return chat.super ? -(kSupergroupBase + chat.groupId) : -chat.groupId;
    for (int64_t m : chat.members) {
        if (m != viewer) return m;
    }
    return viewer;
}

ChatRec* ChatOf(int64_t viewer, int64_t chatId) {
    if (chatId < 0) {
        // A supergroup's id is -100<id> as TDLib has it, a basic group's -<id>.
        const int64_t id = -chatId > kSupergroupBase ? -chatId - kSupergroupBase : -chatId;
        auto it = S().chats.find("g:" + std::to_string(id));
        if (it != S().chats.end() && it->second.super != (-chatId > kSupergroupBase)) return nullptr;
        if (it == S().chats.end()) return nullptr;
        for (int64_t m : it->second.members) {
            if (m == viewer) return &it->second;
        }
        return nullptr;
    }
    if (!S().accounts.count(chatId)) return nullptr;
    ChatRec& chat = S().chats[PrivateKey(viewer, chatId)];
    if (chat.members.empty()) chat.members = viewer == chatId ? std::vector<int64_t>{viewer}
                                                              : std::vector<int64_t>{viewer, chatId};
    return &chat;
}

// A message's messageInteractionInfo: its reactions as TDLib 1.8.69 lists
// them (messageReactions.reactions, each a messageReaction with its type).
JSONValue InteractionInfo(const Message& m, int64_t viewer) {
    const auto own = m.reacted.find(viewer);
    JSONValue list = JSONValue::MakeArray();
    for (const auto& r : m.reactions) {
        JSONValue type;
        if (r.first == "paid") {
            type = Obj("reactionTypePaid");
        } else if (r.first == "custom") {
            type = Obj("reactionTypeCustomEmoji");
            type.Set("custom_emoji_id", JSONValue(static_cast<int64_t>(5368324170671202286)));
        } else {
            type = Obj("reactionTypeEmoji");
            type.Set("emoji", JSONValue(r.first));
        }
        JSONValue reaction = Obj("messageReaction");
        reaction.Set("type", type);
        reaction.Set("total_count", JSONValue(r.second));
        reaction.Set("is_chosen", JSONValue(own != m.reacted.end() && own->second == r.first));
        reaction.Set("recent_sender_ids", JSONValue::MakeArray());
        list.Append(reaction);
    }
    JSONValue reactions = Obj("messageReactions");
    reactions.Set("reactions", list);
    reactions.Set("are_tags", JSONValue(false));
    reactions.Set("paid_reactors", JSONValue::MakeArray());
    reactions.Set("can_get_added_reactions", JSONValue(false));
    JSONValue info = Obj("messageInteractionInfo");
    info.Set("view_count", JSONValue(static_cast<int64_t>(0)));
    info.Set("forward_count", JSONValue(static_cast<int64_t>(0)));
    info.Set("reactions", reactions);
    return info;
}

// A message's reactions changed: every member of its chat is told.
void TellReactions(const ChatRec& chat, const Message& m) {
    for (int64_t member : chat.members) {
        for (Client* other : ClientsOf(member)) {
            JSONValue u = Obj("updateMessageInteractionInfo");
            u.Set("chat_id", JSONValue(ViewId(chat, member)));
            u.Set("message_id", JSONValue(m.id));
            if (!m.reactions.empty()) u.Set("interaction_info", InteractionInfo(m, member));
            Push(*other, u);
        }
    }
}

JSONValue MessageObject(const ChatRec& chat, const Message& m, int64_t viewer, bool pending = false) {
    JSONValue o = Obj("message");
    o.Set("id", JSONValue(m.id));
    JSONValue sender = Obj("messageSenderUser");
    sender.Set("user_id", JSONValue(m.sender));
    o.Set("sender_id", sender);
    o.Set("chat_id", JSONValue(ViewId(chat, viewer)));
    if (pending) o.Set("sending_state", Obj("messageSendingStatePending"));
    o.Set("is_outgoing", JSONValue(m.sender == viewer));
    o.Set("date", JSONValue(m.date));
    o.Set("edit_date", JSONValue(m.editDate));
    if (m.replyTo) {
        JSONValue reply = Obj("messageReplyToMessage");
        reply.Set("chat_id", JSONValue(ViewId(chat, viewer)));
        reply.Set("message_id", JSONValue(m.replyTo));
        o.Set("reply_to", reply);
    }
    JSONValue content;
    if (m.media == "messagePhoto") {
        content = Obj("messagePhoto");
        JSONValue photo = Obj("photo");
        photo.Set("has_stickers", JSONValue(false));
        JSONValue sizes = JSONValue::MakeArray();
        const char* types[] = {"m", "x"};
        for (int i = 0; i < 2; ++i) {
            JSONValue size = Obj("photoSize");
            size.Set("type", JSONValue(types[i]));
            size.Set("photo", FileObject(m.file, viewer));
            const bool given = i == 1 && m.width > 0 && m.height > 0;
            size.Set("width", JSONValue(given ? m.width : static_cast<int64_t>(i == 0 ? 320 : 800)));
            size.Set("height", JSONValue(given ? m.height : static_cast<int64_t>(i == 0 ? 240 : 600)));
            size.Set("progressive_sizes", JSONValue::MakeArray());
            sizes.Append(size);
        }
        photo.Set("sizes", sizes);
        content.Set("photo", photo);
        content.Set("caption", Formatted(m.text));
        content.Set("is_secret", JSONValue(false));
    } else if (m.media == "messageVideo") {
        content = Obj("messageVideo");
        JSONValue video = Obj("video");
        video.Set("duration", JSONValue(12));
        video.Set("width", JSONValue(640));
        video.Set("height", JSONValue(360));
        video.Set("file_name", JSONValue(m.fileName));
        video.Set("mime_type", JSONValue("video/mp4"));
        video.Set("has_stickers", JSONValue(false));
        video.Set("supports_streaming", JSONValue(true));
        JSONValue thumbnail = Obj("thumbnail");
        thumbnail.Set("format", Obj("thumbnailFormatJpeg"));
        thumbnail.Set("width", JSONValue(320));
        thumbnail.Set("height", JSONValue(180));
        thumbnail.Set("file", FileObject(m.thumbnail, viewer));
        video.Set("thumbnail", thumbnail);
        video.Set("video", FileObject(m.file, viewer));
        content.Set("video", video);
        content.Set("caption", Formatted(m.text));
        content.Set("is_secret", JSONValue(false));
    } else if (m.media == "messageVoiceNote") {
        content = Obj("messageVoiceNote");
        JSONValue voice = Obj("voiceNote");
        voice.Set("duration", JSONValue(m.duration));
        voice.Set("waveform", JSONValue(""));
        voice.Set("mime_type", JSONValue("audio/ogg"));
        voice.Set("voice", FileObject(m.file, viewer));
        content.Set("voice_note", voice);
        content.Set("caption", Formatted(m.text));
        content.Set("is_listened", JSONValue(false));
    } else if (m.media == "messageDocument") {
        content = Obj("messageDocument");
        JSONValue document = Obj("document");
        document.Set("file_name", JSONValue(m.fileName));
        document.Set("mime_type", JSONValue("application/octet-stream"));
        document.Set("document", FileObject(m.file, viewer));
        content.Set("document", document);
        content.Set("caption", Formatted(m.text));
    } else if (m.service.empty()) {
        content = Obj("messageText");
        content.Set("text", Formatted(m.text));
    } else {
        content = Obj(m.service.c_str());
        content.Set("title", JSONValue(m.title));
        JSONValue ids = JSONValue::MakeArray();
        for (int64_t u : chat.members) {
            if (u != m.sender) ids.Append(JSONValue(u));
        }
        content.Set("member_user_ids", ids);
    }
    o.Set("content", content);
    if (!m.reactions.empty()) o.Set("interaction_info", InteractionInfo(m, viewer));
    return o;
}

JSONValue Positions(const ChatRec& chat) {
    JSONValue list = JSONValue::MakeArray();
    if (chat.messages.empty()) return list;
    JSONValue p = Obj("chatPosition");
    p.Set("list", Obj("chatListMain"));
    // int64: a string, as TDLib sends it.
    p.Set("order", JSONValue(std::to_string(chat.messages.back().date * 100000 + chat.messages.back().id % 100000)));
    p.Set("is_pinned", JSONValue(false));
    list.Append(p);
    return list;
}

JSONValue ChatObject(const ChatRec& chat, int64_t viewer) {
    JSONValue o = Obj("chat");
    o.Set("id", JSONValue(ViewId(chat, viewer)));
    if (chat.groupId) {
        JSONValue t = Obj(chat.super ? "chatTypeSupergroup" : "chatTypeBasicGroup");
        t.Set(chat.super ? "supergroup_id" : "basic_group_id", JSONValue(chat.groupId));
        if (chat.super) t.Set("is_channel", JSONValue(false));
        o.Set("type", t);
        o.Set("title", JSONValue(chat.title));
    } else {
        JSONValue t = Obj("chatTypePrivate");
        const int64_t peer = ViewId(chat, viewer);
        t.Set("user_id", JSONValue(peer));
        o.Set("type", t);
        const Account& a = S().accounts[peer];
        o.Set("title", JSONValue(a.firstName + (a.lastName.empty() ? "" : " " + a.lastName)));
        if (a.photoFile) o.Set("photo", PhotoInfo("chatPhotoInfo", a.photoFile, viewer));
    }
    o.Set("positions", JSONValue::MakeArray());     // they follow in updateChatLastMessage
    int unread = 0;
    const int64_t read = chat.lastRead.count(viewer) ? chat.lastRead.at(viewer) : 0;
    int64_t othersRead = 0;
    for (const auto& r : chat.lastRead) {
        if (r.first != viewer) othersRead = std::max(othersRead, r.second);
    }
    for (const auto& m : chat.messages) {
        if (m.sender != viewer && m.id > read) ++unread;
    }
    o.Set("unread_count", JSONValue(unread));
    o.Set("last_read_inbox_message_id", JSONValue(read));
    o.Set("last_read_outbox_message_id", JSONValue(othersRead));
    return o;
}

void Announce(Client& c, const ChatRec& chat) {
    const int64_t view = ViewId(chat, c.user);
    for (int64_t m : chat.members) KnowUser(c, m);
    if (!c.announced.count(view)) {
        c.announced.insert(view);
        JSONValue u = Obj("updateNewChat");
        u.Set("chat", ChatObject(chat, c.user));
        Push(c, u);
    }
    if (!chat.messages.empty()) {
        JSONValue u = Obj("updateChatLastMessage");
        u.Set("chat_id", JSONValue(view));
        u.Set("last_message", MessageObject(chat, chat.messages.back(), c.user));
        u.Set("positions", Positions(chat));
        Push(c, u);
    }
}

// A basic group's members and creator, as getBasicGroupFullInfo answers.
JSONValue BasicGroupFullInfo(const ChatRec& chat) {
    JSONValue o = Obj("basicGroupFullInfo");
    o.Set("description", JSONValue(""));
    o.Set("creator_user_id", JSONValue(chat.creator));
    JSONValue members = JSONValue::MakeArray();
    for (int64_t m : chat.members) {
        JSONValue member = Obj("chatMember");
        JSONValue sender = Obj("messageSenderUser");
        sender.Set("user_id", JSONValue(m));
        member.Set("member_id", sender);
        member.Set("status", Obj(m == chat.creator ? "chatMemberStatusCreator" : "chatMemberStatusMember"));
        members.Append(member);
    }
    o.Set("members", members);
    return o;
}

// Everyone in the group hears of its members (as TDLib does once the full
// info was asked for), and of everyone in it.
void GroupInfoChanged(const ChatRec& chat) {
    for (int64_t member : chat.members) {
        for (Client* other : ClientsOf(member)) {
            for (int64_t m : chat.members) KnowUser(*other, m);
            if (chat.super) {
                // A supergroup's full info has the count; the members are asked for.
                JSONValue u = Obj("updateSupergroupFullInfo");
                u.Set("supergroup_id", JSONValue(chat.groupId));
                JSONValue info = Obj("supergroupFullInfo");
                info.Set("member_count", JSONValue(static_cast<int64_t>(chat.members.size())));
                u.Set("supergroup_full_info", info);
                Push(*other, u);
                continue;
            }
            JSONValue u = Obj("updateBasicGroupFullInfo");
            u.Set("basic_group_id", JSONValue(chat.groupId));
            u.Set("basic_group_full_info", BasicGroupFullInfo(chat));
            Push(*other, u);
        }
    }
}

// The chat off `user`'s list (left, taken out, deleted): order 0.
void OffTheList(const ChatRec& chat, int64_t user) {
    for (Client* other : ClientsOf(user)) {
        JSONValue u = Obj("updateChatPosition");
        u.Set("chat_id", JSONValue(ViewId(chat, user)));
        JSONValue p = Obj("chatPosition");
        p.Set("list", Obj("chatListMain"));
        p.Set("order", JSONValue("0"));
        p.Set("is_pinned", JSONValue(false));
        u.Set("position", p);
        Push(*other, u);
    }
}

void PresenceChanged(int64_t user) {
    for (auto& entry : S().clients) {
        Client& c = entry.second;
        if (c.closed || c.user == user || !c.knownUsers.count(user) || c.state != "authorizationStateReady") continue;
        JSONValue u = Obj("updateUserStatus");
        u.Set("user_id", JSONValue(user));
        u.Set("status", UserObject(S().accounts[user], 0)["status"]);
        Push(c, u);
    }
}

void SignedIn(Client& c, int64_t user) {
    c.user = user;
    S().sessions[c.databaseDir] = {c.databaseKey, user};
    KnowUser(c, user);
    State(c, "authorizationStateReady");
    PresenceChanged(user);
}

void Deliver(ChatRec& chat, const Message& m, int64_t exceptClient) {
    for (int64_t member : chat.members) {
        for (Client* other : ClientsOf(member)) {
            if (other->id == exceptClient) continue;
            Announce(*other, chat);
            JSONValue u = Obj("updateNewMessage");
            u.Set("message", MessageObject(chat, m, member));
            Push(*other, u);
        }
    }
}

// The code info Telegram sends: to the app the number is signed in on first,
// with SMS as the next way; by SMS once asked for, with no way after that.
void CodeSent(Client& c) {
    JSONValue info = Obj("authenticationCodeInfo");
    info.Set("phone_number", JSONValue("+" + c.phone));
    JSONValue how = Obj(c.codeBySms ? "authenticationCodeTypeSms" : "authenticationCodeTypeTelegramMessage");
    how.Set("length", JSONValue(5));
    info.Set("type", how);
    if (!c.codeBySms) {
        JSONValue next = Obj("authenticationCodeTypeSms");
        next.Set("length", JSONValue(5));
        info.Set("next_type", next);
    }
    JSONValue extraState = JSONValue::MakeObject();
    extraState.Set("code_info", info);
    State(c, "authorizationStateWaitCode", extraState);
}

// A sign-in by QR code: the link Telegram gives (tg://login?token=...), a
// fresh one each time.
void LoginTokenMade(Client& c) {
    c.loginToken = "fake" + std::to_string(S().nextToken++);
    JSONValue extraState = JSONValue::MakeObject();
    extraState.Set("link", JSONValue("tg://login?token=" + c.loginToken));
    State(c, "authorizationStateWaitOtherDeviceConfirmation", extraState);
}

// What follows a number or a QR code Telegram accepts: the two-step password
// when the account has one, else signed in; a number Telegram does not know
// registers (a code) or is refused (a QR code: only a signed-in app scans).
void AccountFound(Client& c, bool byQrCode) {
    for (auto& a : S().accounts) {
        if (a.second.phone != c.phone) continue;
        if (!a.second.password.empty()) {
            JSONValue s = JSONValue::MakeObject();
            s.Set("password_hint", JSONValue("the usual"));
            s.Set("has_recovery_email_address", JSONValue(false));
            return State(c, "authorizationStateWaitPassword", s);
        }
        return SignedIn(c, a.first);
    }
    if (byQrCode) return State(c, "authorizationStateWaitPhoneNumber");
    State(c, "authorizationStateWaitRegistration");
}

// ---- the network -------------------------------------------------------------------

bool IsNetworkRequest(const std::string& type) {
    return type == "addProxy" || type == "disableProxy" || type == "getProxies" || type == "removeProxy" ||
           type == "setNetworkType";
}

JSONValue AddedProxy(const ProxyRec& p) {
    JSONValue type = Obj(p.type.c_str());
    type.Set("username", JSONValue(p.username));
    type.Set("password", JSONValue(p.password));
    if (p.type == "proxyTypeHttp") type.Set("http_only", JSONValue(false));
    JSONValue proxy = Obj("proxy");
    proxy.Set("server", JSONValue(p.server));
    proxy.Set("port", JSONValue(p.port));
    proxy.Set("type", type);
    JSONValue added = Obj("addedProxy");
    added.Set("id", JSONValue(p.id));
    added.Set("last_used_date", JSONValue(0));
    added.Set("is_enabled", JSONValue(p.enabled));
    added.Set("comment", JSONValue(""));
    added.Set("proxy", proxy);
    return added;
}

// What TDLib says of its connection, to a client that is signed in.
void Connection(Client& c, const char* state) {
    if (c.state != "authorizationStateReady") return;
    JSONValue u = Obj("updateConnectionState");
    u.Set("state", Obj(state));
    Push(c, u);
}

// The database directory is known: `early` when the request waited for it.
void HandleNetwork(Client& c, const JSONValue& r, bool early) {
    const std::string type = r["@type"].GetString();
    const std::string extra = r["@extra"].GetString();
    NetworkRec& net = S().networks[c.databaseDir];
    const bool online = net.type != "networkTypeNone";
    if (type == "addProxy") {
        const JSONValue& given = r["proxy"];
        if (!given.IsObject()) return Answer(c, extra, Error(400, "Proxy must be non-empty"));
        ProxyRec p;
        p.server = given["server"].GetString();
        p.port = given["port"].GetInteger(0);
        p.type = given["type"]["@type"].GetString();
        p.username = given["type"]["username"].GetString();
        p.password = given["type"]["password"].GetString();
        if (p.server.empty()) return Answer(c, extra, Error(400, "Server name must be non-empty"));
        if (p.port <= 0 || p.port > 65535) return Answer(c, extra, Error(400, "Wrong port number"));
        if (p.type != "proxyTypeSocks5" && p.type != "proxyTypeHttp") return Answer(c, extra, Error(400, "Wrong proxy type"));
        if (p.port == 1) return Answer(c, extra, Error(400, "The fake takes no proxy on port 1"));
        ++net.tellings;
        net.early = early;
        ProxyRec* kept = nullptr;       // the same one again is the one already there
        for (ProxyRec& q : net.proxies) {
            if (q.server == p.server && q.port == p.port && q.type == p.type && q.username == p.username &&
                q.password == p.password)
                kept = &q;
        }
        if (!kept) {
            p.id = net.nextProxy++;
            net.proxies.push_back(p);
            kept = &net.proxies.back();
        }
        if (r["enable"].GetBoolean(false)) {
            for (ProxyRec& q : net.proxies) q.enabled = false;
            kept->enabled = true;
        }
        Answer(c, extra, AddedProxy(*kept));
        if (kept->enabled && online) {
            Connection(c, "connectionStateConnectingToProxy");
            Connection(c, "connectionStateReady");
        }
        return;
    }
    if (type == "disableProxy") {
        ++net.tellings;
        net.early = early;
        bool was = false;
        for (ProxyRec& q : net.proxies) {
            was = was || q.enabled;
            q.enabled = false;
        }
        Answer(c, extra, Obj("ok"));
        if (was && online) {
            Connection(c, "connectionStateConnecting");
            Connection(c, "connectionStateReady");
        }
        return;
    }
    if (type == "getProxies") {
        JSONValue list = JSONValue::MakeArray();
        for (const ProxyRec& q : net.proxies) list.Append(AddedProxy(q));
        JSONValue answer = Obj("addedProxies");
        answer.Set("proxies", list);
        return Answer(c, extra, answer);
    }
    if (type == "removeProxy") {
        const int64_t id = r["proxy_id"].GetInteger(0);
        const auto it = std::find_if(net.proxies.begin(), net.proxies.end(), [id](const ProxyRec& q) { return q.id == id; });
        if (it == net.proxies.end()) return Answer(c, extra, Error(400, "Unknown proxy identifier"));
        net.proxies.erase(it);
        return Answer(c, extra, Obj("ok"));
    }
    // setNetworkType
    net.type = r["type"]["@type"].GetString();
    Answer(c, extra, Obj("ok"));
    Connection(c, net.type == "networkTypeNone" ? "connectionStateWaitingForNetwork" : "connectionStateReady");
}

// ---- requests ----------------------------------------------------------------------

void Handle(Client& c, const JSONValue& r) {
    const std::string type = r["@type"].GetString();
    const std::string extra = r["@extra"].GetString();
    if (!c.started) {
        c.started = true;
        State(c, "authorizationStateWaitTdlibParameters");
    }
    auto ok = [&]() { Answer(c, extra, Obj("ok")); };
    auto fail = [&](int code, const std::string& m) { Answer(c, extra, Error(code, m)); };
    const bool ready = c.state == "authorizationStateReady";

    if (type == "getOption") {
        JSONValue v = Obj("optionValueString");
        v.Set("value", JSONValue("fake"));
        return Answer(c, extra, v);
    }
    if (IsNetworkRequest(type)) {
        // Before the parameters TDLib keeps these, and answers once they are in.
        if (c.state == "authorizationStateWaitTdlibParameters") {
            c.early.push_back(r);
            return;
        }
        return HandleNetwork(c, r, false);
    }
    if (type == "close") {
        ok();
        const int64_t user = c.user;
        State(c, "authorizationStateClosing");
        State(c, "authorizationStateClosed");
        c.closed = true;
        if (user) PresenceChanged(user);
        return;
    }
    if (type == "setTdlibParameters") {
        if (c.state != "authorizationStateWaitTdlibParameters") return fail(400, "Unexpected setTdlibParameters");
        if (r["api_id"].GetInteger(0) <= 0 || r["api_hash"].GetString().empty())
            return fail(400, "Valid api_id must be provided");
        c.databaseDir = r["database_directory"].GetString();
        c.databaseKey = r["database_encryption_key"].GetString();
        std::error_code ec;     // TDLib makes its directory
        std::filesystem::create_directories(UltraCanvas::PathFromUtf8(c.databaseDir), ec);
        auto session = S().sessions.find(c.databaseDir);
        if (session != S().sessions.end() && session->second.first != c.databaseKey)
            return fail(401, "Wrong database encryption key");
        ok();
        // What was kept for the parameters, before anything connects.
        std::vector<JSONValue> early;
        early.swap(c.early);
        for (const JSONValue& kept : early) HandleNetwork(c, kept, true);
        if (session != S().sessions.end()) return SignedIn(c, session->second.second);
        return State(c, "authorizationStateWaitPhoneNumber");
    }
    if (type == "setAuthenticationPhoneNumber") {
        if (c.state != "authorizationStateWaitPhoneNumber") return fail(400, "Unexpected setAuthenticationPhoneNumber");
        c.phone = Digits(r["phone_number"].GetString());
        if (c.phone.size() < 5) return fail(400, "PHONE_NUMBER_INVALID");
        if (c.phone == "15559999") return;      // no answer, ever: the network is down
        ok();
        c.codeBySms = false;
        return CodeSent(c);
    }
    if (type == "resendAuthenticationCode") {
        if (c.state != "authorizationStateWaitCode") return fail(400, "Unexpected resendAuthenticationCode");
        if (c.codeBySms) return fail(400, "SEND_CODE_UNAVAILABLE");    // no next way left
        ok();
        c.codeBySms = true;
        return CodeSent(c);
    }
    if (type == "requestQrCodeAuthentication") {
        // The states TDLib takes it in: instead of the number, or of a code,
        // a password, a name (not while a QR code already waits).
        if (c.state != "authorizationStateWaitPhoneNumber" && c.state != "authorizationStateWaitCode" &&
            c.state != "authorizationStateWaitPassword" && c.state != "authorizationStateWaitRegistration")
            return fail(400, "Call to requestQrCodeAuthentication unexpected");
        ok();
        c.phone.clear();
        return LoginTokenMade(c);
    }
    if (type == "checkAuthenticationCode") {
        if (c.state != "authorizationStateWaitCode") return fail(400, "Unexpected checkAuthenticationCode");
        if (r["code"].GetString() != kCode) return fail(400, "PHONE_CODE_INVALID");
        ok();
        return AccountFound(c, false);
    }
    if (type == "checkAuthenticationPassword") {
        if (c.state != "authorizationStateWaitPassword") return fail(400, "Unexpected checkAuthenticationPassword");
        for (auto& a : S().accounts) {
            if (a.second.phone != c.phone) continue;
            if (a.second.password != r["password"].GetString()) return fail(400, "PASSWORD_HASH_INVALID");
            ok();
            return SignedIn(c, a.first);
        }
        return fail(400, "No such account");
    }
    if (type == "registerUser") {
        if (c.state != "authorizationStateWaitRegistration") return fail(400, "Unexpected registerUser");
        Account a;
        a.id = S().nextUser++;
        a.phone = c.phone;
        a.firstName = r["first_name"].GetString();
        a.lastName = r["last_name"].GetString();
        S().accounts[a.id] = a;
        ok();
        return SignedIn(c, a.id);
    }
    if (!ready) return fail(401, "Unauthorized");

    if (type == "getMe") return Answer(c, extra, UserObject(S().accounts[c.user], c.user));
    if (type == "loadChats") {
        if (c.allLoaded) return fail(404, "Not Found");
        for (auto& entry : S().chats) {
            ChatRec& chat = entry.second;
            if (std::find(chat.members.begin(), chat.members.end(), c.user) == chat.members.end()) continue;
            if (chat.messages.empty()) continue;
            Announce(c, chat);
        }
        c.allLoaded = true;
        return ok();
    }
    if (type == "getChat") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        Announce(c, *chat);
        return Answer(c, extra, ChatObject(*chat, c.user));
    }
    if (type == "searchPublicChat") {
        for (auto& a : S().accounts) {
            if (a.second.username != r["username"].GetString()) continue;
            ChatRec* chat = ChatOf(c.user, a.first);
            Announce(c, *chat);
            return Answer(c, extra, ChatObject(*chat, c.user));
        }
        return fail(400, "USERNAME_NOT_OCCUPIED");
    }
    if (type == "searchUserByPhoneNumber") {
        const std::string phone = Digits(r["phone_number"].GetString());
        for (auto& a : S().accounts) {
            if (a.second.phone != phone) continue;
            KnowUser(c, a.first);
            return Answer(c, extra, UserObject(a.second, c.user));
        }
        return fail(404, "User not found");
    }
    if (type == "createPrivateChat") {
        ChatRec* chat = ChatOf(c.user, r["user_id"].GetInteger(0));
        if (!chat) return fail(400, "User not found");
        Announce(c, *chat);
        return Answer(c, extra, ChatObject(*chat, c.user));
    }
    if (type == "createNewBasicGroupChat") {
        ChatRec group;
        group.groupId = S().nextGroup++;
        group.creator = c.user;
        group.title = r["title"].GetString();
        group.members.push_back(c.user);
        for (const auto& u : r["user_ids"].GetElements()) {
            if (!S().accounts.count(u.GetInteger(0))) return fail(400, "USER_ID_INVALID");
            group.members.push_back(u.GetInteger(0));
        }
        Message created;
        created.id = (S().nextMessage++) << 20;
        created.sender = c.user;
        created.date = ++S().clock;
        created.service = "messageBasicGroupChatCreate";
        created.title = group.title;
        group.messages.push_back(created);
        ChatRec& stored = S().chats["g:" + std::to_string(group.groupId)] = group;
        Deliver(stored, created, -1);
        JSONValue answer = Obj("createdBasicGroupChat");
        answer.Set("chat_id", JSONValue(-stored.groupId));
        JSONValue failed = Obj("failedToAddMembers");
        failed.Set("failed_to_add_members", JSONValue::MakeArray());
        answer.Set("failed_to_add_members", failed);
        return Answer(c, extra, answer);
    }
    if (type == "getBasicGroupFullInfo") {
        auto it = S().chats.find("g:" + std::to_string(r["basic_group_id"].GetInteger(0)));
        if (it == S().chats.end() || !ChatOf(c.user, -it->second.groupId)) return fail(400, "Group not found");
        return Answer(c, extra, BasicGroupFullInfo(it->second));
    }
    if (type == "getSupergroupMembers") {
        // A page of the members, the creator first, and how many there are.
        auto it = S().chats.find("g:" + std::to_string(r["supergroup_id"].GetInteger(0)));
        if (it == S().chats.end() || !it->second.super || !ChatOf(c.user, ViewId(it->second, c.user)))
            return fail(400, "Supergroup not found");
        const ChatRec& chat = it->second;
        const int64_t offset = std::max<int64_t>(0, r["offset"].GetInteger(0));
        const int64_t limit = std::min<int64_t>(200, std::max<int64_t>(1, r["limit"].GetInteger(200)));
        // The banned instead, for an administrator (the creator here).
        const std::string filter = r["filter"]["@type"].GetString();
        const bool banned = filter == "supergroupMembersFilterBanned";
        if (banned && c.user != chat.creator) return fail(400, "CHAT_ADMIN_REQUIRED");
        if (!banned && filter != "supergroupMembersFilterRecent") return fail(400, "Not supported by the fake");
        const std::vector<int64_t>& listed = banned ? chat.banned : chat.members;
        JSONValue answer = Obj("chatMembers");
        answer.Set("total_count", JSONValue(static_cast<int64_t>(listed.size())));
        JSONValue page = JSONValue::MakeArray();
        for (int64_t i = offset; i < static_cast<int64_t>(listed.size()) && i < offset + limit; ++i) {
            const int64_t m = listed[static_cast<size_t>(i)];
            KnowUser(c, m);
            JSONValue member = Obj("chatMember");
            JSONValue sender = Obj("messageSenderUser");
            sender.Set("user_id", JSONValue(m));
            member.Set("member_id", sender);
            JSONValue status = Obj(banned ? "chatMemberStatusBanned"
                                          : m == chat.creator ? "chatMemberStatusCreator" : "chatMemberStatusMember");
            if (banned) status.Set("banned_until_date", JSONValue(static_cast<int64_t>(0)));
            member.Set("status", status);
            page.Append(member);
        }
        answer.Set("members", page);
        return Answer(c, extra, answer);
    }
    if (type == "setChatTitle") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        if (!chat->groupId) return fail(400, "Chat title can't be changed");
        chat->title = r["title"].GetString();
        ok();
        for (int64_t member : chat->members) {
            for (Client* other : ClientsOf(member)) {
                JSONValue u = Obj("updateChatTitle");
                u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                u.Set("title", JSONValue(chat->title));
                Push(*other, u);
            }
        }
        return;
    }
    if (type == "addChatMembers") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat || !chat->groupId) return fail(400, "Chat not found");
        std::vector<int64_t> added;
        for (const auto& u : r["user_ids"].GetElements()) {
            const int64_t id = u.GetInteger(0);
            if (!S().accounts.count(id)) return fail(400, "USER_ID_INVALID");
            if (std::find(chat->members.begin(), chat->members.end(), id) == chat->members.end()) {
                chat->members.push_back(id);
                added.push_back(id);
            }
        }
        JSONValue answer = Obj("failedToAddMembers");
        answer.Set("failed_to_add_members", JSONValue::MakeArray());
        Answer(c, extra, answer);
        for (int64_t id : added) {
            for (Client* other : ClientsOf(id)) Announce(*other, *chat);
        }
        GroupInfoChanged(*chat);
        return;
    }
    if (type == "setMessageSenderBlockList") {
        // The main list, or none (null): unblocked. A user, not a chat.
        if (r["sender_id"]["@type"].GetString() != "messageSenderUser") return fail(400, "Not supported by the fake");
        const int64_t who = r["sender_id"]["user_id"].GetInteger(0);
        if (!S().accounts.count(who)) return fail(400, "USER_ID_INVALID");
        if (who == c.user) return fail(400, "Can't block self");
        const std::string list = r["block_list"].IsNull() ? std::string() : r["block_list"]["@type"].GetString();
        if (!list.empty() && list != "blockListMain") return fail(400, "Not supported by the fake");
        std::vector<int64_t>& blocked = S().accounts[c.user].blocked;
        auto at = std::find(blocked.begin(), blocked.end(), who);
        if (list.empty() && at != blocked.end()) blocked.erase(at);
        if (!list.empty() && at == blocked.end()) blocked.push_back(who);
        return ok();
    }
    if (type == "getBlockedMessageSenders") {
        if (r["block_list"]["@type"].GetString() != "blockListMain") return fail(400, "Not supported by the fake");
        // The newest first, as Telegram lists them.
        const std::vector<int64_t> blocked = S().accounts[c.user].blocked;
        const int64_t offset = std::max<int64_t>(0, r["offset"].GetInteger(0));
        const int64_t limit = std::min<int64_t>(100, std::max<int64_t>(1, r["limit"].GetInteger(100)));
        JSONValue answer = Obj("messageSenders");
        answer.Set("total_count", JSONValue(static_cast<int64_t>(blocked.size())));
        JSONValue senders = JSONValue::MakeArray();
        for (int64_t i = offset; i < static_cast<int64_t>(blocked.size()) && i < offset + limit; ++i) {
            const int64_t who = blocked[blocked.size() - 1 - static_cast<size_t>(i)];
            KnowUser(c, who);
            JSONValue sender = Obj("messageSenderUser");
            sender.Set("user_id", JSONValue(who));
            senders.Append(sender);
        }
        answer.Set("senders", senders);
        return Answer(c, extra, answer);
    }
    if (type == "reportChat") {
        const int64_t chatId = r["chat_id"].GetInteger(0);
        if (!ChatOf(c.user, chatId)) return fail(400, "Chat not found");
        const std::string option = r["option_id"].GetString();
        const std::string text = r["text"].GetString();
        const auto& ids = r["message_ids"].GetElements();
        const auto made = [&]() {
            JSONValue report = Obj("fakeReport");
            report.Set("chat_id", JSONValue(chatId));
            report.Set("option_id", JSONValue(option));
            report.Set("text", JSONValue(text));
            JSONValue list = JSONValue::MakeArray();
            for (const auto& id : ids) list.Append(JSONValue(id.GetInteger(0)));
            report.Set("message_ids", list);
            S().lastReport = report;
            Answer(c, extra, Obj("reportChatResultOk"));
        };
        // The ids are Telegram's own, base64: "spam" and "other", and the
        // step after "other".
        if (option.empty()) {
            JSONValue answer = Obj("reportChatResultOptionRequired");
            answer.Set("title", JSONValue("Report"));
            JSONValue options = JSONValue::MakeArray();
            for (const auto& [id, words] : {std::pair<const char*, const char*>{"c3BhbQ==", "Spam"},
                                            std::pair<const char*, const char*>{"b3RoZXI=", "Other"}}) {
                JSONValue o = Obj("reportOption");
                o.Set("id", JSONValue(std::string(id)));
                o.Set("text", JSONValue(std::string(words)));
                options.Append(o);
            }
            answer.Set("options", options);
            return Answer(c, extra, answer);
        }
        if (option == "c3BhbQ==") {
            if (ids.empty()) return Answer(c, extra, Obj("reportChatResultMessagesRequired"));
            return made();
        }
        if (option == "b3RoZXI=") {
            JSONValue answer = Obj("reportChatResultTextRequired");
            answer.Set("option_id", JSONValue(std::string("b3RoZXItdGV4dA==")));
            answer.Set("is_optional", JSONValue(false));
            return Answer(c, extra, answer);
        }
        if (option == "b3RoZXItdGV4dA==") {
            if (text.empty()) return fail(400, "Text must be non-empty");
            return made();
        }
        return fail(400, "Option not found");
    }
    if (type == "banChatMember") {
        // Out, and (in a supergroup) kept out until unbanned; the creator's.
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat || !chat->groupId) return fail(400, "Chat not found");
        if (r["member_id"]["@type"].GetString() != "messageSenderUser") return fail(400, "Not supported by the fake");
        const int64_t member = r["member_id"]["user_id"].GetInteger(0);
        if (c.user != chat->creator) return fail(400, "CHAT_ADMIN_REQUIRED");
        if (member == c.user) return fail(400, "USER_ADMIN_INVALID");
        if (!S().accounts.count(member)) return fail(400, "USER_ID_INVALID");
        if (chat->super && std::find(chat->banned.begin(), chat->banned.end(), member) == chat->banned.end())
            chat->banned.push_back(member);
        auto at = std::find(chat->members.begin(), chat->members.end(), member);
        const bool wasIn = at != chat->members.end();
        if (wasIn) chat->members.erase(at);
        ok();
        if (wasIn) {
            OffTheList(*chat, member);
            GroupInfoChanged(*chat);
        }
        return;
    }
    if (type == "setChatMemberStatus") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat || !chat->groupId) return fail(400, "Chat not found");
        if (r["status"]["@type"].GetString() != "chatMemberStatusLeft") return fail(400, "Not supported by the fake");
        const int64_t member = r["member_id"]["user_id"].GetInteger(0);
        if (member != c.user && c.user != chat->creator) return fail(400, "CHAT_ADMIN_REQUIRED");
        // A banned one set to left is unbanned: off the list, free to come back.
        auto ban = std::find(chat->banned.begin(), chat->banned.end(), member);
        if (ban != chat->banned.end()) {
            chat->banned.erase(ban);
            if (std::find(chat->members.begin(), chat->members.end(), member) == chat->members.end()) return ok();
        }
        auto at = std::find(chat->members.begin(), chat->members.end(), member);
        if (at == chat->members.end()) return fail(400, "USER_NOT_PARTICIPANT");
        chat->members.erase(at);
        ok();
        OffTheList(*chat, member);
        GroupInfoChanged(*chat);
        return;
    }
    if (type == "leaveChat") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat || !chat->groupId) return fail(400, "Chat not found");
        chat->members.erase(std::find(chat->members.begin(), chat->members.end(), c.user));
        ok();
        OffTheList(*chat, c.user);
        GroupInfoChanged(*chat);
        return;
    }
    if (type == "deleteChatHistory") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        // The other side keeps theirs (revoke false); this one's list loses the chat.
        ok();
        OffTheList(*chat, c.user);
        return;
    }
    if (type == "sendMessage") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        const JSONValue& content = r["input_message_content"];
        const std::string kind = content["@type"].GetString();
        Message m;
        m.sender = c.user;
        m.date = ++S().clock;
        m.replyTo = r["reply_to"]["message_id"].GetInteger(0);
        // A photo Telegram would not take: refused at once (TDLib's own
        // check), or after the message was made (the server's answer).
        std::string photoRefusal;       // the error an updateMessageSendFailed carries
        // A media message's file and its details: in an object of their own
        // under the content's field of that name (inputPhoto's `photo` ...).
        const char* field = kind == "inputMessagePhoto"       ? "photo"
                          : kind == "inputMessageVideo"       ? "video"
                          : kind == "inputMessageDocument"    ? "document"
                          : kind == "inputMessageVoiceNote"   ? "voice_note"
                                                              : nullptr;
        const JSONValue& media = field ? content[field] : content;
        std::string path;
        if (field) {
            if (media[field]["@type"].GetString() != "inputFileLocal") return fail(400, "InputFile is not specified");
            path = media[field]["path"].GetString();
            if (path.empty()) return fail(400, "File not found");
        }
        if (kind == "inputMessagePhoto") {
            const int64_t w = media["width"].GetInteger(0), h = media["height"].GetInteger(0);
            const bool asked = !S().refusePhotos.empty() && S().refusePhotosLeft != 0;
            if (asked && S().refusePhotosLeft > 0) --S().refusePhotosLeft;
            if (asked && S().refusePhotos == "answer")
                return fail(400, "File \"" + path + "\" is too big for a photo");
            if (asked) photoRefusal = "PHOTO_INVALID_DIMENSIONS";
            else if (w > 0 && h > 0 && (w + h > 10000 || w > 20 * h || h > 20 * w))
                photoRefusal = "PHOTO_INVALID_DIMENSIONS";
        }
        if (kind == "inputMessageText") {
            m.text = content["text"]["text"].GetString();
        } else if (kind == "inputMessageVoiceNote") {
            m.media = "messageVoiceNote";
            m.duration = media["duration"].GetInteger(0);
            m.fileName = BaseName(path);
            m.file = NewFile(path, 1000 + static_cast<int64_t>(path.size()), c.user);
        } else if (kind == "inputMessagePhoto" || kind == "inputMessageVideo" || kind == "inputMessageDocument") {
            // A file of the sender's (inputFileLocal): kept as a file the
            // sender has and the others download; a video gets a preview
            // picture that everyone downloads.
            m.media = kind == "inputMessagePhoto" ? "messagePhoto"
                    : kind == "inputMessageVideo" ? "messageVideo"
                                                  : "messageDocument";
            m.text = content["caption"]["text"].GetString();
            m.fileName = BaseName(path);
            m.file = NewFile(path, 1000 + static_cast<int64_t>(path.size()), c.user);
            if (kind == "inputMessagePhoto") {
                m.width = media["width"].GetInteger(0);
                m.height = media["height"].GetInteger(0);
            }
            if (kind == "inputMessageVideo") m.thumbnail = NewFile(path + ".thumb.jpg", 320, 0);
        } else {
            return fail(400, "Unsupported content");
        }
        // First the message as it goes out (a temporary id), then as sent.
        Message pending = m;
        pending.id = (S().nextTemp++) + 1;
        JSONValue update = Obj("updateNewMessage");
        update.Set("message", MessageObject(*chat, pending, c.user, true));
        Push(c, update);
        Answer(c, extra, MessageObject(*chat, pending, c.user, true));
        if (!photoRefusal.empty()) {
            // Not sent: the message stays with its sender alone, failed,
            // under another id, until it is deleted.
            Message failed = pending;
            failed.id = (S().nextTemp++) + 1;
            JSONValue failure = Obj("updateMessageSendFailed");
            JSONValue failedMessage = MessageObject(*chat, failed, c.user);
            JSONValue state = Obj("messageSendingStateFailed");
            state.Set("error", Error(400, photoRefusal));
            failedMessage.Set("sending_state", state);
            failure.Set("message", failedMessage);
            failure.Set("old_message_id", JSONValue(pending.id));
            failure.Set("error", Error(400, photoRefusal));
            Push(c, failure);
            return;
        }
        m.id = (S().nextMessage++) << 20;
        chat->messages.push_back(m);
        JSONValue done = Obj("updateMessageSendSucceeded");
        done.Set("message", MessageObject(*chat, m, c.user));
        done.Set("old_message_id", JSONValue(pending.id));
        Push(c, done);
        Announce(c, *chat);
        Deliver(*chat, m, c.id);
        // The echo bot answers at once.
        for (int64_t member : chat->members) {
            if (member == c.user || S().accounts[member].username != "echobot") continue;
            Message answer;
            answer.id = (S().nextMessage++) << 20;
            answer.sender = member;
            answer.date = ++S().clock;
            answer.text = "echo: " + m.text;
            answer.replyTo = m.id;
            if (m.text == "reactions")
                answer.reactions = {{"paid", 3}, {kAvailableReactions[19], 33}, {kAvailableReactions[1], 8},
                                    {kAvailableReactions[0], 5}, {"custom", 4}, {kAvailableReactions[18], 1}};
            chat->messages.push_back(answer);
            Deliver(*chat, answer, -1);
        }
        return;
    }
    if (type == "editMessageText" || type == "editMessageCaption") {
        const bool caption = type == "editMessageCaption";
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        for (auto& m : chat->messages) {
            if (m.id != r["message_id"].GetInteger(0)) continue;
            if (m.sender != c.user) return fail(400, "Message can't be edited");
            if (caption && m.media.empty()) return fail(400, "There is no caption in the message to edit");
            if (!caption && !m.media.empty()) return fail(400, "There is no text in the message to edit");
            m.text = caption ? r["caption"]["text"].GetString() : r["input_message_content"]["text"]["text"].GetString();
            m.editDate = ++S().clock;
            for (int64_t member : chat->members) {
                for (Client* other : ClientsOf(member)) {
                    JSONValue u = Obj("updateMessageContent");
                    u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                    u.Set("message_id", JSONValue(m.id));
                    u.Set("new_content", MessageObject(*chat, m, member)["content"]);
                    Push(*other, u);
                }
            }
            return Answer(c, extra, MessageObject(*chat, m, c.user));
        }
        return fail(400, "Message not found");
    }
    if (type == "getMessage") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        for (const auto& m : chat->messages) {
            if (m.id == r["message_id"].GetInteger(0)) return Answer(c, extra, MessageObject(*chat, m, c.user));
        }
        return fail(404, "Not Found");
    }
    if (type == "getMessageAvailableReactions") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        const int64_t perRow = r["row_size"].GetInteger(0);
        if (perRow < 5 || perRow > 25) return fail(400, "Row size must be between 5 and 25");
        // The first row at the top and the rest as popular ones, one of them
        // in both lists; a custom emoji for Premium accounts among them.
        JSONValue top = JSONValue::MakeArray(), popular = JSONValue::MakeArray();
        const auto one = [](JSONValue kind, bool premium) {
            JSONValue o = Obj("availableReaction");
            o.Set("type", kind);
            o.Set("needs_premium", JSONValue(premium));
            return o;
        };
        for (size_t i = 0; i < kAvailableReactions.size(); ++i) {
            JSONValue kind = Obj("reactionTypeEmoji");
            kind.Set("emoji", JSONValue(std::string(kAvailableReactions[i])));
            if (static_cast<int64_t>(i) < perRow) top.Append(one(kind, false));
            if (static_cast<int64_t>(i) + 1 >= perRow) popular.Append(one(kind, false));
        }
        JSONValue custom = Obj("reactionTypeCustomEmoji");
        custom.Set("custom_emoji_id", JSONValue(static_cast<int64_t>(5368324170671202286)));
        popular.Append(one(custom, true));
        JSONValue answer = Obj("availableReactions");
        answer.Set("top_reactions", top);
        answer.Set("recent_reactions", JSONValue::MakeArray());
        answer.Set("popular_reactions", popular);
        answer.Set("allow_custom_emoji", JSONValue(true));
        answer.Set("are_tags", JSONValue(false));
        return Answer(c, extra, answer);
    }
    if (type == "addMessageReaction" || type == "removeMessageReaction") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        const bool add = type == "addMessageReaction";
        const std::string kind = r["reaction_type"]["@type"].GetString();
        if (kind == "reactionTypePaid") return fail(400, "Use addPendingPaidMessageReaction instead");
        const std::string emoji = r["reaction_type"]["emoji"].GetString();
        if (kind != "reactionTypeEmoji" || emoji.empty()) return fail(400, "Invalid reaction specified");
        for (auto& m : chat->messages) {
            if (m.id != r["message_id"].GetInteger(0)) continue;
            const auto there = [&m](const std::string& e) {
                return std::find_if(m.reactions.begin(), m.reactions.end(), [&e](const auto& x) { return x.first == e; });
            };
            auto own = m.reacted.find(c.user);
            if (add) {
                const bool offered = std::find(kAvailableReactions.begin(), kAvailableReactions.end(), emoji) !=
                                     kAvailableReactions.end();
                if (there(emoji) == m.reactions.end() && !offered)
                    return fail(400, "The reaction isn't available for the message");
                if (own != m.reacted.end() && own->second == emoji) return ok();
            } else if (own == m.reacted.end() || own->second != emoji) {
                return ok();
            }
            // The last one gone, whether taken back or replaced.
            if (own != m.reacted.end()) {
                auto last = there(own->second);
                if (last != m.reactions.end() && --last->second <= 0) m.reactions.erase(last);
                m.reacted.erase(own);
            }
            if (add) {
                auto now = there(emoji);
                if (now == m.reactions.end()) m.reactions.emplace_back(emoji, 1);
                else ++now->second;
                m.reacted[c.user] = emoji;
            }
            TellReactions(*chat, m);
            return ok();
        }
        return fail(400, "Message not found");
    }
    if (type == "deleteMessages") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        std::set<int64_t> ids;
        for (const auto& id : r["message_ids"].GetElements()) ids.insert(id.GetInteger(0));
        chat->messages.erase(std::remove_if(chat->messages.begin(), chat->messages.end(),
                                            [&](const Message& m) { return ids.count(m.id) != 0; }),
                             chat->messages.end());
        ok();
        for (int64_t member : chat->members) {
            if (member != c.user && !r["revoke"].GetBoolean(false)) continue;
            for (Client* other : ClientsOf(member)) {
                JSONValue u = Obj("updateDeleteMessages");
                u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                JSONValue list = JSONValue::MakeArray();
                for (int64_t id : ids) list.Append(JSONValue(id));
                u.Set("message_ids", list);
                u.Set("is_permanent", JSONValue(true));
                u.Set("from_cache", JSONValue(false));
                Push(*other, u);
            }
        }
        return;
    }
    if (type == "viewMessages") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        int64_t upTo = chat->lastRead[c.user];
        for (const auto& id : r["message_ids"].GetElements()) upTo = std::max(upTo, id.GetInteger(0));
        chat->lastRead[c.user] = upTo;
        ok();
        for (int64_t member : chat->members) {
            for (Client* other : ClientsOf(member)) {
                if (member == c.user) {
                    JSONValue u = Obj("updateChatReadInbox");
                    u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                    u.Set("last_read_inbox_message_id", JSONValue(upTo));
                    u.Set("unread_count", JSONValue(0));
                    Push(*other, u);
                } else {
                    JSONValue u = Obj("updateChatReadOutbox");
                    u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                    u.Set("last_read_outbox_message_id", JSONValue(upTo));
                    Push(*other, u);
                }
            }
        }
        return;
    }
    if (type == "sendChatAction") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        ok();
        for (int64_t member : chat->members) {
            if (member == c.user) continue;
            for (Client* other : ClientsOf(member)) {
                JSONValue u = Obj("updateChatAction");
                u.Set("chat_id", JSONValue(ViewId(*chat, member)));
                JSONValue sender = Obj("messageSenderUser");
                sender.Set("user_id", JSONValue(c.user));
                u.Set("sender_id", sender);
                u.Set("action", r["action"]);
                Push(*other, u);
            }
        }
        return;
    }
    if (type == "downloadFile") {
        auto file = S().files.find(static_cast<int32_t>(r["file_id"].GetInteger(0)));
        if (file == S().files.end()) return fail(400, "File not found");
        if (S().failDownloads > 0) {
            --S().failDownloads;
            return fail(500, "Request timed out");
        }
        const bool had = file->second.downloadedBy.count(c.user) != 0;
        file->second.downloadedBy.insert(c.user);
        Answer(c, extra, FileObject(file->first, c.user));
        if (!had) {
            // As TDLib: the file reported as it comes in, to this account's clients.
            for (Client* mine : ClientsOf(c.user)) {
                JSONValue u = Obj("updateFile");
                u.Set("file", FileObject(file->first, c.user));
                Push(*mine, u);
            }
        }
        return;
    }
    if (type == "getChatHistory") {
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        const int64_t from = r["from_message_id"].GetInteger(0);
        // Like TDLib from its database: a short first page.
        const int64_t limit = std::min<int64_t>(r["limit"].GetInteger(20), from == 0 ? 10 : 100);
        JSONValue list = JSONValue::MakeArray();
        for (auto it = chat->messages.rbegin(); it != chat->messages.rend() && list.GetSize() < static_cast<size_t>(limit);
             ++it) {
            if (from && it->id > from) continue;
            list.Append(MessageObject(*chat, *it, c.user));
        }
        JSONValue answer = Obj("messages");
        answer.Set("total_count", JSONValue(static_cast<int64_t>(chat->messages.size())));
        answer.Set("messages", list);
        return Answer(c, extra, answer);
    }
    if (type == "searchChatMessages") {
        // Telegram's search of a chat: newest first, older than
        // from_message_id, the filter's kind, the query's words in the text
        // or the file's name; next_from_message_id while there is more.
        ChatRec* chat = ChatOf(c.user, r["chat_id"].GetInteger(0));
        if (!chat) return fail(400, "Chat not found");
        const int64_t from = r["from_message_id"].GetInteger(0);
        const int64_t limit = std::min<int64_t>(r["limit"].GetInteger(20), 100);
        if (limit <= 0) return fail(400, "Parameter limit must be positive");
        const std::string filter = r["filter"]["@type"].GetString();
        const auto lower = [](std::string text) {
            for (char& ch : text) {
                if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + 32);
            }
            return text;
        };
        const std::string query = lower(r["query"].GetString());
        const auto wanted = [&](const Message& m) {
            if (filter == "searchMessagesFilterPhoto" && m.media != "messagePhoto") return false;
            if (filter == "searchMessagesFilterVideo" && m.media != "messageVideo") return false;
            if (filter == "searchMessagesFilterPhotoAndVideo" && m.media != "messagePhoto" && m.media != "messageVideo")
                return false;
            if (filter == "searchMessagesFilterDocument" && m.media != "messageDocument") return false;
            if (filter == "searchMessagesFilterVoiceNote" && m.media != "messageVoiceNote") return false;
            const std::string text = lower(m.text);
            if (filter == "searchMessagesFilterUrl" && text.find("http://") == std::string::npos &&
                text.find("https://") == std::string::npos && text.find("www.") == std::string::npos)
                return false;
            return query.empty() || text.find(query) != std::string::npos ||
                   lower(m.fileName).find(query) != std::string::npos;
        };
        JSONValue list = JSONValue::MakeArray();
        int64_t total = 0, last = 0;
        bool more = false;
        for (auto it = chat->messages.rbegin(); it != chat->messages.rend(); ++it) {
            if (!wanted(*it)) continue;
            ++total;
            if (from && it->id >= from) continue;
            if (list.GetSize() >= static_cast<size_t>(limit)) {
                more = true;
                continue;
            }
            list.Append(MessageObject(*chat, *it, c.user));
            last = it->id;
        }
        JSONValue answer = Obj("foundChatMessages");
        answer.Set("total_count", JSONValue(total));
        answer.Set("messages", list);
        answer.Set("next_from_message_id", JSONValue(more ? last : static_cast<int64_t>(0)));
        return Answer(c, extra, answer);
    }
    return fail(400, "Unknown method " + type);
}

std::string g_executeAnswer;

} // namespace

FAKE_TD_EXPORT int td_create_client_id() {
    std::lock_guard<std::mutex> lock(S().mutex);
    Client c;
    c.id = S().nextClient++;
    S().clients[c.id] = c;
    return c.id;
}

FAKE_TD_EXPORT void td_send(int clientId, const char* request) {
    UltraCanvas::JSONParseResult parsed;
    const JSONValue r = UltraCanvas::JSON::Parse(request ? request : "", &parsed);
    std::lock_guard<std::mutex> lock(S().mutex);
    auto it = S().clients.find(clientId);
    if (it == S().clients.end() || it->second.closed) return;
    Handle(it->second, r);
}

FAKE_TD_EXPORT const char* td_receive(double timeout) {
    static thread_local std::string last;
    std::unique_lock<std::mutex> lock(S().mutex);
    if (!S().ready.wait_for(lock, std::chrono::duration<double>(timeout), []() { return !S().out.empty(); }))
        return nullptr;
    last = S().out.front();
    S().out.pop_front();
    return last.c_str();
}

FAKE_TD_EXPORT const char* td_execute(const char* request) {
    UltraCanvas::JSONParseResult parsed;
    const JSONValue r = UltraCanvas::JSON::Parse(request ? request : "", &parsed);
    std::lock_guard<std::mutex> lock(S().mutex);
    const std::string type = r["@type"].GetString();
    JSONValue answer = Obj("ok");
    if (type == "fakeAddAccount") {
        Account a;
        a.id = S().nextUser++;
        a.phone = Digits(r["phone"].GetString());
        a.firstName = r["first_name"].GetString();
        a.lastName = r["last_name"].GetString();
        a.username = r["username"].GetString();
        a.password = r["password"].GetString();
        const std::string photo = r["photo"].GetString();
        if (!photo.empty()) a.photoFile = NewFile(photo, 4096, 0);
        S().accounts[a.id] = a;
        answer = Obj("user");
        answer.Set("id", JSONValue(a.id));
    } else if (type == "fakeScanLoginToken" || type == "fakeRefreshLoginToken") {
        // The other device: a signed-in app (phone) scans the link, or
        // Telegram replaces the link with a fresh one.
        const std::string link = r["link"].GetString();
        const std::string prefix = "tg://login?token=";
        Client* waiting = nullptr;
        for (auto& entry : S().clients) {
            Client& c = entry.second;
            if (!c.closed && c.state == "authorizationStateWaitOtherDeviceConfirmation" && link == prefix + c.loginToken)
                waiting = &c;
        }
        if (!waiting) answer = Error(400, "No sign-in waits for that link");
        else if (type == "fakeRefreshLoginToken") LoginTokenMade(*waiting);
        else {
            waiting->phone = Digits(r["phone"].GetString());
            waiting->loginToken.clear();
            AccountFound(*waiting, true);
        }
    } else if (type == "fakeCreateSupergroup") {
        // A supergroup, as a client could not make it here (createNewSupergroupChat
        // is not played): its owner, its title and its members (user ids).
        ChatRec group;
        group.groupId = S().nextGroup++;
        group.super = true;
        group.creator = r["owner"].GetInteger(0);
        group.title = r["title"].GetString();
        group.members.push_back(group.creator);
        for (const auto& u : r["member_ids"].GetElements()) {
            if (S().accounts.count(u.GetInteger(0))) group.members.push_back(u.GetInteger(0));
        }
        Message created;
        created.id = (S().nextMessage++) << 20;
        created.sender = group.creator;
        created.date = ++S().clock;
        created.service = "messageSupergroupChatCreate";
        created.title = group.title;
        group.messages.push_back(created);
        ChatRec& stored = S().chats["g:" + std::to_string(group.groupId)] = group;
        Deliver(stored, created, -1);
        answer = Obj("chat");
        answer.Set("id", JSONValue(ViewId(stored, group.creator)));
    } else if (type == "fakeRefusePhotos") {
        S().refusePhotos = r["how"].GetString();
        S().refusePhotosLeft = static_cast<int>(r["count"].GetInteger(-1));
    } else if (type == "fakeSetReactions") {
        // Reactions on a message (its id is unique across chats), told to
        // every member of its chat.
        answer = Error(400, "Message not found");
        const int64_t id = r["message_id"].GetInteger(0);
        for (auto& entry : S().chats) {
            ChatRec& chat = entry.second;
            for (auto& m : chat.messages) {
                if (m.id != id) continue;
                m.reactions.clear();
                for (const auto& e : r["reactions"].GetElements())
                    m.reactions.emplace_back(e["emoji"].GetString(), e["count"].GetInteger(0));
                m.reacted.clear();
                TellReactions(chat, m);
                answer = Obj("ok");
            }
        }
    } else if (type == "fakeLastReport") {
        answer = S().lastReport.IsObject() ? S().lastReport : Obj("fakeNoReport");
    } else if (type == "fakeFailDownloads") {
        S().failDownloads = static_cast<int>(r["count"].GetInteger(0));
    } else if (type == "fakeProxyState") {
        // What a database directory keeps of the network: the proxy in use
        // (enabled false: none), how many are kept, whether the last telling
        // came before the parameters, how many tellings there were, and
        // whether TDLib is on the network.
        const NetworkRec& net = S().networks[r["database_directory"].GetString()];
        answer = Obj("fakeProxyState");
        answer.Set("enabled", JSONValue(false));
        for (const ProxyRec& q : net.proxies) {
            if (!q.enabled) continue;
            answer.Set("enabled", JSONValue(true));
            answer.Set("server", JSONValue(q.server));
            answer.Set("port", JSONValue(q.port));
            answer.Set("type", JSONValue(q.type));
            answer.Set("username", JSONValue(q.username));
            answer.Set("password", JSONValue(q.password));
        }
        answer.Set("count", JSONValue(static_cast<int64_t>(net.proxies.size())));
        answer.Set("early", JSONValue(net.early));
        answer.Set("tellings", JSONValue(static_cast<int64_t>(net.tellings)));
        answer.Set("network", JSONValue(net.type));
    } else if (type == "getOption") {
        answer = Obj("optionValueString");
        answer.Set("value", JSONValue("fake"));
    }
    g_executeAnswer = UltraCanvas::JSON::Serialize(answer);
    return g_executeAnswer.c_str();
}
