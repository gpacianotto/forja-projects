#include "PluginProcessor.h"
#include "ModTargets.h"
#include "PluginEditor.h"
#include "MatizaSound.h"
#include "MatizaVoice.h"
#include "Parameters.h"

PluginProcessor::PluginProcessor()
    // Instrumento: sem barramento de entrada, só saída estéreo.
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    edoParam       = apvts.getRawParameterValue (ParamIDs::edo);
    baseHzParam    = apvts.getRawParameterValue (ParamIDs::baseHz);
    refNoteParam   = apvts.getRawParameterValue (ParamIDs::refNote);
    bendStepsParam = apvts.getRawParameterValue (ParamIDs::bendSteps);
    mtsFollowParam = apvts.getRawParameterValue (ParamIDs::mtsFollow);
    harmonicAlignParam = apvts.getRawParameterValue (ParamIDs::harmonicAlign);
    attackParam    = apvts.getRawParameterValue (ParamIDs::attack);
    decayParam     = apvts.getRawParameterValue (ParamIDs::decay);
    sustainParam   = apvts.getRawParameterValue (ParamIDs::sustain);
    releaseParam   = apvts.getRawParameterValue (ParamIDs::release);
    cutoffParam    = apvts.getRawParameterValue (ParamIDs::cutoff);
    resoParam      = apvts.getRawParameterValue (ParamIDs::reso);
    filterTypeParam  = apvts.getRawParameterValue (ParamIDs::filterType);
    filterSlopeParam = apvts.getRawParameterValue (ParamIDs::filterSlope);
    filterDriveParam = apvts.getRawParameterValue (ParamIDs::filterDrive); // RF29
    gainParam      = apvts.getRawParameterValue (ParamIDs::gain);
    voiceModeParam = apvts.getRawParameterValue (ParamIDs::voiceMode);
    legatoParam    = apvts.getRawParameterValue (ParamIDs::legato);
    glideParam     = apvts.getRawParameterValue (ParamIDs::glide);
    for (size_t m = 0; m < macroParams.size(); ++m)
        macroParams[m] = apvts.getRawParameterValue (ParamIDs::macro[m]);

    for (size_t i = 0; i < oscParams.size(); ++i)
    {
        oscParams[i].on     = apvts.getRawParameterValue (ParamIDs::oscOn[i]);
        oscParams[i].wave   = apvts.getRawParameterValue (ParamIDs::oscWave[i]);
        oscParams[i].level  = apvts.getRawParameterValue (ParamIDs::oscLevel[i]);
        oscParams[i].octave = apvts.getRawParameterValue (ParamIDs::oscOctave[i]);
        oscParams[i].steps  = apvts.getRawParameterValue (ParamIDs::oscSteps[i]);
        oscParams[i].fine   = apvts.getRawParameterValue (ParamIDs::oscFine[i]);
        oscParams[i].unison = apvts.getRawParameterValue (ParamIDs::oscUnison[i]);
        oscParams[i].detune = apvts.getRawParameterValue (ParamIDs::oscDetune[i]);
        oscParams[i].blend  = apvts.getRawParameterValue (ParamIDs::oscBlend[i]);
        oscParams[i].width  = apvts.getRawParameterValue (ParamIDs::oscWidth[i]);
        oscParams[i].noFund = apvts.getRawParameterValue (ParamIDs::oscNoFund[i]);
        oscParams[i].filtered = apvts.getRawParameterValue (ParamIDs::filterOsc[i]);
    }

    subOnParam       = apvts.getRawParameterValue (ParamIDs::subOn); // RF28
    subWaveParam     = apvts.getRawParameterValue (ParamIDs::subWave);
    subOctaveParam   = apvts.getRawParameterValue (ParamIDs::subOctave);
    subLevelParam    = apvts.getRawParameterValue (ParamIDs::subLevel);
    filterSubParam   = apvts.getRawParameterValue (ParamIDs::filterSub);
    noiseOnParam     = apvts.getRawParameterValue (ParamIDs::noiseOn);
    noiseLevelParam  = apvts.getRawParameterValue (ParamIDs::noiseLevel);
    noiseColorParam  = apvts.getRawParameterValue (ParamIDs::noiseColor);
    noiseStereoParam = apvts.getRawParameterValue (ParamIDs::noiseStereo);
    filterNoiseParam = apvts.getRawParameterValue (ParamIDs::filterNoise);

    for (size_t i = 0; i < modSlotParams.size(); ++i)
    {
        modSlotParams[i].source = apvts.getRawParameterValue (ParamIDs::modSource[i]);
        modSlotParams[i].dest   = apvts.getRawParameterValue (ParamIDs::modDest[i]);
        modSlotParams[i].amount = apvts.getRawParameterValue (ParamIDs::modAmount[i]);
    }

    for (size_t k = 0; k < lfoParams.size(); ++k)
    {
        lfoParams[k].shape    = apvts.getRawParameterValue (ParamIDs::lfoShape[k]);
        lfoParams[k].rate     = apvts.getRawParameterValue (ParamIDs::lfoRate[k]);
        lfoParams[k].sync     = apvts.getRawParameterValue (ParamIDs::lfoSync[k]);
        lfoParams[k].division = apvts.getRawParameterValue (ParamIDs::lfoDivision[k]);
        lfoParams[k].trigger  = apvts.getRawParameterValue (ParamIDs::lfoTrigger[k]);
    }

    modEnvAttackParam  = apvts.getRawParameterValue (ParamIDs::modEnvAttack);
    modEnvDecayParam   = apvts.getRawParameterValue (ParamIDs::modEnvDecay);
    modEnvSustainParam = apvts.getRawParameterValue (ParamIDs::modEnvSustain);
    modEnvReleaseParam = apvts.getRawParameterValue (ParamIDs::modEnvRelease);

    // A matriz soma na posição normalizada do knob; as vozes usam as mesmas faixas dos parâmetros.
    for (std::size_t d = 0; d < ModMatrix::numDests; ++d)
        if (const char* id = ModTargets::paramID (static_cast<ModMatrix::Dest> (d))) // RF27
            modRanges.ranges[d] = apvts.getParameterRange (id);

    // O Synthesiser vira dono dos ponteiros (como um "new" cujo delete fica a cargo dele).
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new MatizaVoice (tuning, globalMod, modRanges));

    synth.addSound (new MatizaSound());

    // Por último: ouve os parâmetros, que já existem (RF25).
    presetManager = std::make_unique<PresetManager> (*this);
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // --- Afinação ---
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { ParamIDs::edo, 1 }, "Divisions per Octave", 1, 72, 12));

    // Faixa 20–2000 Hz com o meio do slider em 440 Hz (o valor mais usado).
    juce::NormalisableRange<float> baseHzRange (20.0f, 2000.0f, 0.01f);
    baseHzRange.setSkewForCentre (440.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::baseHz, 1 }, "Base Frequency", baseHzRange, 440.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { ParamIDs::refNote, 1 }, "Reference Note", 0, 127, 69));

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { ParamIDs::bendSteps, 1 }, "Pitch Bend Range", 0, 24, 2,
        juce::AudioParameterIntAttributes().withLabel ("steps")));

    // Trava da interface (RF8): só a interface lê; não faz sentido automatizar.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::tuningLock, 1 }, "Tuning Lock", false,
        juce::AudioParameterBoolAttributes().withAutomatable (false)));

    // Follow MTS-ESP (RF18): ligado por padrão (com master na sessão, segue o master).
    // Salvo no set, mas não automatizável, como o Lock.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::mtsFollow, 1 }, "Follow MTS-ESP", true,
        juce::AudioParameterBoolAttributes().withAutomatable (false)));

    // Harmônicos alinhados à escala (RF21): 0 % = harmônicos naturais (o som de sempre).
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::harmonicAlign, 1 }, "Harmonic Align",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // --- Osciladores (RF6) --- (a ordem das opções de onda = enum Waveform)
    // Custom (RF15) no fim: as outras opções mantêm o índice.
    const juce::StringArray waveforms { "Sine", "Saw", "Square", "Triangle", "Custom" };

    for (size_t i = 0; i < ParamIDs::numOscillators; ++i)
    {
        const juce::String prefix = "Osc " + juce::String (i + 1) + " ";
        const bool isFirst = (i == 0);

        // Osc 1 ligado e osc 2/3 desligados: um set da v0.1 soa igual na v0.2.
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::oscOn[i], 1 }, prefix + "On", isFirst));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::oscWave[i], 1 }, prefix + "Waveform", waveforms, 1));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::oscLevel[i], 1 }, prefix + "Level",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));

        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { ParamIDs::oscOctave[i], 1 }, prefix + "Octave", -3, 3, 0));

        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { ParamIDs::oscSteps[i], 1 }, prefix + "Steps", -24, 24, 0,
            juce::AudioParameterIntAttributes().withLabel ("steps")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::oscFine[i], 1 }, prefix + "Fine",
            juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ct")));

        // Unison (RF12). Com 1 cópia (padrão), o oscilador soa como antes.
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { ParamIDs::oscUnison[i], 1 }, prefix + "Unison", 1, Unison::maxVoices, 1,
            juce::AudioParameterIntAttributes().withLabel ("voices")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::oscDetune[i], 1 }, prefix + "Detune",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ct")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::oscBlend[i], 1 }, prefix + "Blend",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::oscWidth[i], 1 }, prefix + "Width",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));

        // Sem fundamental (RF22). Desligado por padrão: sets antigos soam igual.
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::oscNoFund[i], 1 }, prefix + "No Fundamental", false));
    }

    // --- Vozes (RF7) ---
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::voiceMode, 1 }, "Voice Mode",
        juce::StringArray { "Poly", "Mono" }, 0));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::legato, 1 }, "Legato", true));

    juce::NormalisableRange<float> glideRange (0.0f, 2000.0f, 0.1f);
    glideRange.setSkewForCentre (200.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::glide, 1 }, "Glide", glideRange, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    // --- Envelope --- tempos em ms; o skew dá mais resolução aos valores curtos.
    auto timeRange = [] (float maxMs, float centreMs)
    {
        juce::NormalisableRange<float> range (1.0f, maxMs, 0.1f);
        range.setSkewForCentre (centreMs);
        return range;
    };
    const auto msAttributes = juce::AudioParameterFloatAttributes().withLabel ("ms");

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::attack, 1 }, "Attack", timeRange (5000.0f, 200.0f), 5.0f, msAttributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::decay, 1 }, "Decay", timeRange (5000.0f, 300.0f), 200.0f, msAttributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::sustain, 1 }, "Sustain",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::release, 1 }, "Release", timeRange (10000.0f, 500.0f), 300.0f, msAttributes));

    // --- Filtro --- centro em 1 kHz aproxima uma escala logarítmica, como o ouvido percebe.
    juce::NormalisableRange<float> cutoffRange (20.0f, 20000.0f, 0.1f);
    cutoffRange.setSkewForCentre (1000.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::cutoff, 1 }, "Cutoff", cutoffRange, 8000.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    juce::NormalisableRange<float> resoRange (0.1f, 10.0f, 0.01f);
    resoRange.setSkewForCentre (1.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::reso, 1 }, "Resonance", resoRange, 0.7f));

    // RF24. Listas fechadas: a ordem é o valor salvo (nunca reordenar). Padrão LP 12 dB e
    // todos os osciladores no filtro: sets antigos soam igual.
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::filterType, 1 }, "Filter Type",
        juce::StringArray { "Low-pass", "High-pass", "Band-pass", "Notch", "Ladder" }, 0)); // Ladder: RF29, no fim
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::filterSlope, 1 }, "Filter Slope",
        juce::StringArray { "12 dB", "24 dB" }, 0));
    for (size_t i = 0; i < ParamIDs::numOscillators; ++i)
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::filterOsc[i], 1 }, "Filter Osc " + juce::String (i + 1), true));
    // RF29: drive antes do filtro. 0 % = sinal intacto (sets antigos soam igual).
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::filterDrive, 1 }, "Filter Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // RF28: sub fora do filtro por padrão (grave limpo), ruído dentro.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::filterSub, 1 }, "Filter Sub", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::filterNoise, 1 }, "Filter Noise", true));

    // --- Sub e ruído (RF28) --- desligados por padrão: sets antigos soam igual.
    // Lista fechada própria do sub (a ordem é o valor salvo): Sine, Triangle, Square.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::subOn, 1 }, "Sub On", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::subWave, 1 }, "Sub Waveform",
        juce::StringArray { "Sine", "Triangle", "Square" }, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { ParamIDs::subOctave, 1 }, "Sub Octave", -3, -1, -1));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::subLevel, 1 }, "Sub Level",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::noiseOn, 1 }, "Noise On", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::noiseLevel, 1 }, "Noise Level",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::noiseColor, 1 }, "Noise Color",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::noiseStereo, 1 }, "Noise Stereo", true));

    // --- Macros (RF26) --- fontes da matriz; automatizáveis, para racks e Push no Live.
    for (size_t m = 0; m < ParamIDs::numMacros; ++m)
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::macro[m], 1 }, "Macro " + juce::String (m + 1),
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));

    // --- Saída ---
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::gain, 1 }, "Volume",
        juce::NormalisableRange<float> (-48.0f, 6.0f, 0.1f), -12.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // --- Matriz de modulação (RF10) ---
    // Fonte e destino não são automatizáveis (trocar no meio de uma música geraria saltos);
    // a quantidade é. As listas vêm de ModMatrix e nunca mudam de ordem.
    juce::StringArray sourceNames, destNames;
    for (auto* name : ModMatrix::sourceNames) sourceNames.add (name);
    for (auto* name : ModMatrix::destNames)   destNames.add (name);

    for (size_t i = 0; i < ParamIDs::numModSlots; ++i)
    {
        const juce::String prefix = "Mod " + juce::String (i + 1) + " ";

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::modSource[i], 1 }, prefix + "Source", sourceNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable (false)));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::modDest[i], 1 }, prefix + "Destination", destNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable (false)));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::modAmount[i], 1 }, prefix + "Amount",
            juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));
    }

    // --- LFOs (RF11) --- listas fechadas (ver Lfo.h)
    juce::StringArray shapeNames, divisionNames;
    for (auto* name : lfoShapeNames)    shapeNames.add (name);
    for (auto* name : lfoDivisionNames) divisionNames.add (name);

    juce::NormalisableRange<float> lfoRateRange (0.02f, 40.0f, 0.001f);
    lfoRateRange.setSkewForCentre (2.0f);

    for (size_t k = 0; k < ParamIDs::numLfos; ++k)
    {
        const juce::String prefix = "LFO " + juce::String (k + 1) + " ";

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::lfoShape[k], 1 }, prefix + "Shape", shapeNames, 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::lfoRate[k], 1 }, prefix + "Rate", lfoRateRange, 2.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::lfoSync[k], 1 }, prefix + "Sync", false));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::lfoDivision[k], 1 }, prefix + "Division", divisionNames, lfoDefaultDivision));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::lfoTrigger[k], 1 }, prefix + "Trigger",
            juce::StringArray { "Free", "Retrigger" }, 1));
    }

    // --- Envelope de modulação ---
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::modEnvAttack, 1 }, "Mod Env Attack", timeRange (5000.0f, 200.0f), 5.0f, msAttributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::modEnvDecay, 1 }, "Mod Env Decay", timeRange (5000.0f, 300.0f), 300.0f, msAttributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::modEnvSustain, 1 }, "Mod Env Sustain",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::modEnvRelease, 1 }, "Mod Env Release", timeRange (10000.0f, 500.0f), 300.0f, msAttributes));

    return layout;
}

