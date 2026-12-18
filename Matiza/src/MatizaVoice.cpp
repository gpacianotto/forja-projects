#include "MatizaVoice.h"
#include "MatizaSound.h"

#include <cmath>
#include <utility>

using ModMatrix::Dest;
using ModMatrix::Source;

void MatizaVoice::prepare (double sampleRate, int maxBlockSize)
{
    adsr.setSampleRate (sampleRate);
    modEnv.setSampleRate (sampleRate);

    juce::ignoreUnused (maxBlockSize); // o filtro próprio (RF24) não aloca nada

    // Voz estéreo (RF12): o unison espalha as cópias entre esquerda e direita, então o filtro
    // processa dois canais (cada um guarda seu próprio estado interno).
    filterSampleRate = sampleRate;
    filterFadeLength = juce::jmax (1, static_cast<int> (sampleRate * 0.02));
    filterFadeLeft   = 0;
    filter.setConfig (parameters.filterType, parameters.filterSlope);
    filter.reset();

    cutoffSmoothed.reset (sampleRate, 0.02);
    cutoffSmoothed.setCurrentAndTargetValue (clampCutoff (8000.0f));
    setFilterCutoff (cutoffSmoothed.getCurrentValue());

    for (size_t o = 0; o < filterSends.size(); ++o)
    {
        filterSends[o].reset (sampleRate, 0.02);
        filterSends[o].setCurrentAndTargetValue (parameters.oscillators[o].filtered ? 1.0f : 0.0f);
    }

    for (auto& oscLevel : oscLevels)
    {
        oscLevel.reset (sampleRate, 0.02);
        oscLevel.setCurrentAndTargetValue (0.0f);
    }

    for (size_t o = 0; o < fundamentalCuts.size(); ++o)
    {
        fundamentalCuts[o].reset (sampleRate, 0.02);
        fundamentalCuts[o].setCurrentAndTargetValue (parameters.oscillators[o].cutsFundamental() ? 1.0f : 0.0f);
    }

    modWheelSmoothed.reset (sampleRate, 0.02);
    for (auto& macro : macroSmoothed)
        macro.reset (sampleRate, 0.02);
    aftertouchSmoothed.reset (sampleRate, 0.02);

    for (size_t o = 0; o < blendSmoothed.size(); ++o)
    {
        blendSmoothed[o].reset (sampleRate, 0.02);
        widthSmoothed[o].reset (sampleRate, 0.02);
        blendSmoothed[o].setCurrentAndTargetValue (parameters.oscillators[o].blend);
        widthSmoothed[o].setCurrentAndTargetValue (parameters.oscillators[o].width);
    }

    // RF29: drive. Começa no valor do knob, sem rampa.
    driveSmoothed.reset (sampleRate, 0.02);
    driveSmoothed.setCurrentAndTargetValue (parameters.filterDrive);
    driveMod.reset (modUpdateInterval);
    driveMod.setCurrentAndTargetValue (0.0f);
    currentDrive = parameters.filterDrive;
    drive.setDrive (currentDrive);
    drive.reset();

    // RF28: sub e ruído. Rampas de 20 ms nos knobs e nos botões do filtro.
    for (auto* smoothed : { &subLevel, &subFilterSend, &noiseLevel, &noiseFilterSend, &noiseColor })
        smoothed->reset (sampleRate, 0.02);
    subLevel.setCurrentAndTargetValue (0.0f);
    noiseLevel.setCurrentAndTargetValue (0.0f);
    subFilterSend.setCurrentAndTargetValue (parameters.sub.filtered ? 1.0f : 0.0f);
    noiseFilterSend.setCurrentAndTargetValue (parameters.noise.filtered ? 1.0f : 0.0f);
    noiseColor.setCurrentAndTargetValue (parameters.noise.color);
    for (auto* mod : { &subLevelMod, &noiseLevelMod, &noiseColorMod })
    {
        mod->reset (modUpdateInterval);
        mod->setCurrentAndTargetValue (0.0f);
    }

    // Interpolação da modulação: anda até o novo valor em exatamente um intervalo de recálculo.
    cutoffModRatio.reset (modUpdateInterval);
    volumeModRatio.reset (modUpdateInterval); // RF27
    volumeModRatio.setCurrentAndTargetValue (1.0f);
    cutoffModRatio.setCurrentAndTargetValue (1.0f);

    for (auto& levelMod : oscLevelMods)
    {
        levelMod.reset (modUpdateInterval);
        levelMod.setCurrentAndTargetValue (0.0f);
    }
}

