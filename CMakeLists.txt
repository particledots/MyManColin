cmake_minimum_required(VERSION 3.22)

# macOS build settings. These must be set before project().
# Universal binary (Apple Silicon + Intel) so the same build runs on the M4 Mac mini
# and on the Intel Mac. Deployment target 11.0 = macOS Big Sur or newer.
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build for Apple Silicon and Intel")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(MyManColin VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(COLIN_BUILD_PLUGIN "Build the AU/VST3 plugin (needs JUCE)" ON)
option(COLIN_BUILD_TESTS  "Build the engine self-test" ON)
option(COLIN_BUILD_CHECK  "Build ColinCheck, the host-less test of the plugin layer (needs JUCE)" OFF)

if(COLIN_BUILD_TESTS)
    enable_testing()
endif()

# 1) The audio engine: plain C++, no plugin framework.
add_subdirectory(engine)

# 2) The plugin wrapper, controls and panel (JUCE).
if(COLIN_BUILD_PLUGIN OR COLIN_BUILD_CHECK)
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.17-security
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
    # The panel's fonts (built into the plugin so it looks and measures the same on every Mac and in the check).
    # SIL Open Font License; the licence files are beside them in plugin/Fonts.
    juce_add_binary_data(ColinFonts
        HEADER_NAME McFontData.h
        NAMESPACE   McFontData
        SOURCES
            plugin/Fonts/SpaceGrotesk-Regular.ttf
            plugin/Fonts/SpaceGrotesk-Medium.ttf
            plugin/Fonts/Marcellus-Regular.ttf
    )
    if(COLIN_BUILD_PLUGIN)
        add_subdirectory(plugin)
    endif()
    if(COLIN_BUILD_CHECK)
        add_subdirectory(check)
    endif()
endif()
