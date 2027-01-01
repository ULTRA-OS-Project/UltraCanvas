# UltraCloud/providers/UltraCloudFtp.cpp

- **0.9.1** (2026-12-27) a failure's reason in the person's language too (Result::localMessage)
- **0.9.0** an upload past the account's allocation (552) is StorageFull
- **0.8.0** FtpServerOf / FtpServerUrl / FtpDefaultPort for a form that asks for the protocol, the host and the port; Verify refuses a scheme the provider does not speak
- **0.8.0** a transfer keeps the file's date: the upload dates the file it wrote (MFMT / SFTP mtime), the download gives the copy the server's
- **0.7.0** a download continues a partial copy (SetThreadDownloadContinues)
- **0.6.0** partialUploadsRemain; an upload reports when the server created the file, or refused to (internal::UploadReport)
- **0.5.0** a transfer called off is Cancelled, not a server refusal
- **0.4.0** SFTP with a private key (Credentials::privateKeyFile)
- **0.2.0** a failure carries UltraNet's diagnostics
