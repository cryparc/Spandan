#include "TestHarness.h"
#include "ModularCore.h"
#include "ModularVoice.h"

#include <array>
#include <cstdlib>
#include <new>

namespace
{
    thread_local bool g_realtimeAudioThreadActive = false;
    thread_local bool g_allocatedOnAudioThread = false;
}

void *operator new(std::size_t size)
{
    if (g_realtimeAudioThreadActive)
        g_allocatedOnAudioThread = true;
    if (void *ptr = std::malloc(size))
        return ptr;
    throw std::bad_alloc();
}

void *operator new[](std::size_t size)
{
    return ::operator new(size);
}

void operator delete(void *ptr) noexcept
{
    std::free(ptr);
}

void operator delete[](void *ptr) noexcept
{
    std::free(ptr);
}

void operator delete(void *ptr, std::size_t) noexcept
{
    std::free(ptr);
}

void operator delete[](void *ptr, std::size_t) noexcept
{
    std::free(ptr);
}

void runAllocationTests()
{
    spandan::ModularGraphDefinition graph;
    graph.moduleslots[0].type = spandan::ModuleType::Oscillator;
    graph.moduleslots[0].baseParams[static_cast<size_t>(spandan::ParameterID::Waveform)] = 1.0f;
    graph.moduleslots[0].baseParams[static_cast<size_t>(spandan::ParameterID::Level)] = 0.5f;

    graph.moduleslots[1].type = spandan::ModuleType::Filter;
    graph.moduleslots[1].baseParams[static_cast<size_t>(spandan::ParameterID::Cutoff)] = 2000.0f;
    graph.moduleslots[1].baseParams[static_cast<size_t>(spandan::ParameterID::Resonance)] = 0.707f;

    graph.moduleslots[2].type = spandan::ModuleType::ADSR;
    graph.moduleslots[2].baseParams[static_cast<size_t>(spandan::ParameterID::Attack)] = 0.01f;
    graph.moduleslots[2].baseParams[static_cast<size_t>(spandan::ParameterID::Decay)] = 0.1f;
    graph.moduleslots[2].baseParams[static_cast<size_t>(spandan::ParameterID::Sustain)] = 0.8f;
    graph.moduleslots[2].baseParams[static_cast<size_t>(spandan::ParameterID::Release)] = 0.2f;

    std::array<spandan::ModularVoice, spandan::MAX_POLYPHONY> voices;
    for (size_t i = 0; i < spandan::MAX_POLYPHONY; ++i)
    {
        voices[i].prepare(44100.0);
        voices[i].setGraphDefinition(&graph);
        voices[i].startNote(60 + static_cast<int>(i), 0.8f, nullptr, 8192);
    }

    juce::AudioBuffer<float> buffer(2, static_cast<int>(spandan::AUDIO_BLOCK_MAX_SIZE));
    buffer.clear();

    // Activate real-time allocation guard
    g_allocatedOnAudioThread = false;
    g_realtimeAudioThreadActive = true;

    for (auto &voice : voices)
        voice.renderNextBlock(buffer, 0, static_cast<int>(spandan::AUDIO_BLOCK_MAX_SIZE));

    g_realtimeAudioThreadActive = false;

    SPANDAN_ASSERT(!g_allocatedOnAudioThread);
}
