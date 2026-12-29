// Plugins/UltraIM/telegram/TelegramProvider.h
// Telegram as an UltraIM provider, on TDLib (Telegram Database Library,
// Telegram's own client library)
// through its JSON interface, loaded at run time (TdJson.h). Sign-in in steps
// - phone number, the code Telegram sends, the two-step password when there
// is one, a name for a new account; or a QR code scanned from a signed-in
// Telegram app - and TDLib's database (encrypted with a key the vault keeps)
// for the session, the chats and the history. Chats of
// the main list, private chats and groups, text with replies, edits,
// deletion, read receipts, typing, presence, history, finding people by
// username or phone number, new groups. TDLib's networking is its own, so
// the proxy every UltraCanvas application connects through
// (UltraCanvasProxySettings.h) is handed to it, and again when it changes.
// Version: 0.2.7 - people blocked: BlockContact, UnblockContact, FetchBlockedContacts (Telegram's main block list)
// Version: 0.2.6 - reporting a chat or its messages to Telegram's moderators: CanReport, Report (reportChat)
// Version: 0.2.5 - a group's bans: BlockGroupMember (banChatMember), UnblockGroupMember, FetchBlockedMembers
//                  (a supergroup's banned members); an administrator's right, as Telegram allows it
// Version: 0.2.4 - when someone was last online (User::lastSeenMs)
// Version: 0.2.3 - SetReaction, FetchReactionChoices: reacting to a message
// Version: 0.2.2 - a picture is sent as Telegram's own apps send one - a JPEG of at most 2560 pixels a
//                  side, made by the application's preview maker - and, when Telegram still will not
//                  take it as a photo, as a file instead of failing (PhotoFallback)
// Version: 0.2.1 - a profile picture whose download failed is asked for again (AvatarRetry): at once, then
//                  twice more with the next thing Telegram tells; given up, the next update naming it asks
// Version: 0.2.0 - the shared proxy setting followed: TDLib told the proxy before it connects (addProxy /
//                  disableProxy) and when the setting changes; off the network while the setting names
//                  a proxy TDLib cannot use
// Version: 0.1.9 - TransferProgress from updateFile (remote.uploaded_size, local.downloaded_size)
// Version: 0.1.8 - SendVoiceNote (inputMessageVoiceNote); the VoiceNotes capability
// Version: 0.1.7 - a supergroup's members too: the first 200 (getSupergroupMembers), its creator, and how many
//                  there are (memberCount), asked again when updateSupergroupFullInfo says the count changed
// Version: 0.1.6 - a group after it is made: renamed (setChatTitle), members added (addChatMembers) and taken
//                  out (setChatMemberStatus left), a group left and a private chat deleted for us; a basic
//                  group's members, their names and its creator (basicGroupFullInfo)
// Version: 0.1.5 - DeleteMessage's scope (deleteMessages' revoke), GetDeleteChoices
// Version: 0.1.4 - SearchMessages: Telegram's own search of a chat (searchChatMessages)
// Version: 0.1.3 - sign-in by a QR code (requestQrCodeAuthentication), at the start or in place of a code
// Version: 0.1.2 - where the code went said plainly; the code asked for another way (resendAuthenticationCode)
// Version: 0.1.1 - TDLib's connection state reported while signing in; a step TDLib does not
//                  answer times out instead of hanging; TDLib's own log in the data folder
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "TdJson.h"
#include "TelegramRequests.h"

#include "UltraIM/UltraIMPlugins.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraIMTelegram {

class TelegramProvider : public IUltraIMProviderPlugin {
public:
    explicit TelegramProvider(std::string providerId = "telegram");
    ~TelegramProvider() override;

    std::string GetProviderId() const override { return providerId_; }
    std::string GetDisplayName() const override { return "Telegram"; }
    std::string GetVersion() const override { return "0.1.0"; }
    UltraIMCapabilityFlags GetCapabilities() const override;
    UltraIMLoginType GetLoginType() const override { return UltraIMLoginType::PhoneOTP; }

    UltraIMResult Initialize(const UltraIMConfig& config, UltraIMEventSink sink) override;
    void Shutdown() override;

