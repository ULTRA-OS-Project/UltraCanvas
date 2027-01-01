// include/UltraIM/UltraIMTypes.h
// UltraIM - data types shared by the instant-messaging API and its providers
// Version: 0.1.36 - the history given later than at linking is the owner's to allow: UltraIMHistoryAsk;
//                   UltraIMHistoryState::awaitsApproval, refused, approvalDeviceId, asks
// Version: 0.1.35 - UltraIMAccountProfile::waitsForEmail: no chat before the e-mail address is confirmed
// Version: 0.1.34 - a phone number confirmed only with a paid plan, and an account back by a link texted to it:
//                   UltraIMAccountProfile::paidPlan, paidUntil, phoneRecoveryAvailable, recoveryWaitingUntil;
//                   UltraIMRecoveryChallenge::byPhone, waitSeconds; UltraIMPendingRecovery
// Version: 0.1.31 - UltraIMAccountProfile::acceptedTerms; UltraIMProviderInfo::accountDeletion;
//                   UltraIMDeviceSafety::isDeletedAtService
// Version: 0.1.30 - changing a message while it is still being sent: UltraIMEditSupport, the MessageEditFailed event
// Version: 0.1.29 - UltraIMDeviceSafety::isNotListedHere: the account is on this device, which is none of its devices;
//                   UltraIMRecoveryChallenge::linkSent
// Version: 0.1.28 - UltraIMAccountProfile::emailLinkFailed, phoneCodeFailed: the link for the e-mail address, the
//                   code for the phone number, could not be sent; the ProfileChange event
// Version: 0.1.27 - IUltraIMFileStore, UltraIMFileStoreState, UltraIMStoredFile, UltraIMTransferWatch: a storage
//                   the application has for files too large for a network's own way
// Version: 0.1.13 - the history from another device of the account: UltraIMHistoryScope, UltraIMHistoryState, the
//                   HistoryChange event
// Version: 0.1.12 - UltraIMDeviceSafety: logOutByCode, canSetLogOutCode (a logout confirmed by an authenticator's code)
// Version: 0.1.26 - a device removed, signed out or logged out, and the spare key: UltraIMDevice::isLoggedOut,
//                   loggedOutMs and keepsSpareKey; UltraIMDeviceSafety; UltraIMSpareKeyCallback; the AccountGone
//                   event
// Version: 0.1.25 - an account on several devices: UltraIMDevice, UltraIMDeviceLink, UltraIMDeviceLinkRequest,
//                   the DeviceLinkChange and DevicesChange events, the notices about a contact's devices,
//                   UltraIMProviderInfo::deviceLinking
// Version: 0.1.24 - UltraIMSecurityCode; UltraIMConversation::isVerified
// Version: 0.1.23 - UltraIMEvent::isScreenShare: a call's pictures are the other side's screen
// Version: 0.1.22 - reporting a chat or its messages to the network's moderators: UltraIMReportOption,
//                   UltraIMReportStep, UltraIMReportState, UltraIMReportCallback; UltraIMProviderInfo::reporting
// Version: 0.1.21 - contact requests: UltraIMConversation::isRequest, UltraIMProviderInfo::contactRequests;
//                   UltraIMNotice, UltraIMMessage::notice, noticeNames: what a SystemEvent says
// Version: 0.1.20 - lastSeenMs on UltraIMContact, UltraIMConversation and UltraIMEvent: when someone was last
//                   online; UltraIMAccountProfile::lastSeenSupported, lastSeenShared: whether others see the owner's
// Version: 0.1.19 - UltraIMMessage::ownReactions, UltraIMReactionsCallback; the Reactions capability is
//                   giving them (UltraIM_SetReaction, UltraIM_FetchReactionChoices)
// Version: 0.1.18 - UltraIMPictureHandling, UltraIMSendOptions::picture: a picture sent as the provider
//                   sees fit, as the application prepared it, or as the original file
// Version: 0.1.17 - MessageDelivered: errorText, when Failed, says why (documented; the field was there)
// Version: 0.1.16 - UltraIMAccountProfile::picturePath, pictureSupported, pictureChanged: the owner's profile picture
// Version: 0.1.15 - UltraIMConversation::description, UltraIMPublicGroup::description
// Version: 0.1.14 - UltraIMConversation::isPublic, UltraIMPublicGroup: public groups found and joined
// Version: 0.1.13 - UltraIMAuthStep::Browser: a sign-in page to open in the browser (Mastodon)
// Version: 0.1.12 - UltraIMEventType::TransferProgress; UltraIMSearchKind::Audio: a file's bytes on their way, up or down
// Version: 0.1.11 - UltraIMSendOptions::durationSeconds: a voice note's or a video's length, sent along
// Version: 0.1.10 - UltraIMConversation::memberCount: everyone in a group whose memberIds are a first page
// Version: 0.1.9 - groups managed after they are made: UltraIMCapabilityFlags ManageGroups and
//                  LeaveConversation; UltraIMConversation::ownerId and memberNames
// Version: 0.1.8 - deleting a message for oneself or for everyone: UltraIMDeleteScope, UltraIMDeleteChoices
// Version: 0.1.7 - searching messages: UltraIMSearchKind, UltraIMMessageSearch, UltraIMSearchPage,
//                  UltraIMSearchCallback, the SearchMessages capability
// Version: 0.1.6 - account recovery by a link e-mailed to the confirmed address (UltraIMRecoveryAnswer
//                  without codes); the e-mail address confirmed by a link, the phone by a code
// Version: 0.1.5 - UltraIMPreviewMaker: the application's way of making a preview picture of a file to send
// Version: 0.1.4 - UltraIMAttachment::thumbnailPath (a video's or a file's preview picture); UltraIMAttachmentCallback
// Version: 0.1.3 - UltraIMAuthStep::OtherDevice: a sign-in confirmed on another device (a QR code scanned there)
// Version: 0.1.2 - UltraIMProviderInfo::authResendHint: a sign-in code can be asked for another way
// Version: 0.1.3 - the profile's verified flags and recovery state; UltraIMContactChannel, UltraIMRecoveryChallenge,
//                  UltraIMRecoveryAnswer: account recovery by codes to the e-mail and the phone
// Version: 0.1.2 - UltraIMAccountProfile (name, e-mail, phone), UltraIMSignInProtection, credentials.email
// Version: 0.1.1 - UltraIMSharedCredentialsCallback: credentials one provider's service keeps for another
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

// ============================================================================
// MESSAGES
// ============================================================================

enum class UltraIMMessageType {
    Text,           // Plain text (also a reply or a forward: see the message's fields)
    Image,          // Inline image, optional caption in text
    File,           // File attachment
    Sticker,        // Sticker image
    Audio,          // Voice note or audio file
    Video,          // Video attachment
    SystemEvent     // "X joined", "Y changed the title" - text holds the sentence
};

