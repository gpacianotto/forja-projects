#pragma once

#include "ModMatrix.h"
#include "Parameters.h"

// Qual parâmetro cada destino da matriz move (RF27). C++ puro: testável sozinho.
//
// A modulação soma na posição normalizada do knob (0 a 1), então a voz precisa da faixa do
// parâmetro de cada destino; o processador lê as faixas por este mapa. Os destinos de altura
// (Pitch e Osc N Pitch) não têm parâmetro: andam em passos da EDO (pitchStepsAtFull).
namespace ModTargets
{
    using ModMatrix::Dest;

    inline const char* paramID (Dest dest)
    {
        switch (dest)
        {
            case Dest::cutoff:        return ParamIDs::cutoff;
            case Dest::resonance:     return ParamIDs::reso;
            case Dest::volume:        return ParamIDs::gain;
            case Dest::align:         return ParamIDs::harmonicAlign;
            case Dest::ampAttack:     return ParamIDs::attack;
            case Dest::ampDecay:      return ParamIDs::decay;
            case Dest::ampRelease:    return ParamIDs::release;
            case Dest::modEnvAttack:  return ParamIDs::modEnvAttack;
            case Dest::modEnvDecay:   return ParamIDs::modEnvDecay;
            case Dest::modEnvRelease: return ParamIDs::modEnvRelease;
            case Dest::subLevel:      return ParamIDs::subLevel;   // RF28
            case Dest::noiseLevel:    return ParamIDs::noiseLevel;
            case Dest::noiseColor:    return ParamIDs::noiseColor;
            case Dest::filterDrive:   return ParamIDs::filterDrive; // RF29
            default:                  break;
        }

        for (std::size_t i = 0; i < ParamIDs::numOscillators; ++i)
        {
            if (dest == ModMatrix::oscLevelDest (i))  return ParamIDs::oscLevel[i];
            if (dest == ModMatrix::oscFineDest (i))   return ParamIDs::oscFine[i];
            if (dest == ModMatrix::oscDetuneDest (i)) return ParamIDs::oscDetune[i];
            if (dest == ModMatrix::oscBlendDest (i))  return ParamIDs::oscBlend[i];
            if (dest == ModMatrix::oscWidthDest (i))  return ParamIDs::oscWidth[i];
        }

        for (std::size_t k = 0; k < ParamIDs::numLfos; ++k)
            if (dest == ModMatrix::lfoRateDest (k))
                return ParamIDs::lfoRate[k];

        return nullptr; // None, Pitch, Osc N Pitch e vagas reservadas
    }

    inline bool isPitch (Dest dest)
    {
        if (dest == Dest::pitch)
            return true;
        for (std::size_t i = 0; i < ParamIDs::numOscillators; ++i)
            if (dest == ModMatrix::oscPitchDest (i))
                return true;
        return false;
    }
}