float MatizaVoice::clampCutoff (float hz) const
{
    // O filtro exige cutoff abaixo de Nyquist (metade da taxa de amostragem).
    const auto maxHz = static_cast<float> (getSampleRate() * 0.45);
    return juce::jlimit (20.0f, juce::jmax (20.0f, maxHz), hz);
}

void MatizaVoice::setFilterCutoff (float hz)
{
    filterCutoffHz = hz;
    updateFilterCoefficients();
}

void MatizaVoice::updateFilterCoefficients()
{
    filter.setCutoffAndResonance (filterCutoffHz, filterSampleRate, filterResonance);

    // Durante o crossfade (RF24) o filtro antigo acompanha o cutoff, senão o som "pularia".
    if (filterFadeLeft > 0)
        fadingFilter.setCutoffAndResonance (filterCutoffHz, filterSampleRate, filterResonance);
}

float MatizaVoice::processFilter (int channel, float input) noexcept
{
    const float output = filter.process (channel, input);
    if (filterFadeLeft <= 0)
        return output;

    // Crossfade linear: no começo só o filtro antigo, no fim só o novo.
    const float oldWeight = static_cast<float> (filterFadeLeft) / static_cast<float> (filterFadeLength);
    return output + oldWeight * (fadingFilter.process (channel, input) - output);
}

void MatizaVoice::setEnvelopeParameters (Envelope& envelope, const Envelope::Parameters& p)
{
    // Só repassa quando algo mudou (economiza as divisões). O Envelope aceita mudanças a
    // qualquer momento, inclusive no release (RF27).
    if (! (p == envelope.getParameters()))
        envelope.setParameters (p);
}

float MatizaVoice::modulated (Dest dest, float knobValue) const noexcept
{
    const float offset = modOffsets[ModMatrix::index (dest)];
    if (offset == 0.0f)
        return knobValue; // sem modulação: valor exato do knob

    const auto& range = ranges.of (dest);
    return range.convertFrom0to1 (ModMatrix::applyNormalized (range.convertTo0to1 (knobValue), offset));
}

void MatizaVoice::setParameters (const VoiceParameters& params)
{
    parameters = params;

    for (size_t o = 0; o < oscillators.size(); ++o)
    {
        for (auto& copy : oscillators[o])
        {
            copy.setCustomTables (params.oscCustomTables[o], params.oscCustomResidual[o]);
            copy.setWaveform (params.oscillators[o].waveform);
        }

        for (auto& bank : partialBanks[o])
            bank.setRecipe (recipeFor (o));

        blendSmoothed[o].setTargetValue (params.oscillators[o].blend);
        widthSmoothed[o].setTargetValue (params.oscillators[o].width);
        fundamentalCuts[o].setTargetValue (params.oscillators[o].cutsFundamental() ? 1.0f : 0.0f);
        filterSends[o].setTargetValue (params.oscillators[o].filtered ? 1.0f : 0.0f);
    }

    driveSmoothed.setTargetValue (params.filterDrive); // RF29

    // RF28: sub e ruído.
    subOscillator.setWaveform (params.sub.waveform);
    subFilterSend.setTargetValue (params.sub.filtered ? 1.0f : 0.0f);
    noiseFilterSend.setTargetValue (params.noise.filtered ? 1.0f : 0.0f);
    noiseColor.setTargetValue (params.noise.color);

    // RF24: tipo ou inclinação mudou. Com a nota soando, o filtro antigo continua tocando
    // por 20 ms enquanto o novo entra (crossfade); voz parada só troca.
    if (params.filterType != filter.getType() || params.filterSlope != filter.getSlope())
    {
        if (isVoiceActive())
        {
            fadingFilter   = filter; // cópia, estado incluído (sem alocação: só números)
            filterFadeLeft = filterFadeLength;
        }
        filter.setConfig (params.filterType, params.filterSlope);
    }

    updateUnisonLayouts();


    for (size_t k = 0; k < lfos.size(); ++k)
    {
        lfos[k].setShape (params.lfos[k].shape);
        lfos[k].setCustomTable (params.lfoCustomTables[k]);
    }
    glide.setTime (params.glideSeconds, getSampleRate());

    // RF21: girar o Align acima de 0 com a nota tocando liga o motor híbrido nela.
    if (isVoiceActive() && ! hybrid && params.harmonicAlign > 0.0f)
        setHybrid (true);

    // Knobs (e a matriz em cima deles) valem em tempo real, inclusive para notas presas.
    updateModulation();
}

