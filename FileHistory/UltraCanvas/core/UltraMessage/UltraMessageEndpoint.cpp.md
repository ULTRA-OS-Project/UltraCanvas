# UltraCanvas/core/UltraMessage/UltraMessageEndpoint.cpp

- **0.2.1** why a connect failed, as a person is shown it, goes through Tr
- **0.2.0** an endpoint whose connection drops (the process hosting the broker ended) reconnects on its own, hosting the next broker when it may, and registers its subscriptions again (autoReconnect); UltraMsg_IsConnected says false meanwhile
- **0.1.1** a delivery queued for the UI thread is dropped once its subscription ends (UltraMsg_Unsubscribe / UltraMsg_Disconnect)
- **0.1.1** the at-exit shutdown does nothing while Windows ends the process (a DLL's handler then runs with every other thread killed)
- **0.1.0** (Phase 1)
