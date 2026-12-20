#pragma once

#include <cstdint>
#include <array>
#include <cstddef>
#include <type_traits>

namespace spandan
{
    inline constexpr size_t MAX_MODULE_SLOTS = 8;
    inline constexpr size_t MAX_MODULATION_ROUTES = 16;
    inline constexpr size_t MAX_POLYPHONY = 8;
    inline constexpr size_t AUDIO_BLOCK_MAX_SIZE = 512;

    enum class ModuleType : uint8_t
    {
        Empty = 0,
        Oscillator,
        Filter,
        ADSR,
        Distortion,
        Utility,
        Count
    };

    enum class ParameterID : uint8_t
    {
        Pitch = 0,
        FineTune,
        Waveform,
        PulseWidth,
        Cutoff,
        Resonance,
        FilterType,
        Attack,
        Decay,
        Sustain,
        Release,
        Drive,
        Level,
        Pan,
        ModAmount,
        Octave,
        Semitone,
        UnisonVoices,
        UnisonDetune,
        UnisonBlend,
        Mix,
        Count
    };

    enum class ModSourceID : uint8_t
    {
        None = 0,
        NotePitch,
        Velocity,
        ModWheel,
        ADSR_1,
        ADSR_2,
        LFO_1,
        Macro_1,
        Macro_2,
        Count
    };

    struct ModulationRoute
    {
        ModSourceID source{ModSourceID::None};
        uint8_t targetSlot{0};
        ParameterID targetParam{ParameterID::Count};
        float depth{0.0f};
        bool isActive{false};
    };

    struct ModuleSlotConfig
    {
        ModuleType type{ModuleType::Empty};
        bool isBypassed{false};
        std::array<float, static_cast<size_t>(ParameterID::Count)> baseParams{};
    };

    struct ModularGraphDefinition
    {
        std::array<ModuleSlotConfig, MAX_MODULE_SLOTS> moduleslots{};
        std::array<ModulationRoute, MAX_MODULATION_ROUTES> routes{};
    };

    class DspModule
    {
    public:
        virtual ~DspModule() noexcept = default;

        virtual void prepare(double sampleRate) noexcept = 0;
        virtual void reset() noexcept = 0;

        virtual float processSample(float input, const float *modulatedParamas) noexcept = 0;

        static_assert(std::is_standard_layout<ModulationRoute>::value,
                      "ModulationRoute must have a standard layout for c-compatible alignment.");
        static_assert(std::is_trivially_copyable<ModulationRoute>::value,
                      "ModulationRoute must be trivially copyable for real-time thread safety.");

        static_assert(std::is_standard_layout<ModuleSlotConfig>::value,
                      "ModuleSlotConfig must have a standard layout for c-compatible alignment.");
        static_assert(std::is_trivially_copyable<ModuleSlotConfig>::value,
                      "ModuleSlotConfig must be trivially copyable for real-time thread safety.");

        static_assert(std::is_standard_layout<ModularGraphDefinition>::value,
                      "ModularGraphDefinition must have a standard layout for c-compatible alignment.");
        static_assert(std::is_trivially_copyable<ModularGraphDefinition>::value,
                      "ModularGraphDefinition must be trivially copyable for double-buffering and real-time thread safety.");
    };
}