// Plugins/UltraIM/direct/DirectProvider.h
// ChatCube Direct - the ULTRA OS native messenger as an UltraIM provider:
// key-pair identity, end-to-end encrypted messages peer to peer over WebRTC
// data channels, the relay for rendezvous, the offline queue and groups, and
// the local network for all of that between two ChatCubes with no relay
// A picture, a video or a file travels as sealed envelopes like a text: a
// "file" body with its name, size and preview picture, then the bytes in
// numbered parts (32 KiB each, one envelope per part), peer to peer over
// the link when it is up, else through the relay's queue - so a file reaches
// someone offline, and a group, with nothing added to the relay.
// The owner's profile picture goes the same way, to each contact: a sealed
// "picture" body with a version and the bytes (at most 32 KiB), sent again
// when it changes and to a contact added later; the relay never holds it.
// A copy counts as sent once it has left (the relay took it, or the link
// acknowledged it), and each message says which version its sender has
// ("pv"): a contact that has an older one, or lost the file, asks for it
// with a "picture-request" body and is sent it again.
//
// The identity's key vault opens by itself with the device key, or - as its
// owner chooses (SetSignInProtection) - only with a password (the vault
// encrypted under it: Argon2id, XChaCha20-Poly1305), and/or once the code
// of an authenticator app (UltraAuthenticator; TOTP, RFC 6238) is typed.
// SignIn then goes in steps, as Telegram's does: NeedsInput with the auth
// step Password, then Code. The e-mail address and phone number the owner
// gives (to recover the account) are kept in the vault and on the relay,
// for the owner alone.
// Version: 0.27.0 - the history given later than at linking is the owner's to allow: AnswerHistoryAsk,
//                   HandleHistoryWait, MayGiveHistory, the grant kept per device; historyAllowMs,
//                   historyApprovalAskMs, historyRefusedMs
// Version: 0.26.0 - CancelRecovery: the computer that asked for a recovery gives it up
// Version: 0.25.0 - RegisterWithPuzzle: the puzzle a relay (1.19, UltraShield) asks before it makes an ID
// Version: 0.24.0 - what an SMS costs (relay 1.19): ShowPlanPass, StopRecovery, GetPendingRecovery; a recovery by
//                   the phone number is kept in the start file while it waits (KeepRecovery, ResumeRecovery)
// Version: 0.23.0 - WaitsForEmail, NoteWaitsForEmail: no chat before the ID's e-mail address is confirmed (relay 1.20)
// Version: 0.20.0 - AcceptTerms, Report, DeleteAccount (DirectAccount.cpp)
// Version: 0.19.3 - NoteLetIn, LetInNews, LetInSince, TakeLetIn; NewDirectConversation, TellOfNewConversation
// Version: 0.19.2 - identitySettled_: the worker leaves the identity alone while a sign-in is writing it;
//                   SharedText, for the owner's name
// Version: 0.19.1 - an edit of a message that has not left yet waits for it, or goes along with its large file
//                   (LeavesLater); GetEditSupport
// Version: 0.19.0 - an ID that is on this device, and does not let it in, is recovered or linked here: mainElsewhere_,
//                   TakesAnIdentity
// Version: 0.18.2 - a message that left by an older list of its recipient's devices also goes to those that were
//                  linked by then (NoteLeftBy, SendLate)
// Version: 0.18.1 - a copy for a device that is logged out as far as is known is held back and the relay asked
//                  (HoldBack, AskAboutWithheld): a device that is back before everybody knows misses nothing
// Version: 0.18.0 - files larger than 64 MiB go through an online storage of the application's, encrypted before
//                  they leave (DirectCloudFiles.h, DirectFileSeal.h, DirectLargeFiles.cpp); a file's size is
//                  looked at before it is read
// Version: 0.17.3 - MayLinkTo (tests)
// Version: 0.17.2 - ReadOwnDevicesThen, ToldOwnDevices; ForgetNewestOwnDevice (tests)
// Version: 0.17.1 - TryOwnLinksAfresh: a file or the history asked for by the owner tries its link at once;
//                   ProviderTimings::fileLinkRetryMs
// Version: 0.17.0 - a file of an earlier message fetched from another of the owner's devices: FileWant, WantFile,
//                   TendFiles, HandleFileRequest, HandleFilePart; ProviderTimings::fileWaitMs, fileFreshMs;
//                   catching up after a long absence: BeginCatchUp, NoteOnline, catchUpAfterMs, catchUpMarginMs
// Version: 0.16.0 - the history from another of the owner's devices (DirectOwnHistory.cpp): RequestHistory,
//                   GetHistoryState; history-request / history bodies, over a direct link only
// Version: 0.15.0 - two devices of the owner link directly through the relay too (LinkWithOwnDevice; relay 1.15
//                   passes their signalling), not only on a local network
// Version: 0.14.1 - Attempt::postedBy: a copy is being posted by one relay client, and by none once that is replaced
// Version: 0.14.0 - a logout confirmed by an authenticator's code (relay 1.14): LogOutDevice and AskBackIn take
//                   the code; StartLogOutCodeSetup, FinishLogOutCodeSetup, RemoveLogOutCode (DirectDevicesOut.cpp)
// Version: 0.13.0 - a linked device makes a group and changes its members: it signs the entry itself
//                   (SignRosterEntry; relay 1.14)
// Version: 0.12.0 - a call rings on every device of the person called, and a linked device calls
// Version: 0.11.0 - the local network is between devices: a linked device takes part, the owner's own devices
//                   connect and link to each other (AcceptsLanDevice, OnLanPeerUp by address)
// Version: 0.10.0 - a direct link is between two devices, and signalling is a device's: signed with its own key,
//                   naming both devices (SendSignal, TakeSignal); a linked device links directly too
// Version: 0.9.0 - what the owner did on one device holds on their others: a chat read, a message deleted for
//                  oneself, a chat deleted, somebody blocked (TellOwnDevices, HandleStateBody -
//                  DirectOwnState.cpp)
// Version: 0.8.0 - a device taken out, and the way back from a lost main device: RemoveDevice, LeaveDevice,
//                  LogOutDevice, LetDeviceBackIn (DirectDevicesOut.cpp); the spare key - MakeSpareKey,
//                  GiveSpareKey, BecomeMainDevice, DeleteSpareKey (DirectSpareKey.h, DirectSpareDevices.cpp).
//                  A device that is off its ID's list learns so, and the ID is on it no more
// Version: 0.7.0 - an account on several devices: a device is linked (StartDeviceLink, JoinDeviceLink,
//                  ConfirmDeviceLink; FetchDevices, RenameDevice), a linked device knows its ID's public key
//                  alone (IsLinkedDevice), and what the owner writes goes to their other devices
// Version: 0.6.0 - everything is a device's: this device signs in with its own key, publishes its own prekeys,
//                  and a copy is sealed for each device of its recipient, in a session between the two devices
//                  (addresses, DirectDevices.h; others' lists: DirectPeerDevices.cpp). The ID's key signs the
//                  list of devices; nothing is sealed under the two IDs' one key any more. DevicesOf
// Version: 0.5.0 - this device has a key of its own, beside the ID's, and the ID's devices are a list the ID signs
//                  (DirectDevices.h): begun at the first sign-in with this device as its main one, kept in the
//                  record and in step with the relay's copy (relay 1.10; DirectOwnDevices.cpp). GetDeviceId,
//                  GetOwnDevices
// Version: 0.4.0 - FetchSecurityCode, SetContactVerified
// Version: 0.3.2 - SetCallVideoCapable: a test's side without video
// Version: 0.3.1 - sharing the screen in a call (CanShareScreen, SetCallScreenShare, SendCallScreenFrame)
// Version: 0.3.0 - every message sealed with a key of its own, from a session with forward secrecy, also against a
//                  quantum computer (DirectSessions.h); the prekeys published and asked for, what could not be
//                  read asked for again (DirectKeys.cpp); ProcessEnvelope says whether it was read
// Version: 0.2.0 - whoever is no contact asks first: a few words, and nothing goes back until the owner accepts
//                  (requests, blocking: DirectPeople.cpp); a group's members are those its signed list names
//                  (DirectGroups.cpp); a file's parts count only from who sent it; an old edit changes nothing;
//                  the database encrypted with a key from the vault, opened at the sign-in
// Version: 0.1.20 - when a contact was last online, as the relay says it (last_seen, relay 1.7):
//                   NotePresence, EffectiveLastSeen; SetLastSeenShared
// Version: 0.1.19 - the files that arrived (pictures, videos, documents and their previews) kept with the
//                  data too (MediaPath: <data>/<provider>/media), moved there from the cache's media
//                  folder at the first start, the messages' records with them (MoveMediaOutOfCache)
// Version: 0.1.18 - the contacts and groups read again each time the relay's socket opens (RefreshContacts):
//                  someone who added us while it was closed - at the start, before it was up - is not
//                  missed; the profile pictures kept with the data, not in the cache (PicturePath,
//                  MovePicturesOutOfCache); the phone number as the relay takes it (25 characters)
// Version: 0.1.17 - the profile picture checked for: sent only once it has left, asked for again by a
//                  contact whose copy is older or gone ("pv", "picture-request"); a request the relay
//                  refuses is split, so one copy it will not take does not drop the others in it
// Version: 0.1.16 - the profile picture: the owner's sent to every contact end to end (a "picture" body),
//                  the contacts' kept and shown beside their names
// Version: 0.1.15 - group revisions (relay 1.6): a record older than the newest applied is dropped,
//                  and a group we were taken out of stays out
// Version: 0.1.14 - a group request reports the group as the relay's reply has it, not a re-read
//                  of the store that an older group.update can have overwritten (the flaky rename)
// Version: 0.1.13 - a group's description; the owner blocks and unblocks members
// Version: 0.1.12 - public groups (relay 1.5): the directory, joining one, the owner's public / private
// Version: 0.1.11 - TransferProgress: a file's parts counted as they leave and as they arrive
// Version: 0.1.10 - EditMessage (an "edit" body), SendVoiceNote, a reply's quote filled in from the store;
//                   a contact added by someone else (contact.added, the local network's "contact")
// Version: 0.1.9 - renaming on a relay before 1.3.0 (405) says so, not "the relay refused the request"
// Version: 0.1.8 - a group renamed (PATCH /v1/groups/{id}), members added and removed, a group left
//                  and a 1:1 conversation deleted on this device; the group's owner and members' names
//                  on its conversation
// Version: 0.1.7 - DeleteMessage / GetDeleteChoices: for oneself always; for everyone the sender's text until
//                  it is read, a file at any time, anything in a group
// Version: 0.1.6 - SearchMessages: the history searched in the store, one conversation or all
// Version: 0.1.5 - the e-mail address confirmed by the link the relay e-mails; recovery by an e-mailed link
//                  (POST /v1/recovery/poll with the token only this computer holds)
// Version: 0.1.4 - confirming the e-mail and phone with the relay's codes; account recovery (the relay
//                  keeps a copy of the key while it is on, and gives it back for codes sent to both)
// Version: 0.1.3 - the account's profile (name, e-mail, phone); a password and/or an authenticator code to sign in
// Version: 0.1.2 - pictures, videos and files sent and received in parts; DownloadAttachment
// Version: 0.1.1 - FetchSharedCredentials: the Telegram application's keys from the relay
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "DirectCalls.h"
#include "DirectCloudFiles.h"
#include "DirectCrypto.h"
#include "DirectDevices.h"
#include "DirectHistory.h"
#include "DirectLan.h"
#include "DirectLinking.h"
#include "DirectLinks.h"
#include "DirectRelayClient.h"
#include "DirectRoster.h"
#include "DirectSessions.h"
#include "DirectStore.h"

