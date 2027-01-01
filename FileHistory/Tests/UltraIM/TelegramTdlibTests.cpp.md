# Tests/UltraIM/TelegramTdlibTests.cpp

- **0.1.13** (2026-12-23) setMessageSenderBlockList (the main list, and none), getBlockedMessageSenders
- **0.1.12** reportChat
- **0.1.11** banChatMember, unbanning (setChatMemberStatus left), getSupergroupMembers with supergroupMembersFilterBanned
- **0.1.10** addMessageReaction, removeMessageReaction (the reaction where TDLib reads it), getMessageAvailableReactions, getMessage
- **0.1.9** every file of a media request is where TDLib reads it (a file of a kind TDLib does not know there is refused): TDLib 1.8.65 reads it inside inputPhoto / inputVideo / inputDocument / inputVoiceNote, and the provider's earlier layout parsed and failed later ("400 InputFile is not specified"); the version rule of that layout (NestedMediaFor)
- **0.1.8** a photo with its width and height
- **0.1.7** addProxy before the parameters, getProxies, disableProxy, removeProxy, setNetworkType
- **0.1.6** getSupergroupMembers
- **0.1.5** the group requests: setChatTitle, addChatMembers, setChatMemberStatus, leaveChat, deleteChatHistory, getBasicGroupFullInfo
- **0.1.4** searchChatMessages, with each filter
- **0.1.3** the media requests: a photo, a video, a document, downloadFile
- **0.1.2** requestQrCodeAuthentication
- **0.1.1** the fetched libtdjson by default
- **0.1.0**