enum class UltraIMDeliveryStatus {
    Sending,        // Accepted locally, not yet confirmed by the network
    Sent,           // Reached the provider (or the peer's channel)
    Delivered,      // Reached the recipient's device
    Read,           // The recipient opened it
    Failed          // Could not be sent
};

// A picture, a video, a file, a voice note or a sticker with a message. The
// provider downloads a picture (and a video's or a file's preview picture)
// by itself and says so with a MessageUpdate carrying localPath /
// thumbnailPath; a video, a file or a voice note is fetched when asked for
// (UltraIM_DownloadAttachment), since it may be large.
struct UltraIMAttachment {
    std::string localPath;          // UTF-8 path once downloaded (empty until then)
    std::string thumbnailPath;      // UTF-8 path of a small preview picture, once downloaded ("" when none)
    std::string remoteUrl;          // Provider URL or file id
    std::string fileName;           // Display name
    std::string mimeType;
    int64_t     fileSizeBytes = 0;
    int         width = 0;          // Images and videos, pixels
    int         height = 0;
    double      durationSeconds = 0;// Audio and video
    bool        isDownloaded = false;
};

struct UltraIMReplyContext {
    std::string messageId;          // The message replied to (empty: not a reply)
    std::string senderId;
    std::string senderName;
    std::string textSnippet;        // First ~80 characters of the original
};

// What a SystemEvent message says, for an application that puts it in its own
// words and language; `text` holds the sentence in English all the same. The
// people are in UltraIMMessage::noticeNames: who did it, then whom it is about.
enum class UltraIMNotice {
    Other,              // only `text` says it
    MemberAdded,        // {who, whom}
    MemberJoined,       // {who}
    MemberAppeared,     // {who}: in the group now, and the server does not say who added them
    MemberLeft,         // {who}
    MemberRemoved,      // {who, whom}
    MemberUnconfirmed,  // {whom}: the server lists them, no member has signed for them - they are sent nothing
    MemberListConflict, // {}: the server's member list is not the one the members signed
    // In a 1:1 chat, of the other person's devices - so that one nobody
    // expected is noticed ({who}).
    DeviceLinked,       // they use one more device
    DeviceRemoved,      // one of their devices is no longer theirs
    MainDeviceChanged,  // another device is their main one now
    DeviceListConflict  // their list of devices was rewritten: not followed
};

struct UltraIMMessage {
    std::string messageId;          // Provider-assigned id (the client id until confirmed)
    std::string clientMessageId;    // Id the sender generated; matches an optimistic row
    std::string providerId;
    std::string conversationId;
    std::string senderId;
    std::string senderName;
    std::string senderAvatarPath;   // Local file, never a URL

    UltraIMMessageType   type = UltraIMMessageType::Text;
    std::string          text;
    UltraIMAttachment    attachment;
    UltraIMReplyContext  replyTo;
    std::string          forwardedFrom; // Original sender's name for a forward

    int64_t              timestampMs = 0;   // Milliseconds since the Unix epoch, UTC
    bool                 isEdited = false;
    bool                 isOwn = false;
    UltraIMDeliveryStatus deliveryStatus = UltraIMDeliveryStatus::Sent;

    std::vector<std::pair<std::string, int>> reactions; // emoji -> count
    std::vector<std::string> ownReactions;  // the emoji of `reactions` this account gave

    // A SystemEvent's meaning.
    UltraIMNotice            notice = UltraIMNotice::Other;
    std::vector<std::string> noticeNames;
};

// ============================================================================
// DELETING MESSAGES
// ============================================================================

// Whom a message is deleted for (UltraIM_DeleteMessage).
enum class UltraIMDeleteScope {
    ForEveryone,    // gone from every member's device (and the service, where it keeps one)
    ForMe           // gone from this account's own history; the others keep it
};

// What can be done to one message now (UltraIM_GetDeleteChoices). Every
// messenger has rules of its own, so the provider says: ChatCube Direct
// lets the sender delete a text for everyone until the other person has read
// it and a picture, video or file at any time, in a group always, and
// anyone delete anything for themselves; Matrix knows only "for everyone".
// A menu offers what is true here and nothing else.
struct UltraIMDeleteChoices {
    bool forMe = false;
    bool forEveryone = false;
};

// ============================================================================
// SEARCHING MESSAGES
// ============================================================================

// What a search is for (UltraIM_SearchMessages): everything, or one kind of
// message - the "Media / Files / Links" tabs of a conversation.
enum class UltraIMSearchKind {
    AnyKind,        // every message a person wrote or sent (not the SystemEvent lines)
    Images,         // pictures
    Videos,
    Media,          // pictures and videos
    Files,          // documents: file attachments
    Links,          // messages whose text holds a link (UltraIM_ExtractLinks)
    Audio           // voice messages and sound files (a song sent as a file too; Files then
                    // leaves it out)
};

// One search. The words are found without regard to case, anywhere in a
// message's text or its attachment's file name; several words must all be
// there. No words at all asks for everything of the kind.
struct UltraIMMessageSearch {
    // "" = every conversation of the provider (ChatCube Direct; a provider
    // that can search one conversation at a time answers CapabilityMissing).
    std::string       conversationId;
    std::string       text;
    UltraIMSearchKind kind = UltraIMSearchKind::AnyKind;
    // "" = the newest matches; UltraIMSearchPage::nextCursor of the page
    // before = the ones older than it. A cursor belongs to the search that
    // produced it: the same provider, conversation, text and kind.
    std::string       cursor;
    int               limit = 50;   // at most this many per page (<= 0: 50)
};

// One page of what a search found, newest first.
struct UltraIMSearchPage {
    std::vector<UltraIMMessage> messages;
    // Where the next, older page starts; "" when the search has reached the
    // beginning of the history. A provider that reads history from its
    // service as it searches (Matrix) stops after a stretch of it, so a page
    // can hold fewer messages than asked for - even none - and still have a
    // cursor: ask again with it to search further back.
    std::string nextCursor;
};

// ============================================================================
// CONTACTS AND CONVERSATIONS
// ============================================================================

enum class UltraIMPresence {
    Unknown,
    Online,
    Away,
    DoNotDisturb,
    Offline
};

struct UltraIMContact {
    std::string     contactId;
    std::string     providerId;
    std::string     displayName;
    std::string     avatarPath;     // Local file, never a URL
    std::string     statusText;
    UltraIMPresence presence = UltraIMPresence::Unknown;
    // When they were last online, in milliseconds since the Unix epoch, UTC;
    // 0 while they are online, and when the network does not say or they do
    // not share it (UltraIM_SetLastSeenShared).
    int64_t         lastSeenMs = 0;
};

