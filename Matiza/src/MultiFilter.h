#pragma once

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
    enum class Type  { lowpass = 0, highpass, bandpass, notch };
    enum class Slope { db12 = 0, db24 };

    inline constexpr int numTypes  = 4;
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

    // O filtro inteiro: tipo, inclinação e 1 ou 2 estágios em série.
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
        }

        float process (int channel, float x) noexcept
        {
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
        }

        Type  type  = Type::lowpass;
        Slope slope = Slope::db12;
        Stage first, second;
        float  lastG = 0.1f;
        double lastQ = flatQ;
    };
}
