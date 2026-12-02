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
