#include "settings.h"

#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
    std::string Trim(const std::string& s)
    {
        size_t begin = 0;
        size_t end = s.size();
        while (begin < end && std::isspace(static_cast<unsigned char>(s[begin])))
            ++begin;
        while (end > begin && std::isspace(static_cast<unsigned char>(s[end - 1])))
            --end;
        return s.substr(begin, end - begin);
    }

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // Parses a whole number token (decimal or 0x hex). Returns false on any
    // trailing garbage.
    bool ParseInteger(const std::string& text, long& out)
    {
        if (text.empty())
            return false;
        char* end = nullptr;
        const long value = std::strtol(text.c_str(), &end, 0);
        if (end == text.c_str() || (end != nullptr && *end != '\0'))
            return false;
        out = value;
        return true;
    }

    bool ParseBool(const std::string& text, bool& out)
    {
        if (text == "0")
        {
            out = false;
            return true;
        }
        if (text == "1")
        {
            out = true;
            return true;
        }
        return false;
    }

    void ApplyKey(Settings& settings, const std::string& key, const std::string& value)
    {
        if (key == "left")
        {
            long v = 0;
            if (ParseInteger(value, v) && v >= 1 && v <= 255)
                settings.left_key = static_cast<uint32_t>(v);
        }
        else if (key == "right")
        {
            long v = 0;
            if (ParseInteger(value, v) && v >= 1 && v <= 255)
                settings.right_key = static_cast<uint32_t>(v);
        }
    }

    void ApplyBehavior(Settings& settings, const std::string& key, const std::string& value)
    {
        long v = 0;
        if (key == "blinkintervalms")
        {
            if (ParseInteger(value, v) && v >= 50 && v <= 2000)
                settings.blink_interval_ms = static_cast<int>(v);
        }
        else if (key == "tapthresholdms")
        {
            if (ParseInteger(value, v) && v >= 50 && v <= 1000)
                settings.tap_threshold_ms = static_cast<int>(v);
        }
        else if (key == "enablegamepad")
        {
            bool b = false;
            if (ParseBool(value, b))
                settings.enable_gamepad = b;
        }
        else if (key == "debuglog")
        {
            bool b = false;
            if (ParseBool(value, b))
                settings.debug_log = b;
        }
    }
}

Settings ParseSettings(const char* text)
{
    Settings settings;
    if (text == nullptr)
        return settings;

    std::string section;
    const char* cursor = text;
    while (*cursor != '\0')
    {
        const char* line_end = std::strchr(cursor, '\n');
        const std::string raw(cursor, line_end != nullptr ? line_end : cursor + std::strlen(cursor));
        cursor = line_end != nullptr ? line_end + 1 : cursor + std::strlen(cursor);

        const std::string line = Trim(raw);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        if (line.front() == '[' && line.back() == ']')
        {
            section = Lower(Trim(line.substr(1, line.size() - 2)));
            continue;
        }

        const size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;

        const std::string key = Lower(Trim(line.substr(0, equals)));
        const std::string value = Trim(line.substr(equals + 1));

        if (section == "keys")
            ApplyKey(settings, key, value);
        else if (section == "behavior")
            ApplyBehavior(settings, key, value);
    }

    return settings;
}

Settings LoadSettings(const wchar_t* ini_path)
{
    Settings settings;
    if (ini_path == nullptr)
        return settings;

    FILE* file = _wfopen(ini_path, L"rb");
    if (file == nullptr)
        return settings;

    std::string content;
    char buffer[512];
    size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof buffer, file)) > 0)
        content.append(buffer, read);
    std::fclose(file);

    return ParseSettings(content.c_str());
}
