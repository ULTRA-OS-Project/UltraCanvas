// Apps/ChatCube/linked/ChatCubeLinkedProviders.h
// ChatCube's UltraIM providers linked into the app: on Android into
// libChatCube.so, on iOS and iPadOS into ChatCube.app.
//
// On the desktop every network is a module ChatCube loads from
// Plugins/UltraIM when it is needed. An APK has no such folder to load from,
// and iOS loads no code at run time at all; a module would besides carry a
// copy of the static core of its own - two UltraIMs, two event buses. So
// there the providers' archives are linked into the app
// (Apps/ChatCube/CMakeLists.txt, CHATCUBE_LINK_PROVIDERS) and registered
// here, right after UltraIM_Initialize; UltraIM_LoadProvider then finds each
// one registered and loads nothing.
//
// Version: 0.2.0 - shared by Android and iOS (was android/ChatCubeAndroidProviders.h)
// Version: 0.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace ChatCube {

// Registers every provider this build linked in, ChatCube Direct first;
// returns the ids registered.
std::vector<std::string> RegisterLinkedProviders();

} // namespace ChatCube
