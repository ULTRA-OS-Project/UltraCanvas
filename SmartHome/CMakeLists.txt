# SmartHome/CMakeLists.txt
# Smart Home — devices, rooms, scenes and automations for the connected home,
# behind one API that hides the protocol differences.
#
# Two targets, matching the two layers described in STATUS.md:
#   SmartHome    — the engine and the public facade (no UI dependency)
#   SmartHomeUI  — the dashboard widgets, needs the UltraCanvas UI library
#
# The five protocol backends are each behind their own option, all ON by
# default: none needs a third party (see "Protocol backends" below).
# Turning an option on defines ULTRACANVAS_SMARTHOME_<NAME>, which is what
# core/SmartHomeProtocolRegistry.cpp keys off to register that backend's
# factory. With all of them off the module still builds and runs — it simply
# has no protocols until an application registers one of its own through
# SmartHomeAPI::RegisterProtocol.
# Version: 0.3.0 - every backend ON: Matter, Thread and Z-Wave in-tree too
# Version: 0.2.0 - KNX and Zigbee ON by default: neither needs a third party
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

# ── The engine and the public facade ─────────────────────────────────────────

set(SMARTHOME_SOURCES
    core/UltraCanvasSmartHomeManager.cpp
    core/SmartHomeProtocolRegistry.cpp
    core/SmartHomeStore.cpp
    core/SmartHomeAutomationEngine.cpp
    # Where a phone says who is home: a small HTTP listener (off until started).
    core/SmartHomePresenceHook.cpp
    # The demo home: no radio, no third party, so it is always built and
    # always registered (SmartHomeProtocolType::Simulated).
    protocols/Simulated/SimulatedProtocol.cpp
    # mDNS / DNS-SD querier shared by the backends that find things on the
    # network (Thread's border routers, Matter's nodes).
    protocols/Shared/SmartHomeMdns.cpp
)

# ── Protocol backends ────────────────────────────────────────────────────────
#
# Every backend needs no third party - Matter's controller stack and crypto
# in protocols/Matter/stack/, Thread's border-router discovery over mDNS,
# KNXnet/IP over sockets, the ASH / EZSP layers in protocols/Zigbee/ezsp/ and
# the Serial API in protocols/ZWave/serialapi/ - so they are all ON: an
# application then finds Matter devices and Thread border routers on the
# network, a KNX gateway, or a Zigbee or Z-Wave stick on a serial port, and
# without one reports "no adapter" rather than "not in this build".

option(ULTRACANVAS_SMARTHOME_MATTER "Build the Matter backend (controller over IP; stack and crypto in-tree, no third party)" ON)
option(ULTRACANVAS_SMARTHOME_THREAD "Build the Thread backend (border routers over mDNS; in-tree, no third party)" ON)
option(ULTRACANVAS_SMARTHOME_ZIGBEE "Build the Zigbee backend (EZSP over a serial stick; ASH/EZSP in-tree, no third party)" ON)
option(ULTRACANVAS_SMARTHOME_ZWAVE  "Build the Z-Wave backend (Serial API over a USB stick; in-tree, no third party)" ON)
option(ULTRACANVAS_SMARTHOME_KNX    "Build the KNX backend (KNXnet/IP over sockets, no third party)" ON)

# ── Which backends can actually be built ─────────────────────────────────────
#
# None needs a vendor SDK any more; the check stays so that a backend which
# one day does can name what is missing at configure time, rather than with
# a wall of missing-header output from the compiler.

