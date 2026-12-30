// Apps/UltraMail/engine/UltraMailSyncEngine.h
// The headless sync engine: drives an IMAP-class mailbox (UltraNet's
// IMailboxProtocolPlugin) into the LocalStore. It lists folders, fetches new
// envelopes incrementally, optionally caches raw message bodies as .eml files
// (for the reading view + attachments via MimeCodec), and mirrors flag changes
// to the server.
//
// It is driven synchronously on the caller's thread; the app runs it on a
// per-account worker and marshals results to the UI. Because it depends only on
// the IMailboxProtocolPlugin interface, it is fully testable with a fake
// mailbox — no live server required.
// Version: 0.9.0 - a folder's refresh brings the bodies of the newest messages only
//                  (kBodiesWithCheck); DownloadHistory brings the others, in
//                  portions, so checks for new mail run beside it;
//                  SyncStats::foldersAdded, bodiesLeft
// Version: 0.8.0 - CacheDirectoryOf: a trailing '.' or space, a Windows device
//                  name and the characters that make two spellings of a name
//                  for macOS are escapes too (~t ~n ~z ~x, the last from the
//                  UCD's NFC quick check); .layout-4
// Version: 0.7.0 - CacheDirectoryOf escapes '_', '\', ':' and the characters
//                  Windows refuses, so "a/b" and "a_b" no longer share a
//                  directory; MigrateBodyCache moves both earlier layouts
// Version: 0.6.0 - CacheDirectoryOf / FolderOfCacheDirectory / MigrateBodyCache:
//                  folders whose names differ only in case no longer share a
//                  body directory on Windows and macOS
// Version: 0.5.0 - CreateFolder / DeleteFolder
// Version: 0.4.0 - RescanStaleVerdicts (verdicts of older rules scanned again)
// Version: 0.3.0 - SyncFolders: the server's separator kept, folders it no
//                  longer lists dropped
// Version: 0.2.0 - RefreshFolder: new mail, the reconcile with the server's
//                  list, and the mail an incremental fetch can no longer reach
//                  (skipped by an interrupted sync, stored blank, or below a
//                  stale highest UID); a cache whose UIDs the mailbox has not
//                  handed out yet (UIDNEXT) is dropped like a UIDVALIDITY change
// Version: 0.1.0 (Phase 2)
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailTypes.h"
#include "UltraMailLocalStore.h"

#include <UltraNet/UltraNetPlugins.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace UltraMail {

struct SyncStats {
    int folders  = 0;   // folders upserted
    int foldersAdded = 0;     // of them, those the store did not know before
    int foldersRemoved = 0;   // folders the server no longer lists, dropped with their mail
    // The folder asked for could not be opened because the server no longer
    // has it (deleted or renamed there); it was dropped. Not a failure.
    bool folderGone = false;
    int messages = 0;   // envelopes upserted
    int bodies   = 0;   // full bodies fetched + cached
    int bodiesLeft = 0; // bodies of new messages a refresh left to DownloadHistory
    int reconciled = 0; // existing messages whose flags were corrected from server
    int expunged   = 0; // local messages dropped because the server no longer has them
    int bodiesRemoved = 0; // cached .eml files deleted with them, or left over from before
    int repaired   = 0; // messages the server lists that the store lacked (or held blank)
    // What the server's STATUS said the folder holds; -1 when it was not read.
    int serverMessages = -1;
    // The folder's cache was dropped and fetched again: the server renumbered
    // the mailbox, or the cache held UIDs the mailbox has not handed out.
    bool cacheReset = false;
};

struct SyncOutcome {
    bool        ok = true;
    std::string message;
    SyncStats   stats;
    // On a network failure, the connection chain the plug-in reported
    // (UltraNetResult::diagnostics): component, server, TLS, libraries, roots.
    std::string diagnostics;
    // Why it failed, as UltraNet classified it (Success when ok, Unknown for
    // a failure that did not come from UltraNet). The app reads it to tell
    // "the network is not there" from "the server said no".
    UltraNetResultCode code = UltraNetResultCode::Ok;

    explicit operator bool() const { return ok; }
    static SyncOutcome Fail(const std::string& m) {
        return SyncOutcome{false, m, {}, {}, UltraNetResultCode::Unknown};
    }
    static SyncOutcome Fail(const UltraNetResult& r) {
        return SyncOutcome{false, r.message, {}, r.diagnostics, r.code};
    }

