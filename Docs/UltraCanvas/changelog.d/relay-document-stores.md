- **UltraDatabase: a document store through the relay.** A relay
  connection (`UltraDatabaseRelay.h`) on MongoDB now answers the document
  calls of `UltraDatabaseDocument.h` - insert, a batch with each refused
  document and its index, find, count, update and replace, delete,
  aggregate, command, the collections, drop, index - and document cursors a
  page at a time, under the relay's statement time-out and row limits. The
  relay tells the client it opened a document store (`open` answers
  `documents`), and `UltraDbRelayConnection::engine` says `mongodb`. A
  relay offers a database, not a server: on a document store
  `UltraDb_ListSchemas` names its own database alone, and `ListObjects`,
  `DescribeTable` and the server's sizes refuse another. The JSON crosses
  bound, so the audit log shows its values. Tested with a document store of
  the suite's own everywhere, and against MongoDB 7 in CI.
