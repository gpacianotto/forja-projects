// Testes do filtro da voz (RF24): tipos, inclinações e curva do gráfico.
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "GraphMath.h"
#include "MultiFilter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>

using Catch::Matchers::WithinAbs;
using MultiFilter::Chain;
using MultiFilter::Slope;
using MultiFilter::Type;

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr double pi = 3.14159265358979323846;

    Chain makeFilter (Type type, Slope slope, float cutoffHz, double q)
    {
        Chain filter;
        filter.setConfig (type, slope);
        filter.setCutoffAndResonance (cutoffHz, sampleRate, q);
        return filter;
    }

    // Ganho em dB de um seno de freqHz passando pelo filtro, depois de o filtro assentar.
    double measuredGainDb (Chain filter, double freqHz)
    {
        const int settle = 48000, measure = 48000; // 1 s para assentar, 1 s medindo
        double inEnergy = 0.0, outEnergy = 0.0;

        for (int n = 0; n < settle + measure; ++n)
        {
            const float x = static_cast<float> (std::sin (2.0 * pi * freqHz * n / sampleRate));
            const float y = filter.process (0, x);
            if (n >= settle)
            {
                inEnergy  += static_cast<double> (x) * x;
                outEnergy += static_cast<double> (y) * y;
            }
        }
        return 10.0 * std::log10 (outEnergy / inEnergy);
    }

    // Cópia das contas do juce::dsp::StateVariableTPTFilter (passa-baixa), para provar que o
    // Low-pass 12 dB soa igual ao filtro da v0.15.
    struct JuceReferenceLowpass
    {
        float g, R2, h, s1 = 0.0f, s2 = 0.0f;

        JuceReferenceLowpass (float cutoff, float resonance)
        {
            g  = static_cast<float> (std::tan (pi * cutoff / sampleRate));
            R2 = static_cast<float> (1.0 / resonance);
            h  = static_cast<float> (1.0 / (1.0 + R2 * g + g * g));
        }

        float process (float x)
        {
            const float yHP = h * (x - s1 * (g + R2) - s2);
            const float yBP = yHP * g + s1;
            s1 = yHP * g + yBP;
            const float yLP = yBP * g + s2;
            s2 = yBP * g + yLP;
            return yLP;
        }
    };
}

// ----------------------------------------------------------------------------- som

TEST_CASE ("MultiFilter: Low-pass 12 dB igual bit a bit ao filtro do JUCE da v0.15")
{
    const float cutoff = 1234.5f, reso = 0.7f;
    Chain filter = makeFilter (Type::lowpass, Slope::db12, cutoff, reso);
    JuceReferenceLowpass reference (cutoff, reso);

    for (int n = 0; n < 2000; ++n)
    {
        // Serra simples como entrada.
        const float x = static_cast<float> ((n % 100) / 50.0 - 1.0);
        REQUIRE (filter.process (0, x) == reference.process (x));
    }
}

TEST_CASE ("MultiFilter: o padrao (sem setConfig) e Low-pass 12 dB")
{
    Chain filter;
    CHECK (filter.getType() == Type::lowpass);
    CHECK (filter.getSlope() == Slope::db12);
}

TEST_CASE ("MultiFilter: ganho medido segue a curva do grafico nos 4 tipos e 2 inclinacoes")
{
    // Frequências bem abaixo de Nyquist, onde o filtro digital e o modelo analógico coincidem.
    const std::array<double, 4> freqs { 125.0, 500.0, 1000.0, 2000.0 };
    const float cutoff = 1000.0f;
    const double q = 2.0;

    // Os 4 tipos do RF24 (o Ladder satura com seno cheio: tem teste próprio, com sinal fraco).
    for (int t = 0; t < static_cast<int> (Type::ladder); ++t)
        for (int s = 0; s < MultiFilter::numSlopes; ++s)
            for (const double f : freqs)
            {
                const auto type  = static_cast<Type> (t);
                const auto slope = static_cast<Slope> (s);
                const double expected = GraphMath::filterMagnitudeDb (type, slope, f, cutoff, q);
                if (expected < -40.0)
                    continue; // fundo do Notch: mede-se no teste próprio

                INFO ("tipo " << t << ", inclinacao " << s << ", " << f << " Hz");
                CHECK_THAT (measuredGainDb (makeFilter (type, slope, cutoff, q), f), WithinAbs (expected, 0.5));
            }
}

TEST_CASE ("MultiFilter: High-pass tira o grave e deixa o agudo")
{
    CHECK (measuredGainDb (makeFilter (Type::highpass, Slope::db12, 1000.0f, 0.7071), 100.0) < -35.0);
    CHECK (measuredGainDb (makeFilter (Type::highpass, Slope::db24, 1000.0f, 0.7071), 100.0) < -70.0);
    CHECK_THAT (measuredGainDb (makeFilter (Type::highpass, Slope::db12, 1000.0f, 0.7071), 8000.0), WithinAbs (0.0, 0.3));
}