    // In steps, each answering NeedsInput until the last answers Ok:
    // credentials.phoneNumber ("+44..."), then otpCode, then password (two-step
    // verification), or displayName for a new account - GetAuthStep() says
    // which. Or credentials.loginType QRCode, with no number: the step
    // OtherDevice, its hint a tg://login link to show as a QR code that a
    // signed-in Telegram app scans (Settings, Devices, Link Desktop Device);
    // Telegram refreshes the link (AuthStepChange) and, once it is scanned,
    // goes on to the password step or signs in. It can be asked for in place
    // of a code that never came; a phone number given while the QR code
    // waits starts over with the number (TDLib takes none in that state).
    // credentials.apiId / apiHash: the application's, from
    // my.telegram.org (else the ones built in or kept from the last sign-in).
    // credentials.server "test" uses Telegram's test servers. With nothing
    // but the stored session it resumes.
    void SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) override;
    // Closes TDLib; the session stays for the next sign-in.
    void SignOut() override;
    UltraIMConnectionState GetConnectionState() const override { return state_.load(); }
    std::string GetLocalUserId() const override;
    bool HasStoredSession() const override;
    UltraIMAuthStep GetAuthStep() const override;
    std::string GetAuthHint() const override;
    std::string GetAuthResendHint() const override;
    void ResendAuthCode(UltraIMResultCallback onResult) override;

    void FetchConversations(UltraIMConversationsCallback onResult) override;
    void FetchMessages(const std::string& conversationId, const std::string& beforeMessageId, int limit,
                       UltraIMMessagesCallback onResult) override;
    // One chat at a time, answered by Telegram's search (whole words, as in
    // its own apps); the cursor is the message the page before ended at.
    void SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) override;
    void FetchContacts(UltraIMContactsCallback onResult) override;
    // address: "@username", "username", "t.me/username" or "+phone".
    void AddContact(const std::string& address, UltraIMConversationCallback onResult) override;
    // memberIds: addresses as AddContact takes them, or user ids.
    void CreateGroup(const std::string& title, const std::vector<std::string>& memberIds,
                     UltraIMConversationCallback onResult) override;
    // The chat's title; members (addresses as AddContact takes them, or user
    // ids) added, one taken out - what Telegram allows the account (an
    // administrator's right in most groups: PermissionDenied otherwise); a
    // group or channel left, a private chat's history deleted for us alone
    // and the chat off the list.
    void RenameGroup(const std::string& conversationId, const std::string& title,
                     UltraIMConversationCallback onResult) override;
    void AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                         UltraIMConversationCallback onResult) override;
    void RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                           UltraIMResultCallback onResult) override;
    void LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) override;
    // A member banned: out, and kept out until unbanned (no return by an
    // invite link); unbanned, free to come back. The list is a supergroup's
    // (a basic group keeps none: a ban there is a removal). An
    // administrator's right: PermissionDenied otherwise.
    void BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                          UltraIMResultCallback onResult) override;
    void UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                            UltraIMResultCallback onResult) override;
    void FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) override;
    // People blocked: Telegram's main block list (setMessageSenderBlockList,
    // getBlockedMessageSenders). Someone blocked sends no messages and makes
    // no calls to this account, and is not told; their chat stays, and they
    // stay in the groups both are in. The names those of the interface's
    // blocking of people (BlockContact, UnblockContact, FetchBlockedContacts).
    void BlockContact(const std::string& contactId, UltraIMResultCallback onResult) override;
    void UnblockContact(const std::string& contactId, UltraIMResultCallback onResult) override;
    void FetchBlockedContacts(UltraIMContactsCallback onResult) override;
    // To Telegram's moderators (reportChat): the reasons and the words
    // Telegram asks for, step by step, in the account's language.
    bool CanReport() const override { return true; }
    void Report(const std::string& conversationId, const std::vector<std::string>& messageIds,
                const std::string& optionId, const std::string& text, UltraIMReportCallback onResult) override;

    UltraIMResult SendText(const std::string& conversationId, const std::string& text,
                           const UltraIMSendOptions& options) override;
    // A file of ours, uploaded by TDLib: as a photo, a video or a document.
    // The outcome arrives as for a text (MessageDelivered under the client
    // id, then the echo with the attachment pointing at the file).
    UltraIMResult SendImage(const std::string& conversationId, const std::string& localPath,
                            const std::string& caption, const UltraIMSendOptions& options) override;
    UltraIMResult SendVideo(const std::string& conversationId, const std::string& localPath,
                            const std::string& caption, const UltraIMSendOptions& options) override;
    // A recording as Telegram's own voice message when it is Ogg Opus (what
    // its apps play as one), with its length (options.durationSeconds); any
    // other recording goes as a file.
    UltraIMResult SendVoiceNote(const std::string& conversationId, const std::string& localPath,
                                const UltraIMSendOptions& options) override;
    UltraIMResult SendFile(const std::string& conversationId, const std::string& localPath,
                           const UltraIMSendOptions& options) override;
    // A video, a file, a voice note or a sticker fetched into TDLib's files
    // directory (photos and preview pictures come by themselves).
    void DownloadAttachment(const std::string& conversationId, const std::string& messageId,
                            UltraIMAttachmentCallback onResult) override;
    UltraIMResult EditMessage(const std::string& conversationId, const std::string& messageId,
                              const std::string& newText) override;
    // A caption too. TDLib takes the words with the file, so new ones for a
    // message still uploading follow as an edit (UltraIM keeps them).
    UltraIMEditSupport GetEditSupport() const override {
        UltraIMEditSupport support;
        support.captions = true;
        return support;
    }
    // One emoji of ours on a message, or taken back; Telegram allows an
    // account one per message (a Premium one more), so a new one takes the
    // place of the last. The paid star is refused: it costs money (Telegram
    // Stars) and is never taken back.
    void SetReaction(const std::string& conversationId, const std::string& messageId, const std::string& emoji,
                     bool chosen, UltraIMResultCallback onResult) override;
    void FetchReactionChoices(const std::string& conversationId, const std::string& messageId,
                              UltraIMReactionsCallback onResult) override;
    // Telegram's own two: for everyone (one's own messages) or for oneself.
    UltraIMResult DeleteMessage(const std::string& conversationId, const std::string& messageId,
                                UltraIMDeleteScope scope) override;
    UltraIMDeleteChoices GetDeleteChoices(const std::string& conversationId,
                                          const std::string& messageId) const override;
    UltraIMResult MarkRead(const std::string& conversationId, const std::string& upToMessageId) override;
    UltraIMResult SetTyping(const std::string& conversationId, bool isTyping) override;

    // ---- for tests ----------------------------------------------------------------
    // Where libtdjson is (tried before the usual places).
    void SetLibraryPath(const std::string& path) { libraryPath_ = path; }
    // How long a sign-in step waits for TDLib's answer before it fails with
    // Timeout (the network is down, say, and TDLib keeps trying in silence).
    void SetStepTimeout(int ms) { stepTimeoutMs_ = ms; }
    // How often the proxy setting is looked at again while a session is open.
    void SetProxyCheckInterval(int ms) { proxyCheckMs_ = ms; }

