// Apps/UltraFiler/UltraFilerRemoteDrives.h
// UltraFiler's remote drives: the UltraCloud accounts - an FTP / SFTP server,
// a Nextcloud, a WebDAV share - carried as places you can browse, and the
// listing cache that lets the folder display show them without ever waiting
// on a server while it paints.
//
// The division of labour matters here. The filer widget's `remoteListing`
// hook is called on the UI thread, inside the folder scan, so this class
// never goes to the network from List(): it answers from its cache, and a
// miss only queues the fetch. When the worker has the answer it posts back to
// the UI thread and the display refreshes. A blocking List() would freeze the
// window for as long as an unreachable server takes to time out, which is the
// one failure mode a file manager must not have.
//
// The path scheme lives next door in UltraFilerRemotePath.h, dependency-free
// and tested on its own.
//
// Builds without UltraCloud: Available() answers false, the drive list is
// empty and every call fails with a message saying so, so UltraFiler still
// compiles and runs when the module is not built.
//
// On an FTP drive the cache also works ahead and outlives the session. When a
// folder the user opened arrives, its subfolders are queued as background
// listings behind everything the user asks for, so opening one of them next
// is a cache hit rather than a request. And the listings are written to disk
// when the window closes and read back at start-up: a folder opened in an
// earlier session is shown at once from what it held then, while the server
// is asked again behind it - when it is opened, not ahead of time. The rules
// and the file are in UltraFilerRemoteCache.h.
//
// The jobs run one after another on one worker thread, and UltraNet keeps the
// FTP connection a job leaves open for the next (UltraNet_FtpCloseIdleConnections):
// a folder and its subfolders fetched ahead are one login, not one each. The
// worker lets the connection go once the drive has been quiet for
// kRemoteConnectionIdleClose.
//
// A file shown in the preview pane is fetched too, on any drive: the media
// viewer reads local files, so RequestPreviewCopy downloads a picture, a
// vector drawing or a 3D model into a disk cache first and the copy is what
// is shown. The copy is kept, keyed by the file's path, size and date, so a
// second look costs nothing and a changed file is fetched again.
//
// Every job is also a session in the connection log (ConnectionLog(),
// UltraFilerConnectionLog.h): on an FTP or SFTP drive each step UltraNet
// takes - resolving, connecting, every command and reply - and on a cloud
// drive each request UltraCloud sends with the service's answer, a renewed
// sign-in and the pages of a long listing (UltraCloudLog.h). Each is recorded
// there and reported to the status line as it happens
// (RemoteActivity::step), and a failure keeps its codes and diagnostics for
// the log window. A sign-in from the add-drive dialog is a session too
// (RemoteSignInLog), and a cloud service that limits requests is waited out
// and asked again (kRemoteRateLimitMaxWaitSeconds). The uploads and
// downloads not finished yet are listed for the window's question before it
// quits (PendingTransfers), and Stop() calls the running one off rather than
// waiting for it. A preview copy being downloaded gives way to any request
// of the user's and is fetched again after it.
//
// On an FTP or SFTP drive an upload goes to a hidden part name and is
// renamed into place once complete, and what one that did not finish left
// is removed by the next request to the drive - UltraCloud does both
// (UltraCloudUploads.h), and its steps are in the connection log with the
// rest. An upload can be given a name of its own (Upload's `remoteName`),
// which is how the window's "Keep both" puts one beside a file of the same
// name, and CachedListing answers what the window needs to ask about one -
// from a fresh listing (Revalidate) that goes ahead of the queue, and is
// fetched beside an upload or download in progress on a thread of its own
// rather than after it.
// Version: 1.17.0 - a change (rename, delete, new folder) goes ahead of the
//                  transfers waiting, unless one of them touches what it changes
// Version: 1.16.0 - onTransferFailed: an upload or download that failed, for the window's Retry /
//                  Skip question; DropQueuedTransfers; Submit's mayExist (a folder made only
//                  when the drive does not list it); an upload that went through is put into
//                  its folder's listing at once, the folder listed again only after the last
//                  upload into it (onUploadLanded)
// Version: 1.15.0 - a listing fetched more than kRemoteListingFreshFor ago is
//                   shown and fetched again when its folder is listed;
//                   OpenCopyDirectory, onOperationFinished says what kind
//                   of failure it was
// Version: 1.14.0 - RemoveDrive forgets a configured drive (and what is kept of
//                   it) even when its sign-in fails; InvalidateDrive after its
//                   settings changed; RefreshFolder for a Refresh command; a
//                   failed preview copy says what kind of failure it was
//                   (RemoteFailure), so a file that is gone can be said in a
//                   dialog; MakeSignInLog names its session
// Version: 1.13.0 - a folder a change was made in keeps its listing on screen
//                   (Stale) while it is fetched again, and a listing the user
//                   is looking at goes ahead of queued transfers; ListingStatus
//                   answers for a Stale folder being fetched again too
// Version: 1.12.0 - Revalidate goes ahead of the queue, and beside a running
//                   transfer; the preview copy's cancel is the worker
//                   thread's abort check, on a cloud drive (HTTP) as on an
//                   FTP drive, and it ends a rate-limit wait
// Version: 1.11.0 - PendingTransfers; Stop() calls a running transfer off;
//                   an upload under a name of its own; CachedListing,
//                   Revalidate
// Version: 1.10.0 - a preview copy being downloaded is called off when the
//                  user asks the drive for anything else (and fetched again
//                  after it), when the selection moves on, and when the
//                  window closes
// Version: 1.9.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerRemotePath.h"
#include "UltraFilerConnectionLog.h"

