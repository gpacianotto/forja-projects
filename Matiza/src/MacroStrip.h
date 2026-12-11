#pragma once

#include <array>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Controls.h"
#include "ModulationUI.h"
#include "Palette.h"
#include "PluginProcessor.h"

// Faixa dos macros (RF26), sempre visível embaixo da janela: para cada macro, o knob (com o
// nome editável em cima e MIDI Learn no clique direito) e a alça na cor do macro, para
// arrastar até um knob de destino.
class MacroStrip final : public juce::Component, private juce::Timer
{
public:
    static constexpr int preferredHeight = 90;

    explicit MacroStrip (PluginProcessor& p) : processor (p)
    {
        for (std::size_t m = 0; m < ParamIDs::numMacros; ++m)
        {
            knobs[m] = std::make_unique<Knob> (processor.apvts, ParamIDs::macro[m], processor.getMacroName (m));
            knobs[m]->makeLabelEditable ([this, m] (const juce::String& name)
            {
                processor.setMacroName (m, name);
                knobs[m]->setLabelText (processor.getMacroName (m)); // vazio volta a "Macro N"
            });
            knobs[m]->hideValueBox();
            addAndMakeVisible (*knobs[m]);

            chips[m] = std::make_unique<SourceChip> (ModMatrix::macroSource (m));
            addAndMakeVisible (*chips[m]);
        }

        // Os nomes mudam ao carregar um preset ou um set: confere 5 vezes por segundo.
        startTimerHz (5);
    }

    ~MacroStrip() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        // Mesmo visual dos grupos (ParameterGroup), com o título à esquerda.
        const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (bounds, 8.0f);
        g.setColour (Palette::outline);
        g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

        g.setColour (Palette::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText ("MACROS", getLocalBounds().removeFromLeft (titleWidth).reduced (10, 0),
                          juce::Justification::centredLeft, 1, 0.7f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4, 4);
        area.removeFromLeft (titleWidth - 4);

        const int cellWidth = area.getWidth() / static_cast<int> (ParamIDs::numMacros);
        for (std::size_t m = 0; m < ParamIDs::numMacros; ++m)
        {
            auto cell = area.removeFromLeft (cellWidth).reduced (4, 0);
            knobs[m]->setBounds (cell.removeFromLeft (juce::jmin (90, cell.getWidth() / 2)));
            cell.removeFromLeft (6);
            chips[m]->setBounds (cell.withSizeKeepingCentre (juce::jmin (96, cell.getWidth()), 24));
        }
    }

private:
    void timerCallback() override
    {
        for (std::size_t m = 0; m < ParamIDs::numMacros; ++m)
            knobs[m]->setLabelText (processor.getMacroName (m));
    }

    static constexpr int titleWidth = 84;

    PluginProcessor& processor;
    std::array<std::unique_ptr<Knob>, ParamIDs::numMacros> knobs;
    std::array<std::unique_ptr<SourceChip>, ParamIDs::numMacros> chips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MacroStrip)
};
