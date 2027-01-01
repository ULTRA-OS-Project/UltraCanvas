// include/UltraIM/UltraIMCore.h
// UltraIM - the public instant-messaging API (UltraIM_* functions)
// Version: 0.1.27 - UltraIM_AnswerHistoryAsk
// Version: 0.1.26 - UltraIM_CancelRecovery: a recovery given up by the computer that asked for it
// Version: 0.1.25 - UltraIM_ShowPlanPass, UltraIM_StopRecovery, UltraIM_GetPendingRecovery: a phone number is
//                   confirmed only with a paid plan, and an account comes back by a link texted to it
// Version: 0.1.24 - UltraIM_AcceptTerms, UltraIM_DeleteAccount
// Version: 0.1.23 - UltraIM_EditMessage takes a message that is still being sent; UltraIM_CanEditMessage,
//                   UltraIM_AnnounceMessage; for providers: UltraIM_WordsToSend
// Version: 0.1.22 - UltraIM_SetFileStore, UltraIM_GetFileStore: a storage for files too large for a network's own way
// Version: 0.1.13 - the history from another device of the account: UltraIM_RequestHistory, _GetHistoryState
// Version: 0.1.12 - a logout confirmed by an authenticator's code: UltraIM_LogOutDevice and _AskBackIn take the
//                   code; UltraIM_StartLogOutCodeSetup, _FinishLogOutCodeSetup, _RemoveLogOutCode
// Version: 0.1.10 - a device removed, signed out or logged out, and the spare key: UltraIM_GetDeviceSafety,
//                   _RemoveDevice, _LeaveDevice, _LogOutDevice, _LetDeviceBackIn, _AskBackIn, _MakeSpareKey,
//                   _GiveSpareKey, _BecomeMainDevice, _DeleteSpareKey
// Version: 0.1.9 - an account on several devices: UltraIM_FetchDevices, _RenameDevice, _StartDeviceLink,
//                  _JoinDeviceLink, _ConfirmDeviceLink, _CancelDeviceLink, _GetDeviceLink
// Version: 0.1.21 - UltraIM_FetchSecurityCode, UltraIM_SetContactVerified
// Version: 0.1.20 - UltraIM_CanShareScreen, _SetCallScreenShare, _SendCallScreenFrame: the screen in a call
// Version: 0.1.19 - UltraIM_Report: a chat or its messages reported to the network's moderators, in steps
// Version: 0.1.18 - UltraIM_AcceptRequest, _BlockContact, _UnblockContact, _FetchBlockedContacts
// Version: 0.1.17 - UltraIM_SetLastSeenShared: whether others see when the owner was last online
// Version: 0.1.16 - UltraIM_SetReaction, UltraIM_FetchReactionChoices: reacting to a message
// Version: 0.1.15 - UltraIM_HasProvider: whether a provider is registered, asking it nothing
// Version: 0.1.14 - providers on demand: UltraIM_ListProviderModules, _LoadProvider, _GetUsedProviders,
//                   _LoadUsedProviders
// Version: 0.1.13 - UltraIM_SetGroupDescription, _BlockGroupMember, _UnblockGroupMember, _FetchBlockedMembers
// Version: 0.1.12 - UltraIM_FetchPublicGroups, _JoinGroup, _SetGroupPublic: public groups
// Version: 0.1.11 - UltraIM_RenameGroup, _AddGroupMembers, _RemoveGroupMember, _LeaveConversation
// Version: 0.1.10 - UltraIM_DeleteMessage takes a scope; UltraIM_GetDeleteChoices
// Version: 0.1.9 - UltraIM_SearchMessages; for providers and lists: UltraIM_MessageMatchesSearch,
//                  UltraIM_ExtractLinks, UltraIM_FoldCase, UltraIM_SearchByFetching
// Version: 0.1.8 - account recovery by an e-mailed link: UltraIM_FinishRecovery asks whether it was approved
// Version: 0.1.7 - UltraIM_VerifyContact, _ResendContactCode, _SetRecoveryEnabled, _StartRecovery, _FinishRecovery
// Version: 0.1.6 - the account's profile (UltraIM_FetchAccountProfile, UltraIM_UpdateAccountProfile) and its
//                  sign-in protection (UltraIM_GetSignInProtection, _StartAuthenticatorSetup, _SetSignInProtection)
// Version: 0.1.5 - UltraIM_SetPreviewMaker, UltraIM_MakePreview
// Version: 0.1.4 - UltraIM_SendVideo, UltraIM_DownloadAttachment
// Version: 0.1.3 - a sign-in by a QR code (credentials.loginType QRCode, UltraIMAuthStep::OtherDevice)
// Version: 0.1.2 - UltraIM_ResendAuthCode
// Version: 0.1.1 - UltraIM_FetchSharedCredentials
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraIMPlugins.h"
#include "UltraIMTypes.h"

#include <memory>
#include <string>
#include <vector>

// Threading: every callback and every event below is delivered through the
// dispatcher installed with UltraIM_SetEventDispatcher. An application with
// a UI installs one that posts to its UI thread; without one, callbacks run
// on whatever thread the provider finished on. All functions may be called
// from any thread.

