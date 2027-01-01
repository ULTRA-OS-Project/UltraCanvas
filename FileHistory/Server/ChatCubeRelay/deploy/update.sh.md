# Server/ChatCubeRelay/deploy/update.sh

- **0.3.0** (2026-12-31) a relay on PostgreSQL (to-postgres.sh): backed up with pg_dump, put back whole
- **0.2.1** changes nothing when the database is not where the settings say: it installed the new version without a copy of it, and said it had one; the folders above are the ones it uses
- **0.2.0** its settings are named CHATCUBE_* (CHATCUBE_RELAY_HOME, ...); the 0.1 names (RELAY_HOME, ...) are still read, with a warning
- **0.1.0**
