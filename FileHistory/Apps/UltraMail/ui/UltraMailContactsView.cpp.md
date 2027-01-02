# Apps/UltraMail/ui/UltraMailContactsView.cpp

- **0.9.2** (2027-01-01) the corners are the theme's
- **0.9.1** (2026-12-28) the filter ignores capitals in every script; an accent may be left out
- **0.9.0** every text goes through Tr; captions as wide as their widest word
- **0.8.0** the list, the sidebar's rows and the avatars follow a change of the look
- **0.7.0** the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
- **0.6.0** Services' menu: "Remove no-reply contacts…" (what the collector filed for no-reply senders, one per message for some services)
- **0.5.1** Add contact, Add group and the editor's Save carry icons
- **0.5.0** Other's menu: "Remove collected contacts…" (the strangers the old collector added); a deleted contact's addresses are forgotten (not collected again); EditContact edits the address it is opened for (a recipient suggestion, a message's sender), not always the primary one
- **0.4.0** groups of the user's own, a filter, and the contact list as a virtualised UltraCanvasListView with a delete icon per row; section changes restyle the sidebar instead of rebuilding it under the click that asked for it.
