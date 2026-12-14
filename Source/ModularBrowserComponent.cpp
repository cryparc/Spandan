#include "ModularBrowserComponent.h"

namespace spandan
{

    void ModularBrowserComponent::assignModuleType(juce::AudioProcessorValueTreeState &apvts,
                                                   size_t slotIndex,
                                                   ModuleType newType)
    {
        const auto paramId = "slot_" + juce::String(slotIndex) + "_type";
        if (auto *param = apvts.getParameter(paramId))
        {
            const float normalizedValue = param->convertTo0to1(static_cast<float>(newType));
            param->beginChangeGesture();
            param->setValueNotifyingHost(normalizedValue);
            param->endChangeGesture();
        }
    }

    void ModularBrowserComponent::showModuleMenu(juce::Component *targetComponent,
                                                 juce::AudioProcessorValueTreeState &apvts,
                                                 size_t slotIndex)
    {
        juce::PopupMenu menu;
        menu.addItem(1, "[ + Oscillator ]");
        menu.addItem(2, "[ + Filter ]");
        menu.addItem(3, "[ + ADSR ]");
        menu.addSeparator();
        menu.addItem(4, "[ - Remove Module ]");

        menu.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(targetComponent),
            [&apvts, slotIndex](int result)
            {
                switch (result)
                {
                case 1:
                    assignModuleType(apvts, slotIndex, ModuleType::Oscillator);
                    break;
                case 2:
                    assignModuleType(apvts, slotIndex, ModuleType::Filter);
                    break;
                case 3:
                    assignModuleType(apvts, slotIndex, ModuleType::ADSR);
                    break;
                case 4:
                    assignModuleType(apvts, slotIndex, ModuleType::Empty);
                    break;
                default:
                    break;
                }
            });
    }

}