set(_sh_backends "")
foreach(_sh_proto Matter Thread Zigbee ZWave KNX)
    string(TOUPPER ${_sh_proto} _sh_upper)
    if(NOT ULTRACANVAS_SMARTHOME_${_sh_upper})
        continue()
    endif()

    set(_sh_missing "")
    if(_sh_proto STREQUAL "Matter")
        # The controller, PASE / CASE, the Interaction Model and the crypto
        # (SHA-256, HKDF, PBKDF2, AES-CCM, P-256) are in protocols/Matter/stack.
    # Thread finds the home's border routers over mDNS (protocols/Shared) and
    # needs nothing else; its devices are Matter devices.
    elseif(_sh_proto STREQUAL "Zigbee")
        # EZSP only. The backend also carries TI Z-Stack (ZNP) branches, but
        # every one of them is `return false; // Not implemented`, so offering
        # the choice would only invite someone to pick the half that does
        # nothing. Those branches stay inert: nothing defines
        # ULTRACANVAS_WITH_ZSTACK.
        # The ASH framing and EZSP frame layers are in ezsp/ in this repository,
        # so this backend needs no vendor library. What it does need is a serial
        # NCP at run time.
    # Z-Wave speaks the controller's Serial API, which is in serialapi/ in this
    # repository: like Zigbee it needs no vendor library, only a stick at run
    # time (any 500- or 700-series controller: Aeotec Z-Stick, Zooz ZST10,
    # UZB, Silicon Labs UZB-7). Its S0 / S2 security (security/) uses the AES,
    # AES-CCM and random numbers of Matter's in-tree crypto, built with it.
    endif()
    # KNX speaks KNXnet/IP straight over sockets and needs nothing.

    if(_sh_missing)
        string(REPLACE ";" ", " _sh_missing_text "${_sh_missing}")
        message(FATAL_ERROR
            "ULTRACANVAS_SMARTHOME_${_sh_upper}=ON but ${_sh_missing_text} "
            "not found. Install it, or leave the option OFF. "
            "See SmartHome/STATUS.md.")
    endif()

    list(APPEND SMARTHOME_SOURCES protocols/${_sh_proto}/${_sh_proto}Protocol.cpp)
    if(_sh_proto STREQUAL "Zigbee")
        list(APPEND SMARTHOME_SOURCES
             protocols/Zigbee/ZigbeeProtocolState.cpp
             protocols/Zigbee/ZigbeeDevices.cpp
             protocols/Zigbee/ZigbeeInstallCode.cpp
             protocols/Zigbee/ezsp/AshCodec.cpp
             protocols/Zigbee/ezsp/EzspFrame.cpp
             protocols/Zigbee/ezsp/AshTransport.cpp)
        # Install codes hash to link keys with AES-128 (Matter's in-tree crypto).
        if(NOT "protocols/Matter/stack/MatterCrypto.cpp" IN_LIST SMARTHOME_SOURCES)
            list(APPEND SMARTHOME_SOURCES protocols/Matter/stack/MatterCrypto.cpp)
        endif()
    endif()
    if(_sh_proto STREQUAL "KNX")
        list(APPEND SMARTHOME_SOURCES
             protocols/KNX/KNXProtocolState.cpp
             protocols/KNX/KNXModel.cpp
             protocols/KNX/KNXImport.cpp
             protocols/KNX/KNXDevices.cpp)
    endif()
    if(_sh_proto STREQUAL "Matter")
        list(APPEND SMARTHOME_SOURCES
             protocols/Matter/MatterDevices.cpp
             protocols/Matter/stack/MatterCrypto.cpp
             protocols/Matter/stack/MatterTlv.cpp
             protocols/Matter/stack/MatterSetupPayload.cpp
             protocols/Matter/stack/MatterSpake2p.cpp
             protocols/Matter/stack/MatterMessage.cpp
             protocols/Matter/stack/MatterExchange.cpp
             protocols/Matter/stack/MatterCertificate.cpp
             protocols/Matter/stack/MatterAttestation.cpp
             protocols/Matter/stack/MatterTrustStoreData.cpp
             protocols/Matter/stack/MatterFabric.cpp
             protocols/Matter/stack/MatterSecureChannel.cpp
             protocols/Matter/stack/MatterInteraction.cpp
             protocols/Matter/stack/MatterController.cpp)
    endif()
    if(_sh_proto STREQUAL "ZWave")
        list(APPEND SMARTHOME_SOURCES
             protocols/ZWave/ZWaveDevices.cpp
             protocols/ZWave/serialapi/ZWaveSerialFrame.cpp
             protocols/ZWave/serialapi/ZWaveCommandClasses.cpp
             protocols/ZWave/serialapi/ZWaveSerialPort.cpp
             protocols/ZWave/serialapi/ZWaveSerialApi.cpp
             protocols/ZWave/ZWaveProtocolSecurity.cpp
             protocols/ZWave/security/ZWaveSecurity.cpp
             protocols/ZWave/security/ZWaveSecurityCrypto.cpp)
        if(NOT "protocols/Matter/stack/MatterCrypto.cpp" IN_LIST SMARTHOME_SOURCES)
            list(APPEND SMARTHOME_SOURCES protocols/Matter/stack/MatterCrypto.cpp)
        endif()
    endif()
    list(APPEND _sh_backends ${_sh_proto})
