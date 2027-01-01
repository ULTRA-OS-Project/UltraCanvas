# UltraCloud/providers/UltraCloudWebDav.cpp

- **0.7.1** (2026-12-27) a failure's reason in the person's language too (Result::localMessage)
- **0.7.0** GetUsage (ParseQuota)
- **0.6.0** a transfer keeps the file's dates: X-OC-Mtime / X-OC-CTime on an upload (Nextcloud, ownCloud), Last-Modified on a download
- **0.5.0** a download is written to disk as it arrives (DownloadToFile), an upload sent from the file as it goes (bodyFilePath)
- **0.4.0** Delete and Rename, so a WebDAV server is a drive and a publish target that can prune
- **0.3.0** WebDavErrorMessage: the <s:message> of an error body
