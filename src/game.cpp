#include "game.h"

#include "controller.h"
#include "input.h"
#include "log.h"
#include "memory.h"
#include "native_invoke.h"
#include "settings.h"
#include "tap_detector.h"

#include <windows.h>
#include <tlhelp32.h>

#include <climits>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

extern HMODULE g_module;

namespace
{
    // Patterns from FusionFix e0590eb, CE branch (1.2.0.32/43/59).
    constexpr const char* kLightFunctionPattern = "55 8B EC 83 E4 ? 8B 45 ? 83 EC ? 8B 80";
    constexpr const char* kGameProcessCallPattern =
        "E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9";
    constexpr const char* kNativeTableSizePattern =
        "8B 35 ? ? ? ? 85 F6 75 06 33 C0 5E C2 04 00 53 57 8B 7C 24 10";
    constexpr const char* kNativeTablePattern =
        "8B 1D ? ? ? ? 8B CF 8B 04 D3 3B C7 74 19 8D 64 24 00 85 C0";
    // The game's own hash -> handler lookup function (FusionFix takes the
    // second match of this pattern).
    constexpr const char* kNativeLookupPattern = "56 8B 35 ? ? ? ? 85 F6 75 06";
    constexpr const char* kFindPlayerVehiclePattern =
        "8B 44 24 04 85 C0 75 15 A1 ? ? ? ? 83 F8 FF 75 04 33 C0 EB 07";
    constexpr const char* kFindPlayerPedPattern = "8B 44 24 04 85 C0 75 18 A1";
    constexpr const char* kFindPlayerPedPatternAlt = "8B 44 24 ? 85 C0 75 ? A1 ? ? ? ? 83 F8 ? 74";

    constexpr uintptr_t kDriverOffset = 0xF50;
    constexpr int kLightFrontLeft = 54;
    constexpr int kLightFrontRight = 55;
    constexpr int kLightRearLeft = 56;
    constexpr int kLightRearRight = 57;

    using PlayerFn = void* (*)(int);

    struct LampSinkImpl final : LampSink
    {
        void SetVehicle(uint32_t handle) { vehicle_ = handle; }
        void ClearVehicle() { vehicle_ = 0; }

        void SetIndicator(bool on) override
        {
            if (vehicle_ != 0)
                N_SetIndicatorLights(vehicle_, on);
        }

        void SetHazard(bool on) override
        {
            if (vehicle_ != 0)
                N_SetHazardLights(vehicle_, on);
        }

    private:
        uint32_t vehicle_ = 0;
    };

    Settings g_settings;
    TurnSignalController g_controller(400);
    LampSinkImpl g_sink;
    TapDetector g_leftTap;
    TapDetector g_rightTap;

    PlayerFn g_findPlayerVehicle = nullptr;
    PlayerFn g_findPlayerPed = nullptr;

    volatile void* g_playerVehicle = nullptr;

    using LightFn = void(__fastcall*)(void*, void*, int, float, int, int);
    LightFn g_lightOriginal = nullptr;

    using GameProcessFn = void(__cdecl*)();
    GameProcessFn g_gameProcessOriginal = nullptr;

    uint8_t* g_gameProcessCallSite = nullptr;
    int32_t g_gameProcessOriginalRel = 0;

    bool g_hooksInstalled = false;

    size_t ModuleSize(uint8_t* base)
    {
        if (base == nullptr)
            return 0;
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
            return 0;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
            return 0;
        return nt->OptionalHeader.SizeOfImage;
    }