#include "UltraCanvasFilerWidget.h"   // FilerEntry
#include "UltraCanvasPortableDevices.h"   // PortableDeviceInfo, PortableDeviceKind

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Forward-declared, not included: the add-account dialog needs the service to
// store into, and that is the only thing about UltraCloud that has to escape
// this class. A pointer to an incomplete type costs no include.
namespace UltraCloud { class CloudService; struct Result; }

namespace UltraCanvas {

// One remote drive, as the folder tree and the Computer page see it.
struct RemoteDrive {
    std::string accountId;     // UltraCloud's stable slug
    std::string providerId;    // "ftp", "nextcloud", "webdav", ...
    std::string displayName;   // what the row is called
    std::string serverUrl;     // shown under the name; empty for OAuth providers
    std::string rootPath;      // MakeRemoteFilerPath(accountId, "/")
    bool canModify = false;    // the provider's ProviderCapabilities::modify
    bool canUpload = true;     // ... and its ProviderCapabilities::upload
    // Whether opening a folder fetches its subfolders ahead and the listings
    // are kept between runs (RemoteProviderPrefetches: FTP only).
    bool prefetches = false;
    // The provider's ProviderCapabilities::partialUploadsRemain: an upload
    // stopped part way leaves what it sent, which UltraCloud removes the
    // next time the drive is used (FTP and SFTP).
    bool partialUploadsRemain = false;
    // A phone, camera or player plugged in over USB (SetDevices): not a
    // configured account, never saved, shown under Computer rather than
    // Remote Drives, and gone when the device is pulled out.
    bool isDevice = false;
    PortableDeviceKind deviceKind = PortableDeviceKind::Other;
    // The device's id for UltraCanvasPortableDevices - what its free space
    // is asked under (GetSpace). Empty for a configured drive.
    std::string deviceId;
};

// What the toolbar's "+ Drive" button offers. The two differ only in which
// providers the add-account dialog is allowed to show: an FTP server is
// configured with a host and a password, a cloud account usually by signing
// in through the browser, and mixing the two in one list makes neither clear.
enum class RemoteDriveKind {
    FtpOrSftp,      // the "ftp" provider: FTP, FTPS, FTPES, SFTP
    CloudStorage    // everything else UltraCloud knows
};

// A change to what is on a drive. Each maps onto one UltraCloud provider verb.
enum class RemoteOperation {
    Delete,          // a file or a folder: the provider picks DELE over RMD
    Rename,          // in place; the argument is a bare name
    MakeDirectory,   // the argument is the new folder's name
    Upload,          // `path` is the folder uploaded INTO, the argument the
                     // local file's full path; queued by Upload(), not Submit
    Download         // the other direction: `path` is the remote FILE, the
                     // argument the full local path to save it as; queued by
                     // Download(), not Submit
};

// What the drives are doing right now, for the status line.
//
// A drive is the one place in this file manager where the answer to "why is
// nothing happening?" is "a server is thinking about it", and the only honest
// answer is to say so. Every job the worker runs reports itself here as it
// starts, and Idle when the queue drains.
struct RemoteActivity {
    enum class Kind {
        Idle,
        Listing,          // opening a folder: asking the server for it
        Deleting,
        Renaming,
        MakingDirectory,
        Uploading,
        Downloading       // a file coming off the drive onto this disk
    };

    Kind kind = Kind::Idle;
    // What is being worked on, as a name rather than a path: the folder being
    // opened, the file going up. Empty for Idle.
    std::string what;
    // Jobs still waiting behind this one, so "1 of 4" can be said without the
    // window keeping its own count of what it queued.
    std::size_t queued = 0;
    // Transfers only, and only while the server said how big the file is:
    // bytesTotal of 0 means "no total known", which is a busy bar rather than
    // a percentage. An FTP server does not always say.
    uint64_t bytesDone = 0;
    uint64_t bytesTotal = 0;
    // The latest step of the connection, as the connection log has it:
    // "Connecting to 203.0.113.7:21...", "Command: PASV", "Response: 227
    // Entering Passive Mode (...)". Empty until the first one, and for a
    // drive whose provider logs no steps (only FTP and SFTP do).
    std::string step;