// ---- Lifecycle ---------------------------------------------------------------
UltraIMResult UltraIM_Initialize(const UltraIMConfig& config = UltraIMConfig());
// Signs every provider out, shuts them down and drops all subscriptions.
void          UltraIM_Shutdown();
bool          UltraIM_IsInitialized();
const UltraIMConfig& UltraIM_GetConfig();

// ---- Providers ---------------------------------------------------------------
// A provider compiled into the application (or a test double).
UltraIMResult UltraIM_RegisterProvider(std::shared_ptr<IUltraIMProviderPlugin> provider);
UltraIMResult UltraIM_UnregisterProvider(const std::string& providerId);
// Loads every provider module in config.pluginDirectory that is not loaded
// yet. Returns how many providers were added.
int           UltraIM_RefreshProviders();
// Providers on demand. A module is "ultraim_<id>" (.so / .dll / .dylib) in
// config.pluginDirectory; nothing has to be loaded to know it is there:
// the ids of the modules there, loaded or not, sorted.
std::vector<std::string> UltraIM_ListProviderModules();
// Loads the module of providerId unless that provider is registered already.
// ProviderNotFound when there is no such module (or it registered nothing).
UltraIMResult UltraIM_LoadProvider(const std::string& providerId);
// The networks in use: <config.dataDirectory>/ultraim-providers.txt, one
// provider id a line. A provider is added when it connects
// (ConnectionStateChange to Connected) and taken out by UltraIM_SignOut.
std::vector<std::string> UltraIM_GetUsedProviders();
// Loads the providers in use - at start, so that those with a sign-in kept
// sign in again, while the others' modules stay unloaded until asked for.
// With no list yet: on a first start (the data folder empty when UltraIM was
// initialized) the list begins empty; in a data folder used before (an
// application that loaded every module until now) every module is loaded
// once and those with a sign-in kept are written down as the ones in use, so
// an update signs no one out. Returns how many providers were added.
int           UltraIM_LoadUsedProviders();
std::vector<UltraIMProviderInfo> UltraIM_ListProviders();
// Describes the provider - and so asks it everything, its kept sign-in
// (hasStoredSession) too, which a provider reads from its vault: slow enough
// to be felt when it is done for every network at a click.
bool          UltraIM_GetProviderInfo(const std::string& providerId, UltraIMProviderInfo& outInfo);
// Whether providerId is registered (compiled in, or its module loaded),
// asking the provider nothing. With UltraIM_GetConnectionState, what a menu
// of networks needs, at once.
bool          UltraIM_HasProvider(const std::string& providerId);

// ---- Events ------------------------------------------------------------------
void UltraIM_SetEventDispatcher(UltraIMDispatcher dispatcher);
UltraIMSubscriptionId UltraIM_Subscribe(UltraIMEventCallback onEvent);
void UltraIM_Unsubscribe(UltraIMSubscriptionId subscriptionId);

// ---- Sessions ----------------------------------------------------------------
// A sign-in in steps answers NeedsInput while it waits for the next one: call
// SignIn again with what UltraIMProviderInfo::authStep asks for (the code, the
// password, ...), the rest of the credentials as before. credentials.loginType
// QRCode asks instead for a link to show as a QR code (authStep OtherDevice,
// the link in authHint, refreshed as AuthStepChange) that a signed-in app
// scans; it can be asked for while a code is awaited too.
void UltraIM_SignIn(const std::string& providerId,
                    const UltraIMCredentials& credentials,
                    UltraIMResultCallback onResult);
// A sign-in waiting for a code (authStep Code): ask for it the other way
// UltraIMProviderInfo::authResendHint names (by SMS, a call); the new hint
// arrives as AuthStepChange. CapabilityMissing when there is no other way.
void UltraIM_ResendAuthCode(const std::string& providerId, UltraIMResultCallback onResult);
void UltraIM_SignOut(const std::string& providerId);
UltraIMConnectionState UltraIM_GetConnectionState(const std::string& providerId);

// ---- Data --------------------------------------------------------------------
// Every connected provider, merged; onResult runs once, after the last one
// answered (a provider that failed contributes nothing and its error is the
// result's message). A PeerToPeer provider keeps its chats on this device:
// they are listed once it is signing in, also while it cannot connect.
void UltraIM_FetchConversations(UltraIMConversationsCallback onResult);
void UltraIM_FetchMessages(const std::string& providerId,
                           const std::string& conversationId,
                           const std::string& beforeMessageId,
                           int limit,
                           UltraIMMessagesCallback onResult);
// ---- Searching the history -----------------------------------------------------
// The messages of providerId matching search - words, or everything of one
// kind (pictures, videos, files, links) - newest first, a page at a time:
// pass the page's nextCursor as search.cursor for the older ones, until it
// comes back empty. CapabilityMissing for a provider without the
// SearchMessages capability, or one asked for every conversation at once
// (search.conversationId "") that can only search one.
//
// Where the answer comes from differs, and so does how words match: ChatCube
// Direct and Matrix match on this device - the words anywhere in the text,
// in any case (UltraIM_MessageMatchesSearch); Telegram asks Telegram, which
// matches whole words as its own apps do.
void UltraIM_SearchMessages(const std::string& providerId, const UltraIMMessageSearch& search,
                            UltraIMSearchCallback onResult);