endforeach()

add_library(SmartHome STATIC ${SMARTHOME_SOURCES})
set_target_properties(SmartHome PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "smarthome")
target_compile_features(SmartHome PUBLIC cxx_std_20)
target_include_directories(SmartHome PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../UltraCanvas/include)
target_include_directories(SmartHome PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core
                                             ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Simulated
                                             ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Shared)
if(WIN32)
    # Sockets for KNX, the mDNS querier and the presence hook.
    target_link_libraries(SmartHome PUBLIC ws2_32)
endif()
# The public headers reach UltraCanvasUIElement.h, whose render context
# includes cairo. Those include paths (Homebrew's on macOS, vcpkg's on
# Windows) are the UltraCanvas target's public interface, so the engine has
# to link it, not just name its header directory — otherwise the build works
# wherever cairo happens to be on the default include path and fails
# everywhere else, which is how the macOS arm64 CI job found this.
if(ULTRACANVAS_LIBRARY)
    target_link_libraries(SmartHome PUBLIC ${ULTRACANVAS_LIBRARY})
endif()

# smarthome.db is an UltraDatabase (SQLite) store. Without SQLite the store
# compiles to one that refuses to open, and everything else still works.
# Linked through the module's home, never the uc-database archive: on a shared
# core the archive is already inside libUltraCanvas, and linking it here too
# gave the app a second copy of UltraDatabase's code and global state (see
# "MODULE HOMES" in UltraCanvas/CMakeLists.txt).
if(TARGET UltraDatabase)
    target_link_libraries(SmartHome PRIVATE UltraDatabase)
    target_compile_definitions(SmartHome PRIVATE ULTRACANVAS_SMARTHOME_HAS_STORE=1)
    message(STATUS "  [✓] SmartHome store - smarthome.db over UltraDatabase")
else()
    message(STATUS "  [−] SmartHome store - SKIPPED (UltraDatabase not built: no SQLite)")
endif()

# One definition per enabled backend, and its headers on the private include
# path. SmartHomeProtocolRegistry.cpp reads these to decide what to register.
foreach(_sh_proto ${_sh_backends})
    string(TOUPPER ${_sh_proto} _sh_upper)
    target_compile_definitions(SmartHome PRIVATE ULTRACANVAS_SMARTHOME_${_sh_upper}=1)
    if(_sh_proto STREQUAL "Matter")
        target_include_directories(SmartHome PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack)
        if(WIN32)
            # Random numbers for keys and nonces (BCryptGenRandom).
            target_link_libraries(SmartHome PUBLIC bcrypt)
        endif()
    endif()
    if(_sh_proto STREQUAL "ZWave")
        # MatterCrypto.h for the security layer's AES and random numbers.
        target_include_directories(SmartHome PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack)
        if(WIN32)
            # The serial port list comes from HARDWARE\\DEVICEMAP\\SERIALCOMM;
            # keys and nonces from BCryptGenRandom.
            target_link_libraries(SmartHome PUBLIC advapi32 bcrypt)
        endif()
    endif()
    if(_sh_proto STREQUAL "Zigbee")
        # Selects the EZSP half of the backend's #ifdef pairs; MatterCrypto.h
        # for the install-code hash.
        target_compile_definitions(SmartHome PRIVATE ULTRACANVAS_WITH_EZSP=1)
        target_include_directories(SmartHome PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack)
        if(WIN32)
            target_link_libraries(SmartHome PUBLIC bcrypt)   # MatterCrypto's random numbers
        endif()
    endif()
    target_include_directories(SmartHome PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/${_sh_proto})
endforeach()

find_package(Threads REQUIRED)
target_link_libraries(SmartHome PUBLIC Threads::Threads)