    bool IsBusy() const { return kind != Kind::Idle; }
    // The two kinds that move bytes, and so the two that have a length to
    // draw a bar of. Everything else is one round trip with nothing to count.
    bool IsTransfer() const {
        return kind == Kind::Uploading || kind == Kind::Downloading;
    }
};

// How a request to a drive failed, as far as the window has to tell failures
// apart. One that will not go away by itself - the file is no longer there,
// the server refuses the sign-in or the request - is put to the user in a
// dialog; one that may pass on its own - the network, a service limiting
// requests, a request called off - is said on the status line, where it does
// not stop the user at every click.
enum class RemoteFailure {
    NoFailure,
    Passing,    // the network, a rate limit, a request called off, a local hiccup
    NotFound,   // the file or folder is not on the drive (any more)
    Lasting     // sign-in refused, a refusal, a request the drive cannot carry out
};

class UltraFilerRemoteDrives;

// An upload or a download that failed, as onTransferFailed hands it over:
// enough to queue it again as it was (Upload / Download).
struct RemoteFailedTransfer {
    bool upload = true;          // false: a download
    std::string remoteFolder;    // an upload: the folder it was going into
    std::string remoteFile;      // a download: the file it was fetching
    std::string localFile;       // an upload: the file sent; a download: where it was going
    std::string remoteName;      // an upload: its name on the drive, when not the local one
    std::string message;         // why it failed
    RemoteFailure failure = RemoteFailure::NoFailure;
};

// An upload or a download the drives were asked for and have not finished:
// the one under way, or one waiting its turn behind it (PendingTransfers).
struct RemoteTransfer {
    bool upload = true;     // false: a download
    bool running = false;   // false: queued, not started yet
    std::string name;       // the file's name
    std::string drive;      // the drive's name, as the folder tree shows it
    std::string accountId;  // the drive's account, for a question about it alone
    // An upload to a drive that keeps what a stopped one sent
    // (RemoteDrive::partialUploadsRemain): removed the next time the drive
    // is used.
    bool cleanedUpIfStopped = false;
};

// The add-drive dialog's sign-ins still running, shared between the drives
// and each RemoteSignInLog: UltraFilerRemoteDrives::Stop() sets `stopping`,
// which calls them off, and waits a moment for `running` to come down.
struct RemoteSignInTracker {
    std::atomic<bool> stopping{false};
    std::mutex mutex;
    std::condition_variable ended;
    int running = 0;   // under mutex
};

// The add-drive dialog's sign-in, recorded in the connection log as a session
// of its own ("Add drive"), so a sign-in that fails there can be read step by
// step like any job the worker runs. Made on the UI thread
// (UltraFilerRemoteDrives::MakeSignInLog) and handed to the dialog's watch
// (UltraCloud::AddAccountWatch): Begin and End are called on the dialog's
// sign-in thread, around each sign-in. Begin sets that thread's log sinks -
// UltraCloud's, and UltraNet's FTP log for an FTP drive - and End puts them
// back and closes the session. The session is written on the UI thread, where
// each line is posted, and only while the drives still exist.
//
// Closing the window calls a running sign-in off (Cancelled, which the
// dialog's watch asks) - a browser sign-in nobody will finish does not hold
// its thread for minutes, and stores no account - and Stop() waits a moment
// for it to end. What it runs on is its own: the dialog's thread holds the
// shared service (Service()), and through it the account and secret stores,
// so a sign-in that outlasts the wait uses nothing that is gone.
class RemoteSignInLog {
public:
    void Begin(const std::string& providerId, const std::string& driveName,
               const std::string& server);
    void End(const UltraCloud::Result& result);
    // Whether the drives are shutting down; any thread.
    bool Cancelled() const;

private:
    friend class UltraFilerRemoteDrives;
    struct State;
    std::shared_ptr<State> state_;
};

class UltraFilerRemoteDrives {
public:
    UltraFilerRemoteDrives();
    ~UltraFilerRemoteDrives();

    UltraFilerRemoteDrives(const UltraFilerRemoteDrives&) = delete;
    UltraFilerRemoteDrives& operator=(const UltraFilerRemoteDrives&) = delete;

    // False in a build without UltraCloud: there is nothing to carry drives
    // with, and the "+ Drive" button says so rather than doing nothing.
    static bool Available();

    // The provider ids a given kind may offer, for filtering the add-account
    // dialog. Static and free of UltraCloud, so the UI can ask before the
    // module is initialised.
    static bool ProviderBelongsToKind(const std::string& providerId,
                                      RemoteDriveKind kind);

    // Reads the configured accounts into the drive list. Safe to call again -
    // that is how the list picks up an account the add dialog just created.
    // False with a reason when the accounts could not be read; the first call
    // creates UltraFiler's configuration folder if it is not there yet, and a
    // call that failed is tried afresh by the next one rather than
    // remembered.
    bool Reload(std::string& error);

    // The drives, in the order they are shown: the configured ones by name,
    // then the connected devices.
    std::vector<RemoteDrive> Drives() const;

    // The phones, cameras and players connected right now
    // (UltraCanvasPortableDevices::List), carried as drives of their own: a
    // device that is new gets a drive, one that is gone loses it and what
    // was cached of it. Call on the UI thread whenever the device monitor
    // reports a change. Their accounts live in a store that is never written
    // to disk. A build without UltraCloud ignores the call.
    void SetDevices(const std::vector<PortableDeviceInfo>& devices);