struct UltraIMConversation {
    std::string     conversationId;
    std::string     providerId;
    std::string     title;
    std::string     avatarPath;     // Local file, never a URL
    bool            isGroup = false;
    std::string     directContactId;    // The other person of a 1:1 conversation
    std::vector<std::string> memberIds; // Everyone in it, including the local user
    // A group's creator, who alone may remove other members ("" when the
    // network does not say, or any member may).
    std::string     ownerId;
    // The members' names where the network knows them (member id -> name);
    // one missing here is shown by its id.
    std::map<std::string, std::string> memberNames;
    // How many are in it when memberIds lists only some of them (a big
    // Telegram supergroup, asked for a page at a time); 0 when memberIds is
    // everyone.
    int             memberCount = 0;
    UltraIMPresence presence = UltraIMPresence::Unknown; // Of directContactId
    int64_t         lastSeenMs = 0;     // Of directContactId, as on UltraIMContact
    std::string     lastMessageSnippet;
    int64_t         lastMessageTimeMs = 0;
    int             unreadCount = 0;
    // End-to-end encrypted: only its members' devices can read what is in it.
    bool            isEncrypted = false;
    // A public group: listed for everyone on the network, who may join it
    // (UltraIM_FetchPublicGroups, UltraIM_JoinGroup); its owner sets it
    // (UltraIM_SetGroupPublic).
    bool            isPublic = false;
    // What the group is about, in a few lines ("" = none; UltraIM_SetGroupDescription).
    std::string     description;
    // Someone the owner has not let in yet wrote, or put them in this group:
    // to be accepted (UltraIM_AcceptRequest), left (UltraIM_LeaveConversation)
    // or blocked (UltraIM_BlockContact). Until then nothing can be written in it.
    bool            isRequest = false;
    // The owner compared the security code with the other person of a 1:1
    // conversation, and it was the same (UltraIM_SetContactVerified).
    bool            isVerified = false;
};

// What two people compare - face to face, in a call - to be sure that they
// write to each other and to nobody in between (UltraIM_FetchSecurityCode).
struct UltraIMSecurityCode {
    // Digits in groups to read out, the same on both people's screens.
    std::vector<std::string> groups;
    bool    isVerified = false;         // the owner said that they matched
    int64_t verifiedMs = 0;             // when
    // Every message has a key of its own that is thrown away, so a key stolen
    // later opens no old ones. False: the other side's program is older, or
    // nothing was written yet.
    bool    hasForwardSecrecy = false;
};

// A public group as the directory lists it (UltraIM_FetchPublicGroups).
struct UltraIMPublicGroup {
    std::string conversationId;     // the conversation it is once joined
    std::string title;
    std::string description;
    std::string ownerId;
    int         memberCount = 0;
    bool        joined = false;     // the local user is in it
};

// ============================================================================
// PROVIDERS
// ============================================================================

enum class UltraIMCapabilityFlags : uint32_t {
    NoCapabilities            = 0,
    TextMessages    = 1u << 0,
    GroupChats      = 1u << 1,
    FileTransfer    = 1u << 2,
    ImageMessages   = 1u << 3,
    VoiceCalls      = 1u << 4,
    VideoCalls      = 1u << 5,
    GroupCalls      = 1u << 6,
    Stickers        = 1u << 7,
    Reactions       = 1u << 8,   // UltraIM_SetReaction: react to a message (reactions are shown without it)
    EditMessage     = 1u << 9,
    DeleteMessage   = 1u << 10,
    ReadReceipts    = 1u << 11,
    TypingIndicator = 1u << 12,
    VoiceNotes      = 1u << 13,
    VideoNotes      = 1u << 14,
    E2EEncryption   = 1u << 15,
    OfflineMessages = 1u << 16,
    Channels        = 1u << 17,
    ForwardMessage  = 1u << 18,
    ReplyToMessage  = 1u << 19,
    AnonymousLogin  = 1u << 20,
    MultiDevice     = 1u << 21,
    PeerToPeer      = 1u << 22,  // 1:1 content travels directly between the devices
    LocalNetwork    = 1u << 23,  // Works on a LAN with no server at all
    AddContact      = 1u << 24,  // UltraIM_AddContact
    CreateGroup     = 1u << 25,  // UltraIM_CreateGroup
    AccountProfile  = 1u << 26,  // UltraIM_FetchAccountProfile / UltraIM_UpdateAccountProfile
    SignInProtection = 1u << 27, // UltraIM_SetSignInProtection: a password, an authenticator code
    AccountRecovery = 1u << 28,  // UltraIM_StartRecovery / FinishRecovery: back by a link e-mailed to the owner
    SearchMessages  = 1u << 29,  // UltraIM_SearchMessages: words, pictures, files and links in the history
    ManageGroups    = 1u << 30,  // UltraIM_RenameGroup, UltraIM_AddGroupMembers, UltraIM_RemoveGroupMember
    LeaveConversation = 1u << 31 // UltraIM_LeaveConversation: leave a group, delete a 1:1 conversation
};

inline UltraIMCapabilityFlags operator|(UltraIMCapabilityFlags a, UltraIMCapabilityFlags b) {
    return static_cast<UltraIMCapabilityFlags>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}
inline UltraIMCapabilityFlags operator&(UltraIMCapabilityFlags a, UltraIMCapabilityFlags b) {
    return static_cast<UltraIMCapabilityFlags>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}
inline bool UltraIM_HasCapability(UltraIMCapabilityFlags flags, UltraIMCapabilityFlags capability) {
    return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(capability)) != 0;
}

enum class UltraIMLoginType {
    UsernamePassword,   // Matrix, XMPP
    PhoneOTP,           // Telegram, WhatsApp
    QRCode,             // Scan from another device
    ApiKey,             // Telegram TDLib api_id + api_hash
    SsoOidc,            // Browser sign-in
    KeyPair             // ChatCube Direct: a key pair made on the device, no password
};

// Where a sign-in that takes more than one round stands (Telegram: the phone
// number, then the code Telegram sends, then the cloud password when the
// account has one; a new number registers with a name; or a QR code scanned
// from a signed-in app instead of the number and the code).
enum class UltraIMAuthStep {
    Idle,           // nothing asked (signed in, or not started); not `None`, which X11 #defines
    PhoneNumber,    // credentials.phoneNumber
    Code,           // credentials.otpCode: the code sent by SMS or to another device
    Password,       // credentials.password: the account's two-step password
    Registration,   // credentials.displayName: a new account's name
    // Nothing to type: the hint is a link (Telegram: tg://login?token=...) to
    // show as a QR code for a signed-in app to scan; the service refreshes
    // it (AuthStepChange, the new link), and goes on by itself - to Password
    // when the account has one, else signed in - once it is scanned. Asked
    // for with credentials.loginType QRCode (at the start, or in place of a
    // code that never came); a phone number given here starts over with it.
    OtherDevice,
    // Nothing to type: the hint is a web address (Mastodon: the server's
    // consent page) for the application to open in the browser; the provider
    // waits for the browser's answer and goes on by itself.
    Browser
};

