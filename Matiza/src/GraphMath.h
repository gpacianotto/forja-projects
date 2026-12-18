#pragma once

#include <algorithm>
#include <cmath>
#include <complex>

#include "MultiFilter.h"

// Matemática dos gráficos da interface (RF9). C++ puro, sem JUCE: testável sozinha.
namespace GraphMath
{
    // Ganho (em dB) do filtro passa-baixa de 2 polos na frequência freqHz.
    //
    // O StateVariableTPTFilter do JUCE imita o filtro analógico
    //     H(s) = 1 / (s² + s/Q + 1),   com s = j·f/fc
    // em que Q é o parâmetro "resonance". O módulo fica
    //     |H| = 1 / sqrt((1 - x²)² + (x/Q)²),   x = f/fc
    // Abaixo do cutoff ≈ 0 dB; no cutoff = 20·log10(Q); acima cai 12 dB por oitava.
    // (Perto de Nyquist o filtro digital se afasta um pouco disso, mas o desenho serve.)
    inline double lowpassMagnitudeDb (double freqHz, double cutoffHz, double q)
    {
        const double x = freqHz / std::max (1.0, cutoffHz);
        const double qSafe = std::max (0.01, q);
        const double a = 1.0 - x * x;
        const double b = x / qSafe;
        const double magnitude = 1.0 / std::sqrt (a * a + b * b);
        return 20.0 * std::log10 (std::max (1.0e-9, magnitude));
    }

    // Ganho (em dB) de qualquer tipo e inclinação do filtro do RF24, pelo mesmo modelo
    // analógico acima. Um estágio, com s = j·x:
    //     LP = 1 / D,   HP = s² / D,   BP = (s/Q) / D,   Notch = (s² + 1) / D,
    //     D  = s² + s/Q + 1
    // (BP e Notch normalizados, como em MultiFilter). No 24 dB multiplica dois estágios:
    // o 1º com Q = 1/√2 e o 2º com a ressonância.
    inline double filterMagnitudeDb (MultiFilter::Type type, MultiFilter::Slope slope,
                                     double freqHz, double cutoffHz, double q)
    {
        using Complex = std::complex<double>; // número complexo (como um par re/im com contas)
        const Complex s (0.0, freqHz / std::max (1.0, cutoffHz));

        // Ladder (RF29), modelo linear (sem a tanh): 4 polos iguais com realimentação k,
        //     H = c · P⁴ / (1 + k · P⁴),   P = 1 / (1 + s),   c = ganho de entrada.
        if (type == MultiFilter::Type::ladder)
        {
            const double k = MultiFilter::ladderFeedback (q);
            const Complex p4 = std::pow (1.0 / (1.0 + s), 4);
            const Complex response = MultiFilter::ladderInputGain (k) * p4 / (1.0 + k * p4);
            return 20.0 * std::log10 (std::max (1.0e-9, std::abs (response)));
        }

        auto stage = [&] (double stageQ)
        {
            const double qSafe = std::max (0.01, stageQ);
            const Complex d = s * s + s / qSafe + 1.0;
            switch (type)
            {
                case MultiFilter::Type::highpass: return (s * s) / d;
                case MultiFilter::Type::bandpass: return (s / qSafe) / d;
                case MultiFilter::Type::notch:    return (s * s + 1.0) / d;
                case MultiFilter::Type::lowpass:
                default:                          return 1.0 / d;
            }
        };

        const Complex response = slope == MultiFilter::Slope::db24 ? stage (MultiFilter::flatQ) * stage (q)
                                                                   : stage (q);
        return 20.0 * std::log10 (std::max (1.0e-9, std::abs (response)));
    }

    // Onde cada fase do ADSR termina no eixo horizontal do desenho, de 0 a 1
    // (o release termina sempre em 1).
    struct EnvelopeLayout
    {
        double attackEnd  = 0.0;
        double decayEnd   = 0.0;
        double sustainEnd = 0.0;
    };

    // Fração da largura reservada para o sustain, que não tem duração (dura enquanto a tecla
    // estiver pressionada).
    inline constexpr double sustainWidth = 0.2;

    // Larguras proporcionais à raiz quadrada dos tempos: com escala linear, um attack de 5 ms
    // sumiria ao lado de um release de 10 s.
    inline EnvelopeLayout layoutEnvelope (double attackSec, double decaySec, double releaseSec)
    {
        const double wa = std::sqrt (std::max (0.0, attackSec));
        const double wd = std::sqrt (std::max (0.0, decaySec));
        const double wr = std::sqrt (std::max (0.0, releaseSec));
        const double total = wa + wd + wr;

        // Tudo zero: divide igualmente para o desenho não degenerar.
        const double timed = 1.0 - sustainWidth;
        const double fa = total > 0.0 ? wa / total : 1.0 / 3.0;
        const double fd = total > 0.0 ? wd / total : 1.0 / 3.0;

        EnvelopeLayout layout;
        layout.attackEnd  = fa * timed;
        layout.decayEnd   = (fa + fd) * timed;
        layout.sustainEnd = layout.decayEnd + sustainWidth;
        return layout;
    }

    // Em que fase está o envelope da nota mostrada na interface.
    enum class EnvelopeStage
    {
        idle = 0, // nenhuma nota tocando: sem ponto no gráfico
        held,     // tecla pressionada: attack, decay ou sustain, conforme o tempo
        released  // tecla solta: release
    };

    // Posição horizontal (0 a 1) do ponto que mostra onde o envelope está.
    // secondsInStage conta desde o note-on (held) ou desde o note-off (released).
    inline double envelopePlayheadX (const EnvelopeLayout& layout, EnvelopeStage stage, double secondsInStage,
                                     double attackSec, double decaySec, double releaseSec)
    {
        auto progress = [] (double t, double duration)
        {
            return duration > 0.0 ? std::clamp (t / duration, 0.0, 1.0) : 1.0;
        };

        switch (stage)
        {
            case EnvelopeStage::idle:
                return 0.0;

            case EnvelopeStage::held:
                if (secondsInStage < attackSec)
                    return layout.attackEnd * progress (secondsInStage, attackSec);

                if (secondsInStage < attackSec + decaySec)
                    return layout.attackEnd
                         + (layout.decayEnd - layout.attackEnd) * progress (secondsInStage - attackSec, decaySec);

                return layout.decayEnd; // sustain: o ponto fica no começo do patamar

            case EnvelopeStage::released:
                return layout.sustainEnd + (1.0 - layout.sustainEnd) * progress (secondsInStage, releaseSec);
        }

        return 0.0;
    }
}