    const uint8_t* FindFirstPattern(const uint8_t* base, size_t size,
                                    const char* const* patterns, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const uint8_t* found = ScanPattern(base, size, patterns[i]);
            if (found != nullptr)
                return found;
        }
        return nullptr;
    }

    bool ForegroundIsGame()
    {
        const HWND foreground = GetForegroundWindow();
        if (foreground == nullptr)
            return false;
        DWORD process_id = 0;
        GetWindowThreadProcessId(foreground, &process_id);
        return process_id == GetCurrentProcessId();
    }

    // Suspends the game's other threads while the call site is rewritten, so
    // the main thread never fetches a half-written relative displacement.
    class ThreadSuspender
    {
    public:
        ThreadSuspender()
        {
            const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
            if (snapshot == INVALID_HANDLE_VALUE)
                return;

            THREADENTRY32 entry{};
            entry.dwSize = sizeof entry;
            const DWORD process_id = GetCurrentProcessId();
            const DWORD self = GetCurrentThreadId();

            if (Thread32First(snapshot, &entry))
            {
                do
                {
                    if (entry.th32OwnerProcessID != process_id || entry.th32ThreadID == self)
                        continue;
                    const HANDLE thread =
                        OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
                    if (thread == nullptr)
                        continue;
                    if (SuspendThread(thread) == static_cast<DWORD>(-1))
                    {
                        CloseHandle(thread);
                        continue;
                    }
                    handles_.push_back(thread);
                } while (Thread32Next(snapshot, &entry));
            }
            CloseHandle(snapshot);
        }

        ~ThreadSuspender()
        {
            for (HANDLE handle : handles_)
            {
                ResumeThread(handle);
                CloseHandle(handle);
            }
        }

    private:
        std::vector<HANDLE> handles_;
    };

    void GameTick()
    {
        void* vehicle = g_findPlayerVehicle != nullptr ? g_findPlayerVehicle(0) : nullptr;
        void* player = g_findPlayerPed != nullptr ? g_findPlayerPed(0) : nullptr;

        bool driving = false;
        uint32_t vehicle_handle = 0;

        if (vehicle != nullptr && player != nullptr)
        {
            const auto driver =
                *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(vehicle) + kDriverOffset);
            if (driver == player)
            {
                const uint32_t player_id = N_GetPlayerId();
                const uint32_t player_index = N_ConvertToPlayerIndex(player_id);
                uint32_t ped = 0;
                uint32_t car = 0;
                if (N_GetPlayerChar(player_index, &ped) &&
                    N_GetCarCharIsUsing(ped, &car) && car != 0)
                {
                    vehicle_handle = car;
                    driving = true;
                }
            }
        }

        g_playerVehicle = driving ? vehicle : nullptr;
        if (driving)
            g_sink.SetVehicle(vehicle_handle);

        float dt_ms = N_Timestep() * 1000.0f;
        if (!(dt_ms > 0.0f && dt_ms < 1000.0f))
            dt_ms = 0.0f;

        InputFrame input;
        if (driving && ForegroundIsGame())
            input = PollInput(g_settings);

        g_leftTap.Update(input.left_down, dt_ms, g_settings.tap_threshold_ms);
        g_rightTap.Update(input.right_down, dt_ms, g_settings.tap_threshold_ms);
        const bool left_tap = g_leftTap.ConsumeTap();
        const bool right_tap = g_rightTap.ConsumeTap();

        g_controller.Update(driving, dt_ms, left_tap, right_tap, g_sink);

        if (!driving)
            g_sink.ClearVehicle();
    }

    void __fastcall LightDetour(void* pVehicleStruct, void* edx, int light, float a3, int a4,
                                int a5)
    {
        if (pVehicleStruct == g_playerVehicle && g_lightOriginal != nullptr)
        {
            const int blinker = g_controller.CurrentBlinker();
            if ((blinker == 1 && (light == kLightFrontRight || light == kLightRearRight)) ||
                (blinker == 2 && (light == kLightFrontLeft || light == kLightRearLeft)))
            {
                return;
            }
        }

        if (g_lightOriginal != nullptr)
            g_lightOriginal(pVehicleStruct, edx, light, a3, a4, a5);
    }

    void __cdecl GameProcessDetour()
    {
        GameTick();
        if (g_gameProcessOriginal != nullptr)
            g_gameProcessOriginal();
    }

    bool PatchGameProcessCall(uint8_t* call_site)
    {
        int32_t original_rel = 0;
        std::memcpy(&original_rel, call_site + 1, sizeof original_rel);
        g_gameProcessOriginal =
            reinterpret_cast<GameProcessFn>(call_site + 5 + original_rel);
        g_gameProcessOriginalRel = original_rel;

        const intptr_t delta =
            reinterpret_cast<intptr_t>(&GameProcessDetour) - reinterpret_cast<intptr_t>(call_site + 5);
        if (delta < INT32_MIN || delta > INT32_MAX)
            return false;

        DWORD old_protect = 0;
        if (!VirtualProtect(call_site, 5, PAGE_EXECUTE_READWRITE, &old_protect))
            return false;

        const int32_t new_rel = static_cast<int32_t>(delta);
        {
            ThreadSuspender suspender;
            std::memcpy(call_site + 1, &new_rel, sizeof new_rel);
        }

        VirtualProtect(call_site, 5, old_protect, &old_protect);
        FlushInstructionCache(GetCurrentProcess(), call_site, 5);

        g_gameProcessCallSite = call_site;
        return true;
    }

    void RestoreGameProcessCall()
    {
        if (g_gameProcessCallSite == nullptr)
            return;
        DWORD old_protect = 0;
        if (VirtualProtect(g_gameProcessCallSite, 5, PAGE_EXECUTE_READWRITE, &old_protect))
        {
            {
                ThreadSuspender suspender;
                std::memcpy(g_gameProcessCallSite + 1, &g_gameProcessOriginalRel,
                            sizeof g_gameProcessOriginalRel);
            }
            VirtualProtect(g_gameProcessCallSite, 5, old_protect, &old_protect);
            FlushInstructionCache(GetCurrentProcess(), g_gameProcessCallSite, 5);
        }
        g_gameProcessCallSite = nullptr;
    }

    void CleanupHooks()
    {
        RestoreGameProcessCall();
        HookUninit();
        g_hooksInstalled = false;
    }

    std::wstring SettingsPath()
    {
        wchar_t path[MAX_PATH]{};
        if (g_module == nullptr || GetModuleFileNameW(g_module, path, MAX_PATH) == 0)
            return L"GTA4.TurnSignals.ini";
        std::wstring result(path);
        const auto slash = result.find_last_of(L"\\/");
        if (slash != std::wstring::npos)
            result.resize(slash + 1);
        else
            result.clear();
        result += L"GTA4.TurnSignals.ini";
        return result;
    }

    void InitWorker()
    {
        Sleep(2000);

        if (!HookInit())
        {
            Log("MinHook initialize failed; plugin disabled");
            return;
        }
        g_hooksInstalled = true;

        uint8_t* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        const size_t size = ModuleSize(base);
        if (size == 0)
        {
            Log("Could not determine GTAIV.exe image size; plugin disabled");
            CleanupHooks();
            return;
        }

        const uint8_t* light_function = nullptr;
        const uint8_t* game_process_call = nullptr;
        const uint8_t* native_table_size = nullptr;
        const uint8_t* native_table = nullptr;
        const uint8_t* find_player_vehicle = nullptr;
        const uint8_t* find_player_ped = nullptr;
        const uint8_t* native_lookup = nullptr;

        for (int attempt = 0; attempt < 20; ++attempt)
        {
            light_function = ScanPattern(base, size, kLightFunctionPattern);
            game_process_call = ScanPattern(base, size, kGameProcessCallPattern);
            native_table_size = ScanPattern(base, size, kNativeTableSizePattern);
            native_table = ScanPattern(base, size, kNativeTablePattern);
            find_player_vehicle = ScanPattern(base, size, kFindPlayerVehiclePattern);

            const char* ped_patterns[] = { kFindPlayerPedPattern, kFindPlayerPedPatternAlt };
            find_player_ped = FindFirstPattern(base, size, ped_patterns, 2);
            native_lookup = ScanPatternNth(base, size, kNativeLookupPattern, 1);

            if (light_function != nullptr && game_process_call != nullptr &&
                native_table_size != nullptr && native_table != nullptr &&
                find_player_vehicle != nullptr && find_player_ped != nullptr)
                break;

            Sleep(500);
        }

        if (light_function == nullptr || game_process_call == nullptr ||
            native_table_size == nullptr || native_table == nullptr ||
            find_player_vehicle == nullptr || find_player_ped == nullptr)
        {
            Log("Pattern scan failed (light=%p process=%p tableSize=%p natives=%p "
                "findVeh=%p findPed=%p); plugin disabled",
                light_function, game_process_call, native_table_size, native_table,
                find_player_vehicle, find_player_ped);
            CleanupHooks();
            return;
        }

        g_settings = LoadSettings(SettingsPath().c_str());
        g_controller =
            TurnSignalController(g_settings.blink_interval_ms, g_settings.tap_threshold_ms);

        const uint32_t table_size_address = *reinterpret_cast<const uint32_t*>(native_table_size + 2);
        const uint32_t natives_address = *reinterpret_cast<const uint32_t*>(native_table + 2);
        NativeInit(reinterpret_cast<uint32_t*>(table_size_address),
                   reinterpret_cast<uintptr_t**>(natives_address));
        Log("native table: sizeAddr=%08X size=%u nativesAddr=%08X table=%p", table_size_address,
            *reinterpret_cast<const uint32_t*>(table_size_address), natives_address,
            *reinterpret_cast<void* const*>(natives_address));

        if (native_lookup != nullptr)
        {
            NativeSetLookup(const_cast<uint8_t*>(native_lookup));
            Log("native lookup function at %p", native_lookup);
        }
        else
        {
            Log("native lookup function not found; falling back to table lookup");
        }

        g_findPlayerVehicle = reinterpret_cast<PlayerFn>(const_cast<uint8_t*>(find_player_vehicle));
        g_findPlayerPed = reinterpret_cast<PlayerFn>(const_cast<uint8_t*>(find_player_ped));

        if (!HookCreateAndEnable(const_cast<uint8_t*>(light_function),
                                 reinterpret_cast<void*>(&LightDetour),
                                 reinterpret_cast<void**>(&g_lightOriginal)))
        {
            Log("Failed to hook the vehicle light function; plugin disabled");
            CleanupHooks();
            return;
        }

        if (!PatchGameProcessCall(const_cast<uint8_t*>(game_process_call)))
        {
            Log("Failed to patch the CGame::Process call site; plugin disabled");
            CleanupHooks();
            return;
        }
        Log("Ready: blink=%dms tap=%dms keys=%02X/%02X gamepad=%d",
            g_settings.blink_interval_ms, g_settings.tap_threshold_ms, g_settings.left_key,
            g_settings.right_key, g_settings.enable_gamepad ? 1 : 0);
    }

    DWORD WINAPI InitThreadProc(LPVOID)
    {
        InitWorker();
        return 0;
    }
}

void StartInitialization()
{
    static std::once_flag once;
    std::call_once(once, []() {
        CreateThread(nullptr, 0, InitThreadProc, nullptr, 0, nullptr);
    });
}

void ShutdownGame()
{
    if (!g_hooksInstalled)
        return;
    CleanupHooks();
}
