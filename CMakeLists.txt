cmake_minimum_required(VERSION 3.24)

project(
    PixelLink
    VERSION 0.1.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    # UTF-8 source and UI strings, independent of the developer's code page.
    add_compile_options(/utf-8)
endif()
set(PIXELLINK_MSVC_INCLUDE_PREFIX "" CACHE STRING "Optional localized MSVC /showIncludes prefix for Ninja")
if(MSVC AND NOT PIXELLINK_MSVC_INCLUDE_PREFIX STREQUAL "")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "${PIXELLINK_MSVC_INCLUDE_PREFIX}")
endif()

# ------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------

add_subdirectory(
    external/SDL
    EXCLUDE_FROM_ALL
)

function(pixellink_add_spdlog)
    # Keep these options local: SDL can stay shared while test logging is static.
    set(BUILD_SHARED_LIBS OFF)
    set(SPDLOG_BUILD_ALL OFF)
    set(SPDLOG_BUILD_SHARED OFF)
    set(SPDLOG_USE_STD_FORMAT ON)
    set(SPDLOG_FMT_EXTERNAL OFF)
    set(SPDLOG_FMT_EXTERNAL_HO OFF)
    set(SPDLOG_BUILD_EXAMPLE OFF)
    set(SPDLOG_BUILD_EXAMPLE_HO OFF)
    set(SPDLOG_BUILD_TESTS OFF)
    set(SPDLOG_BUILD_TESTS_HO OFF)
    set(SPDLOG_BUILD_BENCH OFF)
    set(SPDLOG_INSTALL OFF)
    add_subdirectory(external/spdlog EXCLUDE_FROM_ALL)
endfunction()

pixellink_add_spdlog()

# ------------------------------------------------------------
# Game Boy emulator core
# ------------------------------------------------------------