#include "UltraIM/UltraIMPlugins.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraIMDirect {

// A text that one thread changes while others read it: what is read is a copy
// of its own, made under the lock. Used like a std::string that is only
// assigned and copied; anything else goes through Get().
class SharedText {
public:
    SharedText() = default;
    SharedText(const SharedText&) = delete;
    SharedText& operator=(const SharedText&) = delete;

    SharedText& operator=(const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex_);
        text_ = text;
        return *this;
    }
    std::string Get() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return text_;
    }
    operator std::string() const { return Get(); }

private:
    mutable std::mutex mutex_;      // nothing else is locked under it
    std::string text_;
};

// Timings, overridable for tests.
struct ProviderTimings {
    int64_t linkTimeoutMs = 10000;      // a data channel that is not open by then is abandoned
    int64_t relayFallbackMs = 8000;     // an unconfirmed 1:1 message goes to the relay queue after this
    int64_t linkAckTimeoutMs = 10000;   // a copy sent on a channel and not acknowledged is resent
    int64_t linkRetryMs = 60000;        // a device a link did not open to is not tried again before this
    int     tickMs = 250;
    int     lanDiscoveryMs = 4000;      // how often the local network is browsed (0: never)
    int64_t lanAddTimeoutMs = 10000;    // adding someone nearby waits this long for the handshake
    int64_t linkPollMs = 1000;          // how often a pairing asks the relay for the other side's frames
    int64_t sessionCheckMs = 30000;     // how often a device without its connection asks whether it is let in
    int64_t storageRetryMs = 5000;      // the first pause when an online storage does not answer
    int64_t historyAskMs = 20000;       // a page of the history asked of another device and not answered is asked again
    int     historyPage = 100;          // how many messages are asked for at once (DirectHistory.h: kHistoryPageLimit)
    int64_t historyPauseMs = 0;         // a breath between an answer and the next question (tests: to stop in between)
    int64_t historyTakeMs = 0;          // tests: how long an answer takes to be written down (a slow disk)
    int64_t historyRecentMs = 30LL * 24 * 60 * 60 * 1000;   // "the last 30 days"
    int64_t catchUpAfterMs = 0;         // away for longer than this, a device asks the others for what it missed
                                        // (0: for as long as the relay keeps a message, less a day)
    int64_t catchUpMarginMs = 60 * 60 * 1000;   // ... from this much before it went away
    int64_t historyAllowMs = 15 * 60 * 1000;    // the main device gives a device it linked the earlier chats
                                                // unasked for this long after linking it (DirectHistory.h)
    int64_t historyApprovalAskMs = 15000;       // a device that waits for the owner's word on another asks it again this often
    int64_t historyRefusedMs = 60 * 60 * 1000;  // a refusal holds this long for a device that cannot be told of it
    int64_t fileWaitMs = 8000;          // a file asked of the owner's other devices: none reachable by then, said so
    int64_t fileLinkRetryMs = 2000;     // ... and while it waits, a link with one of them is tried this often
    int64_t fileFreshMs = 10 * 60 * 1000;   // a message this young may get its file from its sender still
};

class DirectProvider : public IUltraIMProviderPlugin {
public:
    explicit DirectProvider(std::string providerId = "direct");
    ~DirectProvider() override;

    // ---- identity -----------------------------------------------------------
    std::string GetProviderId() const override { return providerId_; }
    std::string GetDisplayName() const override { return "ChatCube Direct"; }
    std::string GetVersion() const override { return "0.1.0"; }
    UltraIMCapabilityFlags GetCapabilities() const override;
    UltraIMLoginType GetLoginType() const override { return UltraIMLoginType::KeyPair; }

    // ---- lifecycle ----------------------------------------------------------
    UltraIMResult Initialize(const UltraIMConfig& config, UltraIMEventSink sink) override;
    void Shutdown() override;