bool MatizaVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<MatizaSound*> (sound) != nullptr;
}

void MatizaVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*,
                            int currentPitchWheelPosition)
{
    // std::exchange: lê o valor e já zera a flag (vale só para esta nota).
    const bool handoff = std::exchange (monoHandoffPending, false);

    noteTuning      = tuning; // cópia (sem alocação: só números)
    bend            = TuningEngine::pitchWheelToBend (currentPitchWheelPosition);
    currentMidiNote = midiNoteNumber;

    // Modo Mono com a voz ainda soando: troca de nota sem recomeçar do zero (RF7).
    if (handoff && adsr.isActive())
    {
        glide.glideTo (midiNoteNumber);

        if (monoRetrigger)
        {
            // juce::ADSR::noteOn parte do nível atual do envelope, então não estala.
            level = velocity;
            adsr.noteOn();
            modEnv.noteOn();
            restartLfos();
            samplesInStage = 0;
            released = false;
        }

        updateModulation();
        return;
    }

    // Nota nova numa voz parada.
    glide.jumpTo (midiNoteNumber);
    level = velocity;
    polyAftertouch = 0.0f;

    // Fontes globais já no valor atual, sem deslizar a partir do valor da nota anterior.
    modWheelSmoothed.setCurrentAndTargetValue (globalMod.modWheel);
    for (size_t m = 0; m < macroSmoothed.size(); ++m)
        macroSmoothed[m].setCurrentAndTargetValue (parameters.macros[m]);
    aftertouchSmoothed.setCurrentAndTargetValue (globalMod.channelPressure);

    // Fase inicial (RF12): com uma cópia, começa do zero, como antes do unison. Com várias,
    // cada uma começa num ponto aleatório do ciclo; se todas começassem juntas, o ataque soaria
    // como um "flanger" até as cópias se separarem.
    for (size_t o = 0; o < oscillators.size(); ++o)
    {
        const bool spread = parameters.oscillators[o].unison > 1;

        for (auto& copy : oscillators[o])
        {
            if (spread)
                copy.setPhase (random.nextDouble());
            else
                copy.resetPhase();
        }

        blendSmoothed[o].setCurrentAndTargetValue (parameters.oscillators[o].blend);
        widthSmoothed[o].setCurrentAndTargetValue (parameters.oscillators[o].width);

        // RF22: nota nova já começa com ou sem a fundamental, sem rampa.
        fundamentalCuts[o].setCurrentAndTargetValue (fundamentalCuts[o].getTargetValue());
        // RF24: e já com o oscilador dentro ou fora do filtro.
        filterSends[o].setCurrentAndTargetValue (filterSends[o].getTargetValue());
    }

    // RF28: o sub começa do zero (o grave soa igual em toda nota); o ruído ganha sementes novas,
    // uma por lado (estéreo). Rampas já no valor atual, sem fade-in.
    subOscillator.resetPhase();
    noiseLeft.seed (static_cast<std::uint64_t> (random.nextInt64()));
    noiseRight.seed (static_cast<std::uint64_t> (random.nextInt64()));
    for (auto* smoothed : { &subFilterSend, &noiseFilterSend, &noiseColor })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());

    updateUnisonLayouts();

    // RF21: depois das fases, porque o banco de senoides começa na fase de cada cópia.
    setHybrid (parameters.harmonicAlign > 0.0f);

    modEnv.reset();
    modEnvValue = 0.0f;
    restartLfos();
    updateModulation();

    // Volumes dos osciladores já no valor certo, sem fade-in.
    for (size_t o = 0; o < oscLevels.size(); ++o)
    {
        oscLevels[o].setCurrentAndTargetValue (oscLevels[o].getTargetValue());
        oscLevelMods[o].setCurrentAndTargetValue (oscLevelMods[o].getTargetValue());
    }
    volumeModRatio.setCurrentAndTargetValue (volumeModRatio.getTargetValue()); // RF27
    for (auto* smoothed : { &subLevel, &subLevelMod, &noiseLevel, &noiseLevelMod, &noiseColorMod }) // RF28
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());

    // Nota nova começa com o filtro "limpo" e já no cutoff atual, sem deslizar.
    filter.reset();
    drive.reset(); // RF29
    driveSmoothed.setCurrentAndTargetValue (driveSmoothed.getTargetValue());
    driveMod.setCurrentAndTargetValue (driveMod.getTargetValue());
    filterFadeLeft = 0; // nota nova: sem crossfade, já na configuração atual
    cutoffSmoothed.setCurrentAndTargetValue (cutoffSmoothed.getTargetValue());
    cutoffModRatio.setCurrentAndTargetValue (cutoffModRatio.getTargetValue());
    setFilterCutoff (clampCutoff (cutoffSmoothed.getCurrentValue() * cutoffModRatio.getCurrentValue()));

    adsr.noteOn();
    modEnv.noteOn();
    samplesInStage = 0;
    samplesUntilModUpdate = 0;
    released = false;
}

