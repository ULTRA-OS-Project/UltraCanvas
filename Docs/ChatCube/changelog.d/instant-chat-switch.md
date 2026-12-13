- **Switching chats is instant.** Opening a chat took two to three seconds
  on Telegram, the chat blank meanwhile. ChatCube now keeps the messages of
  the last 40 chats opened, and fetches the newest 8 chats of the list in
  the background once it is there, so those open with their messages at
  once; what is new is fetched behind them and joins without a jump. A chat
  not kept shows its newest 40 messages first and the rest of its history
  after them. A message that arrives in a kept chat is added to it while it
  is closed.
- **Telegram reads its own database first.** A chat's history comes from
  what TDLib holds on the computer (milliseconds) before the network is
  asked for the rest: it used to wait on up to ten round trips.
