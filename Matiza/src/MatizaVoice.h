#pragma once

#include <array>
#include <cstdint>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "AlignedSpectrum.h"
#include "Drive.h"
#include "Envelope.h"
#include "Glide.h"
#include "GraphMath.h"
#include "Lfo.h"
#include "ModMatrix.h"
#include "MultiFilter.h"
#include "NoiseSource.h"
#include "Oscillator.h"
#include "PartialBank.h"
#include "Parameters.h"
#include "TuningEngine.h"
#include "Unison.h"

static_assert (ParamIDs::numMacros == ModMatrix::numMacros, "um parâmetro por fonte Macro (RF26)");

// Configuração de um oscilador (RF6).
struct OscillatorParameters
{
    bool     enabled   = false;
    Waveform waveform  = Waveform::saw;
    float    level     = 1.0f;  // 0..1
    int      octave    = 0;
    int      steps     = 0;     // passos da EDO
    float    fineCents = 0.0f;

    // Unison (RF12)
    int   unison      = 1;
    float detuneCents = 25.0f;
    float blend       = 0.5f; // 0..1
    float width       = 1.0f; // 0..1

    // Botão No Fund (RF22)
    bool removeFundamental = false;

    // Passa pelo filtro (RF24, botões 1 2 3 do grupo Filter). false = vai direto ao envelope.
    bool filtered = true;

    // A fundamental sai de verdade? Com Sine a onda é só a fundamental: o botão não vale
    // (senão o oscilador ficaria mudo).
    bool cutsFundamental() const noexcept { return removeFundamental && waveform != Waveform::sine; }
};

// Sub-oscilador (RF28): segue a nota tocada, uma a três oitavas abaixo, sem unison.
struct SubParameters
{
    bool     enabled  = false;
    Waveform waveform = Waveform::sine; // Sine, Triangle ou Square
    int      octave   = -1;             // -3..-1
    float    level    = 1.0f;           // 0..1
    bool     filtered = false;          // botão S do filtro (padrão: fora, grave limpo)
};

// Ruído (RF28).
struct NoiseParameters
{
    bool  enabled  = false;
    float level    = 0.5f; // 0..1
    float color    = 1.0f; // 0 = rosa, 1 = branco
    bool  stereo   = true; // false = o mesmo ruído nos dois lados
    bool  filtered = true; // botão N do filtro
};

// Configuração de um LFO (RF11). rateHz já vem calculado pelo processador (Hz livre ou
// convertido do tempo do host quando há Sync).
struct LfoParameters
{
    LfoShape shape     = LfoShape::sine;
    double   rateHz    = 2.0;
    float    knobHz    = 2.0f; // valor do knob Rate (RF27: a matriz modula em volta dele)
    bool     retrigger = true; // false = Free (fase comum a todas as vozes)
};

// Valores dos parâmetros que as vozes usam. O processador preenche uma vez por bloco
// e repassa a todas as vozes (struct simples, copiada sem alocar).
struct VoiceParameters
{
    std::array<OscillatorParameters, ParamIDs::numOscillators> oscillators {};
    SubParameters   sub {};   // RF28
    NoiseParameters noise {}; // RF28
    Envelope::Parameters adsr    { 0.005f, 0.2f, 0.8f, 0.3f }; // em segundos
    Envelope::Parameters modEnv  { 0.005f, 0.3f, 0.0f, 0.3f }; // envelope de modulação (RF10)
    float volumeDb     = -12.0f; // knob Volume: a voz só aplica a parte da matriz (RF27)
    float cutoffHz     = 8000.0f;
    float resonance    = 0.7f;
    MultiFilter::Type  filterType  = MultiFilter::Type::lowpass; // RF24
    MultiFilter::Slope filterSlope = MultiFilter::Slope::db12;   // RF24
    float filterDrive = 0.0f; // RF29, 0..1 (0 = sinal intacto)
    float glideSeconds = 0.0f;
    float harmonicAlign = 0.0f; // RF21, 0..1 (0 = harmônicos naturais)
    std::array<float, ParamIDs::numMacros> macros {}; // RF26, 0..1
    ModMatrix::Slots modSlots {};
    std::array<LfoParameters, ParamIDs::numLfos> lfos {};

    // Formas desenhadas (RF15), lidas pelo processador no começo do bloco. Válidas até o
    // próximo bloco.
    std::array<const float*, ParamIDs::numOscillators> oscCustomTables {};
    std::array<const float*, ParamIDs::numOscillators> oscCustomResidual {}; // RF21: sem os 24 primeiros harmônicos
    std::array<const AlignedSpectrum::Recipe*, ParamIDs::numOscillators> oscCustomRecipes {}; // RF21
    std::array<const float*, ParamIDs::numLfos> lfoCustomTables {};
};

