// Apps/ChatCube/ui/ChatCubeLottie.h
// Lottie animations in the chat: Telegram's animated stickers and animated
// emoji (.tgs - a Lottie JSON file, gzipped) and plain Lottie .json files,
// played in their bubble through rlottie. A ChatCube built without rlottie
// (CHATCUBE_HAS_RLOTTIE unset) plays none: LottieAvailable() is false and
// such a sticker shows its preview picture, or its emoji, instead.
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasRenderContext.h"

#include <string>

namespace ChatCube {

// This ChatCube can play Lottie animations.
bool LottieAvailable();

// A Lottie file by its name: .tgs, .lottie.json, or .json.
bool IsLottieFile(const std::string& path);

// Paints the frame of the animation in `path` that is due now into `rect`,
// keeping its proportions. Each file plays from when it was first painted
// and loops. The animation is read once and kept (the frame it last drew, at
// the size it was drawn, too). False when it cannot be played: no rlottie,
// a file that is not there yet, or one rlottie does not read.
bool PaintLottie(UltraCanvas::IRenderContext* ctx, const std::string& path, const UltraCanvas::Rect2Dd& rect);

// How long until the next frame of anything painted with PaintLottie is due,
// in milliseconds (a frame's length, at most 60 frames a second).
int LottieFrameIntervalMs();

} // namespace ChatCube