struct UltraIMCredentials {
    // QRCode: sign in by a QR code scanned from a signed-in app (Telegram),
    // with no phoneNumber - see UltraIMAuthStep::OtherDevice.
    UltraIMLoginType loginType = UltraIMLoginType::UsernamePassword;
    std::string server;             // Homeserver / relay URL ("" = the provider's default)
    std::string username;
    std::string password;
    std::string displayName;        // KeyPair: the name shown to contacts
    // KeyPair, createAccount: the account's e-mail address, kept by the
    // provider's service for its owner alone (to recover the account) -
    // with phoneNumber, which is the same for it. Never shown to contacts.
    std::string email;
    bool        createAccount = false; // KeyPair: register a new identity
    // Also find and reach contacts on the local network, with no server
    // between (ChatCube Direct; always on when there is no relay). Remembered.
    bool        localNetwork = false;
    std::string phoneNumber;
    std::string otpCode;
    std::string apiId;
    std::string apiHash;
    std::string accessToken;        // Restored session
    std::string refreshToken;
};

// ---- The account's own details ---------------------------------------------
// The signed-in account as its owner sees it in an "Edit profile" window:
// the name its contacts see, and the e-mail address and phone number its
// service keeps for the owner alone, to recover the account with (ChatCube
// Direct: the relay; never part of what contacts or anyone else are told).
struct UltraIMAccountProfile {
    std::string displayName;
    std::string email;
    std::string phoneNumber;        // international form, "+49 151 ..." as typed
    // What the service says, read by FetchAccountProfile (an update ignores
    // them): whether the address is confirmed (the link e-mailed to it was
    // opened) and the number (the code sent to it came back,
    // UltraIM_VerifyContact), whether the service offers recovery at all
    // (and can text the phone a code), and whether this account has it on
    // (UltraIM_SetRecoveryEnabled). emailLinkFailed, phoneCodeFailed: the
    // last link for this address, the last code for this number, could not be
    // sent, so there is none to wait for.
    bool emailVerified = false;
    bool phoneVerified = false;
    bool recoveryAvailable = false;
    bool phoneCodesAvailable = false;
    bool emailLinkFailed = false;
    bool phoneCodeFailed = false;
    bool recoveryEnabled = false;
    // What an SMS costs the service: it texts the phone's code only for an
    // account whose owner pays for a plan (ChatCube Direct, relay 1.19: the
    // plan of the owner's ULTRA OS account, which the application shows the
    // service a pass for - UltraIM_ShowPlanPass). paidPlan: the service knows
    // one that is paid for now, until paidUntil (seconds since 1970; 0 for
    // none). Without one a number is kept and not confirmed, and
    // UltraIM_ResendContactCode is refused (PermissionDenied).
    bool    paidPlan = false;
    int64_t paidUntil = 0;
    // The service brings the account back by a link texted to the confirmed
    // number too (UltraIM_StartRecovery with the number).
    bool    phoneRecoveryAvailable = false;
    // Such a recovery was confirmed by the texted link, and the account is
    // handed to the computer that asked at this time (seconds since 1970; 0:
    // none under way) - unless its owner stops it before, from any device
    // signed in to it (UltraIM_StopRecovery). A ProfileChange event says when
    // this changes.
    int64_t recoveryWaitingUntil = 0;
    // The account cannot chat yet: the service takes no message, call,
    // contact or group from it before its e-mail address is confirmed
    // (ChatCube Direct, relay 1.20). What was written meanwhile is refused
    // (PermissionDenied); what others send arrives. True as well when there
    // is no address to confirm. A ProfileChange event says when it changes -
    // at once when the e-mailed link is opened.
    bool waitsForEmail = false;
    // The owner's profile picture: a square picture file (UTF-8 path, JPEG,
    // PNG or WebP) that the contacts see beside the name, "" for none.
    // FetchAccountProfile fills it and says whether the service takes one at
    // all (pictureSupported; ChatCube Direct does, end to end to the
    // contacts). An update applies it only with pictureChanged set - an
    // update without the flag leaves the picture as it is, so a host that
    // never shows it cannot remove it - and then "" removes it. The provider
    // keeps a copy: the file handed over may go once the update is done.
    std::string picturePath;
    bool pictureSupported = false;
    bool pictureChanged = false;
    // Whether the service can keep from others when the owner was last
    // online (lastSeenSupported), and whether it tells them now. Read by
    // FetchAccountProfile; an update ignores them - UltraIM_SetLastSeenShared
    // changes it.
    bool lastSeenSupported = false;
    bool lastSeenShared = true;
    // The version of the service's terms the owner accepted last ("1.0"), on
    // this device or - as the service remembers it - on another; "" for
    // none. Read by FetchAccountProfile; UltraIM_AcceptTerms changes it.
    std::string acceptedTerms;
};

// The two ways the service reaches the owner: a link by e-mail, a code by SMS.
enum class UltraIMContactChannel { Email, Phone };

// ---- Account recovery ------------------------------------------------------
// A new computer gets an account back without the old one: the service
// e-mails a link to the account's confirmed address, and once the owner has
// opened it and said yes, the computer that asked gets the account back
// (ChatCube Direct: the relay hands back the copy of the key it keeps while
// recovery is on). The asking computer finds out by asking again
// (FinishRecovery) until then; only it can - the provider keeps what proves
// it asked.
// An owner who cannot read the address any more asks with the account's
// confirmed phone number instead, and the link is texted (ChatCube Direct,
// relay 1.19). A number can come into other hands, so the account is handed
// over only waitSeconds after the link was confirmed, and until then every
// device signed in to it can stop it. FinishRecovery says NeedsInput all that
// time; the provider keeps such a recovery across restarts, and
// UltraIM_GetPendingRecovery says where it stands.
struct UltraIMRecoveryChallenge {
    std::string recoveryId;         // what FinishRecovery names
    int         expiresInSeconds = 0;
    bool        byPhone = false;    // the link goes by SMS to the number asked with
    int         waitSeconds = 0;    // byPhone: between the link's confirmation and the account
    // The service knows that this device has the account (the device showed
    // it: UltraIMDeviceSafety::isNotListedHere), and the link is on its way -
    // also with recovery off. False: a service that does not say whether the
    // address is an account's, or one that knows no such proof.
    bool        linkSent = false;
};
struct UltraIMRecoveryAnswer {
    std::string server;             // the same service StartRecovery asked
    std::string recoveryId;
};
// A recovery by the phone number this computer asked for and still waits
// for: what the provider kept of it (UltraIM_GetPendingRecovery).
struct UltraIMPendingRecovery {
    std::string server;
    std::string recoveryId;
    std::string address;            // the number it was asked with
    // The link was confirmed, and the account is handed over then (seconds
    // since 1970); 0 while the link has not been confirmed.
    int64_t     releaseAt = 0;
};

