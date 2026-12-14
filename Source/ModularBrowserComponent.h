#pragma once

#include <JuceHeader.h>
#include "ModularCore.h"

namespace spandan
{

    class ModularBrowserComponent
    {
    public:
        static void showModuleMenu(juce::Component *targetComponent,
                                   juce::AudioProcessorValueTreeState &apvts,
                                   size_t slotIndex);

        static void assignModuleType(juce::AudioProcessorValueTreeState &apvts,
                                     size_t slotIndex,
                                     ModuleType newType);
    };

}
