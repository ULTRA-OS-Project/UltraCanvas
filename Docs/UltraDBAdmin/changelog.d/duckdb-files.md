- **DuckDB files, beside SQLite's.** **Add connection** has the type *DuckDB
  file*: its schemas, tables, views, sequences and macros are browsed,
  filtered, edited, searched, compared, imported, exported and dumped like
  those of any other connection. The app does not bring DuckDB's library
  (about 70 MB): it uses the one installed, one beside the app, or the one the
  connection's new **Library** field names, and says where it looked when
  there is none. DuckDB 1.4 or later.
  - **SQL reaches the database and no other file** unless the connection's
    *SQL may read and write other files* is ticked: then `read_csv`, Parquet,
    `COPY` and `ATTACH` work in the SQL tab.
  - **A table with indexes can be changed.** DuckDB refuses to change one, so
    Structure and Rename drop its indexes, make the change and make them again,
    and put them back as they were should the change fail. What DuckDB cannot
    do at all - drop a key's column, rename a table with a foreign key - is
    said as the change is made.
  - **Export as SQL** writes a schema with its enum types, sequences, macros
    and views in an order that loads again, and foreign keys DuckDB itself
    reports wrongly before 2.0.
  - The Server tab shows the file and DuckDB's settings; Routines lists macros
    and, from DuckDB 2.0 on, triggers. `ultradbadmin-relay` offers DuckDB files
    to the browser too (`driver = duckdb`).
- **An array, an interval or a point takes any text in the row form.** A
  PostgreSQL `integer[]` was taken for a whole number and refused `{1,2}`.