    // One drive by account id. Returns false when no such drive is configured
    // (an account removed while its folder was still open).
    bool Find(const std::string& accountId, RemoteDrive& out) const;

    // ---- What the filer widget's remoteListing hook calls ------------------
    // Answers `path` from the cache. A cache miss queues the fetch and
    // answers true with an empty listing - "nothing yet" - so the UI thread
    // is never held. `onListingArrived` fires once the data is in, and the
    // Refresh it triggers comes back here to a cache hit.
    //
    // Returns false with a message only for a real failure: a path that is
    // not a remote path, an account that no longer exists, or a listing the
    // server refused.
    bool List(const std::string& path, std::vector<FilerEntry>& out,
              std::string& error);

    // What the filer widget's remoteListingStatus hook calls: one line about
    // a listing being fetched - one List() answered "nothing yet" for, or
    // one it answered from the cache while the server is asked again
    // (Stale). The window puts it on its status line; the folder display
    // slides a bar along its foot meanwhile. Empty once the data is in (or
    // the fetch failed, or the path was never asked for); while the fetch is
    // queued it counts the requests ahead of it, and while the worker is on
    // it it names the server and the folder, with how long the server has
    // been keeping it waiting. Never blocks: a lock and a lookup.
    std::string ListingStatus(const std::string& path) const;

    // Why the listing of `path` failed, as the folder display shows it; empty
    // when it did not fail (or was never asked for). For the status line,
    // which otherwise goes back to "0 items" once the drive falls idle.
    std::string ListingError(const std::string& path) const;

    // Fires on the UI THREAD when a queued listing has arrived (or failed),
    // naming the path that changed. The window refreshes the display from it.
    std::function<void(const std::string& path)> onListingArrived;

    // Fires on the UI THREAD when an upload has gone through, just before
    // onOperationFinished for it: `folder` is the drive folder it went into,
    // `file` the entry it is there (FilerEntry::path). The file is in that
    // folder's listing already - put there from the local file, not asked of
    // the server - so a display refreshed now shows it. The server is asked
    // for the folder once, after the last upload into it of those queued.
    std::function<void(const std::string& folder, const std::string& file)> onUploadLanded;

    // ---- Changing what is on a drive --------------------------------------
    // Queues one change and answers at once: the work happens on the worker,
    // so a slow server never holds the UI thread, and onOperationFinished
    // fires when it is done. `path` is the entry acted on (for MakeDirectory
    // and Upload, the folder to put the new thing in); `argument` is the new
    // name for Rename and MakeDirectory, the local file for Upload, and is
    // ignored by Delete; `isDirectory` is what the caller already knows from
    // the entry, which is what lets the FTP provider pick DELE over RMD
    // without a probe.
    //
    // A change goes ahead of the uploads and downloads still waiting, so a
    // rename typed during a long copy is carried out once the file being
    // sent is in - but never ahead of another change, nor of a transfer of
    // the file or folder it changes (a folder renamed while files are still
    // going into it waits for them).
    //
    // Returns false with a message for what can be refused outright: a path
    // that is not a remote path, a drive that is gone, a provider that cannot
    // write at all (ProviderCapabilities::modify), a name that is really a
    // path, or the drive's own root.
    // Whether files can be put onto the drive `path` is on: the provider's
    // upload capability (a Nextcloud or Dropbox drive takes uploads although
    // it cannot be changed in place). False for a path that is not a remote
    // path or a drive that is gone.
    bool CanUpload(const std::string& path) const;

    // Queues the upload of one local file into the remote folder `remoteFolder`
    // (an ultracloud:// folder path) under the file's own name - or under
    // `remoteName` when one is given, a bare name - and answers at once;
    // onOperationFinished fires for that folder when the server has taken it
    // or refused it. A file already there under that name is replaced: the
    // caller asks first (UltraFilerWindow's name-conflict question). Returns
    // false with a message for what can be refused outright: a path that is
    // not a remote path, a drive that is gone or cannot take uploads, a local
    // path that is not a file (folders are not uploaded - a transfer of a
    // tree is not one provider verb), a name that is really a path.
    bool Upload(const std::string& remoteFolder, const std::string& localFile,
                std::string& error, const std::string& remoteName = std::string());

    // What the cache holds for the folder `path` - fetched in this run, or
    // kept from the last one - without queueing anything. False when it
    // holds nothing for it (never fetched, still on its way, or failed).
    bool CachedListing(const std::string& path, std::vector<FilerEntry>& out) const;

    // Asks the server for the folder `path` again while the display goes on
    // showing what the cache has (a Ready listing becomes Stale until the
    // answer is in), and onListingArrived fires for it then. A fetch already
    // under way is joined rather than repeated; one still waiting in the
    // queue is replaced. For a caller that must know what is there now, not
    // when it was last looked at - the window, before an upload could replace
    // a file that appeared since - and is waiting on the answer: it goes
    // ahead of everything queued, and when the worker is in the middle of an
    // upload or download, which can take minutes, it is fetched beside it on
    // a thread of its own (falling back to the queue if the server will not
    // take a second connection).
    void Revalidate(const std::string& path);