// Whether a message is one the search is for: its kind, and every word of
// search.text in its text or its attachment's file name (conversationId,
// cursor and limit are not looked at). The one matcher the providers that
// search on the device share, and what a list filters its loaded rows with.
bool UltraIM_MessageMatchesSearch(const UltraIMMessage& message, const UltraIMMessageSearch& search);
// The links in a text, in order: what starts with http:// or https://, or
// with www. at the start of a word, up to the next space, without the
// punctuation a sentence puts after it.
std::vector<std::string> UltraIM_ExtractLinks(const std::string& text);
// UTF-8 text in lower case for comparing: the Latin, Greek and Cyrillic
// letters folded one to one (never by the locale), everything else as it is.
std::string UltraIM_FoldCase(const std::string& text);
// For providers: SearchMessages answered by reading one conversation's
// history through fetchPage (the provider's own FetchMessages), newest page
// first, and keeping what UltraIM_MessageMatchesSearch accepts. Stops when
// the page is full, the history ends, or after about two thousand messages
// (nextCursor then says where to go on). fetchPage must not be called again
// after the provider shut down: the provider's FetchMessages already holds
// to that.
void UltraIM_SearchByFetching(UltraIMFetchPage fetchPage, const UltraIMMessageSearch& search,
                              UltraIMSearchCallback onResult);

void UltraIM_FetchContacts(const std::string& providerId, UltraIMContactsCallback onResult);
// People on the local network who are not contacts yet (NearbyChange: fetch again).
void UltraIM_FetchNearbyContacts(const std::string& providerId, UltraIMContactsCallback onResult);
void UltraIM_AddContact(const std::string& providerId, const std::string& address,
                        UltraIMConversationCallback onResult);
void UltraIM_CreateGroup(const std::string& providerId, const std::string& title,
                         const std::vector<std::string>& memberIds,
                         UltraIMConversationCallback onResult);
// A group after it is made (ManageGroups): its name, members in and out
// (taking someone else out may be for the group's owner alone,
// UltraIMConversation::ownerId). The change also arrives as a
// ConversationUpdate for everyone listening.
void UltraIM_RenameGroup(const std::string& providerId, const std::string& conversationId,
                         const std::string& title, UltraIMConversationCallback onResult);
void UltraIM_AddGroupMembers(const std::string& providerId, const std::string& conversationId,
                             const std::vector<std::string>& memberIds, UltraIMConversationCallback onResult);
void UltraIM_RemoveGroupMember(const std::string& providerId, const std::string& conversationId,
                               const std::string& memberId, UltraIMResultCallback onResult);
// Out of a group, or a 1:1 conversation deleted with its history on this
// device (LeaveConversation); a ConversationRemove follows.
void UltraIM_LeaveConversation(const std::string& providerId, const std::string& conversationId,
                               UltraIMResultCallback onResult);
// Public groups: the directory of groups anyone may join (those whose name
// holds `query`; "" = all, the biggest first), joining one, and its owner
// making a group public or private again. CapabilityMissing from a provider
// without them (ChatCube Direct has them, with relay 1.5 or later).
void UltraIM_FetchPublicGroups(const std::string& providerId, const std::string& query,
                               UltraIMPublicGroupsCallback onResult);
void UltraIM_JoinGroup(const std::string& providerId, const std::string& conversationId,
                       UltraIMConversationCallback onResult);
void UltraIM_SetGroupPublic(const std::string& providerId, const std::string& conversationId, bool isPublic,
                            UltraIMConversationCallback onResult);
// A group's description (UltraIMConversation::description), and its
// owner's blocks: a member blocked is taken out and kept out until unblocked.
void UltraIM_SetGroupDescription(const std::string& providerId, const std::string& conversationId,
                                 const std::string& description, UltraIMConversationCallback onResult);
void UltraIM_BlockGroupMember(const std::string& providerId, const std::string& conversationId,
                              const std::string& memberId, UltraIMResultCallback onResult);
void UltraIM_UnblockGroupMember(const std::string& providerId, const std::string& conversationId,
                                const std::string& memberId, UltraIMResultCallback onResult);
void UltraIM_FetchBlockedMembers(const std::string& providerId, const std::string& conversationId,
                                 UltraIMContactsCallback onResult);
// Contact requests (UltraIMProviderInfo::contactRequests): a conversation with
// isRequest set is opened by accepting it - ConversationUpdate follows - or
// deleted (UltraIM_LeaveConversation). Someone blocked is no contact any
// more, their conversation is deleted and nothing they send arrives; they are
// not told. Unblocked, they may ask again.
void UltraIM_AcceptRequest(const std::string& providerId, const std::string& conversationId,
                           UltraIMResultCallback onResult);
void UltraIM_BlockContact(const std::string& providerId, const std::string& contactId,
                          UltraIMResultCallback onResult);
void UltraIM_UnblockContact(const std::string& providerId, const std::string& contactId,
                            UltraIMResultCallback onResult);
