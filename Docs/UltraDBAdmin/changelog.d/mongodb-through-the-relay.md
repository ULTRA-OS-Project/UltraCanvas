- **MongoDB in the browser, through the relay.** ultradbadmin-relay now
  offers MongoDB connections, MongoDB Atlas included, and a connection it
  offers opens in the **Documents** tab of the page (and of the desktop app
  reaching a relay) as a MongoDB connection on the desktop does: pages and
  their count, a filter and a sort, editing, deleting, export and import.
  The tree shows the one database the relay's connection names. In
  `relay.ini` a `[connection]` with `driver = mongodb` takes the MongoDB
  driver's own settings - `srv = true` for an Atlas `mongodb+srv://`
  address, `auth_source`, `auth_mechanism`, `replica_set`,
  `direct_connection`, `tls_ca_file`, `app_name`, `connect_timeout` - and
  any of them on another driver is refused rather than ignored. A *read*
  grant opens MongoDB read-only, so every write is refused before it is
  sent; the audit log has a line per document call, as the mongo shell
  writes it, with its values.
