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
// Version: 1.0.0
// Last Modified: 2026-12-10
// Author: UltraCanvas Framework

#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasWindow.h"      // before the iOS window header, which builds on it
#include "UltraCanvasiOSWindow.h"   // NoteiOSPickedFolder
#include "UltraCanvasDebug.h"

#import <Foundation/Foundation.h>

#include <string>
#include <vector>

namespace {

    // Where the bookmarks are kept: an array of data, in the order they were
    // remembered.
    NSString* const kDefaultsKey = @"UltraCanvasFolderAccess";

    // The URLs the picker answered with this launch, by path (their access
    // started by SelectFolder).
    NSMutableDictionary<NSString*, NSURL*>* g_picked = nil;
    // The remembered folders: path -> URL with access started, path ->
    // bookmark, and the paths in order.
    NSMutableDictionary<NSString*, NSURL*>* g_open = nil;
    NSMutableDictionary<NSString*, NSData*>* g_bookmarks = nil;
    NSMutableArray<NSString*>* g_order = nil;
    bool g_restored = false;

    void EnsureTables() {
        if (g_open) return;
        g_picked = [NSMutableDictionary dictionary];
        g_open = [NSMutableDictionary dictionary];
        g_bookmarks = [NSMutableDictionary dictionary];
        g_order = [NSMutableArray array];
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
        for (NSString* path in g_order) {
            NSData* data = g_bookmarks[path];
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
            if (key) g_picked[key] = picked;
        }
    }

namespace FolderAccess {

    bool Supported() { return true; }

    bool Remember(const std::string& path) {
        @autoreleasepool {
            EnsureTables();
            NSString* key = ToNS(path);
            if (g_bookmarks[key]) return true;   // remembered already
            NSURL* url = g_picked[key] ?: g_open[key];
            if (!url) {
                debugOutput << "UltraCanvas iOS: FolderAccess::Remember: " << path
                            << " was not picked in this launch" << std::endl;
                return false;
            }
            NSData* data = MakeBookmark(url);
            if (!data) return false;
            g_bookmarks[key] = data;
            g_open[key] = url;
            [g_order addObject:key];
            Save();
            return true;
        }
    }

    void Forget(const std::string& path) {
        @autoreleasepool {
            EnsureTables();
            NSString* key = ToNS(path);
            NSURL* url = g_open[key] ?: g_picked[key];
            if (url) [url stopAccessingSecurityScopedResource];
            [g_open removeObjectForKey:key];
            [g_picked removeObjectForKey:key];
            const bool known = g_bookmarks[key] != nil;
            [g_bookmarks removeObjectForKey:key];
            [g_order removeObject:key];
            if (known) Save();
        }
    }

    std::vector<std::string> Restore() {
        std::vector<std::string> paths;
        @autoreleasepool {
            EnsureTables();
            if (!g_restored) {
                g_restored = true;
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
                    if (g_bookmarks[key]) { changed = true; continue; }   // twice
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
                    g_open[key] = url;
                    g_bookmarks[key] = data;
                    [g_order addObject:key];
                }
                if (changed) Save();
            }
            for (NSString* key in g_order) paths.emplace_back(key.UTF8String);
        }
        return paths;
    }

} // namespace FolderAccess
} // namespace UltraCanvas
