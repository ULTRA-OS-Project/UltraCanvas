# UltraAI/tests/CMakeLists.txt
# Lightweight assert-based tests for the UltraAI module. No external test
# framework required so the module stays self-contained.

add_executable(ultraai_test_mock_textllm test_mock_textllm.cpp)
target_link_libraries(ultraai_test_mock_textllm PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_mock_textllm PRIVATE cxx_std_20)
add_test(NAME ultraai.mock_textllm COMMAND ultraai_test_mock_textllm)

add_executable(ultraai_test_mock_capabilities test_mock_capabilities.cpp)
target_link_libraries(ultraai_test_mock_capabilities PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_mock_capabilities PRIVATE cxx_std_20)
add_test(NAME ultraai.mock_capabilities COMMAND ultraai_test_mock_capabilities)

add_executable(ultraai_test_mock_more_capabilities test_mock_more_capabilities.cpp)
target_link_libraries(ultraai_test_mock_more_capabilities PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_mock_more_capabilities PRIVATE cxx_std_20)
add_test(NAME ultraai.mock_more_capabilities COMMAND ultraai_test_mock_more_capabilities)

add_executable(ultraai_test_textllm_translator test_textllm_translator.cpp)
target_link_libraries(ultraai_test_textllm_translator PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_textllm_translator PRIVATE cxx_std_20)
add_test(NAME ultraai.textllm_translator COMMAND ultraai_test_textllm_translator)

add_executable(ultraai_test_agent test_agent.cpp)
target_link_libraries(ultraai_test_agent PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_agent PRIVATE cxx_std_20)
add_test(NAME ultraai.agent COMMAND ultraai_test_agent)

add_executable(ultraai_test_routing test_routing.cpp)
target_link_libraries(ultraai_test_routing PRIVATE UltraAI_Core)
target_compile_features(ultraai_test_routing PRIVATE cxx_std_20)
add_test(NAME ultraai.routing COMMAND ultraai_test_routing)

add_executable(ultraai_test_adapter_shared test_adapter_shared.cpp)
target_link_libraries(ultraai_test_adapter_shared PRIVATE UltraAI_AdapterShared)
target_compile_features(ultraai_test_adapter_shared PRIVATE cxx_std_20)
add_test(NAME ultraai.adapter_shared COMMAND ultraai_test_adapter_shared)

