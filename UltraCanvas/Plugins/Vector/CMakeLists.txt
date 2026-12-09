# UltraCanvas/Plugins/Vector/CMakeLists.txt
# Vector format converters - Builds as separate static library
# Version: 1.0.0
# Last Modified: 2026-07-14
# Author: UltraCanvas Framework

cmake_minimum_required(VERSION 3.16)

# ===== PLUGIN DEFINITION =====
set(PLUGIN_NAME "UltraCanvasVectorPlugin")
set(PLUGIN_VERSION "1.0.0")

message(STATUS "Configuring ${PLUGIN_NAME} v${PLUGIN_VERSION}")

# ===== FIND DEPENDENCIES =====
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBVIPS REQUIRED vips vips-cpp)
pkg_check_modules(LIBZLIB REQUIRED zlib)
pkg_check_modules(LIBTINYXML2 REQUIRED tinyxml2)

# ===== SOURCE FILES =====
set(VECTOR_PLUGIN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasXARConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasEPSConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasCDRConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasSVGConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasPDFVectorConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasEMFConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasWMFConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasAIConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasAIReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasDXFConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasDXFReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasDWGConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasDWGDecoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasEMFReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasEMFPlus.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasWMFReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasODGConverter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasODGReader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorFillRule.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorPictures.cpp
    # The pictures' decoder and file reader, through the core; a target that
    # compiles a writer without the core builds UltraCanvasVectorPictureDecodeNone.cpp.
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorPictureDecode.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorFormatsPlugin.cpp
)

# The document model (VectorStorage), its renderer, PathOps and the
# UltraCanvasVectorElement viewer live in the core library
# (include/DataFormats, include/, core/) so that elements and tests can use
# them without this plugin; this plugin is the format converters only.
set(VECTOR_PLUGIN_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorConverter.h
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorFormatsPlugin.h
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasODGConverter.h
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorFillRule.h
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasVectorPictures.h
)

# ===== BUILD STATIC LIBRARY =====
add_library(${PLUGIN_NAME} STATIC
    ${VECTOR_PLUGIN_SOURCES}
    ${VECTOR_PLUGIN_HEADERS}
)

# Set library properties
set_target_properties(${PLUGIN_NAME} PROPERTIES
    VERSION ${PLUGIN_VERSION}
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "ultracanvas_vector_plugin"
)

# ===== INCLUDE DIRECTORIES =====
target_include_directories(${PLUGIN_NAME}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include/ultracanvas/plugins/vector>
    PRIVATE
        ${LIBVIPS_INCLUDE_DIRS}
        ${LIBZLIB_INCLUDE_DIRS}
        ${LIBTINYXML2_INCLUDE_DIRS}
)

target_link_libraries(${PLUGIN_NAME}
        PUBLIC
        ${LIBZLIB_LIBRARIES}
        ${LIBTINYXML2_LIBRARIES}
        PRIVATE
        UltraCanvas   # core: declares the link edge so the static plugin's core
                      # symbol references resolve at final link (GNU/MinGW ld order).
)

# XAR reading is the XAR plugin's parser translated into the model; when
# that plugin is built (ULTRACANVAS_PLUGIN_XAR, on by default) link it
# publicly so ULTRACANVAS_HAS_XAR_PLUGIN reaches the converter and its users.
# CDR reading is the CDR plugin's libcdr parse, turned into SVG by librevenge
# and read by the SVG importer (CDRConverter::Import). Linked publicly so
# ULTRACANVAS_HAS_CDR_PLUGIN reaches the converter and GetSupportedExtensions.
if(TARGET UltraCanvasCDRPlugin)
    target_link_libraries(${PLUGIN_NAME} PUBLIC UltraCanvasCDRPlugin)
    message(STATUS "  CDR import: through the CDR plugin (libcdr -> SVG -> SVG importer)")
else()
    message(STATUS "  CDR import: unavailable (CDR plugin not built); CDR export only")
endif()

if(TARGET UltraCanvasXARPlugin)
    target_link_libraries(${PLUGIN_NAME} PUBLIC UltraCanvasXARPlugin)
    message(STATUS "  XAR import: through the XAR plugin's reader")
else()
    message(STATUS "  XAR import: unavailable (XAR plugin not built); XAR export only")
endif()

# Include UltraCanvas core headers (passed from parent)
if(DEFINED ULTRACANVAS_INCLUDE_DIR)
    target_include_directories(${PLUGIN_NAME} PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
    )
endif()

# ===== COMPILER SETTINGS =====
target_compile_features(${PLUGIN_NAME} PUBLIC cxx_std_20)

target_compile_definitions(${PLUGIN_NAME}
    PUBLIC
        ULTRACANVAS_HAS_VECTOR_PLUGIN=1
    PRIVATE
        ULTRACANVAS_VECTOR_PLUGIN_VERSION="${PLUGIN_VERSION}"
)

# Warning flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${PLUGIN_NAME} PRIVATE
#        -Wall -Wextra -Wpedantic
    )
endif()

# ===== EXPORT VARIABLES TO PARENT =====
set(ULTRACANVAS_VECTOR_PLUGIN_FOUND TRUE PARENT_SCOPE)
set(ULTRACANVAS_VECTOR_PLUGIN_TARGET ${PLUGIN_NAME} PARENT_SCOPE)
set(ULTRACANVAS_VECTOR_PLUGIN_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR} PARENT_SCOPE)

# ===== INSTALLATION =====
# Part of the framework's package (UltraCanvas/CMakeLists.txt, INSTALLATION
# AND THE CMAKE PACKAGE): imported as UltraCanvas::${PLUGIN_NAME} by
# find_package(UltraCanvas). GNUInstallDirs is included here too because this
# directory also configures standalone.
include(GNUInstallDirs)
install(TARGETS ${PLUGIN_NAME}
    EXPORT UltraCanvasTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${VECTOR_PLUGIN_HEADERS}
    DESTINATION include/ultracanvas/plugins/vector
)

# ===== STATUS OUTPUT =====
message(STATUS "  Output library: lib${PLUGIN_NAME}.a")
