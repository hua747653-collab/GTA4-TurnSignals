#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

extern HMODULE g_module;

namespace
{
    std::mutex g_logMutex;

    std::wstring LogFilePath()
    {
        wchar_t path[MAX_PATH]{};
        if (g_module == nullptr || GetModuleFileNameW(g_module, path, MAX_PATH) == 0)
            return L"GTA4.TurnSignals.log";

        std::wstring p(path);
        const auto slash = p.find_last_of(L"\\/");
        if (slash != std::wstring::npos)
            p.resize(slash + 1);
        else
            p.clear();
        p += L"GTA4.TurnSignals.log";
        return p;
    }
}

void Log(const char* fmt, ...)
{
    std::lock_guard<std::mutex> lock(g_logMutex);

    FILE* f = _wfopen(LogFilePath().c_str(), L"a");
    if (f == nullptr)
        return;

    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fwprintf(f, L"[%04u-%02u-%02u %02u:%02u:%02u] ",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    va_list args;
    va_start(args, fmt);
    std::vfprintf(f, fmt, args);
    va_end(args);

    std::fputwc(L'\n', f);
    std::fclose(f);
}