    // The uploads into the folder `path` under way or waiting their turn,
    // added to `entries` as the files they will be - the local file's size
    // and time - where `entries` has nothing of that name. A listing taken
    // while they are on their way does not show them yet (Revalidate fetches
    // one beside a running upload, and ahead of queued ones), and a file
    // dropped meanwhile under one of their names would replace it unasked.
    void AddUploadsUnderWay(const std::string& path, std::vector<FilerEntry>& entries) const;

    // Queues the download of the remote file `remoteFile` into the local
    // folder `localFolder`, under its own name, and answers at once;
    // onOperationFinished fires for `localFolder` when the file is there or
    // the server refused it. The name is settled here rather than on the
    // worker: a file already in that folder is never overwritten, the copy
    // lands beside it as "name (2)", and `savedAs` says which. Returns false
    // with a message for what can be refused outright: a source that is not a
    // remote path, a drive that is gone, a folder (a tree is not one
    // transfer), or a destination that is not a writable local folder.
    bool Download(const std::string& remoteFile, const std::string& localFolder,
                  std::string& savedAs, std::string& error);

    // ---- Preview copies ----------------------------------------------------
    enum class PreviewCopy {
        Ready,      // `localPath` is the copy; show it
        Pending,    // being fetched; onPreviewCopyReady fires when it is in
        Failed,     // `error` says why; asked again only after a Refresh
        TooLarge    // over kRemotePreviewMaxBytes: not fetched for a preview
    };
    // A local copy of the remote file `entry` for the preview pane. Answers
    // at once from the disk cache when the copy is there; otherwise queues
    // the download AHEAD of everything waiting (the user is looking at the
    // selection now) and replaces an earlier preview download that has not
    // started - the selection has moved on from it. Never blocks. On Failed,
    // `failure`, when given, says what kind of failure it was: a file deleted
    // on the server since its folder was listed is NotFound.
    PreviewCopy RequestPreviewCopy(const FilerEntry& entry, std::string& localPath,
                                   std::string& error, RemoteFailure* failure = nullptr);
    // Fires on the UI THREAD when a copy asked for above is in or has
    // failed, naming the remote file. The window asks again, and this time
    // gets Ready (or Failed).
    std::function<void(const std::string& remoteFile)> onPreviewCopyReady;
    // Where the copies live: "remote-previews" under UltraCanvas's per-user
    // cache root (DiskCache::Directory). Empty when there is nowhere
    // writable, which switches previews of remote files off.
    static std::string PreviewCacheDirectory();
    // Where a file opened from a drive in another program is fetched to
    // (UltraFilerWindow::OpenRemoteFile): "remote-opened" beside the preview
    // copies, one folder per file and version (RemotePreviewCacheKey), so a
    // file opened again unchanged is not fetched again. Empty when there is
    // nowhere writable.
    static std::string OpenCopyDirectory();
    // Deletes the open copies nobody has used within the disk cache's usual
    // age - a copy edited since counts as used. Call once per run, before the
    // first copy is fetched.
    static void SweepOpenCopies();

    //
    // `mayExist` is for MakeDirectory only: the folder may be there already
    // (a subfolder of one being merged into), so the worker first asks the
    // drive for the folder it goes in and makes it only when no folder of
    // that name is listed. A folder that is there counts as made - no error,
    // where the server would have refused to make it a second time.
    bool Submit(RemoteOperation operation, const std::string& path,
                const std::string& argument, bool isDirectory,
                std::string& error, bool mayExist = false);

    // Fires on the UI THREAD whenever what the drives are doing changes: a job
    // starting, a transfer moving, the queue draining to Idle. Reported rather
    // than polled, so the window can say what is happening without a timer.
    //
    // A transfer reports often - libcurl counts bytes, not milestones - so the
    // worker thins these down to one every few dozen milliseconds before
    // posting. The last one of a job always gets through.
    std::function<void(const RemoteActivity&)> onActivityChanged;

    // Fires on the UI THREAD when a queued change has finished. `message` is
    // empty on success and carries the provider's reason on failure, and
    // `failure` what kind of failure it was (NoFailure on success);
    // `folderPath` is the folder whose listing changed, already invalidated,
    // so the window can refresh it either way. For a download that folder is
    // the LOCAL one the file landed in - nothing on the drive changed - so a
    // handler that refreshes has to ask which kind of path it was given.
    std::function<void(const std::string& folderPath, const std::string& message,
                       RemoteFailure failure)> onOperationFinished;

    // Fires on the UI THREAD for an upload or a download the user asked for
    // that failed (not a preview copy), just before onOperationFinished for
    // it. True when the window takes the failure on - it asks whether to try
    // again - and onOperationFinished then gets no message for it, so the
    // same failure is not said twice.
    std::function<bool(const RemoteFailedTransfer&)> onTransferFailed;

