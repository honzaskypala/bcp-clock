# BCP Clock daemon for the Ulanzi TC002 (Linux): host build (Mac) and cross build (cmake/zig-armv7.cmake)
# (c) 2025 Honza Skýpala
# WTFPL license applies

cmake_minimum_required(VERSION 3.24)
project(bcpd C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE MinSizeRel)
endif()

set(BCP_VERSION "dev" CACHE STRING "Version string of the daemon")
option(BCP_TESTS "Build the lib/core unit tests against the Arduino shim" ON)

set(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# Debug output of the shared code (DEV_LOG, lib/devlog) goes to the daemon log; on every target, since BCP_DEV
# changes the class layout in lib/bcp
add_compile_definitions(BCP_DEV)

# ---- Dependencies ----

include(FetchContent)
FetchContent_Declare(ArduinoJson
    URL https://github.com/bblanchon/ArduinoJson/archive/refs/tags/v7.4.3.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(ArduinoJson)

# mbedTLS 3.6 LTS (release tarball: contains the generated sources, no python needed)
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(GEN_FILES OFF CACHE BOOL "" FORCE)
set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
set(USE_SHARED_MBEDTLS_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(mbedtls
    URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2
    URL_HASH SHA256=bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(mbedtls)

# Adafruit GFX: only the core drawing class (same version as the TC001 firmware), without BusIO;
# its own CMakeLists.txt is for ESP-IDF, so it is only downloaded (SOURCE_SUBDIR that does not exist)
FetchContent_Declare(AdafruitGFX
    URL https://github.com/adafruit/Adafruit-GFX-Library/archive/refs/tags/1.12.4.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    SOURCE_SUBDIR no-cmake)
FetchContent_MakeAvailable(AdafruitGFX)

# ---- Arduino shim ----

add_library(arduino STATIC arduino/WString.cpp)
target_include_directories(arduino PUBLIC arduino)
target_compile_definitions(arduino PUBLIC ARDUINO=100)  # Arduino 1.0+ API (Adafruit_GFX: size_t write())

# Settings and config page shims (lib/config): Preferences in a JSON file, a small WebServer
add_library(arduino_config STATIC arduino/Preferences.cpp arduino/WebServer.cpp)
target_link_libraries(arduino_config PUBLIC arduino ArduinoJson)

add_library(arduino_net STATIC arduino/WiFiClientSecure.cpp arduino/HTTPClient.cpp)
target_link_libraries(arduino_net PUBLIC arduino PRIVATE mbedtls)

# ---- Shared hardware independent code (same sources as the TC001 firmware) ----

file(GLOB CORE_SOURCES ${REPO_ROOT}/lib/core/*.cpp)
add_library(core STATIC ${CORE_SOURCES})
target_include_directories(core PUBLIC ${REPO_ROOT}/lib/core)
target_compile_definitions(core PUBLIC ARDUINOJSON_ENABLE_ARDUINO_STRING=1 ARDUINOJSON_ENABLE_ARDUINO_STREAM=1
    ARDUINOJSON_ENABLE_PROGMEM=0)
target_link_libraries(core PUBLIC arduino ArduinoJson)

add_library(bcp STATIC ${REPO_ROOT}/lib/bcp/bcpevent.cpp ${REPO_ROOT}/lib/bcp/bcproots.cpp)
target_include_directories(bcp PUBLIC ${REPO_ROOT}/lib/bcp)
target_link_libraries(bcp PUBLIC core arduino_net)

add_library(adafruit_gfx STATIC ${adafruitgfx_SOURCE_DIR}/Adafruit_GFX.cpp)
target_include_directories(adafruit_gfx PUBLIC ${adafruitgfx_SOURCE_DIR})
target_link_libraries(adafruit_gfx PUBLIC arduino)

file(GLOB GFX_SOURCES ${REPO_ROOT}/lib/gfx/*.cpp)
add_library(gfx STATIC ${GFX_SOURCES})
target_include_directories(gfx PUBLIC ${REPO_ROOT}/lib/gfx)
target_link_libraries(gfx PUBLIC adafruit_gfx core features)

# Build features of the TC002 (lib/features): the three modes of the TC001; WiFi belongs to the display firmware,
# BCP_FEATURE_WIFIMGR=1 (required by the BCP mode) is served by the stand-in arduino/wifimgr.h. The connection
# monitor gives the alerts of the TC001 (Tc002Hw does not reboot); the battery of the TC002 is read through the
# stock UI by the daemon itself, not by the ADC code of BCP_FEATURE_BATTERY.
add_library(features INTERFACE)
target_include_directories(features INTERFACE ${REPO_ROOT}/lib/features ${REPO_ROOT}/lib/devlog)
target_compile_definitions(features INTERFACE
    BCP_FEATURE_WIFIMGR=1 BCP_FEATURE_MDNS=0 BCP_FEATURE_BATTERY=0 BCP_FEATURE_CONNECTION_MONITOR=1
    BCP_FEATURE_BRIGHTNESS=0 BCP_FEATURE_EMOJI=1 BCP_MODE_BCP=1 BCP_MODE_OFFLINE=1 BCP_MODE_CHESS=1)

add_library(webui STATIC ${REPO_ROOT}/lib/webui/webui.cpp)
target_include_directories(webui PUBLIC ${REPO_ROOT}/lib/webui)
target_link_libraries(webui PUBLIC arduino)

add_library(config STATIC ${REPO_ROOT}/lib/config/config.cpp)
target_include_directories(config PUBLIC ${REPO_ROOT}/lib/config)
target_compile_definitions(config PRIVATE BCP_VERSION="${BCP_VERSION}")
target_link_libraries(config PUBLIC core webui features arduino_config)
target_link_libraries(config PRIVATE mbedtls)  # password hash of the config page

# ---- Daemon ----

# The modes of the TC001 (lib/modes) on top of the abstract Hw (lib/hw)
file(GLOB MODES_SOURCES ${REPO_ROOT}/lib/modes/*.cpp)
add_library(modes STATIC ${MODES_SOURCES} ${REPO_ROOT}/lib/hw/hw.cpp)
target_include_directories(modes PUBLIC ${REPO_ROOT}/lib/modes ${REPO_ROOT}/lib/hw)
target_link_libraries(modes PUBLIC bcp config core features)

add_executable(bcpd daemon/main.cpp daemon/frameoutput.cpp daemon/inputkeys.cpp daemon/localhttp.cpp
    daemon/logline.cpp daemon/overlay.cpp daemon/screen.cpp daemon/uiservice.cpp daemon/stocklog.cpp daemon/tc002hw.cpp)
target_compile_definitions(bcpd PRIVATE BCP_VERSION="${BCP_VERSION}")
find_package(Threads REQUIRED)
target_link_libraries(bcpd PRIVATE modes bcp gfx config Threads::Threads)

# ---- Unit tests (test/native), run on the host and on the TC002 ----

if(BCP_TESTS)
    FetchContent_Declare(Unity
        URL https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.1.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(Unity)
    target_compile_definitions(unity PUBLIC UNITY_SUPPORT_64)  # 64-bit asserts (time_t) on 32-bit ARM

    enable_testing()
    file(GLOB TEST_DIRS ${REPO_ROOT}/test/native/test_*)
    foreach(dir ${TEST_DIRS})
        get_filename_component(name ${dir} NAME)
        file(GLOB sources ${dir}/*.cpp)
        add_executable(${name} ${sources})
        target_link_libraries(${name} PRIVATE core webui unity)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()

    # TC002-only tests (devices/tc002/test); the label "network" marks tests that contact the live BCP API
    add_executable(test_bcp_tls test/test_bcp_tls/test_bcp_tls.cpp)
    target_link_libraries(test_bcp_tls PRIVATE bcp unity mbedtls)
    add_test(NAME test_bcp_tls COMMAND test_bcp_tls)
    set_tests_properties(test_bcp_tls PROPERTIES LABELS network)

    add_executable(test_tc002_screen test/test_tc002_screen/test_tc002_screen.cpp daemon/screen.cpp)
    target_link_libraries(test_tc002_screen PRIVATE gfx core unity)
    add_test(NAME test_tc002_screen COMMAND test_tc002_screen)

    add_executable(test_tc002_webserver test/test_tc002_webserver/test_tc002_webserver.cpp)
    target_link_libraries(test_tc002_webserver PRIVATE arduino_config unity Threads::Threads)
    add_test(NAME test_tc002_webserver COMMAND test_tc002_webserver)

    add_executable(test_tc002_preferences test/test_tc002_preferences/test_tc002_preferences.cpp)
    target_link_libraries(test_tc002_preferences PRIVATE config unity)
    add_test(NAME test_tc002_preferences COMMAND test_tc002_preferences)
    set_tests_properties(test_tc002_preferences PROPERTIES ENVIRONMENT "BCP_DATA_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-data")

    add_executable(test_tc002_overlay test/test_tc002_overlay/test_tc002_overlay.cpp daemon/overlay.cpp)
    target_link_libraries(test_tc002_overlay PRIVATE core unity)
    add_test(NAME test_tc002_overlay COMMAND test_tc002_overlay)

    # not a test itself: reference output for tools/tc002_awtrix_test.py
    add_executable(awtrix_oracle test/awtrix/oracle.cpp daemon/screen.cpp)
    target_link_libraries(awtrix_oracle PRIVATE gfx core)
endif()