void PluginProcessor::updateTuning()
{
    TuningEngine::Settings settings = tuning.getSettings();
    settings.edo     = static_cast<int> (edoParam->load());
    settings.baseHz  = baseHzParam->load();
    settings.refNote = static_cast<int> (refNoteParam->load());
    settings.bendSteps = bendStepsParam->load();
    settings.table = tuningTables.read(); // RF17: cópia de ~600 bytes, sem alocação
    tuning.setSettings (settings);

    // RF18: com o Follow ligado e um master na sessão, copia a tabela dele. As funções MTS_*
    // só são chamadas aqui, na thread de áudio (a biblioteca guarda caches sem atômicos); a
    // leitura é sem lock e sem alocação. Sem o MTS-ESP instalado, MTS_HasMaster dá false.
    auto* client = mtsClient.get();
    const bool hasMaster = MTS_HasMaster (client);
    masterTuning.active = mtsFollowParam->load() > 0.5f && hasMaster;

    if (masterTuning.active)
    {
        for (int n = 0; n < TuningEngine::numMidiNotes; ++n)
        {
            const auto index = static_cast<std::size_t> (n);
            const auto note  = static_cast<char> (n);
            masterTuning.hz[index]       = MTS_NoteToFrequency (client, note, -1); // -1 = sem canal MIDI
            masterTuning.filtered[index] = MTS_ShouldFilterNote (client, note, -1);
        }
    }

    tuning.setMasterTuning (masterTuning);
    publishMasterDisplay (hasMaster);
}

