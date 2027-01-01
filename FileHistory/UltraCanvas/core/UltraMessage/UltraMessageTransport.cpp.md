# UltraCanvas/core/UltraMessage/UltraMessageTransport.cpp

- **0.1.5** the reasons a person is shown for a bus that cannot be hosted or joined go through Tr (UltraLocalisation)
- **0.1.4** the bus is hosted and joined only in a folder that is this user's alone (BusFolderIsPrivate): in /tmp, without XDG_RUNTIME_DIR, another account could make the folder first and have its broker met
- **0.1.3** a bus path longer than a Unix socket's address holds is reached through its folder on Linux (UltraCanvasUnixSocketAddress.h): a long XDG_RUNTIME_DIR left every application without a bus
- **0.1.2** Windows listener: a cancelled ConnectNamedPipe is waited for before its stack OVERLAPPED goes out of scope
- **0.1.1** ProcessIsTerminating
- **0.1.0** (Phase 1)
