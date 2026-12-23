- **UltraCloud speaks the ULTRA OS Cloud** (`UltraOsProvider`, id `ultraos`):
  the storage of a person's ULTRA OS account, offered beside Dropbox,
  Nextcloud and the others wherever an application adds a cloud account. It
  signs in on the account's own page in the browser, stores and fetches files
  of up to just under 5 GB straight from and to the disk, keeps their dates,
  makes, renames and deletes folders, and says how full the account is;
  `StorageUsage::moreUrl` is the page to get more. Links to share a file are
  not there yet. It needs a store portal of 0.24.0 with a storage connected
  (`Server/UltraStorePortal/README.md`, *Cloud storage*).