void PluginProcessor::publishMasterDisplay (bool hasMaster)
{
    // Thread de áudio: só cópias de tamanho fixo, sem alocação e sem lock.
    auto& display = masterDisplays.beginWrite();
    display.hasMaster = hasMaster;
    display.active    = masterTuning.active;

    if (masterTuning.active)
    {
        auto* client = mtsClient.get();
        display.hz          = masterTuning.hz;
        display.refKey      = MTS_GetRefKey (client);
        display.periodRatio = MTS_GetPeriodRatio (client);

        // Nome da escala: copia caractere a caractere para o array fixo (sempre termina em '\0').
        const char* name = MTS_GetScaleName (client);
        std::size_t i = 0;
        for (; name != nullptr && name[i] != '\0' && i + 1 < display.scaleName.size(); ++i)
            display.scaleName[i] = name[i];
        display.scaleName[i] = '\0';
    }

    masterDisplays.publish();
}

void PluginProcessor::updateVoices()
{
    VoiceParameters params;
    for (size_t i = 0; i < oscParams.size(); ++i)
    {
        auto& osc = params.oscillators[i];
        osc.enabled   = oscParams[i].on->load() > 0.5f;
        osc.waveform  = static_cast<Waveform> (static_cast<int> (oscParams[i].wave->load()));
        osc.level     = oscParams[i].level->load() / 100.0f; // % -> 0..1
        osc.octave    = static_cast<int> (oscParams[i].octave->load());
        osc.steps     = static_cast<int> (oscParams[i].steps->load());
        osc.fineCents = oscParams[i].fine->load();
        osc.unison      = static_cast<int> (oscParams[i].unison->load());
        osc.detuneCents = oscParams[i].detune->load();
        osc.blend       = oscParams[i].blend->load() / 100.0f; // % -> 0..1
        osc.width       = oscParams[i].width->load() / 100.0f;
        osc.removeFundamental = oscParams[i].noFund->load() > 0.5f; // RF22
        osc.filtered = oscParams[i].filtered->load() > 0.5f; // RF24
    }

    // RF28: sub e ruído.
    static constexpr Waveform subWaveforms[] { Waveform::sine, Waveform::triangle, Waveform::square };
    params.sub.enabled  = subOnParam->load() > 0.5f;
    params.sub.waveform = subWaveforms[juce::jlimit (0, 2, static_cast<int> (subWaveParam->load()))];
    params.sub.octave   = static_cast<int> (subOctaveParam->load());
    params.sub.level    = subLevelParam->load() / 100.0f;
    params.sub.filtered = filterSubParam->load() > 0.5f;
    params.noise.enabled  = noiseOnParam->load() > 0.5f;
    params.noise.level    = noiseLevelParam->load() / 100.0f;
    params.noise.color    = noiseColorParam->load() / 100.0f;
    params.noise.stereo   = noiseStereoParam->load() > 0.5f;
    params.noise.filtered = filterNoiseParam->load() > 0.5f;

    params.glideSeconds = glideParam->load() / 1000.0f; // ms -> s
    for (size_t m = 0; m < macroParams.size(); ++m)
        params.macros[m] = macroParams[m]->load() / 100.0f; // % -> 0..1 (RF26)
    params.harmonicAlign = harmonicAlignParam->load() / 100.0f; // % -> 0..1

    params.modEnv.attack  = modEnvAttackParam->load() / 1000.0f;
    params.modEnv.decay   = modEnvDecayParam->load() / 1000.0f;
    params.modEnv.sustain = modEnvSustainParam->load();
    params.modEnv.release = modEnvReleaseParam->load() / 1000.0f;

    for (size_t k = 0; k < lfoParams.size(); ++k)
    {
        auto& lfo = params.lfos[k];
        lfo.shape     = static_cast<LfoShape> (static_cast<int> (lfoParams[k].shape->load()));
        lfo.rateHz    = lfoRatesHz[k]; // calculado em updateLfoClock
        lfo.knobHz    = lfoParams[k].rate->load(); // RF27
        lfo.retrigger = lfoParams[k].trigger->load() > 0.5f;
    }

    // Formas desenhadas (RF15): a tabela publicada mais recente de cada uma. Sem lock nem
    // alocação; os ponteiros valem até o próximo bloco.
    for (size_t k = 0; k < params.lfoCustomTables.size(); ++k)
        params.lfoCustomTables[k] = customShapes->readLfoTable (k);
    for (size_t i = 0; i < params.oscCustomTables.size(); ++i)
    {
        const auto& shape = customShapes->readOscShape (i);
        params.oscCustomTables[i]   = shape.tables.data();
        params.oscCustomResidual[i] = shape.residual.data(); // RF21
        params.oscCustomRecipes[i]  = &shape.recipe;
    }

    for (size_t i = 0; i < modSlotParams.size(); ++i)
    {
        auto& slot = params.modSlots[i];
        slot.source = static_cast<ModMatrix::Source> (static_cast<int> (modSlotParams[i].source->load()));
        slot.dest   = static_cast<ModMatrix::Dest>   (static_cast<int> (modSlotParams[i].dest->load()));
        slot.amount = modSlotParams[i].amount->load() / 100.0f; // % -> -1..+1
    }
    params.adsr.attack  = attackParam->load() / 1000.0f; // ms -> s
    params.adsr.decay   = decayParam->load() / 1000.0f;
    params.adsr.sustain = sustainParam->load();
    params.adsr.release = releaseParam->load() / 1000.0f;
    params.cutoffHz     = cutoffParam->load();
    params.resonance    = resoParam->load();
    params.volumeDb     = gainParam->load(); // RF27
    params.filterType   = static_cast<MultiFilter::Type>  (static_cast<int> (filterTypeParam->load()));
    params.filterSlope  = static_cast<MultiFilter::Slope> (static_cast<int> (filterSlopeParam->load()));
    params.filterDrive  = filterDriveParam->load() / 100.0f; // RF29, % -> 0..1

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<MatizaVoice*> (synth.getVoice (i)))
            voice->setParameters (params);
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<MatizaVoice*> (synth.getVoice (i)))
            voice->prepare (sampleRate, samplesPerBlock);

    updateTuning();
    updateVoices();

    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // O buffer chega com lixo/silêncio; as vozes somam por cima dele.
    buffer.clear();

    // RF3: a afinação nova vale para as próximas notas; notas presas mantêm a frequência.
    updateTuning();

    // Tempo do host e posição dos LFOs no modo Free para este bloco (RF11).
    updateLfoClock();

    // Osciladores, envelope e filtro valem em tempo real, inclusive para notas presas.
    updateVoices();

    // RF7: Poly ou Mono (trocar de modo solta as notas que estão tocando).
    synth.setVoiceMode (voiceModeParam->load() > 0.5f, legatoParam->load() > 0.5f);

    // RF23: CCs mapeados pelo MIDI Learn (só anota; o timer do MidiLearn aplica nos knobs).
    midiLearn.processMidi (midi);

    const int numSamples = buffer.getNumSamples();
    synth.renderNextBlock (buffer, midi, 0, numSamples);
    publishEnvelopeDisplay();
    publishPitchDisplay();

    // O relógio dos LFOs no modo Free anda o tamanho do bloco.
    for (size_t k = 0; k < freeLfos.size(); ++k)
        freeLfos[k].advance (getSampleRate() > 0.0 ? lfoRatesHz[k] * numSamples / getSampleRate() : 0.0);

    // Volume de saída, suavizado amostra a amostra para não estalar.
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));

    for (int s = 0; s < numSamples; ++s)
    {
        const float g = gainSmoothed.getNextValue();

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[s] *= g;
    }
}

