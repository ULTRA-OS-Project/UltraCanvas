# Tests/UltraMessage/CMakeLists.txt
# Builds UltraMessageTests. In-tree it is enabled by
# ULTRACANVAS_BUILD_ULTRAMESSAGE_TESTS and links UltraMessage - the module's
# home, which is the shared core that absorbed the archive, or the archive
# itself under a static core (UltraCanvas/CMakeLists.txt, "MODULE HOMES").
#
# It also configures on its own (cmake -S Tests/UltraMessage -B build), where
# it compiles the module, UltraCanvasJSON, the vendored yyjson and the
# UltraDatabase sources directly against the system sqlite3 — the same
# arrangement Tests/UltraFIBU uses, so the channel can be checked on a machine
# that cannot build the UI library (no pango, no vips).

cmake_minimum_required(VERSION 3.16)

if(NOT TARGET UltraMessage)
    project(UltraMessageTestsStandalone CXX C)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(_um_root "${CMAKE_CURRENT_SOURCE_DIR}/../..")
    get_filename_component(_um_root "${_um_root}" ABSOLUTE)
    find_package(Threads REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SQLITE3 REQUIRED sqlite3)

    # The same source list the in-tree build uses (cmake/UltraDatabaseSources.cmake).
    include(${_um_root}/cmake/UltraDatabaseSources.cmake)
    ultradatabase_sources(_um_db_sources ${_um_root}/UltraCanvas)
    add_library(UltraDatabase STATIC ${_um_db_sources})
    target_include_directories(UltraDatabase PUBLIC ${_um_root}/UltraCanvas/include)
    target_include_directories(UltraDatabase PRIVATE ${SQLITE3_INCLUDE_DIRS})
    target_link_libraries(UltraDatabase PUBLIC Threads::Threads ${SQLITE3_LIBRARIES} ${CMAKE_DL_LIBS})
    target_link_directories(UltraDatabase PUBLIC ${SQLITE3_LIBRARY_DIRS})

    add_library(uc-yyjson STATIC ${_um_root}/UltraCanvas/third_party/yyjson/yyjson.c)
    target_include_directories(uc-yyjson PUBLIC ${_um_root}/UltraCanvas/third_party/yyjson)

    file(GLOB _um_sources ${_um_root}/UltraCanvas/core/UltraMessage/*.cpp)
    set(_um_gio_found FALSE)
    if(UNIX AND NOT APPLE)
        pkg_check_modules(UM_GIO QUIET gio-2.0)
        if(UM_GIO_FOUND)
            set(_um_gio_found TRUE)
            list(APPEND _um_sources
                ${_um_root}/UltraCanvas/OS/Linux/UltraMessage/UltraMessageFreedesktopNotifications.cpp
                ${_um_root}/UltraCanvas/OS/Linux/UltraMessage/UltraMessageFreedesktopPresenter.cpp)
        endif()
    endif()
    set(_um_winrt_found FALSE)
    if(WIN32)
        list(APPEND _um_sources
            ${_um_root}/UltraCanvas/OS/MSWindows/UltraMessage/UltraMessageWindowsPresenter.cpp)
        include(CheckIncludeFileCXX)
        set(_um_saved_required_flags "${CMAKE_REQUIRED_FLAGS}")
        if(MSVC)
            set(CMAKE_REQUIRED_FLAGS "/std:c++20 /EHsc")
        else()
            set(CMAKE_REQUIRED_FLAGS "-std=c++20")
        endif()
        check_include_file_cxx("winrt/Windows.UI.Notifications.Management.h" UM_HAVE_CPPWINRT)
        set(CMAKE_REQUIRED_FLAGS "${_um_saved_required_flags}")
        if(UM_HAVE_CPPWINRT)
            set(_um_winrt_found TRUE)
            list(APPEND _um_sources
                ${_um_root}/UltraCanvas/OS/MSWindows/UltraMessage/UltraMessageWindowsNotificationListener.cpp
                ${_um_root}/UltraCanvas/OS/MSWindows/UltraMessage/UltraMessageWindowsToasts.cpp)
        endif()
    endif()
    set(_um_macos_presenter FALSE)
    if(APPLE)
        enable_language(OBJCXX)
        set(_um_macos_presenter TRUE)
        set(_um_macos_presenter_source
            ${_um_root}/UltraCanvas/OS/MacOS/UltraMessage/UltraMessageMacOSPresenter.mm)
        list(APPEND _um_sources ${_um_macos_presenter_source})
        set_source_files_properties(${_um_macos_presenter_source}
            PROPERTIES LANGUAGE OBJCXX COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
    endif()
    # UltraLocalisation: the module words its connect failures through Tr.
    add_library(UltraMessage STATIC
        ${_um_sources}
        ${_um_root}/UltraCanvas/core/UltraLocalisation/UltraLocalisation.cpp
        ${_um_root}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp)
    target_include_directories(UltraMessage PUBLIC ${_um_root}/UltraCanvas/include)
    target_link_libraries(UltraMessage PUBLIC UltraDatabase Threads::Threads PRIVATE uc-yyjson)
    if(APPLE)
        # UltraLocalisation reads the system's formats through CFLocale.
        target_link_libraries(UltraMessage PUBLIC "-framework CoreFoundation")
    endif()
    if(WIN32)
        # advapi32: the toasts register their application for the user (HKCU).
        target_link_libraries(UltraMessage PUBLIC shell32 user32 advapi32)
    endif()
    if(_um_macos_presenter)
        target_link_libraries(UltraMessage PUBLIC "-framework Foundation" "-framework UserNotifications")
        target_compile_definitions(UltraMessage PUBLIC ULTRAMESSAGE_HAVE_MACOS_PRESENTER=1)
    endif()
    if(_um_gio_found)
        target_include_directories(UltraMessage PUBLIC ${UM_GIO_INCLUDE_DIRS})
        target_link_directories(UltraMessage PUBLIC ${UM_GIO_LIBRARY_DIRS})
        target_link_libraries(UltraMessage PUBLIC ${UM_GIO_LIBRARIES})
        target_compile_definitions(UltraMessage PUBLIC ULTRAMESSAGE_HAVE_GIO=1)
    endif()
    if(_um_winrt_found)
        target_compile_definitions(UltraMessage PUBLIC ULTRAMESSAGE_HAVE_WINRT=1)
        if(MSVC)
            target_link_libraries(UltraMessage PUBLIC windowsapp)
        else()
            target_link_libraries(UltraMessage PUBLIC runtimeobject ole32 oleaut32)
        endif()
    endif()

    add_executable(ultramsg ${_um_root}/Apps/UltraMessageCli/main.cpp)
    target_link_libraries(ultramsg PRIVATE UltraMessage)
    set(_um_output_dir ${CMAKE_BINARY_DIR})
else()
    set(_um_output_dir ${CMAKE_BINARY_DIR}/bin)
endif()

# test_adapters.cpp checks the registry and the presenters' shared half
# everywhere; its platform cases follow what the UltraMessage target exports
# (ULTRAMESSAGE_HAVE_GIO, ULTRAMESSAGE_HAVE_WINRT, ULTRAMESSAGE_HAVE_MACOS_PRESENTER).
set(ULTRAMESSAGE_TEST_SOURCES
    test_main.cpp
    test_ultramessage.cpp
    test_adapters.cpp
)

add_executable(UltraMessageTests ${ULTRAMESSAGE_TEST_SOURCES})
target_compile_features(UltraMessageTests PRIVATE cxx_std_20)
target_link_libraries(UltraMessageTests PRIVATE UltraMessage)
# The adapter tests reach the shared translation helpers, which are internal.
target_include_directories(UltraMessageTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/core/UltraMessage)
set_target_properties(UltraMessageTests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${_um_output_dir})

include(CTest)
add_test(NAME UltraMessage COMMAND UltraMessageTests
         WORKING_DIRECTORY ${_um_output_dir})
# In-tree the binary loads the shared core from the build root, and on
# Windows the loader finds a DLL only beside the executable, in the working
# directory or on PATH (see Tests/VaultTests.cmake).
set_tests_properties(UltraMessage PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${CMAKE_BINARY_DIR}")

# The message centre element and the notification toasts, headless: in-tree
# only, since they need the widget library. Same framework, same private bus.
if(TARGET UltraMessageCenter)
    add_executable(UltraMessageCenterTests test_main.cpp test_messagecenter.cpp test_toasts.cpp)
    target_compile_features(UltraMessageCenterTests PRIVATE cxx_std_20)
    target_link_libraries(UltraMessageCenterTests PRIVATE UltraMessageCenter UltraMessage)
    target_include_directories(UltraMessageCenterTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/core/UltraMessage)
    set_target_properties(UltraMessageCenterTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_um_output_dir})
    add_test(NAME UltraMessageCenter COMMAND UltraMessageCenterTests
             WORKING_DIRECTORY ${_um_output_dir})
    set_tests_properties(UltraMessageCenter PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${CMAKE_BINARY_DIR}")
endif()
