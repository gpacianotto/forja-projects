#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

// Regras do sistema de presets (RF25) que não dependem do JUCE: quais parâmetros um preset
// carrega, nomes de arquivo válidos no Windows, ordem da lista e navegação ◀ ▶.
// C++ puro: testável sozinho (tests/PresetTests.cpp).
namespace PresetLogic
{
    inline constexpr std::string_view fileExtension   = ".matiza";
    inline constexpr std::string_view defaultCategory = "User"; // arquivo direto na pasta Presets
    inline constexpr std::size_t      maxNameLength   = 64;     // em bytes (UTF-8)

    // ------------------------------------------------------------------ grupos de parâmetros

    // Parâmetros "da sessão" (da música, não do timbre): nunca entram nem saem de um preset.
    inline bool isSessionParam (std::string_view id)
    {
        return id == "tuningLock" || id == "mtsFollow";
    }

    // Grupo afinação: o cadeado Keep tuning protege estes (e a afinação desenhada do RF17).
    inline bool isTuningParam (std::string_view id)
    {
        return id == "edo" || id == "baseHz" || id == "refNote" || id == "bendSteps";
    }

    // O que fazer com um parâmetro ao carregar um preset.
    enum class Load
    {
        fromPreset,  // valor do preset (ou o padrão, se o preset não tem o parâmetro)
        keepCurrent, // fica como está
    };

    inline Load loadRule (std::string_view id, bool keepTuning)
    {
        if (isSessionParam (id))
            return Load::keepCurrent;
        if (keepTuning && isTuningParam (id))
            return Load::keepCurrent;
        return Load::fromPreset;
    }

    // ------------------------------------------------------------------ nomes de arquivo

    namespace detail
    {
        inline std::string toLowerAscii (std::string_view text)
        {
            std::string result (text);
            for (auto& c : result)
                if (c >= 'A' && c <= 'Z')
                    c = static_cast<char> (c - 'A' + 'a');
            return result;
        }

        // Corta em no máximo maxBytes sem partir um caractere UTF-8 no meio
        // (bytes de continuação têm o formato 10xxxxxx).
        inline std::string truncateUtf8 (std::string text, std::size_t maxBytes)
        {
            if (text.size() <= maxBytes)
                return text;

            std::size_t cut = maxBytes;
            while (cut > 0 && (static_cast<unsigned char> (text[cut]) & 0xC0) == 0x80)
                --cut;
            text.resize (cut);
            return text;
        }

        inline bool isReservedWindowsName (std::string_view name)
        {
            // O Windows recusa estes nomes de arquivo (com qualquer extensão).
            static constexpr std::array<std::string_view, 22> reserved {
                "con", "prn", "aux", "nul",
                "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
                "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
            const auto lower = toLowerAscii (name);
            return std::find (reserved.begin(), reserved.end(), lower) != reserved.end();
        }
    }

    // Limpa um nome digitado para virar nome de arquivo (ou de pasta, na categoria):
    // tira os caracteres proibidos no Windows e os de controle, junta espaços repetidos,
    // tira espaços e pontos das pontas e limita o tamanho. Devolve "" se não sobrar nada.
    inline std::string sanitizeName (std::string_view typed)
    {
        constexpr std::string_view forbidden = "<>:\"/\\|?*";

        std::string result;
        result.reserve (typed.size());
        for (const char c : typed)
        {
            const char out = (c == '\t') ? ' ' : c; // tab vira espaço (antes do filtro de controle)
            const auto byte = static_cast<unsigned char> (out);
            if (byte < 0x20 || byte == 0x7F || forbidden.find (out) != std::string_view::npos)
                continue;

            if (out == ' ' && (result.empty() || result.back() == ' '))
                continue; // sem espaço no começo nem repetido
            result += out;
        }

        result = detail::truncateUtf8 (std::move (result), maxNameLength);

        // O Windows não aceita nome terminado em espaço ou ponto.
        while (! result.empty() && (result.back() == ' ' || result.back() == '.'))
            result.pop_back();

        if (detail::isReservedWindowsName (result))
            result += '_';

        return result;
    }

    // Categoria de um preset do usuário a partir do caminho relativo à pasta Presets
    // ("Bass/Deep.matiza" -> "Bass"; "Deep.matiza" -> "User"). Aceita / e \.
    // Subpastas mais fundas contam pela primeira pasta.
    inline std::string categoryFromRelativePath (std::string_view relativePath)
    {
        const auto slash = relativePath.find_first_of ("/\\");
        if (slash == std::string_view::npos || slash == 0)
            return std::string (defaultCategory);
        return std::string (relativePath.substr (0, slash));
    }

    // ------------------------------------------------------------------ lista e navegação

    struct Entry
    {
        std::string name;       // sem a extensão
        std::string category;
        bool        factory = false;
        std::string location;   // caminho do arquivo (usuário) ou nome do recurso (fábrica)
    };

    // Ordem da lista e das setas: fábrica primeiro, depois usuário; dentro de cada um, por
    // categoria e nome, sem diferenciar maiúsculas.
    inline void sortEntries (std::vector<Entry>& entries)
    {
        std::stable_sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b)
        {
            if (a.factory != b.factory)
                return a.factory; // true (fábrica) vem antes

            const auto catA = detail::toLowerAscii (a.category), catB = detail::toLowerAscii (b.category);
            if (catA != catB)
                return catA < catB;
            return detail::toLowerAscii (a.name) < detail::toLowerAscii (b.name);
        });
    }

    // Próximo índice das setas (step = +1 ou -1), dando a volta. Sem preset atual na lista
    // (current = -1): ▶ vai para o primeiro, ◀ para o último. Lista vazia: -1.
    inline int stepIndex (int current, int count, int step)
    {
        if (count <= 0)
            return -1;
        if (current < 0 || current >= count)
            return step >= 0 ? 0 : count - 1;
        return ((current + step) % count + count) % count; // % que nunca fica negativo
    }

    // Índice da entrada com esta localização, ou -1.
    inline int findIndex (const std::vector<Entry>& entries, std::string_view location)
    {
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].location == location)
                return static_cast<int> (i);
        return -1;
    }

    // Texto da barra: nome com " *" quando o som mudou depois de carregar ou salvar.
    inline std::string displayName (std::string_view name, bool modified)
    {
        std::string text (name.empty() ? std::string_view ("Init") : name);
        if (modified)
            text += " *";
        return text;
    }
}
