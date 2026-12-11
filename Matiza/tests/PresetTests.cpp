// Testes das regras do sistema de presets (RF25).
// Nomes de TEST_CASE sem acento: o ctest no Windows não os encontra se tiverem.
#include "PresetLogic.h"

#include <catch2/catch_test_macros.hpp>

using namespace PresetLogic;

// ----------------------------------------------------------------------------- parâmetros

TEST_CASE ("Presets: parametros de sessao nunca mudam ao carregar")
{
    for (const bool keep : { true, false })
    {
        CHECK (loadRule ("tuningLock", keep) == Load::keepCurrent);
        CHECK (loadRule ("mtsFollow", keep) == Load::keepCurrent);
    }
}

TEST_CASE ("Presets: Keep tuning protege o grupo afinacao")
{
    for (const char* id : { "edo", "baseHz", "refNote", "bendSteps" })
    {
        CHECK (loadRule (id, true) == Load::keepCurrent);
        CHECK (loadRule (id, false) == Load::fromPreset);
    }
}

TEST_CASE ("Presets: timbre sempre vem do preset, inclusive o Align")
{
    for (const char* id : { "cutoff", "wave", "osc2Unison", "harmonicAlign", "filterType", "mod1Dest", "gain" })
    {
        CHECK (loadRule (id, true) == Load::fromPreset);
        CHECK (loadRule (id, false) == Load::fromPreset);
    }
}

// ----------------------------------------------------------------------------- nomes

TEST_CASE ("Presets: nome limpo tira caracteres proibidos no Windows")
{
    CHECK (sanitizeName ("Bass: 19/EDO?") == "Bass 19EDO");
    CHECK (sanitizeName ("a<b>c|d*e\"f\\g") == "abcdefg");
}

TEST_CASE ("Presets: nome limpo junta espacos e tira pontas")
{
    CHECK (sanitizeName ("   Pad    largo   ") == "Pad largo");
    CHECK (sanitizeName ("Lead...") == "Lead");
    CHECK (sanitizeName ("Lead\t\tSuave") == "Lead Suave");
}

TEST_CASE ("Presets: nome vazio ou so com proibidos vira vazio")
{
    CHECK (sanitizeName ("").empty());
    CHECK (sanitizeName ("  ?? ** ").empty());
}

TEST_CASE ("Presets: nomes reservados do Windows ganham sublinhado")
{
    CHECK (sanitizeName ("CON") == "CON_");
    CHECK (sanitizeName ("lpt1") == "lpt1_");
    CHECK (sanitizeName ("Console") == "Console");
}

TEST_CASE ("Presets: acentos ficam e o corte nao parte um caractere UTF-8")
{
    CHECK (sanitizeName ("Graves Pesados") == "Graves Pesados");
    CHECK (sanitizeName ("Órgão") == "Órgão");

    // 63 letras + "é" (2 bytes) = 65 bytes: o "é" inteiro sai, nada de meio caractere.
    const std::string longName = std::string (63, 'a') + "é";
    const auto cut = sanitizeName (longName);
    CHECK (cut == std::string (63, 'a'));
    CHECK (cut.size() <= maxNameLength);
}

TEST_CASE ("Presets: categoria vem da pasta")
{
    CHECK (categoryFromRelativePath ("Bass/Deep.matiza") == "Bass");
    CHECK (categoryFromRelativePath ("Pads\\Ar.matiza") == "Pads");
    CHECK (categoryFromRelativePath ("Deep.matiza") == "User");
    CHECK (categoryFromRelativePath ("Leads/Velhos/Saw.matiza") == "Leads");
}

// ----------------------------------------------------------------------------- lista

TEST_CASE ("Presets: lista com fabrica primeiro, depois categoria e nome")
{
    std::vector<Entry> entries {
        { "zeta", "Bass", false, "u1" },
        { "Alpha", "pads", false, "u2" },
        { "Init", "Init", true, "f1" },
        { "beta", "Bass", false, "u3" },
    };
    sortEntries (entries);
    CHECK (entries[0].location == "f1");
    CHECK (entries[1].location == "u3"); // Bass/beta
    CHECK (entries[2].location == "u1"); // Bass/zeta
    CHECK (entries[3].location == "u2"); // pads/Alpha
}

TEST_CASE ("Presets: setas dao a volta na lista")
{
    CHECK (stepIndex (0, 3, +1) == 1);
    CHECK (stepIndex (2, 3, +1) == 0);
    CHECK (stepIndex (0, 3, -1) == 2);
    CHECK (stepIndex (-1, 3, +1) == 0);
    CHECK (stepIndex (-1, 3, -1) == 2);
    CHECK (stepIndex (5, 3, +1) == 0);
    CHECK (stepIndex (0, 0, +1) == -1);
    CHECK (stepIndex (0, 1, -1) == 0);
}

TEST_CASE ("Presets: achar o preset atual na lista")
{
    const std::vector<Entry> entries { { "Init", "Init", true, "f1" }, { "A", "User", false, "C:/p/A.matiza" } };
    CHECK (findIndex (entries, "C:/p/A.matiza") == 1);
    CHECK (findIndex (entries, "nao existe") == -1);
}

TEST_CASE ("Presets: texto da barra com asterisco quando modificado")
{
    CHECK (displayName ("Deep Bass", false) == "Deep Bass");
    CHECK (displayName ("Deep Bass", true) == "Deep Bass *");
    CHECK (displayName ("", false) == "Init");
}
