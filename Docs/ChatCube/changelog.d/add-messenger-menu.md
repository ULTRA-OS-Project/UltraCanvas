- **One "Add messenger" button.** The five rows of network buttons in the
  sidebar (Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP, IRC)
  are one button beside *Group*. Its menu lists, with logo and name, the
  messengers that are not connected yet; with all of them connected the
  button goes. The chat list starts four rows higher.
- **A messenger signs in in a window of its own.** The form of the messenger
  chosen in the menu opens as a small window over ChatCube, not inside the
  sidebar: its fields, its QR code, and under them what the network says
  while you wait. It closes by itself once you are signed in; Escape or its
  close button puts it away before. It never opens by itself: a session that
  ended elsewhere says so in the status line, and the messenger is back in
  the menu.
- **Telegram: the QR code stayed on screen after the phone had confirmed
  it.** The status line already said *Telegram: signed in* while the sidebar
  still showed the code to scan, and the button that would have closed the
  form did nothing once Telegram was connected. Telegram answers a scanned
  code with the connection alone, which ChatCube did not take as the end of
  the sign-in; it does now, and the window closes.
- **A connected messenger has a row above the chat list.** Its logo and name,
  and how many messages are new in how many of its chats (*3 new messages ·
  2 chats*, *No new messages* otherwise). While one of those messages is less
  than half an hour old the figures blink. A click on the row opens its menu:
  *Open the newest unread chat*, *Sign out*, and for Matrix *Export keys* /
  *Import keys* (they were buttons in the Matrix form).
- `tools/screenshot.sh` clicks where the shorter sidebar has its rows now,
  and writes `add-messenger.png` and `account-window.png`.
