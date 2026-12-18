#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// Filtro da voz (RF24): Low-pass, High-pass, Band-pass e Notch, com 12 ou 24 dB/oitava.
// C++ puro, sem JUCE: testável sozinho.
//
// Cada estágio é um filtro "state variable" TPT (topology-preserving transform) de 2 polos,
// com as mesmas contas do juce::dsp::StateVariableTPTFilter que a voz usava até a v0.15
// (por isso o Low-pass 12 dB soa igual a antes). A vantagem do state variable: a mesma conta
// devolve as três saídas (passa-baixa, passa-banda e passa-alta) de uma vez, e o Notch sai
// delas de graça.
namespace MultiFilter
{
    // Listas fechadas: a ordem é o valor salvo no set (nunca reordenar).
    // Ladder (RF29) no fim: os outros tipos mantêm o índice.
    enum class Type  { lowpass = 0, highpass, bandpass, notch, ladder };
    enum class Slope { db12 = 0, db24 };

    inline constexpr int numTypes  = 5;
    inline constexpr int numSlopes = 2;

    // Q do 1º estágio no 24 dB: 1/√2, a resposta mais plana possível sem pico (Butterworth).
    // A ressonância do knob fica só no 2º estágio, para os dois picos não se somarem.
    inline constexpr double flatQ = 0.70710678118654752;

    inline constexpr int maxChannels = 2; // a voz é estéreo (RF12)

    // Um estágio de 2 polos, estéreo.
    class Stage
    {
    public:
        // g = tan(π·fc/fs) é a frequência "pré-distorcida" do TPT; vem pronta da Chain, que
        // calcula a tangente uma vez só para os dois estágios.
        // As conversões seguem as do JUCE (mesmos arredondamentos em float/double).
        void setCoefficients (float gIn, double q) noexcept
        {
            g  = gIn;
            r2 = static_cast<float> (1.0 / q);
            h  = static_cast<float> (1.0 / (1.0 + r2 * g + g * g));
        }

        void reset() noexcept
        {
            s1.fill (0.0f);
            s2.fill (0.0f);
        }

        float process (int channel, float x, Type type) noexcept
        {
            // auto& ~ referência: mexer em ls1 muda o estado guardado do canal.
            auto& ls1 = s1[static_cast<std::size_t> (channel)];
            auto& ls2 = s2[static_cast<std::size_t> (channel)];

            const float yHP = h * (x - ls1 * (g + r2) - ls2);
            const float yBP = yHP * g + ls1;
            ls1 = yHP * g + yBP;
            const float yLP = yBP * g + ls2;
            ls2 = yBP * g + yLP;

            switch (type)
            {
                case Type::highpass: return yHP;
                // Band-pass normalizado: × 1/Q deixa o pico em 0 dB no cutoff (sem isso o pico
                // subiria junto com a ressonância).
                case Type::bandpass: return r2 * yBP;
                // Notch = entrada menos o Band-pass normalizado (= LP + HP).
                case Type::notch:    return x - r2 * yBP;
                case Type::lowpass:
                default:             return yLP;
            }
        }

    private:
        float g = 0.0f, r2 = 1.0f, h = 1.0f;
        std::array<float, maxChannels> s1 {}, s2 {};
    };

    // Realimentação do Ladder (RF29) a partir do knob Resonance (Q de 0,1 a 10): escala
    // logarítmica, como o knob. Q 0,1 → 0 (sem pico); Q 10 → 4,2 (auto-oscila: a partir de 4 a
    // malha se sustenta sozinha, e a tanh segura a amplitude).
    inline constexpr double ladderMaxFeedback = 4.2;

    inline double ladderFeedback (double q)
    {
        const double position = std::log (std::max (q, 0.1) / 0.1) / std::log (100.0);
        return ladderMaxFeedback * std::clamp (position, 0.0, 1.0);
    }

    // Ganho de entrada do Ladder: compensa metade da queda do grave (o ganho em DC do Ladder é
    // 1 / (1 + k)). Com k = 4, o grave cai ~4 dB em vez de ~14 dB: ainda "engole", sem sumir.
    inline double ladderInputGain (double k) { return 1.0 + 0.5 * k; }