void PluginProcessor::updateLfoClock()
{
    // Tempo e posição da música vêm do host (o Ableton). getPosition não aloca: pode ser
    // chamado na thread de áudio. juce::Optional ~ Optional do Java: pode não ter valor.
    double bpm = 120.0;
    juce::Optional<double> ppq; // posição em semínimas, só com a música tocando

    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto position = hostPlayHead->getPosition())
        {
            if (auto hostBpm = position->getBpm())
                bpm = *hostBpm;

            if (position->getIsPlaying())
                ppq = position->getPpqPosition();
        }
    }

    for (size_t k = 0; k < lfoParams.size(); ++k)
    {
        const bool sync = lfoParams[k].sync->load() > 0.5f;
        const int division = juce::jlimit (0, static_cast<int> (lfoDivisionBeats.size()) - 1,
                                           static_cast<int> (lfoParams[k].division->load()));
        const double beats = lfoDivisionBeats[static_cast<size_t> (division)];

        lfoRatesHz[k] = sync ? Lfo::syncedHz (bpm, beats) : static_cast<double> (lfoParams[k].rate->load());

        // Free + Sync com a música tocando: a fase segue a posição na música, então o LFO
        // cai sempre no mesmo ponto do compasso.
        if (sync && ppq.hasValue())
            freeLfos[k].setPosition (*ppq / beats, 0);

        globalMod.lfoPositions[k] = { freeLfos[k].getPhase(), freeLfos[k].getCycle() };
    }
}

