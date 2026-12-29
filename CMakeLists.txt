cmake_minimum_required(VERSION 3.24)
# CRT statique : un seul exe, sans redistribuable Visual C++ à installer.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(Rack VERSION 0.4.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 654bdbc7a9db0dae90849b44abe91f339e9f0768) # 9.0.6
FetchContent_MakeAvailable(JUCE)

set(definitions
    JUCE_PLUGINHOST_VST3=1
    JUCE_ASIO=1
    JUCE_WASAPI=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_HOST_CROSS_PLATFORM_UID=1)

juce_add_gui_app(Rack PRODUCT_NAME "Rack" COMPANY_NAME "Omeynu" ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/ressources/rack.png")
juce_add_binary_data(RackDonnees SOURCES ressources/IBMPlexSans-Regular.ttf ressources/IBMPlexSans-Medium.ttf)
target_sources(Rack PRIVATE src/Main.cpp src/IconeWindows.cpp)
target_compile_definitions(Rack PRIVATE ${definitions}
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Rack,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Rack,JUCE_VERSION>")
target_link_libraries(Rack PRIVATE
    RackDonnees
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

enable_testing()
juce_add_console_app(RackTests)
target_sources(RackTests PRIVATE tests/Tests.cpp)
target_compile_definitions(RackTests PRIVATE ${definitions})
target_link_libraries(RackTests PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME logique COMMAND RackTests)

# Essai manuel sans plugin commercial : -DRACK_FAUX_PLUGINS=ON -DRACK_DOSSIER_PRESETS=/chemin
option(RACK_FAUX_PLUGINS "Compile de faux Archetypes" OFF)
if(RACK_FAUX_PLUGINS)
    set(code 1)
    foreach(nom "Archetype Nolly X" "Archetype Petrucci X" "Mantra")
        juce_add_plugin(Faux${code} PRODUCT_NAME "${nom}" PLUGIN_NAME "${nom}" COMPANY_NAME "Neural DSP"
            BUNDLE_ID "test.rack.faux${code}" PLUGIN_MANUFACTURER_CODE Test PLUGIN_CODE Fau${code} FORMATS VST3)
        target_sources(Faux${code} PRIVATE tests/plugin/Faux.cpp)
        target_compile_definitions(Faux${code} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
        target_link_libraries(Faux${code} PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
        math(EXPR code "${code}+1")
    endforeach()
endif()
if(RACK_DOSSIER_PRESETS)
    target_compile_definitions(Rack PRIVATE RACK_DOSSIER_PRESETS="${RACK_DOSSIER_PRESETS}")
endif()