TEST_CASE ("MultiFilter: High-pass zera um sinal constante (DC)")
{
    Chain filter = makeFilter (Type::highpass, Slope::db24, 200.0f, 0.7071);
    float y = 1.0f;
    for (int n = 0; n < 48000; ++n)
        y = filter.process (1, 1.0f);
    CHECK (std::abs (y) < 1.0e-4f);
}

TEST_CASE ("MultiFilter: Band-pass tem pico de 0 dB no cutoff, com qualquer ressonancia")
{
    for (const double q : { 0.7071, 2.0, 8.0 })
    {
        CHECK_THAT (measuredGainDb (makeFilter (Type::bandpass, Slope::db12, 1000.0f, q), 1000.0), WithinAbs (0.0, 0.2));
        // Com mais ressonância a banda estreita: uma oitava acima cai mais.
    }
    CHECK (measuredGainDb (makeFilter (Type::bandpass, Slope::db12, 1000.0f, 8.0), 2000.0)
           < measuredGainDb (makeFilter (Type::bandpass, Slope::db12, 1000.0f, 0.7071), 2000.0) - 10.0);
}

TEST_CASE ("MultiFilter: Notch apaga o cutoff e deixa o resto")
{
    CHECK (measuredGainDb (makeFilter (Type::notch, Slope::db12, 1000.0f, 0.7071), 1000.0) < -40.0);
    CHECK_THAT (measuredGainDb (makeFilter (Type::notch, Slope::db12, 1000.0f, 0.7071), 100.0), WithinAbs (0.0, 0.2));
    CHECK_THAT (measuredGainDb (makeFilter (Type::notch, Slope::db12, 1000.0f, 0.7071), 10000.0), WithinAbs (0.0, 0.3));
}

TEST_CASE ("MultiFilter: 24 dB corta o dobro do 12 dB longe do cutoff")
{
    const double db12 = measuredGainDb (makeFilter (Type::lowpass, Slope::db12, 500.0f, 0.7071), 4000.0);
    const double db24 = measuredGainDb (makeFilter (Type::lowpass, Slope::db24, 500.0f, 0.7071), 4000.0);
    CHECK_THAT (db24 / db12, WithinAbs (2.0, 0.15));
}

TEST_CASE ("MultiFilter: trocar para 24 dB comeca o 2o estagio do zero e continua estavel")
{
    Chain filter = makeFilter (Type::lowpass, Slope::db12, 800.0f, 5.0);
    for (int n = 0; n < 1000; ++n)
        filter.process (0, (n % 50) < 25 ? 1.0f : -1.0f);

    // Troca no meio do som, com a ressonância alta: nada de valores absurdos.
    filter.setConfig (Type::bandpass, Slope::db24);
    for (int n = 0; n < 48000; ++n)
    {
        const float y = filter.process (0, (n % 50) < 25 ? 1.0f : -1.0f);
        REQUIRE (std::isfinite (y));
        REQUIRE (std::abs (y) < 10.0f);
    }
}

TEST_CASE ("MultiFilter: canais esquerdo e direito sao independentes")
{
    Chain filter = makeFilter (Type::lowpass, Slope::db24, 1000.0f, 0.7071);
    for (int n = 0; n < 100; ++n)
        filter.process (0, 1.0f);
    CHECK (filter.process (1, 0.0f) == 0.0f);
}

// ----------------------------------------------------------------------------- gráfico

TEST_CASE ("Grafico do filtro: Low-pass 12 dB igual a curva antiga")
{
    for (const double f : { 50.0, 800.0, 1000.0, 3000.0, 15000.0 })
        CHECK_THAT (GraphMath::filterMagnitudeDb (Type::lowpass, Slope::db12, f, 1000.0, 3.0),
                    WithinAbs (GraphMath::lowpassMagnitudeDb (f, 1000.0, 3.0), 1.0e-9));
}

TEST_CASE ("Grafico do filtro: High-pass e o espelho do Low-pass em volta do cutoff")
{
    // HP(f) = LP(fc²/f): o mesmo desenho virado na escala log.
    for (const double f : { 100.0, 500.0, 2000.0 })
        CHECK_THAT (GraphMath::filterMagnitudeDb (Type::highpass, Slope::db24, f, 1000.0, 2.0),
                    WithinAbs (GraphMath::filterMagnitudeDb (Type::lowpass, Slope::db24, 1.0e6 / f, 1000.0, 2.0), 1.0e-9));
}

TEST_CASE ("Grafico do filtro: 24 dB cai cerca de 24 dB por oitava")
{
    const double at8x  = GraphMath::filterMagnitudeDb (Type::lowpass, Slope::db24, 8000.0, 1000.0, 0.7071);
    const double at16x = GraphMath::filterMagnitudeDb (Type::lowpass, Slope::db24, 16000.0, 1000.0, 0.7071);
    CHECK_THAT (at8x - at16x, WithinAbs (24.0, 0.2));
}

