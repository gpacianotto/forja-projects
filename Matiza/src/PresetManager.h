#pragma once

#include <atomic>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PresetLogic.h"

class PluginProcessor;

// Sistema de presets (RF25): lista, carrega, salva e apaga presets, e sabe se o som mudou
// depois de carregar (o "*" da barra).
//
// Mora no processador (não no editor): o nome do preset e o "*" valem mesmo com a janela do
// plugin fechada, e vão junto com o set do Live.
//
// Threads: tudo aqui é da thread da interface (arquivos, ValueTree), menos `modified`, que a
// thread de áudio também pode marcar (automação de um parâmetro chama parameterChanged).
class PresetManager final : private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit PresetManager (PluginProcessor& processor);
    ~PresetManager() override;

    // Pasta dos presets do usuário: Documentos\Forja Instruments\Matiza\Presets.
    static juce::File getUserFolder();

    // Relê a pasta do usuário e a lista de fábrica.
    void refresh();
    const std::vector<PresetLogic::Entry>& getEntries() const noexcept { return entries; }
    juce::StringArray getUserCategories() const;
    int getCurrentIndex() const;

    bool load (const PresetLogic::Entry& entry);
    void step (int direction); // setas ◀ (-1) e ▶ (+1)
    void loadInit();

    enum class SaveResult { saved, invalidName, alreadyExists, failed };
    SaveResult saveAs (const juce::String& typedName, const juce::String& typedCategory, bool overwrite);
    bool canSaveInPlace() const; // o preset atual é um arquivo do usuário que ainda existe
    SaveResult saveInPlace();
    bool canDelete() const { return canSaveInPlace(); }
    bool deleteCurrent();        // vai para a Lixeira

    juce::String getCurrentName() const;
    juce::String getCurrentCategory() const;
    juce::String getDisplayText() const;
    bool isModified() const noexcept { return modified.load(); }
    void markModified() noexcept;

    bool getKeepTuning() const;
    void setKeepTuning (bool keep);

    // setStateInformation: a troca de estado do set não conta como "som modificado";
    // no fim, o "*" volta a ser o que estava salvo no set.
    void beginRestore() noexcept { ++suppress; }
    void endRestore (bool wasModified) noexcept;

    // Propriedades no estado do plugin (vão para o set do Live, nunca para o arquivo do preset).
    static inline const juce::Identifier nameId       { "presetName" };
    static inline const juce::Identifier locationId   { "presetLocation" };
    static inline const juce::Identifier modifiedId   { "presetModified" };
    static inline const juce::Identifier keepTuningId { "presetKeepTuning" };

    static inline const juce::String initLocation { "factory:Init" };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::ValueTree readPresetState (const PresetLogic::Entry& entry) const;
    juce::ValueTree makePresetState() const;
    void applyPreset (const juce::ValueTree& presetState, const PresetLogic::Entry& entry);
    SaveResult writePreset (const juce::File& file, const juce::String& name, const juce::String& category);
    void setCurrent (const juce::String& name, const juce::String& location);
    juce::String getCurrentLocation() const;

    PluginProcessor& processor;
    std::vector<PresetLogic::Entry> entries;
    std::atomic<bool> modified { false };
    std::atomic<int>  suppress { 0 }; // > 0: mudanças de parâmetro não marcam "*"

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};