void PluginProcessor::publishEnvelopeDisplay()
{
    // A voz ativa que começou por último é a "última nota tocada".
    MatizaVoice* newest = nullptr;

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<MatizaVoice*> (synth.getVoice (i)))
            if (voice->isVoiceActive() && (newest == nullptr || newest->wasStartedBefore (*voice)))
                newest = voice;

    MatizaVoice::EnvelopeSnapshot snapshot; // idle se nenhuma voz estiver tocando
    if (newest != nullptr)
        snapshot = newest->getEnvelopeSnapshot();

    // Ponto do editor do LFO (RF15): no modo Free, a fase comum; no Retrigger, a da última nota.
    for (size_t k = 0; k < lfoDisplayPhase.size(); ++k)
    {
        const bool retrigger = lfoParams[k].trigger->load() > 0.5f;
        float phase = -1.0f;
        if (! retrigger)
            phase = static_cast<float> (freeLfos[k].getPhase());
        else if (newest != nullptr)
            phase = static_cast<float> (newest->getLfoPhase (k));
        lfoDisplayPhase[k].store (phase);
    }

    envelopeDisplay.stage.store (static_cast<int> (snapshot.stage));
    envelopeDisplay.secondsInStage.store (static_cast<float> (snapshot.secondsInStage));
    envelopeDisplay.level.store (snapshot.level);

    modEnvDisplay.stage.store (static_cast<int> (snapshot.stage));
    modEnvDisplay.secondsInStage.store (static_cast<float> (snapshot.secondsInStage));
    modEnvDisplay.level.store (snapshot.modLevel);

    // Modulação animada (RF20): deslocamento de cada destino na mesma voz (a última tocada).
    // Sem voz tocando, só o "active" muda: a interface some com o ponto.
    if (newest != nullptr)
    {
        const auto& offsets = newest->getModOffsets();
        for (size_t d = 0; d < offsets.size(); ++d)
            modulationDisplay.offsets[d].store (offsets[d]);
    }
    modulationDisplay.active.store (newest != nullptr);
}

