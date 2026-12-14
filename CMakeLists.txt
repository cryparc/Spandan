cmake_minimum_required(VERSION 3.22)

project(SPANDAN VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# A switch OFF on github and ON on Local PC
option(SPANDAN_BUILD_PLUGIN "Build the JUCE plugin targets" ON)

if(SPANDAN_BUILD_PLUGIN)

# 1. Include JUCE
add_subdirectory(JUCE)

    # 2. Declare the Plugin
    juce_add_plugin(Spandan
        COMPANY_NAME "cryparc"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        PLUGIN_MANUFACTURER_CODE Cryp
        PLUGIN_CODE Spnd
        FORMATS VST3 Standalone
        PRODUCT_NAME "Spandan"
    )

    juce_generate_juce_header(Spandan)

    # 3. Source Files
    target_sources(Spandan
        PRIVATE
            Source/ModularCore.h
            Source/PluginProcessor.cpp
            Source/PluginProcessor.h
            Source/PluginEditor.cpp
            Source/PluginEditor.h
            Source/Oscillator.cpp
            Source/Oscillator.h
            Source/ADSR.cpp
            Source/ADSR.h
            Source/StateVariableFilter.h
            Source/AudioFifo.h
            Source/OscilloscopeComponent.h
            Source/CyberJungleLookAndFeel.h
            Source/ModularVoice.h
            Source/ModularVoice.cpp
            Source/VoiceManager.h
            Source/ModularBrowserComponent.h
            Source/ModularBrowserComponent.cpp
            Source/ModularRackComponent.h
            Source/ModularRackComponent.cpp
        )

    # 4. Link JUCE Modules
    target_link_libraries(Spandan
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_audio_basics
            juce::juce_gui_basics
            juce::juce_gui_extra
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )

    # 5. Compiler Definitions
    target_compile_definitions(Spandan
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
    )
endif()

# 6. Unit Tests
enable_testing()
add_executable(SpandanTests
    tests/main.cpp 
    tests/OscillatorTests.cpp 
    tests/FilterTests.cpp 
    tests/AdsrTests.cpp 
    tests/FifoTests.cpp 
    
    Source/Oscillator.cpp 
    Source/ADSR.cpp
)
target_include_directories(SpandanTests PRIVATE Source)
target_compile_features(SpandanTests PRIVATE cxx_std_20)

if(SPANDAN_BUILD_PLUGIN)
    target_sources(SpandanTests PRIVATE 
        tests/AllocationTests.cpp 
        Source/ModularVoice.cpp )

    target_link_libraries(SpandanTests PRIVATE juce::juce_audio_basics) 
    target_compile_definitions(SpandanTests PRIVATE SPANDAN_HAS_JUCE=1) 
        
endif()
    
add_test(NAME SpandanEngineTests COMMAND SpandanTests)
