#include "ModularRackComponent.h"

namespace spandan
{
    namespace
    {
        constexpr int HEADER_HEIGHT = 32;
        constexpr int EMPTY_CARD_HEIGHT = 64;
        constexpr int ACTIVE_CARD_HEIGHT = 136;
        constexpr int CARD_GAP = 8;
    }

    ModuleSlotCard::ModuleSlotCard(juce::AudioProcessorValueTreeState &apvtsRef, size_t index)
        : apvts(apvtsRef), slotIndex(index)
    {
        const auto typeParamId = "slot_" + juce::String(slotIndex) + "_type";
        const auto bypassParamId = "slot_" + juce::String(slotIndex) + "_bypass";

        slotTitleLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        slotTitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xff1e5631));
        addAndMakeVisible(slotTitleLabel);

        moduleSelectButton.onClick = [this]()
        {
            ModularBrowserComponent::showModuleMenu(&moduleSelectButton, apvts, slotIndex);
        };

        addAndMakeVisible(moduleSelectButton);

        bypassButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xff8b4513));
        bypassButton.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xffb8860b));
        addAndMakeVisible(bypassButton);

        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, bypassParamId, bypassButton);

        emptyAddButton.onClick = [this]()
        {
            ModularBrowserComponent::showModuleMenu(&emptyAddButton, apvts, slotIndex);
        };

        addChildComponent(emptyAddButton);

        waveformComboBox.addItemList({"Sine", "Saw", "Square", "Triangle", "Pulse"}, 1);
        addChildComponent(waveformComboBox);

        filterTypeComboBox.addItemList({"Low-Pass", "High-Pass", "Band-Pass", "Notch"}, 1);
        addChildComponent(filterTypeComboBox);

        configureRotarySlider(octaveSlider, octaveLabel, "OCTAVE");
        configureRotarySlider(detuneSlider, detuneLabel, "DETUNE");
        configureRotarySlider(pulseWidthSlider, pulseWidthLabel, "PULSE WIDTH");

        configureRotarySlider(cutoffSlider, cutoffLabel, "CUTOFF");
        configureRotarySlider(resonanceSlider, resonanceLabel, "RESONANCE");

        configureRotarySlider(attackSlider, attackLabel, "ATTACK");
        configureRotarySlider(decaySlider, decayLabel, "DECAY");
        configureRotarySlider(sustainSlider, sustainLabel, "SUSTAIN");
        configureRotarySlider(releaseSlider, releaseLabel, "RELEASE");

        apvts.addParameterListener(typeParamId, this);
        rebuildModuleControls();
    }

    ModuleSlotCard::~ModuleSlotCard()
    {
        apvts.removeParameterListener("slot_" + juce::String(slotIndex) + "_type", this);
        cancelPendingUpdate();
    }

    void ModuleSlotCard::configureRotarySlider(juce::Slider &slider, juce::Label &label, const juce::String &text)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        addChildComponent(slider);

        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, juce::Colour(0xff8b4513));
        label.setJustificationType(juce::Justification::centred);
        addChildComponent(label);

        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff1e5631));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffe2f5e8));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x662e8b57));
    }

    juce::String ModuleSlotCard::getParamId(ParameterID parameterId) const
    {
        return "slot_" + juce::String(slotIndex) + "_param_" + juce::String(static_cast<int>(parameterId));
    }

    void ModuleSlotCard::parameterChanged(const juce::String &, float)
    {
        triggerAsyncUpdate();
    }

    void ModuleSlotCard::handleAsyncUpdate()
    {
        rebuildModuleControls();

        if (auto *rack = findParentComponentOfClass<ModularRackComponent>())
            rack->resized();
    }

    int ModuleSlotCard::getPreferredHeight() const noexcept
    {
        return (currentType == ModuleType::Empty) ? EMPTY_CARD_HEIGHT : ACTIVE_CARD_HEIGHT;
    }

    void ModuleSlotCard::rebuildModuleControls()
    {
        const int typeIndex = static_cast<int>(
            apvts.getRawParameterValue("slot_" + juce::String(slotIndex) + "_type")->load());
        currentType = static_cast<ModuleType>(std::clamp(typeIndex, 0, 3));

        comboAttachment.reset();
        for (auto &attachment : sliderAttachments)
            attachment.reset();

        for (auto *comp : std::initializer_list<juce::Component *>{
                 &emptyAddButton, &waveformComboBox, &octaveSlider, &detuneSlider, &pulseWidthSlider,
                 &octaveLabel, &detuneLabel, &pulseWidthLabel, &filterTypeComboBox,
                 &cutoffSlider, &resonanceSlider, &cutoffLabel, &resonanceLabel,
                 &attackSlider, &decaySlider, &sustainSlider, &releaseSlider,
                 &attackLabel, &decayLabel, &sustainLabel, &releaseLabel})
        {
            comp->setVisible(false);
        }

        juce::String moduleName = "EMPTY";
        if (currentType == ModuleType::Oscillator)
            moduleName = "OSCILLATOR";
        else if (currentType == ModuleType::Filter)
            moduleName = "SVF FILTER";
        else if (currentType == ModuleType::ADSR)
            moduleName = "ADSR ENVELOPE";

        slotTitleLabel.setText("SLOT " + juce::String(slotIndex + 1) + "  |  " + moduleName,
                               juce::dontSendNotification);
        moduleSelectButton.setButtonText(currentType == ModuleType::Empty ? "+ ADD" : "SWAP / DEL");

        if (currentType == ModuleType::Empty)
        {
            emptyAddButton.setVisible(true);
        }

        else if (currentType == ModuleType::Oscillator)
        {
            waveformComboBox.setVisible(true);
            octaveSlider.setVisible(true);
            octaveLabel.setVisible(true);
            detuneSlider.setVisible(true);
            detuneLabel.setVisible(true);
            pulseWidthSlider.setVisible(true);
            pulseWidthLabel.setVisible(true);

            comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                apvts, getParamId(ParameterID::Waveform), waveformComboBox);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Pitch), octaveSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::FineTune), detuneSlider);

            sliderAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::PulseWidth), pulseWidthSlider);
        }

        else if (currentType == ModuleType::Filter)
        {
            filterTypeComboBox.setVisible(true);
            cutoffSlider.setVisible(true);
            cutoffLabel.setVisible(true);
            resonanceSlider.setVisible(true);
            resonanceLabel.setVisible(true);

            comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                apvts, getParamId(ParameterID::FilterType), filterTypeComboBox);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Cutoff), cutoffSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Resonance), resonanceSlider);
        }

        else if (currentType == ModuleType::ADSR)
        {
            attackSlider.setVisible(true);
            attackLabel.setVisible(true);
            decaySlider.setVisible(true);
            decayLabel.setVisible(true);
            sustainSlider.setVisible(true);
            sustainLabel.setVisible(true);
            releaseSlider.setVisible(true);
            releaseLabel.setVisible(true);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Attack), attackSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Decay), decaySlider);

            sliderAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Sustain), sustainSlider);

            sliderAttachments[3] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Release), releaseSlider);
        }

        resized();
        repaint();
    }

    void ModuleSlotCard::paint(juce::Graphics &g)
    {
        auto bounds = getLocalBounds().toFloat();

        g.setColour(juce::Colour(0xeeffffff));
        g.fillRoundedRectangle(bounds, 6.0f);

        g.setColour(juce::Colour(0xff2e8b57));
        g.drawRoundedRectangle(bounds, 6.0f, 1.5f);

        // Header Bar
        juce::Path headerBar;
        headerBar.addRoundedRectangle(bounds.getX(), bounds.getY(), bounds.getWidth(),
                                      static_cast<float>(HEADER_HEIGHT), 6.0f, 6.0f, true, true, false, false);
        g.setColour(juce::Colour(0x182e8b57));
        g.fillPath(headerBar);

        g.setColour(juce::Colour(0xffb8860b));
        g.drawHorizontalLine(HEADER_HEIGHT, bounds.getX(), bounds.getRight());
    }

    void ModuleSlotCard::resized()
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop(HEADER_HEIGHT).reduced(6, 4);

        bypassButton.setBounds(header.removeFromRight(80));
        header.removeFromRight(6);
        moduleSelectButton.setBounds(header.removeFromRight(96));
        slotTitleLabel.setBounds(header);

        auto body = area.reduced(10, 6);

        if (currentType == ModuleType::Empty)
        {
            emptyAddButton.setBounds(body.withSizeKeepingCentre(140, 24));
            return;
        }

        if (currentType == ModuleType::Oscillator)
        {
            auto left = body.removeFromLeft(130);
            waveformComboBox.setBounds(left.withSizeKeepingCentre(120, 26));

            const int knobWidth = body.getWidth() / 3;
            auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider &slider, juce::Label &label)
            {
                label.setBounds(cell.removeFromBottom(14));
                slider.setBounds(cell);
            };

            layoutKnob(body.removeFromLeft(knobWidth), octaveSlider, octaveLabel);
            layoutKnob(body.removeFromLeft(knobWidth), detuneSlider, detuneLabel);
            layoutKnob(body, pulseWidthSlider, pulseWidthLabel);
        }

        else if (currentType == ModuleType::Filter)
        {
            auto left = body.removeFromLeft(140);
            filterTypeComboBox.setBounds(left.withSizeKeepingCentre(130, 26));

            const int knobWidth = body.getWidth() / 2;
            auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider &slider, juce::Label &label)
            {
                label.setBounds(cell.removeFromBottom(14));
                slider.setBounds(cell);
            };

            layoutKnob(body.removeFromLeft(knobWidth), cutoffSlider, cutoffLabel);
            layoutKnob(body, resonanceSlider, resonanceLabel);
        }

        else if (currentType == ModuleType::ADSR)
        {
            const int knobWidth = body.getWidth() / 4;
            auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider &slider, juce::Label &label)
            {
                label.setBounds(cell.removeFromBottom(14));
                slider.setBounds(cell);
            };

            layoutKnob(body.removeFromLeft(knobWidth), attackSlider, attackLabel);
            layoutKnob(body.removeFromLeft(knobWidth), decaySlider, decayLabel);
            layoutKnob(body.removeFromLeft(knobWidth), sustainSlider, sustainLabel);
            layoutKnob(body, releaseSlider, releaseLabel);
        }
    }

    //==============================================================================
    ModularRackComponent::ModularRackComponent(juce::AudioProcessorValueTreeState &apvtsRef)
    {
        rackViewport.setViewedComponent(&rackContainer, false);
        rackViewport.setScrollBarsShown(true, false);
        addAndMakeVisible(rackViewport);

        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            slotCards[i] = std::make_unique<ModuleSlotCard>(apvtsRef, i);
            rackContainer.addAndMakeVisible(*slotCards[i]);
        }
    }

    void ModularRackComponent::paint(juce::Graphics &g)
    {
        g.setColour(juce::Colour(0x142e8b57));
        g.drawRoundedRectangle(getLocalBounds().toFloat(), 6.0f, 1.0f);
    }

    void ModularRackComponent::resized()
    {
        rackViewport.setBounds(getLocalBounds());

        const int cardWidth = juce::jmax(200, rackViewport.getMaximumVisibleWidth() - 12);
        int yOffset = 6;

        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            const int cardHeight = slotCards[i]->getPreferredHeight();
            slotCards[i]->setBounds(6, yOffset, cardWidth, cardHeight);
            yOffset += cardHeight + CARD_GAP;
        }

        rackContainer.setSize(cardWidth + 12, yOffset);
    }

}
