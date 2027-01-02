# Tests/TextRenderThreadsTests.cmake
# TextRenderThreadsTest: text measured and drawn on five threads at once, in
# offscreen contexts of their own - the UI thread and the Filer's thumbnail
# workers - must not crash (UltraFiler's access violation in cairo's glyph
# lookup, when every context shared one cache of Pango layouts; ChatCube's
# inside FreeType, when cairo closed a font file another thread was reading).
# Headless, about fifteen seconds. Included by Tests/CMakeLists.txt under
# BUILD_TESTS, and by the top-level CMakeLists.txt on its own under
# ULTRACANVAS_BUILD_TEXT_RENDER_TESTS - so the Windows CI rows, which build no
# full test suite, run it where both programs crashed, and the macOS rows on
# CoreText, which the other systems do not draw with. Paths are relative to
# this file, so either includer works.

set(_TRT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_TRT_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../UltraCanvas/include")
# On Windows beside the core DLL (libUltraCanvas.dll, at the build root like
# the apps), where an executable finds it; build/bin is on no search path.
# The bundled fonts are found from either (share/ in the build tree).
if(WIN32)
    set(_TRT_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_TRT_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

if(TARGET UltraCanvas)
    message(STATUS "  Building TextRenderThreadsTest...")
    add_executable(TextRenderThreadsTest ${_TRT_DIR}/TextRenderThreadsTest.cpp)
    target_include_directories(TextRenderThreadsTest PRIVATE ${_TRT_INCLUDE_DIR})
    target_compile_features(TextRenderThreadsTest PRIVATE cxx_std_20)
    target_link_libraries(TextRenderThreadsTest PRIVATE UltraCanvas)
    set_target_properties(TextRenderThreadsTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_TRT_BIN_DIR})
    add_test(NAME TextRenderThreadsTest COMMAND TextRenderThreadsTest WORKING_DIRECTORY ${_TRT_BIN_DIR})
    message(STATUS "    Test registered: TextRenderThreadsTest")
else()
    message(STATUS "  TextRenderThreadsTest skipped (UltraCanvas target not present)")
endif()