// ---- The account's devices ---------------------------------------------------
// One account on several devices (UltraIM_FetchDevices and the calls beside
// it; a provider says so with HasDeviceLinking). ChatCube Direct: every
// device has a key of its own, and which devices belong to the account is a
// list its main device signs - only that device adds and removes the others.
struct UltraIMDevice {
    std::string deviceId;
    std::string name;               // what the owner calls it ("Phone"); "" while it has no name
    bool        isMain = false;     // the device that adds and removes the others
    bool        isThisDevice = false;
    bool        isOnline = false;
    int64_t     addedMs = 0;        // since when it is one of the account's devices (0: not known)
    int64_t     lastOnlineMs = 0;   // when it was last connected (0: never, or not known)
    // Its owner had it logged out (UltraIM_LogOutDevice): it is let in no
    // more and is sent nothing, until the main device lets it back in or
    // removes it.
    bool        isLoggedOut = false;
    int64_t     loggedOutMs = 0;
    // It keeps the spare copy of the account's key (UltraIM_MakeSpareKey), as
    // far as this device knows: the main device of the one it gave it to,
    // a device of itself.
    bool        keepsSpareKey = false;
};

// What this device can do about the account's devices, as it stands
// (UltraIM_GetDeviceSafety). The account's key is on its main device alone:
// that one removes a device, lets one back in and makes the spare key; a
// linked device signs itself out. Any of them has another one logged out at
// once - which the service confirms with the owner, by a link e-mailed to the
// account's address - where the service offers that.
struct UltraIMDeviceSafety {
    bool        isMainDevice = false;
    bool        isLinkedDevice = false;
    bool        canLogOutDevices = false;
    std::string logOutAddress;          // where the confirming link goes ("" when it cannot)
    // What confirms a logout: a link e-mailed to logOutAddress, or - for an
    // owner who set one up for it (UltraIM_StartLogOutCodeSetup, on the main
    // device) - the code of an authenticator, typed where the logout is
    // asked for. With a code, nothing is e-mailed and the logout is at once.
    bool        logOutByCode = false;
    bool        canSetLogOutCode = false;   // this device may choose (the main device, and the service keeps one)
    // This device itself was logged out from another one: it is let in no
    // more, and keeps what it has. A linked device is let back in on the
    // main device; the main device asks for it itself (UltraIM_AskBackIn).
    bool        isLoggedOutHere = false;
    // The account and its chats are on this device, but the account's main
    // device is another one and this one is none of its devices: it is not
    // let in. Then, and as on a device without the account, it is recovered
    // here (UltraIM_StartRecovery: this becomes the main device) or this
    // device is linked (UltraIM_StartDeviceLink). The chats stay either way.
    bool        isNotListedHere = false;
    // The service says that the account was deleted there, and this device
    // cannot tell by itself that its owner did it (UltraIM_DeleteAccount on
    // the main device says so to the others; a web page of the service's
    // does not): the account and the chats are still here, and
    // UltraIM_DeleteAccount removes them - on any of its devices.
    bool        isDeletedAtService = false;
    // The spare key: a copy of the account's key that only a passphrase
    // opens, kept by one linked device, which becomes the main device with
    // it (UltraIM_BecomeMainDevice) should the main device be lost.
    bool        keepsSpareKey = false;  // this device keeps it
    int64_t     spareKeyMadeMs = 0;
    std::string spareKeyDeviceId;       // main device: the device that keeps it ("" none)
    std::string spareKeyPendingId;      // main device: the device one is on its way to ("" none)
};

// The history from another device of the account. A device that was linked
// has the messages written since; the ones from before are on the devices
// that were there, and one of those gives them to it - directly, device to
// device, when both are running (UltraIM_RequestHistory). The service keeps
// no history, and this does not change that.
//   Recent      the last 30 days
//   Everything  all of it
//   Nothing     none (UltraIM_RequestHistory: called off)
enum class UltraIMHistoryScope { Nothing, Recent, Everything };

// A device of the account that asks this one for the messages from before it
// was linked, and is not given them unasked - that happens only on the main
// device, for a device it linked a moment ago. The owner answers here
// (UltraIM_AnswerHistoryAsk): a linked device that came into the wrong hands
// cannot fetch what was written before it had a part in it.
struct UltraIMHistoryAsk {
    std::string deviceId;
    int64_t     sinceMs = 0;    // how far back it asks (0: everything)
    int64_t     askedMs = 0;    // since when it asks here
};

// Where that stands (UltraIM_GetHistoryState; a HistoryChange event says
// that it changed).
struct UltraIMHistoryState {
    bool                supported = false;  // this account is on another device that could give it
    UltraIMHistoryScope scope = UltraIMHistoryScope::Nothing;     // what was asked for (Nothing: none of it)
    bool                finished = false;   // all of that is here
    // Not finished, and no other device of the account can be reached now:
    // it goes on by itself when one is running (`deviceId`: the one it came
    // from so far, "" when none did).
    bool                waiting = false;
    // A device that was away for longer than its service keeps a message
    // fetches what it missed from another device, by itself: that is going
    // on (and `waiting` says when no device is there to give it).
    bool                catchingUp = false;
    std::string         deviceId;
    int                 chatsTotal = 0;     // 0 until the other device has said which chats it has
    int                 chatsDone = 0;
    int                 messages = 0;       // messages brought so far
    // The device that was asked (`approvalDeviceId`) gives nothing until
    // the owner allows it there - it asks, on its screen; this device asks
    // it again now and then. `refused`: the owner said no there, and
    // nothing more is asked for until UltraIM_RequestHistory is called again.
    bool                awaitsApproval = false;
    bool                refused = false;
    std::string         approvalDeviceId;
    // On a device that has the messages: who asks for them and waits for
    // the owner's word here (UltraIM_AnswerHistoryAsk).
    std::vector<UltraIMHistoryAsk> asks;
};

// Linking a device to the account: begun on the new device
// (UltraIM_StartDeviceLink), which shows a pairing code and a QR code, and
// joined on the account's main device (UltraIM_JoinDeviceLink) with that
// code, typed, or with what the QR code says. The two then make sure they
// talk to each other and to nobody in between: after a typed code both show
// a number the owner compares, and each asks; a QR code that was read needs
// none. Each step is told by a DeviceLinkChange event, and the owner's
// answer given with UltraIM_ConfirmDeviceLink.
//   Waiting   new device: showing its code, until the main device joins;
//             main device: talking to the new one
//   Compare   `number` is on both screens: the owner says whether it is the
//             same (on the main device that also links - `deviceName` is
//             what will receive the account's messages from now on)
//   Approve   main device, after a QR code: nothing to compare, but the
//             owner still says that `deviceName` is to be linked
//   Linking   the owner said yes; the rest happens by itself
//   Done      new device: the account is on it (`accountName`), and SignIn
//             signs in; main device: the new device is on the account's list
//   Failed    `errorText` says why; begin again
enum class UltraIMDeviceLinkStep { Idle, Waiting, Compare, Approve, Linking, Done, Failed };