    // Drops the uploads and downloads still waiting their turn - not the one
    // under way, which ends on its own. The Stop of the Retry / Skip
    // question. How many were dropped.
    std::size_t DropQueuedTransfers();

    // ---- The connection log ------------------------------------------------
    // Every job the worker has run in this session, with its steps and its
    // outcome. Thread-safe; read it from the UI thread at will.
    RemoteConnectionLog& ConnectionLog() { return log_; }
    const RemoteConnectionLog& ConnectionLog() const { return log_; }

    // Fires on the UI THREAD when the connection log has changed: a session
    // started, a line came in, a session ended. Coalesced - many lines in a
    // burst are one call - so a handler can afford to read the whole log.
    std::function<void()> onConnectionLogChanged;

    // A recorder for the account dialog's sign-ins (RemoteSignInLog). Call
    // on the UI thread; the dialog's sign-in thread uses what it returns.
    // `operation` names its sessions in the log: "Add drive" when empty, or
    // what the dialog does instead ("Configure drive").
    std::shared_ptr<RemoteSignInLog> MakeSignInLog(const std::string& operation = std::string());

    // How many subfolder listings are waiting to be fetched ahead. Tests and
    // diagnostics; the UI does not show it - prefetching is meant to be
    // invisible.
    std::size_t PrefetchQueueSize() const;

    // Forgets what is cached, so the next List fetches again.
    void Invalidate(const std::string& path);
    void InvalidateAll();

    // What a Refresh command on the remote folder `path` means: the server is
    // asked for it again, ahead of what is queued, while the display goes on
    // showing what the cache has (Revalidate) - a folder whose listing failed
    // is asked afresh - and a preview in it that failed is tried again when
    // it is next looked at. onListingArrived fires for it when the answer is
    // in.
    void RefreshFolder(const std::string& path);

    // Forgets everything cached of the drive `accountId` - its listings, the
    // failed ones among them, and its previews that failed - so each folder
    // of it is asked of the server afresh. For a drive whose settings were
    // just changed: what the old server, user or password answered is no
    // answer for the new ones.
    void InvalidateDrive(const std::string& accountId);

    // ---- Managing the configured drives ------------------------------------
    // Forgets the configured drive `accountId`: its account and its saved
    // password leave UltraFiler's drive list (UltraCloud's RemoveAccount),
    // and so does everything kept of it here - its listings, the requests and
    // transfers still waiting for it, its fetches ahead and its previews -
    // and the drive list is read again. Nothing on the server is touched. A
    // job the worker is in the middle of for it ends on its own, failing once
    // the account is gone. Works on a drive whose sign-in fails, which is when
    // it is needed most. False with a reason when the drive list cannot be
    // changed; a connected phone or camera is not removed this way - it goes
    // when it is unplugged.
    bool RemoveDrive(const std::string& accountId, std::string& error);

    // The service the shared add-account dialog stores into. Null until
    // Reload() has opened the account store, and always null in a build
    // without UltraCloud. Shared: it keeps its stores alive, so the dialog's
    // sign-in thread can hold it for as long as it runs, after this object
    // is gone if need be.
    std::shared_ptr<UltraCloud::CloudService> Service();

    // The uploads and downloads under way or waiting, the running one first;
    // empty when there are none. What a window asks about before it quits:
    // Stop() ends the running one part way and drops the rest. Preview copies
    // are not among them - nobody asked for those. Any thread.
    std::vector<RemoteTransfer> PendingTransfers() const;

    // Stops the worker: the jobs still queued are dropped, and a transfer
    // under way is called off where it is (UltraNet_SetThreadAbortCheck), so
    // the join takes a second, not as long as a large upload has left to go.
    // Then calls off a sign-in the add-drive dialog is still running and
    // waits up to two seconds for it to end (RemoteSignInLog), and writes
    // the prefetching drives' listings to disk for the next run. Must run
    // before the owner is destroyed - the worker posts into it. Idempotent.
    void Stop();

    // Where the listings are kept between runs: remote-listings.cache in
    // UltraFiler's config directory.
    static std::string DiskCachePath();

private:
    // Stale: read from the disk cache at start-up, and shown as it is until
    // the server has been asked again. `revalidating` says that question has
    // been queued, so a folder scanned twice asks once.
    enum class CacheState { Loading, Ready, Failed, Stale };
    struct CacheEntry {
        CacheState state = CacheState::Loading;
        std::vector<FilerEntry> entries;
        std::string error;
        bool revalidating = false;
        // When this listing was last asked for or fetched, from useCounter_:
        // what decides which listings the disk cache keeps when it is full.
        uint64_t lastUsed = 0;
        // When the server answered with it; unset for one read from the disk
        // cache. A Ready listing older than kRemoteListingFreshFor is shown
        // and asked for again when its folder is listed (List).
        std::chrono::steady_clock::time_point fetchedAt{};
    };

