- **A message that was not sent says why.** It said only "A message could
  not be sent." Now the network's own answer travels with it — Telegram's
  error code and words (such as `400 PHOTO_INVALID_DIMENSIONS`), Matrix's
  HTTP status and `errcode` — and shows in the status line and in the
  message's tooltip. A click on the bubble, or *Why was it not sent?* in its
  right-click menu, opens a report: the network, the chat, what was sent
  (its file, size, type and pixel size, and whether the file is still
  there), when, the reason, and for the usual refusals what it most likely
  means. *Copy report* puts it on the clipboard for a bug report.
