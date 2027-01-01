# UltraCanvas/core/UltraNet/UltraNetFtp.cpp

- **0.10.0** (2026-10-20) an upload dates the file it wrote (setRemoteModificationTime: MFMT / SFTP mtime, allowed to fail); a download reports the server's date (CURLOPT_FILETIME, onRemoteModificationTime)
- **0.9.0** an FTP change uses the connection kept open: its commands go after libcurl's change of folder (CURLOPT_POSTQUOTE) and name the entry within it, not on a connection of its own; any FTP call turned away at the login for "too many connections" closes the thread's kept one and is made again
- **0.8.1** a change turned away for "too many connections" - a server that takes one per address, while this thread keeps its own open - closes that one and is sent again
- **0.8.0** one thread check: UltraNet_SetThreadFtpCancel is gone; every call asks its options' isCancelled and the thread's abort check (UltraNet_SetThreadAbortCheck), listings and DELE too
- **0.7.1** an upload or download also ends when its thread's abort check says so (UltraNet_SetThreadAbortCheck)
- **0.7.0** a call can be called off (isCancelled, UltraNet_SetThreadFtpCancel)
- **0.6.0** SFTP with a private key
- **0.5.0** connections kept open between calls, MLSD refusal remembered
