# UltraCanvas/Plugins/UltraIM/telegram/TelegramRequests.h

- **0.1.16** (2026-12-28) EditCaption: the words with a picture, a video or a file
- **0.1.15** people blocked: SetUserBlocked (setMessageSenderBlockList), GetBlockedUsers
- **0.1.14** ReportChat (a chat, or messages in it, to Telegram's moderators)
- **0.1.13** a group's bans: BanChatMember, GetBannedSupergroupMembers (UnbanChatMember: the member's status set to left, which takes them off the list)
- **0.1.12** reactions: AddReaction, RemoveReaction, GetAvailableReactions; ReadMessage
- **0.1.11** a media message in the layout of the TDLib in use: from 1.8.65 the file and its details in an object of their own (inputPhoto, inputVideo, inputDocument, inputVoiceNote); NestedMediaFor, SetNestedMedia
- **0.1.10** SendPhoto takes the picture's size (inputMessagePhoto's width and height)
- **0.1.9** GetChatHistory: onlyLocal, what the database holds without the network
- **0.1.8** the proxy TDLib connects through: AddProxy, DisableProxy, GetProxies, RemoveProxy; SetNetworkAvailable
- **0.1.7** GetSupergroupMembers (a page of them, the recent ones first)
- **0.1.6** a group after it is made: SetChatTitle, AddChatMembers, RemoveChatMember, LeaveChat, DeleteChatHistory, GetBasicGroupFullInfo
- **0.1.5** SearchChatMessages
- **0.1.5** SendVoiceNote (inputMessageVoiceNote: an Ogg Opus recording and its length)
- **0.1.4** SendVideo and SendDocument take a preview picture (inputThumbnail)
- **0.1.3** DownloadFile; SendPhoto, SendVideo, SendDocument (a local file with a caption)
- **0.1.2** RequestQrCode
- **0.1.1** ResendCode
- **0.1.0**