void PluginProcessor::publishPitchDisplay()
{
    // Uma entrada por voz, na ordem das vozes do synth (RF16). Custo: 3 escritas atômicas por
    // voz por bloco.
    const int count = juce::jmin (synth.getNumVoices(), numVoices);

    for (int i = 0; i < count; ++i)
    {
        MatizaVoice::PitchSnapshot snapshot; // held = false se não for uma MatizaVoice
        if (auto* voice = dynamic_cast<MatizaVoice*> (synth.getVoice (i)))
            snapshot = voice->getPitchSnapshot();

        auto& display = voicePitchDisplay[static_cast<size_t> (i)];
        display.midiNote.store (snapshot.midiNote);
        display.centsFromBase.store (static_cast<float> (snapshot.centsFromBase));
        display.held.store (snapshot.held);
    }
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    // Interface própria (etapa 6). Para depurar, juce::GenericAudioProcessorEditor (*this)
    // ainda mostra um slider por parâmetro.
    return new PluginEditor (*this);
}

juce::ValueTree PluginProcessor::createStateTree()
{
    auto state = apvts.copyState();

    // RF17: uma tabela desenhada para outro EDO já foi descartada (o EDO mudou por automação
    // ou com a interface fechada); não vai para o set nem para o preset.
    const auto table = TuningTable::fromString (state.getProperty (tuningTableId).toString().toStdString());
    if (! table || ! table->isFor (juce::roundToInt (edoParam->load())))
        state.removeProperty (tuningTableId, nullptr);

    return state;
}