void MatizaVoice::stopNote (float, bool allowTailOff)
{
    // Troca de nota no modo Mono: o juce::Synthesiser corta a nota antiga antes de começar
    // a nova; aqui ignoramos o corte para a voz seguir soando (o startNote faz a troca).
    if (monoHandoffPending)
        return;

    if (allowTailOff)
    {
        adsr.noteOff(); // entra no release; a voz é liberada em renderNextBlock quando acabar
        modEnv.noteOff();
        samplesInStage = 0;
        released = true;
    }
    else
    {
        // O host pediu silêncio imediato (ex.: roubo de voz ou "all notes off").
        adsr.reset();
        modEnv.reset();
        clearCurrentNote();
    }
}

void MatizaVoice::restartLfos()
{
    // Modo Retrigger: cada nota começa o LFO do zero e sorteia uma semente nova para o
    // Sample & Hold. (No modo Free a posição é sobrescrita pela global no próximo bloco.)
    for (size_t k = 0; k < lfos.size(); ++k)
    {
        lfos[k].reset();
        noteSeeds[k] = static_cast<std::uint64_t> (random.nextInt64());
    }
}

void MatizaVoice::aftertouchChanged (int newAftertouchValue)
{
    polyAftertouch = static_cast<float> (newAftertouchValue) / 127.0f;
}

MatizaVoice::EnvelopeSnapshot MatizaVoice::getEnvelopeSnapshot() const noexcept
{
    EnvelopeSnapshot snapshot;

    if (! isVoiceActive())
        return snapshot; // idle

    snapshot.stage = released ? GraphMath::EnvelopeStage::released : GraphMath::EnvelopeStage::held;
    snapshot.secondsInStage = getSampleRate() > 0.0 ? samplesInStage / getSampleRate() : 0.0;
    snapshot.level    = lastEnvelopeLevel;
    snapshot.modLevel = modEnvValue;
    return snapshot;
}

MatizaVoice::PitchSnapshot MatizaVoice::getPitchSnapshot() const noexcept
{
    PitchSnapshot snapshot;

    if (! isVoiceActive())
        return snapshot;

    // Usa a mesma afinação do som (cópia do note-on, RF3/RF17, ou a do master, RF18), então o
    // ponto mostra a altura que está soando de verdade.
    snapshot.held          = ! released;
    snapshot.midiNote      = currentMidiNote;
    snapshot.centsFromBase = pitchTuning().centsFromBase (glide.getCurrent(), bend);
    return snapshot;
}

void MatizaVoice::pitchWheelMoved (int newPitchWheelValue)
{
    bend = TuningEngine::pitchWheelToBend (newPitchWheelValue);
    updateFrequencies();
}

