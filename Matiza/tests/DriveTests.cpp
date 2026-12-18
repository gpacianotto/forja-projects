// Testes do Drive do filtro (RF29): saturação tanh com ADAA.
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "Drive.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
    // Saída depois de um sinal constante assentar (com a entrada parada, o ADAA vira a tanh).
    float steady (Drive& drive, float x)
    {
        float y = 0.0f;
        for (int n = 0; n < 4; ++n)
            y = drive.process (0, x);
        return y;
    }

    // Amplitude do bin `bin` de uma janela de N amostras (DFT de um ponto só).
    double binMagnitude (const std::vector<float>& x, int bin)
    {
        const auto n = static_cast<int> (x.size());
        std::complex<double> sum;
        for (int i = 0; i < n; ++i)
        {
            const double angle = -2.0 * std::numbers::pi * static_cast<double> ((static_cast<long long> (bin) * i) % n) / n;
            sum += static_cast<double> (x[static_cast<std::size_t> (i)]) * std::polar (1.0, angle);
        }
        return 2.0 * std::abs (sum) / n;
    }
}

TEST_CASE ("Drive: em 0 % o sinal passa intacto")
{
    Drive drive;
    drive.setDrive (0.0f);
    CHECK_FALSE (drive.isActive());
    for (const float x : { 0.0f, 0.3f, -0.9f, 1.7f, -12.0f })
        CHECK (drive.process (0, x) == x);
}

TEST_CASE ("Drive: o pico sai no mesmo nivel e o sinal fraco sobe")
{
    for (const float amount : { 0.1f, 0.5f, 1.0f })
    {
        Drive drive;
        drive.setDrive (amount);
        CHECK_THAT (steady (drive, 1.0f), WithinAbs (1.0, 1.0e-5));
        CHECK_THAT (steady (drive, -1.0f), WithinAbs (-1.0, 1.0e-5));
    }

    Drive drive;
    drive.setDrive (1.0f);
    const double expected = Drive::maxGain * 0.01 / std::tanh (static_cast<double> (Drive::maxGain)); // ~+14 dB
    CHECK_THAT (steady (drive, 0.01f), WithinRel (expected, 0.01));
    CHECK (steady (drive, 30.0f) < 1.01f); // satura: não passa muito do pico
}

TEST_CASE ("Drive: log cosh nao estoura e bate com a formula direta")
{
    for (const double u : { 0.0, 0.5, -2.0, 10.0 })
        CHECK_THAT (Drive::logCosh (u), WithinAbs (std::log (std::cosh (u)), 1.0e-9));
    CHECK (std::isfinite (Drive::logCosh (1000.0)));
}

TEST_CASE ("Drive: ADAA reduz o aliasing de uma nota aguda")
{
    // Seno de ~7 kHz a 48 kHz, com 597 ciclos numa janela de 4096 amostras (bins exatos).
    // O 5º harmônico (~35 kHz) passa de Nyquist e volta espelhado no bin 4096 − 5 × 597 = 1111.
    constexpr int n = 4096, cycles = 597, aliasBin = n - 5 * cycles;
    std::vector<float> input (n);
    for (int i = 0; i < n; ++i)
        input[static_cast<std::size_t> (i)] = 0.8f * static_cast<float> (std::sin (2.0 * std::numbers::pi * cycles * i / n));

    Drive drive;
    drive.setDrive (1.0f);
    std::vector<float> adaa (n), naive (n);
    for (int pass = 0; pass < 2; ++pass) // 1ª volta só assenta o estado (sinal periódico na janela)
        for (int i = 0; i < n; ++i)
            adaa[static_cast<std::size_t> (i)] = drive.process (0, input[static_cast<std::size_t> (i)]);
    const float makeup = 1.0f / std::tanh (Drive::maxGain);
    for (int i = 0; i < n; ++i)
        naive[static_cast<std::size_t> (i)] = std::tanh (Drive::maxGain * input[static_cast<std::size_t> (i)]) * makeup;

    const double aliasAdaa  = binMagnitude (adaa, aliasBin);
    const double aliasNaive = binMagnitude (naive, aliasBin);
    CHECK (aliasAdaa < 0.5 * aliasNaive); // pelo menos 6 dB a menos
}

TEST_CASE ("Drive: canais independentes e reset")
{
    Drive drive;
    drive.setDrive (0.7f);
    steady (drive, 1.0f); // canal 0 cheio
    CHECK_THAT (drive.process (1, 0.0f), WithinAbs (0.0, 1.0e-6));
    drive.reset();
    CHECK_THAT (drive.process (0, 0.0f), WithinAbs (0.0, 1.0e-6));
}

TEST_CASE ("Drive: ganho mostrado no grafico do filtro")
{
    CHECK (Drive::smallSignalGainDb (0.0) == 0.0);
    const double full = 20.0 * std::log10 (Drive::maxGain / std::tanh (static_cast<double> (Drive::maxGain)));
    CHECK_THAT (Drive::smallSignalGainDb (1.0), WithinAbs (full, 1.0e-9)); // ~ +14 dB
    CHECK (Drive::smallSignalGainDb (0.3) > Drive::smallSignalGainDb (0.1)); // sobe com o knob
    CHECK (Drive::smallSignalGainDb (0.6) < Drive::smallSignalGainDb (0.9));
}
