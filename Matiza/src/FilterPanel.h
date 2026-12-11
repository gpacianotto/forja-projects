#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Graphs.h"
#include "Palette.h"
#include "Parameters.h"

// Parte de cima do grupo Filter (RF24): uma faixa com o tipo, a inclinação e os botões 1 2 3
// (osciladores que passam pelo filtro), e o gráfico da curva (RF9/RF20) embaixo.
// Fica no lugar do gráfico do grupo, então os knobs Cutoff e Resonance não mudam de tamanho.
class FilterPanel final : public juce::Component
{
public:
    FilterPanel (juce::AudioProcessorValueTreeState& apvts, const ModulationDisplay& modulation)
        : graph (apvts, modulation)
    {
        setupCombo (apvts, ParamIDs::filterType, typeBox, typeAttachment, "Filter type");
        setupCombo (apvts, ParamIDs::filterSlope, slopeBox, slopeAttachment,
                    "Slope: 12 dB = one 2-pole stage, 24 dB = two stages (steeper)");
        addAndMakeVisible (typeBox);
        addAndMakeVisible (slopeBox);

        for (size_t i = 0; i < oscButtons.size(); ++i)
        {
            auto& button = oscButtons[i];
            button.setButtonText (juce::String (i + 1));
            button.setClickingTogglesState (true);
            button.setTooltip ("Osc " + juce::String (i + 1) + " goes through the filter "
                               "(off = straight to the amp envelope)");
            button.setColour (juce::TextButton::buttonColourId, Palette::widget);
            button.setColour (juce::TextButton::buttonOnColourId, Palette::primary);
            button.setColour (juce::TextButton::textColourOffId, Palette::text);
            button.setColour (juce::TextButton::textColourOnId, Palette::background);
            addAndMakeVisible (button);

            // Attachment depois do setClickingTogglesState: liga o botão ao parâmetro bool.
            oscAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                apvts, ParamIDs::filterOsc[i], button);
        }

        addAndMakeVisible (graph);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto strip = area.removeFromTop (stripHeight);
        area.removeFromTop (4);
        graph.setBounds (area);

        // Botões 1 2 3 à direita, com largura fixa; os dois combos dividem o resto.
        for (auto it = oscButtons.rbegin(); it != oscButtons.rend(); ++it)
        {
            it->setBounds (strip.removeFromRight (stripHeight));
            strip.removeFromRight (2);
        }
        strip.removeFromRight (6);

        const int typeWidth = juce::roundToInt (strip.getWidth() * 0.58f);
        typeBox.setBounds (strip.removeFromLeft (typeWidth));
        strip.removeFromLeft (4);
        slopeBox.setBounds (strip);
    }

private:
    static void setupCombo (juce::AudioProcessorValueTreeState& apvts, const char* paramID, juce::ComboBox& box,
                            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& attachment,
                            const juce::String& tooltip)
    {
        // As opções vêm do próprio parâmetro, como no Choice (antes de criar o attachment).
        if (auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramID)))
            box.addItemList (choiceParam->choices, 1);

        box.setJustificationType (juce::Justification::centred);
        box.setTooltip (tooltip);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramID, box);
    }

    static constexpr int stripHeight = 24;

    juce::ComboBox typeBox, slopeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment, slopeAttachment;
    std::array<juce::TextButton, ParamIDs::numOscillators> oscButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, ParamIDs::numOscillators> oscAttachments;
    FilterGraph graph;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterPanel)
};
