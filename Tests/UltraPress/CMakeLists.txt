# Tests/UltraPress/CMakeLists.txt
# Builds UltraPressEngineTests. Enabled by ULTRACANVAS_BUILD_ULTRAPRESS_TESTS.
# The engine links the core library for UltraCanvasJSON and the HTMLReader,
# so the suite does too; it opens no window and needs no display.
cmake_minimum_required(VERSION 3.16)

# Where the test executables go. On Windows beside the core DLL: an
# executable finds its DLLs in its own directory, and build/bin is on no
# search path (Tests/VectorFormatsTests.cmake found out the hard way).
if(WIN32)
    set(_UPT_BIN_DIR "$<TARGET_FILE_DIR:${ULTRACANVAS_LIBRARY}>")
else()
    set(_UPT_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

add_executable(UltraPressEngineTests UltraPressEngineTests.cpp)
target_compile_features(UltraPressEngineTests PRIVATE cxx_std_20)
# The hosts over UltraCloud's in-memory provider, where the module is built.
if(TARGET UltraPressHosting)
    target_link_libraries(UltraPressEngineTests PRIVATE UltraPressHosting)
endif()
target_link_libraries(UltraPressEngineTests PRIVATE UltraPressEngine ${ULTRACANVAS_LIBRARY})
target_include_directories(UltraPressEngineTests PRIVATE ${CMAKE_SOURCE_DIR}/UltraCanvas/include)
target_compile_definitions(UltraPressEngineTests PRIVATE
    ULTRAPRESS_EXAMPLE_DIR="${CMAKE_SOURCE_DIR}/Apps/UltraPress/examples/ultraos"
    ULTRAPRESS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    ULTRAPRESS_TEST_PICTURE="${CMAKE_SOURCE_DIR}/media/images/landscape.jpg")
set_target_properties(UltraPressEngineTests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${_UPT_BIN_DIR})
include(CTest)
add_test(NAME UltraPressEngine COMMAND UltraPressEngineTests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# The renderer: pages on real elements, built without a window.
# The editor window's model side (ui/UltraPressWindow.cpp) is compiled in
# too: without Build() it edits the site and saves, and that is tested; so
# is the start window's page (ui/UltraPressStart.cpp, BuildPage) and the
# website editor (ui/UltraPressHtmlSiteWindow.cpp), which walks an existing
# website and edits its text the same way.
add_executable(UltraPressRenderTests UltraPressRenderTests.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressWindow.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressHtmlSiteWindow.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressMediaDialog.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressTheme.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressSettings.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui/UltraPressStart.cpp)
target_compile_features(UltraPressRenderTests PRIVATE cxx_std_20)
# The start window's title names the version; its source refuses to build
# without it (the same first changelog line the program is built with).
include("${CMAKE_SOURCE_DIR}/cmake/UltraCanvasVersion.cmake")
target_compile_definitions(UltraPressRenderTests PRIVATE
    ULTRAPRESS_VERSION="${ULTRAPRESS_VERSION}")
target_link_libraries(UltraPressRenderTests PRIVATE UltraPressRender ${ULTRACANVAS_LIBRARY})
target_include_directories(UltraPressRenderTests PRIVATE
    ${CMAKE_SOURCE_DIR}/UltraCanvas/include
    ${CMAKE_SOURCE_DIR}/Apps/UltraPress/ui)
target_compile_definitions(UltraPressRenderTests PRIVATE
    ULTRAPRESS_EXAMPLE_DIR="${CMAKE_SOURCE_DIR}/Apps/UltraPress/examples/ultraos")
set_target_properties(UltraPressRenderTests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${_UPT_BIN_DIR})
add_test(NAME UltraPressRender COMMAND UltraPressRenderTests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
