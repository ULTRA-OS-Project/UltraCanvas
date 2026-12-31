# UltraCloud/core/UltraCloudService.cpp

- **0.11.0** (2026-12-27) GetPlanPass
- **0.10.3** an R2 account without a name is called by its bucket
- **0.10.2** a failure's reason in the person's language too (Result::localMessage)
- **0.10.1** a token renewed by one thread at a time, and during an upload that outlasts it (SetThreadCredentialRenewal)
- **0.10.0** HandOver, TakeBack, FetchHandedOver
- **0.9.1** UploadAndShare to a service without share links is refused before the upload
- **0.9.0** GetUsage
- **0.8.0** an upload complete under its part name when the connection went is given its name by the next call, not removed
- **0.7.0** uploads to FTP / SFTP by way of a part name; what an unfinished one left is removed by the next call
- **0.6.0** TransfersInProgress: uploads and downloads count while they run