void PluginProcessor::restoreStateTree (const juce::ValueTree& state)
{
    apvts.replaceState (state);
    loadShapesFromState();
    loadTuningTableFromState();
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = createStateTree();
    // RF25: o "*" do preset vai junto com o set (o nome e o caminho já estão no estado).
    state.setProperty (PresetManager::modifiedId, presetManager->isModified(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);

            // Set salvo antes dos presets (RF25): o som não é o Init nem preset nenhum.
            if (! state.hasProperty (PresetManager::nameId))
            {
                state.setProperty (PresetManager::nameId, "Untitled", nullptr);
                state.setProperty (PresetManager::locationId, juce::String(), nullptr);
            }

            presetManager->beginRestore(); // trocar o estado do set não é "som modificado"
            restoreStateTree (state);
            presetManager->endRestore (static_cast<bool> (state.getProperty (PresetManager::modifiedId, false)));
        }
    }
}

void PluginProcessor::setLfoPoints (std::size_t lfo, const ShapePoints& points)
{
    customShapes->setLfoPoints (lfo, points);
    presetManager->markModified(); // RF25
    // Guarda no estado: vai junto com o set quando o Ableton salvar.
    apvts.state.setProperty (lfoPointsId (lfo), juce::String (points.toString()), nullptr);
}

