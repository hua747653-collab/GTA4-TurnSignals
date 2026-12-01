#include "test_main.h"

#include "../src/native_invoke.h"

#include <cstdint>

namespace
{
    struct FakeContext
    {
        void* return_value;
        uint32_t arg_count;
        void* args;
        uint32_t data_count;
        void* original_data[4];
        float temporary_data[16];
    };

    void __cdecl FakeNative(void* context)
    {
        auto* ctx = reinterpret_cast<FakeContext*>(context);
        auto* args = reinterpret_cast<uint32_t*>(ctx->args);
        *reinterpret_cast<uint32_t*>(ctx->return_value) = args[0] + 1;
    }
}

void TestNativeResolve()
{
    const uint32_t hash_hazard = 0x24B42ED2; // SET_VEH_HAZARDLIGHTS
    const uint32_t hash_indicator = 0x71D72486; // SET_VEH_INDICATORLIGHTS
    const uint32_t table_size = 8;
    const uint32_t slot_hazard = hash_hazard % table_size;
    const uint32_t slot_indicator = hash_indicator % table_size;

    void* table[16] = {};
    table[2 * slot_hazard] = reinterpret_cast<void*>(static_cast<uintptr_t>(hash_hazard));
    table[2 * slot_hazard + 1] = reinterpret_cast<void*>(static_cast<uintptr_t>(0x1111));
    table[2 * slot_indicator] = reinterpret_cast<void*>(static_cast<uintptr_t>(hash_indicator));
    table[2 * slot_indicator + 1] = reinterpret_cast<void*>(static_cast<uintptr_t>(0x2222));

    CHECK(ResolveNative(table, table_size, hash_hazard) ==
          reinterpret_cast<void*>(static_cast<uintptr_t>(0x1111)));
    CHECK(ResolveNative(table, table_size, hash_indicator) ==
          reinterpret_cast<void*>(static_cast<uintptr_t>(0x2222)));
    CHECK(ResolveNative(table, table_size, 0x12345678) == nullptr);
    CHECK(ResolveNative(table, table_size, 0) == nullptr);
    CHECK(ResolveNative(nullptr, table_size, hash_hazard) == nullptr);
    CHECK(ResolveNative(table, 0, hash_hazard) == nullptr);

    // Probing: put a hash that maps to the same slot one probe later.
    const uint32_t hash_collision = hash_hazard + table_size * 1;
    const uint32_t slot_collision = hash_collision % table_size;
    CHECK(slot_collision == slot_hazard);
    uint32_t probe = hash_collision;
    probe = (probe >> 1) + 1;
    const uint32_t probe_slot = (probe + slot_hazard) % table_size;
    table[2 * probe_slot] = reinterpret_cast<void*>(static_cast<uintptr_t>(hash_collision));
    table[2 * probe_slot + 1] = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3333));
    CHECK(ResolveNative(table, table_size, hash_collision) ==
          reinterpret_cast<void*>(static_cast<uintptr_t>(0x3333)));

    // End to end: the production invoker resolves and calls a fake native.
    {
        uint32_t fake_size = 8;
        uintptr_t fake_table[16] = {};
        const uint32_t fake_hash = 0x00001234;
        const uint32_t slot = fake_hash % fake_size;
        fake_table[2 * slot] = static_cast<uintptr_t>(fake_hash);
        fake_table[2 * slot + 1] = reinterpret_cast<uintptr_t>(&FakeNative);
        uintptr_t* fake_table_ptr = fake_table;

        NativeInit(&fake_size, &fake_table_ptr);

        uint32_t result = 0;
        const uint32_t args[1] = { 41 };
        InvokeNative(fake_hash, &result, args, 1);
        CHECK(result == 42);
    }
}
