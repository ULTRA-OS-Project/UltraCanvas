- **UltraDatabase: `UltraDb_QueryAsync`.** A query that returns at once and
  hands its result - rows, a failed statement, an unknown connection,
  `Cancelled` - to a callback, exactly once, on a worker thread of
  UltraDatabase's own (up to four, started as work arrives). A connection's
  asynchronous queries run one after another in the order they were
  started, each callback returning before the next begins; different
  connections run side by side. `UltraDb_CancelAsync` takes a query still
  waiting off the list or stops one running; `UltraDb_WaitAsync` waits for
  the callback, with a time-out, and refuses to block a worker thread. A
  WebAssembly build without threads refuses it (`Unsupported`).