    // One thing for the worker to do. A listing and a change queue together
    // and are carried out in order, which is what makes a delete followed by a
    // refresh behave: the refetch cannot overtake the delete it is showing.
    struct Job {
        bool isListing = true;
        std::string path;
        // Change jobs only.
        RemoteOperation operation = RemoteOperation::Delete;
        std::string argument;
        bool isDirectory = false;
        // A listing fetched ahead rather than asked for: it reports no
        // activity, starts no prefetch of its own (one level only), and a
        // failure is forgotten rather than cached, so opening the folder
        // later asks again and shows the server's answer then.
        bool isPrefetch = false;
        // A Download into the preview cache: `argument` is the ".part" file
        // it is written to and `previewTarget` the name it is renamed to
        // once complete, so the viewer can never be handed half a picture.
        // It changes no folder anybody is looking at, so it ends in
        // onPreviewCopyReady rather than onOperationFinished.
        bool isPreview = false;
        std::string previewTarget;
        // An Upload under a name other than the local file's (Keep both).
        std::string remoteName;
        // A MakeDirectory of a folder that may be there already (Submit).
        bool mayExist = false;
    };

    // How one job ended, for the connection log: the message the window is
    // given, the error class in words, and the transport's diagnostics.
    struct JobOutcome {
        bool failed = false;
        std::string message;
        std::string category;
        std::string diagnostics;
    };

    // Where Submit puts a change in the queue (mutex_ held): ahead of the
    // transfers waiting behind the last change, unless one of them touches
    // what it changes. The .cpp says why.
    std::deque<Job>::iterator ChangeQueuePositionLocked(const Job& change);
    void EnsureWorker();
    void WorkerMain();
    // Starts the connection-log session of `job`, named the way the user
    // knows it (the drive, the operation, the folder or file).
    uint64_t BeginLogSession(const Job& job);
    // Tells the UI thread the log changed, unless a notice is already on its
    // way.
    void NotifyLogChanged();
    friend class RemoteSignInLog;   // writes its sessions on the UI thread
    std::shared_ptr<RemoteSignInTracker> signIns_ =
            std::make_shared<RemoteSignInTracker>();
    // Posts one activity report to the UI thread. `force` sends it even when
    // the thinning interval has not elapsed - used for the first and last
    // report of a job, which are the two nobody may miss.
    void ReportActivity(const RemoteActivity& activity, bool force);
    // Turns the kind of a job into the kind of activity it is.
    static RemoteActivity::Kind ActivityKindFor(const Job& job);
    // Both run on the worker thread and make the actual UltraCloud call.
    // FetchListing answers whether the window should hear about the path
    // (onListingArrived): false for a prefetch that failed with nobody
    // waiting on it. With `recordFailure` false (a listing beside the
    // worker) a failure leaves the cache as it was, says so in `outcome`,
    // and answers false.
    bool FetchListing(const std::string& path, bool isPrefetch, JobOutcome& outcome,
                      bool recordFailure = true);
    // A listing fetched beside a transfer the worker is in the middle of
    // (Revalidate). Started with the lock held; its thread runs
    // SideListingMain and sets `done` as it ends, so the next one started
    // can join it, and Stop() joins any still running.
    void StartSideListingLocked(const std::string& path);
    void SideListingMain(const std::string& path);
    struct SideListing {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done;
    };
    std::vector<SideListing> sideListings_;
    // The folders being fetched that way, so one is fetched once, and those
    // of them a job of the worker changed meanwhile (read again when the
    // listing lands).
    std::unordered_set<std::string> sideListingPaths_;
    std::unordered_set<std::string> sideListingsOverrun_;
    // Records a listing that could not be fetched, with the lock held, and
    // answers the same question.
    bool RecordListingFailureLocked(const std::string& path, bool isPrefetch,
                                    const std::string& error);
    void RunOperation(const Job& job, JobOutcome& outcome);
    // Called with the lock held, after a listing the user asked for arrived:
    // puts its subfolders at the front of the prefetch queue.
    void QueuePrefetchLocked(const std::string& folderPath,
                             const std::vector<FilerEntry>& entries);
    // Takes the next prefetch that is still worth doing, with the lock held.
    // False when there is none.
    bool TakePrefetchLocked(Job& job);
    // The disk cache. Load runs once, from the first Reload that knows the
    // drives; Save once, from Stop.
    void LoadDiskCacheLocked();
    void SaveDiskCache();
    // Whether `accountId` is a configured drive that prefetches. Lock held.
    bool DrivePrefetchesLocked(const std::string& accountId,
                               bool* canModify = nullptr) const;

    // The UltraCloud objects (account store, secret store, service) live
    // here rather than in this header: UltraFiler must build when the module
    // is not, and nothing that includes this file should need its headers.
    struct Impl;
    std::unique_ptr<Impl> impl_;

