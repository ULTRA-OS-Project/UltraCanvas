- **UltraIM: `UltraIM_FetchConversations` lists the chats of a `PeerToPeer`
  network while it cannot connect.** Its chats are on the device, so an
  application can show them with the relay out of reach; before, only a
  connected network was asked.
- **ChatCube Direct: a message written while the relay was out of reach is
  sent once it is back.** Signing in again replaced the relay client and
  cancelled what it had under way, and a message cancelled like that stayed
  marked as being sent until the next start. The same relay is now tried
  again with the same client, and one that is replaced leaves no marks
  behind. The local network and its connections stay up through every try.