struct UltraIMDeviceLink {
    UltraIMDeviceLinkStep step = UltraIMDeviceLinkStep::Idle;
    bool        isNewDevice = false;    // this is the device being linked
    std::string code;                   // new device: its pairing code as it is shown ("ABCD-EFGH")
    std::string qrText;                 // new device: what its QR code says
    std::string number;                 // Compare: the digits both screens show
    std::string deviceName;             // the new device's name
    std::string accountName;            // new device, Done: whose account it is linked to
    int64_t     expiresAtMs = 0;        // a pairing does not wait for ever
    std::string errorText;              // Failed
};

// What the main device joins a pairing with.
struct UltraIMDeviceLinkRequest {
    std::string code;                   // the pairing code as typed, or what the QR code said
    // Asked for first when sign-in is protected (UltraIM_GetSignInProtection):
    // whoever sits at an open ChatCube does not link a device with it.
    std::string password;
    std::string otpCode;
};

// What signing in asks of the user on this device (ChatCube Direct, whose
// identity is a key kept on the device). The password encrypts the key
// vault (Argon2id, XChaCha20-Poly1305 - UltraCrypt through UltraVault), so
// without it the key cannot be read; the authenticator code is a TOTP code
// (RFC 6238) from an authenticator app - UltraAuthenticator, or any other -
// checked by the provider, once per code. Stored by number: append only.
enum class UltraIMSignInProtection {
    DeviceKey = 0,                      // nothing to type: the key on this device signs in
    Password = 1,                       // the password, at every start
    AuthenticatorCode = 2,              // a code from the authenticator, at every start
    PasswordAndAuthenticatorCode = 3    // both
};
inline bool UltraIM_ProtectionHasPassword(UltraIMSignInProtection p) {
    return p == UltraIMSignInProtection::Password || p == UltraIMSignInProtection::PasswordAndAuthenticatorCode;
}
inline bool UltraIM_ProtectionHasCode(UltraIMSignInProtection p) {
    return p == UltraIMSignInProtection::AuthenticatorCode || p == UltraIMSignInProtection::PasswordAndAuthenticatorCode;
}

// A change of the sign-in protection (UltraIM_SetSignInProtection): what it
// becomes, proven with what it is now.
struct UltraIMProtectionChange {
    UltraIMSignInProtection protection = UltraIMSignInProtection::DeviceKey;
    std::string currentPassword;    // when there is a password now
    std::string currentCode;        // when a code is asked for now: the authenticator's code
    // When the new protection has a password: the new one ("" keeps the
    // current one, when there is one).
    std::string newPassword;
    // When the new protection asks for a code and an authenticator was set
    // up for it (UltraIM_StartAuthenticatorSetup): the code the
    // authenticator shows for it now, which proves it was added. Without a
    // set-up the current authenticator stays.
    std::string newCode;
};

enum class UltraIMConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Reconnecting,
    Error
};

struct UltraIMProviderInfo {
    std::string             providerId;
    std::string             displayName;
    std::string             version;
    std::string             iconPath;
    UltraIMCapabilityFlags  capabilities = UltraIMCapabilityFlags::NoCapabilities;
    UltraIMLoginType        loginType = UltraIMLoginType::UsernamePassword;
    UltraIMConnectionState  connectionState = UltraIMConnectionState::Disconnected;
    std::string             localUserId;   // Signed-in identity ("" when signed out)
    bool                    hasStoredSession = false; // Can sign in without asking the user
    UltraIMAuthStep         authStep = UltraIMAuthStep::Idle; // What SignIn needs next
    std::string             authHint;      // e.g. where the code went, the password's hint
    // Code step: the other way the code can be sent, in words for a button
    // ("Send it by SMS instead"); "" when the service offers none. Asked for
    // with UltraIM_ResendAuthCode.
    std::string             authResendHint;
    // Whoever is not a contact asks first (UltraIMConversation::isRequest),
    // and people can be blocked (UltraIM_BlockContact).
    bool                    contactRequests = false;
    // A chat, or messages in it, can be reported to the network's
    // moderators (UltraIM_Report).
    bool                    reporting = false;
    // The account's devices are listed, and one more is linked, from here
    // (UltraIM_FetchDevices, UltraIM_StartDeviceLink).
    bool                    deviceLinking = false;
    // The account can be deleted from here, at the service too
    // (UltraIM_DeleteAccount).
    bool                    accountDeletion = false;
};

// What a provider does with the words of one of our messages
// (UltraIM_EditMessage), beyond changing a text once it was sent, which the
// EditMessage capability says. The manager keeps an edit of a message still on
// its way until it can be made, so an application may ask at any time
// (UltraIM_CanEditMessage).
struct UltraIMEditSupport {
    bool captions = false;      // the words with a picture, a video or a file, once it was sent
    bool beforeSent = false;    // EditMessage takes a message SendX accepted that has not left yet (a
                                // provider with an outbox of its own): nothing is kept back for it
    bool lateWords = false;     // the words with a file are asked for when it was uploaded
                                // (UltraIM_WordsToSend), so they may change until then
};

// Reporting a chat, or some of its messages, to the network's moderators
// (UltraIM_Report). The network leads, a step at a time: each answer says
// what it needs next, and the next call brings it - the reason chosen, a
// few words - until it says Done.
//   Done            the report is made.
//   ChooseOption    one of `options` to be chosen (`title` asks which); the
//                   next call carries its id. An option may lead to more.
//   AddText         a few words about it, with `optionId` (`textOptional`:
//                   none may be given).
//   ChooseMessages  the chat cannot be reported as a whole for this: the
//                   messages are to be named (a report from a message).
struct UltraIMReportOption {
    std::string id;         // the network's own (opaque), handed back as it is
    std::string text;       // in the account's language, as the network words it
};
enum class UltraIMReportStep { Done, ChooseOption, AddText, ChooseMessages };
struct UltraIMReportState {
    UltraIMReportStep step = UltraIMReportStep::Done;
    std::string title;
    std::vector<UltraIMReportOption> options;
    std::string optionId;
    bool textOptional = false;
};

