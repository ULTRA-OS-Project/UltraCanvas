// Plugins/UltraIM/telegram/TelegramRequests.h
// Telegram provider - the TDLib requests it sends, built in one place (td_api
// names and fields), so the tests can hand every one of them to a real TDLib
// and have it say whether it parses.
// Version: 0.1.16 - EditCaption: the words with a picture, a video or a file
// Version: 0.1.15 - people blocked: SetUserBlocked (setMessageSenderBlockList), GetBlockedUsers
// Version: 0.1.14 - ReportChat (a chat, or messages in it, to Telegram's moderators)
// Version: 0.1.13 - a group's bans: BanChatMember, GetBannedSupergroupMembers (UnbanChatMember: the
//                   member's status set to left, which takes them off the list)
// Version: 0.1.12 - reactions: AddReaction, RemoveReaction, GetAvailableReactions; ReadMessage
// Version: 0.1.11 - a media message in the layout of the TDLib in use: from 1.8.65 the file and its details
//                   in an object of their own (inputPhoto, inputVideo, inputDocument, inputVoiceNote);
//                   NestedMediaFor, SetNestedMedia
// Version: 0.1.10 - SendPhoto takes the picture's size (inputMessagePhoto's width and height)
// Version: 0.1.9 - GetChatHistory: onlyLocal, what the database holds without the network
// Version: 0.1.8 - the proxy TDLib connects through: AddProxy, DisableProxy, GetProxies, RemoveProxy;
//                  SetNetworkAvailable
// Version: 0.1.7 - GetSupergroupMembers (a page of them, the recent ones first)
// Version: 0.1.6 - a group after it is made: SetChatTitle, AddChatMembers, RemoveChatMember, LeaveChat,
//                  DeleteChatHistory, GetBasicGroupFullInfo
// Version: 0.1.5 - SearchChatMessages
// Version: 0.1.5 - SendVoiceNote (inputMessageVoiceNote: an Ogg Opus recording and its length)
// Version: 0.1.4 - SendVideo and SendDocument take a preview picture (inputThumbnail)
// Version: 0.1.3 - DownloadFile; SendPhoto, SendVideo, SendDocument (a local file with a caption)
// Version: 0.1.2 - RequestQrCode
// Version: 0.1.1 - ResendCode
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "TdJson.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMTelegram {
namespace Request {

struct Parameters {
    bool        useTestDc = false;
    std::string databaseDirectory;
    std::string filesDirectory;
    std::string databaseKey;        // raw bytes; base64 in the JSON
    int32_t     apiId = 0;
    std::string apiHash;
    std::string languageCode = "en";
    std::string deviceModel = "ChatCube";
    std::string systemVersion;
    std::string applicationVersion;
};

TdObject GetVersion();          // getOption "version": what starts a client
TdObject SetTdlibParameters(const Parameters& p);
// The proxy TDLib connects through - its networking is its own, so a proxy
// is named to it: SOCKS 5, or an HTTP proxy that tunnels (CONNECT), with the
// sign-in the proxy asks for ("" for none). TDLib takes no other kind.
struct Proxy {
    enum class Kind { Socks5, Http };
    Kind        kind = Kind::Socks5;
    std::string server;         // a name or an address
    int32_t     port = 0;
    std::string username;
    std::string password;

