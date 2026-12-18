// Testes da matriz de modulação (RF10).
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "ModMatrix.h"
#include "ModTargets.h"

#include <set>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace ModMatrix;

namespace
{
    SourceValues makeSources()
    {
        SourceValues values {};
        values[index (Source::velocity)] = 0.5f;
        values[index (Source::modEnv)]   = 1.0f;
        values[index (Source::keyTrack)] = -1.0f;
        return values;
    }
}

TEST_CASE ("Matriz: sem slots ativos, nenhum deslocamento")
{
    Slots slots {};
    DestOffsets offsets;
    offsets.fill (9.0f); // lixo: precisa ser zerado

    computeOffsets (slots, makeSources(), offsets);

    for (float offset : offsets)
        CHECK (offset == 0.0f);
}

TEST_CASE ("Matriz: deslocamento = valor da fonte x quantidade")
{
    Slots slots {};
    slots[0] = { Source::velocity, Dest::cutoff, 0.8f };

    DestOffsets offsets;
    computeOffsets (slots, makeSources(), offsets);

    CHECK_THAT (offsets[index (Dest::cutoff)], WithinAbs (0.4, 1e-6));
    CHECK (offsets[index (Dest::resonance)] == 0.0f);
}

TEST_CASE ("Matriz: varios slots no mesmo destino se somam")
{
    Slots slots {};
    slots[0] = { Source::velocity, Dest::cutoff, 0.8f };   // +0.4
    slots[3] = { Source::modEnv,   Dest::cutoff, -0.1f };  // -0.1
    slots[7] = { Source::keyTrack, Dest::cutoff, 0.5f };   // -0.5

    DestOffsets offsets;
    computeOffsets (slots, makeSources(), offsets);

    CHECK_THAT (offsets[index (Dest::cutoff)], WithinAbs (-0.2, 1e-6));
}

TEST_CASE ("Matriz: slot com fonte ou destino None e ignorado")
{
    Slots slots {};
    slots[0] = { Source::none,   Dest::cutoff, 1.0f };
    slots[1] = { Source::modEnv, Dest::none,   1.0f };

    DestOffsets offsets;
    computeOffsets (slots, makeSources(), offsets);

    CHECK (offsets[index (Dest::cutoff)] == 0.0f);
    CHECK (offsets[index (Dest::none)] == 0.0f);
}

TEST_CASE ("Matriz: applyNormalized limita entre 0 e 1")
{
    CHECK_THAT (applyNormalized (0.5f, 0.25f), WithinAbs (0.75, 1e-6));
    CHECK (applyNormalized (0.9f, 0.5f) == 1.0f);
    CHECK (applyNormalized (0.1f, -0.5f) == 0.0f);
}

TEST_CASE ("Matriz: key track vai de -1 a +1")
{
    CHECK (keyTrack (0) == -1.0f);
    CHECK (keyTrack (127) == 1.0f);
    CHECK_THAT (keyTrack (64), WithinAbs (0.5 / 63.5, 1e-6));
    CHECK (keyTrack (-5) == -1.0f); // fora da faixa MIDI: limitado
}

TEST_CASE ("Matriz: fontes bipolares e unipolares")
{
    CHECK (isBipolar (Source::keyTrack));
    CHECK (isBipolar (Source::lfo1));
    CHECK_FALSE (isBipolar (Source::velocity));
    CHECK_FALSE (isBipolar (Source::modEnv));
}

TEST_CASE ("Matriz: destinos de cada oscilador")
{
    CHECK (oscLevelDest (0) == Dest::osc1Level);
    CHECK (oscPitchDest (1) == Dest::osc2Pitch);
    CHECK (oscFineDest (2) == Dest::osc3Fine);
}

