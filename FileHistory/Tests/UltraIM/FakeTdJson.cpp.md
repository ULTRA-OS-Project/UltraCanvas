# Tests/UltraIM/FakeTdJson.cpp

- **0.1.16** (2026-12-23) editMessageCaption; editMessageText refuses a media message, as Telegram does
- **0.1.15** the main block list: setMessageSenderBlockList, getBlockedMessageSenders
- **0.1.14** reportChat in Telegram's steps (a reason, a text, the messages); fakeLastReport
- **0.1.13** bans: banChatMember (the creator's; a supergroup keeps the banned), getSupergroupMembers with supergroupMembersFilterBanned, setChatMemberStatus left unbanning
- **0.1.12** addMessageReaction, removeMessageReaction, getMessageAvailableReactions, getMessage
- **0.1.11** reactions: fakeSetReactions, interaction_info and updateMessageInteractionInfo
- **0.1.10** a media message's file and details read where TDLib 1.8.65 and later read them, inside inputPhoto / inputVideo / inputDocument / inputVoiceNote; anywhere else the file is missing ("400 InputFile is not specified", as TDLib 1.8.69 answered ChatCube)
- **0.1.9** a photo refused as Telegram refuses one: by its numbers (a width and height that sum to more than 10000, or more than 20 to 1), and when asked to - fakeRefusePhotos (td_execute: how, count) or FAKE_TDJSON_REFUSE_PHOTOS - at once ("answer": TDLib's own check) or after the message was made ("update": updateMessageSendFailed)
- **0.1.8** fakeFailDownloads (td_execute, count): the next downloadFile requests fail, as a connection that dropped
- **0.1.7** the proxy requests and setNetworkType; fakeProxyState
- **0.1.6** supergroups: fakeCreateSupergroup (td_execute), chatTypeSupergroup with TDLib's -100... ids, getSupergroupMembers a page at a time, updateSupergroupFullInfo with the member count
- **0.1.5** a basic group after it is made: setChatTitle, addChatMembers, setChatMemberStatus (left; the creator alone takes others out), leaveChat, deleteChatHistory (the chat off the deleter's list; the history stays), getBasicGroupFullInfo and updateBasicGroupFullInfo
- **0.1.4** files: profile photos, photos, videos and documents sent, downloadFile and updateFile
- **0.1.3** sign-in by QR code (requestQrCodeAuthentication, scanned and refreshed through td_execute)
- **0.1.2** the code to the app first, by SMS on resendAuthenticationCode (as Telegram does)
- **0.1.1** a phone number whose code never comes
- **0.1.0**