    // ---- session ------------------------------------------------------------
    // credentials.server: the relay URL (remembered) - none at all: the
    // local network only; createAccount makes a new identity on this device
    // when it has none; displayName is shown to contacts; localNetwork also
    // finds and reaches contacts on the local network (remembered).
    void SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) override;
    void SignOut() override;
    UltraIMConnectionState GetConnectionState() const override { return state_.load(); }
    std::string GetLocalUserId() const override;
    bool HasStoredSession() const override;
    // Password, then Code, while a protected sign-in waits for them.
    UltraIMAuthStep GetAuthStep() const override { return authStep_.load(); }
    std::string GetAuthHint() const override;

    // ---- the account's profile and its sign-in protection -------------------------
    void FetchAccountProfile(UltraIMAccountProfileCallback onResult) override;
    // The name to the relay and the local network's next announcement, the
    // e-mail and phone into the vault and to the relay (PUT /v1/profile).
    void UpdateAccountProfile(const UltraIMAccountProfile& profile, UltraIMResultCallback onResult) override;
    UltraIMSignInProtection GetSignInProtection() const override;
    UltraIMResult StartAuthenticatorSetup(std::string& outOtpAuthUri) override;
    // On the worker thread (the password is stretched, twice when it changes).
    void SetSignInProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult) override;

    // ---- confirming the e-mail and phone; account recovery ----------------------------
    // The relay e-mails the link that confirms the address and texts the
    // phone's code, and checks it (POST /v1/profile/verify; /verify/resend
    // for another). Recovery on: the relay gets a copy of this ID's key,
    // which it keeps encrypted with its recovery key (PUT /v1/recovery/escrow);
    // off: it deletes it. On a computer without an ID, StartRecovery (POST
    // /v1/recovery/start) has a link e-mailed; FinishRecovery asks (POST
    // /v1/recovery/poll, with the poll token kept from the start) whether it
    // was approved, and once it was, the key comes back and the ID is stored
    // here as if it had been made here. A device that holds the ID and is not
    // on its list (mainElsewhere_) recovers it in the same way: it is that
    // same ID or none, what the device keeps - the chats, the password - stays,
    // and at its next sign-in it is the main device. It signs what it asks
    // for with the ID's key (AskForRecovery), so the relay (1.17) sends the
    // link with recovery off too, and gives back the leave without a key.
    void VerifyContact(UltraIMContactChannel channel, const std::string& code, UltraIMResultCallback onResult) override;
    void ResendContactCode(UltraIMContactChannel channel, UltraIMResultCallback onResult) override;
    void SetRecoveryEnabled(bool enabled, UltraIMResultCallback onResult) override;
    void SetLastSeenShared(bool shared, UltraIMResultCallback onResult) override;
    void StartRecovery(const std::string& server, const std::string& address,
                       UltraIMRecoveryChallengeCallback onResult) override;
    void FinishRecovery(const UltraIMRecoveryAnswer& answer, UltraIMResultCallback onResult) override;
    // What an SMS costs (relay 1.19). The relay texts the phone's code only
    // for an ID whose owner pays for a plan, and knows that from a pass the
    // owner's ULTRA OS account signed (PUT /v1/profile/plan). An ID comes back
    // by a link texted to its confirmed number too: StartRecovery with the
    // number. The relay hands it over a day after the link was confirmed, so
    // what proves that this computer asked is kept in the start file
    // (recovery_*: it is asked for again after a restart), and every device
    // of the ID can stop it meanwhile (DELETE /v1/recovery/waiting).
    void ShowPlanPass(const std::string& pass, UltraIMResultCallback onResult) override;
    void StopRecovery(UltraIMResultCallback onResult) override;
    bool GetPendingRecovery(UltraIMPendingRecovery& outRecovery) override;
    void CancelRecovery() override;     // what this computer asked for, given up

    // ---- data ---------------------------------------------------------------
    void FetchConversations(UltraIMConversationsCallback onResult) override;
    void FetchMessages(const std::string& conversationId, const std::string& beforeMessageId, int limit,
                       UltraIMMessagesCallback onResult) override;
    void SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) override;
    void FetchContacts(UltraIMContactsCallback onResult) override;
    void FetchNearbyContacts(UltraIMContactsCallback onResult) override;
    void AddContact(const std::string& address, UltraIMConversationCallback onResult) override;
    void CreateGroup(const std::string& title, const std::vector<std::string>& memberIds,
                     UltraIMConversationCallback onResult) override;
    // Through the relay, which tells every member (group.update). Only the
    // group's owner takes someone else out; anyone leaves. Leaving a 1:1
    // conversation deletes it and its messages here, and keeps the contact.
    void RenameGroup(const std::string& conversationId, const std::string& title,
                     UltraIMConversationCallback onResult) override;
    void AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                         UltraIMConversationCallback onResult) override;
    void RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                           UltraIMResultCallback onResult) override;
    void LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) override;
    // Public groups (relay 1.5): GET /v1/public-groups, POST .../join,
    // PUT .../public (the owner's). Messages in one are sealed for each
    // member as in any group - the relay reads none of them.
    void FetchPublicGroups(const std::string& query, UltraIMPublicGroupsCallback onResult) override;
    void JoinGroup(const std::string& conversationId, UltraIMConversationCallback onResult) override;
    void SetGroupPublic(const std::string& conversationId, bool isPublic,
                        UltraIMConversationCallback onResult) override;
    // A group's description (PATCH /v1/groups/{id}); the owner's blocks
    // (PUT / DELETE /v1/groups/{id}/blocked/{user}, GET .../blocked).
    void SetGroupDescription(const std::string& conversationId, const std::string& description,
                             UltraIMConversationCallback onResult) override;
    void BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                          UltraIMResultCallback onResult) override;
    void UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                            UltraIMResultCallback onResult) override;
    void FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) override;
    // Whoever is not a contact asks first (DirectPeople.cpp). The relay is
    // told whom the owner accepts and blocks (1.8), and stops the rest before
    // it gets here; this device decides all the same.
    bool HasContactRequests() const override { return true; }
    void AcceptRequest(const std::string& conversationId, UltraIMResultCallback onResult) override;
    void BlockContact(const std::string& contactId, UltraIMResultCallback onResult) override;
    void UnblockContact(const std::string& contactId, UltraIMResultCallback onResult) override;
    void FetchBlockedContacts(UltraIMContactsCallback onResult) override;
    // The security code of our key and theirs. An ID is the hash of a key, so
    // what comparing it proves is that the ID is the right person's.
    void FetchSecurityCode(const std::string& contactId, UltraIMSecurityCodeCallback onResult) override;
    void SetContactVerified(const std::string& contactId, bool verified, UltraIMResultCallback onResult) override;
    // "telegram": the Telegram application's API ID and hash the relay keeps
    // (GET /v1/telegram-credentials; NotFound when it keeps none).
    void FetchSharedCredentials(const std::string& forProviderId, UltraIMSharedCredentialsCallback onResult) override;

    // ---- sending ------------------------------------------------------------
    UltraIMResult SendText(const std::string& conversationId, const std::string& text,
                           const UltraIMSendOptions& options) override;
    // A file of ours, in parts (up to 64 MiB), with its preview picture when
    // the application makes one (UltraIM_SetPreviewMaker). The outcome as
    // for a text; our own row is in the store at once, pointing at the file.
    UltraIMResult SendImage(const std::string& conversationId, const std::string& localPath,
                            const std::string& caption, const UltraIMSendOptions& options) override;
    UltraIMResult SendVideo(const std::string& conversationId, const std::string& localPath,
                            const std::string& caption, const UltraIMSendOptions& options) override;
    UltraIMResult SendFile(const std::string& conversationId, const std::string& localPath,
                           const UltraIMSendOptions& options) override;
    // A recording, sent as a file is, as kind "audio" with its length
    // (options.durationSeconds).
    UltraIMResult SendVoiceNote(const std::string& conversationId, const std::string& localPath,
                                const UltraIMSendOptions& options) override;
    // Our own message's new text - a text, or a picture's, a video's or a
    // file's caption - changed here at once and on the other side by an
    // "edit" body on the message's path; MessageUpdate follows with
    // isEdited set. Only the sender's own, and only what is not empty for a text.
    UltraIMResult EditMessage(const std::string& conversationId, const std::string& messageId,
                              const std::string& newText) override;
    // Any message of ours, sent or not: the outbox is on this device.
    UltraIMEditSupport GetEditSupport() const override {
        UltraIMEditSupport support;
        support.captions = true;
        support.beforeSent = true;
        return support;
    }
    // Everything arrives by itself (the sender pushes the parts): this waits
    // for the file when it is still on its way, and answers from disk when
    // it is here.
    void DownloadAttachment(const std::string& conversationId, const std::string& messageId,
                            UltraIMAttachmentCallback onResult) override;
    // ChatCube's own rules. For oneself: any message, any time. For
    // everyone, by its sender: a text until the other person has read it, a
    // picture, video or file at any time, and anything in a group at any
    // time (a group has no read receipts). The other side checks the same
    // before it lets a message go.
    UltraIMResult DeleteMessage(const std::string& conversationId, const std::string& messageId,
                                UltraIMDeleteScope scope) override;
    UltraIMDeleteChoices GetDeleteChoices(const std::string& conversationId,
                                          const std::string& messageId) const override;
    UltraIMResult MarkRead(const std::string& conversationId, const std::string& upToMessageId) override;
    UltraIMResult SetTyping(const std::string& conversationId, bool isTyping) override;

    // ---- calls (1:1 voice and video) --------------------------------------
    bool CanCall(const std::string& conversationId, bool video) const override;
    UltraIMResult StartCall(const std::string& conversationId, bool video, std::string& outCallId) override;
    UltraIMResult AcceptCall(const std::string& callId, bool video) override;
    UltraIMResult EndCall(const std::string& callId) override;
    UltraIMResult SetCallMuted(const std::string& callId, bool muted) override;
    UltraIMResult SetCallCamera(const std::string& callId, bool on) override;
    UltraIMResult SetCallVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                    UltraIMVideoFrameCallback local) override;
    bool CanShareScreen(const std::string& callId) override;
    UltraIMResult SetCallScreenShare(const std::string& callId, bool on, int width, int height) override;
    UltraIMResult SendCallScreenFrame(const std::string& callId, const uint8_t* rgba, int width,
                                      int height) override;

    // ---- the account's devices (DirectLinkDevices.cpp) ---------------------------
    // The devices on the ID's signed list, with what the relay tells their
    // owner of each: its name, since when, when it was last connected.
    bool HasDeviceLinking() const override { return true; }
    void FetchDevices(UltraIMDevicesCallback onResult) override;
    void RenameDevice(const std::string& deviceId, const std::string& name, UltraIMResultCallback onResult) override;
    // Linking a device (DirectLinking.h): StartDeviceLink on a ChatCube that
    // has no ID, JoinDeviceLink on the ID's main device. The new device ends
    // with the ID's public key and its place on the ID's list - never with
    // the ID's key - and signs in with its own.
    void StartDeviceLink(const std::string& server, const std::string& deviceName,
                         UltraIMDeviceLinkCallback onResult) override;
    void JoinDeviceLink(const UltraIMDeviceLinkRequest& request, UltraIMDeviceLinkCallback onResult) override;
    void ConfirmDeviceLink(bool confirmed, UltraIMResultCallback onResult) override;
    void CancelDeviceLink() override;
    UltraIMDeviceLink GetDeviceLink() const override;
    // A linked device: it knows whose it is and does not hold the ID's key.
    // What is signed with that key is the main device's to do.
    bool IsLinkedDevice() const { return identity_.IsKnown() && !identity_.IsValid(); }
    // A device taken out (DirectDevicesOut.cpp), and the spare key
    // (DirectSpareDevices.cpp).
    UltraIMDeviceSafety GetDeviceSafety() const override;
    void RequestHistory(UltraIMHistoryScope scope, UltraIMResultCallback onResult) override;
    UltraIMHistoryState GetHistoryState() const override;
    void AnswerHistoryAsk(const std::string& deviceId, bool allow, UltraIMResultCallback onResult) override;
    void RemoveDevice(const std::string& deviceId, bool eraseHistory, UltraIMResultCallback onResult) override;
    void LeaveDevice(bool eraseHistory, UltraIMResultCallback onResult) override;
    void LogOutDevice(const std::string& deviceId, const std::string& code, UltraIMResultCallback onResult) override;
    void LetDeviceBackIn(const std::string& deviceId, UltraIMResultCallback onResult) override;
    void AskBackIn(const std::string& code, UltraIMResultCallback onResult) override;
    UltraIMResult StartLogOutCodeSetup(std::string& outOtpAuthUri) override;
    void FinishLogOutCodeSetup(const std::string& code, UltraIMResultCallback onResult) override;
    void RemoveLogOutCode(UltraIMResultCallback onResult) override;
    void MakeSpareKey(const std::string& deviceId, UltraIMSpareKeyCallback onResult) override;
    void GiveSpareKey(const std::string& typedPassphrase, UltraIMResultCallback onResult) override;
    void BecomeMainDevice(const std::string& passphrase, UltraIMResultCallback onResult) override;
    void DeleteSpareKey(UltraIMResultCallback onResult) override;

    // ---- the terms, reports, and the ID's end (DirectAccount.cpp) ---------------
    // The terms' version is kept here and told to the relay (PUT /v1/terms,
    // relay 1.18), which tells it to the owner's other devices.
    void AcceptTerms(const std::string& version, UltraIMResultCallback onResult) override;
    std::string GetAcceptedTerms() const;
    // To the operator of the relay (POST /v1/reports, relay 1.18): the person
    // or the group, a reason, a note, and the text of the messages named -
    // which leave this device unsealed for it, no other way.
    bool CanReport() const override { return relayTakesReports_; }
    void Report(const std::string& conversationId, const std::vector<std::string>& messageIds,
                const std::string& optionId, const std::string& text, UltraIMReportCallback onResult) override;
    // On the main device: at the relay (POST /v1/account/delete, relay 1.18),
    // then here with the chats. Without a relay, here.
    bool CanDeleteAccount() const override { return true; }
    void DeleteAccount(const std::string& code, UltraIMResultCallback onResult) override;

    // ---- this device among the owner's (DirectDevices.h) ---------------------
    // This device's id ("" before the first sign-in), and the owner's device
    // list as this device follows it: begun here, or read from the relay.
    std::string GetDeviceId() const;
    DeviceListState GetOwnDevices() const;
    // Somebody's device list as this device follows it (DirectPeerDevices.cpp):
    // whom their copies are sealed for. The owner's own for the owner.
    DeviceListState DevicesOf(const std::string& userId);

    // ---- for tests ----------------------------------------------------------
    void SetTimings(const ProviderTimings& timings) { timings_ = timings; }
    // Whether 1:1 copies have gone over a data channel (true) or the relay.
    int  CountSentOverLink() const { return sentOverLink_.load(); }
    int  CountSentOverRelay() const { return sentOverRelay_.load(); }
    bool IsLinkOpen(const std::string& userId);                 // with any device of theirs
    bool IsLinkOpenTo(const std::string& address) { return links_.IsOpen(address); }
    // Whether a link with that device would be begun now - not while one
    // that did not open, or that ended, is fresh (MayTryLink).
    bool MayLinkTo(const std::string& address);
    // How many links this device began with that device (not those it answered).
    int  CountLinkAttemptsTo(const std::string& address) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = linkAttempts_.find(address);
        return it == linkAttempts_.end() ? 0 : it->second;
    }
    void SetCallTimings(const CallTimings& timings) { calls_.SetTimings(timings); }
    // false: calls do not open the microphone and speaker.
    void SetCallUseDevices(bool useDevices) { calls_.SetUseDevices(useDevices); }
    UltraRtcHandle GetCallAudioTrack(const std::string& callId) { return calls_.GetAudioTrack(callId); }
    UltraRtcHandle GetCallVideoTrack(const std::string& callId) { return calls_.GetVideoTrack(callId); }
    void SetCallVideoConfig(const UltraRtcVideoConfig& config) { calls_.SetVideoConfig(config); }
    // As if this build had no VP8 codec (false): its calls take no video.
    void SetCallVideoCapable(bool capable) { calls_.SetVideoCapable(capable); }
    // The local network: the port we listen on (0: not running), and an
    // address to reach without mDNS (a person typed it in; tests).
    int  GetLanPort() const { return lan_.GetPort(); }
    void AddLanAddress(const std::string& host, int port) { lan_.AddAddress(host, port); }
    bool IsOnLan(const std::string& userId) { return lan_.IsUserConnected(userId); }       // any device of theirs
    bool IsOnLanWith(const std::string& address) { return lan_.IsConnected(address); }
    // As if the relay were one from before 1.14 (false), which takes a
    // group's entry from the main device only.
    void SetRelayTakesDeviceEntries(bool takes) { relayTakesDeviceEntries_ = takes; }
    // A direct link with another of the owner's devices, asked for (tests);
    // and as if the relay passed no signalling between them (false).
    bool AskLinkWithOwnDevice(const std::string& deviceId);
    void SetRelayPassesOwnSignals(bool passes) { relayPassesOwnSignals_ = passes; }
    // The newest device of the owner's is not on this device's list any
    // more, as when it was linked a moment ago and the news has not come
    // (tests). False when the list holds the main device alone.
    bool ForgetNewestOwnDevice();
    // The history this device gives another, changed on its way out: a
    // device that answers wrongly (tests).
    void SetHistoryAnswerFilter(std::function<void(UltraCanvas::JSONValue& answer)> filter) {
        std::lock_guard<std::mutex> lock(historyMutex_);
        historyAnswerFilter_ = std::move(filter);
    }
    // What this device asks another for, changed on its way out: a
    // ChatCube from before a request said how far back it reaches (tests).
    void SetHistoryRequestFilter(std::function<void(UltraCanvas::JSONValue& request)> filter) {
        std::lock_guard<std::mutex> lock(historyMutex_);
        historyRequestFilter_ = std::move(filter);
    }
    // As if the relay kept no authenticator for logging a device out (false);
    // and as if this device had not heard yet what confirms a logout.
    void SetRelayKeepsLogoutCode(bool keeps) { logoutCodeOffered_ = keeps; }
    // Whether this ChatCube seals nothing for a device just now (its owner had it logged out).
    bool SkipsDevice(const std::string& userId, const std::string& deviceId) const {
        return IsSkipped(userId, deviceId);
    }
    void AssumeLogoutByCode(bool byCode) { SetLogoutByCode(byCode); }
    // As if the last word this device had of somebody - the owner too - were
    // that these devices of theirs are logged out: the relay's next one, that
    // they are back, has not come yet.
    void AssumeSkipped(const std::string& userId, const std::set<std::string>& devices);
    bool BelievesLoggedOut(const std::string& userId, const std::string& deviceId) const { return IsSkipped(userId, deviceId); }
    // As if `list` were all this device knows of somebody's devices - the
    // owner too: what the relay has of it since has not reached it yet. With
    // `adding`, the owner's next entry is on its way to the relay (GrantLink).
    void AssumeDevices(const std::string& userId, const DeviceListState& list, bool adding = false);
    // As if the relay's word that somebody's list changed did not come.
    void AssumeNotTold(bool notTold) { notTold_ = notTold; }
    // Reads somebody's list, as when that word comes.
    void ReadDevicesOf(const std::string& userId) { RefreshDevices(userId, nullptr, true); }

