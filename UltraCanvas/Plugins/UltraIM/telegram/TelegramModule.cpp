// Plugins/UltraIM/telegram/TelegramModule.cpp
// Telegram - the provider module's entry point (ultraim_telegram.so / .dll / .dylib)
// Author: UltraCanvas Framework

#include "TelegramProvider.h"

#include <memory>

ULTRAIM_DEFINE_PLUGIN_ABI_VERSION()

extern "C" ULTRAIM_PLUGIN_EXPORT void UltraIM_PluginInit(const UltraIMPluginHost* host) {
    // Only the host it was built for: the interface and its types are part of the version.
    if (!host || host->abiVersion != ULTRAIM_PLUGIN_HOST_ABI_VERSION || !host->RegisterProvider) return;
    host->RegisterProvider(std::make_shared<UltraIMTelegram::TelegramProvider>());
}
