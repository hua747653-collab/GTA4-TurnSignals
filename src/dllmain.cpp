#include <windows.h>

#include "game.h"
#include "log.h"

HMODULE g_module = nullptr;

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_module = module;
        DisableThreadLibraryCalls(module);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        ShutdownGame();
    }
    return TRUE;
}

extern "C" __declspec(dllexport) void InitializeASI()
{
    Log("InitializeASI called");
    StartInitialization();
}
