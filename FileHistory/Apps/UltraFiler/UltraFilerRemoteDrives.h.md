# Apps/UltraFiler/UltraFilerRemoteDrives.h

- **1.17.0** (2026-12-12) a change (rename, delete, new folder) goes ahead of the transfers waiting, unless one of them touches what it changes
- **1.16.0** onTransferFailed: an upload or download that failed, for the window's Retry / Skip question; DropQueuedTransfers; Submit's mayExist (a folder made only when the drive does not list it); an upload that went through is put into its folder's listing at once, the folder listed again only after the last upload into it (onUploadLanded)
- **1.15.0** a listing fetched more than kRemoteListingFreshFor ago is shown and fetched again when its folder is listed; OpenCopyDirectory, onOperationFinished says what kind of failure it was
- **1.14.0** RemoveDrive forgets a configured drive (and what is kept of it) even when its sign-in fails; InvalidateDrive after its settings changed; RefreshFolder for a Refresh command; a failed preview copy says what kind of failure it was (RemoteFailure), so a file that is gone can be said in a dialog; MakeSignInLog names its session
- **1.13.0** a folder a change was made in keeps its listing on screen (Stale) while it is fetched again, and a listing the user is looking at goes ahead of queued transfers; ListingStatus answers for a Stale folder being fetched again too
- **1.12.0** Revalidate goes ahead of the queue, and beside a running transfer; the preview copy's cancel is the worker thread's abort check, on a cloud drive (HTTP) as on an FTP drive, and it ends a rate-limit wait
- **1.11.0** PendingTransfers; Stop() calls a running transfer off; an upload under a name of its own; CachedListing, Revalidate
- **1.10.0** a preview copy being downloaded is called off when the user asks the drive for anything else (and fetched again after it), when the selection moves on, and when the window closes
- **1.9.0**
