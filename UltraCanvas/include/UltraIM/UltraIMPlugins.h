// include/UltraIM/UltraIMPlugins.h
// UltraIM - the provider plug-in interface and the module (DSO) host contract
// Version: 0.1.37 - ABI 32: AnswerHistoryAsk - the history given later than at linking is the owner's to allow
// Version: 0.1.36 - ABI 31: UltraIMAccountProfile::waitsForEmail
// Version: 0.1.35 - ABI 30: CancelRecovery: a recovery given up by the computer that asked for it
// Version: 0.1.34 - ABI 29: ShowPlanPass, StopRecovery, GetPendingRecovery; the profile's paid plan and waiting
//                   recovery, a recovery by the phone number (UltraIMRecoveryChallenge::byPhone)
// Version: 0.1.31 - ABI 28: the service's terms accepted (AcceptTerms), the account deleted (CanDeleteAccount,
//                   DeleteAccount)
// Version: 0.1.30 - ABI 27: GetEditSupport (UltraIMEditSupport), the MessageEditFailed event: changing a message
//                   while it is still being sent
// Version: 0.1.29 - UltraIMDeviceSafety::isNotListedHere, UltraIMRecoveryChallenge::linkSent (plug-in interface 26)
// Version: 0.1.28 - ABI 25: UltraIMAccountProfile::emailLinkFailed and phoneCodeFailed, the ProfileChange event
// Version: 0.1.27 - ABI 23: a storage of the application's for large files (IUltraIMFileStore)
// Version: 0.1.13 - the history from another device of the account: RequestHistory, GetHistoryState (plug-in
//                   interface 23)
// Version: 0.1.12 - a logout confirmed by an authenticator's code: LogOutDevice and AskBackIn take the code;
//                   StartLogOutCodeSetup, FinishLogOutCodeSetup, RemoveLogOutCode (plug-in interface 22)
// Version: 0.1.26 - ABI 21: a device removed, signed out or logged out, and the spare key (RemoveDevice,
//                   LeaveDevice, LogOutDevice, LetDeviceBackIn, AskBackIn, GetDeviceSafety, MakeSpareKey,
//                   GiveSpareKey, BecomeMainDevice, DeleteSpareKey)
// Version: 0.1.25 - ABI 20: an account on several devices (HasDeviceLinking, FetchDevices, RenameDevice,
//                   StartDeviceLink, JoinDeviceLink, ConfirmDeviceLink, CancelDeviceLink, GetDeviceLink)
// Version: 0.1.24 - ABI 19: FetchSecurityCode, SetContactVerified (the security code two people compare)
// Version: 0.1.23 - ABI 18 also: sharing the screen in a call (CanShareScreen, SetCallScreenShare,
//                   SendCallScreenFrame; UltraIMEvent::isScreenShare)
// Version: 0.1.22 - ABI 18: reporting to the network's moderators (CanReport, Report,
//                   UltraIMProviderInfo::reporting)
// Version: 0.1.21 - ABI 17: contact requests (HasContactRequests, AcceptRequest) and blocking people
//                   (BlockContact, UnblockContact, FetchBlockedContacts); UltraIMNotice
// Version: 0.1.20 - ABI 16: lastSeenMs (when someone was last online), SetLastSeenShared
// Version: 0.1.19 - ABI 15: reacting to a message (SetReaction, FetchReactionChoices)
// Version: 0.1.18 - ABI 14: UltraIMSendOptions::picture (UltraIMPictureHandling)
// Version: 0.1.17 - ABI 13: the owner's profile picture on UltraIMAccountProfile
// Version: 0.1.16 - ABI 12: a group's description; blocking members
// Version: 0.1.15 - ABI 11: public groups (FetchPublicGroups, JoinGroup, SetGroupPublic)
// Version: 0.1.14 - ABI 10: UltraIMAuthStep::Browser
// Version: 0.1.13 - ABI 9: UltraIMEventType::TransferProgress and its fields on UltraIMEvent;
//                   UltraIMSearchKind::Audio
// Version: 0.1.12 - ABI 8: UltraIMSendOptions::durationSeconds
// Version: 0.1.11 - ABI 7: UltraIMConversation::memberCount
// Version: 0.1.10 - ABI 6: a group managed after it is made (RenameGroup, AddGroupMembers, RemoveGroupMember)
//                   and a conversation left (LeaveConversation); UltraIMConversation::ownerId and memberNames
// Version: 0.1.9 - ABI 5: DeleteMessage takes a scope (for everyone, for me); GetDeleteChoices
// Version: 0.1.8 - ABI 4: SearchMessages (words, pictures, files and links in the history)
// Version: 0.1.7 - ABI 3: confirming the e-mail (by a link) and the phone (by a code), and account recovery
//                  by a link e-mailed to the owner (FinishRecovery asks whether it was approved)
// Version: 0.1.6 - ABI 2: the version covers the provider interface and its types, a module says
//                  which it was built for (UltraIM_PluginAbiVersion) and the host loads only an equal one
// Version: 0.1.5 - the account's profile (name, e-mail, phone) and its sign-in protection
// Version: 0.1.4 - SendVideo; DownloadAttachment (a video, a file, a voice note fetched when asked for)
// Version: 0.1.3 - a sign-in by a QR code (credentials.loginType QRCode, UltraIMAuthStep::OtherDevice)
// Version: 0.1.2 - GetAuthResendHint / ResendAuthCode: a sign-in code sent another way
// Version: 0.1.1 - FetchSharedCredentials: what a provider's service keeps for another provider
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraIMTypes.h"

#include <memory>
#include <string>
#include <vector>

// The manager hands each provider one sink; the provider calls it from any
// thread whenever something happens on the network. The manager forwards the
// event through the application's dispatcher, so the provider never needs to
// know about the UI thread.
using UltraIMEventSink = std::function<void(const UltraIMEvent& event)>;