    // True when the failure means the server could not be reached at all -
    // no name resolution, no route, nobody listening, or the connection timed
    // out - which right after boot, or on a laptop between two networks,
    // usually means the network is not up yet rather than that anything is
    // wrong with the account. A failure the server itself produced (a rejected
    // password, an untrusted certificate, a refused mailbox) is never this.
    bool NetworkUnreachable() const {
        switch (code) {
            case UltraNetResultCode::HostNotFound:
            case UltraNetResultCode::ConnectionRefused:
            case UltraNetResultCode::ConnectionReset:
            case UltraNetResultCode::ConnectionTimeout:
            case UltraNetResultCode::Timeout:
                return !ok;
            default:
                return false;
        }
    }
};

class SyncEngine {
public:
    // `emlDir` is the root under which raw message bodies are cached
    // (emlDir/<accountId>/<folder>/<uid>.eml).
    SyncEngine(LocalStore& store, IMailboxProtocolPlugin& mailbox, std::string emlDir)
        : store_(store), mailbox_(mailbox), emlDir_(std::move(emlDir)) {}

    // LIST folders on the server and upsert them for the account (with role
    // detection and the hierarchy separator carried through from the
    // plug-in). A folder stored before that the list no longer names - deleted
    // or renamed on the server - is dropped with its messages and cached
    // bodies; never on an empty list, and never INBOX.
    SyncOutcome SyncFolders(const std::string& accountId,
                            const std::string& serverUrl,
                            const UltraNetMailOptions& options);

    // After `folder` could not be opened: read the folder list again (which
    // drops a folder the server no longer names) and say whether the folder is
    // still there. True when the list cannot be read - only a list that no
    // longer names it says it is gone.
    bool FolderStillListed(const std::string& accountId, const std::string& folder,
                           const std::string& serverUrl, const UltraNetMailOptions& options);

    // Fetch envelopes with UID greater than the highest already stored, upsert
    // them, and — when fetchBodies is true — cache each new message's raw body.
    // `onMessageStored`, when set, is invoked (on the caller's thread) with each
    // decoded envelope right after it is upserted, so a caller can stream new
    // messages into the UI as their headers arrive instead of waiting for the
    // whole mailbox. Bodies are still fetched in one batch afterwards, newest
    // first; with `maxBodies` only that many, the others counted in
    // SyncStats::bodiesLeft.
    SyncOutcome SyncMessages(const std::string& accountId,
                             const std::string& folder,
                             const std::string& serverUrl,
                             const UltraNetMailOptions& options,
                             bool fetchBodies = false,
                             const std::function<void(const MessageEnvelope&)>& onMessageStored = {},
                             int maxBodies = 0);

    // How many bodies a refresh of a folder downloads itself. A first sync of
    // a large mailbox took them all, minutes or hours of them, and for that
    // long the account counted as "being checked": no new mail was looked
    // for, and its counts stayed those of the start.
    static constexpr int kBodiesWithCheck = 100;
    // How many DownloadHistory asks the server for at a time - each request
    // costs a few round trips - and after how many it says so.
    static constexpr int kBodiesPerRequest = 300;
    static constexpr int kBodiesPerPortion = 50;

    // The whole refresh of one folder, what a sync runs for it: new mail
    // (SyncMessages), then the reconcile with the server's full list
    // (ReconcileFlags: read state, mail gone from the server), then the
    // envelopes (and, with fetchBodies, bodies) of every message the server
    // lists that the store does not hold or holds blank (FetchMissing) - mail
    // an incremental fetch by the highest UID can never reach again. Of the
    // bodies it takes the newest kBodiesWithCheck; when more are missing
    // (SyncStats::bodiesLeft), DownloadHistory brings them. Fails only when
    // the new-mail step fails; the reconcile and the repair are best-effort.
    SyncOutcome RefreshFolder(const std::string& accountId,
                              const std::string& folder,
                              const std::string& serverUrl,
                              const UltraNetMailOptions& options,
                              bool fetchBodies = false,
                              const std::function<void(const MessageEnvelope&)>& onMessageStored = {});

    // Fetch and store the envelopes of the named messages (newest first), and
    // with fetchBodies their bodies; `onMessageStored` as for SyncMessages.
    // A UID the server no longer has is skipped.
    SyncOutcome FetchMissing(const std::string& accountId,
                             const std::string& folder,
                             const std::vector<uint32_t>& uids,
                             const std::string& serverUrl,
                             const UltraNetMailOptions& options,
                             bool fetchBodies = false,
                             const std::function<void(const MessageEnvelope&)>& onMessageStored = {},
                             int maxBodies = 0);