private:
    struct Attempt {
        int64_t linkSentMs = 0;     // when the copy went on the data channel (0: not yet)
        // The relay client that is posting the copy. Of one that was replaced
        // meanwhile no answer comes, and the copy is posted again.
        std::weak_ptr<RelayClient> postedBy;
        // After the relay refused a request this copy was in: 1 - posted with
        // its recipient's copies only, 2 - posted alone.
        int     relaySplit = 0;
    };

    // ---- helpers --------------------------------------------------------------
    void Emit(const UltraIMEvent& event);
    // always: emit the event even when the state does not change.
    void SetState(UltraIMConnectionState state, const std::string& error = std::string(), bool always = false);
    // Signs a signalling message with this device's key and sends it - over
    // the local network when they are on it, through the relay otherwise.
    // `to` is a device's address (a link is between two devices; a call is
    // with one once it is answered) or a person: every device of theirs.
    bool SendSignal(const std::string& to, const std::string& kind, const std::string& session,
                    const std::string& data);
    // A signalling message as it arrived, by either way: taken when it is
    // for this device, from a device on the list of somebody the owner let
    // in, and signed with that device's key.
    void TakeSignal(const std::string& from, const std::string& fromDevice, const std::string& toDevice,
                    const std::string& kind, const std::string& session, const std::string& data,
                    const std::string& signature);
    // Whether a link to this device may be tried now: not while one that
    // did not open, or closed, is still fresh (timings_.linkRetryMs).
    // (`retryAfterMs`: sooner than that, for what the owner is waiting for; -1: linkRetryMs.)
    bool MayTryLink(const std::string& address, int64_t nowMs, int64_t retryAfterMs = -1);
    // The owner asked, now, for something another of their devices has: a
    // link with one of them that did not open a moment ago is tried again
    // at once, not after linkRetryMs. (Once for a request: forgetting it
    // again and again would try the first device for ever, and never the
    // next.)
    void TryOwnLinksAfresh();
    // A direct link with another device of the owner's, begun unless there
    // is one: on the local network, or - when the relay passes signalling
    // between an ID's own devices (1.15) - through the relay. False when
    // neither way is there now, or one was tried a moment ago.
    bool LinkWithOwnDevice(const std::string& address, int64_t nowMs, int64_t retryAfterMs = -1);
    // They are there again - at the relay, or on the local network: a link
    // to any device of theirs is worth another try at once.
    void RetryLinksOf(const std::string& userId);
    void CloseLinksOf(const std::string& userId);
    // What opening the identity's vault came to.
    enum class VaultOpen { Opened, Empty, NeedsPassword, WrongPassword, Failed };
    // The vault opened (with `password` when it has one), the identity, the
    // authenticator secret and the profile read from it.
    VaultOpen OpenVault(const std::string& password, std::string& error);
    bool SaveIdentity();
    // This device's own key, made at its first sign-in and kept in the vault
    // beside the ID's: who has the vault has both, but another computer the
    // ID comes to (recovered there) makes a key of its own.
    bool EnsureDeviceKey(std::string& error);
    // The database opened with its key from the vault, encrypted now when it
    // was not (a ChatCube before 0.2.0): once the vault is open and the code,
    // if one is asked for, was right. Until then no chat is read.
    bool OpenContent(std::string& error);
    bool SaveProfile();
    // The vault used with the password it was opened with ("" : the device key).
    bool WithVault(const std::function<void(UltraVault::DeviceKeyVault& vault)>& use);
    // `code` checked against `secret`: once per code, after a pause when too
    // many were wrong (kept across starts). `lastStep` the step accepted
    // last (0: none); the one accepted now in `outStep`.
    bool CheckCode(const UltraCryptSecureBuffer& secret, const std::string& code, uint64_t lastStep,
                   uint64_t& outStep, std::string& error);
    void SignInNow(const UltraIMCredentials& credentials, UltraIMResultCallback onResult);
    void ChangeProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult);
    // The e-mail address and the phone number are the ID's, not a device's:
    // the relay's are what counts, and this device sends only what its owner
    // changed here (profileUnsent_), or what a relay that is new to this ID
    // does not have yet. A device that sent all it knows would take the
    // address back that was changed on another one - and an address that
    // changes is to be confirmed again before the ID chats.
    enum ProfileField : unsigned { ProfileName = 1, ProfileEmail = 2, ProfilePhone = 4 };
    void SendProfileToRelay(std::function<void(const UltraIMResult&)> onDone);
    void TakeRelayProfile(const UltraCanvas::JSONValue& body, const std::string& relayUrl);
    // Signed in to the relay (Connected, or the socket Reconnecting).
    bool HasRelaySession() const;
    // Whether this computer holds an ID already (in the vault, behind a password or not).
    bool HasIdentityHere();
    // Whether an ID may come to this device - recovered, or by a link: it has
    // none, or one that does not let it in (mainElsewhere_).
    bool TakesAnIdentity() { return !HasIdentityHere() || (mainElsewhere_ && identity_.IsKnown()); }
    // The relay a recovery talks to, before there is a session (one at a time).
    std::shared_ptr<RelayClient> recoveryRelay_;
    // What proves this computer started the recovery; the relay answers the
    // key only with it.
    std::string recoveryId_;
    std::string recoveryPollToken_;
    // A recovery by the phone number waits a day: kept in the start file, and
    // taken up from there (ResumeRecovery) by a ChatCube that was closed
    // meanwhile. Beside the vault and the key that opens it, so no easier to
    // read than those.
    void KeepRecovery(const std::string& relayUrl, const std::string& address, int64_t expiresAt);
    void ForgetRecovery();
    bool ResumeRecovery(const std::string& recoveryId);
    // Asks the relay for the link. `nonce`: the challenge the ID's key here
    // signs; "" on a computer without the ID.
    void AskForRecovery(RelayClient* relay, const std::string& address, const std::string& nonce,
                        UltraIMRecoveryChallengeCallback finish);
    // Runs `job` on the worker thread, between two pumps.
    void Enqueue(std::function<void()> job);
    // The relay answered a new ID's registration with a puzzle (428,
    // UltraShield): solves it on the worker thread and asks again with the
    // solution, once. `registration` is the request as it was sent.
    void RegisterWithPuzzle(RelayClient* relay, const UltraCanvas::JSONValue& registration,
                            const UltraCanvas::JSONValue& puzzle, std::function<void(const UltraIMResult&)> finish);
    void AfterLogin();
    void FetchUser(const std::string& userId, std::function<void(bool known)> onDone);
    std::vector<uint8_t> KeyOf(const std::string& userId);
    UltraIMConversation EnsureDirectConversation(const std::string& userId);
    // The chat with somebody as it is stored first, and what is said of it to the host once it is.
    UltraIMConversation NewDirectConversation(const std::string& userId);
    UltraIMConversation TellOfNewConversation(const std::string& userId);

    // ---- who is let in (DirectPeople.cpp) -----------------------------------------
    bool IsAccepted(const std::string& userId) const;
    // Contact: from now on, and their request, if there is one, answered.
    void AcceptLocally(const std::string& userId);
    void TellOwnDevicesAccepted(const std::string& userId);
    // Their conversation as a request - a contact's, when the owner lets them
    // in just then; empty when too many wait already.
    UltraIMConversation MakeRequest(const std::string& userId);
    // Whether they let the owner in: the news that they did; how much news
    // there is, asked before a question goes to the relay; whether that of
    // somebody came since; and the answer, which the news may have overtaken.
    void NoteLetIn(const std::string& userId);
    uint64_t LetInNews();
    bool LetInSince(const std::string& userId, uint64_t asked);
    void TakeLetIn(const std::string& userId, bool theyDid, uint64_t asked);
    // A row for someone known only by their connection on the local network.
    bool EnsureContactRow(const std::string& userId);
    bool ReadContact(const UltraCanvas::JSONValue& json, StoredContact& contact);
    void OnContactAdded(const UltraCanvas::JSONValue& json);
    void OnContactAccepted(const UltraCanvas::JSONValue& json);
    void TellRelayAccepted(const std::string& userId);
    // What the relay can do, from its answer to the sign-in.
    void NoteRelay(const UltraCanvas::JSONValue& login, const std::string& url);
    // The terms, and reports (DirectAccount.cpp).
    void NoteTerms(const UltraCanvas::JSONValue& login);
    void TellTerms();
    std::atomic<bool> relayTakesReports_{false};
    // The relay answered that the ID was deleted (410). With what the ID's
    // key signed for it, the ID and its chats go from this device too;
    // without - deleted through the relay's web page - only the owner is
    // told, and DeleteAccount removes what is left here (idDeleted_).
    void OnIdDeleted(const RelayResponse& r, std::function<void(const UltraIMResult&)> finish);
    bool WasDeletedByItsKey(const UltraCanvas::JSONValue& deletion) const;
    void ForgetDeletedId(const std::string& why, std::function<void()> done);
    std::atomic<bool> idDeleted_{false};
    void RefreshContactList();
    // Whether what arrives belongs to a request, and what is kept of it.
    bool IsRequest(const Envelope& envelope);
    void HandleRequestBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // Not into a request; no file to someone who has not let us in.
    UltraIMResult MayWrite(const UltraIMConversation& conversation, bool file);
    // The ID does not chat before its e-mail address is confirmed (relay
    // 1.20, "waits_for_email" in what it answers and pushes): nothing is
    // written, called, added or joined, on the local network either, and
    // what is in the outbox for others stays there. Kept across restarts,
    // for a start without the relay. NoteWaitsForEmail tells the host of a
    // change (ProfileChange) and sends what waited.
    bool WaitsForEmail() const { return waitsForEmail_; }
    void NoteWaitsForEmail(bool waits);
    // Ok, or why the ID cannot chat yet.
    UltraIMResult MayChat() const;
    // The name to show for someone; with the beginning of their ID when it is
    // a contact's name, or the owner's, and they are not that contact.
    std::string NameFor(const std::string& userId, const std::string& otherwise = std::string());
    void ForgetNames();         // a contact changed: the names are read again
    void EmitConversation(const std::string& conversationId);

    // ---- groups (DirectGroups.cpp) ------------------------------------------------
    void RefreshGroups();
    // One group read again; false when the relay did not answer.
    void RefreshGroup(const std::string& conversationId, std::function<void(bool answered)> onDone);
    // The contacts as the relay has them: at sign-in, and again each time
    // its socket opens - what it pushes (contact.added) while the socket is
    // closed, or not open yet, is not sent a second time.
    void RefreshContacts();
    // Stores the relay's record of a group, tells the listeners, and answers
    // the conversation as that record has it (empty when it says removed) -
    // what a request's callback reports, rather than a re-read of the store,
    // which an older push on the socket can have overwritten in between. A
    // record older than the newest applied (its revision, relay 1.6) is
    // dropped, and the conversation as we hold it answered instead. Its
    // members are those of the signed log (DirectRoster.h), which is read on
    // when the record tells too little of it: `settled` is false when it
    // could not be. `trusted`: the owner's groups on a new device, no requests.
    using GroupCallback = std::function<void(const UltraIMConversation& conversation, bool settled)>;
    void UpsertGroup(const UltraCanvas::JSONValue& group, GroupCallback onDone = nullptr, bool trusted = false,
                     bool wholeLog = false);
    // A request about a group answered with it as it is now.
    void AnswerGroup(const RelayResponse& r, UltraIMConversationCallback onResult);
    void ForgetGroup(const std::string& conversationId);
    bool HasSignedList(const std::string& conversationId);
    bool IsMemberOf(const std::string& conversationId, const std::string& userId);
    void ReadLog(const std::string& conversationId, int64_t since,
                 std::function<void(bool ok, const UltraCanvas::JSONValue& group)> onDone,
                 std::shared_ptr<UltraCanvas::JSONValue> soFar = nullptr);
    // An entry of a group's list that this device signs: with the ID's key
    // on the main device, with its own - and the ID's certificate for it - on
    // a linked one, which a relay before 1.14 does not take.
    UltraIMResult SignRosterEntry(const std::string& groupId, const RosterState& state, const std::string& action,
                                  const std::string& subject, const std::string& note, RosterEntry& out);
    // A change of the members, signed and sent; again when somebody else's came first.
    void PostRosterEntry(const std::string& conversationId, const std::string& action, const std::string& subject,
                         UltraIMConversationCallback onResult, int triesLeft = 3);
    // The first entry for a group from before there were logs.
    void AdoptGroup(const std::string& conversationId, const std::vector<std::string>& members,
                    const std::string& owner, bool isPublic);
    void JoinSigned(const std::string& conversationId, UltraIMConversationCallback onResult, int triesLeft);
    void JoinUnsigned(const std::string& conversationId, UltraIMConversationCallback onResult);
    void BlockMemberNow(const std::string& conversationId, const std::string& memberId, UltraIMResultCallback onResult,
                        int triesLeft);
    void SetRosterOf(const std::string& conversationId, UltraCanvas::JSONValue& body);
    void CheckRosterOf(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // A line in the chat about its members (UltraIMNotice); `id` keeps it from
    // being said twice.
    struct Notice {
        UltraIMNotice            what = UltraIMNotice::Other;
        std::vector<std::string> people;        // user ids
        std::string              id;
    };
    void AddNotices(const std::string& conversationId, const std::vector<Notice>& notices);
    // What the store does not keep onto a group's conversation: its owner, as
    // the relay last said, and the names of the members it knows.
    void FillGroupDetails(UltraIMConversation& conversation);
    // The group as it is now, to everyone listening (a member's name arrived).
    void EmitGroup(const std::string& conversationId);
    // The relay's group of a group conversation, or an error for the callback.
    UltraIMResult GroupRequestTarget(const std::string& conversationId, std::shared_ptr<RelayClient>& relay,
                                     std::string& groupId) const;
    // Adds ids[index..] one by one, then answers the group.
    void AddMembersFrom(std::shared_ptr<RelayClient> relay, std::string groupId, std::string conversationId,
                        std::vector<std::string> ids, size_t index, UltraIMConversationCallback onResult);
    void EmitRemoved(const std::string& conversationId);
    void FetchQueue();
    // Online if the relay says so or a local connection to them is up.
    UltraIMPresence EffectivePresence(const std::string& userId);
    // When they were last online, in ms: 0 while they are, or when the relay
    // did not say (it does not know, or they do not share it).
    int64_t EffectiveLastSeen(const std::string& userId);
    // What a relay record says of someone's presence, and since when
    // ("last_seen", Unix seconds): one without a time takes away the time we
    // had, for they stopped sharing it. Answers whether anything changed.
    // This is news, by the socket; an answer to a question is TakePresence:
    // `asked` is how much news there was then (PresenceNews), and what came
    // of them since is newer than the answer, and stays.
    bool NotePresence(const std::string& userId, const std::string& status, const UltraCanvas::JSONValue& record);
    uint64_t PresenceNews();
    bool TakePresence(const std::string& userId, const std::string& status, const UltraCanvas::JSONValue& record,
                      uint64_t asked);
    bool SetPresenceLocked(const std::string& userId, const std::string& status, const UltraCanvas::JSONValue& record);
    void EmitPresence(const std::string& userId);
    bool StartLan(std::string& error);
    // A device nearby proved its key and its ID's certificate for it
    // (`address` is the device's).
    void OnLanPeerUp(const std::string& address, const std::vector<uint8_t>& idKey, const std::string& name);
    // Whether a device that proved itself may connect: not one its owner's
    // list - as far as this device follows one - has taken out.
    bool AcceptsLanDevice(const std::string& userId, const std::vector<uint8_t>& deviceKey);
    void OnLanFrame(const std::string& peerId, const UltraCanvas::JSONValue& frame);
    // A contact added from the local network: known once the handshake proves its key.
    // Accepted, or as one who asks.
    UltraIMConversation StoreLanContact(const std::string& userId, bool accepted);
    // The person just added on the local network is told, so their chat
    // shows us before our first message (OnLanFrame's "contact").
    void TellLanContactAdded(const std::string& userId);
    void CompletePendingAdds(int64_t nowMs);

    // ---- incoming ---------------------------------------------------------------
    void OnFrame(const UltraCanvas::JSONValue& frame);
    void OnLinkMessage(const std::string& peerId, const std::string& text);
    // envelopeJson from a channel (relayId 0) or the relay queue.
    // `groupRead`: its group was read again for it already. False when no key
    // here opens it: it is not acknowledged, so it comes again.
    // `devicesRead`: its sender's device list was read again for it already.
    bool ProcessEnvelope(const std::string& envelopeJson, int64_t relayId, bool overLink, bool groupRead = false,
                         bool devicesRead = false);
    void HandleBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);

    // ---- the owner's devices (DirectOwnDevices.cpp) --------------------------------
    // The list as this device kept it, read at sign-in.
    void LoadOwnDevices();
    // Begun, with this device as its main one, when the ID has none.
    void BeginOwnDevices();
    // Brought in step with the relay's copy: read from there, begun or
    // handed over when the relay has less, taken over when it has more.
    void TendOwnDevices(bool again = false);
    // The owner's own list read from the relay again, and `then` called
    // when that is done, whatever came of it: for a device that is not on
    // the list here yet - linked a moment ago - and speaks already. One
    // read at a time, and not one after the other for a device that is on
    // no list.
    void ReadOwnDevicesThen(std::function<void()> then);
    void ToldOwnDevices();
    // The entries after number `afterSeq`, one by one, to the relay.
    void PostOwnEntries(int64_t afterSeq, bool again);
    // The list - where it stands, and all its entries - into the record.
    void KeepOwnDevices(const DeviceListState& state, const std::vector<DeviceEntry>& entries);
    // This device signs in, with its own key; `enrolled`: it was written
    // into the ID's list for that a moment ago.
    void LoginToRelay(RelayClient* relay, std::function<void(const UltraIMResult&)> finish, bool enrolled);
    // Written into the ID's list at the relay, where that is this device's
    // to do; then signed in.
    void EnrollDevice(RelayClient* relay, std::function<void(const UltraIMResult&)> finish);
    // The ID's list as a recovery showed it, taken once the record is open.
    void AdoptRecoveredDevices();
    // This device's certificate, from the owner's list ("" : not on it).
    std::string OwnCert();

    // ---- linking a device (DirectLinkDevices.cpp) ----------------------------------
    // One pairing at a time, as the new device or as the main one.
    struct Linking {
        bool        active = false;
        bool        asNew = false;
        std::string linkId;
        std::string token;                      // the new device's, for the relay
        NewDeviceLink  fresh;
        MainDeviceLink main;
        std::vector<std::string> toSend;        // frames the relay does not have yet
        int64_t     read = 0;                   // how many of the other side's frames were taken
        bool        busy = false;               // a request is on its way
        int64_t     askedMs = 0;
        bool        approved = false;           // main device: the owner said to link
        bool        granting = false;           // main device: the entry is on its way to the relay
        bool        granted = false;            // main device: the grant is sealed
        int         grantTries = 0;
        int64_t     grantAfterMs = 0;
        bool        finishing = false;          // new device: the grant is being stored
        UltraIMDeviceLink shown;
    };
    // One pass of the pairing, on the worker thread: what waits is sent, the
    // other side's frames are asked for.
    void TendLinking(int64_t nowMs);
    void OnLinkAnswer(const RelayResponse& r, bool sent);
    // What the two sides came to since the last look: told, and acted on.
    void AdvanceLink();
    void FailLink(const std::string& why);
    void TellLink(const UltraIMDeviceLink& shown);
    void CloseLink(const std::string& linkId, const std::string& token);
    void JoinDeviceLinkNow(const UltraIMDeviceLinkRequest& request, UltraIMDeviceLinkCallback onResult);
    // Main device: the new device written into the ID's list, and told.
    void GrantLink();
    // New device: whose it is now, kept - the ID's public key, the relay.
    void FinishLinkHere(const LinkGrant& grant);
    // The owner's list moved on: who listens is told, and of a device that is new.
    void NoteOwnDevicesChanged(const DeviceListState& before, const DeviceListState& after);
    // This device's name, told to the relay when it does not have it.
    void SendDeviceName();

    // ---- a device taken out (DirectDevicesOut.cpp) ---------------------------------
    // One entry into the ID's list at the relay: `make` signs it over the
    // list as this device has it - read again, and signed again, when the
    // list moved on meanwhile.
    using MakeEntry = std::function<bool(const DeviceListState& list, DeviceEntry& entry, std::string& error)>;
    void WriteOwnEntry(MakeEntry make, int tries, std::function<void(const UltraIMResult&)> finish);
    // A device that is off a list: no session with it, nothing waiting for it.
    void ForgetDevice(const std::string& address);
    // The devices the relay says nobody seals for just now - logged out by
    // their owner. The relay's word, and so only ever a reason to send less.
    void NoteSkipped(const std::string& userId, const UltraCanvas::JSONValue& list);
    bool IsSkipped(const std::string& userId, const std::string& deviceId) const;
    std::vector<std::string> SkippedAddressesOf(const std::string& userId);     // not this device itself
    // That word may be old: a device that was let back in a moment ago is
    // skipped here until the relay has said so, and what is written meanwhile
    // would never reach it. So a copy for a skipped device is held back
    // (OutboxEntry::withheld) and the relay asked who is logged out now
    // (AskAboutWithheld, from the worker's pass): a device that is back gets
    // it, for one that is still out it is dropped.
    void HoldBack(const std::string& conversation, const std::vector<std::string>& skipped,
                  const std::string& clientId, const std::string& bodyJson, int64_t timestampMs,
                  int64_t listSeq = -1);        // OutboxEntry::listSeq
    void AskAboutWithheld(int64_t nowMs);
    void SettleWithheld(const std::string& userId, const RelayResponse& answer);
    void SendHeldBack(const OutboxEntry& copy);
    // A message has left for one of `userId`'s devices when their list was at
    // `listSeq` (-1: not said). When that is further than the list it was
    // written by, there are devices that lack it: their list is read, and
    // each device that came on it in between gets a copy (SendLate) - not
    // those that were linked later. `exact`: Store::NoteLeft.
    // True when there are such devices.
    bool NoteLeftBy(const std::string& clientId, const std::string& userId, int64_t listSeq, bool exact);
    void SendLate(const OutboxEntry& note);
    // A device that is off a list: what was waiting for it goes to those that
    // came on the list instead, a new main device above all. Before ForgetDevice.
    void PassOnOutbox(const std::string& address, int64_t listSeq);
    // A file's parts for `copy`'s recipient, cut from the file as it lies here.
    void QueuePartsFor(const OutboxEntry& copy);
    // The owner's list goes on with what the relay shows of it.
    void TakeOwnEntries(const UltraCanvas::JSONValue& shown);
    // Whether this device is still let in: asked when its connection to the
    // relay ended or does not come back (TendSession), and signed in again
    // when its sign-in is what ended.
    void TendSession(int64_t nowMs);
    void CheckSession();
    void RenewSession(RelayClient* relay);
    // The relay says this device is off its ID's list, and shows the list.
    // True when the ID's key says so too - `why` is then a sentence for the
    // owner, `erase` whether the chats here go as well.
    bool WasTakenOut(const UltraCanvas::JSONValue& shown, bool& erase, std::string& why);
    // The ID is on this device no more: its keys out of the vault, its
    // sessions gone, the chats too when `erase`, and a spare key unless
    // `keepSpare`. Then `done`, and an AccountGone event. (On the worker
    // thread: the relay's client is stopped, which its own callbacks cannot
    // do.)
    void ForgetIdentityHere(bool erase, bool keepSpare, const std::string& why,
                            std::function<void()> done = nullptr);
    void ForgetIdentityNow(bool erase, bool keepSpare);
    // The chats, their files and their key, deleted.
    void EraseContent();

    // ---- the spare key (DirectSpareDevices.cpp) ------------------------------------
    // What another device of the owner said about a spare key.
    bool HandleSpareBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    void TellDevices(const std::string& note = std::string());
    // The ID's key is here now: this device is the main one.
    void BecomeMainWith(Identity id, std::function<void(const UltraIMResult&)> finish);

    // ---- others' devices (DirectPeerDevices.cpp) ----------------------------------
    // The addresses a copy for `userId` is sealed for: one for each of their
    // devices; none while their list is not known.
    std::vector<std::string> AddressesOf(const std::string& userId);
    // The key of the device at `address`, empty when their list does not name it.
    std::vector<uint8_t> DeviceKeyOf(const std::string& address);
    // Whether `address` is the device a direct link to its owner reaches.
    // One device known by its certificate - the ID's signature over its key.
    bool LearnDevice(const std::string& userId, const std::vector<uint8_t>& deviceKey, const std::string& cert);
    void KeepDevices(const std::string& userId, const DeviceListState& state);
    // Their list read from the relay - not again within moments, unless
    // `now` - and `onDone` told, whatever came of it.
    void RefreshDevices(const std::string& userId, std::function<void()> onDone = nullptr, bool now = false);
    void TakeDevices(const std::string& userId, const UltraCanvas::JSONValue& shown);

    // ---- sessions with forward secrecy (DirectKeys.cpp) ----------------------------
    void PublishPrekeys();
    void TendSessions(int64_t nowMs);
    void SendPrekeysNearby(const std::string& peerId);
    void AskForPrekeys(const std::set<std::string>& people);
    // Whether a copy for someone can be sealed: now; once the relay said what
    // it has of theirs (`ask`: whom to ask it for); or not until they are
    // heard from.
    enum class Sealing { Now, Asking, Held };
    Sealing SealingFor(const std::string& to, int64_t nowMs, std::set<std::string>& ask);
    bool SealCopy(const OutboxEntry& copy, Envelope& envelope);
    static bool IsKeptUntilArrived(const OutboxEntry& copy);
    bool IsHeard(const std::string& userId);
    void NoteUnreadable(const Envelope& envelope, int64_t relayId);
    void AskAgain(int64_t nowMs);
    void HandleResend(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    void QueuePartAgain(const std::string& outboxId, const std::string& to);

    // ---- files ---------------------------------------------------------------------
    // The "chunk" body of one part, read from the file ("": it is not there,
    // or not as it was sent).
    static std::string PartBody(const std::string& localPath, int64_t fileSize, const std::string& fileId, int seq);
    UltraIMResult SendMedia(const std::string& conversationId, const std::string& localPath, const std::string& caption,
                            UltraIMMessageType type, const UltraIMSendOptions& options);
    // Where a file that arrived (or its preview picture) is kept: with the
    // data (<data>/<provider>/media). The sender does not keep it for us and
    // the relay keeps nothing once it is delivered, so the copy here is the
    // only one - no cache, which is where it was until 0.1.19.
    std::string MediaPath(const std::string& fileId, const std::string& suffix) const;
    // That older place - <cache>/<provider>/media - or an empty path when the
    // host gave no cache directory (the files were with the data already).
    std::filesystem::path LegacyMediaDir() const;
    // Once, at the first start with 0.1.19: the files in the older place
    // moved to the new one, and the messages that name them told.
    void MoveMediaOutOfCache();
    // Where a profile picture is kept - the owner's and the contacts': with
    // the data (<data>/<provider>/pictures), not in the cache, which a
    // cleaner may empty and which held them until 0.1.18.
    std::string PicturePath(const std::string& name, const std::string& suffix) const;
    bool IsPictureFile(const std::string& path) const;
    // Once, at the first start with 0.1.18: the pictures still in the
    // cache's media folder moved there, and their records with them.
    void MovePicturesOutOfCache();
    // All parts here and the message known: the file is put together, the
    // message updated, and whoever waits for it told.
    void TryAssemble(const std::string& sender, const std::string& fileId);
    // Where a file that arrives is kept; it is there now, whole: the message
    // updated, and whoever waits for it told.
    std::string ArrivedPath(const UltraIMMessage& message) const;
    void FileArrived(UltraIMMessage message, const std::string& path);
    std::vector<UltraIMAttachmentCallback> TakeMediaWaiters(const UltraIMMessage& message);
    // The "file" and "chunk" bodies. `stored`: the file is in a storage, and
    // no parts of it come.
    void HandleFileBody(const Envelope& envelope, const UltraCanvas::JSONValue& body, StoredCloudFile* stored = nullptr);
    void HandleChunkBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // ---- files too large for the relay (DirectLargeFiles.cpp, DirectCloudFiles.h) ----
    void StartCloudFiles();
    // Whether the owner's storage takes a file of this size for somebody else.
    static UltraIMResult StorageTakes(int64_t fileBytes);
    // `message` is in the record, "sending"; `body` is what its "file" body says.
    void StoreForSending(const UltraIMMessage& message, const UltraCanvas::JSONValue& body);
    // The file is stored: its message leaves.
    UltraIMResult SendStoredFile(const StoredCloudFile& file);
    // Whether this message waits for its large file to be stored: an edit of
    // it goes along (storedFileMutex_ held).
    bool LeavesLater(const std::string& clientId);
    void EmitTransfer(const StoredCloudFile& file, int64_t done, int64_t total, bool upload);
    // A file somebody stored for the owner. False: not one this ChatCube can open.
    bool HandleStoredFileBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // A "delete" from the sender of the messages it names.
    void HandleDeleteBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    void HandleEditBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // ---- the profile picture: the owner's, sent to every contact as a
    // sealed "picture" body (the version, the bytes base64, none when it
    // was removed); the contacts' kept in the pictures folder (PicturePath)
    // A copy of `path` becomes the owner's picture ("" removes it), with a
    // new version; false with `error` when it is no picture or too large.
    bool SetOwnPicture(const std::string& path, UltraIMResult& error);
    // The owner's picture to a contact that does not have this version yet
    // (each contact's last version that left is remembered, and one waiting
    // in the outbox is not queued twice); to every contact.
    void SharePictureWith(const std::string& userId, bool wake = true);
    void SharePicture();
    void HandlePictureBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // A copy of the picture has left for `recipient` (its outbox id names the
    // version), or the relay would not take it (asked again next session).
    void NotePictureLeft(const std::string& outboxId, const std::string& recipient);
    void NotePictureRefused(const std::string& outboxId, const std::string& recipient);
    // The version a contact says it has ("pv" on what it writes): one newer
    // than ours, or ours with its file gone, is asked for - once a session.
    void CheckContactPicture(const std::string& from, const std::string& theirVersion);
    // A contact asks for the picture: sent again, at most once a minute.
    void HandlePictureRequest(const Envelope& envelope);
    // Whether a contact's picture is recorded but its file is not there.
    bool ContactPictureMissing(const std::string& userId);
    // A contact's picture here ("" for none), and the paths filled in on
    // what goes to the host: a 1:1 conversation's, a message's sender's.
    std::string PictureOf(const std::string& userId);
    void FillPictures(UltraIMConversation& conversation);
    void FillPictures(UltraIMMessage& message);
    // A part of one of our files has left (the relay took it, or the other
    // side's link acknowledged it): TransferProgress, at each percent.
    void NotePartLeft(const std::string& outboxId);
    // A reply's quote - who wrote the message replied to, and its first
    // words - from the store, where the message replied to is.
    void FillReply(UltraIMMessage& message);
    // A message out of this device's record, with the file it brought into
    // the cache (never a file of the user's own that was sent from where it
    // lies); MessageDelete and ConversationUpdate follow. `everywhere`: for
    // everyone - a file of the owner's in a storage goes from there too.
    bool RemoveLocally(const std::string& conversationId, const std::string& clientId, bool everywhere = false);
    // Whether its sender deleted an arriving message before it got here.
    bool IsDeletedBeforeArrival(const Envelope& envelope);
    // Whether a path is one of the files this provider keeps (MediaPath, or
    // the older place while a file is still there).
    bool IsMediaFile(const std::string& path) const;

    // ---- outgoing ---------------------------------------------------------------
    void QueueBody(const std::string& conversation, const std::vector<std::string>& recipients,
                   const std::string& clientId, const std::string& bodyJson, int64_t timestampMs, bool wake = true,
                   int64_t listSeq = -1);       // of recipients that are addresses: OutboxEntry::listSeq
    // ---- the owner's other devices ---------------------------------------------
    // What the owner writes here goes to their other devices too, wrapped -
    // {"type": "own", "peer": whom it was for, "body": {...}} - so that each
    // files it as its owner's own message in that chat. `peer` is the other
    // person of a 1:1 chat, and empty in a group (the conversation says which).
    std::vector<std::string> OwnOtherDevices();
    // Whether there is any, logged out or not - or one being linked right now.
    bool HasOwnOthers();
    // `bodyJson` as it is, for each of them (one that is logged out: HoldBack).
    void QueueForOwnDevices(const std::string& conversation, const std::string& clientId, const std::string& bodyJson,
                            int64_t timestampMs);
    static std::string OwnCopyOf(const std::string& peer, const std::string& bodyJson);     // the wrapping ("": no JSON)
    void QueueOwnCopies(const std::string& conversation, const std::string& peer, const std::string& clientId,
                        const std::string& bodyJson, int64_t timestampMs);
    // What another device of the owner sealed for this one.
    void HandleOwnBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // Tells that device it has it, so that it is not kept for it any longer.
    void ConfirmOwnBody(const Envelope& envelope);

    // ---- what the owner did, on all their devices (DirectOwnState.cpp) ----------
    // {"type": "state", "<what>": {...}}, sealed for each other device of the
    // owner's and kept until it confirms: a chat read ("read"), a message
    // deleted for oneself ("deleted"), a chat with one person deleted
    // ("gone"), somebody blocked or let out of it ("block").
    void TellOwnDevices(const char* what, const UltraCanvas::JSONValue& said);
    void TellOwnDevicesRead(const std::string& conversationId);
    void TellOwnDevicesDeleted(const std::string& conversationId, const std::string& messageId,
                               const std::string& senderId);
    void TellOwnDevicesGone(const std::string& conversationId, int64_t upToMs);
    void TellOwnDevicesBlocked(const std::string& userId, bool blocked);
    void HandleStateBody(const Envelope& envelope, const UltraCanvas::JSONValue& body);

    // ---- the history from another of the owner's devices (DirectOwnHistory.cpp) ----
    // A device that was linked has what was written since. What was written
    // before is on the devices that were there: this one asks one of them
    // for it - the chats, then each chat's messages, newest first, a page at
    // a time - and that one answers. Both ways over a direct link between
    // the two and never through the relay's queue; what is asked next is
    // kept in the record, so it goes on where it stopped.
    struct HistoryAsk {
        std::string id;         // the request's ("" none is waiting for its answer)
        std::string round;      // which round it belongs to: what was asked for, or catching up
        std::string address;    // the device it was sent to
        std::string what;       // "chats" or "messages"
        std::string chat;       // of "messages"
        int64_t     before = 0; // ... and before which place (0: from its newest message)
        std::string word;       // the round's word when it was asked: asked for anew, a round has another
        int64_t     sentMs = 0;
    };
    // A file of a message whose file is not here, asked of the owner's
    // other devices (DirectOwnFiles.cpp): one at a time, in parts, over the
    // direct link like the history.
    struct FileWant {
        std::string conversationId, clientId;   // the message
        std::string sender, fileId;             // its file
        int         parts = 0;
        int64_t     wantedMs = 0;
        bool        fresh = false;              // it may come from its sender still: nobody having it is no news
        std::set<std::string> without;          // the devices that do not have it
        // What is asked right now ("" nothing): of which device, which parts.
        std::string askId, address;
        int         from = 0, count = 0, got = 0, unanswered = 0;
        int64_t     askedMs = 0;
    };
    void WantFile(const UltraIMMessage& message);
    // Not wanted any more. `why` not Ok: whoever waits for the file is told so.
    void DropFileWant(const std::string& sender, const std::string& fileId, const UltraIMResult& why);
    void TendFiles(int64_t nowMs);
    void HandleFileRequest(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    void HandleFilePart(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // How far a file that is arriving is: TransferProgress at each percent.
    void ReportDownload(const UltraIMMessage& message, const std::string& sender, const std::string& fileId);
    void TendHistory(int64_t nowMs);
    // What this device missed while it was away for longer than the relay
    // keeps a message is asked of the owner's other devices: everything
    // from the place `since` on. NoteOnline writes down that the device is
    // connected - and, when it just signed in, begins that where it was
    // away for that long.
    void BeginCatchUp(int64_t since);
    void NoteOnline(int64_t nowMs, bool signedIn);
    void HandleHistoryRequest(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    void HandleHistoryAnswer(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // The device that was asked does not give it now: its owner is asked
    // first ("approval"), said no ("refused"), or has just allowed it
    // ("allowed" - asked again at once).
    void HandleHistoryWait(const Envelope& envelope, const UltraCanvas::JSONValue& body);
    // On the device that has the chats: a device that asks for more than it
    // is given unasked (DirectHistory.h: HistoryGivingFor) and waits for the
    // owner's word; one the owner refused; and how far back one was allowed
    // (kept in the record, "history-grant/<device>" - forgotten when the
    // device is logged out or taken off the list).
    struct HistoryPending {
        std::string deviceId;
        std::string ask;        // the asking device's word for what it began ("": a device that says none)
        int64_t     since = 0;
        int64_t     askedMs = 0;
        int64_t     seenMs = 0;     // when it last asked: one that stopped asking is dropped (TendHistoryAsks)
    };
    struct HistoryRefusal {
        std::string ask;
        int64_t     untilMs = 0;    // 0: for as long as that device asks with this word
    };
    HistoryAsker HistoryAskerOf(const std::string& deviceId, int64_t since) const;
    // False: it is not given now - noted, and told when it understands that.
    bool MayGiveHistory(const Envelope& envelope, const UltraCanvas::JSONValue& body, int64_t since, bool& allowed);
    void SendHistoryWait(const std::string& address, const std::string& id, const std::string& what,
                         const std::string& why, const std::string& ask);
    void ForgetHistoryGrant(const std::string& deviceId);
    // A question for a device that asks no more - it was given the chats
    // by another device, or is gone - is not the owner's to answer.
    void TendHistoryAsks(int64_t nowMs);
    // When this device came on the owner's list (0: not known).
    int64_t OwnLinkedMs() const;
    // A body for another of the owner's devices that goes over the direct
    // link with it or not at all. False while there is no link, or nothing
    // to seal it with yet (the keys are asked for then).
    bool SendOverLinkOnly(const std::string& address, const std::string& id, const std::string& body);
    void SetHistoryWaiting(bool waiting);
    void TellHistory(const std::string& conversationId = std::string());
    // A message's small preview picture: read to go along, and kept when it came.
    std::string ReadHistoryPreview(const std::string& path) const;
    std::string KeepHistoryPreview(const std::string& sender, const std::string& fileId, const std::string& bytes) const;
    mutable std::mutex historyMutex_;
    HistoryAsk       historyAsk_;                   // (historyMutex_)
    bool             historyTaking_ = false;        // (historyMutex_) an answer is being written down: nothing is asked
    std::mutex       historyPlaceMutex_;            // where a round stands, checked and written as one step; only the store is used under it
    std::atomic<bool> historyWaiting_{false};       // wanted, and no device to ask can be reached now
    std::atomic<int>  historyWanted_{-1};           // 0: nothing is wanted (so the record is not asked each tick)
    std::atomic<int64_t> historyAnsweredMs_{0};     // when the last answer came
    std::vector<FileWant> fileWants_;               // (historyMutex_) the first is being fetched
    std::function<void(UltraCanvas::JSONValue&)> historyAnswerFilter_;    // (historyMutex_; tests)
    std::function<void(UltraCanvas::JSONValue&)> historyRequestFilter_;   // (historyMutex_; tests)
    std::string historyMainFirst_;      // the word of what was asked for, once the main device had its turn first (historyMutex_)
    std::vector<HistoryPending> historyPending_;                    // (historyMutex_)
    std::map<std::string, HistoryRefusal> historyRefused_;          // (historyMutex_) by device
    // The devices this one waits on for their owner's word - each asks its
    // owner, and is asked again now and then, the others meanwhile: when it
    // was last asked, by its id; for which round; which said so last - and
    // the device whose owner said no.
    std::map<std::string, int64_t> historyWaitsOn_; // (historyMutex_)
    std::string      historyApprovalRound_;         // (historyMutex_)
    std::string      historyApprovalFrom_;          // (historyMutex_) "" none
    std::string      historyRefusedBy_;             // (historyMutex_) "" none
    // The chat such a body names ("": none).
    std::string StateChat(const UltraCanvas::JSONValue& said) const;
    // Somebody blocked, as far as this device goes: no chat, no link, nothing
    // more sent to them. The relay is told by the device it was said on.
    void BlockLocally(const std::string& contactId);
    // The chat here that what arrived belongs to.
    std::string ChatOf(const Envelope& envelope) const;
    void ApplyEarlyReceipt(UltraIMMessage& message);
    void SendReceipt(const std::string& to, const std::vector<std::string>& ids, const char* status);
    void Pump();                     // one pass over the outbox
    void PostToRelay(const std::vector<OutboxEntry>& copies);
    void MarkDelivered(const std::string& conversation, const std::string& clientId, UltraIMDeliveryStatus status,
                       const std::string& why = std::string());
    void WorkerLoop();
    void Wake();

    std::string     providerId_;
    UltraIMConfig   config_;
    UltraIMEventSink sink_;
    ProviderTimings timings_;

    std::atomic<UltraIMConnectionState> state_{UltraIMConnectionState::Disconnected};
    mutable Store   store_;         // (its reads lock and are not const); open once OpenContent said so
    StartFile       start_;
    std::string     databasePath_;
    bool            initialized_ = false;
    // Relay 1.8: contact requests and blocks; groups with a signed list - for
    // good, once this relay has had them.
    std::atomic<bool> relayKnowsRequests_{false};
    std::atomic<bool> relaySignsGroups_{false};
    std::atomic<bool> relayKnowsPrekeys_{true};     // relay 1.9; until it says it does not
    std::atomic<bool> relayKnowsDevices_{false};    // relay 1.10: it keeps the IDs' device lists
    std::atomic<bool> relayTakesDeviceEntries_{false};  // relay 1.14: a group's entry signed by a device
    std::atomic<bool> relayPassesOwnSignals_{false};    // relay 1.15: signalling between the owner's own devices
    std::atomic<bool> waitsForEmail_{false};            // relay 1.20: no chat before the address is confirmed
    std::atomic<int64_t> relayKeepsMs_{0};              // relay 1.15: how long a message waits for a device (0: not said)
    std::atomic<int64_t> lastOnlineNotedMs_{0};         // when "connected" was last written down (NoteOnline)
    std::mutex      letInMutex_;                        // only the store is used under it
    uint64_t        letInNews_ = 0;
    std::map<std::string, uint64_t> letIn_;             // user id -> which news said that they let the owner in
    std::mutex      namesMutex_;
    bool            namesRead_ = false;
    std::map<std::string, std::set<std::string>> contactNames_;    // how a name looks -> the contacts with it
    UltraVault::DeviceKeyVault vault_;
    bool            vaultOpen_ = false;
    Identity        identity_;
    // identity_ and device_ are there and written: sign-in writes them on its
    // caller's thread, and the worker, which runs from Initialize on, asks
    // this before it looks at either.
    std::atomic<bool> identitySettled_{false};
    // This device's own key (DirectDevices.h), and the owner's device list
    // as this device follows it (devicesMutex_).
    Identity        device_;
    mutable std::mutex devicesMutex_;
    DeviceListState ownDevices_;
    std::vector<std::function<void()>> ownDevicesWaiters_;      // (devicesMutex_) ReadOwnDevicesThen
    int64_t ownDevicesReadMs_ = 0;                              // (devicesMutex_) when it was last read for one
    std::vector<DeviceEntry> ownEntries_;       // as they were signed, from the first
    // What an approved recovery gave this computer to become the ID's main
    // device with: the token for it, and the list it is to continue. (The
    // list also when this device was linked a moment ago.)
    std::string     mainToken_;
    std::vector<DeviceEntry> recoveredEntries_;
    // Whom the relay says nobody seals for just now (devicesMutex_): a
    // person's id - the owner's own too - and their devices.
    std::map<std::string, std::set<std::string>> skipped_;
    // Of whom copies are held back, and how far the question about them is
    // (devicesMutex_).
    struct WithheldAsk {
        bool    wanted = false;         // held back since the last question
        int64_t askedMs = 0;            // the question on its way (0: none)
        int64_t notBeforeMs = 0;
    };
    std::map<std::string, WithheldAsk> withheldAsks_;
    std::mutex lateMutex_;                      // one hand at a time on the notes of SendLate; taken before any other
    std::atomic<bool> notTold_{false};          // AssumeNotTold
    std::atomic<bool> addingDevice_{false};     // the entry for a new device is on its way to the relay (GrantLink)
    // Whether the relay offers to log a device out, and where it sends the
    // link that confirms it (accountMutex_). With an authenticator
    // registered for it, its code confirms a logout instead - that is among
    // the start settings ("logout_by_code"), for a main device that was
    // logged out and has to know what to ask its owner for.
    std::atomic<bool> logoutOffered_{false};
    std::string     logoutAddress_;
    std::atomic<bool> logoutCodeOffered_{false};    // relay 1.14, with a recovery key: it keeps an authenticator
    std::string     pendingLogoutKey_;              // of one being set up: its key, as the relay is given it
    // What the relay says of logging a device out, from its answer about the
    // owner's devices; and what a refused logout says of it.
    void NoteLogoutOffer(const UltraCanvas::JSONValue& body);
    void SetLogoutByCode(bool byCode);
    std::string AuthenticatorAccount() const;
    std::atomic<bool> checkingSession_{false};
    // Logged out while it ran: it goes on asking, and is connected again by
    // itself once its main device let it back in.
    std::atomic<bool> loggedOutHere_{false};
    // The ID's key is here, and this device is not on the ID's list: another
    // installation is its main device (EnrollDevice). Until it is let in.
    std::atomic<bool> mainElsewhere_{false};
    std::atomic<int64_t> sessionCheckedMs_{0};
    // The spare key (accountMutex_): what this device keeps of one, as its
    // vault has it; and on the main device the passphrase drawn for one that
    // is not made yet, and for which device.
    std::string     spareCopy_;
    std::vector<std::string> spareWords_;
    std::string     spareFor_;
    // A device being linked (linkMutex_), and the new device's own client -
    // it has no session yet.
    mutable std::mutex linkMutex_;
    Linking         linking_;
    std::shared_ptr<RelayClient> linkRelay_;
    // Something from a device of the owner's that the list here did not name
    // yet waits at the relay: fetched again once the list was read.
    std::atomic<bool> queueAfterDevices_{false};
    // Others' lists as this device follows them, and when the relay was
    // last asked for each.
    struct DevicesAsk {
        int64_t askedMs = 0;
        int64_t answeredMs = 0;
        std::vector<std::function<void()>> waiting;     // told with the answer that is on its way
    };
    std::map<std::string, DeviceListState> peerDevices_;
    std::map<std::string, DevicesAsk>      devicesAsks_;
    SharedText      displayName_;       // read wherever a message is written or shown, changed with the profile
    // The account (accountMutex_): what was read from the vault, the
    // password it was opened with ("" : the device key), the authenticator's
    // secret (empty: no code asked) and one being set up.
    mutable std::mutex accountMutex_;
    std::string     vaultPassword_;
    StoreKey        storeKey_;                  // the database's, from the vault
    UltraCryptSecureBuffer totpSecret_;
    UltraCryptSecureBuffer pendingTotp_;
    bool            codeAccepted_ = false;      // this start's code was right
    unsigned    profileUnsent_ = 0;     // ProfileField: changed here, and not taken by the relay yet
    std::string profileRelay_;          // the relay whose profile this device follows
    std::string     email_;
    std::string     phone_;
    std::string     authHint_;
    std::atomic<UltraIMAuthStep> authStep_{UltraIMAuthStep::Idle};
    std::vector<std::function<void()>> jobs_;   // under mutex_
    Sessions        sessions_{store_};
    LinkManager     links_;
    CallManager     calls_;
    LanTransport    lan_;
    bool            lanOn_ = false;
    std::shared_ptr<RelayClient> relay_;   // replaced per sign-in; read through Relay()
    mutable std::mutex relayMutex_;
    std::shared_ptr<RelayClient> Relay() const;

    mutable std::mutex mutex_;
    std::map<std::string, Attempt> attempts_;           // clientId|recipient
    std::map<std::string, int64_t> linkFailedMs_;       // a device's address -> when its link last closed
    std::map<std::string, int> linkAttempts_;           // a device's address -> links begun with it (for tests)
    std::map<std::string, UltraIMPresence> presence_;   // user id -> presence
    uint64_t presenceNews_ = 0;
    std::map<std::string, uint64_t> presenceTold_;      // user id -> which news said their presence last
    std::map<std::string, int64_t> lastSeen_;           // user id -> last online, ms (in memory only)
    std::map<std::string, std::string> groupOwners_;    // group conversation -> its owner's user id
    std::set<std::string> publicGroups_;                // group conversations that are public
    std::map<std::string, std::string> groupDescriptions_;  // group conversation -> its description
    // The newest revision of each group applied (relay 1.6), and whether that
    // record took us out of it: an older record arriving late is dropped.
    // Kept for a group we left too, so a late record does not put it back.
    struct GroupRevision {
        int64_t revision = 0;
        bool removed = false;
    };
    std::mutex groupOrderMutex_;                        // a group record's check and write, as one step
    std::mutex assembleMutex_;                          // a file put together from its parts, as one step; only the store is used under it
    // A large file's message written and put in the outbox, and an edit's new
    // words kept: one after the other, so the words are in one or follow it.
    std::mutex storedFileMutex_;
    std::set<std::string> leftStoredFiles_;             // (storedFileMutex_) the messages that did
    std::map<std::string, GroupRevision> groupRevisions_;   // group conversation -> newest applied
    std::set<std::string> adopting_;                    // (mutex_) groups whose first entry is on its way
    std::set<std::string> fetchingUsers_;
    // Proven by a local connection's handshake: user id -> (key, name).
    std::map<std::string, std::pair<std::vector<uint8_t>, std::string>> lanKeys_;
    struct PendingAdd {
        std::string userId;
        UltraIMConversationCallback onResult;
        int64_t deadlineMs = 0;
    };
    std::vector<PendingAdd> pendingAdds_;
    std::map<std::string, std::vector<UltraIMAttachmentCallback>> mediaWaiters_;    // sender/file id -> DownloadAttachment's callbacks
    // A file of ours on its way out: which message, how big, how many of
    // its parts (one per recipient) have left - for TransferProgress.
    struct Upload {
        std::string conversationId;
        std::string clientId;
        int64_t     bytes = 0;
        int         copies = 0;         // parts x recipients
        int         left = 0;
        int         lastPercent = -1;
    };
    CloudFiles      cloudFiles_{store_};    // its threads stop before anything here goes (SignOut)
    std::map<std::string, Upload> uploads_;                // file id -> its upload
    std::map<std::string, int>    downloadPercent_;        // sender/file id -> the last percent reported
    // The profile picture, this session (mutex_): the copies the relay would
    // not take and the versions asked of contacts ("user|version"), and when
    // each contact last asked for ours.
    std::set<std::string>          pictureRefused_;
    std::set<std::string>          pictureAsked_;
    std::map<std::string, int64_t> pictureRequestedMs_;
    // (mutex_) What was confirmed before it was here - a message the owner
    // wrote on another device, whose copy for this one was still on its way:
    // "message|chat" -> how far it got.
    std::map<std::string, UltraIMDeliveryStatus> earlyReceipts_;
    // Sessions (mutex_): our prekeys as published - for whoever is nearby -
    // and the id of those the relay has; when it was asked for someone's;
    // whose messages could not be read; the parts of files cut once more.
    struct PrekeyAsk {
        int64_t askedMs = 0;        // 0: not waiting for an answer
        int64_t answeredMs = 0;
        int64_t failedMs = 0;
    };
    struct Unreadable {
        std::vector<std::string> ids;
        std::vector<int64_t>     relayIds;
        int64_t                  lastMs = 0;
    };
    UltraCanvas::JSONValue         ownPrekeys_;
    std::string                    publishedPrekeys_;
    std::map<std::string, PrekeyAsk>  prekeyAsks_;
    std::map<std::string, Unreadable> unreadable_;
    std::map<std::string, int>     partsAgain_;
    int64_t                        tendedMs_ = 0;
    int64_t                        purgedMs_ = 0;

    std::thread     worker_;
    std::condition_variable wake_;
    bool            stopping_ = false;
    bool            woken_ = false;

    std::atomic<int> sentOverLink_{0};
    std::atomic<int> sentOverRelay_{0};
};

} // namespace UltraIMDirect