# Whether the user's own AI works, from one process to another.
find_package(Threads REQUIRED)
add_executable(ultraai_test_own_use test_own_use.cpp)
target_link_libraries(ultraai_test_own_use PRIVATE UltraAI_AdapterShared Threads::Threads)
target_include_directories(ultraai_test_own_use PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/include")
target_compile_features(ultraai_test_own_use PRIVATE cxx_std_20)
add_test(NAME ultraai.own_use COMMAND ultraai_test_own_use)

if(TARGET UltraAI_Pool)
    # The pool worker against a pool played in the process.
    find_package(Threads REQUIRED)
    add_executable(ultraai_test_pool test_pool.cpp)
    target_link_libraries(ultraai_test_pool PRIVATE UltraAI_Pool Threads::Threads)
    target_include_directories(ultraai_test_pool PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/include")
    target_compile_features(ultraai_test_pool PRIVATE cxx_std_20)
    add_test(NAME ultraai.pool COMMAND ultraai_test_pool)
    # A donor on the command line, for a trial against a real pool server:
    # Server/UltraAIPool/tests/test_share.py runs it.
    add_executable(ultraai_pool_share pool_share.cpp)
    target_link_libraries(ultraai_pool_share PRIVATE UltraAI_Pool Threads::Threads)
    target_compile_features(ultraai_pool_share PRIVATE cxx_std_20)
endif()

# Cassette support exists only when the vendored nlohmann/json was found
# (same probe as _shared/CMakeLists.txt).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party/nlohmann/json.hpp")
    add_executable(ultraai_test_cassette test_cassette.cpp)
    target_link_libraries(ultraai_test_cassette PRIVATE UltraAI_AdapterShared)
    target_compile_features(ultraai_test_cassette PRIVATE cxx_std_20)
    add_test(NAME ultraai.cassette COMMAND ultraai_test_cassette)
endif()

if(TARGET UltraAI_AdapterLlama)
    add_executable(ultraai_test_llamacpp_adapter test_llamacpp_adapter.cpp)
    target_link_libraries(ultraai_test_llamacpp_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterLlama)
    target_compile_features(ultraai_test_llamacpp_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.llamacpp_adapter COMMAND ultraai_test_llamacpp_adapter)

    # The inference checks run on a model fixture make_tiny_llama_gguf.py
    # writes at build time with the gguf-py of the llama.cpp checkout the
    # adapter was built from (a random one-layer llama with a chat
    # template, ~115 KB), so `ctest` exercises the adapter for real with no
    # download. The script needs Python with numpy; without them the fixture
    # is not written and the test self-skips its inference checks, saying
    # so. ULTRAAI_TEST_LLAMA_MODEL, when set in the test's environment,
    # points at the fixture; run the binary by hand with the variable set
    # to try another GGUF.
    get_property(_ultraai_llama_src GLOBAL PROPERTY ULTRAAI_LLAMACPP_RESOLVED_SOURCE_DIR)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(_ultraai_llama_fixture_ok FALSE)
    if(Python3_Interpreter_FOUND AND EXISTS "${_ultraai_llama_src}/gguf-py/gguf/gguf_writer.py")
        execute_process(COMMAND "${Python3_EXECUTABLE}" -c "import numpy"
                        RESULT_VARIABLE _ultraai_numpy_rc OUTPUT_QUIET ERROR_QUIET)
        if(_ultraai_numpy_rc EQUAL 0)
            set(_ultraai_llama_fixture_ok TRUE)
        endif()
    endif()
    if(_ultraai_llama_fixture_ok)
        set(_ultraai_llama_fixture "${CMAKE_CURRENT_BINARY_DIR}/tiny-llama.gguf")
        add_custom_command(
            OUTPUT "${_ultraai_llama_fixture}"
            COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/make_tiny_llama_gguf.py"
                    --gguf-py "${_ultraai_llama_src}/gguf-py"
                    --output "${_ultraai_llama_fixture}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/make_tiny_llama_gguf.py"
            COMMENT "Writing the llama.cpp adapter test's model fixture"
            VERBATIM)
        add_custom_target(ultraai_tiny_llama_gguf ALL DEPENDS "${_ultraai_llama_fixture}")
        add_dependencies(ultraai_test_llamacpp_adapter ultraai_tiny_llama_gguf)
        set_tests_properties(ultraai.llamacpp_adapter PROPERTIES
            ENVIRONMENT "ULTRAAI_TEST_LLAMA_MODEL=${_ultraai_llama_fixture}")
    else()
        message(STATUS "UltraAI: no Python with numpy (or no gguf-py next to "
                       "the llama.cpp sources) - the llama.cpp adapter test "
                       "skips its inference checks")
    endif()
endif()

if(TARGET UltraAI_AdapterMoonshine)
    add_executable(ultraai_test_moonshine_adapter test_moonshine_adapter.cpp)
    target_link_libraries(ultraai_test_moonshine_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterMoonshine)
    target_compile_features(ultraai_test_moonshine_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.moonshine_adapter COMMAND ultraai_test_moonshine_adapter)
    # Text on standard input to a WAV file: what scripts/tts_roundtrip.py
    # runs to measure a voice, and a way to hear one.
    add_executable(ultraai_moonshine_say moonshine_say.cpp)
    target_link_libraries(ultraai_moonshine_say PRIVATE UltraAI_AdapterMoonshine)
    target_compile_features(ultraai_moonshine_say PRIVATE cxx_std_20)
    # Windows finds onnxruntime.dll through PATH.
    get_property(_ultraai_moonshine_lib GLOBAL PROPERTY ULTRAAI_MOONSHINE_LIBRARY_PATH)
    if(WIN32)
        set_tests_properties(ultraai.moonshine_adapter PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_ultraai_moonshine_lib}")
    endif()

    # The synthesis checks need a voice. With ULTRAAI_MOONSHINE_TEST_ASSETS=ON
    # the configure step fetches the reviewed German one (six files, about
    # 47 MB) from Moonshine's own repository on Hugging Face, which has the
    # layout of its download host; they are checked against the SHA-256 the
    # files had on 2026-12-05. ULTRAAI_TEST_MOONSHINE_ASSETS in the test's
    # environment points at the folder; run the binary by hand with it set to
    # try another asset folder.
    option(ULTRAAI_MOONSHINE_TEST_ASSETS
           "Fetch the German Moonshine voice so the adapter test speaks" OFF)
    if(ULTRAAI_MOONSHINE_TEST_ASSETS)
        set(_ultraai_moonshine_assets "${CMAKE_CURRENT_BINARY_DIR}/moonshine-assets")
        set(_ultraai_moonshine_base
            "https://huggingface.co/moonshine-ai/moonshine-voice-assets/resolve/main/tts")
        set(_ultraai_moonshine_files
            "de/dict.tsv|a4df3e443fac0afe2fc19ecb2d713c277388949a6454c7656b3d3f0f9aad5446"
            "de/piper-voices/de_DE-thorsten-medium.upstream.model.ort|95df21ab4753823381b75ec6d6176b7f7695096e56e34692adcd13140077061d"
            "de/piper-voices/de_DE-thorsten-medium.upstream.weights.ort|ee438aad0de04b13b10e4a5e9e4b8bbbd03f020f98854b802edab8c926dee128"
            "de/piper-voices/de_DE-thorsten-medium.generator.model.ort|a3f746257cf1af7f63243af875c2c98b83ee17456fabc5a833b064360744a57d"
            "de/piper-voices/de_DE-thorsten-medium.generator.weights.ort|d855c8ab7b6a96309eea20042acf7e44b1d155dcbaadb3805b5d2cdfd12a71c3"
            "de/piper-voices/de_DE-thorsten-medium.onnx.json|974adee790533adb273a1ac88f49027d2a1b8f0f2cf4905954a4791e79264e85"
        )
        foreach(_entry IN LISTS _ultraai_moonshine_files)
            string(REPLACE "|" ";" _entry "${_entry}")
            list(GET _entry 0 _name)
            list(GET _entry 1 _sha)
            if(NOT EXISTS "${_ultraai_moonshine_assets}/${_name}")
                file(DOWNLOAD "${_ultraai_moonshine_base}/${_name}"
                     "${_ultraai_moonshine_assets}/${_name}"
                     EXPECTED_HASH SHA256=${_sha} TLS_VERIFY ON STATUS _status)
                list(GET _status 0 _code)
                if(NOT _code EQUAL 0)
                    file(REMOVE "${_ultraai_moonshine_assets}/${_name}")
                    message(FATAL_ERROR "UltraAI: could not fetch the Moonshine "
                                        "test voice file ${_name}: ${_status}")
                endif()
            endif()
        endforeach()
        set_property(TEST ultraai.moonshine_adapter APPEND PROPERTY
            ENVIRONMENT "ULTRAAI_TEST_MOONSHINE_ASSETS=${_ultraai_moonshine_assets}")
    endif()
endif()

# The offline translator. It needs no library and no download, so its test is
# built whether or not ULTRAAI_ADAPTER_MARIAN puts the adapter into
# UltraAI_Core: that way every platform's CI compiles and runs it. The checks
# on real models need the folder scripts/fetch_translation_models.py filled,
# named by ULTRAAI_TEST_MARIAN_MODELS in the test's environment; without it
# they say SKIP.
if(NOT TARGET UltraAI_AdapterMarian)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../adapters/marian"
                     "${CMAKE_CURRENT_BINARY_DIR}/adapter-marian" EXCLUDE_FROM_ALL)
endif()
add_executable(ultraai_test_marian_adapter test_marian_adapter.cpp)
target_link_libraries(ultraai_test_marian_adapter PRIVATE UltraAI_Core UltraAI_AdapterMarian UltraAI_AdapterShared)
target_include_directories(ultraai_test_marian_adapter PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../adapters/marian/src")
target_compile_features(ultraai_test_marian_adapter PRIVATE cxx_std_20)
if(ULTRAAI_ADAPTER_MARIAN)
    target_compile_definitions(ultraai_test_marian_adapter PRIVATE ULTRAAI_TEST_MARIAN_REGISTERED=1)
endif()
add_test(NAME ultraai.marian_adapter COMMAND ultraai_test_marian_adapter)
# Standard input translated line by line: a way to try the models. It links
# UltraAI_Core, which it does not call, for the framework's link options
# (--allow-shlib-undefined on Linux): the adapter links UltraNet privately, and
# CMake hands on no link option of a private dependency.
add_executable(ultraai_marian_translate marian_translate.cpp)
target_link_libraries(ultraai_marian_translate PRIVATE UltraAI_Core UltraAI_AdapterMarian)
target_compile_features(ultraai_marian_translate PRIVATE cxx_std_20)

if(TARGET UltraAI_AdapterAnthropic)
    add_executable(ultraai_test_anthropic_adapter test_anthropic_adapter.cpp)
    target_link_libraries(ultraai_test_anthropic_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterAnthropic)
    # The test inspects recorded request bodies with the same vendored
    # nlohmann/json the adapter serializes with.
    target_include_directories(ultraai_test_anthropic_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_anthropic_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.anthropic_adapter COMMAND ultraai_test_anthropic_adapter)

    # The OCR vision adapter on top of it, offline the same way.
    add_executable(ultraai_test_anthropic_vision test_anthropic_vision.cpp)
    target_link_libraries(ultraai_test_anthropic_vision PRIVATE
        UltraAI_Core UltraAI_AdapterAnthropic)
    target_include_directories(ultraai_test_anthropic_vision PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_anthropic_vision PRIVATE cxx_std_20)
    add_test(NAME ultraai.anthropic_vision COMMAND ultraai_test_anthropic_vision)
endif()

if(TARGET UltraAI_AdapterOpenAI)
    add_executable(ultraai_test_openai_adapter test_openai_adapter.cpp)
    target_link_libraries(ultraai_test_openai_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterOpenAI)
    # The test inspects recorded request bodies with the same vendored
    # nlohmann/json the adapter serializes with.
    target_include_directories(ultraai_test_openai_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_openai_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.openai_adapter COMMAND ultraai_test_openai_adapter)

    # Speech to text over the audio API, offline the same way.
    add_executable(ultraai_test_openai_speech test_openai_speech.cpp)
    target_link_libraries(ultraai_test_openai_speech PRIVATE
        UltraAI_Core UltraAI_AdapterOpenAI)
    target_include_directories(ultraai_test_openai_speech PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_openai_speech PRIVATE cxx_std_20)
    add_test(NAME ultraai.openai_speech COMMAND ultraai_test_openai_speech)
endif()

# Batches: the fallback through the core, the native Anthropic and OpenAI
# batch formats through ScriptedTransport.
if(TARGET UltraAI_AdapterAnthropic AND TARGET UltraAI_AdapterOpenAI)
    add_executable(ultraai_test_batch test_batch.cpp)
    target_link_libraries(ultraai_test_batch PRIVATE
        UltraAI_Core UltraAI_AdapterAnthropic UltraAI_AdapterOpenAI)
    target_include_directories(ultraai_test_batch PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_batch PRIVATE cxx_std_20)
    add_test(NAME ultraai.batch COMMAND ultraai_test_batch)
endif()

if(TARGET UltraAI_AdapterMiniMax)
    add_executable(ultraai_test_minimax_adapter test_minimax_adapter.cpp)
    target_link_libraries(ultraai_test_minimax_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterMiniMax)
    # The test inspects recorded request bodies with the same vendored
    # nlohmann/json the adapter serializes with.
    target_include_directories(ultraai_test_minimax_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_minimax_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.minimax_adapter COMMAND ultraai_test_minimax_adapter)
endif()

if(TARGET UltraAI_AdapterElevenLabs)
    add_executable(ultraai_test_elevenlabs_adapter test_elevenlabs_adapter.cpp)
    target_link_libraries(ultraai_test_elevenlabs_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterElevenLabs)
    # The test inspects recorded request bodies with the same vendored
    # nlohmann/json the adapter serializes with.
    target_include_directories(ultraai_test_elevenlabs_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_elevenlabs_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.elevenlabs_adapter COMMAND ultraai_test_elevenlabs_adapter)
endif()

if(TARGET UltraAI_AdapterQwen)
    add_executable(ultraai_test_qwen_adapter test_qwen_adapter.cpp)
    target_link_libraries(ultraai_test_qwen_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterQwen)
    target_include_directories(ultraai_test_qwen_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_qwen_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.qwen_adapter COMMAND ultraai_test_qwen_adapter)
endif()

if(TARGET UltraAI_AdapterQwenCloud)
    add_executable(ultraai_test_qwencloud_adapter test_qwencloud_adapter.cpp)
    target_link_libraries(ultraai_test_qwencloud_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterQwenCloud)
    # The test inspects recorded request bodies with the same vendored
    # nlohmann/json the adapter serializes with.
    target_include_directories(ultraai_test_qwencloud_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_qwencloud_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.qwencloud_adapter COMMAND ultraai_test_qwencloud_adapter)
endif()

if(TARGET UltraAI_AdapterColibri)
    add_executable(ultraai_test_colibri_adapter test_colibri_adapter.cpp)
    target_link_libraries(ultraai_test_colibri_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterColibri)
    target_include_directories(ultraai_test_colibri_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/include")
    target_compile_features(ultraai_test_colibri_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.colibri_adapter COMMAND ultraai_test_colibri_adapter)

    # Installing colibri: archives made in the test (VirtualFS) and checked
    # (UltraCrypt), as the installer does; in-tree only.
    if(TARGET VirtualFS AND TARGET UltraCrypt)
        add_executable(ultraai_test_colibri_install test_colibri_install.cpp)
        target_link_libraries(ultraai_test_colibri_install PRIVATE
            UltraAI_Core UltraAI_AdapterColibri VirtualFS UltraCrypt)
        if(ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
            target_link_libraries(ultraai_test_colibri_install PRIVATE ${ULTRACANVAS_LIBRARY})
        endif()
        target_include_directories(ultraai_test_colibri_install PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/include")
        target_compile_features(ultraai_test_colibri_install PRIVATE cxx_std_20)
        add_test(NAME ultraai.colibri_install COMMAND ultraai_test_colibri_install)
    endif()
endif()

if(TARGET UltraAI_AdapterComfyUI)
    add_executable(ultraai_test_comfyui_adapter test_comfyui_adapter.cpp)
    target_link_libraries(ultraai_test_comfyui_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterComfyUI)
    target_include_directories(ultraai_test_comfyui_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_comfyui_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.comfyui_adapter COMMAND ultraai_test_comfyui_adapter)
endif()

if(TARGET UltraAI_AdapterStableDiffusionCpp)
    add_executable(ultraai_test_sdcpp_adapter test_sdcpp_adapter.cpp)
    target_link_libraries(ultraai_test_sdcpp_adapter PRIVATE
        UltraAI_Core UltraAI_AdapterStableDiffusionCpp)
    target_include_directories(ultraai_test_sdcpp_adapter PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_test_sdcpp_adapter PRIVATE cxx_std_20)
    add_test(NAME ultraai.sdcpp_adapter COMMAND ultraai_test_sdcpp_adapter)
endif()

# The local runtime and the `local` provider, tested against a fake engine
# (fake_engine.cpp) over real loopback HTTP. In-tree only, like the runtime.
if(TARGET UltraAI_AdapterLocal AND TARGET VirtualFS)
    add_executable(ultraai_fake_engine fake_engine.cpp)
    target_include_directories(ultraai_fake_engine PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
    target_compile_features(ultraai_fake_engine PRIVATE cxx_std_20)
    if(WIN32)
        target_link_libraries(ultraai_fake_engine PRIVATE ws2_32)
    endif()

    add_executable(ultraai_test_local_runtime test_local_runtime.cpp)
    target_link_libraries(ultraai_test_local_runtime PRIVATE
        UltraAI_Core UltraAI_AdapterLocal UltraAI_Runtime VirtualFS)
    # The test reaches the runtime's internal parts (the pure fit and
    # command-line functions) through the module's private header.
    target_include_directories(ultraai_test_local_runtime PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../runtime/src")
    target_compile_features(ultraai_test_local_runtime PRIVATE cxx_std_20)
    add_test(NAME ultraai.local_runtime
             COMMAND ultraai_test_local_runtime $<TARGET_FILE:ultraai_fake_engine>)
endif()
