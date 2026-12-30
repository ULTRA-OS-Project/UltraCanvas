# UltraCloud/CMakeLists.txt
# UltraCloud — cloud storage accounts, providers and share links for every
# ULTRA OS app. Builds the headless engine library (account store on
# UltraDatabase, secret stores, the provider registry, and the providers over
# UltraNet HTTP and FTP) and, when the UltraCanvas UI library
# is available, the UltraCloudUI library with the shared dialogs (add account,
# pick a file / insert a link).
# Version: 0.4.0 - the provider for Cloudflare R2
# Version: 0.3.0 - links UltraLocalisation
# Version: 0.2.0
# Last Modified: 2026-12-27
# Author: UltraCanvas Framework / ULTRA OS

if(NOT TARGET UltraDatabase)
    message(STATUS "  [−] UltraCloud - SKIPPED (UltraDatabase not built)")
    return()
endif()

set(ULTRACLOUD_SOURCES
    core/UltraCloudAccountStore.cpp
    core/UltraCloudSecrets.cpp
    core/UltraCloudRegistry.cpp
    core/UltraCloudService.cpp
    core/UltraCloudHttp.cpp
    core/UltraCloudLog.cpp
    core/UltraCloudOAuth.cpp
    core/UltraCloudAwsSignature.cpp
    providers/UltraCloudWebDav.cpp
    providers/UltraCloudFtp.cpp
    providers/UltraCloudNextcloud.cpp
    providers/UltraCloudMemory.cpp
    providers/UltraCloudDropbox.cpp
    providers/UltraCloudOneDrive.cpp
    providers/UltraCloudGoogleDrive.cpp
    providers/UltraCloudUltraOs.cpp
    providers/UltraCloudR2.cpp
)

add_library(UltraCloud STATIC ${ULTRACLOUD_SOURCES})
set_target_properties(UltraCloud PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultracloud")
target_compile_features(UltraCloud PUBLIC cxx_std_20)
target_include_directories(UltraCloud PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../UltraCanvas/include)
target_include_directories(UltraCloud PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(UltraCloud PUBLIC UltraDatabase)
if(NOT WIN32)
    target_link_libraries(UltraCloud PUBLIC ${CMAKE_DL_LIBS})   # provider plug-ins (dlopen)
endif()

# The signature on a request to Cloudflare R2 (UltraCloudAwsSignature.cpp).
target_link_libraries(UltraCloud PUBLIC UltraCrypt)

# Secrets live in UltraVault (VaultSecretStore); there is no file store of
# UltraCloud's own any more, so the module needs the vault. The definition
# stays for consumers that still test for it.
target_compile_definitions(UltraCloud PUBLIC ULTRACLOUD_USE_ULTRAVAULT=1)
target_link_libraries(UltraCloud PUBLIC UltraVault)

# Why a call failed is said in the person's language (Result::localMessage).
target_link_libraries(UltraCloud PUBLIC UltraLocalisation)

# UltraNet (HTTP, URL and Base64 helpers) through its home - the shared core
# that absorbed it, or the archive under a static core ("MODULE HOMES" in
# UltraCanvas/CMakeLists.txt) - and UltraCanvasJSON from the core library,
# which follows UltraNet and UltraCloud on every consumer's link line; naming
# it here makes CMake repeat it after libultracloud.a even when the consumer
# already linked it earlier.
if(TARGET UltraNet)
    target_link_libraries(UltraCloud PUBLIC UltraNet)
    if(TARGET ${ULTRACANVAS_LIBRARY})
        target_link_libraries(UltraCloud PUBLIC ${ULTRACANVAS_LIBRARY})
    endif()
endif()

message(STATUS "  [✓] UltraCloud - ENABLED (target: UltraCloud)")

# ── UltraCloudUI: the shared dialogs ─────────────────────────────────────────
if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] UltraCloudUI - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()

add_library(UltraCloudUI STATIC
    ui/UltraCloudAccountDialog.cpp
    ui/UltraCloudPickerDialog.cpp)
set_target_properties(UltraCloudUI PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultracloud_ui")
target_compile_features(UltraCloudUI PUBLIC cxx_std_20)
target_include_directories(UltraCloudUI PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(UltraCloudUI PUBLIC UltraCloud ${ULTRACANVAS_LIBRARY})
message(STATUS "  [✓] UltraCloudUI - ENABLED (target: UltraCloudUI)")
