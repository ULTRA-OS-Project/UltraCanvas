# ULTRACANVAS EDIT: the iOS port of ANGLE's CMake build - the Metal back end
# only, as ANGLE's own GN build makes it for target_os="ios" with
# angle_enable_metal (BUILD.gn: libANGLE's is_apple / is_ios sources,
# angle_gpu_info_util's is_ios sources, the Metal back end's frameworks).
# The CMakeLists.txt sets is_apple / is_ios from CMake's IOS, which the
# converted .gni lists (GLESv2.cmake, Metal.cmake) test for the rest.

find_package(ZLIB REQUIRED)

list(APPEND ANGLE_SOURCES
    ${libangle_gpu_info_util_ios_sources}
    ${libangle_gpu_info_util_sources}
    # libANGLE on every Apple platform, and on iOS
    ${libangle_mac_sources}
    "src/libANGLE/renderer/driver_utils_ios.mm"
)

list(APPEND ANGLEGLESv2_LIBRARIES
    "-framework CoreFoundation"
    "-framework CoreGraphics"
    "-framework Foundation"
    "-framework IOSurface"
    "-framework QuartzCore"
    "-framework UIKit"
)

if(USE_METAL)
    list(APPEND ANGLE_SOURCES
        ${metal_backend_sources}

        ${angle_translator_lib_msl_sources}

        ${angle_translator_glsl_apple_sources}
    )

    list(APPEND ANGLE_DEFINITIONS
        ANGLE_ENABLE_METAL
    )

    list(APPEND ANGLEGLESv2_LIBRARIES
        "-framework Metal"
    )
else()
    message(FATAL_ERROR "ANGLE on iOS is the Metal back end: install angle[metal]")
endif()