    bool operator==(const Proxy&) const = default;
};
// Adds the proxy to the ones TDLib's database keeps (the same one again is
// the one already there) and connects through it from now on; the answer's
// `id` names it. TDLib takes it before setTdlibParameters and applies it
// with them, so no connection is made without it. Written in both forms the
// request has had - `proxy` as an object (what TDLib 1.8.69, the one the
// build fetches, takes) and its fields beside `enable` (earlier ones): TDLib
// reads the fields it knows and ignores the rest.
TdObject AddProxy(const Proxy& proxy);
TdObject DisableProxy();        // every connection direct; the proxies stay in the database
TdObject GetProxies();          // the proxies in the database, each with its `id`
TdObject RemoveProxy(int32_t proxyId);
// TDLib on the network or off it (setNetworkType: networkTypeOther /
// networkTypeNone): off, it makes no connection at all until it is told
// otherwise.
TdObject SetNetworkAvailable(bool available);
TdObject SetPhoneNumber(const std::string& phone);
TdObject RequestQrCode();       // requestQrCodeAuthentication: a link to scan from a signed-in app, instead of the number
TdObject CheckCode(const std::string& code);
TdObject ResendCode();          // the code by the next way (code_info.next_type)
TdObject CheckPassword(const std::string& password);
TdObject RegisterUser(const std::string& firstName, const std::string& lastName);
TdObject GetMe();
TdObject LoadChats(int32_t limit);              // the main list
TdObject GetChat(int64_t chatId);
// onlyLocal: only what TDLib has in its database, without asking the network.
TdObject GetChatHistory(int64_t chatId, int64_t fromMessageId, int32_t limit, bool onlyLocal = false);
TdObject SendText(int64_t chatId, const std::string& text, int64_t replyToMessageId);
// TDLib 1.8.65 moved a media message's file and its details (size, preview
// picture, length) into an object of their own: inputMessagePhoto's `photo`
// is an inputPhoto holding the file under its own `photo`, and so on for a
// document (inputDocument), a video (inputVideo) and a voice note
// (inputVoiceNote). Earlier libraries take the file itself there. Each
// reads the other's file as missing - 1.8.69 answered the earlier layout
// with "400 InputFile is not specified" - so the media requests below are
// built for the library in use: set from its version once it is loaded
// (the provider does), and the newer layout until then, the one of the
// TDLib the build ships.
bool NestedMediaFor(const std::string& tdlibVersion);   // 1.8.65 and later, or a version it cannot read
void SetNestedMedia(bool nested);
bool NestedMedia();
// A file of ours (inputFileLocal) as a photo, a video or a document, with a
// caption ("" for none). TDLib uploads it and reports the message as it
// goes out and once it is sent, as for a text.
// A photo's width and height in pixels, when known (0: left to Telegram).
TdObject SendPhoto(int64_t chatId, const std::string& localPath, const std::string& caption, int64_t replyToMessageId,
                   int width = 0, int height = 0);
// A preview picture to send with a video or a document: a JPEG under 320
// pixels a side; "" for none.
struct Thumbnail {
    std::string localPath;
    int         width = 0;
    int         height = 0;
};
TdObject SendVideo(int64_t chatId, const std::string& localPath, const std::string& caption, int64_t replyToMessageId,
                   const Thumbnail& thumbnail = Thumbnail());
TdObject SendDocument(int64_t chatId, const std::string& localPath, const std::string& caption, int64_t replyToMessageId,
                      const Thumbnail& thumbnail = Thumbnail());
// A voice message: an Ogg Opus recording (Telegram plays nothing else as
// one) and its length in whole seconds.
TdObject SendVoiceNote(int64_t chatId, const std::string& localPath, int32_t durationSeconds, int64_t replyToMessageId);
// Fetches a file TDLib knows (a photo's size, a video, a profile picture)
// to its files directory; priority 1 (lowest) to 32. The answer is the file
// as it stands, and updateFile follows as it comes in.
TdObject DownloadFile(int32_t fileId, int32_t priority);
TdObject EditText(int64_t chatId, int64_t messageId, const std::string& text);
// The words with a picture, a video or a file, which editMessageText refuses
// ("" takes them away).
TdObject EditCaption(int64_t chatId, int64_t messageId, const std::string& caption);
// An emoji given to a message as this account's reaction, or taken back. The
// paid one (Telegram Stars) is neither: TDLib has a request of its own for it.
TdObject AddReaction(int64_t chatId, int64_t messageId, const std::string& emoji);
TdObject RemoveReaction(int64_t chatId, int64_t messageId, const std::string& emoji);
// What this account can react to a message with (an availableReactions).
TdObject GetAvailableReactions(int64_t chatId, int64_t messageId, int32_t perRow);
// One message, as it is now.
TdObject ReadMessage(int64_t chatId, int64_t messageId);
TdObject DeleteMessages(int64_t chatId, const std::vector<int64_t>& ids, bool forEveryone);
TdObject ViewMessages(int64_t chatId, const std::vector<int64_t>& ids);
TdObject SendTyping(int64_t chatId, bool typing);
// Telegram's own search of one chat, newest first: `query` ("" = everything
// the filter lets through), older than fromMessageId (0 = from the newest),
// `filter` a SearchMessagesFilter's name ("searchMessagesFilterEmpty",
// "...Photo", "...Video", "...PhotoAndVideo", "...Document", "...Url").
// The answer (foundChatMessages) names where the next page starts.
TdObject SearchChatMessages(int64_t chatId, const std::string& query, int64_t fromMessageId, int32_t limit,
                            const std::string& filter);
TdObject SearchPublicChat(const std::string& username);
TdObject SearchUserByPhone(const std::string& phone);
TdObject CreatePrivateChat(int64_t userId);
TdObject CreateBasicGroup(const std::vector<int64_t>& userIds, const std::string& title);
// A group after it is made: its name, members in (addChatMembers) and out
// (setChatMemberStatus to left - a kick, in a supergroup too), leaving it;
// a private chat's history deleted for us alone and the chat off the list;
// a basic group's members and creator (basicGroupFullInfo).
TdObject SetChatTitle(int64_t chatId, const std::string& title);
TdObject AddChatMembers(int64_t chatId, const std::vector<int64_t>& userIds);
TdObject RemoveChatMember(int64_t chatId, int64_t userId);
TdObject LeaveChat(int64_t chatId);
TdObject DeleteChatHistory(int64_t chatId);
TdObject GetBasicGroupFullInfo(int64_t basicGroupId);
// A supergroup's members, `limit` (up to 200) from `offset`, and how many there are (chatMembers).
TdObject GetSupergroupMembers(int64_t supergroupId, int32_t offset, int32_t limit);
// A member out and kept out (banChatMember for good: no return by a link or
// on their own until unbanned); unbanned, they may come back - the status
// set to left takes them off the list; a supergroup's banned, a page of them.
TdObject BanChatMember(int64_t chatId, int64_t userId);
TdObject UnbanChatMember(int64_t chatId, int64_t userId);
TdObject GetBannedSupergroupMembers(int64_t supergroupId, int32_t offset, int32_t limit);
// A chat, or the messages named in it, reported to Telegram's moderators: the
// option chosen ("" at first; Telegram's own id, base64, as it gave it) and
// the words it asked for. Answered by what it needs next (ReportChatResult).
// Someone blocked (the main block list: no messages, no calls from them) or
// unblocked; the people blocked, a page of them (messageSenders).
TdObject SetUserBlocked(int64_t userId, bool blocked);
TdObject GetBlockedUsers(int32_t offset, int32_t limit);
TdObject ReportChat(int64_t chatId, const std::string& optionId, const std::vector<int64_t>& messageIds,
                    const std::string& text);
TdObject Close();

} // namespace Request
} // namespace UltraIMTelegram