void UltraIM_FetchBlockedContacts(const std::string& providerId, UltraIMContactsCallback onResult);
// The security code of the owner and one person: the same digits on both
// screens when nobody is in between (UltraIMSecurityCode). Compared, that is
// kept on this device with SetContactVerified - and the conversation says so
// (UltraIMConversation::isVerified) - or taken back.
void UltraIM_FetchSecurityCode(const std::string& providerId, const std::string& contactId,
                               UltraIMSecurityCodeCallback onResult);
void UltraIM_SetContactVerified(const std::string& providerId, const std::string& contactId, bool verified,
                                UltraIMResultCallback onResult);

// ---- Sending -----------------------------------------------------------------
// Return at once; the outcome arrives as a MessageDelivered event carrying
// options.clientMessageId. Leave clientMessageId empty and one is generated
// (read it back from the MessageDelivered event).
UltraIMResult UltraIM_SendText(const std::string& providerId, const std::string& conversationId,
                               const std::string& text, const UltraIMSendOptions& options = UltraIMSendOptions());
UltraIMResult UltraIM_SendFile(const std::string& providerId, const std::string& conversationId,
                               const std::string& localPath, const UltraIMSendOptions& options = UltraIMSendOptions());
UltraIMResult UltraIM_SendImage(const std::string& providerId, const std::string& conversationId,
                                const std::string& localPath, const std::string& caption,
                                const UltraIMSendOptions& options = UltraIMSendOptions());
// A video with a caption (the provider's FileTransfer capability covers
// it; a provider without sends it as a file or answers CapabilityMissing).
UltraIMResult UltraIM_SendVideo(const std::string& providerId, const std::string& conversationId,
                                const std::string& localPath, const std::string& caption,
                                const UltraIMSendOptions& options = UltraIMSendOptions());
UltraIMResult UltraIM_SendSticker(const std::string& providerId, const std::string& conversationId,
                                  const std::string& packId, const std::string& stickerId,
                                  const UltraIMSendOptions& options = UltraIMSendOptions());
// A message's attachment fetched to disk - a video, a file, a voice note;
// pictures and preview pictures the provider fetches by itself and reports
// with MessageUpdate. The callback brings the attachment with localPath set,
// and a MessageUpdate with the same follows; one already on disk answers at
// once. NotFound for a message without one.
void          UltraIM_DownloadAttachment(const std::string& providerId, const std::string& conversationId,
                                         const std::string& messageId, UltraIMAttachmentCallback onResult);
UltraIMResult UltraIM_SendVoiceNote(const std::string& providerId, const std::string& conversationId,
                                    const std::string& localPath,
                                    const UltraIMSendOptions& options = UltraIMSendOptions());
// Deletes a message for everyone, or for this account alone; a
// MessageDelete event follows where it is gone. Each messenger has its own
// rules for who may do which and until when: UltraIM_GetDeleteChoices says
// what is possible for one message now (nothing for a provider without the
// DeleteMessage capability), and a delete outside them answers
// PermissionDenied.
UltraIMResult UltraIM_DeleteMessage(const std::string& providerId, const std::string& conversationId,
                                    const std::string& messageId,
                                    UltraIMDeleteScope scope = UltraIMDeleteScope::ForEveryone);
UltraIMDeleteChoices UltraIM_GetDeleteChoices(const std::string& providerId, const std::string& conversationId,
                                              const std::string& messageId);
// Changes the words of one of our own messages: a text, or what stands with a
// picture, a video or a file ("" takes a caption away; a text cannot be
// empty). A message still being sent can be changed as well, by its client id
// (the id to use until the network's own is known): the new words go with it
// where they still can - a big picture's caption, while it is uploading - and
// otherwise follow as an edit the moment it was sent. Ok says the words were
// taken; if they do not get there after all, a MessageEditFailed event says so.
UltraIMResult UltraIM_EditMessage(const std::string& providerId, const std::string& conversationId,
                                  const std::string& messageId, const std::string& newText);
// Whether UltraIM_EditMessage can change this message now: one of our own that
// did not fail, on a network that takes edits (of captions, for a picture).
bool          UltraIM_CanEditMessage(const std::string& providerId, const UltraIMMessage& message);
// A message the application shows already and will hand over in a moment - it
// waits behind others, or its picture is made smaller first. From here on
// UltraIM_EditMessage takes it, and the send call with the same client id
// sends the words as they are by then.
void          UltraIM_AnnounceMessage(const std::string& providerId, const UltraIMMessage& message);
// Reacting to a message (the Reactions capability): this account's emoji
// given, or taken back (chosen false). The network's rules hold - where one
// person has one reaction, a new one takes the place of the last - and a
// MessageUpdate event brings the message's reactions as they are then.
// UltraIM_FetchReactionChoices: what can be given to this message; an
// answer without any means the chat allows none.
void          UltraIM_SetReaction(const std::string& providerId, const std::string& conversationId,
                                  const std::string& messageId, const std::string& emoji, bool chosen,
                                  UltraIMResultCallback onResult = nullptr);
void          UltraIM_FetchReactionChoices(const std::string& providerId, const std::string& conversationId,
                                           const std::string& messageId, UltraIMReactionsCallback onResult);
