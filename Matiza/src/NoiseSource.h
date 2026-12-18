#pragma once

#include <cstdint>

// Gerador de ruído do Matiza (RF28). C++ puro (sem JUCE), sem alocação: seguro na thread de áudio.
//
// Ruído BRANCO: cada amostra é um número sorteado entre -1 e 1, independente das outras. Tem a
// mesma energia em todas as frequências, então soa brilhante ("chiado").
//
// Ruído ROSA: o branco passando por um filtro que tira 3 dB por oitava. Cada oitava tem a mesma
// energia, como o ouvido percebe, então soa mais escuro e "cheio" (chuva, cachoeira).
//
// O knob Color mistura os dois: 0 = rosa, 1 = branco.
class NoiseSource
{
public:
    // Ganho que deixa o rosa com o mesmo volume médio (RMS) do branco. O filtro abaixo
    // amplifica o branco cerca de 2,96 vezes; medido com 2 milhões de amostras.
    static constexpr float pinkGain = 0.338f;

    // Semente do sorteio. Duas fontes com sementes diferentes dão ruídos diferentes (estéreo);
    // com a mesma semente, o mesmo ruído (útil nos testes).
    void seed (std::uint64_t newSeed) noexcept
    {
        // xorshift não aceita estado zero (ficaria preso em zero para sempre).
        state = newSeed != 0 ? newSeed : 0x9E3779B97F4A7C15ull;
        b0 = b1 = b2 = 0.0f;
    }

    // Uma amostra de ruído branco, entre -1 e 1.
    float nextWhite() noexcept
    {
        // xorshift64*: gerador pseudoaleatório rápido (3 deslocamentos e uma multiplicação),
        // bom o bastante para áudio. Diferente do java.util.Random, não tem lock nem alocação.
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        const std::uint64_t bits = state * 0x2545F4914F6CDD1Dull;

        // Os 24 bits mais altos viram um número entre 0 e 1, e depois entre -1 e 1.
        const float unit = static_cast<float> (bits >> 40) * (1.0f / 16777216.0f);
        return unit * 2.0f - 1.0f;
    }

    // Próxima amostra com a cor pedida (0 = rosa, 1 = branco). O filtro do rosa anda sempre,
    // mesmo com Color em 1, para girar o knob não dar um salto no som.
    float next (float color) noexcept
    {
        const float white = nextWhite();

        // Filtro rosa "econômico" de Paul Kellet: três filtros passa-baixa de 1 polo, com
        // frequências espalhadas, somados. Juntos, aproximam a queda de 3 dB por oitava
        // (erro de ±0,5 dB acima de ~10 Hz a 44,1 kHz).
        b0 = 0.99765f * b0 + white * 0.0990460f;
        b1 = 0.96300f * b1 + white * 0.2965164f;
        b2 = 0.57000f * b2 + white * 1.0526913f;
        const float pink = (b0 + b1 + b2 + white * 0.1848f) * pinkGain;

        // Nesta forma, Color 0 dá exatamente o rosa e Color 1 exatamente o branco
        // ("pink + color × (white − pink)" erra o último bit em ponto flutuante).
        return (1.0f - color) * pink + color * white;
    }

private:
    std::uint64_t state = 0x9E3779B97F4A7C15ull;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f; // memória dos três filtros do rosa
};