void MatizaVoice::updateModulation()
{
    // 1. Valor atual de cada fonte.
    ModMatrix::SourceValues sources {};
    sources[ModMatrix::index (Source::velocity)]   = level;
    sources[ModMatrix::index (Source::modWheel)]   = modWheelSmoothed.getCurrentValue();
    sources[ModMatrix::index (Source::aftertouch)] = juce::jmax (aftertouchSmoothed.getCurrentValue(), polyAftertouch);
    sources[ModMatrix::index (Source::keyTrack)]   = ModMatrix::keyTrack (currentMidiNote);
    sources[ModMatrix::index (Source::modEnv)]     = modEnvValue;
    sources[ModMatrix::index (Source::lfo1)]       = lfos[0].value();
    sources[ModMatrix::index (Source::lfo2)]       = lfos[1].value();
    sources[ModMatrix::index (Source::lfo3)]       = lfos[2].value();
    for (size_t m = 0; m < macroSmoothed.size(); ++m) // RF26
        sources[ModMatrix::index (ModMatrix::macroSource (m))] = macroSmoothed[m].getCurrentValue();

    // 2. Deslocamento de cada destino.
    ModMatrix::computeOffsets (parameters.modSlots, sources, modOffsets);

    // 3. Filtro: soma na posição normalizada do knob e converte de volta para Hz / Q.
    // Cutoff = valor do knob (suavizado em 20 ms) × razão da modulação (interpolada em 32 amostras).
    const float baseCutoff = clampCutoff (parameters.cutoffHz);
    const float modulatedCutoff = clampCutoff (modulated (Dest::cutoff, parameters.cutoffHz));
    cutoffSmoothed.setTargetValue (baseCutoff);
    cutoffModRatio.setTargetValue (modulatedCutoff / baseCutoff);
    filterResonance = modulated (Dest::resonance, parameters.resonance);
    // RF29: Drive em %, na posição normalizada do knob.
    driveMod.setTargetValue (modulated (Dest::filterDrive, parameters.filterDrive * 100.0f) / 100.0f - parameters.filterDrive);
    updateFilterCoefficients();

    // 4. Envelopes (RF27): tempos em ms na faixa dos knobs; o Envelope aceita mudar no meio.
    auto modulatedTimes = [this] (Envelope::Parameters p, Dest attack, Dest decay, Dest release)
    {
        p.attack  = modulated (attack,  p.attack  * 1000.0f) / 1000.0f;
        p.decay   = modulated (decay,   p.decay   * 1000.0f) / 1000.0f;
        p.release = modulated (release, p.release * 1000.0f) / 1000.0f;
        return p;
    };
    setEnvelopeParameters (adsr, modulatedTimes (parameters.adsr, Dest::ampAttack, Dest::ampDecay, Dest::ampRelease));
    setEnvelopeParameters (modEnv, modulatedTimes (parameters.modEnv, Dest::modEnvAttack, Dest::modEnvDecay, Dest::modEnvRelease));

    // 5. Volume da voz (RF27): o knob Volume é aplicado no fim pelo processador; a voz só
    // multiplica a diferença que a matriz pede, em dB.
    const float modulatedDb = modulated (Dest::volume, parameters.volumeDb);
    volumeModRatio.setTargetValue (juce::Decibels::decibelsToGain (modulatedDb - parameters.volumeDb, -1000.0f));

    // 6. Rate dos LFOs (RF27): razão sobre o valor do knob, para valer também com Sync.
    // No modo Free a fase é comum a todas as vozes (vem do processador): a matriz não age.
    for (size_t k = 0; k < lfoRateRatios.size(); ++k)
    {
        const auto& lfo = parameters.lfos[k];
        lfoRateRatios[k] = lfo.retrigger && lfo.knobHz > 0.0f
                             ? static_cast<double> (modulated (ModMatrix::lfoRateDest (k), lfo.knobHz) / lfo.knobHz)
                             : 1.0;
    }

    // 7. Align (RF21/RF27). Modulado acima de 0 com a nota soando liga o motor híbrido.
    modulatedAlign = modulated (Dest::align, parameters.harmonicAlign * 100.0f) / 100.0f;
    if (isVoiceActive() && ! hybrid && modulatedAlign > 0.0f)
        setHybrid (true);

    // 8. Ruído (RF28): volume e cor com a matriz (em %, na posição normalizada do knob).
    const auto& noise = parameters.noise;
    const float noiseModulated = modulated (Dest::noiseLevel, noise.level * 100.0f) / 100.0f;
    noiseLevel.setTargetValue (noise.enabled ? noise.level : 0.0f);
    noiseLevelMod.setTargetValue (noise.enabled ? noiseModulated - noise.level : 0.0f);
    noiseColorMod.setTargetValue (modulated (Dest::noiseColor, noise.color * 100.0f) / 100.0f - noise.color);

    // 9. Unison (detune, blend e width com a matriz) e osciladores (volume, altura e fine).
    updateUnisonLayouts();
    if (isVoiceActive())
        updateFrequencies();
}

void MatizaVoice::updateUnisonLayouts()
{
    // Desvio, volume e pan de cada cópia (RF12). Blend e Width vêm suavizados.
    for (size_t o = 0; o < unisonLayouts.size(); ++o)
    {
        // RF27: a matriz soma na posição normalizada de cada knob (Blend e Width em %).
        const auto& osc = parameters.oscillators[o];
        unisonLayouts[o] = Unison::computeLayout (osc.unison,
                                                  modulated (ModMatrix::oscDetuneDest (o), osc.detuneCents),
                                                  modulated (ModMatrix::oscBlendDest (o), blendSmoothed[o].getCurrentValue() * 100.0f) / 100.0f,
                                                  modulated (ModMatrix::oscWidthDest (o), widthSmoothed[o].getCurrentValue() * 100.0f) / 100.0f);
    }
}