// How a picture handed to SendImage may be treated on its way.
//   Automatic  the provider makes of it what its network takes, when that is
//              needed (Telegram: a JPEG of moderate size, as its own apps
//              send; the others send the file as it is).
//   Prepared   the application made it what it should be - a smaller copy,
//              another format: sent as the picture it is, not prepared a
//              second time.
//   Original   the person's own file, byte for byte. Where a network
//              compresses every photo again (Telegram), it goes as a file
//              instead of as a photo.
enum class UltraIMPictureHandling { Automatic, Prepared, Original };

struct UltraIMSendOptions {
    std::string clientMessageId;    // Echoed in MessageDelivered and the server echo
    std::string replyToMessageId;   // "" = not a reply
    bool        silent = false;     // No notification at the recipient, if supported
    // A voice note's or a video's length, when the sender knows it (it
    // recorded it): the other side shows it before the file is there.
    double      durationSeconds = 0;
    // SendImage: what may be done to the picture on its way.
    UltraIMPictureHandling picture = UltraIMPictureHandling::Automatic;
};

struct UltraIMStickerPack {
    std::string packId;
    std::string title;
    std::string thumbnailPath;
    std::vector<std::string> stickerIds;
    std::vector<std::string> stickerPaths;  // Parallel to stickerIds
};

// ============================================================================
// CALLS
// ============================================================================

enum class UltraIMCallState {
    Ringing,        // Incoming, not answered yet / outgoing, not answered yet
    Connecting,     // Answered, media path being set up
    Active,
    Ended,
    Failed
};

// ============================================================================
// EVENTS
// ============================================================================

enum class UltraIMEventType {
    MessageReceive,         // message: a new message (also the server echo of our own)
    MessageDelivered,       // message.clientMessageId / messageId, deliveryStatus; when Failed,
                            // errorText says why in the network's own words, where it gave any
    MessageUpdate,          // message: edited text or reactions
    MessageDelete,          // message.messageId removed
    TypingChange,           // contactId, isTyping
    PresenceChange,         // contactId, presence
    ConversationUpdate,     // conversation: new or changed (title, unread, snippet)
    ConversationRemove,     // conversationId left or deleted
    ConnectionStateChange,  // connectionState, errorText
    AuthRequire,            // the session expired; sign in again
    AuthStepChange,         // authStep, errorText (the hint): SignIn wants that next
    CallReceive,            // callId, contactId, isVideo
    CallStateChange,        // callId, callState, errorText
    CallMediaChange,        // callId, isVideo: the other side turned its camera on or off;
                            // isScreenShare: what it sends is its screen (on) or not (off)
    NearbyChange,           // the people on the local network changed: fetch them again
    TransferProgress,       // message (its clientMessageId, conversationId): a file on its way -
                            // transferredBytes of totalBytes, isUpload (ours going out) or not
                            // (theirs coming in); it ends with the message's own events
                            // (MessageDelivered, or MessageUpdate with the attachment here)
    DeviceLinkChange,       // deviceLink: a device being linked came a step further
    DevicesChange,          // the account's devices changed (one linked, removed, renamed, logged out):
                            // fetch them again; contactId names a device that was just linked ("" otherwise);
                            // errorText, when not empty, is something to tell the owner (a spare key the
                            // other device did not take)
    HistoryChange,          // the history from another device (UltraIM_GetHistoryState): conversationId names
                            // a conversation that got older messages - fetch them again; "" says that where
                            // it stands changed (begun, waiting, finished)
    AccountGone,            // the account is on this device no more: it was removed on the main device,
                            // replaced as the main device, or signed itself out. errorText says which, as
                            // a sentence; the application is back at its first page
    ProfileChange,          // the service says something new of the account's profile (emailLinkFailed,
                            // phoneCodeFailed): fetch it again
    MessageEditFailed       // message (its clientMessageId, messageId): new words UltraIM_EditMessage had
                            // accepted did not get there - message.text is what the others have;
                            // errorText says why, where the network gave a reason
};

struct UltraIMEvent {
    UltraIMEventType        type = UltraIMEventType::MessageReceive;
    std::string             providerId;
    std::string             conversationId;
    std::string             contactId;
    UltraIMMessage          message;
    UltraIMConversation     conversation;
    UltraIMDeliveryStatus   deliveryStatus = UltraIMDeliveryStatus::Sent;
    UltraIMPresence         presence = UltraIMPresence::Unknown;
    int64_t                 lastSeenMs = 0;     // PresenceChange: as on UltraIMContact
    UltraIMConnectionState  connectionState = UltraIMConnectionState::Disconnected;
    bool                    isTyping = false;
    std::string             callId;
    bool                    isVideo = false;
    // CallMediaChange: the pictures are the other side's screen, not its
    // camera (UltraIM_SetCallScreenShare) - shown whole, not mirrored.
    bool                    isScreenShare = false;
    UltraIMCallState        callState = UltraIMCallState::Ringing;
    UltraIMAuthStep         authStep = UltraIMAuthStep::Idle;
    std::string             errorText;
    // TransferProgress.
    int64_t                 transferredBytes = 0;
    int64_t                 totalBytes = 0;
    bool                    isUpload = false;
    UltraIMDeviceLink       deviceLink;         // DeviceLinkChange
};

// ============================================================================
// RESULTS
// ============================================================================

enum class UltraIMResultCode {
    Ok,
    NotInitialized,
    ProviderNotFound,
    NotAuthenticated,
    NotConnected,
    AuthFailed,
    CapabilityMissing,
    InvalidArgument,
    NotFound,
    PermissionDenied,
    RateLimited,
    Timeout,
    NetworkError,
    PluginError,
    Unsupported,
    InvalidState,           // Not possible now (another call is in progress, ...)
    NeedsInput,             // SignIn: one more step - see UltraIMProviderInfo::authStep
    Unknown
};

struct UltraIMResult {
    UltraIMResultCode code = UltraIMResultCode::Unknown;
    bool              success = false;
    std::string       message;

    operator bool() const { return success; }

    static UltraIMResult Ok() { return {UltraIMResultCode::Ok, true, std::string()}; }
    static UltraIMResult Error(UltraIMResultCode code, const std::string& message) {
        return {code, false, message};
    }
};

// ============================================================================
// A STORAGE FOR LARGE FILES
// A file too large for a network's own way of sending can wait in an online
// storage until the other side fetches it. The application has the storage
// and the account in it (ChatCube: the owner's ULTRA OS Cloud), a provider
// only this interface (UltraIM_SetFileStore, UltraIM_GetFileStore) - and it
// encrypts what it stores: the storage sees bytes under a name of chance.
// ============================================================================

struct UltraIMFileStoreState {
    bool    isReady = false;            // the owner has an account in it, and uses it for this
    int64_t largestFileBytes = 0;       // the largest file it takes for somebody else (0: none)
};

// How somebody else gets at a stored file: which storage has it - the same
// name in every application, "ultraos" - and the word it is fetched by.
struct UltraIMStoredFile {
    std::string store;
    std::string share;
};

