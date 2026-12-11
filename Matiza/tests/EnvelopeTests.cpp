// Testes do envelope próprio da voz (RF27).
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "Envelope.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinAbs;

namespace
{
    constexpr double sampleRate = 48000.0;

    // Cópia das contas do juce::ADSR (JUCE 8), para provar que o envelope soa igual ao da v0.18
    // quando os parâmetros não mudam no meio da nota.
    struct JuceReferenceAdsr
    {
        enum class State { idle, attack, decay, sustain, release };
        Envelope::Parameters p;
        State state = State::idle;
        float v = 0.0f, aRate = 0.0f, dRate = 0.0f, rRate = 0.0f;

        explicit JuceReferenceAdsr (Envelope::Parameters params) : p (params)
        {
            auto rate = [] (float d, float t) { return t > 0.0f ? (float) (d / (t * sampleRate)) : -1.0f; };
            aRate = rate (1.0f, p.attack);
            dRate = rate (1.0f - p.sustain, p.decay);
            rRate = rate (p.sustain, p.release);
        }

        void next() { state = state == State::attack ? (dRate > 0.0f ? State::decay : State::sustain)
                            : state == State::decay ? State::sustain : State::idle;
                      if (state == State::idle) v = 0.0f; }

        void noteOn()
        {
            if (aRate > 0.0f) state = State::attack;
            else if (dRate > 0.0f) { v = 1.0f; state = State::decay; }
            else { v = p.sustain; state = State::sustain; }
        }

        void noteOff()
        {
            if (state == State::idle) return;
            if (p.release > 0.0f) { rRate = (float) (v / (p.release * sampleRate)); state = State::release; }
            else { v = 0.0f; state = State::idle; }
        }

        float sample()
        {
            switch (state)
            {
                case State::idle: return 0.0f;
                case State::attack: v += aRate; if (v >= 1.0f) { v = 1.0f; next(); } break;
                case State::decay: v -= dRate; if (v <= p.sustain) { v = p.sustain; next(); } break;
                case State::sustain: v = p.sustain; break;
                case State::release: v -= rRate; if (v <= 0.0f) next(); break;
            }
            return v;
        }
    };

    Envelope makeEnvelope (Envelope::Parameters p)
    {
        Envelope env;
        env.setSampleRate (sampleRate);
        env.setParameters (p);
        return env;
    }
}

TEST_CASE ("Envelope: igual bit a bit ao juce::ADSR com parametros fixos")
{
    for (const auto p : { Envelope::Parameters { 0.005f, 0.2f, 0.8f, 0.3f },
                          Envelope::Parameters { 0.5f, 1.0f, 0.0f, 2.0f },
                          Envelope::Parameters { 0.0f, 0.0f, 0.5f, 0.1f } })
    {
        Envelope env = makeEnvelope (p);
        JuceReferenceAdsr reference (p);

        env.noteOn();
        reference.noteOn();
        for (int n = 0; n < 30000; ++n)
            REQUIRE (env.getNextSample() == reference.sample());

        env.noteOff();
        reference.noteOff();
        for (int n = 0; n < 150000; ++n)
            REQUIRE (env.getNextSample() == reference.sample());

        CHECK_FALSE (env.isActive());
    }
}

TEST_CASE ("Envelope: mudar parametros no release nao corta a nota (bug do juce::ADSR)")
{
    // Sustain 0 e release longo: no juce::ADSR, chamar setParameters no release fazia a
    // velocidade virar 0/release e a nota parava de uma vez.
    Envelope env = makeEnvelope ({ 0.001f, 0.05f, 0.0f, 1.0f });
    env.noteOn();
    for (int n = 0; n < 1000; ++n) // attack terminado, no meio do decay
        env.getNextSample();

    const float levelAtRelease = env.getValue();
    REQUIRE (levelAtRelease > 0.1f);
    env.noteOff();

    float previous = env.getNextSample();
    for (int n = 0; n < 4800; ++n) // 100 ms, mudando o release a cada 32 amostras
    {
        if (n % 32 == 0)
            env.setParameters ({ 0.001f, 0.05f, 0.0f, 1.0f + 0.1f * static_cast<float> (n % 3) });

        const float value = env.getNextSample();
        REQUIRE (value <= previous);              // nunca sobe
        REQUIRE (previous - value < 0.001f);      // nem cai de uma vez
        previous = value;
    }
    CHECK (env.isActive());
}

TEST_CASE ("Envelope: release mais longo no meio deixa a queda mais lenta")
{
    Envelope a = makeEnvelope ({ 0.001f, 0.01f, 0.8f, 0.5f });
    Envelope b = makeEnvelope ({ 0.001f, 0.01f, 0.8f, 0.5f });
    for (auto* env : { &a, &b })
    {
        env->noteOn();
        for (int n = 0; n < 2000; ++n) env->getNextSample();
        env->noteOff();
        for (int n = 0; n < 2400; ++n) env->getNextSample(); // 50 ms de release
    }

    b.setParameters ({ 0.001f, 0.01f, 0.8f, 2.0f }); // modulação alonga o release
    for (int n = 0; n < 2400; ++n) { a.getNextSample(); b.getNextSample(); }
    CHECK (b.getValue() > a.getValue());

    // E termina: o release de 2 s a partir de 0,8 acaba em menos de 2 s.
    for (int n = 0; n < static_cast<int> (2.0 * sampleRate); ++n) b.getNextSample();
    CHECK_FALSE (b.isActive());
}

TEST_CASE ("Envelope: attack mais curto no meio acelera a subida, sem salto")
{
    Envelope env = makeEnvelope ({ 1.0f, 0.1f, 0.5f, 0.1f });
    env.noteOn();
    for (int n = 0; n < 4800; ++n) env.getNextSample(); // 100 ms de um attack de 1 s
    const float before = env.getValue();
    CHECK_THAT (before, WithinAbs (0.1, 0.001));

    env.setParameters ({ 0.1f, 0.1f, 0.5f, 0.1f });
    const float after = env.getNextSample();
    CHECK (after > before);
    CHECK (after - before < 0.001f); // um passo de um attack de 100 ms
}
