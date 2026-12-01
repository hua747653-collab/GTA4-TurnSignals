#include "memory.h"

#include <MinHook.h>

#include <vector>

namespace
{
    struct Token
    {
        bool wildcard;
        uint8_t value;
    };

    int HexDigit(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    }

    bool ParsePattern(const char* pattern, std::vector<Token>& out)
    {
        out.clear();
        if (pattern == nullptr || *pattern == '\0')
            return false;

        const char* p = pattern;
        while (*p != '\0')
        {
            while (*p == ' ')
                ++p;
            if (*p == '\0')
                break;

            const char* start = p;
            while (*p != '\0' && *p != ' ')
                ++p;
            const size_t length = static_cast<size_t>(p - start);

            if (length == 1 && start[0] == '?')
            {
                out.push_back({ true, 0 });
                continue;
            }

            if (length != 2)
                return false;

            const int high = HexDigit(start[0]);
            const int low = HexDigit(start[1]);
            if (high < 0 || low < 0)
                return false;

            out.push_back({ false, static_cast<uint8_t>(high * 16 + low) });
        }

        return !out.empty();
    }
}

const uint8_t* ScanPattern(const uint8_t* base, size_t size, const char* pattern)
{
    std::vector<Token> tokens;
    if (!ParsePattern(pattern, tokens))
        return nullptr;
    if (base == nullptr || size < tokens.size())
        return nullptr;

    const size_t count = tokens.size();
    for (size_t offset = 0; offset + count <= size; ++offset)
    {
        bool matched = true;
        for (size_t i = 0; i < count; ++i)
        {
            if (!tokens[i].wildcard && base[offset + i] != tokens[i].value)
            {
                matched = false;
                break;
            }
        }
        if (matched)
            return base + offset;
    }
    return nullptr;
}

const uint8_t* ScanPatternNth(const uint8_t* base, size_t size, const char* pattern,
                              int occurrence_index)
{
    if (occurrence_index < 0)
        return nullptr;

    std::vector<Token> tokens;
    if (!ParsePattern(pattern, tokens))
        return nullptr;
    if (base == nullptr || size < tokens.size())
        return nullptr;

    const size_t count = tokens.size();
    int seen = 0;
    for (size_t offset = 0; offset + count <= size; ++offset)
    {
        bool matched = true;
        for (size_t i = 0; i < count; ++i)
        {
            if (!tokens[i].wildcard && base[offset + i] != tokens[i].value)
            {
                matched = false;
                break;
            }
        }
        if (matched && seen++ == occurrence_index)
            return base + offset;
    }
    return nullptr;
}

bool HookInit()
{
    return MH_Initialize() == MH_OK;
}

bool HookCreateAndEnable(void* target, void* detour, void** original)
{
    if (MH_CreateHook(target, detour, original) != MH_OK)
        return false;
    if (MH_EnableHook(target) != MH_OK)
    {
        MH_RemoveHook(target);
        return false;
    }
    return true;
}

void HookUninit()
{
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}
