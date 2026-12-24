- **UltraCloud: uploading a file to get a link to it is refused before the
  upload where the service has no links** (`CloudService::UploadAndShare`
  against `ProviderCapabilities::shareLinks`: FTP and SFTP, the ULTRA OS
  Cloud). It used to upload the file and fail then, leaving it there.
