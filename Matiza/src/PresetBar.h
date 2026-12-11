#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PresetManager.h"

// Barra de presets (RF25): ◀ [nome do preset *] ▶ [≡].
// Clique no nome: menu Factory / User por categoria. Botão ≡: Save, Save As, Init, Delete,
// Keep tuning, abrir a pasta, Refresh. Save As e Delete abrem o PresetDialog (pelo editor).
class PresetBar final : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (PresetManager& manager);
    ~PresetBar() override { stopTimer(); }

    // O editor liga estes aos painéis por cima da janela.
    std::function<void()> onSaveAs;
    std::function<void()> onDelete;

    void resized() override;

    // Atualiza o texto já (depois de salvar ou apagar pelo painel).
    void refreshText();

private:
    void timerCallback() override { refreshText(); }
    void showPresetMenu();
    void showActionsMenu();

    PresetManager& presets;
    juce::TextButton previousButton { juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x80")) }; // ◀
    juce::TextButton nextButton     { juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6")) }; // ▶
    juce::TextButton nameButton;
    juce::TextButton menuButton     { juce::String (juce::CharPointer_UTF8 ("\xe2\x89\xa1")) }; // ≡

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