// Reporting a chat, or the messages named in it, to the network's moderators
// (UltraIMProviderInfo::reporting): first with no option, then again with
// what each answer asks for (UltraIMReportState) until it says Done.
void          UltraIM_Report(const std::string& providerId, const std::string& conversationId,
                             const std::vector<std::string>& messageIds, const std::string& optionId,
                             const std::string& text, UltraIMReportCallback onResult);
UltraIMResult UltraIM_MarkRead(const std::string& providerId, const std::string& conversationId,
                               const std::string& upToMessageId = std::string());
UltraIMResult UltraIM_SetTyping(const std::string& providerId, const std::string& conversationId,
                                bool isTyping);
void          UltraIM_FetchStickerPacks(const std::string& providerId, UltraIMStickerPacksCallback onResult);

// ---- Calls -------------------------------------------------------------------
bool          UltraIM_CanCall(const std::string& providerId, const std::string& conversationId, bool video);
UltraIMResult UltraIM_StartCall(const std::string& providerId, const std::string& conversationId,
                                bool video, std::string& outCallId);
UltraIMResult UltraIM_AcceptCall(const std::string& providerId, const std::string& callId, bool video);
// Ends a call in any state: hangs up, cancels an outgoing call, declines an
// incoming one.
UltraIMResult UltraIM_EndCall(const std::string& providerId, const std::string& callId);
// A muted call sends no audio; the other side hears silence.
UltraIMResult UltraIM_SetCallMuted(const std::string& providerId, const std::string& callId, bool muted);
// Video calls: the camera on or off, and where the pictures go (see
// UltraIMVideoFrameCallback for the thread they arrive on).
UltraIMResult UltraIM_SetCallCamera(const std::string& providerId, const std::string& callId, bool on);
UltraIMResult UltraIM_SetCallVideoSinks(const std::string& providerId, const std::string& callId,
                                        UltraIMVideoFrameCallback remote, UltraIMVideoFrameCallback local);
// Sharing the screen in a call: whether this call can carry it, on and off
// (width x height: the area shared), and its pictures, handed over from a
// capture thread (RGBA, rows top first, width * 4 bytes per row). The other
// side gets CallMediaChange with isScreenShare. See IUltraIMProviderPlugin.
bool          UltraIM_CanShareScreen(const std::string& providerId, const std::string& callId);
UltraIMResult UltraIM_SetCallScreenShare(const std::string& providerId, const std::string& callId, bool on,
                                         int width, int height);
UltraIMResult UltraIM_SendCallScreenFrame(const std::string& providerId, const std::string& callId,
                                          const uint8_t* rgba, int width, int height);

// ---- End-to-end encryption keys ------------------------------------------------
// A passphrase-protected export of the keys to the provider's encrypted
// conversations (Matrix: the format Element and other clients read), and an
// import of one; a provider without encryption answers CapabilityMissing.
// Write the export with UltraCanvasFileLoader like any file the user saves.
void UltraIM_ExportEncryptionKeys(const std::string& providerId, const std::string& passphrase,
                                  UltraIMKeyExportCallback onResult);
void UltraIM_ImportEncryptionKeys(const std::string& providerId, const std::string& data,
                                  const std::string& passphrase, UltraIMKeyImportCallback onResult);

// ---- Credentials one provider's service keeps for another ---------------------
// What providerId's service (ChatCube Direct: the relay) keeps for
// forProviderId's sign-in - "telegram": the application's API ID and hash
// (credentials.apiId / apiHash) - to pass to UltraIM_SignIn(forProviderId,
// ...). NotFound when the service keeps none, CapabilityMissing when the
// provider has no such service; providerId must be signed in.
void UltraIM_FetchSharedCredentials(const std::string& providerId, const std::string& forProviderId,
                                    UltraIMSharedCredentialsCallback onResult);

// ---- The account's own profile ----------------------------------------------------
// Name, e-mail address and phone number of providerId's signed-in account
// (UltraIMAccountProfile). The name goes to the contacts; the e-mail and the
// phone number to the provider's service, for the owner alone (recovering
// the account). CapabilityMissing for a provider without one.
void UltraIM_FetchAccountProfile(const std::string& providerId, UltraIMAccountProfileCallback onResult);
void UltraIM_UpdateAccountProfile(const std::string& providerId, const UltraIMAccountProfile& profile,
                                  UltraIMResultCallback onResult);

// ---- How signing in on this device is protected -------------------------------------
// The protection now (DeviceKey for a provider without the capability).
UltraIMSignInProtection UltraIM_GetSignInProtection(const std::string& providerId);
// A new authenticator secret as an otpauth:// link, to show as a QR code
// for UltraAuthenticator (or any authenticator app) to scan.
UltraIMResult UltraIM_StartAuthenticatorSetup(const std::string& providerId, std::string& outOtpAuthUri);
// The protection changed: proven with the current password and code, the
// new password set, a new authenticator proven with its first code. AuthFailed
// when a current factor is wrong, InvalidArgument when something the new one
// needs is missing.
void UltraIM_SetSignInProtection(const std::string& providerId, const UltraIMProtectionChange& change,
                                 UltraIMResultCallback onResult);

