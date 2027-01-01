# UltraCanvas/core/UltraDatabase/UltraDatabaseMongoDriver.cpp

- **0.2.2** a filter, projection, sort, command or index keys that is a JSON array is refused; only an update may be one (a pipeline)
- **0.2.1** a replace refuses a JSON array as its replacement, as an insert does
- **0.2.0** InsertBatch: one insertMany, ordered or not, each document refused reported; a JSON array is not taken as a document to insert
- **0.1.1**