add_library(PixelLinkCore STATIC src/PixelLink/Core/CoreRegistry.cpp)
add_library(PixelLink::Core ALIAS PixelLinkCore)
target_include_directories(PixelLinkCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_library(PixelLinkNetplay STATIC src/PixelLink/Multiplayer/Session.cpp)
add_library(PixelLink::Netplay ALIAS PixelLinkNetplay)
target_include_directories(PixelLinkNetplay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_library(PixelLinkGameBoy STATIC
    src/PixelLink/GameBoy/APU.cpp
    src/PixelLink/GameBoy/Mapper/ROMOnly.cpp
    src/PixelLink/GameBoy/Mapper/MBC1.cpp
    src/PixelLink/GameBoy/Mapper/MBC3.cpp
    src/PixelLink/GameBoy/Mapper/MBC5.cpp
    src/PixelLink/GameBoy/Bus.cpp
    src/PixelLink/GameBoy/Cartridge.cpp
    src/PixelLink/GameBoy/CPU.cpp
    src/PixelLink/GameBoy/GameBoy.cpp
    src/PixelLink/GameBoy/GameBoyCore.cpp
    src/PixelLink/GameBoy/Joypad.cpp
    src/PixelLink/GameBoy/PPU.cpp
    src/PixelLink/GameBoy/Timer.cpp
    src/PixelLink/GameBoy/Serial.cpp
)

add_library(PixelLink::GameBoy ALIAS PixelLinkGameBoy)

target_include_directories(PixelLinkGameBoy
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(PixelLinkGameBoy PUBLIC PixelLink::Core)

add_library(PixelLinkNESBackend STATIC
    external/binjnes/src/common.c
    external/binjnes/src/cartdb.c
    external/binjnes/src/emulator.c
    src/PixelLink/NES/Backend.c
)
set_target_properties(PixelLinkNESBackend PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_include_directories(PixelLinkNESBackend PRIVATE external/binjnes/src)
if(MSVC)
    target_compile_definitions(PixelLinkNESBackend PRIVATE BINJNES_MSVC _CRT_SECURE_NO_WARNINGS)
    target_compile_options(PixelLinkNESBackend PRIVATE /wd4098 /wd4146)
elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(PixelLinkNESBackend PRIVATE BINJNES_CLANG)
else()
    target_compile_definitions(PixelLinkNESBackend PRIVATE BINJNES_GCC)
endif()

add_library(PixelLinkNES STATIC src/PixelLink/NES/ROM.cpp src/PixelLink/NES/NESCore.cpp)
add_library(PixelLink::NES ALIAS PixelLinkNES)
target_link_libraries(PixelLinkNES PUBLIC PixelLink::Core PRIVATE PixelLinkNESBackend)

add_library(PixelLinkRuntime STATIC src/PixelLink/Runtime/BuiltInCores.cpp)
add_library(PixelLink::Runtime ALIAS PixelLinkRuntime)
target_link_libraries(PixelLinkRuntime PUBLIC PixelLink::Core PRIVATE PixelLink::GameBoy PixelLink::NES)

# ------------------------------------------------------------
# Embeddable emulator
# ------------------------------------------------------------

add_library(PixelLinkEmulator STATIC
    src/PixelLink/Frontend/Emulator.cpp
)

add_library(PixelLink::Emulator ALIAS PixelLinkEmulator)

target_include_directories(PixelLinkEmulator
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(PixelLinkEmulator
    PUBLIC
        PixelLink::Core
        SDL3::SDL3
    PRIVATE
        PixelLink::Runtime
)

# ------------------------------------------------------------
# PixelLink application
# ------------------------------------------------------------

add_library(PixelLinkDesktop STATIC
    src/PixelLink/Frontend/ROMLibrary.cpp
    src/PixelLink/Frontend/TextRenderer.cpp
    src/PixelLink/Frontend/Application.cpp
)
target_link_libraries(PixelLinkDesktop PUBLIC PixelLink::Emulator PRIVATE PixelLink::Runtime)
target_compile_definitions(PixelLinkDesktop PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if(WIN32)
    target_link_libraries(PixelLinkDesktop PRIVATE gdi32 user32)
endif()

add_executable(PixelLink WIN32 src/PixelLink/Main.cpp)
target_link_libraries(PixelLink PRIVATE PixelLinkDesktop)
target_compile_definitions(PixelLink PRIVATE PIXELLINK_PROJECT_DIR="${CMAKE_SOURCE_DIR}")
add_custom_command(TARGET PixelLink POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/external/binjnes/LICENSE"
        "$<TARGET_FILE_DIR:PixelLink>/binjnes-LICENSE.txt"
    VERBATIM
)

# ------------------------------------------------------------
# Logging utilities
# ------------------------------------------------------------

add_library(PixelLinkUtils STATIC
    src/PixelLink/Utils/Logger.cpp
    src/PixelLink/Utils/ApplicationLog.cpp
)
add_library(PixelLink::Utils ALIAS PixelLinkUtils)
target_include_directories(PixelLinkUtils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(PixelLinkUtils PUBLIC spdlog::spdlog)
target_link_libraries(PixelLinkDesktop PRIVATE PixelLink::Utils)
target_link_libraries(PixelLink PRIVATE PixelLink::Utils)

# ------------------------------------------------------------
# Game Boy tests
# ------------------------------------------------------------

enable_testing()
add_library(PixelLinkTestSupport STATIC
    "src/PixelLink/Test/TestRunner.cpp"
)
add_library(PixelLink::TestSupport ALIAS PixelLinkTestSupport)
target_include_directories(PixelLinkTestSupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(PixelLinkTestSupport PUBLIC PixelLink::Utils)
target_compile_definitions(PixelLinkTestSupport PRIVATE
    PIXELLINK_TEST_LOG_DIR="${CMAKE_BINARY_DIR}/logs"
)

add_executable(ArchitectureTest Test/PixelLink/Architecture/Main.cpp)
target_link_libraries(ArchitectureTest PRIVATE PixelLink::Core PixelLink::GameBoy PixelLink::Netplay PixelLink::TestSupport)
add_test(NAME ArchitectureTest COMMAND ArchitectureTest)
set_tests_properties(ArchitectureTest PROPERTIES TIMEOUT 15 LABELS "architecture;automatic")

add_executable(LoggingTest Test/PixelLink/Logging/Main.cpp)
target_link_libraries(LoggingTest PRIVATE PixelLink::Utils)
add_test(NAME LoggingTest COMMAND LoggingTest)
set_tests_properties(LoggingTest PROPERTIES TIMEOUT 15 LABELS "logging;automatic")

add_executable(NESTest Test/PixelLink/NES/Main.cpp)
target_link_libraries(NESTest PRIVATE PixelLink::NES PixelLink::Runtime PixelLink::TestSupport)
target_compile_definitions(NESTest PRIVATE PIXELLINK_NES_TEST_DIR="${CMAKE_BINARY_DIR}/NESTest")
add_test(NAME NESTest COMMAND NESTest)
set_tests_properties(NESTest PROPERTIES TIMEOUT 30 LABELS "nes;automatic")
set(PIXELLINK_NES_ACCURACY_ROM_DIR "" CACHE PATH "Optional checkout of christopherpow/nes-test-roms")
if(NOT PIXELLINK_NES_ACCURACY_ROM_DIR STREQUAL "")
    add_test(NAME NESAccuracyTest COMMAND NESTest --accuracy "${PIXELLINK_NES_ACCURACY_ROM_DIR}")
    set_tests_properties(NESAccuracyTest PROPERTIES TIMEOUT 300 LABELS "nes;accuracy")
endif()

add_executable(GameBoyTest
    Test/PixelLink/GameBoy/Main.cpp
    Test/PixelLink/GameBoy/APUTest.cpp
    Test/PixelLink/GameBoy/APUAccuracyTest.cpp
    Test/PixelLink/GameBoy/BusTest.cpp
    Test/PixelLink/GameBoy/CartridgeTest.cpp
    Test/PixelLink/GameBoy/CPUTest.cpp
    Test/PixelLink/GameBoy/CoreTimingTest.cpp
    Test/PixelLink/GameBoy/HardwareAccuracyTest.cpp
    Test/PixelLink/GameBoy/InterruptTest.cpp
    Test/PixelLink/GameBoy/JoypadTest.cpp
    Test/PixelLink/GameBoy/MapperFactoryTest.cpp
    Test/PixelLink/GameBoy/MBC1Test.cpp
    Test/PixelLink/GameBoy/MBC3Test.cpp
    Test/PixelLink/GameBoy/MBC5Test.cpp
    Test/PixelLink/GameBoy/PPUTest.cpp
    Test/PixelLink/GameBoy/RTCTest.cpp
    Test/PixelLink/GameBoy/SaveTest.cpp
    Test/PixelLink/GameBoy/SerialTest.cpp
    Test/PixelLink/GameBoy/TimerIntegrationTest.cpp
    Test/PixelLink/GameBoy/TimerTest.cpp
)

target_link_libraries(GameBoyTest
    PRIVATE
        PixelLink::GameBoy
        PixelLink::TestSupport
)

target_compile_definitions(GameBoyTest
    PRIVATE
        PIXELLINK_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
        PIXELLINK_APU_TEST_DIR="${CMAKE_BINARY_DIR}/APUTest"
)

add_test(
    NAME GameBoyTest
    COMMAND GameBoyTest
)

# The hardware suite runs all 40 ROMs inside GameBoyTest and reports every
# failure before returning. Preserve the previous host budget across the set.
set_tests_properties(GameBoyTest PROPERTIES LABELS accuracy TIMEOUT 4800)

# ------------------------------------------------------------
# Emulator integration tests
# ------------------------------------------------------------

add_executable(FrontendTest
    Test/PixelLink/Frontend/Main.cpp
    Test/PixelLink/Frontend/AudioTest.cpp
    Test/PixelLink/Frontend/EmulatorTest.cpp
)

target_link_libraries(FrontendTest
    PRIVATE
        PixelLink::Emulator
        PixelLink::TestSupport
)

target_compile_definitions(FrontendTest
    PRIVATE
        PIXELLINK_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(
    NAME FrontendTest
    COMMAND FrontendTest
)

# Windows searches beside the executable for SDL's runtime DLL. Resolve the
# selected SDL target so this also works with multi-config generators and
# requires no copy when SDL is built as a static library.
function(pixellink_deploy_sdl_runtime target)
    if(WIN32)
        get_target_property(sdl_type SDL3::SDL3 TYPE)
        if(sdl_type STREQUAL "SHARED_LIBRARY")
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:SDL3::SDL3>"
                    "$<TARGET_FILE_DIR:${target}>"
                VERBATIM
            )
        endif()
    endif()
endfunction()

pixellink_deploy_sdl_runtime(FrontendTest)
pixellink_deploy_sdl_runtime(PixelLink)

# ------------------------------------------------------------
# Desktop application tests
# ------------------------------------------------------------

add_executable(DesktopTest
    Test/PixelLink/Desktop/Main.cpp
    Test/PixelLink/Desktop/AudioTest.cpp
    Test/PixelLink/Desktop/ROMLibraryTest.cpp
    Test/PixelLink/Desktop/ApplicationTest.cpp
    Test/PixelLink/Desktop/LocalGameTest.cpp
    Test/PixelLink/Desktop/LibraryPreviewTest.cpp
    Test/PixelLink/Desktop/CoreReuseTest.cpp
    Test/PixelLink/Desktop/NESIntegrationTest.cpp
    Test/PixelLink/Desktop/ConsoleWorkspaceTest.cpp
    Test/PixelLink/Desktop/TestUtils.cpp
    # Reuse the automatic audio check also run by FrontendTest.
    Test/PixelLink/Frontend/AudioTest.cpp
)
target_link_libraries(DesktopTest PRIVATE PixelLinkDesktop PixelLink::TestSupport)
target_compile_definitions(DesktopTest PRIVATE PIXELLINK_DESKTOP_TEST_DIR="${CMAKE_BINARY_DIR}/DesktopTest")
target_compile_definitions(DesktopTest PRIVATE PIXELLINK_PROJECT_DIR="${CMAKE_SOURCE_DIR}")
pixellink_deploy_sdl_runtime(DesktopTest)
add_test(NAME DesktopTest COMMAND DesktopTest)
set_tests_properties(DesktopTest PROPERTIES TIMEOUT 90 LABELS "frontend;automatic")
# The existing FrontendTest intentionally opens a user-controlled game window.
set_tests_properties(FrontendTest PROPERTIES LABELS "frontend;interactive")