const AlignedSpectrum::Recipe& MatizaVoice::recipeFor (size_t osc) const noexcept
{
    const auto waveform = parameters.oscillators[osc].waveform;

    if (waveform == Waveform::custom)
        return parameters.oscCustomRecipes[osc] != nullptr ? *parameters.oscCustomRecipes[osc]
                                                            : builtinRecipes[static_cast<size_t> (Waveform::saw)];

    return builtinRecipes[static_cast<size_t> (waveform)];
}

void MatizaVoice::setHybrid (bool on)
{
    hybrid = on;

    for (size_t o = 0; o < oscillators.size(); ++o)
    {
        for (size_t k = 0; k < oscillators[o].size(); ++k)
        {
            oscillators[o][k].setResidual (on);

            // O banco começa na fase atual da cópia: wavetable do resto + senoides = a mesma
            // onda de antes, sem salto.
            if (on)
                partialBanks[o][k].start (oscillators[o][k].getPhase());
        }
    }
}

void MatizaVoice::updateAlignedRatios (size_t osc)
{
    // A referência é a altura do oscilador na escala (nota + steps), sem bend, Fine, detune nem
    // modulação: esses multiplicam o espectro inteiro depois (RF21). A oitava do oscilador
    // também fica de fora (em escalas de oitava, alinhar uma oitava acima dá as mesmas razões).
    const auto& t = pitchTuning();
    const int steps = parameters.oscillators[osc].steps;
    const AlignKey key { currentMidiNote + steps, modulatedAlign, t.getRevision(), t.followsMaster() };

    if (key == alignKeys[osc])
        return;

    alignKeys[osc] = key;

    const double note = currentMidiNote;
    const double base = t.centsFromBase (note, 0.0, steps);
    alignedRatios[osc] = AlignedSpectrum::align ([&] (int k) { return t.centsFromBase (note, 0.0, steps + k) - base; },
                                                 modulatedAlign);
}

void MatizaVoice::updateFrequencies (bool includePartials)
{
    const double sampleRate = getSampleRate();

    // RF1: a frequência vem do motor de afinação (qualquer EDO), nunca do 12 tons do JUCE.
    const double note = glide.getCurrent();

    const double globalPitchSteps = modOffsets[ModMatrix::index (Dest::pitch)] * ModMatrix::pitchStepsAtFull;

    for (size_t i = 0; i < oscillators.size(); ++i)
    {
        const auto& osc = parameters.oscillators[i];
        const bool updatePartials = hybrid && includePartials;

        if (updatePartials)
            updateAlignedRatios (i);

        // Matriz: Pitch em passos da EDO; Level e Fine na faixa normalizada do knob.
        const double steps = osc.steps + globalPitchSteps
                           + modOffsets[ModMatrix::index (ModMatrix::oscPitchDest (i))] * ModMatrix::pitchStepsAtFull;

        const float fineNormalized = (osc.fineCents + 100.0f) / 200.0f; // -100..+100 ct -> 0..1
        const float fineCents = ModMatrix::applyNormalized (fineNormalized, modOffsets[ModMatrix::index (ModMatrix::oscFineDest (i))]) * 200.0f - 100.0f;

        const float oscLevel = ModMatrix::applyNormalized (osc.level, modOffsets[ModMatrix::index (ModMatrix::oscLevelDest (i))]);

        // Transposição em steps e Pitch da matriz somam steps à nota antes da tabela (RF17):
        // com afinação desenhada, "+4 steps" cai na quarta linha acima da nota. A oitava e o
        // Fine multiplicam depois (×2 por oitava; cents).
        const double hz = pitchTuning().noteToHz (note, bend, steps)
                        * std::exp2 (osc.octave + fineCents / 1200.0);

        // Unison (RF12): cada cópia desvia alguns cents da frequência do oscilador.
        // Cópia que passaria de Nyquist (RF4) fica muda; as outras continuam.
        const auto& unisonLayout = unisonLayouts[i];
        bool anyCopyPlayable = false;

        for (int k = 0; k < unisonLayout.count; ++k)
        {
            const double copyHz = hz * std::pow (2.0, unisonLayout.detuneCents[k] / 1200.0);
            const bool playable = TuningEngine::isPlayable (copyHz, sampleRate);

            oscillators[i][k].setFrequency (copyHz, sampleRate);
            if (updatePartials)
                partialBanks[i][static_cast<size_t> (k)].setFrequency (copyHz, alignedRatios[i], sampleRate);
            copyAudible[i][k] = playable;
            anyCopyPlayable = anyCopyPlayable || playable;
        }

        // RF6 + RF4: oscilador transposto para fora da faixa tocável fica mudo.
        // Volume = valor do knob (suavizado em 20 ms) + parte da matriz (interpolada em 32 amostras).
        const bool audible = osc.enabled && anyCopyPlayable;
        oscLevels[i].setTargetValue (audible ? osc.level : 0.0f);
        oscLevelMods[i].setTargetValue (audible ? oscLevel - osc.level : 0.0f);
    }

    // Sub (RF28): segue a nota tocada (glide, bend, afinação e o Pitch global da matriz), não
    // os Steps/Octave/Fine do Osc 1. Abaixo de 20 Hz (RF4) fica mudo.
    const auto& sub = parameters.sub;
    const double subHz = pitchTuning().noteToHz (note, bend, globalPitchSteps) * std::exp2 (sub.octave);
    subOscillator.setFrequency (subHz, sampleRate);
    const bool subAudible = sub.enabled && TuningEngine::isPlayable (subHz, sampleRate);
    const float subModulated = modulated (Dest::subLevel, sub.level * 100.0f) / 100.0f;
    subLevel.setTargetValue (subAudible ? sub.level : 0.0f);
    subLevelMod.setTargetValue (subAudible ? subModulated - sub.level : 0.0f);
}

void MatizaVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    const int numChannels = output.getNumChannels();

    modWheelSmoothed.setTargetValue (globalMod.modWheel);
    for (size_t m = 0; m < macroSmoothed.size(); ++m)
        macroSmoothed[m].setTargetValue (parameters.macros[m]);
    aftertouchSmoothed.setTargetValue (globalMod.channelPressure);

    // LFOs: quanto cada um anda por amostra e, no modo Free, a posição global do bloco
    // (mais as amostras antes de startSample, porque o bloco pode chegar em pedaços).
    const double sampleRate = getSampleRate();
    std::array<double, ParamIDs::numLfos> lfoIncrements {};

    for (size_t k = 0; k < lfos.size(); ++k)
    {
        const auto& lfoParams = parameters.lfos[k];
        lfoIncrements[k] = sampleRate > 0.0 ? lfoParams.rateHz / sampleRate : 0.0;

        if (lfoParams.retrigger)
        {
            lfos[k].setSeed (noteSeeds[k]);
        }
        else
        {
            const auto& position = globalMod.lfoPositions[k];
            lfos[k].setPosition (position.phase, position.cycle);
            lfos[k].advance (startSample * lfoIncrements[k]);
            lfos[k].setSeed (k + 1); // mesma semente em todas as vozes: mesmo Sample & Hold
        }
    }

    for (int i = 0; i < numSamples; ++i)
    {
        modWheelSmoothed.getNextValue();
        for (auto& macro : macroSmoothed)
            macro.getNextValue();
        aftertouchSmoothed.getNextValue();
        modEnvValue = modEnv.getNextSample();

        // Matriz recalculada a cada 32 amostras (~0,7 ms a 48 kHz): rápido o bastante para
        // soar contínuo e barato o bastante para 8 vozes.
        // Durante o glide a altura muda a cada amostra.
        const bool gliding = glide.isGliding();
        if (gliding)
            glide.next();

        if (--samplesUntilModUpdate <= 0)
        {
            // Blend e Width andam um intervalo inteiro de uma vez; o volume e o pan das cópias
            // mudam em passos de 32 amostras (~0,7 ms), pequenos demais para estalar.
            for (size_t o = 0; o < blendSmoothed.size(); ++o)
            {
                blendSmoothed[o].skip (modUpdateInterval);
                widthSmoothed[o].skip (modUpdateInterval);
            }

            updateModulation(); // inclui updateUnisonLayouts e updateFrequencies

            if (hybrid)
                for (size_t o = 0; o < partialBanks.size(); ++o)
                    for (int k = 0; k < unisonLayouts[o].count; ++k)
                        partialBanks[o][static_cast<size_t> (k)].renormalise();
            samplesUntilModUpdate = modUpdateInterval;
        }
        else if (gliding)
        {
            updateFrequencies (false);
        }

        if (cutoffSmoothed.isSmoothing() || cutoffModRatio.isSmoothing())
            setFilterCutoff (clampCutoff (cutoffSmoothed.getNextValue() * cutoffModRatio.getNextValue()));

        for (size_t k = 0; k < lfos.size(); ++k)
            lfos[k].advance (lfoIncrements[k] * lfoRateRatios[k]); // RF27: rate modulado

        // RF24: o que passa pelo filtro (wet) e o que vai direto ao envelope (dry).
        float wetLeft = 0.0f, wetRight = 0.0f, dryLeft = 0.0f, dryRight = 0.0f;

        for (size_t o = 0; o < oscillators.size(); ++o)
        {
            const float oscLevel = juce::jmax (0.0f, oscLevels[o].getNextValue() + oscLevelMods[o].getNextValue());

            // RF22: lido antes do "continue", para a rampa andar mesmo com o oscilador mudo.
            const float fundamentalCut = fundamentalCuts[o].getNextValue();
            const float filterSend     = filterSends[o].getNextValue(); // RF24, idem

            // Oscilador mudo e parado em 0: não gasta CPU calculando a onda.
            if (oscLevel <= 0.0f)
                continue;

            const auto& unisonLayout = unisonLayouts[o];
            float left = 0.0f, right = 0.0f;

            for (int k = 0; k < unisonLayout.count; ++k)
            {
                if (! copyAudible[o][k])
                    continue;

                // Sem a fundamental (RF22): o wavetable a subtrai; no motor híbrido (RF21) ela
                // toca no banco de senoides, que baixa o volume da senoide 1.
                float copySample = oscillators[o][k].nextSample (fundamentalCut);
                if (hybrid)
                {
                    auto& bank = partialBanks[o][static_cast<size_t> (k)];
                    bank.setFundamentalGain (1.0f - fundamentalCut);
                    copySample += bank.nextSample();
                }
                left  += copySample * unisonLayout.gainLeft[k];
                right += copySample * unisonLayout.gainRight[k];
            }

            left  *= oscLevel;
            right *= oscLevel;
            wetLeft  += left * filterSend;
            wetRight += right * filterSend;
            dryLeft  += left - left * filterSend;
            dryRight += right - right * filterSend;
        }

        // Sub (RF28): mono, no centro (como um oscilador sem unison).
        {
            const float subGain = juce::jmax (0.0f, subLevel.getNextValue() + subLevelMod.getNextValue());
            const float send    = subFilterSend.getNextValue();
            if (subGain > 0.0f)
            {
                const float s = subOscillator.nextSample() * subGain;
                wetLeft  += s * send;
                wetRight += s * send;
                dryLeft  += s - s * send;
                dryRight += s - s * send;
            }
        }

        // Ruído (RF28). Com o volume em 0 os geradores param (não gastam CPU).
        {
            const float noiseGain = juce::jmax (0.0f, noiseLevel.getNextValue() + noiseLevelMod.getNextValue());
            const float color     = juce::jlimit (0.0f, 1.0f, noiseColor.getNextValue() + noiseColorMod.getNextValue());
            const float send      = noiseFilterSend.getNextValue();
            if (noiseGain > 0.0f)
            {
                const float left  = noiseLeft.next (color) * noiseGain;
                const float right = parameters.noise.stereo ? noiseRight.next (color) * noiseGain : left;
                wetLeft  += left * send;
                wetRight += right * send;
                dryLeft  += left - left * send;
                dryRight += right - right * send;
            }
        }

        // Drive (RF29): satura só o que entra no filtro. Recalcula a curva só quando o valor
        // muda (rampa do knob ou modulação), porque setDrive calcula uma tanh.
        const float driveNow = juce::jlimit (0.0f, 1.0f, driveSmoothed.getNextValue() + driveMod.getNextValue());
        if (driveNow != currentDrive)
        {
            currentDrive = driveNow;
            drive.setDrive (driveNow);
        }
        wetLeft  = drive.process (0, wetLeft);
        wetRight = drive.process (1, wetRight);

        const float filteredLeft  = processFilter (0, wetLeft) + dryLeft;
        const float filteredRight = processFilter (1, wetRight) + dryRight;
        if (filterFadeLeft > 0)
            --filterFadeLeft;
        lastEnvelopeLevel = adsr.getNextSample();
        const float gain  = lastEnvelopeLevel * level * volumeModRatio.getNextValue(); // RF27
        ++samplesInStage;

        // Somar, não sobrescrever: as outras vozes escrevem no mesmo buffer.
        if (numChannels == 1)
        {
            output.addSample (0, startSample + i, 0.5f * (filteredLeft + filteredRight) * gain);
        }
        else
        {
            output.addSample (0, startSample + i, filteredLeft * gain);
            output.addSample (1, startSample + i, filteredRight * gain);
        }

        if (! adsr.isActive())
        {
            clearCurrentNote(); // fim do release: a voz fica livre para outra nota
            break;
        }
    }
}
