- **UltraCloud says when a Nextcloud, Dropbox or OneDrive link ends, also when
  the service decided it.** `ShareLink::expiresAt` was only ever the date the
  application had asked for, so a link that ends because the server's
  administrator, the Dropbox team or the organisation wants it so looked like
  one that stays. It is now read from the service's answer, and an earlier
  date than the one asked for counts.
