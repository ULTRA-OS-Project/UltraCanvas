- **A macOS release build no longer hangs on Apple's notary service.**
  `package-macos.sh` waited without a limit for `notarytool`, which on
  2026-12-30 sat for three hours at "initiating connection to the Apple
  notary service", until GitHub ended the job after six; the macOS build of
  every newer version waits behind such a run. A submit is now stopped after
  30 minutes (`NOTARY_SUBMIT_LIMIT`; with Apple's verdict it takes up to 14)
  and made again, up to three times in all, and a wait, a log and a ticket
  lookup have limits too. An upload that stopped halfway is made again: its
  submission already had an id, and the script would have waited on that for
  a verdict that never comes. After a complete upload the wait goes on with
  the same id, as before.
