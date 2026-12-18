// Testes do gerador de ruído (RF28): branco, rosa, knob Color e sementes (estéreo).
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "NoiseSource.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
    constexpr int numSamples = 200000;

    std::vector<float> render (std::uint64_t seed, float color)
    {
        NoiseSource noise;
        noise.seed (seed);
        std::vector<float> x (numSamples);
        for (auto& sample : x)
            sample = noise.next (color);
        return x;
    }

    double rms (const std::vector<float>& x)
    {
        double sum = 0.0;
        for (const float v : x)
            sum += static_cast<double> (v) * v;
        return std::sqrt (sum / static_cast<double> (x.size()));
    }

    // Quanto o sinal muda de uma amostra para a próxima, em relação ao volume dele. Ruído
    // brilhante muda muito (branco: raiz de 2 ≈ 1,41); ruído escuro muda devagar.
    double brightness (const std::vector<float>& x)
    {
        double diff = 0.0;
        for (std::size_t n = 1; n < x.size(); ++n)
            diff += static_cast<double> (x[n] - x[n - 1]) * (x[n] - x[n - 1]);
        return std::sqrt (diff / static_cast<double> (x.size() - 1)) / rms (x);
    }
}

TEST_CASE ("Ruido: branco fica entre -1 e 1, com media zero e RMS de um sorteio uniforme")
{
    NoiseSource noise;
    noise.seed (42);
    double sum = 0.0, squares = 0.0;
    for (int n = 0; n < numSamples; ++n)
    {
        const float v = noise.nextWhite();
        REQUIRE (v >= -1.0f);
        REQUIRE (v < 1.0f);
        sum += v;
        squares += static_cast<double> (v) * v;
    }
    CHECK_THAT (sum / numSamples, WithinAbs (0.0, 0.01));
    CHECK_THAT (std::sqrt (squares / numSamples), WithinRel (1.0 / std::sqrt (3.0), 0.01)); // 0,577
}

TEST_CASE ("Ruido: Color 100 % e exatamente o branco")
{
    NoiseSource coloured, white;
    coloured.seed (7);
    white.seed (7);
    for (int n = 0; n < 1000; ++n)
        CHECK (coloured.next (1.0f) == white.nextWhite());
}

TEST_CASE ("Ruido: rosa tem o mesmo volume medio do branco e soa mais escuro")
{
    const auto white = render (3, 1.0f);
    const auto pink  = render (3, 0.0f);
    const auto mixed = render (3, 0.5f);

    CHECK_THAT (rms (pink),  WithinRel (rms (white), 0.05));
    CHECK_THAT (rms (mixed), WithinRel (rms (white), 0.25)); // a mistura não some nem dobra

    CHECK_THAT (brightness (white), WithinRel (std::sqrt (2.0), 0.02));
    CHECK (brightness (pink) < 0.5 * brightness (white));
    CHECK (brightness (mixed) < brightness (white));
    CHECK (brightness (mixed) > brightness (pink));
}

TEST_CASE ("Ruido: mesma semente repete o ruido, sementes diferentes dao ruidos independentes")
{
    const auto a = render (11, 1.0f);
    const auto b = render (11, 1.0f);
    const auto c = render (12, 1.0f);
    CHECK (a == b);

    // Correlação perto de zero: no estéreo, esquerda e direita soam independentes (largo).
    double ac = 0.0;
    for (std::size_t n = 0; n < a.size(); ++n)
        ac += static_cast<double> (a[n]) * c[n];
    CHECK_THAT (ac / (rms (a) * rms (c) * static_cast<double> (a.size())), WithinAbs (0.0, 0.02));
}

TEST_CASE ("Ruido: semente zero nao trava o gerador")
{
    NoiseSource noise;
    noise.seed (0);
    double squares = 0.0;
    for (int n = 0; n < 1000; ++n)
        squares += static_cast<double> (noise.nextWhite()) * noise.nextWhite();
    CHECK (squares != 0.0);
}