TEST_CASE ("Grafico do filtro: no 24 dB a ressonancia nao soma dois picos")
{
    // Pico do 24 dB = pico do 2º estágio (Q) × 1º estágio sem pico (-3 dB no cutoff).
    const double peak24 = GraphMath::filterMagnitudeDb (Type::lowpass, Slope::db24, 1000.0, 1000.0, 10.0);
    CHECK_THAT (peak24, WithinAbs (20.0 - 3.01, 0.05));
}

// ----------------------------------------------------------------------------- Ladder (RF29)

namespace
{
    // Como measuredGainDb, mas com um seno fraco: o Ladder tem uma tanh na entrada, e só com
    // sinal fraco ele se comporta como o modelo linear do gráfico.
    double measuredLadderGainDb (Chain filter, double freqHz, float amplitude = 0.001f)
    {
        const int settle = 48000, measure = 48000;
        double inEnergy = 0.0, outEnergy = 0.0;
        for (int n = 0; n < settle + measure; ++n)
        {
            const float x = amplitude * static_cast<float> (std::sin (2.0 * pi * freqHz * n / sampleRate));
            const float y = filter.process (0, x);
            if (n >= settle)
            {
                inEnergy  += static_cast<double> (x) * x;
                outEnergy += static_cast<double> (y) * y;
            }
        }
        return 10.0 * std::log10 (outEnergy / inEnergy);
    }
}

TEST_CASE ("Ladder: e o 5o tipo, no fim da lista")
{
    CHECK (static_cast<int> (Type::ladder) == 4);
    CHECK (MultiFilter::numTypes == 5);
    CHECK (MultiFilter::ladderFeedback (0.1) == 0.0);
    CHECK_THAT (MultiFilter::ladderFeedback (10.0), WithinAbs (MultiFilter::ladderMaxFeedback, 1.0e-12));
}

TEST_CASE ("Ladder: ganho medido segue a curva do grafico")
{
    for (const double q : { 0.1, 0.7071, 3.0 })
        for (const double f : { 100.0, 700.0, 1000.0, 2000.0 })
        {
            const double expected = GraphMath::filterMagnitudeDb (Type::ladder, Slope::db12, f, 1000.0, q);
            CHECK_THAT (measuredLadderGainDb (makeFilter (Type::ladder, Slope::db12, 1000.0f, q), f), WithinAbs (expected, 0.5));
        }
}

TEST_CASE ("Ladder: sempre 24 dB por oitava, a inclinacao nao muda nada")
{
    const double at8x  = GraphMath::filterMagnitudeDb (Type::ladder, Slope::db12, 4000.0, 500.0, 0.1);
    const double at16x = GraphMath::filterMagnitudeDb (Type::ladder, Slope::db12, 8000.0, 500.0, 0.1);
    CHECK_THAT (at8x - at16x, WithinAbs (24.0, 0.3));

    const double db12 = measuredLadderGainDb (makeFilter (Type::ladder, Slope::db12, 500.0f, 2.0), 3000.0);
    const double db24 = measuredLadderGainDb (makeFilter (Type::ladder, Slope::db24, 500.0f, 2.0), 3000.0);
    CHECK (db12 == db24);
}

TEST_CASE ("Ladder: ressonancia alta engole o grave e cria um pico no cutoff")
{
    const double bassLow  = measuredLadderGainDb (makeFilter (Type::ladder, Slope::db12, 1000.0f, 0.1), 50.0);
    const double bassHigh = measuredLadderGainDb (makeFilter (Type::ladder, Slope::db12, 1000.0f, 5.0), 50.0);
    CHECK (bassHigh < bassLow - 2.0);

    const double peak = measuredLadderGainDb (makeFilter (Type::ladder, Slope::db12, 1000.0f, 5.0), 1000.0);
    CHECK (peak > bassHigh + 6.0);
}

TEST_CASE ("Ladder: no maximo auto-oscila, sem explodir")
{
    Chain filter = makeFilter (Type::ladder, Slope::db12, 1000.0f, 10.0);
    filter.process (0, 0.5f); // um "toque" e depois silêncio
    double lateEnergy = 0.0;
    for (int n = 0; n < 96000; ++n)
    {
        const float y = filter.process (0, 0.0f);
        REQUIRE (std::isfinite (y));
        REQUIRE (std::abs (y) < 2.0f);
        if (n >= 48000)
            lateEnergy += static_cast<double> (y) * y;
    }
    CHECK (std::sqrt (lateEnergy / 48000.0) > 0.05); // ainda soando depois de 1 s
}

TEST_CASE ("Ladder: sinal muito forte satura sem explodir")
{
    Chain filter = makeFilter (Type::ladder, Slope::db12, 300.0f, 8.0);
    for (int n = 0; n < 48000; ++n)
    {
        const float y = filter.process (1, (n % 80) < 40 ? 20.0f : -20.0f);
        REQUIRE (std::isfinite (y));
        REQUIRE (std::abs (y) < 4.0f);
    }
}
