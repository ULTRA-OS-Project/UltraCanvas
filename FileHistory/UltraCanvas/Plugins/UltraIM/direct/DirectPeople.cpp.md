# UltraCanvas/Plugins/UltraIM/direct/DirectPeople.cpp

- **0.3.6** (2026-12-29) the contacts read from the relay say who is online only as of when they were asked for: news that came since stays (TakePresence)
- **0.3.5** an ID whose e-mail address is not confirmed does not chat yet (relay 1.20): MayChat, MayWrite, AcceptRequest
- **0.3.4** two people who add each other in the same moment: whom the owner lets in stays in (LetIn, AddRequest), and an answer of the relay's from before they let the owner in does not undo that (NoteLetIn, TakeLetIn)
- **0.3.3** a stranger's words are passed on through QueueForOwnDevices
- **0.3.2** NoteRelay: how long the relay keeps a message (keeps_seconds), and that this device is connected again (NoteOnline: after a long absence it catches up)
- **0.3.1** a block, and its end, are told to the owner's other devices (BlockLocally, TellOwnDevicesBlocked)
- **0.3.0** whom the owner lets in is told to their other devices (TellOwnDevicesAccepted); a stranger's words are passed on by the main device
- **0.2.2** FetchSecurityCode: forward secrecy once any device of theirs is known
- **0.2.1** NoteRelay: whether the relay keeps device lists (relay 1.10)
- **0.2.0** FetchSecurityCode, SetContactVerified
- **0.1.1** blocked: the copies the relay took go too
- **0.1.0**
