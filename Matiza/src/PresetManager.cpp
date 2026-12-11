#include "PresetManager.h"

#include <BinaryData.h> // presets de fábrica embutidos (juce_add_binary_data, ver CMakeLists.txt)

#include "PluginProcessor.h"
#include "ShapePoints.h"

namespace
{
    const juce::Identifier presetRootId { "MatizaPreset" };
    constexpr int presetFormatVersion = 1;
    const juce::String factoryPrefix { "factory:" };

    // Propriedades do estado que são da sessão ou da tela, nunca do som: ficam fora do arquivo.
    const juce::Identifier uiOnlyProperties[] {
        "stepsView", "stepsTwelveTet",
        PresetManager::nameId, PresetManager::locationId, PresetManager::modifiedId, PresetManager::keepTuningId };

    juce::String withoutExtension (const juce::String& fileName)
    {
        return fileName.upToLastOccurrenceOf (juce::String (PresetLogic::fileExtension.data()), false, true);
    }
}

PresetManager::PresetManager (PluginProcessor& p) : processor (p)
{
    // Ouve todos os parâmetros para marcar o "*" quando o som muda.
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            processor.apvts.addParameterListener (ranged->getParameterID(), this);

    refresh();
}

PresetManager::~PresetManager()
{
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            processor.apvts.removeParameterListener (ranged->getParameterID(), this);
}

juce::File PresetManager::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Forja Instruments").getChildFile ("Matiza").getChildFile ("Presets");
}

// ----------------------------------------------------------------------------- lista

void PresetManager::refresh()
{
    entries.clear();

    // Fábrica: o Init (todos os padrões) e os arquivos .matiza embutidos no plugin.
    entries.push_back ({ "Init", "", true, initLocation.toStdString() });

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String resource (BinaryData::namedResourceList[i]);
        const juce::String fileName (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]));
        if (! fileName.endsWithIgnoreCase (juce::String (PresetLogic::fileExtension.data())))
            continue;

        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        const auto xml = juce::parseXML (juce::String::fromUTF8 (data, size));
        const auto category = xml != nullptr ? xml->getStringAttribute ("category", "Factory") : juce::String ("Factory");
        entries.push_back ({ withoutExtension (fileName).toStdString(), category.toStdString(), true,
                             (factoryPrefix + resource).toStdString() });
    }

    // Usuário: todos os .matiza dentro da pasta (a categoria é a subpasta).
    const auto folder = getUserFolder();
    if (folder.isDirectory())
    {
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, true,
                                                       "*" + juce::String (PresetLogic::fileExtension.data())))
        {
            const auto relative = file.getRelativePathFrom (folder);
            entries.push_back ({ file.getFileNameWithoutExtension().toStdString(),
                                 PresetLogic::categoryFromRelativePath (relative.toStdString()),
                                 false, file.getFullPathName().toStdString() });
        }
    }

    PresetLogic::sortEntries (entries);
}

juce::StringArray PresetManager::getUserCategories() const
{
    juce::StringArray categories;
    for (const auto& entry : entries)
        if (! entry.factory)
            categories.addIfNotAlreadyThere (juce::String (entry.category));
    return categories;
}

int PresetManager::getCurrentIndex() const
{
    return PresetLogic::findIndex (entries, getCurrentLocation().toStdString());
}

// ----------------------------------------------------------------------------- carregar

juce::ValueTree PresetManager::readPresetState (const PresetLogic::Entry& entry) const
{
    const juce::String location (entry.location);

    // Init = preset vazio: tudo volta ao padrão (regra "parâmetro ausente = padrão").
    if (location == initLocation)
        return juce::ValueTree (processor.apvts.state.getType());

    std::unique_ptr<juce::XmlElement> xml;
    if (location.startsWith (factoryPrefix))
    {
        int size = 0;
        const auto resource = location.fromFirstOccurrenceOf (factoryPrefix, false, false);
        if (const char* data = BinaryData::getNamedResource (resource.toRawUTF8(), size))
            xml = juce::parseXML (juce::String::fromUTF8 (data, size));
    }
    else
    {
        xml = juce::parseXML (juce::File (location));
    }

    if (xml == nullptr || ! xml->hasTagName (presetRootId.toString()))
        return {};

    if (auto* state = xml->getChildByName (processor.apvts.state.getType()))
        return juce::ValueTree::fromXml (*state);
    return {};
}

