#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

// Matriz de modulação (RF10). C++ puro, sem JUCE: testável sozinha e segura na thread de áudio
// (só arrays de tamanho fixo, nada de alocação).
//
// Cada slot liga uma FONTE (ex.: velocity) a um DESTINO (ex.: cutoff) com uma QUANTIDADE
// (-1 a +1). A cada bloco, cada voz calcula quanto cada destino deve se deslocar:
//     deslocamento[destino] = soma de (valor da fonte × quantidade) dos slots daquele destino
namespace ModMatrix
{
    inline constexpr std::size_t numSlots = 32; // RF27 (eram 8)

    // ATENÇÃO: a ordem é o valor salvo nos sets do Ableton. Nunca reordenar nem remover.
    // Fontes novas ocupam as vagas reservadas ou entram no FIM da lista: como a fonte de um
    // slot não é automatizável, o set guarda só o índice, e acrescentar no fim não muda
    // nenhum índice antigo (os macros do RF26 entraram assim).
    enum class Source
    {
        none = 0,
        velocity,
        modWheel,
        aftertouch,
        keyTrack,
        modEnv,
        lfo1,
        lfo2,
        lfo3,
        reserved1,
        reserved2,
        macro1, // RF26
        macro2,
        macro3,
        macro4,
        count // número de opções (não é uma fonte)
    };

    inline constexpr std::size_t numMacros = 4;

    // Mesma regra: ordem fixa para sempre. Destinos novos ocupam as vagas reservadas ou entram
    // no FIM (o destino de um slot não é automatizável: o set guarda só o índice).
    enum class Dest
    {
        none = 0,
        cutoff,
        resonance,
        pitch,      // todos os osciladores
        osc1Level, osc1Pitch, osc1Fine,
        osc2Level, osc2Pitch, osc2Fine,
        osc3Level, osc3Pitch, osc3Fine,
        reserved1, reserved2, reserved3, reserved4,
        // RF27: qualquer knob de som como destino.
        osc1Detune, osc1Blend, osc1Width,
        osc2Detune, osc2Blend, osc2Width,
        osc3Detune, osc3Blend, osc3Width,
        align,      // harmônicos alinhados (RF21)
        volume,     // volume da voz (knob Volume)
        lfo1Rate, lfo2Rate, lfo3Rate,
        ampAttack, ampDecay, ampRelease,
        modEnvAttack, modEnvDecay, modEnvRelease,
        // RF28: sub e ruído.
        subLevel, noiseLevel, noiseColor,
        // RF29: drive do filtro.
        filterDrive,
        count
    };

    inline constexpr std::size_t numSources = static_cast<std::size_t> (Source::count);
    inline constexpr std::size_t numDests   = static_cast<std::size_t> (Dest::count);

    // Nomes mostrados no host e na interface (mesma ordem dos enums).
    inline constexpr std::array<const char*, numSources> sourceNames {
        "None", "Velocity", "Mod Wheel", "Aftertouch", "Key Track", "Mod Env",
        "LFO 1", "LFO 2", "LFO 3", "Reserved 1", "Reserved 2",
        "Macro 1", "Macro 2", "Macro 3", "Macro 4"
    };

    inline constexpr std::array<const char*, numDests> destNames {
        "None", "Cutoff", "Resonance", "Pitch",
        "Osc 1 Level", "Osc 1 Pitch", "Osc 1 Fine",
        "Osc 2 Level", "Osc 2 Pitch", "Osc 2 Fine",
        "Osc 3 Level", "Osc 3 Pitch", "Osc 3 Fine",
        "Reserved 1", "Reserved 2", "Reserved 3", "Reserved 4",
        "Osc 1 Detune", "Osc 1 Blend", "Osc 1 Width",
        "Osc 2 Detune", "Osc 2 Blend", "Osc 2 Width",
        "Osc 3 Detune", "Osc 3 Blend", "Osc 3 Width",
        "Align", "Volume",
        "LFO 1 Rate", "LFO 2 Rate", "LFO 3 Rate",
        "Amp Attack", "Amp Decay", "Amp Release",
        "Mod Env Attack", "Mod Env Decay", "Mod Env Release",
        "Sub Level", "Noise Level", "Noise Color",
        "Drive"
    };

    // Fontes que a interface mostra, na ordem dos menus e das cores (as reservadas ficam
    // escondidas). None não entra.
    inline constexpr std::array<Source, 12> usableSources {
        Source::velocity, Source::modWheel, Source::aftertouch, Source::keyTrack, Source::modEnv,
        Source::lfo1, Source::lfo2, Source::lfo3,
        Source::macro1, Source::macro2, Source::macro3, Source::macro4 };

