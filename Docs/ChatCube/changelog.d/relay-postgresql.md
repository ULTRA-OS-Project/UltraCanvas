- The relay can keep its data on a PostgreSQL server (relay 1.21.0): `deploy/to-postgres.sh` installs it, carries
  everything over with each row compared, and goes back to the file by itself when a step fails. Nobody has to sign in
  again. The file (SQLite) stays the default for a small network.
- The relay answers from an index wherever it read a whole table before - finding an ID by its phone number, signing
  out, deleting an ID, tidying up -, so it stays quick with millions of IDs. An update waits for a large database to be
  brought along instead of going back after 30 seconds.