// ---- Confirming the e-mail and phone; account recovery ---------------------------
// A changed e-mail address gets a link from the service that confirms it
// when opened; a changed phone number gets a code (emailVerified /
// phoneVerified in the profile say when): UltraIM_VerifyContact sends the
// phone's code back, UltraIM_ResendContactCode asks for a new link or code.
// One that could not be sent is said at once: ResendContactCode fails, and
// after a changed address or number the profile's emailLinkFailed or
// phoneCodeFailed is set (a ProfileChange event says so).
// UltraIM_SetRecoveryEnabled turns recovery on - the address confirmed - or
// off. On a computer without the account, UltraIM_StartRecovery(provider,
// server, the e-mail address) has a link e-mailed to it; UltraIM_FinishRecovery
// then asks whether the owner opened it and said yes - NeedsInput while not
// yet (ask again in a few seconds), Ok once the account is on this computer,
// AuthFailed when the recovery expired - and UltraIM_SignIn signs in with
// what it stored. The challenge looks the same for an address the service
// does not know; such a recovery simply never gets approved.
// A device that has the account and is none of its devices - the main one is
// another (UltraIMDeviceSafety::isNotListedHere) - recovers that account the
// same way: it keeps what it has, and is the main device once signed in. It
// shows the service that it has the account, so this does not need recovery
// turned on - the challenge says that the link was sent (linkSent) - and is
// told why when it cannot be: no confirmed address, or not that one, or an
// e-mail that could not be sent (PluginError).
void UltraIM_VerifyContact(const std::string& providerId, UltraIMContactChannel channel, const std::string& code,
                           UltraIMResultCallback onResult);
void UltraIM_ResendContactCode(const std::string& providerId, UltraIMContactChannel channel,
                               UltraIMResultCallback onResult);
void UltraIM_SetRecoveryEnabled(const std::string& providerId, bool enabled, UltraIMResultCallback onResult);
void UltraIM_StartRecovery(const std::string& providerId, const std::string& server, const std::string& address,
                           UltraIMRecoveryChallengeCallback onResult);
void UltraIM_FinishRecovery(const std::string& providerId, const UltraIMRecoveryAnswer& answer,
                            UltraIMResultCallback onResult);
// What an SMS costs. A service texts the phone's code only for an account
// whose owner pays for a plan (the profile's paidPlan, paidUntil): the
// application gets a pass from where the plan is paid (ChatCube: the owner's
// ULTRA OS account) and UltraIM_ShowPlanPass hands it over - Ok once the
// service took it, PermissionDenied for a pass it does not take or a plan
// that has ended, CapabilityMissing for a service that checks none.
// UltraIM_StartRecovery takes the account's confirmed phone number in place
// of the address (the challenge says byPhone, and after how many seconds the
// account is handed over once the texted link was confirmed);
// UltraIM_FinishRecovery says NeedsInput until then, across restarts, and
// UltraIM_GetPendingRecovery what the provider kept of it - false for none.
// On every device signed in to the account the profile says that such a
// recovery waits (recoveryWaitingUntil), and UltraIM_StopRecovery stops it.
// UltraIM_CancelRecovery is for the computer that asked: it gives up what it
// asked for (by address or number), and the account does not come to it.
void UltraIM_ShowPlanPass(const std::string& providerId, const std::string& pass, UltraIMResultCallback onResult);
void UltraIM_StopRecovery(const std::string& providerId, UltraIMResultCallback onResult);
bool UltraIM_GetPendingRecovery(const std::string& providerId, UltraIMPendingRecovery& outRecovery);
void UltraIM_CancelRecovery(const std::string& providerId);

// ---- The account's devices ----------------------------------------------------
// For a provider whose UltraIMProviderInfo::deviceLinking is set (ChatCube
// Direct). UltraIM_FetchDevices lists the devices the account is on - the
// main one first; UltraIM_RenameDevice says what the owner calls one.
//
// A device is linked in a pairing (UltraIMDeviceLink says the steps):
// UltraIM_StartDeviceLink on the new device, which has no account yet -
// `server` as for UltraIM_SignIn, `deviceName` what the owner may call it -
// answers its pairing code and what its QR code says; UltraIM_JoinDeviceLink
// on the account's main device takes that code (typed, or the QR code's
// text), and first the password and code that protect sign-in, where there
// are any (NeedsInput says which is missing, AuthFailed that one is wrong).
// From then on each step is a DeviceLinkChange event - UltraIM_GetDeviceLink
// says where the pairing stands - and UltraIM_ConfirmDeviceLink is the
// owner's answer where a step asks (Compare, Approve); false, like
// UltraIM_CancelDeviceLink, ends the pairing. When the new device's pairing
// is Done the account is on it, and UltraIM_SignIn signs in. (The new device
// has no account yet - or this one, and is not listed: isNotListedHere. It
// keeps its chats.) A DevicesChange
// event says that the list changed - with the id of a device that was just
// linked, so that the owner is told on every device.
void UltraIM_FetchDevices(const std::string& providerId, UltraIMDevicesCallback onResult);
void UltraIM_RenameDevice(const std::string& providerId, const std::string& deviceId, const std::string& name,
                          UltraIMResultCallback onResult);
void UltraIM_StartDeviceLink(const std::string& providerId, const std::string& server, const std::string& deviceName,
                             UltraIMDeviceLinkCallback onResult);