    // Filtro Ladder (RF29), estilo Moog: 4 filtros passa-baixa de 1 polo em série (24 dB/oitava),
    // com a saída realimentada na entrada (k). A realimentação cria o pico de ressonância e
    // "come" o grave.
    //
    // Cada estágio é um 1 polo TPT: y = G·x + β·s, com G = g/(1+g), β = 1/(1+g) e s o estado.
    // Em série, a saída é y4 = G⁴·u + S (S = parte que vem dos estados). Como a entrada u depende
    // da própria saída (u = x − k·y4), resolve-se a equação de uma vez ("zero-delay feedback"),
    // sem esperar uma amostra: y4 = (G⁴·x + S) / (1 + k·G⁴). Depois a tanh na entrada da malha
    // satura o sinal forte e segura a auto-oscilação.
    class Ladder
    {
    public:
        void setCoefficients (float gIn, double q) noexcept
        {
            G = gIn / (1.0f + gIn);
            beta = 1.0f / (1.0f + gIn);
            k = static_cast<float> (ladderFeedback (q));
            inputGain = static_cast<float> (ladderInputGain (k));
        }

        void reset() noexcept
        {
            for (auto& channel : s)
                channel.fill (0.0f);
        }

        float process (int channel, float x) noexcept
        {
            auto& st = s[static_cast<std::size_t> (channel)];

            // Parte da saída que vem só dos estados (com entrada zero).
            const float S = beta * (G * (G * (G * st[0] + st[1]) + st[2]) + st[3]);
            const float G4 = G * G * G * G;
            const float y4 = (G4 * x * inputGain + S) / (1.0f + k * G4);

            // Entrada da malha, saturada.
            float u = std::tanh (x * inputGain - k * y4);

            for (auto& state : st)
            {
                const float v = (u - state) * G; // 1 polo TPT
                const float y = v + state;
                state = y + v;
                u = y;
            }
            return u;
        }

    private:
        float G = 0.1f, beta = 0.9f, k = 0.0f, inputGain = 1.0f;
        std::array<std::array<float, 4>, maxChannels> s {};
    };

    // O filtro inteiro: tipo, inclinação e 1 ou 2 estágios em série (ou o Ladder, RF29).
    class Chain
    {
    public:
        Type  getType()  const noexcept { return type; }
        Slope getSlope() const noexcept { return slope; }

        // Troca tipo e inclinação. O 2º estágio é zerado ao ser ligado: o estado que ele tinha
        // era de outro som. (A voz faz um crossfade por cima, então isso não estala.)
        void setConfig (Type newType, Slope newSlope) noexcept
        {
            if (newSlope == Slope::db24 && slope != Slope::db24)
                second.reset();
            if (newType == Type::ladder && type != Type::ladder)
                ladder.reset(); // idem: o Ladder começa do zero (o crossfade da voz cobre)

            type  = newType;
            slope = newSlope;
            setCoefficients (lastG, lastQ);
        }

        // cutoffHz precisa estar abaixo de Nyquist (a voz já limita).
        void setCutoffAndResonance (float cutoffHz, double sampleRate, double q) noexcept
        {
            constexpr double pi = 3.14159265358979323846;
            setCoefficients (static_cast<float> (std::tan (pi * cutoffHz / sampleRate)), q);
        }

        void reset() noexcept
        {
            first.reset();
            second.reset();
            ladder.reset();
        }

        float process (int channel, float x) noexcept
        {
            if (type == Type::ladder) // sempre 24 dB: a inclinação não vale
                return ladder.process (channel, x);

            if (slope == Slope::db12)
                return first.process (channel, x, type);

            return second.process (channel, first.process (channel, x, type), type);
        }

    private:
        void setCoefficients (float g, double q) noexcept
        {
            lastG = g;
            lastQ = q;
            first.setCoefficients (g, slope == Slope::db24 ? flatQ : q);
            second.setCoefficients (g, q);
            ladder.setCoefficients (g, q);
        }

        Type  type  = Type::lowpass;
        Slope slope = Slope::db12;
        Stage first, second;
        Ladder ladder;
        float  lastG = 0.1f;
        double lastQ = flatQ;
    };
}
