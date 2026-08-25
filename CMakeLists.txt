cmake_minimum_required(VERSION 3.22)

project(FlStudioClone VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(ThirdParty/JUCE)

juce_add_gui_app(FlStudioClone
    PRODUCT_NAME "FL Studio Clone"
    COMPANY_NAME "Martez"
    BUNDLE_ID com.martez.flstudioclone)

target_sources(FlStudioClone PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/Theme.cpp
    Source/BrowserPanel.cpp
    Source/AudioEngine.cpp
    Source/SequencerSource.cpp
    Source/PlaylistPanel.cpp
    Source/PianoRoll.cpp
    Source/ProjectIO.cpp
    Source/ChannelRack.cpp
    Source/TransportBar.cpp)

target_include_directories(FlStudioClone PRIVATE Source)

target_compile_definitions(FlStudioClone PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="FL Studio Clone"
    JUCE_APPLICATION_VERSION_STRING="0.1.0"
    FLCLONE_PACKS_PATH="${CMAKE_CURRENT_SOURCE_DIR}/Packs")

# Windows: enable ASIO (uses the ASIO headers bundled with JUCE - see
# ThirdParty/JUCE/modules/juce_audio_devices/native/asio/LICENSE.txt).
if (WIN32)
    target_compile_definitions(FlStudioClone PRIVATE
        JUCE_ASIO=1
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1)
endif()

target_link_libraries(FlStudioClone PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)
