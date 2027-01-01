// OS/iOS/UltraCanvasiOSFolderAccess.mm
// FolderAccess on iOS: a folder picked with the document picker kept
// reachable across launches as a security-scoped bookmark.
//
// SelectFolder (UltraCanvasiOSNativeDialogs.mm) starts access to the URL the
// picker answered with and hands that URL here (NoteiOSPickedFolder): the
// bookmark has to be made from it, not from a URL rebuilt from its path,
// which carries no grant. Remember stores the bookmark in the app's user
// defaults; Restore resolves each one at the next start, starts access to
// it, and makes it again when iOS says it is stale (the folder was moved or
// renamed). The URLs whose access is open are held for the life of the
// process: access lasts while it is not stopped, and Forget stops it.
// Apple: "Providing access to directories" (UIDocumentPickerViewController,
// minimal bookmarks).
//
// A file iCloud (or another provider) has not put on the device is fetched
// by a coordinated read: NSFileCoordinator makes the provider deliver the
// file before its accessor runs, on a queue of its own, and gives up after
// five minutes. An iCloud file is asked for first as well
// (startDownloadingUbiquitousItemAtURL), which starts the transfer at once.
// DownloadNow waits for that read on the calling (worker) thread, asking the
// operation's Cancel a few times a second; Download runs DownloadNow on a
// queue of its own and answers on the main queue.
// Version: 1.2.0 - DownloadNow: the coordinated read waited for on a worker, with Cancel;
//                  Download built on it; the reasons in the user's language
// Version: 1.1.0 - NeedsDownload and Download: a coordinated read fetches a file not on the device
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasWindow.h"      // before the iOS window header, which builds on it
#include "UltraCanvasiOSWindow.h"   // NoteiOSPickedFolder
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

#import <Foundation/Foundation.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {

    // The tables are s_*, not g_*: GLib (reached through the core's headers)
    // defines g_open as a macro for open().

    // Where the bookmarks are kept: an array of data, in the order they were
    // remembered.
    NSString* const kDefaultsKey = @"UltraCanvasFolderAccess";

    // The URLs the picker answered with this launch, by path (their access
    // started by SelectFolder).
    NSMutableDictionary<NSString*, NSURL*>* s_pickedFolders = nil;
    // The remembered folders: path -> URL with access started, path ->
    // bookmark, and the paths in order.
    NSMutableDictionary<NSString*, NSURL*>* s_openFolders = nil;
    NSMutableDictionary<NSString*, NSData*>* s_bookmarks = nil;
    NSMutableArray<NSString*>* s_order = nil;
    bool s_restored = false;

    void EnsureTables() {
        if (s_openFolders) return;
        s_pickedFolders = [NSMutableDictionary dictionary];
        s_openFolders = [NSMutableDictionary dictionary];
        s_bookmarks = [NSMutableDictionary dictionary];
        s_order = [NSMutableArray array];
    }

    // The path as SelectFolder gives it (UTF-8, the file system's form).
    NSString* PathKey(NSURL* url) {
        const char* path = url.isFileURL ? url.path.fileSystemRepresentation : nullptr;
        return (path && *path) ? [NSString stringWithUTF8String:path] : nil;
    }

    NSString* ToNS(const std::string& text) {
        NSString* value = [NSString stringWithUTF8String:text.c_str()];
        return value ? value : @"";
    }

    NSData* MakeBookmark(NSURL* url) {
        NSError* error = nil;
        NSData* data = [url bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark
                     includingResourceValuesForKeys:nil
                                      relativeToURL:nil
                                              error:&error];
        if (!data) {
            debugOutput << "UltraCanvas iOS: no bookmark for " << url.path.UTF8String << ": "
                        << error.localizedDescription.UTF8String << std::endl;
        }
        return data;
    }

    void Save() {
        NSMutableArray<NSData*>* list = [NSMutableArray array];
        for (NSString* path in s_order) {
            NSData* data = s_bookmarks[path];
            if (data) [list addObject:data];
        }
        [[NSUserDefaults standardUserDefaults] setObject:list forKey:kDefaultsKey];
    }

} // namespace

namespace UltraCanvas {

    void NoteiOSPickedFolder(void* url) {
        @autoreleasepool {
            EnsureTables();
            NSURL* picked = (__bridge NSURL*)url;
            NSString* key = picked ? PathKey(picked) : nil;
            if (key) s_pickedFolders[key] = picked;
        }
    }

namespace FolderAccess {

    bool Supported() { return true; }

    bool Remember(const std::string& path) {
        @autoreleasepool {
            EnsureTables();
            NSString* key = ToNS(path);
            if (s_bookmarks[key]) return true;   // remembered already
            NSURL* url = s_pickedFolders[key] ?: s_openFolders[key];
            if (!url) {
                debugOutput << "UltraCanvas iOS: FolderAccess::Remember: " << path
                            << " was not picked in this launch" << std::endl;
                return false;
            }
            NSData* data = MakeBookmark(url);
            if (!data) return false;
            s_bookmarks[key] = data;
            s_openFolders[key] = url;
            [s_order addObject:key];
            Save();
            return true;
        }
    }

    void Forget(const std::string& path) {
        @autoreleasepool {
            EnsureTables();
            NSString* key = ToNS(path);
            NSURL* url = s_openFolders[key] ?: s_pickedFolders[key];
            if (url) [url stopAccessingSecurityScopedResource];
            [s_openFolders removeObjectForKey:key];
            [s_pickedFolders removeObjectForKey:key];
            const bool known = s_bookmarks[key] != nil;
            [s_bookmarks removeObjectForKey:key];
            [s_order removeObject:key];
            if (known) Save();
        }
    }