if(_sh_backends)
    string(REPLACE ";" ", " _sh_list "${_sh_backends}")
    message(STATUS "  [✓] SmartHome - ENABLED (target: SmartHome, backends: ${_sh_list})")
else()
    message(STATUS "  [✓] SmartHome - ENABLED (target: SmartHome, no protocol backends)")
endif()

# ── The dashboard widgets ────────────────────────────────────────────────────

if(NOT ULTRACANVAS_LIBRARY)
    message(STATUS "  [−] SmartHomeUI - SKIPPED (UltraCanvas UI library not built)")
    return()
endif()

# Every widget the headers declare now has an implementation.
add_library(SmartHomeUI STATIC
    ui/UltraCanvasSmartHomeDeviceCard.cpp
    ui/UltraCanvasSmartHomePanel.cpp
    ui/UltraCanvasSmartHomeDeviceControl.cpp
    ui/UltraCanvasSmartHomeDialogs.cpp
    ui/UltraCanvasSmartHomeEditors.cpp
    ui/UltraCanvasSmartHomeAdvanced.cpp
    ui/UltraCanvasSmartHomeIcons.cpp)
set_target_properties(SmartHomeUI PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "smarthome_ui")
target_compile_features(SmartHomeUI PUBLIC cxx_std_20)
target_include_directories(SmartHomeUI PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
    ${ULTRACANVAS_INCLUDE_DIRS})
target_link_libraries(SmartHomeUI PUBLIC SmartHome ${ULTRACANVAS_LIBRARY})
message(STATUS "  [✓] SmartHomeUI - ENABLED (target: SmartHomeUI)")

# ── Tests ────────────────────────────────────────────────────────────────────