// ============================================================================
// IUltraIMProviderPlugin
// One messenger network. Every method returns at once: network work runs on
// the provider's own (UltraNet / UltraRTC) threads and finishes through the
// callback or an event. Callbacks may be called from any thread - the
// manager re-dispatches them. Returned UltraIMResults are synchronous
// rejections only (not connected, capability missing, bad argument).
// ============================================================================

class IUltraIMProviderPlugin {
public:
    virtual ~IUltraIMProviderPlugin() = default;

    // ---- Identity ------------------------------------------------------------
    virtual std::string GetProviderId() const = 0;      // stable: "direct", "matrix", ...
    virtual std::string GetDisplayName() const = 0;
    virtual std::string GetVersion() const = 0;
    virtual std::string GetIconPath() const { return std::string(); }
    virtual UltraIMCapabilityFlags GetCapabilities() const = 0;
    virtual UltraIMLoginType GetLoginType() const = 0;

    // ---- Lifecycle -----------------------------------------------------------
    // Called once by the manager when the provider is registered.
    virtual UltraIMResult Initialize(const UltraIMConfig& config, UltraIMEventSink sink) = 0;
    // Called once before the provider is released: stop every thread and
    // cancel every request; no callback or event may follow.
    virtual void Shutdown() = 0;

    // ---- Session -------------------------------------------------------------
    virtual void SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) = 0;
    virtual void SignOut() = 0;
    virtual UltraIMConnectionState GetConnectionState() const = 0;
    virtual std::string GetLocalUserId() const { return std::string(); }
    // A saved session the provider can resume without asking the user.
    virtual bool HasStoredSession() const { return false; }

    // ---- Data ----------------------------------------------------------------
    // A sign-in in steps (UltraIMResultCode::NeedsInput): which one is next,
    // and how to answer it (at OtherDevice: the link to show as a QR code).
    virtual UltraIMAuthStep GetAuthStep() const { return UltraIMAuthStep::Idle; }
    virtual std::string GetAuthHint() const { return std::string(); }
    // While a code is awaited: the other way the service can send it, as a
    // button's text ("Send it by SMS instead"), or "" when it offers none
    // (Telegram: next_type of the code info). ResendAuthCode asks for it;
    // the new hint arrives as AuthStepChange, the result through the callback.
    virtual std::string GetAuthResendHint() const { return std::string(); }
    virtual void ResendAuthCode(UltraIMResultCallback onResult) {
        if (onResult) onResult(Unsupported("sending the code another way"));
    }

    virtual void FetchConversations(UltraIMConversationsCallback onResult) = 0;
    // beforeMessageId "" = the most recent page. Messages come oldest first.
    virtual void FetchMessages(const std::string& conversationId,
                               const std::string& beforeMessageId,
                               int limit,
                               UltraIMMessagesCallback onResult) = 0;
    virtual void FetchContacts(UltraIMContactsCallback onResult) {
        if (onResult) onResult(UltraIMResult::Ok(), {});
    }
    // People on the local network who are not contacts yet (a provider that
    // finds them there; NearbyChange says when the list changed). Each can be
    // added with AddContact(contactId).
    virtual void FetchNearbyContacts(UltraIMContactsCallback onResult) {
        if (onResult) onResult(UltraIMResult::Ok(), {});
    }

    // ---- Contacts and groups -------------------------------------------------
    // address: whatever identifies a person on this network (a ChatCube user
    // id, @user:server, a phone number).
    virtual void AddContact(const std::string& address, UltraIMConversationCallback onResult) {
        (void)address;
        if (onResult) onResult(Unsupported("adding contacts"), {});
    }
    virtual void CreateGroup(const std::string& title,
                             const std::vector<std::string>& memberIds,
                             UltraIMConversationCallback onResult) {
        (void)title; (void)memberIds;
        if (onResult) onResult(Unsupported("groups"), {});
    }

    // ---- Sending (the outcome arrives as a MessageDelivered event) ----------
    virtual UltraIMResult SendText(const std::string& conversationId,
                                   const std::string& text,
                                   const UltraIMSendOptions& options) = 0;
    virtual UltraIMResult SendFile(const std::string& conversationId,
                                   const std::string& localPath,
                                   const UltraIMSendOptions& options) {
        (void)conversationId; (void)localPath; (void)options;
        return Unsupported("file transfer");
    }
    virtual UltraIMResult SendImage(const std::string& conversationId,
                                    const std::string& localPath,
                                    const std::string& caption,
                                    const UltraIMSendOptions& options) {
        (void)conversationId; (void)localPath; (void)caption; (void)options;
        return Unsupported("images");
    }
    virtual UltraIMResult SendVideo(const std::string& conversationId,
                                    const std::string& localPath,
                                    const std::string& caption,
                                    const UltraIMSendOptions& options) {
        (void)conversationId; (void)localPath; (void)caption; (void)options;
        return Unsupported("videos");
    }
    virtual UltraIMResult SendSticker(const std::string& conversationId,
                                      const std::string& packId,
                                      const std::string& stickerId,
                                      const UltraIMSendOptions& options) {
        (void)conversationId; (void)packId; (void)stickerId; (void)options;
        return Unsupported("stickers");
    }
    virtual UltraIMResult SendVoiceNote(const std::string& conversationId,
                                        const std::string& localPath,
                                        const UltraIMSendOptions& options) {
        (void)conversationId; (void)localPath; (void)options;
        return Unsupported("voice notes");
    }

    // ---- Attachments -----------------------------------------------------------
    // Fetches a message's attachment (a video, a file, a voice note: what the
    // provider does not download by itself) to the cache directory. The
    // callback brings the attachment with localPath set; a MessageUpdate with
    // the same follows for everyone listening. One already on disk answers at
    // once. NotFound for a message without an attachment.
    virtual void DownloadAttachment(const std::string& conversationId,
                                    const std::string& messageId,
                                    UltraIMAttachmentCallback onResult) {
        (void)conversationId; (void)messageId;
        if (onResult) onResult(Unsupported("downloading attachments"), UltraIMAttachment());
    }

    // ---- Message actions -----------------------------------------------------
    // Deletes a message for everyone or for this account alone
    // (UltraIMDeleteScope); a MessageDelete event follows where it is gone.
    // PermissionDenied when the messenger's rules do not allow that scope
    // for this message now - GetDeleteChoices says beforehand, so a menu
    // offers only what will work. CapabilityMissing for a scope the
    // messenger does not have at all.
    virtual UltraIMResult DeleteMessage(const std::string& conversationId,
                                        const std::string& messageId,
                                        UltraIMDeleteScope scope) {
        (void)conversationId; (void)messageId; (void)scope;
        return Unsupported("deleting messages");
    }
    // What DeleteMessage would accept for this message now; nothing for a
    // message the provider does not know.
    virtual UltraIMDeleteChoices GetDeleteChoices(const std::string& conversationId,
                                                  const std::string& messageId) const {
        (void)conversationId; (void)messageId;
        return UltraIMDeleteChoices();
    }
    virtual UltraIMResult EditMessage(const std::string& conversationId,
                                      const std::string& messageId,
                                      const std::string& newText) {
        (void)conversationId; (void)messageId; (void)newText;
        return Unsupported("editing messages");
    }
    // Which messages EditMessage takes beyond a text that was sent. With
    // `lateWords`, SendImage and SendVideo ask for the caption again when the
    // file is up (UltraIM_WordsToSend), right before the message goes out.
    // An edit that EditMessage accepted and the network then refused is told
    // with a MessageEditFailed event.
    virtual UltraIMEditSupport GetEditSupport() const { return UltraIMEditSupport(); }
    // The Reactions capability: this account's reaction to a message given
    // (chosen true) or taken back. The network's own rules hold - one
    // reaction per person on some, a new one then taking the place of the
    // last - and a MessageUpdate brings the message as it is afterwards,
    // its `reactions` and `ownReactions`. PermissionDenied for one that
    // cannot be given from here (a paid one).
    virtual void SetReaction(const std::string& conversationId, const std::string& messageId,
                             const std::string& emoji, bool chosen, UltraIMResultCallback onResult) {
        (void)conversationId; (void)messageId; (void)emoji; (void)chosen;
        if (onResult) onResult(Unsupported("reacting to messages"));
    }
    // What SetReaction takes for this message now. Empty: the chat allows none.
    virtual void FetchReactionChoices(const std::string& conversationId, const std::string& messageId,
                                      UltraIMReactionsCallback onResult) {
        (void)conversationId; (void)messageId;
        if (onResult) onResult(Unsupported("reacting to messages"), {});
    }
    // Reporting to the network's moderators: true where Report works. A
    // report is made in steps (UltraIMReportState): first with no option,
    // then with the option chosen and the words asked for, until Done.
    // messageIds: the messages reported ({} = the chat as a whole).
    virtual bool CanReport() const { return false; }
    virtual void Report(const std::string& conversationId, const std::vector<std::string>& messageIds,
                        const std::string& optionId, const std::string& text, UltraIMReportCallback onResult) {
        (void)conversationId; (void)messageIds; (void)optionId; (void)text;
        if (onResult) onResult(Unsupported("reporting"), {});
    }
    // upToMessageId "" = everything in the conversation.
    virtual UltraIMResult MarkRead(const std::string& conversationId,
                                   const std::string& upToMessageId) {
        (void)conversationId; (void)upToMessageId;
        return UltraIMResult::Ok();
    }
    virtual UltraIMResult SetTyping(const std::string& conversationId, bool isTyping) {
        (void)conversationId; (void)isTyping;
        return UltraIMResult::Ok();
    }

    // ---- Calls ---------------------------------------------------------------
    // Whether a call can be placed in this conversation now (Direct: never in
    // a group in v1). A call reports itself with CallReceive (incoming) and
    // CallStateChange events; Ended and Failed are final, with errorText
    // saying why ("declined", "busy", "no answer", ...).
    virtual bool CanCall(const std::string& conversationId, bool video) const {
        (void)conversationId; (void)video;
        return false;
    }
    virtual UltraIMResult StartCall(const std::string& conversationId, bool video,
                                    std::string& outCallId) {
        (void)conversationId; (void)video; (void)outCallId;
        return Unsupported("calls");
    }
    virtual UltraIMResult AcceptCall(const std::string& callId, bool video) {
        (void)callId; (void)video;
        return Unsupported("calls");
    }
    virtual UltraIMResult EndCall(const std::string& callId) {
        (void)callId;
        return Unsupported("calls");
    }
    virtual UltraIMResult SetCallMuted(const std::string& callId, bool muted) {
        (void)callId; (void)muted;
        return Unsupported("calls");
    }
    // A video call's camera, on or off, during the call.
    virtual UltraIMResult SetCallCamera(const std::string& callId, bool on) {
        (void)callId; (void)on;
        return Unsupported("video calls");
    }
    // Where a video call's pictures go: the other side's and our own camera
    // (the self view). nullptr stops them; once this returns, the callbacks
    // it replaced are not running and are not called again.
    virtual UltraIMResult SetCallVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                            UltraIMVideoFrameCallback local) {
        (void)callId; (void)remote; (void)local;
        return Unsupported("video calls");
    }
    // Sharing the screen in a call. CanShareScreen: this call can carry it -
    // a video call, or a voice call whose other side can show it.
    // SetCallScreenShare(on): from now on the call's pictures are the ones
    // the application hands to SendCallScreenFrame - a screen, a window, an
    // area of width x height pixels, which the provider sends as sharp as
    // its network allows - and the camera stops meanwhile; off: the camera
    // again, if it was on. The other side gets CallMediaChange with
    // isScreenShare. SendCallScreenFrame runs on the caller's thread (a
    // capture thread), takes a picture of any size and copies what it needs.
    virtual bool CanShareScreen(const std::string& callId) {
        (void)callId;
        return false;
    }
    virtual UltraIMResult SetCallScreenShare(const std::string& callId, bool on, int width, int height) {
        (void)callId; (void)on; (void)width; (void)height;
        return Unsupported("sharing the screen");
    }
    virtual UltraIMResult SendCallScreenFrame(const std::string& callId, const uint8_t* rgba, int width,
                                              int height) {
        (void)callId; (void)rgba; (void)width; (void)height;
        return Unsupported("sharing the screen");
    }

    // ---- Credentials kept for another provider ---------------------------------
    // A provider with a service of its own (ChatCube Direct: the relay) may
    // keep what another provider needs to sign in - the application's
    // Telegram API ID and hash, say - so they are set on the server once and
    // neither built into the application nor typed by the user. Answers the
    // credentials for forProviderId ("telegram": apiId and apiHash), NotFound
    // when the service keeps none, CapabilityMissing when the provider has no
    // such service. Needs a signed-in session.
    virtual void FetchSharedCredentials(const std::string& forProviderId, UltraIMSharedCredentialsCallback onResult) {
        (void)forProviderId;
        if (onResult) onResult(Unsupported("credentials for other providers"), UltraIMCredentials());
    }

    // ---- Stickers ------------------------------------------------------------
    virtual void FetchStickerPacks(UltraIMStickerPacksCallback onResult) {
        if (onResult) onResult(Unsupported("stickers"), {});
    }

    // ---- End-to-end encryption keys ---------------------------------------------
    // The keys to encrypted conversations as one passphrase-protected text
    // (Matrix: the room-key export file other clients read and write), to keep
    // or to carry to another device; and back. The passphrase is stretched on
    // purpose, so this takes a moment: do it off the caller's thread.
    virtual void ExportEncryptionKeys(const std::string& passphrase, UltraIMKeyExportCallback onResult) {
        (void)passphrase;
        if (onResult) onResult(Unsupported("exporting encryption keys"), std::string());
    }
    virtual void ImportEncryptionKeys(const std::string& data, const std::string& passphrase,
                                      UltraIMKeyImportCallback onResult) {
        (void)data; (void)passphrase;
        if (onResult) onResult(Unsupported("importing encryption keys"), 0);
    }

    // ---- The account's own profile -----------------------------------------------
    // (Last in the class, so the slots before keep their places in the vtable.)
    // The signed-in account's name, e-mail address and phone number
    // (UltraIMAccountProfile; AccountProfile capability), and its picture
    // where the service takes one (pictureSupported). Updating sends the
    // name and the picture to the contacts and the e-mail and phone to the
    // provider's service, for the owner alone.
    virtual void FetchAccountProfile(UltraIMAccountProfileCallback onResult) {
        if (onResult) onResult(Unsupported("an account profile"), UltraIMAccountProfile());
    }
    virtual void UpdateAccountProfile(const UltraIMAccountProfile& profile, UltraIMResultCallback onResult) {
        (void)profile;
        if (onResult) onResult(Unsupported("an account profile"));
    }

    // ---- How signing in on this device is protected ---------------------------------
    // (SignInProtection capability.) A protected sign-in goes in steps, as
    // Telegram's does: SignIn answers NeedsInput with GetAuthStep() Password
    // (credentials.password) and then Code (credentials.otpCode, the
    // authenticator's code).
    virtual UltraIMSignInProtection GetSignInProtection() const { return UltraIMSignInProtection::DeviceKey; }
    // A new authenticator secret, as the otpauth:// link an authenticator
    // app (UltraAuthenticator) takes from a QR code or pasted: kept until
    // SetSignInProtection proves it with a code, or another set-up replaces
    // it. The link holds the secret: show it, never log it.
    virtual UltraIMResult StartAuthenticatorSetup(std::string& outOtpAuthUri) {
        outOtpAuthUri.clear();
        return Unsupported("an authenticator code");
    }
    virtual void SetSignInProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult) {
        (void)change;
        if (onResult) onResult(Unsupported("sign-in protection"));
    }

    // ---- Confirming the e-mail and phone; account recovery ---------------------
    // (AccountRecovery capability.) A changed e-mail address gets a link
    // from the service, which confirms it when opened; a changed phone number
    // gets a code, which VerifyContact sends back. ResendContactCode asks for
    // another link or code. SetRecoveryEnabled turns recovery on (the address
    // confirmed) or off. On a computer without the account: StartRecovery has
    // a link e-mailed to the account's address; FinishRecovery asks whether it
    // was opened and approved - NeedsInput while not yet, Ok once the account
    // is on this computer - and SignIn then signs in as usual.
    virtual void VerifyContact(UltraIMContactChannel channel, const std::string& code, UltraIMResultCallback onResult) {
        (void)channel; (void)code;
        if (onResult) onResult(Unsupported("confirming an address"));
    }
    virtual void ResendContactCode(UltraIMContactChannel channel, UltraIMResultCallback onResult) {
        (void)channel;
        if (onResult) onResult(Unsupported("confirming an address"));
    }
    virtual void SetRecoveryEnabled(bool enabled, UltraIMResultCallback onResult) {
        (void)enabled;
        if (onResult) onResult(Unsupported("account recovery"));
    }
    // Whether the service tells others when the owner was last online
    // (UltraIMAccountProfile::lastSeenSupported says it can keep it). Ok only
    // when the service answered that it does as asked.
    virtual void SetLastSeenShared(bool shared, UltraIMResultCallback onResult) {
        (void)shared;
        if (onResult) onResult(Unsupported("hiding when you were last online"));
    }
    virtual void StartRecovery(const std::string& server, const std::string& address,
                               UltraIMRecoveryChallengeCallback onResult) {
        (void)server; (void)address;
        if (onResult) onResult(Unsupported("account recovery"), UltraIMRecoveryChallenge());
    }
    virtual void FinishRecovery(const UltraIMRecoveryAnswer& answer, UltraIMResultCallback onResult) {
        (void)answer;
        if (onResult) onResult(Unsupported("account recovery"));
    }
    // What an SMS costs (UltraIMAccountProfile::paidPlan). ShowPlanPass hands
    // the service the pass the owner's paying account gave for this account -
    // the application fetches it, a provider only carries it. StopRecovery
    // stops a recovery by the phone number that waits to be handed over
    // (recoveryWaitingUntil). GetPendingRecovery: the recovery by the phone
    // this computer asked for and has not got yet; false for none.
    virtual void ShowPlanPass(const std::string& pass, UltraIMResultCallback onResult) {
        (void)pass;
        if (onResult) onResult(Unsupported("a paid plan"));
    }
    virtual void StopRecovery(UltraIMResultCallback onResult) {
        if (onResult) onResult(Unsupported("account recovery"));
    }
    virtual bool GetPendingRecovery(UltraIMPendingRecovery& outRecovery) {
        (void)outRecovery;
        return false;
    }
    // The other side of StopRecovery: this computer gives up the recovery it
    // asked for, by either way. Nothing of it is kept, nothing comes.
    virtual void CancelRecovery() {}

    // ---- The account's devices ----------------------------------------------------
    // (HasDeviceLinking.) FetchDevices lists the devices the account is on;
    // RenameDevice says what the owner calls one. A device is linked in a
    // pairing (UltraIMDeviceLink): StartDeviceLink on the new device, which
    // has no account yet - `server` as for SignIn, `deviceName` what the
    // owner may call it; JoinDeviceLink on the account's main device, with
    // the new device's code. Both answer the pairing as it stands; every
    // later step is a DeviceLinkChange event and GetDeviceLink, and
    // ConfirmDeviceLink is the owner's answer where a step asks for one
    // (false ends the pairing, as CancelDeviceLink does). When the new
    // device's pairing is Done the account is on it, and SignIn signs in.
    virtual bool HasDeviceLinking() const { return false; }
    virtual void FetchDevices(UltraIMDevicesCallback onResult) {
        if (onResult) onResult(Unsupported("several devices"), {});
    }
    virtual void RenameDevice(const std::string& deviceId, const std::string& name, UltraIMResultCallback onResult) {
        (void)deviceId; (void)name;
        if (onResult) onResult(Unsupported("several devices"));
    }
    virtual void StartDeviceLink(const std::string& server, const std::string& deviceName,
                                 UltraIMDeviceLinkCallback onResult) {
        (void)server; (void)deviceName;
        if (onResult) onResult(Unsupported("linking a device"), UltraIMDeviceLink());
    }
    virtual void JoinDeviceLink(const UltraIMDeviceLinkRequest& request, UltraIMDeviceLinkCallback onResult) {
        (void)request;
        if (onResult) onResult(Unsupported("linking a device"), UltraIMDeviceLink());
    }
    virtual void ConfirmDeviceLink(bool confirmed, UltraIMResultCallback onResult) {
        (void)confirmed;
        if (onResult) onResult(Unsupported("linking a device"));
    }
    virtual void CancelDeviceLink() {}
    virtual UltraIMDeviceLink GetDeviceLink() const { return UltraIMDeviceLink(); }

    // Taking a device out (UltraIMCore.h says who may do which). RemoveDevice
    // on the main device; LeaveDevice on a linked device, which signs itself
    // out - the account is then on it no more (AccountGone). `eraseHistory`
    // also deletes the chats kept on that device. LogOutDevice asks the
    // service to let another device in no more, at once, and answers Ok when
    // the confirmation was sent to the owner - nothing is logged out before
    // they confirm; LetDeviceBackIn undoes it, on the main device.
    virtual UltraIMDeviceSafety GetDeviceSafety() const { return UltraIMDeviceSafety(); }
    virtual void RemoveDevice(const std::string& deviceId, bool eraseHistory, UltraIMResultCallback onResult) {
        (void)deviceId; (void)eraseHistory;
        if (onResult) onResult(Unsupported("several devices"));
    }
    virtual void LeaveDevice(bool eraseHistory, UltraIMResultCallback onResult) {
        (void)eraseHistory;
        if (onResult) onResult(Unsupported("several devices"));
    }
    // `code`: what the owner's authenticator shows, where a logout is
    // confirmed by one (UltraIMDeviceSafety::logOutByCode) - Ok then says
    // the device is logged out; "" where a link is e-mailed.
    virtual void LogOutDevice(const std::string& deviceId, const std::string& code, UltraIMResultCallback onResult) {
        (void)deviceId; (void)code;
        if (onResult) onResult(Unsupported("logging a device out"));
    }
    virtual void LetDeviceBackIn(const std::string& deviceId, UltraIMResultCallback onResult) {
        (void)deviceId;
        if (onResult) onResult(Unsupported("logging a device out"));
    }
    // On a main device that was logged out (UltraIMDeviceSafety::
    // isLoggedOutHere): asks the service to let it back in, which the owner
    // confirms as they confirmed the logout. Ok: the confirmation was sent.
    virtual void AskBackIn(const std::string& code, UltraIMResultCallback onResult) {
        (void)code;
        if (onResult) onResult(Unsupported("logging a device out"));
    }
    // On the main device: a logout confirmed by an authenticator's code
    // instead of the e-mailed link. StartLogOutCodeSetup answers the
    // otpauth:// link of a new key; FinishLogOutCodeSetup registers it with
    // the first code the authenticator shows; RemoveLogOutCode goes back to
    // the link.
    virtual UltraIMResult StartLogOutCodeSetup(std::string& outOtpAuthUri) {
        outOtpAuthUri.clear();
        return Unsupported("an authenticator's code for logging a device out");
    }
    virtual void FinishLogOutCodeSetup(const std::string& code, UltraIMResultCallback onResult) {
        (void)code;
        if (onResult) onResult(Unsupported("an authenticator's code for logging a device out"));
    }
    virtual void RemoveLogOutCode(UltraIMResultCallback onResult) {
        if (onResult) onResult(Unsupported("an authenticator's code for logging a device out"));
    }
    // The history from another device of the account (UltraIMCore.h says
    // how it goes): asked for, and where it stands.
    virtual void RequestHistory(UltraIMHistoryScope scope, UltraIMResultCallback onResult) {
        (void)scope;
        if (onResult) onResult(Unsupported("the history from another device"));
    }
    virtual UltraIMHistoryState GetHistoryState() const { return UltraIMHistoryState(); }
    // The owner's answer to a device that asks for the history and waits
    // (UltraIMHistoryState::asks).
    virtual void AnswerHistoryAsk(const std::string& deviceId, bool allow, UltraIMResultCallback onResult) {
        (void)deviceId;
        (void)allow;
        if (onResult) onResult(Unsupported("the history from another device"));
    }
    // The spare key. MakeSpareKey, on the main device, draws the passphrase
    // for a copy that `deviceId` is to keep and answers its words, to show
    // once; GiveSpareKey takes them typed back - only then is the copy made
    // and sent (a passphrase nobody wrote down opens nothing). On the device
    // that keeps it: BecomeMainDevice opens the copy with the passphrase and
    // makes this device the account's main one; DeleteSpareKey forgets it.
    virtual void MakeSpareKey(const std::string& deviceId, UltraIMSpareKeyCallback onResult) {
        (void)deviceId;
        if (onResult) onResult(Unsupported("a spare key"), {});
    }
    virtual void GiveSpareKey(const std::string& typedPassphrase, UltraIMResultCallback onResult) {
        (void)typedPassphrase;
        if (onResult) onResult(Unsupported("a spare key"));
    }
    virtual void BecomeMainDevice(const std::string& passphrase, UltraIMResultCallback onResult) {
        (void)passphrase;
        if (onResult) onResult(Unsupported("a spare key"));
    }
    virtual void DeleteSpareKey(UltraIMResultCallback onResult) {
        if (onResult) onResult(Unsupported("a spare key"));
    }

    // ---- Searching the history ---------------------------------------------------
    // (SearchMessages capability.) The messages matching search, newest
    // first, a page at a time (UltraIMMessageSearch, UltraIMSearchPage). Each
    // provider answers from wherever its history lives: its own database
    // (ChatCube Direct), its service's search (Telegram), or the history read
    // page by page and matched on this device, which is the only way into an
    // encrypted conversation (Matrix - UltraIM_SearchByFetching does it for
    // any provider with FetchMessages). NotFound for a conversation the
    // provider does not have.
    virtual void SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) {
        (void)search;
        if (onResult) onResult(Unsupported("searching messages"), UltraIMSearchPage());
    }

    // ---- The service's terms; deleting the account ---------------------------------
    // (UltraIMCore.h says how they go.) AcceptTerms keeps which version of the
    // service's terms the owner accepted - also before the account is made,
    // where they are shown - and tells the service once it is signed in.
    // DeleteAccount deletes the account at the service and on this device, for
    // good: AccountGone follows. `code`: what the owner's authenticator shows,
    // for one who has such things confirmed by it (NeedsInput asks for it).
    virtual void AcceptTerms(const std::string& version, UltraIMResultCallback onResult) {
        (void)version;
        if (onResult) onResult(Unsupported("terms of its service"));
    }
    virtual bool CanDeleteAccount() const { return false; }
    virtual void DeleteAccount(const std::string& code, UltraIMResultCallback onResult) {
        (void)code;
        if (onResult) onResult(Unsupported("deleting the account"));
    }

    // ---- A group after it is made; leaving a conversation -----------------------
    // (ManageGroups and LeaveConversation capabilities.) Each finishes through
    // the callback; the changed conversation also arrives for everyone
    // listening as a ConversationUpdate, a left one as a ConversationRemove.
    // RenameGroup and AddGroupMembers answer the group as it is now.
    // RemoveGroupMember takes someone else out (the network may allow that to
    // the group's owner alone: PermissionDenied); LeaveConversation takes the local
    // user out of a group, or deletes a 1:1 conversation with its history on
    // this device (the other side keeps theirs).
    virtual void RenameGroup(const std::string& conversationId, const std::string& title,
                             UltraIMConversationCallback onResult) {
        (void)conversationId; (void)title;
        if (onResult) onResult(Unsupported("renaming groups"), {});
    }
    virtual void AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                                 UltraIMConversationCallback onResult) {
        (void)conversationId; (void)memberIds;
        if (onResult) onResult(Unsupported("adding group members"), {});
    }
    virtual void RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                                   UltraIMResultCallback onResult) {
        (void)conversationId; (void)memberId;
        if (onResult) onResult(Unsupported("removing group members"));
    }
    virtual void LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) {
        (void)conversationId;
        if (onResult) onResult(Unsupported("leaving conversations"));
    }

    // ---- Public groups ------------------------------------------------------------
    // A group its owner made public is listed for everyone on the network
    // (FetchPublicGroups: those whose name holds `query`, "" = all, the
    // biggest first) and joined by anyone (JoinGroup: the conversation it is,
    // also as a ConversationUpdate). SetGroupPublic is the owner's (else
    // PermissionDenied); the change reaches every member as a ConversationUpdate
    // with UltraIMConversation::isPublic. A provider without them answers
    // CapabilityMissing.
    virtual void FetchPublicGroups(const std::string& query, UltraIMPublicGroupsCallback onResult) {
        (void)query;
        if (onResult) onResult(Unsupported("public groups"), {});
    }
    virtual void JoinGroup(const std::string& conversationId, UltraIMConversationCallback onResult) {
        (void)conversationId;
        if (onResult) onResult(Unsupported("public groups"), {});
    }
    virtual void SetGroupPublic(const std::string& conversationId, bool isPublic,
                                UltraIMConversationCallback onResult) {
        (void)conversationId; (void)isPublic;
        if (onResult) onResult(Unsupported("public groups"), {});
    }

    // ---- A group's description; members blocked ---------------------------------
    // SetGroupDescription answers the group as it is now (and a
    // ConversationUpdate reaches every member); who may change it is the
    // network's rule (ChatCube: any member of a private group, the owner of a
    // public one). Blocking is the owner's: the member is taken out when in
    // it, and cannot join again or be added by someone else until unblocked;
    // FetchBlockedMembers lists them (contactId, displayName).
    virtual void SetGroupDescription(const std::string& conversationId, const std::string& description,
                                     UltraIMConversationCallback onResult) {
        (void)conversationId; (void)description;
        if (onResult) onResult(Unsupported("group descriptions"), {});
    }
    virtual void BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                                  UltraIMResultCallback onResult) {
        (void)conversationId; (void)memberId;
        if (onResult) onResult(Unsupported("blocking group members"));
    }
    virtual void UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                                    UltraIMResultCallback onResult) {
        (void)conversationId; (void)memberId;
        if (onResult) onResult(Unsupported("blocking group members"));
    }
    virtual void FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) {
        (void)conversationId;
        if (onResult) onResult(Unsupported("blocking group members"), {});
    }

    // ---- Contact requests; people blocked -----------------------------------------
    // True when whoever is not a contact waits to be let in: their
    // conversation (or the group they put the owner in) is a request
    // (UltraIMConversation::isRequest) until AcceptRequest, and nothing of the
    // owner's - a receipt, a picture, an address - goes there. Someone blocked
    // reaches the owner no more, and is not told; their conversation is gone.
    virtual bool HasContactRequests() const { return false; }
    virtual void AcceptRequest(const std::string& conversationId, UltraIMResultCallback onResult) {
        (void)conversationId;
        if (onResult) onResult(Unsupported("contact requests"));
    }
    virtual void BlockContact(const std::string& contactId, UltraIMResultCallback onResult) {
        (void)contactId;
        if (onResult) onResult(Unsupported("blocking people"));
    }
    virtual void UnblockContact(const std::string& contactId, UltraIMResultCallback onResult) {
        (void)contactId;
        if (onResult) onResult(Unsupported("blocking people"));
    }
    virtual void FetchBlockedContacts(UltraIMContactsCallback onResult) {
        if (onResult) onResult(Unsupported("blocking people"), {});
    }

    // ---- The security code --------------------------------------------------------
    // FetchSecurityCode answers what the owner and one person compare to know
    // that they have each other's key (UltraIMSecurityCode); CapabilityMissing
    // from a network that has none, or does not tell. SetContactVerified keeps
    // on this device that they matched, or takes it back; the conversation
    // follows (UltraIMConversation::isVerified, ConversationUpdate).
    virtual void FetchSecurityCode(const std::string& contactId, UltraIMSecurityCodeCallback onResult) {
        (void)contactId;
        if (onResult) onResult(Unsupported("security codes"), {});
    }
    virtual void SetContactVerified(const std::string& contactId, bool verified, UltraIMResultCallback onResult) {
        (void)contactId; (void)verified;
        if (onResult) onResult(Unsupported("security codes"));
    }

