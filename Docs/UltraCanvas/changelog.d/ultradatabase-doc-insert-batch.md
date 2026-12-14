- **UltraDatabase: `UltraDb_DocInsertBatch`.** Different documents - a
  file's - inserted in one call, as one `insertMany` on MongoDB, where
  `UltraDb_DocInsert` sends one and `UltraDb_DocInsertMany` binds one
  template. Not ordered, the server writes every document it can and
  `UltraDbDocumentWrite::errors` reports each one refused - its index, the
  result code, the server's code and whether it was a duplicate key - so an
  import leaves out what is already there and goes on; ordered, the first
  refused ends it. A document store without a batch of its own inserts them
  one at a time (`IUltraDbDocumentStore::InsertBatch`'s default).
- **UltraDatabase: a JSON array is not a document.** `UltraDb_DocInsert`,
  `UltraDb_DocInsertMany`, the batch and `UltraDb_DocUpdate`'s `Replace`
  refuse `[...]` with `InvalidArgument`; libbson took it as a document with
  the fields `"0"`, `"1"`, ... and MongoDB wrote it so. An update of `One` or
  `Many` still takes an array - a pipeline of stages
  (`[{"$set": {"total": {"$add": ["$net", "$tax"]}}}]`).