void UltraIM_JoinDeviceLink(const std::string& providerId, const UltraIMDeviceLinkRequest& request,
                            UltraIMDeviceLinkCallback onResult);
void UltraIM_ConfirmDeviceLink(const std::string& providerId, bool confirmed, UltraIMResultCallback onResult);
void UltraIM_CancelDeviceLink(const std::string& providerId);
UltraIMDeviceLink UltraIM_GetDeviceLink(const std::string& providerId);

// Taking a device out. UltraIM_GetDeviceSafety says what this device can do.
//   UltraIM_RemoveDevice     on the main device: the device is off the
//                            account's list - it is sent nothing more, and
//                            is told so when it next connects. With
//                            `eraseHistory` it then deletes its chats (a
//                            device in somebody else's hands will not: what
//                            was on it stays readable to them; nothing
//                            written afterwards is).
//   UltraIM_LeaveDevice      on a linked device: it signs itself out of the
//                            account, and the account is on it no more (an
//                            AccountGone event). `eraseHistory` deletes the
//                            chats kept there.
//   UltraIM_LogOutDevice     on any device, about another one - the main
//                            device included: the service lets that device
//                            in no more, at once. Removing needs the main
//                            device, which may be at home, or be the one
//                            that was stolen. The owner confirms it - by a
//                            link e-mailed to the account's address
//                            (UltraIMDeviceSafety::logOutAddress); Ok says
//                            the link was sent, and nothing is logged out
//                            before it is used. A DevicesChange event follows.
//                            PluginError says it could not be sent.
//                            An owner who set up an authenticator for it
//                            (UltraIMDeviceSafety::logOutByCode) confirms it
//                            with `code`, what the authenticator shows now:
//                            Ok then says the device is logged out. NeedsInput
//                            asks for the code; AuthFailed says it was wrong.
//   UltraIM_LetDeviceBackIn  on the main device: undoes a logout.
//   UltraIM_AskBackIn        on a main device that was itself logged out
//                            (UltraIMDeviceSafety::isLoggedOutHere) - by
//                            mistake, say: nobody is there to let it back
//                            in, so it asks, and the owner confirms it as
//                            they confirmed the logout. Ok says the link
//                            was sent; the device is connected again by
//                            itself once they did. With `code` (logOutByCode)
//                            it is let back in at once.
//   UltraIM_StartLogOutCodeSetup  on the main device: a logout is to be
//                            confirmed by an authenticator's code from now
//                            on, not by the e-mailed link - for an owner
//                            whose mailbox is open on the very devices that
//                            may be stolen. Answers the otpauth:// link to
//                            show as a QR code; nothing changes before
//   UltraIM_FinishLogOutCodeSetup  is given the first code the authenticator
//                            shows for it. The service keeps the
//                            authenticator's key to check the codes with.
//   UltraIM_RemoveLogOutCode on the main device: the e-mailed link again.
// What makes a logout final is the list: the main device removes the device,
// or - when it was the main device - another becomes the main one.
UltraIMDeviceSafety UltraIM_GetDeviceSafety(const std::string& providerId);
void UltraIM_RemoveDevice(const std::string& providerId, const std::string& deviceId, bool eraseHistory,
                          UltraIMResultCallback onResult);
void UltraIM_LeaveDevice(const std::string& providerId, bool eraseHistory, UltraIMResultCallback onResult);
void UltraIM_LogOutDevice(const std::string& providerId, const std::string& deviceId, const std::string& code,
                          UltraIMResultCallback onResult);
void UltraIM_LetDeviceBackIn(const std::string& providerId, const std::string& deviceId,
                             UltraIMResultCallback onResult);
void UltraIM_AskBackIn(const std::string& providerId, const std::string& code, UltraIMResultCallback onResult);
UltraIMResult UltraIM_StartLogOutCodeSetup(const std::string& providerId, std::string& outOtpAuthUri);
void UltraIM_FinishLogOutCodeSetup(const std::string& providerId, const std::string& code,
                                   UltraIMResultCallback onResult);
void UltraIM_RemoveLogOutCode(const std::string& providerId, UltraIMResultCallback onResult);

// The terms of the provider's service. UltraIM_AcceptTerms keeps which
// version the owner accepted ("1.0"): asked before the account is made, the
// provider remembers it and tells the service at its first sign-in. The
// version accepted last - on this device or another of the account - is
// UltraIMAccountProfile::acceptedTerms; one that is older never replaces it.
void UltraIM_AcceptTerms(const std::string& providerId, const std::string& version, UltraIMResultCallback onResult);

// Deletes the account, for good (UltraIMProviderInfo::accountDeletion): at
// the service, with everything kept there about it, and on this device with
// the chats - an AccountGone event follows; the account's other devices learn
// of it from the service and do the same. On the account's main device alone
// (PermissionDenied elsewhere). For an owner whose authenticator confirms
// such things (UltraIMDeviceSafety::logOutByCode) with its `code`: NeedsInput
// asks for it, AuthFailed says it was wrong. NotConnected: the service could
// not be reached, and nothing was deleted. CapabilityMissing: a service that
// cannot do it.
void UltraIM_DeleteAccount(const std::string& providerId, const std::string& code, UltraIMResultCallback onResult);

