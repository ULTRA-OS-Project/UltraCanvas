// OS/iOS/UltraCanvasiOSFileLoader.mm
// iOS keeps no recent-documents list an app can add to or read (a document
// picker shows its own recents), so the notification is a no-op and the
// list of the system's recent files is empty, as on Android.
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

namespace UltraCanvas {

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string&) {}

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t) {
        return {};
    }

} // namespace UltraCanvas