TEST_CASE ("Matriz: listas fechadas nao mudam de ordem")
{
    // Protege os sets salvos: se alguém reordenar os enums, este teste quebra.
    CHECK (index (Source::modEnv) == 5);
    CHECK (index (Source::lfo3) == 8);
    CHECK (index (Source::reserved2) == 10);
    CHECK (index (Source::macro1) == 11); // RF26: macros no fim, depois das reservadas
    CHECK (index (Source::macro4) == 14);
    CHECK (numSources == 15);
    CHECK (index (Dest::pitch) == 3);
    CHECK (index (Dest::osc3Fine) == 12);
    CHECK (index (Dest::reserved4) == 16);
    CHECK (index (Dest::osc1Detune) == 17); // RF27: destinos novos no fim, depois das reservadas
    CHECK (index (Dest::modEnvRelease) == 36);
    CHECK (index (Dest::subLevel) == 37); // RF28: no fim, depois dos do RF27
    CHECK (index (Dest::noiseColor) == 39);
    CHECK (index (Dest::filterDrive) == 40); // RF29
    CHECK (numDests == 41);
}

TEST_CASE ("Matriz: 32 slots e destinos novos do RF27")
{
    CHECK (numSlots == 32);
    CHECK (oscDetuneDest (0) == Dest::osc1Detune);
    CHECK (oscBlendDest (1) == Dest::osc2Blend);
    CHECK (oscWidthDest (2) == Dest::osc3Width);
    CHECK (lfoRateDest (2) == Dest::lfo3Rate);

    // A interface mostra todos os destinos, menos None e as vagas reservadas, sem repetir.
    CHECK (usableDests.size() == numDests - 1 - 4);
    for (std::size_t d = 1; d < numDests; ++d)
    {
        const auto dest = static_cast<Dest> (d);
        int count = 0;
        for (const auto usable : usableDests)
            count += usable == dest ? 1 : 0;
        CHECK (count == (isReserved (dest) ? 0 : 1));
    }
}

TEST_CASE ("Matriz: os 32 slots se somam no mesmo destino")
{
    Slots slots {};
    for (auto& slot : slots)
        slot = { Source::velocity, Dest::volume, 0.01f };
    SourceValues sources {};
    sources[index (Source::velocity)] = 1.0f;
    DestOffsets offsets {};
    computeOffsets (slots, sources, offsets);
    CHECK_THAT (offsets[index (Dest::volume)], Catch::Matchers::WithinAbs (0.32, 1.0e-5));
}

TEST_CASE ("Matriz: macros sao fontes utilizaveis, unipolares, e as reservadas ficam escondidas")
{
    for (std::size_t m = 0; m < numMacros; ++m)
    {
        CHECK (macroSource (m) == static_cast<Source> (index (Source::macro1) + m));
        CHECK (isUsable (macroSource (m)));
        CHECK_FALSE (isBipolar (macroSource (m)));
    }
    CHECK_FALSE (isUsable (Source::none));
    CHECK_FALSE (isUsable (Source::reserved1));
    CHECK_FALSE (isUsable (Source::reserved2));
    CHECK (usableIndex (Source::velocity) == 0);
    CHECK (usableIndex (Source::lfo3) == 7);
    CHECK (usableIndex (Source::macro1) == 8);
    CHECK (usableIndex (Source::reserved1) == -1);
    CHECK (usableSources.size() == 12);
}

TEST_CASE ("Matriz: macro empurra o destino como uma fonte de 0 a 1")
{
    Slots slots {};
    slots[0] = { Source::macro2, Dest::cutoff, 0.5f };
    SourceValues sources {};
    sources[index (Source::macro2)] = 0.8f;
    DestOffsets offsets {};
    computeOffsets (slots, sources, offsets);
    CHECK (offsets[index (Dest::cutoff)] == 0.8f * 0.5f);
}

TEST_CASE ("Matriz: todo destino da interface tem um parametro, menos os de altura")
{
    std::set<std::string> ids;
    for (const auto dest : usableDests)
    {
        const char* id = ModTargets::paramID (dest);
        if (ModTargets::isPitch (dest))
        {
            CHECK (id == nullptr);
            continue;
        }
        REQUIRE (id != nullptr);
        CHECK (ids.insert (id).second); // nenhum parâmetro em dois destinos
    }
    CHECK (std::string (ModTargets::paramID (Dest::volume)) == "gain");
    CHECK (std::string (ModTargets::paramID (oscBlendDest (2))) == "osc3Blend");
    CHECK (std::string (ModTargets::paramID (lfoRateDest (0))) == "lfo1Rate");
    CHECK (ModTargets::paramID (Dest::reserved1) == nullptr);
}