void PluginProcessor::setOscPoints (std::size_t osc, const ShapePoints& points)
{
    customShapes->setOscPoints (osc, points);
    presetManager->markModified(); // RF25
    apvts.state.setProperty (oscPointsId (osc), juce::String (points.toString()), nullptr);
}

juce::String PluginProcessor::getMacroName (std::size_t m) const
{
    const auto name = apvts.state.getProperty (macroNameId (m)).toString();
    return name.isNotEmpty() ? name : defaultMacroName (m);
}

void PluginProcessor::setMacroName (std::size_t m, const juce::String& name)
{
    const auto clean = name.trim().substring (0, 24);
    if (clean.isEmpty() || clean == defaultMacroName (m))
        apvts.state.removeProperty (macroNameId (m), nullptr);
    else
        apvts.state.setProperty (macroNameId (m), clean, nullptr);
    presetManager->markModified();
}

void PluginProcessor::loadShapesFromState()
{
    // Set salvo antes do RF15 não tem as propriedades: os pontos iniciais continuam.
    for (std::size_t k = 0; k < ParamIDs::numLfos; ++k)
        if (auto points = ShapePoints::fromString (apvts.state.getProperty (lfoPointsId (k)).toString().toStdString()))
            customShapes->setLfoPoints (k, *points);

    for (std::size_t i = 0; i < ParamIDs::numOscillators; ++i)
        if (auto points = ShapePoints::fromString (apvts.state.getProperty (oscPointsId (i)).toString().toStdString()))
            customShapes->setOscPoints (i, *points);
}

void PluginProcessor::setTuningTable (const TuningTable& table)
{
    tuningTableUi = table;
    presetManager->markModified(); // RF25 (ignorado enquanto um preset ou o set é carregado)
    tuningTables.beginWrite() = table;
    tuningTables.publish();

    if (table.edo >= 1)
        apvts.state.setProperty (tuningTableId, juce::String (table.toString()), nullptr);
    else
        apvts.state.removeProperty (tuningTableId, nullptr);
}

void PluginProcessor::loadTuningTableFromState()
{
    // Set sem afinação desenhada (ou com texto inválido): afinação igual.
    const auto table = TuningTable::fromString (apvts.state.getProperty (tuningTableId).toString().toStdString());
    setTuningTable (table.value_or (TuningTable {}));
}

// Ponto de entrada que o host chama para criar o plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
