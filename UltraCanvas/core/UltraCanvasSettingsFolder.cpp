// core/UltraCanvasSettingsFolder.cpp
// See UltraCanvasSettingsFolder.h.
// Author: UltraCanvas Framework

#include "UltraCanvasSettingsFolder.h"

namespace UltraCanvas {

    std::filesystem::path UltraCanvasSettingsFolder() {
        const std::filesystem::path root = UltraCanvasSettingsFolderRoot();
        if (root.empty()) return {};
        return root / "UltraCanvas";
    }

}  // namespace UltraCanvas
