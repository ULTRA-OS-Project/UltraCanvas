# UltraCanvas/include/UltraNet/UltraNetFtp.h

- **0.10.0** (2026-11-10) setRemoteModificationTime / onRemoteModificationTime: a transfer keeps the file's date (MFMT / SFTP mtime after an upload, MDTM / stat on a download)
- **0.9.0** an FTP change uses the kept connection (its commands after libcurl's change of folder); every FTP call turned away for "too many connections" closes the kept one and goes again
- **0.8.1** a change turned away for "too many connections" closes the thread's kept connection and is sent again
- **0.8.0** UltraNet_SetThreadFtpCancel is gone: the thread's one check is UltraNet_SetThreadAbortCheck, asked by every FTP call
- **0.7.0** isCancelled / UltraNet_SetThreadFtpCancel: a call can be called off
- **0.6.0** SFTP with a private key: sshPrivateKeyFile, sshPublicKeyFile, sshKeyPassphrase
- **0.5.0** connections kept open between calls, MLSD refusal remembered