    std::vector<std::string> Restore() {
        std::vector<std::string> paths;
        @autoreleasepool {
            EnsureTables();
            if (!s_restored) {
                s_restored = true;
                bool changed = false;
                NSArray* stored = [[NSUserDefaults standardUserDefaults] arrayForKey:kDefaultsKey];
                for (id item in stored) {
                    if (![item isKindOfClass:[NSData class]]) { changed = true; continue; }
                    NSData* data = item;
                    BOOL stale = NO;
                    NSError* error = nil;
                    NSURL* url = [NSURL URLByResolvingBookmarkData:data
                                                           options:0
                                                     relativeToURL:nil
                                               bookmarkDataIsStale:&stale
                                                             error:&error];
                    NSString* key = url ? PathKey(url) : nil;
                    if (!key) {
                        // Deleted, or its provider is gone: nothing to come back to.
                        debugOutput << "UltraCanvas iOS: a remembered folder is gone: "
                                    << (error ? error.localizedDescription.UTF8String : "no path")
                                    << std::endl;
                        changed = true;
                        continue;
                    }
                    if (s_bookmarks[key]) { changed = true; continue; }   // twice
                    if (![url startAccessingSecurityScopedResource]) {
                        // Kept: a provider that is not ready (an account
                        // signed out, a server away) may answer next time.
                        debugOutput << "UltraCanvas iOS: no access to " << key.UTF8String
                                    << " this time" << std::endl;
                    }
                    if (stale) {
                        if (NSData* fresh = MakeBookmark(url)) data = fresh;
                        changed = true;
                    }
                    s_openFolders[key] = url;
                    s_bookmarks[key] = data;
                    [s_order addObject:key];
                }
                if (changed) Save();
            }
            for (NSString* key in s_order) paths.emplace_back(key.UTF8String);
        }
        return paths;
    }

    bool NeedsDownload(const std::string& path) {
        @autoreleasepool {
            NSString* nsPath = ToNS(path);
            if (nsPath.length == 0) return false;
            NSFileManager* files = [NSFileManager defaultManager];
            // iCloud's stand-in beside it: ".<name>.icloud".
            if (![files fileExistsAtPath:nsPath] &&
                [files fileExistsAtPath:ToNS(CloudPlaceholderPath(path))])
                return true;
            // A provider that lists the file under its own name but has not
            // fetched it: the ubiquitous-item status says so.
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            NSString* status = nil;
            if ([url getResourceValue:&status forKey:NSURLUbiquitousItemDownloadingStatusKey error:nil] &&
                status && ![status isEqualToString:NSURLUbiquitousItemDownloadingStatusCurrent])
                return true;
            return false;
        }
    }

    bool DownloadNow(const std::string& path, std::string& error,
                     const std::function<bool()>& cancelled) {
        error.clear();
        // A provider that never answers (offline, a server away) must not
        // hold a copy, or an open, for ever.
        constexpr auto kGiveUpAfter = std::chrono::minutes(5);
        @autoreleasepool {
            NSURL* url = [NSURL fileURLWithPath:ToNS(path)];
            // Started at once for an iCloud file; an error only means it is
            // not one, and the coordinated read below still fetches it.
            [[NSFileManager defaultManager] startDownloadingUbiquitousItemAtURL:url error:nil];
            NSFileCoordinator* coordinator = [[NSFileCoordinator alloc] initWithFilePresenter:nil];
            __block bool ok = false;
            __block NSString* reason = nil;
            dispatch_semaphore_t finished = dispatch_semaphore_create(0);
            dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                NSError* failure = nil;
                [coordinator coordinateReadingItemAtURL:url
                                                options:0
                                                  error:&failure
                                             byAccessor:^(NSURL* readable) {
                    ok = [[NSFileManager defaultManager] isReadableFileAtPath:readable.path];
                }];
                if (!ok && failure) reason = [failure.localizedDescription copy];
                dispatch_semaphore_signal(finished);
            });
            // Waits in short steps, so Cancel and the time limit are heard;
            // after a cancel it still waits for the read to end, which the
            // cancel makes it do at once.
            const auto giveUp = std::chrono::steady_clock::now() + kGiveUpAfter;
            bool stopped = false, timedOut = false;
            while (dispatch_semaphore_wait(finished,
                                           dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC)) != 0) {
                if (stopped) continue;
                if (cancelled && cancelled()) {
                    stopped = true;
                } else if (std::chrono::steady_clock::now() > giveUp) {
                    stopped = timedOut = true;
                }
                if (stopped) [coordinator cancel];
            }
            if (ok) return true;
            if (timedOut)
                error = Tr("No answer from the file's provider in five minutes.");
            else if (stopped)
                error = Tr("cancelled");
            else if (reason)
                error = reason.UTF8String;
            else
                error = Tr("The file could not be downloaded.");
            return false;
        }
    }

    void Download(const std::string& path,
                  std::function<void(bool ok, const std::string& error)> done) {
        auto callback = std::make_shared<std::function<void(bool, const std::string&)>>(
                std::move(done));
        const std::string file = path;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            std::string why;
            const bool ok = DownloadNow(file, why);
            dispatch_async(dispatch_get_main_queue(), ^{
                if (*callback) (*callback)(ok, why);
            });
        });
    }

} // namespace FolderAccess
} // namespace UltraCanvas