    mutable std::mutex mutex_;
    std::vector<RemoteDrive> drives_;           // configured, then devices
    std::vector<RemoteDrive> configuredDrives_; // what Reload read
    std::vector<RemoteDrive> deviceDrives_;     // what SetDevices was given
    std::unordered_map<std::string, CacheEntry> cache_;
    std::deque<Job> queue_;
    // Preview copies by remote path: in flight (no entry in the map means
    // "not asked for"), or failed with the reason. A Ready copy needs no
    // entry - the file on disk is the record.
    struct PreviewState {
        bool pending = false;
        std::string localPath;
        std::string error;
        RemoteFailure failure = RemoteFailure::NoFailure;
    };
    std::unordered_map<std::string, PreviewState> previews_;
    // Old copies are swept once per run, before the first is asked for.
    bool previewCacheSwept_ = false;
    // Subfolders waiting to be fetched ahead, newest folder's first, and the
    // same paths as a set so a folder is never queued twice. Only folders not
    // in the cache at all: a listing kept from the last run is checked when
    // its folder is opened. Taken by the
    // worker only when queue_ is empty: a prefetch never makes the user wait
    // for more than the one already on the wire.
    std::deque<std::string> prefetchQueue_;
    std::unordered_set<std::string> prefetchQueued_;
    uint64_t useCounter_ = 0;
    bool diskCacheLoaded_ = false;
    bool diskCacheSaved_ = false;
    // The job the worker is carrying out right now, for ListingStatus: its
    // path (empty between jobs) and when the worker took it off the queue.
    // Written by the worker under the lock.
    std::string activeJobPath_;
    std::chrono::steady_clock::time_point activeJobSince_{};
    // ... and the step its connection is at (RemoteActivity::step), for the
    // same notice.
    std::string activeJobStep_;
    // The upload or download the worker is carrying out, for
    // PendingTransfers; activeIsTransfer_ is false for any other job.
    // Written by the worker under the lock.
    bool activeIsTransfer_ = false;
    // Whether that job is a listing (of activeJobPath_): a Revalidate of the
    // same folder joins it.
    bool activeIsListing_ = false;
    // The local file of that job when it is an upload (into activeJobPath_,
    // as activeTransfer_.name), for AddUploadsUnderWay.
    std::string activeUploadFile_;
    RemoteTransfer activeTransfer_;
    // `job` as PendingTransfers lists it; false for a job that is not an
    // upload or a download the user asked for. Called with the lock held.
    bool DescribeTransferLocked(const Job& job, RemoteTransfer& out) const;
    // A preview copy being downloaded can be called off, on an FTP drive and
    // a cloud drive alike (the worker's UltraNet_SetThreadAbortCheck, asked by
    // every transfer as its bytes move, and the wait out of a service's rate
    // limit): the path it is
    // for and the flag the worker's transfer asks, both set by the worker
    // under the lock for the length of the job (no flag between jobs). The
    // flag says why, which decides what becomes of the copy.
    enum PreviewCancel : int {
        PreviewKeep = 0,       // go on
        PreviewYield = 1,      // the user asked for something else: run that
                               // first, then fetch the copy again
        PreviewSuperseded = 2, // the selection moved on: drop it
        PreviewShutdown = 3    // the window is closing
    };
    std::string activePreviewPath_;
    std::shared_ptr<std::atomic<int>> activePreviewCancel_;
    // Calls the running preview copy off for `why`, unless an earlier reason
    // already did. Under the lock.
    void CancelActivePreviewLocked(PreviewCancel why);
    std::condition_variable cond_;
    std::thread worker_;
    bool shutdown_ = false;
    // Set by Stop(), read by the worker's abort check on every progress
    // callback of the transfer it is running - without the lock.
    std::atomic<bool> stopping_{false};
    // The local paths downloads have been promised but not yet written. A
    // queued download has nothing on the disk to collide with, so without
    // this every file of one name queued together would be given that same
    // free name and the last to land would be the only one kept. A path
    // leaves when its job ends - failed or not, because a failure wrote
    // nothing and the name is free again.
    std::unordered_set<std::string> promisedDownloads_;
    // When the last activity report went out, so a transfer counting bytes
    // does not post one per chunk. Touched only by the worker thread.
    std::chrono::steady_clock::time_point lastActivityPost_{};
    bool workerStarted_ = false;
    // Where RunOperation leaves a provider's refusal for the worker loop to
    // report, and what kind of failure it was. Written and read on the
    // worker thread only, under the lock.
    std::string lastOperationError_;
    RemoteFailure lastOperationFailure_ = RemoteFailure::NoFailure;
    // Drops what is kept of the drive `accountId`: its listings and failed
    // previews, and with `jobs` also its queued requests and fetches ahead.
    // Lock held.
    void ForgetDriveLocked(const std::string& accountId, bool jobs);

    RemoteConnectionLog log_;
    // Set while a "log changed" notice is queued for the UI thread.
    std::atomic<bool> logChangePosted_{false};

    // Neutralises a queued UI-thread callback when this object is gone, the
    // way UltraFilerWindow's probeAlive does for its own posted tasks.
    std::shared_ptr<std::atomic<bool>> alive_ =
            std::make_shared<std::atomic<bool>>(true);
};

} // namespace UltraCanvas
