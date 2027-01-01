// UltraCanvasUIElementDebug.cpp
// Debug rendering implementation for UltraCanvas elements
// Author: UltraCanvas Framework

#include "UltraCanvasElementDebug.h"
#include "UltraCanvasRenderContext.h"
#include <sstream>
#include <algorithm>

namespace UltraCanvas {

// ===== STATIC MEMBER INITIALIZATION =====
    DebugRenderSettings UltraCanvasDebugRenderer::globalSettings;
    bool UltraCanvasDebugRenderer::debugEnabled = false;
}