// Faixa do parâmetro de cada destino da matriz (RF27, ver ModTargets.h). A matriz soma em
// valores normalizados (0 a 1), como a posição do knob; estas faixas convertem de/para a
// unidade do parâmetro (Hz, Q, ms, %...). O processador preenche uma vez no construtor; as
// vozes só leem.
struct ModRanges
{
    std::array<juce::NormalisableRange<float>, ModMatrix::numDests> ranges {};

    const juce::NormalisableRange<float>& of (ModMatrix::Dest dest) const noexcept { return ranges[ModMatrix::index (dest)]; }
};

// Fontes de modulação globais (não dependem da nota). Escritas pelo MatizaSynthesiser ao
// receber MIDI e lidas pelas vozes, as duas coisas na thread de áudio.
struct GlobalModState
{
    float modWheel        = 0.0f; // CC 1, 0..1
    float channelPressure = 0.0f; // aftertouch de canal, 0..1

    // Posição dos LFOs no modo Free no início do bloco atual (escrita pelo processador).
    struct LfoPosition
    {
        double phase = 0.0;
        std::int64_t cycle = 0;
    };
    std::array<LfoPosition, ParamIDs::numLfos> lfoPositions {};
};

// Uma voz do synth: 3 osciladores (cada um com até 8 cópias de unison, RF12) somados em estéreo
// -> filtro (RF24: tipo, inclinação e quais osciladores passam por ele) -> envelope de amplitude (ADSR), com a matriz de modulação (RF10)
// recalculada a cada 32 amostras.
class MatizaVoice final : public juce::SynthesiserVoice
{
public:
    // A voz só lê estas referências; o dono é o PluginProcessor, que vive mais que ela.
    MatizaVoice (const TuningEngine& tuningEngine, const GlobalModState& globalModState, const ModRanges& modRanges)
        : tuning (tuningEngine), globalMod (globalModState), ranges (modRanges)
    {
        // Receitas das formas prontas (RF21), calculadas uma vez, fora da thread de áudio.
        for (int w = 0; w < numBuiltinWaveforms; ++w)
            builtinRecipes[static_cast<size_t> (w)] = AlignedSpectrum::builtinRecipe (static_cast<Waveform> (w));
    }

    // Chamado em prepareToPlay, fora da thread de áudio (o filtro aloca memória aqui).
    void prepare (double sampleRate, int maxBlockSize);

    // Chamado a cada bloco, na thread de áudio. Não aloca.
    void setParameters (const VoiceParameters& params);

    // Modo Mono (RF7): o MatizaSynthesiser avisa, logo antes de trocar a nota desta voz, que é
    // uma troca de nota e não uma nota nova. Assim a voz ignora o "corte" que o
    // juce::Synthesiser faz antes de cada nota e desliza (glide) em vez de recomeçar do zero.
    // retriggerEnvelope = false é o legato: o envelope segue sem redisparar.
    void prepareMonoHandoff (bool retriggerEnvelope) noexcept
    {
        monoHandoffPending = true;
        monoRetrigger      = retriggerEnvelope;
    }

    // Onde os envelopes desta voz estão, para o ponto dos gráficos (RF9 e RF10).
    struct EnvelopeSnapshot
    {
        GraphMath::EnvelopeStage stage = GraphMath::EnvelopeStage::idle;
        double secondsInStage = 0.0;
        float  level    = 0.0f; // envelope de volume, 0..1
        float  modLevel = 0.0f; // envelope de modulação, 0..1
    };
    EnvelopeSnapshot getEnvelopeSnapshot() const noexcept;

    // Deslocamento atual de cada destino da matriz nesta voz (RF20, modulação animada).
    const ModMatrix::DestOffsets& getModOffsets() const noexcept { return modOffsets; }

    // Fase atual de um LFO desta voz (para o ponto do editor no modo Retrigger, RF15).
    double getLfoPhase (std::size_t lfo) const noexcept { return lfos[lfo].getPhase(); }

    // Altura que esta voz está tocando, para o gráfico dos steps (RF16).
    struct PitchSnapshot
    {
        bool   held = false;          // nota segurada (tocando e ainda não solta)
        int    midiNote = 0;          // nota tocada (no Mono, a nota de destino do glide)
        double centsFromBase = 0.0;   // altura atual em cents a partir da Base Freq, com glide e pitch bend
    };
    PitchSnapshot getPitchSnapshot() const noexcept;

    bool canPlaySound (juce::SynthesiserSound*) override;
    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newPitchWheelValue) override;
    void controllerMoved (int, int) override {} // mod wheel é global (GlobalModState)
    void aftertouchChanged (int newAftertouchValue) override; // aftertouch polifônico, só desta nota
    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;

