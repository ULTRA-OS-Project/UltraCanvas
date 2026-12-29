# Tests/AudioDecodeTests.cmake
# AudioDecodeTest: every audio format the framework lists as openable, on a
# real file (Tests/fixtures/audio-tone*), and none it does not list; and
# AudioCodecTests: every format it lists as savable, written and read back.
# Both headless, with no window and no sound device. Included by the top-level
# CMakeLists.txt under BUILD_TESTS and, for the macOS and Windows CI rows,
# which build no full test suite, under ULTRACANVAS_BUILD_AUDIO_FORMAT_TESTS:
# AAC goes through a different decoder on each system. Paths are relative to
# this file, so either includer works.

set(_AUDIO_DIR "${CMAKE_CURRENT_LIST_DIR}")
# On Windows beside the core DLL (libUltraCanvas.dll, at the build root like
# the apps), where an executable finds it; build/bin is on no search path.
if(WIN32)
    set(_AUDIO_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_AUDIO_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_AUDIO AND NOT EMSCRIPTEN)
    foreach(_AUDIO_TEST AudioCodecTests AudioDecodeTest)
        add_executable(${_AUDIO_TEST} ${_AUDIO_DIR}/${_AUDIO_TEST}.cpp)
        target_include_directories(${_AUDIO_TEST} PRIVATE "${_AUDIO_DIR}/../UltraCanvas/include")
        target_link_libraries(${_AUDIO_TEST} PRIVATE UltraCanvas)
        target_compile_features(${_AUDIO_TEST} PRIVATE cxx_std_20)
        set_target_properties(${_AUDIO_TEST} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_AUDIO_BIN_DIR})
        add_test(NAME ${_AUDIO_TEST} COMMAND ${_AUDIO_TEST} WORKING_DIRECTORY ${_AUDIO_BIN_DIR})
    endforeach()
    target_compile_definitions(AudioDecodeTest PRIVATE UC_AUDIO_FIXTURES_DIR="${_AUDIO_DIR}/fixtures")
    message(STATUS "    Tests registered: AudioCodecTests, AudioDecodeTest")
endif()
