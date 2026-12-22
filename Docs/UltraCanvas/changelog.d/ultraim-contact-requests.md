- **UltraIM: contact requests and blocking.** `UltraIMConversation::isRequest`
  marks a chat with someone the user has not let in (networks with
  `UltraIMProviderInfo::contactRequests`: ChatCube Direct);
  `UltraIM_AcceptRequest`, `UltraIM_BlockContact`, `UltraIM_UnblockContact` and
  `UltraIM_FetchBlockedContacts` answer it.
  - Lines about a group's members carry what they say in `UltraIMMessage::notice`
    and `noticeNames`, for an application that shows them in its reader's language.
  - ChatCube Direct seals a group's messages for the members its signed list
    names, takes a file's parts from its sender alone, refuses an edit older than
    the last, and keeps its database encrypted.
  - The UltraIM plugin interface is ABI 17: provider modules are rebuilt with
    the application.
