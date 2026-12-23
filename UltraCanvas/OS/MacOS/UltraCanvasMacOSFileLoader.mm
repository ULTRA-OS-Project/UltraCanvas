// OS/MacOS/UltraCanvasMacOSFileLoader.mm
// macOS implementation of UltraCanvasFileLoader::NotifyRecentFile and
// ListSystemRecentFiles.
// NotifyRecentFile registers the file with NSDocumentController so it appears
// in Apple menu > Recent Items > Documents and the app's Dock menu.
// ListSystemRecentFiles asks Spotlight for everything with a "last used" date
// (kMDItemLastUsedDate) in the last 90 days - the query behind Finder's
// Recents, and the one list on macOS that holds what every program opened:
// the Apple menu's own recent items are kept in a store an application is
// not given. The query runs synchronously through the MDQuery C interface,
// which needs no run loop of the caller's and so answers on a worker thread.
// Core Foundation objects are released by hand here, so the file reads the
// same with and without ARC.
// Version: 1.1.0 - ListSystemRecentFiles: Spotlight's "last used", newest first
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

#if defined(__APPLE__)

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>

#include <algorithm>
#include <cstring>

namespace UltraCanvas {

    namespace {

        // The path in UTF-8, character for character as Spotlight has it -
        // which is how the volume spells the name. Deliberately not the
        // "file system representation": that one decomposes every accented
        // letter, and on APFS a name written precomposed stays precomposed,
        // so the decomposed spelling would be a second string for the same
        // file wherever paths are compared.
        std::string Utf8PathOf(CFStringRef path) {
            if (!path) return std::string();
            const CFIndex capacity = CFStringGetMaximumSizeForEncoding(
                    CFStringGetLength(path), kCFStringEncodingUTF8) + 1;
            if (capacity <= 1) return std::string();
            std::string out(static_cast<size_t>(capacity), '\0');
            if (!CFStringGetCString(path, out.data(), capacity, kCFStringEncodingUTF8))
                return std::string();
            out.resize(std::strlen(out.c_str()));
            return out;
        }

        // One result of the query, before its path is asked for: asking is
        // the expensive part, so the results are ordered and cut by date
        // first.
        struct RecentHit {
            CFIndex index = 0;
            double  usedEpoch = 0;
        };

        // A plain folder or a volume. An application bundle is a directory on
        // disk too, but not a folder to Spotlight ("com.apple.package") - it
        // is listed as the application it is.
        bool IsFolderItem(MDItemRef item) {
            CFTypeRef tree = MDItemCopyAttribute(item, kMDItemContentTypeTree);
            if (!tree) return false;
            bool folder = false;
            if (CFGetTypeID(tree) == CFArrayGetTypeID()) {
                CFArrayRef types = static_cast<CFArrayRef>(tree);
                const CFRange all = CFRangeMake(0, CFArrayGetCount(types));
                folder = CFArrayContainsValue(types, all, CFSTR("public.folder")) ||
                         CFArrayContainsValue(types, all, CFSTR("public.volume"));
            }
            CFRelease(tree);
            return folder;
        }

    } // namespace

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string& filePath) {
        if (filePath.empty()) return;

        @autoreleasepool {
            NSString* nsPath = [NSString stringWithUTF8String:filePath.c_str()];
            if (!nsPath) return;

            NSURL* url = [NSURL fileURLWithPath:nsPath];
            if (!url) return;

            [[NSDocumentController sharedDocumentController]
                noteNewRecentDocumentURL:url];
        }
    }

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t maxItems) {
        std::vector<SystemRecentFile> recent;

        // Naming the date as a sorting attribute makes the query keep its
        // value for every result, so reading it back below is a lookup, not
        // a question to the metadata store per file.
        const void* sortKeys[] = { kMDItemLastUsedDate };
        CFArrayRef sorting = CFArrayCreate(kCFAllocatorDefault, sortKeys, 1,
                                           &kCFTypeArrayCallBacks);
        MDQueryRef query = MDQueryCreate(kCFAllocatorDefault,
                CFSTR("kMDItemLastUsedDate >= $time.today(-90)"), nullptr, sorting);
        if (sorting) CFRelease(sorting);
        if (!query) return recent;

        // This Mac's own volumes: a network volume answers slowly, and what
        // was used there is listed while it is mounted and indexed anyway.
        const void* scopeKeys[] = { kMDQueryScopeComputer };
        CFArrayRef scopes = CFArrayCreate(kCFAllocatorDefault, scopeKeys, 1,
                                          &kCFTypeArrayCallBacks);
        if (scopes) {
            MDQuerySetSearchScope(query, scopes, 0);
            CFRelease(scopes);
        }

        // Synchronous: returns once everything on disk has been gathered.
        if (!MDQueryExecute(query, kMDQuerySynchronous)) {
            CFRelease(query);
            return recent;
        }
        MDQueryStop(query);

        const CFIndex count = MDQueryGetResultCount(query);
        std::vector<RecentHit> hits;
        hits.reserve(static_cast<size_t>(count > 0 ? count : 0));
        for (CFIndex i = 0; i < count; ++i) {
            CFTypeRef used = static_cast<CFTypeRef>(
                    MDQueryGetAttributeValueOfResultAtIndex(query, kMDItemLastUsedDate, i));
            if (!used || CFGetTypeID(used) != CFDateGetTypeID()) continue;
            RecentHit hit;
            hit.index = i;
            hit.usedEpoch = CFDateGetAbsoluteTime(static_cast<CFDateRef>(used)) +
                            kCFAbsoluteTimeIntervalSince1970;
            hits.push_back(hit);
        }
        std::stable_sort(hits.begin(), hits.end(),
                [](const RecentHit& a, const RecentHit& b) {
                    return a.usedEpoch > b.usedEpoch;
                });

        recent.reserve(maxItems > 0 ? std::min(maxItems, hits.size()) : hits.size());
        for (const RecentHit& hit : hits) {
            if (maxItems > 0 && recent.size() >= maxItems) break;
            MDItemRef item = static_cast<MDItemRef>(
                    const_cast<void*>(MDQueryGetResultAtIndex(query, hit.index)));
            if (!item) continue;

            CFTypeRef pathValue = MDItemCopyAttribute(item, kMDItemPath);
            if (!pathValue) continue;
            std::string path;
            if (CFGetTypeID(pathValue) == CFStringGetTypeID())
                path = Utf8PathOf(static_cast<CFStringRef>(pathValue));
            CFRelease(pathValue);
            if (path.empty() || path[0] != '/') continue;

            SystemRecentFile entry;
            entry.path = std::move(path);
            entry.lastUsed = hit.usedEpoch > 0 ? static_cast<std::time_t>(hit.usedEpoch) : 0;
            entry.isDirectory = IsFolderItem(item);
            recent.push_back(std::move(entry));
        }

        CFRelease(query);
        return recent;
    }

} // namespace UltraCanvas

#endif // __APPLE__
