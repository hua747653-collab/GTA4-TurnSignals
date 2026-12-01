#include "native_invoke.h"

#include "log.h"

#include <cstddef>
#include <cstring>

namespace
{
    uint32_t* g_tableSize = nullptr;
    uintptr_t** g_natives = nullptr;
    using NativeLookup = void* (__stdcall*)(uint32_t);
    NativeLookup g_lookup = nullptr;

    using NativeHandler = void (*)(void*);

    // Layout must match the game's scrNativeCallContext (GTA IV), because the
    // native handler reads these fields at fixed offsets.
    struct NativeContext
    {
        void* return_value;
        uint32_t arg_count;
        void* args;
        uint32_t data_count;
        void* original_data[4];
        float temporary_data[4 * 4];

        uint32_t stack[16];
    };

    NativeHandler GetNativeHandler(uint32_t hash)
    {
        if (g_lookup != nullptr)
            return reinterpret_cast<NativeHandler>(g_lookup(hash));

        if (g_tableSize == nullptr || g_natives == nullptr)
            return nullptr;

        // The size may be zero while the game builds the table; read it before
        // and after the pointer so a table rebuilt in between is not used.
        const uint32_t size_before = *g_tableSize;
        uintptr_t* table = *g_natives;
        const uint32_t size_after = *g_tableSize;

        if (size_before == 0 || size_after != size_before || table == nullptr)
            return nullptr;

        return reinterpret_cast<NativeHandler>(
            ResolveNative(reinterpret_cast<void**>(table), size_before, hash));
    }

    // Native hashes, copied from FusionFix's NativeHashes enum.
    enum class NativeId : uint32_t
    {
        SET_VEH_HAZARDLIGHTS = 0x24B42ED2,
        SET_VEH_INDICATORLIGHTS = 0x71D72486,
        GET_PLAYER_ID = 0x62E319C6,
        CONVERT_INT_TO_PLAYERINDEX = 0x5996315E,
        GET_PLAYER_CHAR = 0x511454A9,
        GET_CAR_CHAR_IS_USING = 0x1B067237,
        TIMESTEP = 0x35694DDC,
    };

    uint32_t HashOf(NativeId id)
    {
        return static_cast<uint32_t>(id);
    }
}

void* ResolveNative(void** table, uint32_t table_size, uint32_t hash)
{
    if (table == nullptr || table_size == 0 || hash == 0)
        return nullptr;

    uint32_t index = hash % table_size;
    uintptr_t entry = reinterpret_cast<uintptr_t>(table[2 * index]);
    if (entry != hash)
    {
        uint32_t probe = hash;
        while (entry != 0)
        {
            probe = (probe >> 1) + 1;
            index = (probe + index) % table_size;
            entry = reinterpret_cast<uintptr_t>(table[2 * index]);
            if (entry == hash)
                break;
        }
    }

    if (entry == 0)
        return nullptr;

    return table[2 * index + 1];
}

void NativeInit(uint32_t* table_size_ptr, uintptr_t** natives_ptr)
{
    g_tableSize = table_size_ptr;
    g_natives = natives_ptr;
}

void NativeSetLookup(void* lookup_function)
{
    g_lookup = reinterpret_cast<NativeLookup>(lookup_function);
}

void InvokeNative(uint32_t hash, void* result, const uint32_t* args, int argc)
{
    if (argc < 0 || argc > 16)
        return;

    NativeHandler handler = GetNativeHandler(hash);
    if (handler == nullptr)
    {
        static uint32_t reported[32] = {};
        static int reported_count = 0;
        bool seen = false;
        for (int i = 0; i < reported_count; ++i)
            seen = seen || reported[i] == hash;
        if (!seen && reported_count < 32)
        {
            reported[reported_count++] = hash;
            Log("native handler missing for hash %08X", hash);
        }
        return;
    }

    NativeContext context{};
    context.args = context.stack;
    context.return_value = context.stack;

    for (int i = 0; i < argc; ++i)
        context.stack[i] = args[i];
    context.arg_count = static_cast<uint32_t>(argc);

    handler(&context);

    if (result != nullptr)
        std::memcpy(result, context.stack, sizeof(uint32_t));
}

void N_SetIndicatorLights(uint32_t vehicle, bool on)
{
    const uint32_t args[2] = { vehicle, on ? 1u : 0u };
    InvokeNative(HashOf(NativeId::SET_VEH_INDICATORLIGHTS), nullptr, args, 2);
}

void N_SetHazardLights(uint32_t vehicle, bool on)
{
    const uint32_t args[2] = { vehicle, on ? 1u : 0u };
    InvokeNative(HashOf(NativeId::SET_VEH_HAZARDLIGHTS), nullptr, args, 2);
}

uint32_t N_GetPlayerId()
{
    uint32_t result = 0;
    InvokeNative(HashOf(NativeId::GET_PLAYER_ID), &result, nullptr, 0);
    return result;
}

uint32_t N_ConvertToPlayerIndex(uint32_t player_id)
{
    const uint32_t args[1] = { player_id };
    uint32_t result = 0;
    InvokeNative(HashOf(NativeId::CONVERT_INT_TO_PLAYERINDEX), &result, args, 1);
    return result;
}

bool N_GetPlayerChar(uint32_t player_index, uint32_t* ped)
{
    if (ped == nullptr)
        return false;
    *ped = 0;
    const uint32_t args[2] = { player_index, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ped)) };
    InvokeNative(HashOf(NativeId::GET_PLAYER_CHAR), nullptr, args, 2);
    return *ped != 0;
}

bool N_GetCarCharIsUsing(uint32_t ped, uint32_t* vehicle)
{
    if (vehicle == nullptr)
        return false;
    *vehicle = 0;
    const uint32_t args[2] = { ped, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(vehicle)) };
    InvokeNative(HashOf(NativeId::GET_CAR_CHAR_IS_USING), nullptr, args, 2);
    return *vehicle != 0;
}

float N_Timestep()
{
    uint32_t bits = 0;
    InvokeNative(HashOf(NativeId::TIMESTEP), &bits, nullptr, 0);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}
