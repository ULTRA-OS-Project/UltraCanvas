// OS/Android/UltraCanvasAndroidFileLoader.cpp
// Android implementation of UltraCanvasFileLoader::NotifyRecentFile and
// ListSystemRecentFiles.
// Android has no cross-app recent-files list an NDK app can feed or read
// (the freedesktop equivalent does not exist): the first is deliberately a
// no-op and the second answers with an empty list.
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
