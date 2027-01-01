// OS/Android/UltraCanvasAndroidFileLoader.cpp
// Android implementation of UltraCanvasFileLoader::NotifyRecentFile and
// ListSystemRecentFiles.
// Android has no cross-app recent-files list an NDK app can feed or read
// (the freedesktop equivalent does not exist): the first is deliberately a
// no-op and the second answers with an empty list.
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"

namespace UltraCanvas {

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string&) {}

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t) {
        return {};
    }

} // namespace UltraCanvas
