// OS/iOS/UltraCanvasiOSFileLoader.mm
// iOS keeps no recent-documents list an app can add to or read (a document
// picker shows its own recents), so the notification is a no-op and the
// list of the system's recent files is empty, as on Android.
// Version: 1.1.0 - ListSystemRecentFiles (empty: there is no such list)
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

namespace UltraCanvas {

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string&) {}

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t) {
        return {};
    }

} // namespace UltraCanvas
