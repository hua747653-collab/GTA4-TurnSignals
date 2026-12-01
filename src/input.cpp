#include "input.h"

#include <windows.h>
#include <xinput.h>

#include <cstring>

namespace
{
    using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);

    XInputGetStateFn g_xinputGetState = nullptr;
    bool g_xinputResolved = false;

    void ResolveXInput()
    {
        if (g_xinputResolved)
            return;
        g_xinputResolved = true;

        const wchar_t* dlls[] = { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" };
        for (const wchar_t* dll : dlls)
        {
            HMODULE module = LoadLibraryW(dll);
            if (module == nullptr)
                continue;
            FARPROC proc = GetProcAddress(module, "XInputGetState");
            if (proc != nullptr)
            {
                static_assert(sizeof(XInputGetStateFn) == sizeof(proc));
                std::memcpy(&g_xinputGetState, &proc, sizeof proc);
            }
            if (g_xinputGetState != nullptr)
                return;
        }
    }
}

InputFrame PollInput(const Settings& settings)
{
    InputFrame frame;
    frame.left_down = (GetAsyncKeyState(static_cast<int>(settings.left_key)) & 0x8000) != 0;
    frame.right_down = (GetAsyncKeyState(static_cast<int>(settings.right_key)) & 0x8000) != 0;

    if (settings.enable_gamepad)
    {
        ResolveXInput();
        if (g_xinputGetState != nullptr)
        {
            XINPUT_STATE state{};
            if (g_xinputGetState(0, &state) == ERROR_SUCCESS)
            {
                if ((state.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0)
                    frame.left_down = true;
                if ((state.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0)
                    frame.right_down = true;
            }
        }
    }

    return frame;
}