    // Download the bodies the cache lacks of all the folder's messages, newest
    // first, a portion at a time - the history of an account just added, or
    // what an earlier run was cut off from. It holds up nothing: a check for
    // new mail, a message being opened run beside it, and what they bring is
    // not fetched again. After each portion `onPortion` gets the messages
    // whose bodies are there now and how many are still to come; `stop` is
    // asked before each message is stored and ends the download (the account
    // was removed). Fails when the server does; what is missing then is found
    // again by the next call.
    SyncOutcome DownloadHistory(const std::string& accountId, const std::string& folder,
                                const std::string& serverUrl, const UltraNetMailOptions& options,
                                const std::function<void(const std::vector<int64_t>& uids, int left)>& onPortion = {},
                                const std::function<bool()>& stop = {});

    // The folder's messages whose bodies are not in the cache, newest first.
    std::vector<int64_t> UidsWithoutBody(const std::string& accountId,
                                         const std::string& folder) const;

    // Download the bodies the cache lacks for the folder's newest `limit`
    // messages: a body whose download failed (FetchMessageBodies is best-
    // effort) was otherwise never fetched again, and the reading pane said
    // "not downloaded yet" for good. Returns how many were cached.
    int FetchMissingBodies(const std::string& accountId, const std::string& folder,
                           const std::string& serverUrl, const UltraNetMailOptions& options,
                           int limit = 100);

    // Fetch and cache one message body; returns the .eml path (empty on failure).
    std::string FetchBody(const std::string& accountId, const std::string& folder,
                          int64_t uid, const std::string& serverUrl,
                          const UltraNetMailOptions& options);

    // Path where a message body is (or would be) cached; same as the free
    // CachedBodyPath below.
    std::string BodyPath(const std::string& accountId, const std::string& folder,
                         int64_t uid) const;

    // Write a raw message body to its cache path; returns the path (empty on
    // failure or empty input). Shared by FetchBody and the batched body sync.
    std::string WriteBody(const std::string& accountId, const std::string& folder,
                          int64_t uid, const std::string& raw) const;

    // Count the attachments of cached bodies that have no count yet (at most
    // `limit`, newest first) - for mail downloaded before counting existed.
    // Runs at the end of SyncMessages. Returns how many were counted.
    int CountStoredAttachments(const std::string& accountId, const std::string& folder,
                               int limit = 300);

    // Scan again the cached bodies whose verdict came from older rules
    // (kThreatRulesRevision; at most `limit`, newest first), so the list's
    // badges follow the current rules without each message being opened.
    // Runs beside CountStoredAttachments. Returns how many were re-scanned.
    int RescanStaleVerdicts(const std::string& accountId, const std::string& folder,
                            int limit = 300);

    // Set/clear a flag on the server (UID STORE) and in the local index.
    SyncOutcome SetFlag(const std::string& accountId, const std::string& folder,
                        int64_t uid, uint32_t ultramailFlag, bool set,
                        const std::string& serverUrl,
                        const UltraNetMailOptions& options);

    // Reconcile the read/deleted state of messages already stored for a folder
    // with the server (UID FETCH 1:* (FLAGS)): correct flags that were changed on
    // another client and expunge locally-held messages the server no longer
    // lists. New UIDs are left to SyncMessages. Non-fatal: if the server flag
    // list cannot be fetched (unsupported backend or a transient error), nothing
    // is expunged and the call still reports success. `missing`, when given,
    // receives the UIDs the server listed that the store does not hold (empty
    // when the server's list could not be read).
    SyncOutcome ReconcileFlags(const std::string& accountId, const std::string& folder,
                               const std::string& serverUrl,
                               const UltraNetMailOptions& options,
                               std::vector<uint32_t>* missing = nullptr);

    // Drop a message from the local index AND its cached body - the two always
    // go together, or the body cache only ever grows (and another reader of it,
    // such as EmailCleaner, keeps finding mail that is gone). Local only.
    UltraDbResult ForgetMessage(const std::string& accountId, const std::string& folder,
                                int64_t uid);

    // Delete the cached bodies of a folder the index no longer holds, with a
    // UID no higher than `maxUid` - bodies left behind by versions that dropped
    // only the index row. The bound keeps a body a concurrent sync is writing
    // (always a newer, higher UID) safe. Returns how many were deleted.
    int PruneBodies(const std::string& accountId, const std::string& folder,
                    const std::unordered_set<int64_t>& keep, int64_t maxUid);

    // Move a message to another folder on the server (UID MOVE) and drop it from
    // the local index for the source folder — used by Delete (to Trash) and Junk
    // (to the Junk mailbox). Its cached body goes too.
    SyncOutcome MoveMessage(const std::string& accountId, const std::string& srcFolder,
                            int64_t uid, const std::string& dstFolder,
                            const std::string& serverUrl,
                            const UltraNetMailOptions& options);

