cmake_minimum_required(VERSION 3.22)

project(JoueTekPlay VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Universal binary on macOS (Apple Silicon + Intel)
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE submodule is missing. Run: git submodule update --init --recursive")
endif()

add_subdirectory(libs/JUCE)

juce_add_gui_app(JoueTekPlay
    PRODUCT_NAME "JoueTekPlay"
    COMPANY_NAME "JoueTekPlay"
    BUNDLE_ID "com.jouetekplay.app"
    VERSION ${PROJECT_VERSION}
    MICROPHONE_PERMISSION_ENABLED FALSE)

juce_generate_juce_header(JoueTekPlay)

target_sources(JoueTekPlay
    PRIVATE
        src/Main.cpp
        src/MainComponent.cpp
        src/midi/JoueDevice.cpp
        src/midi/JoueDeviceMatcher.cpp
        src/midi/PadDetector.cpp
        src/midi/PadProtocol.cpp)

target_include_directories(JoueTekPlay PRIVATE src)

target_compile_definitions(JoueTekPlay
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:JoueTekPlay,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:JoueTekPlay,JUCE_VERSION>")

target_link_libraries(JoueTekPlay
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Unit tests (juce::UnitTest), run with ctest
option(JOUETEKPLAY_BUILD_TESTS "Build the unit tests" ON)

if(JOUETEKPLAY_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(JoueTekPlayTests
        PRODUCT_NAME "JoueTekPlayTests")

    target_sources(JoueTekPlayTests
        PRIVATE
            tests/TestMain.cpp
            tests/JoueDeviceMatcherTests.cpp
            tests/PadProtocolTests.cpp
            src/midi/JoueDeviceMatcher.cpp
            src/midi/PadProtocol.cpp)

    target_include_directories(JoueTekPlayTests PRIVATE src)

    target_compile_definitions(JoueTekPlayTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)

    target_link_libraries(JoueTekPlayTests
        PRIVATE
            juce::juce_audio_devices
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME JoueTekPlayTests COMMAND JoueTekPlayTests)
endif()