// The history from another device of the account (UltraIMTypes.h:
// UltraIMHistoryScope, UltraIMHistoryState). UltraIM_RequestHistory, on a
// device of an account that is on others too - a device that was just
// linked, above all: the messages from before are brought from one of the
// other devices, the newest first, chat by chat. It goes on by itself -
// across restarts, and whenever such a device can be reached - until all
// that was asked for is here; HistoryChange events tell of it. Asking for
// Everything after Recent brings the rest; Nothing calls it off (what is here
// stays). Ok says it was begun, not that anything has arrived.
void UltraIM_RequestHistory(const std::string& providerId, UltraIMHistoryScope scope, UltraIMResultCallback onResult);
UltraIMHistoryState UltraIM_GetHistoryState(const std::string& providerId);
// On a device that has the messages: the owner's answer to another of the
// account's devices that asks for those from before it was linked and
// waits (UltraIMHistoryState::asks). Allowed, it is given them - as far back
// as it asked, from now on without a question; refused, it is told so and
// asks no more. NotFound: that device does not ask.
void UltraIM_AnswerHistoryAsk(const std::string& providerId, const std::string& deviceId, bool allow,
                              UltraIMResultCallback onResult);

// The spare key: so that a lost main device does not cost the account, one
// linked device keeps a copy of the account's key that only a passphrase
// opens. The passphrase is six random words the provider draws - it takes
// none of the owner's making, because whoever holds that device can try
// passphrases against the copy for as long as they like.
//   UltraIM_MakeSpareKey      on the main device, for the linked device
//                             `deviceId`: answers the words, to show once
//                             and have written down. Nothing is made yet.
//   UltraIM_GiveSpareKey      the words typed back: the copy is made and
//                             sent to that device. AuthFailed when they are
//                             not the words shown (the message says which
//                             word is none of the list's). A DevicesChange
//                             event when the device has it - or has not
//                             taken it (errorText): a device that keeps one
//                             already replaces it only when its owner
//                             deleted the old one there.
//   UltraIM_BecomeMainDevice  on the device that keeps it
//                             (UltraIMDeviceSafety::keepsSpareKey): opens
//                             the copy with the passphrase and makes this
//                             device the account's main one. The device that
//                             was main is out. AuthFailed for a passphrase
//                             that does not open it.
//   UltraIM_DeleteSpareKey    on the device that keeps it: forgets the copy.
void UltraIM_MakeSpareKey(const std::string& providerId, const std::string& deviceId,
                          UltraIMSpareKeyCallback onResult);
void UltraIM_GiveSpareKey(const std::string& providerId, const std::string& typedPassphrase,
                          UltraIMResultCallback onResult);
void UltraIM_BecomeMainDevice(const std::string& providerId, const std::string& passphrase,
                              UltraIMResultCallback onResult);
void UltraIM_DeleteSpareKey(const std::string& providerId, UltraIMResultCallback onResult);

// ---- When the owner was last online ----------------------------------------------
// Whether the account's service tells others when the owner was last online
// (their UltraIMContact::lastSeenMs of the owner). Ok only once the service
// has said that it does as asked: turned off, it forgets the time it kept
// and keeps none. CapabilityMissing where the service has no such switch
// (UltraIMAccountProfile::lastSeenSupported). Being online is not hidden.
void UltraIM_SetLastSeenShared(const std::string& providerId, bool shared, UltraIMResultCallback onResult);

// ---- Preview pictures -----------------------------------------------------------
// The application's way of making a preview picture (UltraIMPreviewMaker):
// installed once, with its image and video libraries, before anything is
// sent. Without one, files go without a preview.
void          UltraIM_SetPreviewMaker(UltraIMPreviewMaker maker);
// For providers: a JPEG preview of the file, its longer side at most maxSide,
// written under the cache directory ("" when no maker is installed or the
// file cannot be read); its size in outWidth / outHeight.
std::string   UltraIM_MakePreview(const std::string& path, const std::string& mimeType, int maxSide,
                                  int& outWidth, int& outHeight);

// ---- Words changed while a message is on its way ---------------------------------
// For providers (UltraIMEditSupport::lateWords): the words to send with the
// message `clientMessageId` now - `words` as SendX was given them, or what the
// user made of them since. Called once, when the file is up and the message
// itself goes out next; an edit made after that follows as an edit.
std::string   UltraIM_WordsToSend(const std::string& providerId, const std::string& clientMessageId,
                                  const std::string& words);

// ---- A storage for large files -----------------------------------------------------
// The application's (IUltraIMFileStore); null: none, and a provider sends
// what goes its own way. Installed before UltraIM_Initialize, so that a
// transfer the last run did not finish goes on; it stays until another one is
// installed, and is asked from the providers' threads.
void          UltraIM_SetFileStore(std::shared_ptr<IUltraIMFileStore> store);
std::shared_ptr<IUltraIMFileStore> UltraIM_GetFileStore();

// ---- Helpers -----------------------------------------------------------------
// A fresh client message id (a UUID v4).
std::string   UltraIM_NewClientMessageId();
