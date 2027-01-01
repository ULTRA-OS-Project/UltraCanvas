// Apps/UltraSocial/engine/UltraSocialPictures.h
// The picture of a post as a file every network takes. The person picks any
// picture, drawing or 3D model (UltraCanvasFileLoader's list); PNG, JPEG, GIF
// and WebP are posted as they are, and anything else is made a PNG or JPEG,
// small enough for the strictest network (Bluesky: 1 MB). A post can be
// scheduled and leaves days later, so what is made is kept in
// <dataDir>/pictures until no post needs it.
//
// All strings are UTF-8 (UltraCanvasPathUtf8.h).
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraSocialStore.h"

#include <cstddef>
#include <string>
#include <vector>

namespace UltraSocial {

// <dataDir>/pictures
std::string PicturesDir(const std::string& dataDir);

// `path` as the file to attach, in `mediaPath`: itself when the networks take
// it, else the picture made of it. False with `error` when it cannot be read
// as a picture. Takes seconds for a large 3D model: call it on a worker thread.
bool PreparePicture(const std::string& path, const std::string& dataDir,
                    std::string& mediaPath, std::string& error);

// Deletes the pictures made here that no post of `queued` attaches. Returns
// how many. For the start of the program, when no post is being written.
std::size_t PrunePictures(const std::string& dataDir,
                          const std::vector<OutboxEntry>& queued);

} // namespace UltraSocial
