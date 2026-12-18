// Benchmark do RF29: custo do filtro (state variable × Ladder) e do Drive (ADAA) no pior caso
// do Matiza: 8 vozes estéreo, 1 s de áudio a 48 kHz. Mostra a fração de tempo real usada.
#include "Drive.h"
#include "MultiFilter.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <vector>

constexpr double sampleRate = 48000.0;
constexpr int numVoices = 8, seconds = 4;
constexpr int numSamples = static_cast<int> (sampleRate) * seconds;

volatile float sink = 0.0f; // impede o compilador de apagar as contas

template <typename Process>
double measure (const char* name, Process process)
{
    const auto start = std::chrono::steady_clock::now();
    float acc = 0.0f;
    for (int n = 0; n < numSamples; ++n)
    {
        const float x = 0.8f * static_cast<float> (std::sin (2.0 * std::numbers::pi * 110.0 * n / sampleRate));
        for (int v = 0; v < numVoices; ++v)
            acc += process (v, x + 0.001f * v);
    }
    sink = acc;
    const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    const double percent = 100.0 * elapsed / seconds;
    std::printf ("%-34s %6.2f %% de um núcleo (8 vozes estéreo)\n", name, percent);
    return percent;
}

int main()
{
    std::array<MultiFilter::Chain, numVoices> filters;
    std::array<Drive, numVoices> drives;

    auto setup = [&] (MultiFilter::Type type, MultiFilter::Slope slope)
    {
        for (auto& f : filters)
        {
            f.setConfig (type, slope);
            f.setCutoffAndResonance (1200.0f, sampleRate, 4.0);
            f.reset();
        }
    };

    setup (MultiFilter::Type::lowpass, MultiFilter::Slope::db24);
    measure ("Low-pass 24 dB (state variable)", [&] (int v, float x)
             { return filters[v].process (0, x) + filters[v].process (1, x); });

    setup (MultiFilter::Type::ladder, MultiFilter::Slope::db12);
    measure ("Ladder", [&] (int v, float x)
             { return filters[v].process (0, x) + filters[v].process (1, x); });

    for (auto& d : drives)
        d.setDrive (0.6f);
    measure ("Drive 60 % (ADAA)", [&] (int v, float x)
             { return drives[v].process (0, x) + drives[v].process (1, x); });

    measure ("Drive 60 % + Ladder", [&] (int v, float x)
             { return filters[v].process (0, drives[v].process (0, x)) + filters[v].process (1, drives[v].process (1, x)); });
}