bool PresetManager::load (const PresetLogic::Entry& entry)
{
    const auto presetState = readPresetState (entry);
    if (! presetState.isValid())
        return false; // arquivo apagado ou estragado: o som atual fica como está

    applyPreset (presetState, entry);
    return true;
}

void PresetManager::step (int direction)
{
    refresh();
    const int next = PresetLogic::stepIndex (getCurrentIndex(), static_cast<int> (entries.size()), direction);
    if (next >= 0)
        load (entries[static_cast<std::size_t> (next)]);
}

void PresetManager::loadInit()
{
    load ({ "Init", "", true, initLocation.toStdString() });
}

void PresetManager::applyPreset (const juce::ValueTree& presetState, const PresetLogic::Entry& entry)
{
    auto& apvts = processor.apvts;
    auto merged = apvts.copyState(); // parte do estado atual (sessão, tela, afinação com o cadeado)
    const bool keepTuning = getKeepTuning();

    for (auto* parameter : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            continue;

        const auto id = ranged->getParameterID();
        if (PresetLogic::loadRule (id.toStdString(), keepTuning) == PresetLogic::Load::keepCurrent)
            continue;

        // Ausente no preset (preset de uma versão anterior ao parâmetro, ou o Init): padrão.
        float value = ranged->convertFrom0to1 (ranged->getDefaultValue());
        const auto fromPreset = presetState.getChildWithProperty ("id", id);
        if (fromPreset.isValid() && fromPreset.hasProperty ("value"))
            value = static_cast<float> (fromPreset.getProperty ("value"));

        auto target = merged.getChildWithProperty ("id", id);
        if (! target.isValid())
        {
            target = juce::ValueTree ("PARAM");
            target.setProperty ("id", id, nullptr);
            merged.appendChild (target, nullptr);
        }
        target.setProperty ("value", value, nullptr);
    }

    // Formas desenhadas (RF15): as do preset ou as iniciais (seno nos LFOs, serra nos osciladores).
    const juce::String defaultLfo (ShapePoints::preset (ShapePoints::Preset::sine).toString());
    const juce::String defaultOsc (ShapePoints::preset (ShapePoints::Preset::sawUp).toString());
    for (std::size_t k = 0; k < ParamIDs::numLfos; ++k)
        merged.setProperty (PluginProcessor::lfoPointsId (k),
                            presetState.getProperty (PluginProcessor::lfoPointsId (k), defaultLfo), nullptr);
    for (std::size_t i = 0; i < ParamIDs::numOscillators; ++i)
        merged.setProperty (PluginProcessor::oscPointsId (i),
                            presetState.getProperty (PluginProcessor::oscPointsId (i), defaultOsc), nullptr);

    // Nomes dos macros (RF26): os do preset ou o padrão ("Macro N").
    for (std::size_t m = 0; m < ParamIDs::numMacros; ++m)
    {
        const auto id = PluginProcessor::macroNameId (m);
        if (presetState.hasProperty (id))
            merged.setProperty (id, presetState.getProperty (id), nullptr);
        else
            merged.removeProperty (id, nullptr);
    }

    // Afinação desenhada (RF17): é do grupo afinação, protegido pelo cadeado.
    if (! keepTuning)
    {
        if (presetState.hasProperty (PluginProcessor::tuningTableId))
            merged.setProperty (PluginProcessor::tuningTableId, presetState.getProperty (PluginProcessor::tuningTableId), nullptr);
        else
            merged.removeProperty (PluginProcessor::tuningTableId, nullptr);
    }

    merged.setProperty (nameId, juce::String (entry.name), nullptr);
    merged.setProperty (locationId, juce::String (entry.location), nullptr);

    ++suppress;
    processor.restoreStateTree (merged); // mesmo caminho do set do Live
    --suppress;
    modified = false;
}

// ----------------------------------------------------------------------------- salvar

juce::ValueTree PresetManager::makePresetState() const
{
    auto state = processor.createStateTree();

    for (int i = state.getNumChildren(); --i >= 0;)
        if (PresetLogic::isSessionParam (state.getChild (i).getProperty ("id").toString().toStdString()))
            state.removeChild (i, nullptr);

    for (const auto& property : uiOnlyProperties)
        state.removeProperty (property, nullptr);

    return state;
}