private:
    enum class ChatKind { Private, BasicGroup, Supergroup, Channel, Secret };

    // TDLib's files behind a message's attachment: the content (a photo's
    // chosen size, the video, the document) and its preview picture. File
    // ids are TDLib's, good for this session.
    struct Media {
        int32_t fileId = 0;
        int32_t thumbnailId = 0;
    };

    struct Chat {
        int64_t     id = 0;
        ChatKind    kind = ChatKind::Private;
        int64_t     userId = 0;          // private and secret chats: the other person
        std::string title;
        int32_t     avatarFileId = 0;    // the chat photo's small size; 0 = none
        std::string avatarPath;          // once downloaded
        int64_t     order = 0;           // in the main list; 0 = not in it
        int         unread = 0;
        int64_t     lastReadOutbox = 0;  // our messages up to here are read
        UltraIMMessage last;
        bool        hasLast = false;
        std::deque<UltraIMMessage> recent;   // the newest, oldest first
        std::map<std::string, Media> media;  // message id -> its files, for the messages in recent
        int64_t     basicGroupId = 0;    // a basic group's, for its full info
        int64_t     supergroupId = 0;    // a supergroup's (or a channel's), for its members
        bool        fullInfoAsked = false;
        std::vector<int64_t> members;    // a basic group's from its full info; a supergroup's first page
        int64_t     creatorId = 0;
        int         memberCount = 0;     // a supergroup's: everyone, of whom `members` is the first page
    };

    struct User {
        int64_t     id = 0;
        std::string firstName;
        std::string lastName;
        std::string username;
        std::string phone;
        int32_t     avatarFileId = 0;    // the profile photo's small size; 0 = none
        std::string avatarPath;          // once downloaded
        UltraIMPresence presence = UltraIMPresence::Unknown;
        int64_t     lastSeenMs = 0;      // userStatusOffline::was_online; 0 = Telegram does not say
    };

    // What a file TDLib downloads is for, so its arrival (updateFile) can be
    // reported as the right event.
    struct FileUse {
        enum class Kind { UserAvatar, ChatAvatar, MessageContent, MessageThumbnail };
        Kind        kind = Kind::MessageContent;
        int64_t     id = 0;              // the user, or the chat
        std::string messageId;           // the message, for a message's files
    };

    // ---- receive thread -----------------------------------------------------------
    void OnUpdate(const TdObject& update);
    // A file's bytes so far, from updateFile: TransferProgress for a
    // message's file going out or coming in, at each percent.
    void ReportFileProgress(const TdObject& file);
    void OnAuthorizationState(const TdObject& state);
    void OnAuthAnswer(const TdObject& answer);
    // Sets the step, answers the waiting SignIn NeedsInput, raises AuthStepChange.
    void AskFor(UltraIMAuthStep step, const std::string& hint);

    // ---- any thread -----------------------------------------------------------------
    void Emit(const UltraIMEvent& event);
    void SetState(UltraIMConnectionState state, const std::string& error = std::string());
    // Resolves the SignIn waiting for an answer.
    void Finish(const UltraIMResult& result);
    // The watchdog over a sign-in step: armed with what is waited for, it
    // fails the pending SignIn with Timeout when TDLib has not answered by
    // stepTimeoutMs_; every Finish disarms it.
    void ArmStep(const std::string& what);
    void DisarmStep();
    void WatchdogLoop();
    void OnStepTimeout(const std::string& what);

    // ---- the proxy ------------------------------------------------------------------
    // TDLib connects by itself, past UltraNet: left alone it reaches Telegram
    // directly whatever the proxy settings say. So what the setting says for
    // Telegram (UltraNet_ResolveTunnelProxy - the proxy chosen, the operating
    // system's SOCKS proxy or else its web proxy, or none) is told to TDLib
    // before its parameters, which is
    // before its first connection, and again whenever the setting has
    // changed: the watchdog thread looks every proxyCheckMs_. TDLib keeps the
    // proxy in its database (encrypted, the password with it); every other
    // one it kept is taken out.
    struct ProxyChoice {
        enum class Kind { Direct, Through, Unusable };
        Kind           kind = Kind::Direct;
        Request::Proxy proxy;      // Through: what TDLib is given
        std::string    text;       // "socks5h://127.0.0.1:10808"; Unusable: why, for the person

        bool operator==(const ProxyChoice&) const = default;
    };
    static ProxyChoice ChooseProxy();
    // Receive thread, before setTdlibParameters. False - the sign-in failed,
    // saying why - when the setting names a proxy TDLib cannot use (it takes
    // SOCKS 5 and HTTP): nothing is started rather than connected directly.
    bool StartProxy();
    // Watchdog thread: the setting again, and TDLib told when it differs. A
    // proxy TDLib cannot use takes Telegram off the network (state Error,
    // saying why) until the setting names one it can.
    void FollowProxy();
    void WatchProxy(bool on);
    // proxyOrder_ held: `choice` becomes what TDLib is told. The text to
    // report as an Error state once the lock is let go, "" for none.
    std::string TellProxy(const ProxyChoice& choice);
    // The answers to what TellProxy sent (`serial`: which telling).
    void OnProxyAnswer(uint64_t serial, const TdObject& answer);
    void OnProxyList(uint64_t serial, int64_t keepId, const TdObject& list);
    // Why the proxy setting keeps Telegram off the network; "" when it does not.
    std::string ProxyTrouble() const;
    // Connected - or Error with ProxyTrouble() while that lasts.
    void SetOnline();
    // TDLib's connection, in words for the status line.
    std::string ConnectionText() const;
    bool SaveSession(int64_t userId);
    bool LoadSession(int32_t& apiId, std::string& apiHash, bool& testDc, std::string& phone) const;
    std::string DatabaseKey();
    std::string DataPath(const std::string& name) const;
    // address -> user id (callback on the receive thread).
    void ResolveUser(const std::string& address, std::function<void(const UltraIMResult&, int64_t)> done);
    UltraIMResult Connected(int64_t& chatId, const std::string& conversationId);
    // A message with any content: the outcome as for SendText.
    UltraIMResult SendContent(const std::string& conversationId, const TdObject& request,
                              const UltraIMSendOptions& options);
    // Sends downloadFile for everything WantFile queued (never with the mutex
    // held: the answer may come at once).
    void FlushDownloads();
    // The answer to a chat request (an error, or anything else): a result.
    static UltraIMResult ResultOf(const TdObject& answer);
    // A file as TDLib reports it (updateFile, downloadFile's answer): once
    // complete, what it was wanted for gets its path, and the events and the
    // DownloadAttachment callbacks waiting for it follow.
    void OnFile(const TdObject& file);
    void OnDownloadFailed(int32_t fileId, const std::string& why);

    // ---- mutex held -------------------------------------------------------------------
    Chat& StoreChat(const TdObject& chat, std::vector<UltraIMEvent>& events);
    // A basic group's members and creator (basicGroupFullInfo).
    void TakeBasicGroupInfo(int64_t basicGroupId, const TdObject& info, std::vector<UltraIMEvent>& events);
    // A supergroup's first page of members and how many there are (chatMembers).
    void TakeSupergroupMembers(int64_t supergroupId, const TdObject& members, std::vector<UltraIMEvent>& events);
    bool MessageFrom(const TdObject& message, UltraIMMessage& out);
    // The attachment of a photo, video, animation, video note, document,
    // audio, voice note or sticker, and the files behind it.
    void AttachmentFrom(const TdObject& content, UltraIMMessage& out, Media& media) const;
    UltraIMConversation ConversationOf(const Chat& chat) const;
    std::string NameOf(int64_t userId) const;
    std::string AvatarOf(int64_t userId) const;
    void Remember(Chat& chat, const UltraIMMessage& message);
    // What a message in `recent` should have fetched by itself: its photo,
    // or the preview picture of its video or file.
    void FetchMedia(Chat& chat, const UltraIMMessage& message);
    // A profile photo (TDLib profilePhoto) / a chat photo (chatPhotoInfo):
    // the small size, downloaded when it is not here yet.
    void TakeUserPhoto(User& user, const TdObject& profilePhoto);
    void TakeChatPhoto(Chat& chat, const TdObject& chatPhoto);
    // Records what a file is for and queues its download (FlushDownloads sends it).
    void WantFile(int32_t fileId, const FileUse& use, int32_t priority);
    void ConversationChanged(const Chat& chat, std::vector<UltraIMEvent>& events) const;

    std::string     providerId_;
    UltraIMConfig   config_;
    UltraIMEventSink sink_;
    std::string     libraryPath_;
    std::atomic<UltraIMConnectionState> state_{UltraIMConnectionState::Disconnected};
    int             stepTimeoutMs_ = 45000;
    int             proxyCheckMs_ = 3000;

    std::thread     watchdog_;
    std::mutex      watchMutex_;
    std::condition_variable watchCv_;
    bool            watchStop_ = false;
    bool            watchArmed_ = false;
    std::chrono::steady_clock::time_point watchDeadline_;
    std::string     watchWhat_;
    bool            watchProxy_ = false;     // a session is open: FollowProxy at proxyCheckAt_
    std::chrono::steady_clock::time_point proxyCheckAt_;

    // Held while TDLib is told a proxy and while what an answer calls for is
    // sent (the other proxies removed, the network taken away), so that
    // neither goes out between a newer telling and its own requests - a
    // proxy removed after the telling that put it back would leave TDLib
    // connecting directly. Recursive: a closed client answers inside Send.
    // Taken before mutex_, never with it held; no event is raised under it.
    std::recursive_mutex proxyOrder_;

    mutable UltraVault::DeviceKeyVault vault_;
    bool            vaultReady_ = false;

    // The session's client; Client() never gives null (a closed one answers
    // every request with an error), so a handler racing SignOut is safe.
    std::shared_ptr<TdClient> Client() const;
    mutable std::mutex clientMutex_;
    std::shared_ptr<TdClient> client_;

    mutable std::mutex mutex_;
    UltraIMResultCallback pendingSignIn_;
    UltraIMAuthStep authStep_ = UltraIMAuthStep::Idle;
    std::string     authHint_;
    std::string     authResendHint_;     // the code's next_type, as a button's text; "" = none
    bool            qrSignIn_ = false;   // a QR code asked for, sent at the phone-number state
    bool            ready_ = false;
    bool            closing_ = false;
    std::string     connection_;     // TDLib's connectionState* while not ready, "" = none yet
    bool            proxyTold_ = false;      // this session's TDLib has been told the proxy; FollowProxy keeps it so
    ProxyChoice     proxy_;                  // what it was told
    uint64_t        proxySerial_ = 0;        // counts the tellings: an answer to an earlier one is let go
    std::string     proxyTrouble_;           // TDLib is off the network for this; "" = it is not
    std::string     phone_;
    int32_t         apiId_ = 0;
    std::string     apiHash_;
    bool            testDc_ = false;
    int64_t         myId_ = 0;
    std::map<int64_t, Chat> chats_;
    std::map<int64_t, User> users_;
    std::map<int64_t, std::string> tempToClient_;    // a message being sent -> its client id
    // A picture on its way as a photo: what to send as a file, under the
    // same client id, if Telegram will not take it as one. Gone once the
    // photo is sent, or once the file was tried.
    struct PhotoFallback {
        int64_t     chatId = 0;
        std::string conversationId;
        std::string localPath;          // the picture as it was handed over
        std::string caption;
        int64_t     replyTo = 0;
    };
    std::map<std::string, PhotoFallback> photoFallbacks_;   // client id -> its fallback
    // The picture as a file after all (never with the mutex held).
    void SendPictureAsFile(const std::string& clientId, const PhotoFallback& fallback);
    std::map<int32_t, std::vector<FileUse>> fileUses_;                       // files on their way in
    // Our files on their way out (TDLib uploads them): which message, and
    // the last percent reported (TransferProgress).
    struct Upload {
        std::string conversationId;
        std::string clientId;
        int         lastPercent = -1;
    };
    std::map<int32_t, Upload> uploads_;
    std::map<int32_t, int>    downloadPercent_;        // a message's file coming in: the last percent
    std::map<int32_t, std::vector<UltraIMAttachmentCallback>> fileWaiters_;  // DownloadAttachment's callbacks
    // A profile picture whose download failed: whose it is, how often it was
    // asked for again, and when the next try is due (0: one is on its way).
    // TDLib names a user's or a chat's picture only when it changes, so
    // without this the initials stayed until the next start.
    struct AvatarRetry {
        std::vector<FileUse> uses;
        int tries = 0;
        std::chrono::steady_clock::time_point due{};
        bool waiting = false;
    };
    std::map<int32_t, AvatarRetry> avatarRetries_;                           // file id -> its retry
    std::vector<std::pair<int32_t, int32_t>> downloadQueue_;                 // file id, priority - for FlushDownloads
    std::vector<int64_t> supergroupQueue_;                                   // supergroups whose members to ask for, by FlushDownloads
    std::vector<int64_t> groupInfoQueue_;                                    // basic groups whose full info to ask for, also by FlushDownloads
};

} // namespace UltraIMTelegram
