// include/UltraCanvasPhotoLibrary.h
// The device's photos and videos: the phone's gallery behind the permission it
// asks for, or on a desktop the user's Pictures and Videos folders.
//
// An album or a picker needs four things of a gallery: may I read it, what is
// in it, a small picture of each item, and the file of the one that is
// opened. This is those four, the same on every platform, each answered later
// on the UI thread so that no question stops the window.
//
//   auto photos = UltraCanvasPhotoLibrary::Open();
//   photos->RequestAccess([&](PhotoLibraryAccess access) {
//       if (!CanReadPhotos(access)) return;
//       photos->ListItems([&](std::vector<PhotoLibraryItem> items) { ... });
//   });
//
// On Android it is the MediaStore (OS/Android/UltraCanvasAndroidPhotoLibrary
// and PhotoLibrary.java). The app's manifest declares what it reads:
//   READ_MEDIA_IMAGES, READ_MEDIA_VIDEO, READ_MEDIA_VISUAL_USER_SELECTED,
//   and READ_EXTERNAL_STORAGE with android:maxSdkVersion="32"
// (Apps/UltraAlbum/android/AndroidManifest.xml). From Android 14 the user can
// give access to chosen photos only: PhotoLibraryAccess::Limited. The list is
// then those photos, and RequestAccess shows the system's picker again.
//
// On Linux, Windows and macOS it is folders: PhotoLibraryOptions::folders, or
// Pictures and Videos. No permission is asked there.
//
// iOS (PhotoKit) and the browser have no backend yet: GetAccess answers
// Unavailable and every request fails.
//
// Every call belongs to the UI thread, and so does every answer. Destroying
// the library drops the answers still on their way.
// Version: 1.1.0 - Perform: share, move to the trash, mark as a favourite
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASPHOTOLIBRARY_H
#define ULTRACANVASPHOTOLIBRARY_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    // ===== WHAT THE USER ALLOWED =====
    // The numbers are PhotoLibrary.java's.
    enum class PhotoLibraryAccess {
        Unavailable = 0,   // no gallery this build can read
        NotAsked    = 1,   // never asked: RequestAccess shows the prompt
        Denied      = 2,   // refused; the prompt can be shown once more
        Blocked     = 3,   // refused for good: only the system's settings change it (OpenAccessSettings)
        Limited     = 4,   // the photos the user chose, not the rest
        Full        = 5    // everything
    };

    inline bool CanReadPhotos(PhotoLibraryAccess access) {
        return access == PhotoLibraryAccess::Limited || access == PhotoLibraryAccess::Full;
    }

    // ===== ONE PHOTO OR VIDEO =====
    struct PhotoLibraryItem {
        std::string id;              // the platform's own; the same from one listing to the next
        bool isVideo = false;
        int64_t takenAt = 0;         // seconds since the epoch; the file's date where the camera wrote none
        int64_t modifiedAt = 0;      // seconds; changes when the picture was edited
        int width = 0;               // as shown, a turned photo's sides already swapped; 0 = not known
        int height = 0;
        int64_t durationMs = 0;      // a video's length; 0 = not known
        bool favourite = false;      // marked in the phone's gallery (Android 11 on)
        uint64_t fileSize = 0;
        std::string name;            // the file's name
        std::string album;           // the gallery's album: the folder's name ("Camera", "Screenshots")
    };

    // ===== WHAT CAN BE DONE WITH THEM =====
    // The numbers are PhotoLibrary.java's.
    enum class PhotoLibraryAction {
        Share       = 0,   // the system's share sheet: the user picks the app they go to
        Trash       = 1,   // into the gallery's trash, where the system keeps them for a while
        Favourite   = 2,
        Unfavourite = 3
    };
    enum class PhotoLibraryResult {
        Failed    = 0,
        Done      = 1,     // for Share: the sheet is on the screen; what is picked there is not told
        Cancelled = 2,     // the user said no to the system's question
        TooMany   = 3      // more than MostPhotoLibraryItems at a time
    };
    // What the system takes in one request.
    constexpr size_t MostPhotoLibraryItems(PhotoLibraryAction action) {
        return action == PhotoLibraryAction::Share ? 500 : 2000;
    }

    struct PhotoLibraryOptions {
        // The folders the desktop version reads, with all below them; empty =
        // the user's Pictures and Videos. Not used on a phone.
        std::vector<std::string> folders;
    };

    // ===== THE LIBRARY =====
    class UltraCanvasPhotoLibrary {
    public:
        // The platform's; never null.
        static std::unique_ptr<UltraCanvasPhotoLibrary> Open(const PhotoLibraryOptions& options = {});
        virtual ~UltraCanvasPhotoLibrary() = default;

        // What is allowed now. The user can change it in the system's
        // settings while the app is in the background, so an app asks again
        // when its window comes back.
        virtual PhotoLibraryAccess GetAccess() = 0;

        // The system's prompt, or its picker while access is Limited, and
        // what is allowed after it. Answers at once where nothing is asked.
        virtual void RequestAccess(std::function<void(PhotoLibraryAccess)> onAnswer) = 0;

        // The app's page in the system's settings; false where there is none.
        virtual bool OpenAccessSettings() = 0;

        // Everything the app may read, newest first. Empty without access.
        virtual void ListItems(std::function<void(std::vector<PhotoLibraryItem>)> onListed) = 0;

        // A small picture of `item` written to `outputPath` (JPEG or PNG): at
        // least `side` pixels on its shorter side where the original has them,
        // upright. Several run at once and may finish in any order.
        virtual void RequestThumbnail(const PhotoLibraryItem& item, int side, const std::string& outputPath,
                                      std::function<void(bool ok)> onDone) = 0;

        // A path the item's own file can be opened at, "" when it cannot be
        // read (a card that was taken out). Where the system gives no path, a
        // copy is made in `cacheFolder`.
        virtual void RequestFile(const PhotoLibraryItem& item, const std::string& cacheFolder,
                                 std::function<void(std::string path)> onReady) = 0;

        // Whether Perform can do this here; an app shows no button for what it
        // cannot. Android shares always, and does the rest from Android 11 on;
        // the folders of a desktop do none of it yet.
        virtual bool CanPerform(PhotoLibraryAction action) const { (void)action; return false; }

        // Does it with all of `items`, photos and videos mixed. Where the
        // system itself asks the user first (Android, for everything but
        // Share), an app need not ask as well. A change is told by onChanged
        // too.
        virtual void Perform(PhotoLibraryAction action, const std::vector<PhotoLibraryItem>& items,
                             std::function<void(PhotoLibraryResult)> onDone) {
            (void)action; (void)items;
            if (onDone) onDone(PhotoLibraryResult::Failed);
        }

        // Something was added, changed or removed: list again. Several
        // changes close together are one call.
        std::function<void()> onChanged;
    };

    // ===== FOR THE BACKENDS AND THEIR TESTS =====
    namespace PhotoLibraryDetail {
        // The listing PhotoLibrary.java hands over in one string: a line an
        // item, its fields parted by tabs - id, 1 for a video, taken at (ms),
        // modified at (s), width, height, duration (ms), 1 for a favourite,
        // size, name, album. A line without all of them is left out.
        std::vector<PhotoLibraryItem> ParseListing(const std::string& listing);
        // Newest first; the same moment by id, so that two listings agree.
        void SortNewestFirst(std::vector<PhotoLibraryItem>& items);
        // "2026:12:14 09:30:05" (EXIF, the camera's local time) as seconds
        // since the epoch; 0 for anything else.
        int64_t ParseExifDate(const std::string& text);
    }

} // namespace UltraCanvas

#endif // ULTRACANVASPHOTOLIBRARY_H