    constexpr bool isUsable (Source source)
    {
        for (const auto usable : usableSources)
            if (usable == source)
                return true;
        return false;
    }

    // Posição da fonte em usableSources (índice da cor), ou -1.
    constexpr int usableIndex (Source source)
    {
        for (std::size_t i = 0; i < usableSources.size(); ++i)
            if (usableSources[i] == source)
                return static_cast<int> (i);
        return -1;
    }

    // Fonte do macro m (0..3).
    constexpr Source macroSource (std::size_t m) { return static_cast<Source> (static_cast<int> (Source::macro1) + static_cast<int> (m)); }

    // Destinos que a interface mostra, na ordem do menu (agrupados; os reservados ficam
    // escondidos). None não entra.
    inline constexpr std::array<Dest, 36> usableDests {
        Dest::cutoff, Dest::resonance, Dest::filterDrive, Dest::pitch, Dest::volume, Dest::align,
        Dest::osc1Level, Dest::osc1Pitch, Dest::osc1Fine, Dest::osc1Detune, Dest::osc1Blend, Dest::osc1Width,
        Dest::osc2Level, Dest::osc2Pitch, Dest::osc2Fine, Dest::osc2Detune, Dest::osc2Blend, Dest::osc2Width,
        Dest::osc3Level, Dest::osc3Pitch, Dest::osc3Fine, Dest::osc3Detune, Dest::osc3Blend, Dest::osc3Width,
        Dest::subLevel, Dest::noiseLevel, Dest::noiseColor, // RF28
        Dest::lfo1Rate, Dest::lfo2Rate, Dest::lfo3Rate,
        Dest::ampAttack, Dest::ampDecay, Dest::ampRelease,
        Dest::modEnvAttack, Dest::modEnvDecay, Dest::modEnvRelease };

    constexpr bool isReserved (Dest dest)
    {
        return dest == Dest::reserved1 || dest == Dest::reserved2 || dest == Dest::reserved3 || dest == Dest::reserved4;
    }

    // No destino Pitch (e no Pitch de cada oscilador), quantidade 100 % = 24 passos da EDO.
    inline constexpr double pitchStepsAtFull = 24.0;

    // Destinos de cada oscilador (oscIndex 0..2).
    constexpr Dest oscLevelDest (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Level) + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest oscPitchDest (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Pitch) + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest oscFineDest  (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Fine)  + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest oscDetuneDest (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Detune) + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest oscBlendDest  (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Blend)  + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest oscWidthDest  (std::size_t oscIndex) { return static_cast<Dest> (static_cast<int> (Dest::osc1Width)  + 3 * static_cast<int> (oscIndex)); }
    constexpr Dest lfoRateDest   (std::size_t lfoIndex) { return static_cast<Dest> (static_cast<int> (Dest::lfo1Rate)   + static_cast<int> (lfoIndex)); }

    // Fontes bipolares vão de -1 a +1 (oscilam em volta do valor do knob);
    // as unipolares vão de 0 a 1 (só empurram para um lado).
    constexpr bool isBipolar (Source source)
    {
        return source == Source::keyTrack
            || source == Source::lfo1 || source == Source::lfo2 || source == Source::lfo3;
    }

    // Key Track: posição da tecla MIDI, -1 na nota 0 e +1 na nota 127.
    constexpr float keyTrack (int midiNote)
    {
        return (static_cast<float> (std::clamp (midiNote, 0, 127)) - 63.5f) / 63.5f;
    }

    struct Slot
    {
        Source source = Source::none;
        Dest   dest   = Dest::none;
        float  amount = 0.0f; // -1..+1 (o parâmetro vai de -100 a +100 %)

        constexpr bool isActive() const { return source != Source::none && dest != Dest::none && amount != 0.0f; }
    };

    using Slots        = std::array<Slot, numSlots>;
    using SourceValues = std::array<float, numSources>; // valor atual de cada fonte
    using DestOffsets  = std::array<float, numDests>;   // deslocamento de cada destino

    constexpr std::size_t index (Source s) { return static_cast<std::size_t> (s); }
    constexpr std::size_t index (Dest d)   { return static_cast<std::size_t> (d); }

    // Soma a contribuição de todos os slots ativos. Vários slots no mesmo destino se somam.
    inline void computeOffsets (const Slots& slots, const SourceValues& sources, DestOffsets& offsets)
    {
        offsets.fill (0.0f);

        for (const auto& slot : slots)
            if (slot.isActive())
                offsets[index (slot.dest)] += sources[index (slot.source)] * slot.amount;
    }

    // Aplica um deslocamento a um valor normalizado (0 a 1), sem sair da faixa.
    constexpr float applyNormalized (float baseNormalized, float offset)
    {
        return std::clamp (baseNormalized + offset, 0.0f, 1.0f);
    }
}