protected:
    static UltraIMResult Unsupported(const std::string& what) {
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This provider does not support " + what);
    }
};

// ============================================================================
// MODULE (DSO) HOST CONTRACT
// A provider module exports two functions:
//
//     ULTRAIM_DEFINE_PLUGIN_ABI_VERSION()     // UltraIM_PluginAbiVersion: the version it was built for
//     extern "C" ULTRAIM_PLUGIN_EXPORT void UltraIM_PluginInit(const UltraIMPluginHost* host);
//
// and, when host->abiVersion is the version it was built for, calls
// host->RegisterProvider for each provider it carries. Modules link the
// shared UltraCanvas core like any other library.
//
// The version covers the whole binary contract between the host and a
// module: this table, the IUltraIMProviderPlugin interface above (its
// virtual functions and their order) and every type that crosses it - all
// of UltraIMTypes.h. A module built against another version would call
// past the end of a vtable or read a struct laid out differently, so both
// sides refuse a mismatch: the host reads UltraIM_PluginAbiVersion before
// it calls anything and skips a module that answers another version, or
// has no answer (one built before version 2); the module checks the host's
// in UltraIM_PluginInit. Bump the version with any change to those - a new
// virtual, a new member of a struct, a reordered enum.
// scripts/check_plugin_abi.py fails CI when they change and the version
// does not (scripts/plugin_abi.txt records the version and a fingerprint).
//
// Version 1: the first modules. Version 2 (2026-11): the account profile and
// sign-in protection, UltraIMCredentials::email - and the version check.
// Version 3 (2026-11): the profile's verified flags and recovery state,
// confirming the e-mail and phone, account recovery by an e-mailed link.
// Version 4 (2026-11): SearchMessages and its types.
// Version 5 (2026-11): DeleteMessage's scope, GetDeleteChoices.
// Version 6 (2026-11): a group renamed, members added and removed, a
// conversation left; UltraIMConversation::ownerId and memberNames.
// Version 7 (2026-11): UltraIMConversation::memberCount.
// Version 8 (2026-11): UltraIMSendOptions::durationSeconds (a recording's length).
// Version 9 (2026-11): TransferProgress events (transferredBytes, totalBytes, isUpload);
// UltraIMSearchKind::Audio.
// Version 10 (2026-11): UltraIMAuthStep::Browser (a sign-in page to open).
// Version 11 (2026-11): public groups (FetchPublicGroups, JoinGroup,
// SetGroupPublic, UltraIMConversation::isPublic, UltraIMPublicGroup).
// Version 12 (2026-11): a group's description (SetGroupDescription,
// UltraIMConversation::description, UltraIMPublicGroup::description);
// blocking members (BlockGroupMember, UnblockGroupMember, FetchBlockedMembers).
// Version 13 (2026-11): the owner's profile picture (UltraIMAccountProfile::
// picturePath, pictureSupported, pictureChanged).
// Version 14 (2026-12): how a picture may be treated on its way
// (UltraIMSendOptions::picture, UltraIMPictureHandling).
// Version 15 (2026-12): reacting to a message (SetReaction,
// FetchReactionChoices, UltraIMMessage::ownReactions).
// Version 16 (2026-12): when someone was last online (lastSeenMs on
// UltraIMContact, UltraIMConversation and UltraIMEvent) and whether others
// are told the owner's (SetLastSeenShared, UltraIMAccountProfile::
// lastSeenSupported, lastSeenShared).
// Version 17 (2026-12): contact requests and blocked people
// (HasContactRequests, AcceptRequest, BlockContact, UnblockContact,
// FetchBlockedContacts, UltraIMConversation::isRequest,
// UltraIMProviderInfo::contactRequests); UltraIMNotice on UltraIMMessage.
// Version 18 (2026-12): reporting to the network's moderators (CanReport,
// Report, UltraIMReportState, UltraIMProviderInfo::reporting); sharing the
// screen in a call (CanShareScreen, SetCallScreenShare, SendCallScreenFrame,
// UltraIMEvent::isScreenShare).
// Version 19 (2026-12): the security code (FetchSecurityCode,
// SetContactVerified, UltraIMSecurityCode, UltraIMConversation::isVerified).
// Version 20 (2026-12): an account on several devices (HasDeviceLinking,
// FetchDevices, RenameDevice, StartDeviceLink, JoinDeviceLink,
// ConfirmDeviceLink, CancelDeviceLink, GetDeviceLink; UltraIMDevice,
// UltraIMDeviceLink, UltraIMDeviceLinkRequest; the DeviceLinkChange and
// DevicesChange events, UltraIMEvent::deviceLink; the notices about a
// contact's devices; UltraIMProviderInfo::deviceLinking).
// Version 21 (2026-12): a device removed, signed out or logged out, and the
// spare key (GetDeviceSafety, RemoveDevice, LeaveDevice, LogOutDevice,
// LetDeviceBackIn, AskBackIn, MakeSpareKey, GiveSpareKey, BecomeMainDevice,
// DeleteSpareKey; UltraIMDeviceSafety; UltraIMDevice::isLoggedOut,
// loggedOutMs, keepsSpareKey; the AccountGone event).
// Version 22 (2026-12): a logout confirmed by an authenticator's code
// (LogOutDevice and AskBackIn take the code; StartLogOutCodeSetup,
// FinishLogOutCodeSetup, RemoveLogOutCode; UltraIMDeviceSafety::
// logOutByCode, canSetLogOutCode).
// Version 23 (2026-12): the history from another device of the account
// (RequestHistory, GetHistoryState; UltraIMHistoryScope, UltraIMHistoryState;
// the HistoryChange event).
// Version 24 (2026-12): a storage of the application's for large files
// (IUltraIMFileStore, UltraIM_GetFileStore).
// Version 25 (2026-12): UltraIMAccountProfile::emailLinkFailed and
// phoneCodeFailed, the ProfileChange event.
// Version 26 (2026-12): a device that has the account and is not on its list
// of devices (UltraIMDeviceSafety::isNotListedHere); recovery and the device
// link are taken there too, the recovery also with recovery off
// (UltraIMRecoveryChallenge::linkSent).
// Version 27 (2026-12): changing a message while it is still being sent
// (GetEditSupport, UltraIMEditSupport, the MessageEditFailed event).
// Version 28 (2026-12): the service's terms accepted, the account deleted
// (AcceptTerms, CanDeleteAccount, DeleteAccount; UltraIMAccountProfile::
// acceptedTerms, UltraIMProviderInfo::accountDeletion,
// UltraIMDeviceSafety::isDeletedAtService).
// Version 29 (2026-12): a phone number confirmed only with a paid plan
// (ShowPlanPass; UltraIMAccountProfile::paidPlan, paidUntil), an account back
// by a link texted to it (UltraIMRecoveryChallenge::byPhone, waitSeconds;
// GetPendingRecovery), which its owner can stop (StopRecovery;
// phoneRecoveryAvailable, recoveryWaitingUntil).
// Version 30 (2026-12): a recovery given up by the computer that asked for it
// (CancelRecovery).
// Version 31 (2026-12): an account that cannot chat before its e-mail address
// is confirmed (UltraIMAccountProfile::waitsForEmail).
// Version 32 (2026-12): the history given later than at linking is the
// owner's to allow (AnswerHistoryAsk; UltraIMHistoryAsk, UltraIMHistoryState::
// awaitsApproval, refused, approvalDeviceId, asks).
// ============================================================================

constexpr int ULTRAIM_PLUGIN_HOST_ABI_VERSION = 32;

struct UltraIMPluginHost {
    int abiVersion;
    void (*RegisterProvider)(std::shared_ptr<IUltraIMProviderPlugin> provider);
};

using UltraIM_PluginInitFn = void (*)(const UltraIMPluginHost* host);
using UltraIM_PluginAbiVersionFn = int (*)();

#if defined(_WIN32)
#define ULTRAIM_PLUGIN_EXPORT __declspec(dllexport)
#else
#define ULTRAIM_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

// The version a module was built for, which the host reads before it calls
// anything else in it. One line in every provider module, at file scope.
#define ULTRAIM_DEFINE_PLUGIN_ABI_VERSION() \
    extern "C" ULTRAIM_PLUGIN_EXPORT int UltraIM_PluginAbiVersion() { return ULTRAIM_PLUGIN_HOST_ABI_VERSION; }
