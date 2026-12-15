- **MongoDB: export and import in the Documents tab.** *Export* writes the
  documents the filter finds, in the sort's order, to JSON Lines (`.jsonl`,
  a document a line, as `mongoexport` writes) or a JSON array (`.json`),
  read a page at a time and put in place only when complete. *Import* reads
  either back (a `.gz` unpacked), asks first, and inserts the documents
  1,000 to a round trip (`UltraDb_DocInsertBatch`): those whose `_id` - or
  another unique key - the collection already has are left out and counted,
  as `mongoimport` does; a document refused for another reason (a
  validation rule) ends the import after its batch, named by its number.
  Types travel as Extended
  JSON (`$oid`, `$date`, `$numberLong`, `$numberDecimal`); *Stop* ends either
  part-way. Both are on the tree's menu of a collection too.
- **The empty window and a new connection name every engine.** The hint and
  the *Add connection* tooltip list SQL Server and MongoDB, and a new MongoDB
  connection says to expand it for its databases and collections.
