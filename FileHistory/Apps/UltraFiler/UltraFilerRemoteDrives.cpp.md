# Apps/UltraFiler/UltraFilerRemoteDrives.cpp

- **1.17.4** (2026-12-27) the reason in a refusal's brackets is in the user's language; the error report keeps the English one
- **1.17.3** every refusal, the log's operations and its error classes are in the user's language; a failed sign-in's too, the service's own words beside it
- **1.17.2** ResultCode::NotInPlan is named in the log
- **1.17.1** a full cloud storage (ResultCode::StorageFull) is named in the log
- **1.17.0** Submit puts a change ahead of the transfers waiting (ChangeQueuePositionLocked)
- **1.16.0** onTransferFailed (a failed upload or download, to try again); DropQueuedTransfers; a MakeDirectory that may exist looks at the drive first; an upload that went through goes into its folder's listing at once (onUploadLanded), and the folder is listed again after the last upload into it, not after each
- **1.15.1** builds where the core has no UltraNet (Android: MobilePC): the per-thread network hooks go through Net* helpers that are no-ops there
- **1.15.0** RemoveDrive, InvalidateDrive, RefreshFolder; a failed preview copy keeps what kind of failure it was (RemoteFailure); the sign-in log's sessions are named by the dialog that runs them
- **1.14.2** a failed cloud operation or listing is described in the reader's language by its result code (UltraCloud's DescribeResult), the provider's own words in brackets
- **1.14.1** the interface strings go through Tr (UltraLocalisation)
- **1.14.0** a changed folder is marked Stale, not dropped, so the display keeps its files while it is fetched again; listings the user looks at go ahead of queued transfers; ListingStatus covers a Stale folder being fetched again
- **1.13.0** one abort check per thread, the preview's cancel in it; Revalidate goes ahead of the queue, and beside a running transfer on a thread of its own
- **1.12.0** a preview copy called off keeps its ".part" and the next try continues it (UltraCloud::SetThreadDownloadContinues); the cache's sweep keeps a partial copy a day, 256 MB of them at most
- **1.11.0** a preview copy is called off through the thread's abort check, so on a cloud drive (HTTP) too, and out of a rate-limit wait
- **1.10.0** PendingTransfers; Stop() calls a running transfer off; a failed download leaves no half-written file; an upload under a name of its own; CachedListing, Revalidate
- **1.9.0** a running preview copy can be called off (CancelActivePreviewLocked)
- **1.8.0**
