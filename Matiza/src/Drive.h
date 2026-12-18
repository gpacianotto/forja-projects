#pragma once

#include <array>
#include <cmath>
#include <numbers>

// Drive do filtro (RF29): saturação suave antes do filtro. C++ puro (sem JUCE), sem alocação.
//
// Saturar = "achatar" os picos do sinal com uma curva em S (aqui a tangente hiperbólica, tanh),
// como um amplificador valvulado levado ao limite. Isso cria harmônicos novos: é o "calor".
//
// Problema: alguns desses harmônicos passam da metade da taxa de amostragem (Nyquist) e voltam
// "espelhados" como frequências que não têm nada a ver com a nota (aliasing). Solução usada,
// ADAA (anti-derivative anti-aliasing): em vez de aplicar a tanh em cada amostra, calcula a
// MÉDIA da tanh no caminho entre a amostra anterior e a atual. A média vem da integral da tanh,
// que tem fórmula fechada: ∫tanh(u) du = log(cosh(u)). Média = (F(u) − F(u₁)) / (u − u₁).
// Essa média funciona como um filtro suave em cima da saturação e corta a maior parte do
// aliasing sem precisar processar com o dobro da taxa (oversampling).
class Drive
{
public:
    static constexpr int maxChannels = 2;  // a voz é estéreo
    static constexpr float maxGain = 5.0f; // g com o Drive em 100 %

    // drive: 0..1 (o knob em %). 0 = sinal intacto.
    void setDrive (float drive) noexcept
    {
        gain = maxGain * drive;
        // Compensação: o pico (±1) sai em ±1 com qualquer Drive.
        makeup = gain > minGain ? 1.0f / std::tanh (gain) : 1.0f;
    }

    bool isActive() const noexcept { return gain > minGain; }

    // Quanto o Drive sobe um sinal fraco, em dB (para o gráfico do filtro): g / tanh(g).
    // 0 % = 0 dB; 100 % ≈ +14 dB. Sinais fortes sobem menos (saturam), mas é o sinal fraco que
    // mostra o "quanto de drive" de forma honesta, como o Serum faz ao subir a curva.
    static double smallSignalGainDb (double drive) noexcept
    {
        const double g = maxGain * drive;
        if (g <= minGain)
            return 0.0;
        return 20.0 * std::log10 (g / std::tanh (g));
    }

    void reset() noexcept { previous.fill (0.0f); }

    // Uma amostra de um canal. Com o Drive em 0 devolve a entrada exata (sets antigos iguais).
    float process (int channel, float x) noexcept
    {
        auto& u1 = previous[static_cast<std::size_t> (channel)];
        if (! isActive())
        {
            u1 = 0.0f;
            return x;
        }

        const float u = gain * x;
        const float du = u - u1;

        // Com as duas amostras quase iguais a divisão perderia precisão: aí a média da tanh no
        // caminho é a tanh do ponto do meio.
        const float average = std::abs (du) > 1.0e-4f
                                ? static_cast<float> ((logCosh (u) - logCosh (u1)) / du)
                                : std::tanh (0.5f * (u + u1));
        u1 = u;
        return average * makeup;
    }

    // log(cosh(u)) sem estourar: cosh(30) já passa de 10¹². Para |u| grande,
    // log(cosh(u)) = |u| + log(1 + e^(−2|u|)) − log(2). Em double: a diferença entre dois valores
    // parecidos (numerador do ADAA) perderia precisão em float.
    static double logCosh (double u) noexcept
    {
        const double a = std::abs (u);
        return a + std::log1p (std::exp (-2.0 * a)) - std::numbers::ln2;
    }

private:
    static constexpr float minGain = 1.0e-3f; // abaixo disso, tratado como 0 % (intacto)

    float gain = 0.0f;
    float makeup = 1.0f;
    std::array<float, maxChannels> previous {}; // u da amostra anterior, por canal
};
