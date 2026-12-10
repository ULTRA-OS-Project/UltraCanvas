// core/UltraCanvasFolderAccess.cpp
// FolderAccess where a folder is reachable by its path alone: nothing to keep.
// iOS has its own (OS/iOS/UltraCanvasiOSFolderAccess.mm), where a picked
// folder needs a security-scoped bookmark.
// Version: 1.0.0
// Last Modified: 2026-12-10
// Author: UltraCanvas Framework

#include "UltraCanvasFolderAccess.h"

#ifndef ULTRACANVAS_IOS

namespace UltraCanvas {
namespace FolderAccess {

    bool Supported() { return false; }

    bool Remember(const std::string&) { return false; }

    void Forget(const std::string&) {}

    std::vector<std::string> Restore() { return {}; }

} // namespace FolderAccess
} // namespace UltraCanvas

#endif // !ULTRACANVAS_IOS
