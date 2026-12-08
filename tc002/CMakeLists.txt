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

set(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

# ---- Dependencies ----

include(FetchContent)
FetchContent_Declare(ArduinoJson
    URL https://github.com/bblanchon/ArduinoJson/archive/refs/tags/v7.4.3.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(ArduinoJson)

# ---- Arduino shim ----

add_library(arduino STATIC arduino/WString.cpp)
target_include_directories(arduino PUBLIC arduino)

# ---- Shared hardware independent code (same sources as the TC001 firmware) ----

file(GLOB CORE_SOURCES ${REPO_ROOT}/lib/core/*.cpp)
add_library(core STATIC ${CORE_SOURCES})
target_include_directories(core PUBLIC ${REPO_ROOT}/lib/core)
target_compile_definitions(core PUBLIC ARDUINOJSON_ENABLE_ARDUINO_STRING=1)
target_link_libraries(core PUBLIC arduino ArduinoJson)

# ---- Daemon ----

add_executable(bcpd daemon/main.cpp)
target_compile_definitions(bcpd PRIVATE BCP_VERSION="${BCP_VERSION}")
target_link_libraries(bcpd PRIVATE core)

# ---- Unit tests (test/native), run on the host and on the TC002 ----

if(BCP_TESTS)
    FetchContent_Declare(Unity
        URL https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v2.6.1.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(Unity)
    target_compile_definitions(unity PUBLIC UNITY_SUPPORT_64)  # 64-bit asserts (time_t) on 32-bit ARM

    add_library(webui STATIC ${REPO_ROOT}/lib/webui/webui.cpp)
    target_include_directories(webui PUBLIC ${REPO_ROOT}/lib/webui)
    target_link_libraries(webui PUBLIC arduino)

    enable_testing()
    file(GLOB TEST_DIRS ${REPO_ROOT}/test/native/test_*)
    foreach(dir ${TEST_DIRS})
        get_filename_component(name ${dir} NAME)
        file(GLOB sources ${dir}/*.cpp)
        add_executable(${name} ${sources})
        target_link_libraries(${name} PRIVATE core webui unity)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
endif()
