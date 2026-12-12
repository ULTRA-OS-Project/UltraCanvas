#### 2026-12-12 *0.1.6*
- **A theme of its own: System, Light or Dark.** A Theme button in the footer opens the choice. System follows the desktop, Light and Dark hold for UltraNotifications alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-05 *0.1.5*
- **A newer UltraNotifications takes over from an older one.** Starting a
  new build while an older copy ran - the one the desktop started at
  sign-in, closed only to the background - brought the old window forward,
  so the update did not show until the old copy was quit by hand (*Quit*).
  Now the older copy gives way and the new one runs. A copy from before this
  release cannot be asked, and is ended instead; nothing is lost, the
  messages are in the UltraMessage journal. A start of the same or an older
  version brings the running copy forward as before.
- **One sender's messages under one name.** Several messages in a row from
  the same sender - or the same "You may have new messages" from one
  messenger - no longer each start an entry of their own: the sender stands
  once, and the messages are listed under it until another sender comes.
- **Delete, and Delete all from a sender.** The Delete key deletes the
  selected message; a right-click on a message offers *Delete* and
  *Delete all from <sender>*.
- **The list no longer jumps to the top** when an unread message is clicked.
- **The messenger's icon instead of its letter** where the notification
  itself gave no picture: the application's icon, found by its id as the
  Start menu shows it.
- **The message reads like a mail.** Its heading is shown whole (it was cut
  off), with who and when below it, and the text stands on a white page of
  its own, no longer repeating the heading. The line under the heading no
  longer shows Windows' internal application id.
- **Open opens the application.** For a notification that offers nothing
  itself - every one read from Windows - *Open* brings its application to
  the front, or starts it; before, it did nothing.
- **Message counts in the tabs.** *All*, *Chats*, *Mail* and *System* each
  show how many messages they hold, as a small chip after the name, in place
  of the separate *99+* badge.
- **Icons** on *Open*, *Mark read / unread*, *Delete* and *Refresh*, and in
  the right-click menu, which now also offers *Open* and *Mark read /
  unread*.
- **"Delete" in the user's language.** The button read "Delete message" in
  English on Windows even with the rest of the window in German; it now
  takes its word from the framework's shared translations.
- **A calmer, macOS-like window.** *Open*, *Mark read* and *Delete* are icon
  buttons of one size beside the message's heading, each naming itself in its
  tooltip. A status bar along the bottom counts the messages and the unread
  ones and shows the connection as a green or red dot; *Quit* sits at its
  right end.
- **The time is no longer cut off** behind the scroll bar, and the
  horizontal scroll bar under the list is gone. The scroll bars are slim and
  fade out at rest.
- **A magnifier in the search field.**

#### 2026-12-02 *0.1.4*
- **A message stays until you delete it.** A WhatsApp or other notification
  that Windows takes out of its notification list (read on the phone,
  cleared in the Action Center) used to vanish from UltraNotifications too;
  now a row goes only with *Delete message* in the detail pane (the button
  that was *Dismiss*), for as long as UltraNotifications runs - *Refresh*
  keeps it as well.
- **No more chip row.** The *Unread* chip and the chips named after
  application ids (`5319275a.whatsappdesktop_…`) are gone; the sections and
  the sources tree narrow the list.
- **Each message has its application's icon** in front of it - on Windows
  the one the Start menu and the taskbar show, else the application's
  initial.
- **The sources tree** shows only the chosen section when *Chats*, *Mail* or
  *System* is picked, groups the chats under their messenger (*WhatsApp*,
  *LINE*, …) with its unread count, keeps its scroll position while the
  counts change, and has the list's thin, rounded scrollbar.
- **LINE is a chat.** New LINE notifications are listed under *Chats*, not
  *System* (framework: the notification adapters recognise LINE).

#### 2026-11-26 *0.1.3*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-25 *0.1.2*
- **Started again from a terminal, UltraNotifications answers in your
  language.** "UltraNotifications is already running: brought it forward." -
  and the plain "... is already running." of a `--background` start - were
  English whatever the language. They come from the framework's standard set
  now (`UltraCanvasSingleInstance::HandOffMessage`).

#### 2026-11-14 *0.1.1*
- **Dark look**: the window, the Quit footer and the message centre (list,
  sources, detail, the unread and urgent marks) take the system look instead
  of fixed light colours, and follow a change of look while it runs.

#### 2026-11-06 *0.1.0*
- **UltraNotifications, the notifications of ULTRA OS after their pop-up
  has gone.** Every notification, chat message and mail that reached the
  UltraMessage feed, in one window: *All*, *Chats*, *Mail* and *System*,
  the sources they came from, a search, *Unread* and one filter per
  service, and the selected one in full with *Open*, *Mark unread*,
  *Dismiss* and the notification's own buttons. *Open* on a mail opens
  UltraMail, on a ChatCube chat ChatCube, on a notification what it
  offers. Dismissing a notification here also closes its pop-up.
- **It can run without a window.** `UltraNotifications --background`
  (UltraDesktop's *Start with the desktop*) connects and counts the
  unread, which the desktop's bell shows; the next start shows the window
  at once. Closing the window then only hides it; *Quit* or Ctrl+Q ends
  the program. One copy runs per user: a later start brings it forward.