// Called from the thread the transfer runs on.
struct UltraIMTransferWatch {
    std::function<void(int64_t doneBytes, int64_t totalBytes)> onProgress;
    std::function<bool()> isStopped;    // true ends the transfer (InvalidState)
};

// Everything but State waits for the network: called from a thread that may.
// A failure's message is for the owner to read, in their language. Worth
// another try later: NetworkError, Timeout, RateLimited; the others are not.
class IUltraIMFileStore {
public:
    virtual ~IUltraIMFileStore() = default;

    virtual UltraIMFileStoreState State() = 0;
    // The file under this name - letters, digits, "-" - in the place of one
    // that has it. PermissionDenied: the owner's account does not allow it (its
    // size, or no room); NotAuthenticated: they have to sign in again.
    virtual UltraIMResult Put(const std::string& localPath, const std::string& name,
                              const UltraIMTransferWatch& watch, UltraIMStoredFile& stored) = 0;
    // A file somebody stored, with no account of the owner's. What is at
    // `localPath` already is the beginning of it, from an earlier try that
    // did not get through, and is gone on with; a failure leaves what came.
    // NotFound: it was deleted there. Unsupported: a storage unknown here.
    virtual UltraIMResult Fetch(const UltraIMStoredFile& stored, const std::string& localPath, int64_t expectedBytes,
                                const UltraIMTransferWatch& watch) = 0;
    // Ok also when there is none of this name. Asked for whether the storage
    // is ready or not: what is stored has to go also when nothing new is.
    virtual UltraIMResult Remove(const std::string& name) = 0;
};

// ============================================================================
// CONFIGURATION AND CALLBACKS
// ============================================================================

struct UltraIMConfig {
    std::string appId = "com.cloverleaf.chatcube"; // Vault key prefix, user agent
    std::string pluginDirectory;    // Provider modules ("" = none loaded from disk)
    std::string dataDirectory;      // Per-provider state (contacts, queues), UTF-8
    std::string cacheDirectory;     // Avatars and downloaded attachments, UTF-8
};

using UltraIMSubscriptionId = uint64_t;

// Runs a task on the application's chosen thread (ChatCube: the UI thread).
using UltraIMDispatcher           = std::function<void(std::function<void()> task)>;
using UltraIMEventCallback        = std::function<void(const UltraIMEvent& event)>;
// A call's picture: RGBA, 8 bits per channel, rows top first, width * 4
// bytes per row, valid only during the call. Runs on a media or capture
// thread, not through the dispatcher: hand it to something thread-safe
// (UltraCanvasVideoTile::PushFrame) and return.
using UltraIMVideoFrameCallback   = std::function<void(const uint8_t* rgba, int width, int height)>;
using UltraIMResultCallback       = std::function<void(const UltraIMResult& result)>;
using UltraIMConversationsCallback = std::function<void(const UltraIMResult& result,
                                                        const std::vector<UltraIMConversation>& conversations)>;
using UltraIMConversationCallback = std::function<void(const UltraIMResult& result,
                                                       const UltraIMConversation& conversation)>;
using UltraIMSecurityCodeCallback = std::function<void(const UltraIMResult& result,
                                                       const UltraIMSecurityCode& code)>;
using UltraIMPublicGroupsCallback = std::function<void(const UltraIMResult& result,
                                                       const std::vector<UltraIMPublicGroup>& groups)>;
using UltraIMContactsCallback     = std::function<void(const UltraIMResult& result,
                                                       const std::vector<UltraIMContact>& contacts)>;
using UltraIMMessagesCallback     = std::function<void(const UltraIMResult& result,
                                                       const std::vector<UltraIMMessage>& messages)>;
using UltraIMSearchCallback       = std::function<void(const UltraIMResult& result,
                                                       const UltraIMSearchPage& page)>;
// For providers: one page of a conversation's history, as FetchMessages
// gives it (UltraIM_SearchByFetching reads history through this).
using UltraIMFetchPage            = std::function<void(const std::string& conversationId,
                                                       const std::string& beforeMessageId, int limit,
                                                       UltraIMMessagesCallback onResult)>;
// What this account can react to one message with, the network's own order
// (the ones it puts first are the ones used most).
using UltraIMReactionsCallback    = std::function<void(const UltraIMResult& result,
                                                       const std::vector<std::string>& emoji)>;
using UltraIMReportCallback       = std::function<void(const UltraIMResult& result,
                                                       const UltraIMReportState& state)>;
using UltraIMStickerPacksCallback = std::function<void(const UltraIMResult& result,
                                                       const std::vector<UltraIMStickerPack>& packs)>;
using UltraIMKeyExportCallback    = std::function<void(const UltraIMResult& result, const std::string& data)>;
using UltraIMKeyImportCallback    = std::function<void(const UltraIMResult& result, int imported)>;
// A message's attachment once UltraIM_DownloadAttachment has it on disk
// (localPath set, isDownloaded true).
using UltraIMAttachmentCallback   = std::function<void(const UltraIMResult& result,
                                                       const UltraIMAttachment& attachment)>;
// Makes a preview picture of a picture or video file about to be sent: a
// JPEG, its longer side at most maxSide pixels, written to outJpegPath, its
// size in outWidth / outHeight. The application installs one
// (UltraIM_SetPreviewMaker) with its image and video libraries; a provider
// asks through UltraIM_MakePreview and sends the preview along with the
// file, so the other side sees something before the file has arrived.
// Returns false when it cannot read the file.
using UltraIMPreviewMaker = std::function<bool(const std::string& path, const std::string& mimeType, int maxSide,
                                               const std::string& outJpegPath, int& outWidth, int& outHeight)>;
using UltraIMRecoveryChallengeCallback = std::function<void(const UltraIMResult& result,
                                                            const UltraIMRecoveryChallenge& challenge)>;
using UltraIMDevicesCallback      = std::function<void(const UltraIMResult& result,
                                                       const std::vector<UltraIMDevice>& devices)>;
using UltraIMDeviceLinkCallback   = std::function<void(const UltraIMResult& result,
                                                       const UltraIMDeviceLink& link)>;
// The words of a spare key's passphrase, to show once (UltraIM_MakeSpareKey).
using UltraIMSpareKeyCallback     = std::function<void(const UltraIMResult& result,
                                                       const std::vector<std::string>& words)>;
using UltraIMAccountProfileCallback = std::function<void(const UltraIMResult& result,
                                                         const UltraIMAccountProfile& profile)>;
// Credentials a provider's service keeps for another provider (the ChatCube
// relay: the Telegram application's API ID and hash), to hand that
// provider's SignIn.
using UltraIMSharedCredentialsCallback = std::function<void(const UltraIMResult& result,
                                                            const UltraIMCredentials& credentials)>;
