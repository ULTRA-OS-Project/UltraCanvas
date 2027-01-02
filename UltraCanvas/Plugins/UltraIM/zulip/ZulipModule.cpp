// Plugins/UltraIM/zulip/ZulipModule.cpp
// The module's entry point: ultraim_zulip.so registers the Zulip provider.
// Author: UltraCanvas Framework
#include "ZulipProvider.h"

#include <memory>

ULTRAIM_DEFINE_PLUGIN_ABI_VERSION()

extern "C" ULTRAIM_PLUGIN_EXPORT void UltraIM_PluginInit(const UltraIMPluginHost* host) {
    if (!host || host->abiVersion != ULTRAIM_PLUGIN_HOST_ABI_VERSION || !host->RegisterProvider) return;
    host->RegisterProvider(std::make_shared<UltraIMZulip::ZulipProvider>());
}
