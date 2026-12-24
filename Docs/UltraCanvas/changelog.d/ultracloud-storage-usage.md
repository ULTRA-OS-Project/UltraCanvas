- **UltraCloud says how full an account is, and when it is full.**
  `CloudService::GetUsage` returns a `StorageUsage` - used, limit, no limit -
  from Nextcloud, WebDAV servers with the RFC 4331 quota properties, Dropbox,
  OneDrive, Google Drive and the demo provider; FTP answers `Unsupported`. An
  upload the account has no room for ends as `ResultCode::StorageFull` on every
  provider, where it used to be a general server error or, on Google Drive, a
  refused sign-in, and `DescribeResult` names it in every language. A provider
  adds the call by implementing `IStorageUsageProvider`; plug-ins built without
  it are unaffected.