PresetManager::SaveResult PresetManager::writePreset (const juce::File& file, const juce::String& name,
                                                      const juce::String& category)
{
    juce::XmlElement root (presetRootId.toString());
    root.setAttribute ("version", presetFormatVersion);
    root.setAttribute ("category", category);
    root.setAttribute ("plugin", "Matiza " JucePlugin_VersionString);

    if (auto stateXml = makePresetState().createXml())
        root.addChildElement (stateXml.release()); // o XmlElement vira dono do filho

    if (! file.getParentDirectory().createDirectory() || ! root.writeTo (file))
        return SaveResult::failed;

    setCurrent (name, file.getFullPathName());
    modified = false;
    refresh();
    return SaveResult::saved;
}

PresetManager::SaveResult PresetManager::saveAs (const juce::String& typedName, const juce::String& typedCategory,
                                                 bool overwrite)
{
    const juce::String name = juce::String::fromUTF8 (PresetLogic::sanitizeName (typedName.toStdString()).c_str());
    if (name.isEmpty())
        return SaveResult::invalidName;

    juce::String category = juce::String::fromUTF8 (PresetLogic::sanitizeName (typedCategory.toStdString()).c_str());
    if (category.isEmpty())
        category = juce::String (PresetLogic::defaultCategory.data());

    const auto file = getUserFolder().getChildFile (category)
                          .getChildFile (name + juce::String (PresetLogic::fileExtension.data()));
    if (file.exists() && ! overwrite)
        return SaveResult::alreadyExists;

    return writePreset (file, name, category);
}

bool PresetManager::canSaveInPlace() const
{
    const auto location = getCurrentLocation();
    return location.isNotEmpty() && ! location.startsWith (factoryPrefix) && juce::File (location).existsAsFile();
}

PresetManager::SaveResult PresetManager::saveInPlace()
{
    if (! canSaveInPlace())
        return SaveResult::failed;

    const juce::File file (getCurrentLocation());
    const auto relative = file.getRelativePathFrom (getUserFolder()).toStdString();
    return writePreset (file, file.getFileNameWithoutExtension(),
                        juce::String::fromUTF8 (PresetLogic::categoryFromRelativePath (relative).c_str()));
}

bool PresetManager::deleteCurrent()
{
    if (! canDelete())
        return false;

    // Lixeira, não apagar de vez: dá para recuperar um preset apagado sem querer.
    if (! juce::File (getCurrentLocation()).moveToTrash())
        return false;

    // O som continua tocando, mas não é mais um preset salvo: Save vira Save As.
    setCurrent (getCurrentName(), {});
    modified = true;
    refresh();
    return true;
}

// ----------------------------------------------------------------------------- estado atual

void PresetManager::setCurrent (const juce::String& name, const juce::String& location)
{
    processor.apvts.state.setProperty (nameId, name, nullptr);
    processor.apvts.state.setProperty (locationId, location, nullptr);
}

juce::String PresetManager::getCurrentName() const
{
    return processor.apvts.state.getProperty (nameId, "Init").toString();
}

juce::String PresetManager::getCurrentLocation() const
{
    return processor.apvts.state.getProperty (locationId, initLocation).toString();
}

juce::String PresetManager::getCurrentCategory() const
{
    const auto index = getCurrentIndex();
    return index >= 0 ? juce::String (entries[static_cast<std::size_t> (index)].category) : juce::String();
}

juce::String PresetManager::getDisplayText() const
{
    return juce::String::fromUTF8 (PresetLogic::displayName (getCurrentName().toStdString(), isModified()).c_str());
}

void PresetManager::markModified() noexcept
{
    if (suppress.load() == 0)
        modified = true;
}

void PresetManager::endRestore (bool wasModified) noexcept
{
    --suppress;
    modified = wasModified;
}

bool PresetManager::getKeepTuning() const
{
    return static_cast<bool> (processor.apvts.state.getProperty (keepTuningId, true)); // ligado por padrão
}

void PresetManager::setKeepTuning (bool keep)
{
    processor.apvts.state.setProperty (keepTuningId, keep, nullptr);
}

void PresetManager::parameterChanged (const juce::String& parameterID, float)
{
    // Pode vir da thread de áudio (automação): só mexe num atômico, e compara o ID sem criar
    // std::string (que alocaria memória). Mesma lista de PresetLogic::isSessionParam.
    if (parameterID != ParamIDs::tuningLock && parameterID != ParamIDs::mtsFollow)
        markModified();
}
