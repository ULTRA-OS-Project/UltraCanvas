# Tests/UltraIM/DirectTestSupport.h

- **0.2.6** (2026-12-30) FreePort can hold the port against the other test programs: two that ran at once started their relays on one port, and the second took the first one's relay for its own (Relay::Start)
- **0.2.5** the test relay texts four recovery links a day (DirectProviderTests asks for a third)
- **0.2.4** the test relay asks a puzzle for every new ID (UltraShield), so the tests' IDs solve one
- **0.2.3** PlanPortal, PlanPassFor: the test relay takes the passes of Server/ChatCubeRelay/tests/plan_passes.py
- **0.2.2** a relay that lets nobody chat before their e-mail address is confirmed (requireEmail)
- **0.2.1** OutboxLink, MailsTo: a line the relay is still writing is no mail yet; OutboxLinkTo: a mail's link by what it leads to
- **0.2.4** WaitUntil, Nap: on Windows too (DirectLinkTests.cpp)
- **0.2.3** MailsTo: how many e-mails the relay has sent to an address
- **0.2.2** the test relay lets one client begin more pairings than the 30 an hour of a real one
- **0.2.1** OutboxLink, OpenLink, SendLinkForm: the links the relay e-mails, from DirectProviderTests.cpp
- **0.2.0** Sql, SqlText, Say, Befriend, ChatOf, History, Quick: from DirectSecurityTests.cpp
- **0.1.0** from DirectProviderTests.cpp, for DirectSecurityTests.cpp too
