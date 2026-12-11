#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PresetManager.h"

// Painéis do sistema de presets (RF25): Save As (nome + categoria), confirmação para
// sobrescrever e confirmação de Delete.
//
// Como a tela Sobre, não é janela do sistema: é um componente por cima do editor inteiro
// (janelas modais dentro de uma DAW abrem atrás do host ou travam a interface).
// Esc ou clique fora do painel cancelam.
class PresetDialog final : public juce::Component
{
public:
    explicit PresetDialog (PresetManager& manager);

    void showSaveAs();
    void showDelete();
    void hide() { setVisible (false); }

    // Chamado depois de salvar ou apagar (a barra atualiza o nome na hora).
    std::function<void()> onDone;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum class Mode { saveAs, confirmOverwrite, confirmDelete };

    void setMode (Mode newMode);
    void confirm();
    void finish();
    juce::Rectangle<int> panelBounds() const;

    PresetManager& presets;
    Mode mode = Mode::saveAs;

    juce::Label nameLabel { {}, "Name" }, categoryLabel { {}, "Category" };
    juce::TextEditor nameEditor;
    juce::ComboBox categoryBox; // editável: escolhe uma categoria existente ou digita uma nova
    juce::TextButton confirmButton, cancelButton { "Cancel" };

    juce::String message;       // pergunta das confirmações
    juce::String error;         // erro do Save As (ex.: nome vazio)
    juce::String pendingName, pendingCategory; // guardados enquanto pergunta se sobrescreve

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetDialog)
};