# The option and the top-level enable_testing() live in the root CMakeLists,
# where every other suite declares them.
if(ULTRACANVAS_BUILD_SMARTHOME_TESTS)
    add_executable(SmartHomeFacadeTest tests/FacadeTest.cpp)
    target_link_libraries(SmartHomeFacadeTest PRIVATE SmartHome)

    # Several listeners per notification, and safe removal.
    add_executable(SmartHomeListenerTest tests/ListenerTest.cpp)
    target_link_libraries(SmartHomeListenerTest PRIVATE SmartHome)
    add_test(NAME SmartHomeListener COMMAND SmartHomeListenerTest)

    # The demo home, on a clock the test drives, through the facade.
    add_executable(SmartHomeSimulatedTest tests/SimulatedTest.cpp)
    target_link_libraries(SmartHomeSimulatedTest PRIVATE SmartHome)
    target_include_directories(SmartHomeSimulatedTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/core
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Simulated)
    add_test(NAME SmartHomeSimulated COMMAND SmartHomeSimulatedTest)

    # Where a phone says who is home: the presence hook's requests, token
    # and limits, a real connection on the loopback, and the facade.
    add_executable(SmartHomePresenceHookTest tests/PresenceHookTest.cpp)
    target_link_libraries(SmartHomePresenceHookTest PRIVATE SmartHome)
    target_include_directories(SmartHomePresenceHookTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core)
    add_test(NAME SmartHomePresenceHook COMMAND SmartHomePresenceHookTest)

    # The store and the automation engine, on a clock the test sets.
    add_executable(SmartHomeAutomationTest tests/AutomationTest.cpp)
    target_link_libraries(SmartHomeAutomationTest PRIVATE SmartHome)
    target_include_directories(SmartHomeAutomationTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/core
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Simulated)
    if(TARGET UltraDatabase)
        target_compile_definitions(SmartHomeAutomationTest PRIVATE ULTRACANVAS_SMARTHOME_HAS_STORE=1)
    endif()
    add_test(NAME SmartHomeAutomation COMMAND SmartHomeAutomationTest)

    # The home's rooms, with and without smarthome.db.
    add_executable(SmartHomeHomeModelTest tests/HomeModelTest.cpp)
    target_link_libraries(SmartHomeHomeModelTest PRIVATE SmartHome)
    target_include_directories(SmartHomeHomeModelTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/core
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Simulated)
    if(TARGET UltraDatabase)
        target_compile_definitions(SmartHomeHomeModelTest PRIVATE ULTRACANVAS_SMARTHOME_HAS_STORE=1)
    endif()
    add_test(NAME SmartHomeHomeModel COMMAND SmartHomeHomeModelTest)

    # Pure framing, so it builds whether or not the Zigbee backend is on.
    add_executable(SmartHomeAshCodecTest tests/AshCodecTest.cpp
                   protocols/Zigbee/ezsp/AshCodec.cpp)
    target_include_directories(SmartHomeAshCodecTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Zigbee/ezsp)
    add_test(NAME SmartHomeAshCodec COMMAND SmartHomeAshCodecTest)

    # Likewise: EZSP, APS, ZDO and ZCL are byte layouts, testable anywhere.
    add_executable(SmartHomeEzspFrameTest tests/EzspFrameTest.cpp
                   protocols/Zigbee/ezsp/EzspFrame.cpp)
    target_include_directories(SmartHomeEzspFrameTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Zigbee/ezsp)
    add_test(NAME SmartHomeEzspFrame COMMAND SmartHomeEzspFrameTest)

    add_executable(SmartHomeWidgetTest tests/WidgetTest.cpp)
    target_link_libraries(SmartHomeWidgetTest PRIVATE SmartHomeUI)

    # The Z-Wave Serial API: frames, command classes and, where a pseudo
    # terminal exists, a fake controller talked to end to end.
    if("ZWave" IN_LIST _sh_backends)
        add_executable(SmartHomeZWaveSerialTest tests/ZWaveSerialTest.cpp)
        target_link_libraries(SmartHomeZWaveSerialTest PRIVATE SmartHome)
        target_include_directories(SmartHomeZWaveSerialTest PRIVATE
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ZWave
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ZWave/serialapi)
        if(UNIX AND NOT APPLE)
            target_link_libraries(SmartHomeZWaveSerialTest PRIVATE util)
        endif()
        add_test(NAME SmartHomeZWaveSerial COMMAND SmartHomeZWaveSerialTest)

        # S0 and S2: the cryptography against RFC and zwave-js values, the
        # security layer between two ends, and locks that join a fake
        # controller - one with its PIN, one with S0, one with a wrong PIN.
        add_executable(SmartHomeZWaveSecurityTest tests/ZWaveSecurityTest.cpp)
        target_link_libraries(SmartHomeZWaveSecurityTest PRIVATE SmartHome)
        target_include_directories(SmartHomeZWaveSecurityTest PRIVATE
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ZWave
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ZWave/serialapi
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ZWave/security)
        if(UNIX AND NOT APPLE)
            target_link_libraries(SmartHomeZWaveSecurityTest PRIVATE util)
        endif()
        add_test(NAME SmartHomeZWaveSecurity COMMAND SmartHomeZWaveSecurityTest)
        set_tests_properties(SmartHomeZWaveSecurity PROPERTIES TIMEOUT 300)
    endif()

    # The KNX backend against a simulated KNXnet/IP gateway on 127.0.0.1:
    # ETS imports, the devices they make, the exact telegrams of each
    # command, the tunnel's sequence numbers, resends and reconnects, and the
    # kept table.
    if("KNX" IN_LIST _sh_backends)
        add_executable(SmartHomeKNXGatewayTest tests/KNXGatewayTest.cpp)
        target_link_libraries(SmartHomeKNXGatewayTest PRIVATE SmartHome)
        target_include_directories(SmartHomeKNXGatewayTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/KNX)
        add_test(NAME SmartHomeKNXGateway COMMAND SmartHomeKNXGatewayTest)
        set_tests_properties(SmartHomeKNXGateway PROPERTIES TIMEOUT 120)
    endif()

    # The Zigbee backend end to end against a fake EZSP stick on a pseudo
    # terminal: joins, interviews, reporting, IAS enrolment, the device
    # objects, commands and the saved device list.
    if("Zigbee" IN_LIST _sh_backends)
        add_executable(SmartHomeZigbeeNcpTest tests/ZigbeeNcpTest.cpp)
        target_link_libraries(SmartHomeZigbeeNcpTest PRIVATE SmartHome)
        target_include_directories(SmartHomeZigbeeNcpTest PRIVATE
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Zigbee
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Zigbee/ezsp)
        if(UNIX AND NOT APPLE)
            target_link_libraries(SmartHomeZigbeeNcpTest PRIVATE util)
        endif()
        add_test(NAME SmartHomeZigbeeNcp COMMAND SmartHomeZigbeeNcpTest)
        set_tests_properties(SmartHomeZigbeeNcp PROPERTIES TIMEOUT 180)
    endif()

    # The mDNS querier: the codec, and a live browse where multicast works.
    add_executable(SmartHomeMdnsTest tests/MdnsTest.cpp)
    target_link_libraries(SmartHomeMdnsTest PRIVATE SmartHome)
    target_include_directories(SmartHomeMdnsTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Shared)
    add_test(NAME SmartHomeMdns COMMAND SmartHomeMdnsTest)

    # Thread: reading a border router's announcement, and finding one.
    if("Thread" IN_LIST _sh_backends)
        add_executable(SmartHomeThreadBorderRouterTest tests/ThreadBorderRouterTest.cpp)
        target_link_libraries(SmartHomeThreadBorderRouterTest PRIVATE SmartHome)
        target_include_directories(SmartHomeThreadBorderRouterTest PRIVATE
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Thread
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Shared)
        add_test(NAME SmartHomeThreadBorderRouter COMMAND SmartHomeThreadBorderRouterTest)
    endif()

    # Matter's in-tree crypto (SHA-256, HKDF, PBKDF2, AES-CCM, P-256 ECDSA and
    # ECDH) against published vectors. It needs nothing but the C++ library,
    # so it builds whether or not the Matter backend does.
    add_executable(SmartHomeMatterCryptoTest tests/MatterCryptoTest.cpp
                   protocols/Matter/stack/MatterCrypto.cpp)
    target_include_directories(SmartHomeMatterCryptoTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack)
    if(WIN32)
        target_link_libraries(SmartHomeMatterCryptoTest PRIVATE bcrypt)
    endif()
    add_test(NAME SmartHomeMatterCrypto COMMAND SmartHomeMatterCryptoTest)

    # The Matter stack's codecs and key exchange: TLV against the spec's
    # examples, setup codes (manual and QR) and SPAKE2+ against values from
    # another implementation.
    add_executable(SmartHomeMatterStackTest tests/MatterStackTest.cpp
                   protocols/Matter/stack/MatterTlv.cpp
                   protocols/Matter/stack/MatterSetupPayload.cpp
                   protocols/Matter/stack/MatterSpake2p.cpp
                   protocols/Matter/stack/MatterCrypto.cpp)
    target_include_directories(SmartHomeMatterStackTest PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack)
    if(WIN32)
        target_link_libraries(SmartHomeMatterStackTest PRIVATE bcrypt)
    endif()
    add_test(NAME SmartHomeMatterStack COMMAND SmartHomeMatterStackTest)

    # The whole Matter handshake against a simulated device on the loopback:
    # commissioning (PASE, device attestation against the built-in trust
    # store, CASE), subscriptions, commands, a second admin and removal. No
    # matter.js, no mDNS.
    if("Matter" IN_LIST _sh_backends)
        add_executable(SmartHomeMatterHandshakeTest tests/MatterHandshakeTest.cpp
                       tests/MatterDeviceSimulator.cpp)
        target_link_libraries(SmartHomeMatterHandshakeTest PRIVATE SmartHome)
        target_include_directories(SmartHomeMatterHandshakeTest PRIVATE
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Matter/stack
                                   ${CMAKE_CURRENT_SOURCE_DIR}/protocols/Shared)
        add_test(NAME SmartHomeMatterHandshake COMMAND SmartHomeMatterHandshakeTest)
        set_tests_properties(SmartHomeMatterHandshake PROPERTIES TIMEOUT 300)
    endif()


    add_test(NAME SmartHomeFacade COMMAND SmartHomeFacadeTest)
    add_test(NAME SmartHomeWidgets COMMAND SmartHomeWidgetTest)
    message(STATUS "  [✓] SmartHome tests - ENABLED")
endif()
