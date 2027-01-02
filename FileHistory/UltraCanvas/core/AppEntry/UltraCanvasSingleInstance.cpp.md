# UltraCanvas/core/AppEntry/UltraCanvasSingleInstance.cpp

- **1.9.0** (2026-12-04) the monitor a start was made on goes with its request
- **1.8.0** a newer build takes over from an older copy (TakeOverOlderCopies): it asks the copy to give way on `<appId>.yield`, and ends one built before there was a take-over when the application allows it
- **1.7.0** HandOffMessage: what a start says on the terminal about the running copy, in the person's language
- **1.6.0** the "already running" alert says why the running copy was not brought forward - the bus's own reason, or that the copy did not answer - and its texts go through Tr
- **1.5.0** BringToFront brings the window to the virtual desktop in view (MoveToCurrentDesktop), also behind an open dialog
- **1.4.0** a listening copy that lost the bus (the process hosting the broker ended) is on it again within a second, hosting it when nobody does - the endpoint reconnects by itself (UltraMsgConnectOptions::autoReconnect) and the watch joins a copy that never got on; it stayed deaf until it was restarted, and every later start said "already running" - a pinned UltraSnip preloaded by the desktop, say
- **1.3.0** a start that cannot hand over retries the lock while it waits: a copy whose window has closed but whose process is still ending no longer makes it say "already running"
- **1.2.0** the answer goes out from the bus thread, so a busy window no longer makes the other start wait and give up
- **1.1.0** MakeOpenRequest / RequestPaths / ListenOpen
- **1.0.0**