private:
    void updateModulation();
    void restartLfos();
    // includePartials = false: só os wavetables (usado a cada amostra do glide; o banco de
    // senoides, mais caro de reajustar, acompanha a cada 32 amostras).
    void updateFrequencies (bool includePartials = true);
    void setHybrid (bool on);
    void updateAlignedRatios (size_t osc);
    const AlignedSpectrum::Recipe& recipeFor (size_t osc) const noexcept;
    void updateUnisonLayouts();
    float clampCutoff (float hz) const;
    void setFilterCutoff (float hz);
    void updateFilterCoefficients();
    float processFilter (int channel, float input) noexcept;
    static void setEnvelopeParameters (Envelope& envelope, const Envelope::Parameters& newParams);

    // Valor do parâmetro do destino com a matriz aplicada (na posição normalizada do knob).
    // Sem modulação devolve exatamente o valor do knob.
    float modulated (ModMatrix::Dest dest, float knobValue) const noexcept;

    const TuningEngine& tuning;
    const GlobalModState& globalMod;
    const ModRanges& ranges;
    VoiceParameters parameters;

    // Cópia da afinação tirada no note-on: se edo/baseHz mudarem com a nota presa, ela não
    // muda (RF3), nem quando o pitch bend recalcula a frequência.
    TuningEngine noteTuning;

    // Afinação que vale agora para esta voz. Interna: a cópia do note-on (RF3, nota presa
    // mantém a altura). Master do MTS-ESP ativo: a afinação ao vivo, atualizada a cada bloco
    // (RF18, nota presa acompanha o master). Se o master sai com a nota presa, ela volta à
    // cópia do note-on (a altura que tinha ao começar) e as notas seguintes usam a interna.
    const TuningEngine& pitchTuning() const noexcept { return tuning.followsMaster() ? tuning : noteTuning; }

    double bend = 0.0; // -1..+1
    int currentMidiNote = 60; // para o Key Track

    // Altura atual em notas MIDI/passos (fracionária durante o glide).
    Glide glide;

    // Cópias de unison de cada oscilador (RF12): oscillators[o][k] = cópia k do oscilador o.
    // Todas existem desde o início (sem alocação); só as primeiras `count` tocam.
    std::array<std::array<Oscillator, Unison::maxVoices>, ParamIDs::numOscillators> oscillators;
    std::array<Unison::Layout, ParamIDs::numOscillators> unisonLayouts {};

    // Harmônicos alinhados (RF21). Com o Align acima de 0, cada cópia toca o wavetable "do resto"
    // mais um banco de 24 senoides nas posições alinhadas (motor híbrido). Com o Align em 0 a
    // nota começa só no wavetable completo, como antes do RF21. Ligado durante a nota, fica
    // ligado até ela acabar: desligar no meio trocaria a onda de uma vez e estalaria.
    bool hybrid = false;
    std::array<std::array<PartialBank, Unison::maxVoices>, ParamIDs::numOscillators> partialBanks;
    std::array<AlignedSpectrum::Ratios, ParamIDs::numOscillators> alignedRatios {};
    std::array<AlignedSpectrum::Recipe, numBuiltinWaveforms> builtinRecipes {};

    // O que as razões alinhadas de cada oscilador usaram: se nada mudou, não refaz a conta.
    struct AlignKey
    {
        int refStep = 0;            // nota + steps do oscilador
        float amount = -1.0f;       // Align (-1 = ainda não calculado)
        std::uint64_t revision = 0; // TuningEngine::getRevision
        bool master = false;        // afinação do master ou interna
        bool operator== (const AlignKey&) const = default;
    };
    std::array<AlignKey, ParamIDs::numOscillators> alignKeys {};

    // Cópia fora da faixa tocável (RF4) fica muda; as outras do mesmo oscilador continuam.
    std::array<std::array<bool, Unison::maxVoices>, ParamIDs::numOscillators> copyAudible {};

    // Blend e Width suavizados (20 ms): girar o knob muda o volume e o pan das cópias sem estalar.
    std::array<juce::SmoothedValue<float>, ParamIDs::numOscillators> blendSmoothed, widthSmoothed;

    // Volume de cada oscilador, suavizado (20 ms): ligar, desligar ou girar o knob não estala.
    // O alvo é 0 quando o oscilador está desligado ou fora da faixa tocável (RF4).
    std::array<juce::SmoothedValue<float>, ParamIDs::numOscillators> oscLevels;

    // Quanto da fundamental sai de cada oscilador (RF22): 0 = onda inteira, 1 = sem a
    // fundamental. Anda em 20 ms ao ligar ou desligar o botão com a nota soando, sem estalar.
    std::array<juce::SmoothedValue<float>, ParamIDs::numOscillators> fundamentalCuts;

    // Filtro (RF24). Ao trocar tipo ou inclinação com a nota soando, `fadingFilter` guarda a
    // configuração anterior (com o estado) e a saída passa de um para o outro em 20 ms,
    // sem estalo.
    MultiFilter::Chain filter, fadingFilter;
    int filterFadeLength = 960;   // amostras em 20 ms (calculado em prepare)
    int filterFadeLeft   = 0;     // > 0 durante o crossfade
    double filterSampleRate = 44100.0;
    float filterCutoffHz   = 8000.0f; // valores que estão no filtro agora
    float filterResonance  = 0.7f;

    // Drive antes do filtro (RF29): knob suavizado em 20 ms + parte da matriz (32 amostras).
    Drive drive;
    juce::SmoothedValue<float> driveSmoothed, driveMod;
    float currentDrive = 0.0f; // valor que está no Drive agora

    // Parte de cada oscilador que passa pelo filtro (RF24): 1 = filtrado, 0 = direto.
    // Anda em 20 ms ao ligar ou desligar o botão, sem estalo.
    std::array<juce::SmoothedValue<float>, ParamIDs::numOscillators> filterSends;
    // Sub-oscilador (RF28): o mesmo motor de wavetable dos osciladores, uma cópia só.
    // Volume = knob (20 ms) + matriz (32 amostras), como os osciladores; filterSend como o RF24.
    Oscillator subOscillator;
    juce::SmoothedValue<float> subLevel, subLevelMod, subFilterSend;

    // Ruído (RF28): um gerador por lado (estéreo). Mono usa só o da esquerda nos dois lados.
    NoiseSource noiseLeft, noiseRight;
    juce::SmoothedValue<float> noiseLevel, noiseLevelMod, noiseFilterSend;
    juce::SmoothedValue<float> noiseColor, noiseColorMod; // 0..1 (knob) e parte da matriz

    // Envelope próprio (RF27), com as contas do juce::ADSR e tempos moduláveis.
    Envelope adsr;
    Envelope modEnv; // envelope de modulação: não toca som, só alimenta a matriz

    // RF27: Align com a matriz aplicada (0..1); a voz usa este no lugar de parameters.harmonicAlign.
    float modulatedAlign = 0.0f;

    // RF27: parte da matriz no volume da voz (razão de ganho, 1 = sem modulação), interpolada
    // entre recálculos (32 amostras), como o volume dos osciladores.
    juce::SmoothedValue<float> volumeModRatio;

    // RF27: quanto a matriz acelera cada LFO (1 = rate do knob). Só no modo Retrigger.
    std::array<double, ParamIDs::numLfos> lfoRateRatios { 1.0, 1.0, 1.0 };

    // Suaviza o cutoff (20 ms) para não estalar ao girar o knob, automatizar ou modular.
    // Multiplicativo: anda em proporção (oitavas), como o ouvido percebe frequência.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSmoothed;

    // Parte da matriz no cutoff e no volume dos osciladores, interpolada só entre um recálculo
    // e o próximo (32 amostras). Separada da suavização de 20 ms dos knobs para que um LFO
    // rápido não seja "abafado" (RF11).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffModRatio; // multiplica o cutoff
    std::array<juce::SmoothedValue<float>, ParamIDs::numOscillators> oscLevelMods;        // soma ao volume

    // LFOs desta voz. No modo Free, a fase é copiada da posição global a cada bloco.
    std::array<Lfo, ParamIDs::numLfos> lfos;
    std::array<std::uint64_t, ParamIDs::numLfos> noteSeeds {}; // Sample & Hold no modo Retrigger
    juce::Random random; // sorteia as sementes a cada nota (não aloca)

    // Matriz de modulação: fontes suavizadas (MIDI chega em degraus de 1/127) e
    // deslocamento atual de cada destino.
    juce::SmoothedValue<float> modWheelSmoothed, aftertouchSmoothed;
    std::array<juce::SmoothedValue<float>, ParamIDs::numMacros> macroSmoothed; // RF26
    float polyAftertouch = 0.0f;
    float modEnvValue    = 0.0f;
    ModMatrix::DestOffsets modOffsets {};
    static constexpr int modUpdateInterval = 32; // amostras entre recálculos da matriz
    int samplesUntilModUpdate = 0;

    float level = 0.0f; // volume da nota (vem da velocity)

    // Contagem para o gráfico: amostras desde o note-on (ou desde o note-off, se released).
    int   samplesInStage = 0;
    bool  released = false;
    float lastEnvelopeLevel = 0.0f;

    bool monoHandoffPending = false;
    bool monoRetrigger      = true;
};
