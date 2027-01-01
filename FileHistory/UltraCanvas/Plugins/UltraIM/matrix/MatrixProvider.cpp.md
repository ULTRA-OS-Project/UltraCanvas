# UltraCanvas/Plugins/UltraIM/matrix/MatrixProvider.cpp

- **0.2.11** (2026-12-28) a caption can be changed: the edit is the whole media message with the new body, and one coming in is read the same way; the words of a message that waited for an upload as they are when it goes (UltraIM_WordsToSend); a refused edit is told (MessageEditFailed)
- **0.2.10** when someone was last online: last_active_ago of an m.presence event
- **0.2.9** HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
- **0.2.8** reactions: the m.reaction events (m.annotation) on a message counted per key, in the sync, the history paged back and encrypted rooms, a redaction of one taking it away; a MessageUpdate when they change
- **0.2.7** a message that was not sent says why (the server's errcode and words, HTTP status) in the MessageDelivered event's errorText
- **0.2.6** the pictures: m.room.avatar and the members' avatar_url fetched as thumbnails (the authenticated media API, else the one before it), on conversations, contacts, messages
- **0.2.5** TransferProgress for media going up to and coming down from the content repository
- **0.2.4** SendVoiceNote: m.audio marked as a voice message (MSC3245) with its length; a video's length in info.duration
- **0.2.3** a room renamed, members invited and kicked, a room left (ManageGroups, LeaveConversation); a room renamed by someone else updates its conversation as the sync brings it; the members' names on the conversation
- **0.2.2** a picture or a video sent goes with its preview picture (UltraIM_MakePreview)
- **0.2.1** attachments: downloaded (plain and encrypted), SendImage / SendVideo / SendFile
- **0.2.0**
