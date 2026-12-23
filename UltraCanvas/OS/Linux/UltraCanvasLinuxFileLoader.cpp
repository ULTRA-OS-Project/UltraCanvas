// OS/Linux/UltraCanvasLinuxFileLoader.cpp
// Linux implementation of UltraCanvasFileLoader::NotifyRecentFile and
// ListSystemRecentFiles.
// NotifyRecentFile registers the file with the freedesktop recent-files list
// via GtkRecentManager, which is what Nautilus / GNOME Files / KDE / XFCE read
// for the "Recent" view. ListSystemRecentFiles reads that same list back -
// recently-used.xbel under $XDG_DATA_HOME - with GLib's GBookmarkFile, the
// parser GtkRecentManager itself sits on: it needs no display and no GTK
// initialisation, so it answers on a worker thread and in a headless test.
// Version: 1.1.0 - ListSystemRecentFiles: the freedesktop recent-files list read back
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

#ifdef __linux__

#include "UltraCanvasPathUtf8.h"   // GetEnvUtf8

#include <gtk-3.0/gtk/gtk.h>

#include <algorithm>

namespace UltraCanvas {

    namespace {

        // Where the desktop keeps the list: $XDG_DATA_HOME/recently-used.xbel,
        // and ~/.local/share when the variable is unset or not absolute (the
        // base-directory specification's rule). Read from the environment on
        // every call rather than through g_get_user_data_dir(), which answers
        // from a copy it takes once per process.
        std::string RecentlyUsedListPath() {
            std::string dataHome = GetEnvUtf8("XDG_DATA_HOME");
            if (dataHome.empty() || dataHome[0] != '/') {
                const std::string home = GetEnvUtf8("HOME");
                if (home.empty()) return std::string();
                dataHome = home + "/.local/share";
            }
            return dataHome + "/recently-used.xbel";
        }

        // When the list last heard of the entry: the later of "modified"
        // (written each time a program registers the file again) and
        // "visited". 0 when the entry carries neither.
        std::time_t BookmarkLastUsed(GBookmarkFile* bookmarks, const gchar* uri) {
#if GLIB_CHECK_VERSION(2, 66, 0)
            gint64 newest = 0;
            if (GDateTime* modified =
                        g_bookmark_file_get_modified_date_time(bookmarks, uri, nullptr))
                newest = std::max<gint64>(newest, g_date_time_to_unix(modified));
            if (GDateTime* visited =
                        g_bookmark_file_get_visited_date_time(bookmarks, uri, nullptr))
                newest = std::max<gint64>(newest, g_date_time_to_unix(visited));
            return static_cast<std::time_t>(newest);
#else
            const time_t modified = g_bookmark_file_get_modified(bookmarks, uri, nullptr);
            const time_t visited  = g_bookmark_file_get_visited(bookmarks, uri, nullptr);
            // Both answer (time_t)-1 for an entry they cannot read.
            return static_cast<std::time_t>(
                    std::max<time_t>(0, std::max(modified, visited)));
#endif
        }

    } // namespace

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string& filePath) {
        if (filePath.empty()) return;

        // gtk_recent_manager_get_default needs GTK initialized. gtk_init_check
        // is a no-op once GTK has already been initialized by the dialog code,
        // and safely fails in headless environments.
        int argc = 0;
        char** argv = nullptr;
        if (!gtk_init_check(&argc, &argv)) return;

        gchar* uri = g_filename_to_uri(filePath.c_str(), nullptr, nullptr);
        if (!uri) return;

        GtkRecentManager* manager = gtk_recent_manager_get_default();
        if (manager) {
            gtk_recent_manager_add_item(manager, uri);
        }
        g_free(uri);
    }

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t maxItems) {
        std::vector<SystemRecentFile> recent;

        const std::string listPath = RecentlyUsedListPath();
        if (listPath.empty()) return recent;

        GBookmarkFile* bookmarks = g_bookmark_file_new();
        if (!bookmarks) return recent;
        // No list yet (a fresh account), or one a program left half written:
        // either way there is nothing to show, and nothing to report.
        if (!g_bookmark_file_load_from_file(bookmarks, listPath.c_str(), nullptr)) {
            g_bookmark_file_free(bookmarks);
            return recent;
        }

        gsize count = 0;
        gchar** uris = g_bookmark_file_get_uris(bookmarks, &count);
        recent.reserve(count);
        for (gsize i = 0; uris && i < count; ++i) {
            const gchar* uri = uris[i];
            if (!uri) continue;
            // A program may mark what it registers as its own business
            // ("private"): the desktop's recent views leave those out, and so
            // does this.
            if (g_bookmark_file_get_is_private(bookmarks, uri, nullptr)) continue;

            // Only what a path can name: the list also holds smb://, sftp://,
            // trash:// and the like, which g_filename_from_uri refuses, and
            // file:// URIs of another machine, which come back with its name.
            gchar* hostname = nullptr;
            gchar* filename = g_filename_from_uri(uri, &hostname, nullptr);
            const bool local = !hostname || !*hostname ||
                               g_ascii_strcasecmp(hostname, "localhost") == 0;
            g_free(hostname);
            if (!filename) continue;
            if (!local || filename[0] != '/') {
                g_free(filename);
                continue;
            }

            SystemRecentFile entry;
            entry.path = filename;
            g_free(filename);
            entry.lastUsed = BookmarkLastUsed(bookmarks, uri);
            if (gchar* mimeType = g_bookmark_file_get_mime_type(bookmarks, uri, nullptr)) {
                entry.isDirectory = g_strcmp0(mimeType, "inode/directory") == 0;
                g_free(mimeType);
            }
            recent.push_back(std::move(entry));
        }
        g_strfreev(uris);
        g_bookmark_file_free(bookmarks);

        // The file is in no particular order - programs append to it.
        std::stable_sort(recent.begin(), recent.end(),
                [](const SystemRecentFile& a, const SystemRecentFile& b) {
                    return a.lastUsed > b.lastUsed;
                });
        if (maxItems > 0 && recent.size() > maxItems) recent.resize(maxItems);
        return recent;
    }

} // namespace UltraCanvas

#endif // __linux__
