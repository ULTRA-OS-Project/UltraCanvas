# cmake/UltraCanvasWasmApp.cmake
# ultracanvas_wasm_app(<target> <source>...
#                      [USES <library>...]
#                      [FILES <path>@<destination>...])
#
# Builds an UltraCanvas application as a WebAssembly side module,
# <target>.wasm: the app's own code only, compiled against the UltraCanvas
# headers with the library's flags but not linked with it. It runs on the
# UltraCanvas runtime (UltraCanvas/OS/WASM/runtime), which a browser gets
# once from the UltraCanvas extension or from the site, and which calls the
# app's ordinary main() (Docs/UltraCanvas/UltraCanvasWasmRuntime.md).
#
# USES     libraries the runtime carries besides the core - the Vector
#          plugin (UltraCanvasVectorPlugin) - whose headers and definitions
#          the app is compiled with, as linking them would give it on the
#          desktop (ULTRACANVAS_HAS_VECTOR_PLUGIN). Their code is the
#          runtime's, so the app links none of it.
# FILES    the files the app reads from the virtual file system, each a
#          path under the repository root and where it goes: media/icons@
#          /share/media/icons (GetResourcesDir() is /share/ in a browser).
#          They become the app's file package, <target>.files.json (the
#          list) and <target>.files.data (the bytes), from Emscripten's
#          file_packager; the loader's data-files="<target>.files" writes
#          them in before the app starts.
#
# Needs an Emscripten build configured with ULTRACANVAS_WASM_DYNAMIC, so the
# app is compiled with the same flags as the runtime it will load into - and
# with ULTRACANVAS_WASM_THREADS the same way: an app built for the threaded
# runtime (with libvips) shares its memory with the runtime's workers, and
# does not load into the single-threaded one, nor the other way round. An
# app built against one runtime version runs on that version: there is no
# stable binary interface across UltraCanvas releases yet.
#
# Version: 1.2.0 - an app for the threaded runtime is linked -pthread, as the runtime is
# Version: 1.1.0 - USES (the plugins the runtime carries) and FILES (the app's file package)
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS

include_guard(GLOBAL)

# Where FILES paths start. A cache entry, not a variable: with the guard
# above, a directory that includes this after another never runs this line,
# and a function sees the variables of the directory it is called from.
get_filename_component(_ucwa_root ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(ULTRACANVAS_WASM_APP_REPO_ROOT ${_ucwa_root} CACHE INTERNAL "ultracanvas_wasm_app: the repository root FILES paths start from")
unset(_ucwa_root)

function(ultracanvas_wasm_app target)
    if(NOT EMSCRIPTEN OR NOT ULTRACANVAS_WASM_DYNAMIC)
        message(FATAL_ERROR "ultracanvas_wasm_app(${target}): needs emcmake and ULTRACANVAS_WASM_DYNAMIC=ON")
    endif()
    cmake_parse_arguments(PARSE_ARGV 1 _ucwa "" "" "USES;FILES")
    add_executable(${target} ${_ucwa_UNPARSED_ARGUMENTS})
    set_target_properties(${target} PROPERTIES
        SUFFIX ".wasm"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_features(${target} PRIVATE cxx_std_20)
    # The library's compile-side interface only: its link options make a
    # main module, and the app links nothing - every UltraCanvas symbol
    # comes from the runtime when the app is loaded.
    foreach(_lib UltraCanvas ${_ucwa_USES})
        if(NOT TARGET ${_lib})
            message(FATAL_ERROR "ultracanvas_wasm_app(${target}): USES ${_lib}, which this build does not have")
        endif()
        target_include_directories(${target} PRIVATE $<TARGET_PROPERTY:${_lib},INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(${target} PRIVATE $<TARGET_PROPERTY:${_lib},INTERFACE_COMPILE_DEFINITIONS>)
        target_compile_options(${target} PRIVATE $<TARGET_PROPERTY:${_lib},INTERFACE_COMPILE_OPTIONS>)
    endforeach()
    target_compile_options(${target} PRIVATE -fPIC)
    target_link_options(${target} PRIVATE -sSIDE_MODULE=1 -fwasm-exceptions)
    if(ULTRACANVAS_WASM_THREADS)
        target_link_options(${target} PRIVATE -pthread)
    endif()

    if(_ucwa_FILES)
        set(_out ${CMAKE_CURRENT_BINARY_DIR}/${target}.files)
        set(_preload "")
        set(_depends "")
        foreach(_entry IN LISTS _ucwa_FILES)
            string(FIND "${_entry}" "@" _at)
            if(_at LESS 1)
                message(FATAL_ERROR "ultracanvas_wasm_app(${target}): FILES ${_entry} is not <path>@<destination>")
            endif()
            string(SUBSTRING "${_entry}" 0 ${_at} _path)
            math(EXPR _rest "${_at} + 1")
            string(SUBSTRING "${_entry}" ${_rest} -1 _dest)
            set(_source ${ULTRACANVAS_WASM_APP_REPO_ROOT}/${_path})
            if(NOT EXISTS ${_source})
                message(FATAL_ERROR "ultracanvas_wasm_app(${target}): FILES names ${_path}, which is not in the repository")
            endif()
            list(APPEND _preload "${_source}@${_dest}")
            if(IS_DIRECTORY ${_source})
                file(GLOB_RECURSE _inside CONFIGURE_DEPENDS ${_source}/*)
                list(APPEND _depends ${_inside})
            else()
                list(APPEND _depends ${_source})
            endif()
        endforeach()
        # file_packager writes the bytes, a loader script nobody uses (the
        # runtime is already running when an app comes) and, with
        # --separate-metadata, the list: {"files": [{"filename", "start",
        # "end"}, ...]}, which ultracanvas-loader.js reads.
        add_custom_command(OUTPUT ${_out}.data ${_out}.json
            COMMAND ${EMSCRIPTEN_ROOT_PATH}/tools/file_packager
                ${_out}.data --preload ${_preload}
                --js-output=${_out}.js --separate-metadata --no-node
            COMMAND ${CMAKE_COMMAND} -E rename ${_out}.js.metadata ${_out}.json
            COMMAND ${CMAKE_COMMAND} -E remove ${_out}.js
            DEPENDS ${_depends}
            COMMENT "${target}: the app's file package")
        add_custom_target(${target}-files DEPENDS ${_out}.data ${_out}.json)
        add_dependencies(${target} ${target}-files)
    endif()
endfunction()
