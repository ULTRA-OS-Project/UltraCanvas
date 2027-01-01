- ChatCube relay: `deploy/moderate.sh`, which reads the reports, looks for the relay in the same folders as
  `deploy/update.sh` - it looked in `/opt` and `/etc`, where the live server has neither. `update.sh` changes
  nothing when it does not find the database: it installed the new version without a copy of it, and said it
  had backed it up. Its header and the relay's README name the folders it really uses.