    // Make `folder` on the server (CREATE; its full name in wire form, see
    // NewFolderName) and read the folder list again, so it enters the tree.
    SyncOutcome CreateFolder(const std::string& accountId, const std::string& folder,
                             const std::string& serverUrl, const UltraNetMailOptions& options);

    // Delete `folder` and the mail in it on the server (DELETE), then drop it
    // here - its messages and cached bodies with it - and read the folder list
    // again. Never INBOX.
    SyncOutcome DeleteFolder(const std::string& accountId, const std::string& folder,
                             const std::string& serverUrl, const UltraNetMailOptions& options);

private:
    // Downloads the bodies of `uids`, newest first and all in one batch over
    // one connection; with `maxBodies` only that many, the others counted in
    // stats.bodiesLeft.
    void FetchBodies(const std::string& accountId, const std::string& folder,
                     std::vector<uint32_t> uids, const std::string& serverUrl,
                     const UltraNetMailOptions& options, int maxBodies, SyncStats& stats);

    // Deletes the cached bodies of `folder`: its whole directory.
    void RemoveFolderBodies(const std::string& accountId, const std::string& folder);

    // An envelope from the server as the store keeps it (decoded headers,
    // parsed date, local flags).
    MessageEnvelope ToStored(const std::string& accountId, const std::string& folder,
                             const UltraNetMailEnvelope& e) const;

    LocalStore&             store_;
    IMailboxProtocolPlugin& mailbox_;
    std::string             emlDir_;
};

// Path where a message body is (or would be) cached under `emlDir`
// (emlDir/<accountId>/<CacheDirectoryOf(folder)>/<uid>.eml), for callers
// without a SyncEngine.
std::string CachedBodyPath(const std::string& emlDir, const std::string& accountId,
                           const std::string& folder, int64_t uid);

// The directory a folder's bodies are cached in, one per folder name, also
// where the file system ignores case (Windows, macOS) or the Unicode
// normalization form (macOS), and one Windows can make:
//   - '/' as '_' ("[Gmail]/All Mail" -> "[Gmail]_All Mail");
//   - '~', a literal '_', '\', ':' and the characters Windows refuses in a
//     name as a '~' and a letter: ~~ ~u ~r ~k, and * ~s, ? ~q, " ~w, < ~l,
//     > ~g, | ~p ("a_b" -> "a~ub");
//   - a trailing '.' or space, which Windows drops, as ~t or ~n ("Notes."
//     -> "Notes~t", "." -> "~t");
//   - a character that could keep the name from being in Unicode NFC - one
//     whose NFC quick check is No or Maybe (the Ohm sign, a combining accent,
//     an Indic vowel sign, a Hangul medial vowel) or with a non-zero
//     combining class - as ~x and six hex digits of its code ("u" + U+0308
//     -> "u~x000308"); every directory name is then NFC, and two different
//     NFC names are never one name to macOS (UltraMailNfcEscapeTable.h);
//   - a name not in title case followed by '~' and a hex mask of the letters
//     whose case differs from it ("work" -> "work~1");
//   - a Windows device name (CON, PRN, AUX, NUL, COM1-9, LPT1-9, CONIN$,
//     CONOUT$, also before a '.') broken up by ~z after its first letter
//     ("CON" -> "C~zON", "Nul.Txt" -> "N~zul.Txt").
// A name in title case with none of those characters is its own directory
// ("Sent Items", "INBOX", "INBOX.Drafts", "Entwürfe"); an empty name is INBOX's.
std::string CacheDirectoryOf(const std::string& folder);
// The folder name a cache directory reads as: '_' as '/', the escapes undone
// (~z as nothing, ~x as its character), the case mask left out ("work~1" ->
// "work", "a~ub" -> "a_b", "[Gmail]_Bin" -> "[Gmail]/Bin", "C~zON" -> "CON") -
// for reading a name back from the directory alone, as EmailCleaner does.
std::string FolderOfCacheDirectory(const std::string& directory);
// Moves the body directories earlier versions made - the name with '/', '\'
// and ':' as '_' (which "a/b" and "a_b", and case twins, shared), that with
// only the case mask, and that without the escapes of a trailing dot or
// space, a device name or a decomposed character - to CacheDirectoryOf's,
// for every folder `store` knows, once per `emlDir` (a ".layout-4" file marks
// it done; a move that fails is tried again at the next call). From a
// directory two folders shared, each takes only its own bodies, and one both
// had under the same number is deleted - to be downloaded again. Returns how
// many directories were moved.
int MigrateBodyCache(const std::string& emlDir, const LocalStore& store);

} // namespace UltraMail
