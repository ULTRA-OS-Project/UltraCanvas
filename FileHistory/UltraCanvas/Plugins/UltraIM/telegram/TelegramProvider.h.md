# UltraCanvas/Plugins/UltraIM/telegram/TelegramProvider.h

- **0.2.7** (2026-12-28) people blocked: BlockContact, UnblockContact, FetchBlockedContacts (Telegram's main block list)
- **0.2.6** reporting a chat or its messages to Telegram's moderators: CanReport, Report (reportChat)
- **0.2.5** a group's bans: BlockGroupMember (banChatMember), UnblockGroupMember, FetchBlockedMembers (a supergroup's banned members); an administrator's right, as Telegram allows it
- **0.2.4** when someone was last online (User::lastSeenMs)
- **0.2.3** SetReaction, FetchReactionChoices: reacting to a message
- **0.2.2** a picture is sent as Telegram's own apps send one - a JPEG of at most 2560 pixels a side, made by the application's preview maker - and, when Telegram still will not take it as a photo, as a file instead of failing (PhotoFallback)
- **0.2.1** a profile picture whose download failed is asked for again (AvatarRetry): at once, then twice more with the next thing Telegram tells; given up, the next update naming it asks
- **0.2.0** the shared proxy setting followed: TDLib told the proxy before it connects (addProxy / disableProxy) and when the setting changes; off the network while the setting names a proxy TDLib cannot use
- **0.1.9** TransferProgress from updateFile (remote.uploaded_size, local.downloaded_size)
- **0.1.8** SendVoiceNote (inputMessageVoiceNote); the VoiceNotes capability
- **0.1.7** a supergroup's members too: the first 200 (getSupergroupMembers), its creator, and how many there are (memberCount), asked again when updateSupergroupFullInfo says the count changed
- **0.1.6** a group after it is made: renamed (setChatTitle), members added (addChatMembers) and taken out (setChatMemberStatus left), a group left and a private chat deleted for us; a basic group's members, their names and its creator (basicGroupFullInfo)
- **0.1.5** DeleteMessage's scope (deleteMessages' revoke), GetDeleteChoices
- **0.1.4** SearchMessages: Telegram's own search of a chat (searchChatMessages)
- **0.1.3** sign-in by a QR code (requestQrCodeAuthentication), at the start or in place of a code
- **0.1.2** where the code went said plainly; the code asked for another way (resendAuthenticationCode)
- **0.1.1** TDLib's connection state reported while signing in; a step TDLib does not answer times out instead of hanging; TDLib's own log in the data folder
- **0.1.0**
