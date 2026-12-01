#include "test_main.h"

#include "../src/memory.h"

static int g_hook_calls = 0;

__attribute__((noinline)) static int __cdecl Target(int x)
{
    return x * 2;
}

__attribute__((noinline)) static int __cdecl Detour(int x)
{
    ++g_hook_calls;
    return x * 3;
}

// Volatile pointer keeps the compiler from folding or cloning the call, so the
// call really goes through the patched entry point.
static int(__cdecl* volatile g_target)(int) = &Target;

void TestMinHook()
{
    CHECK(HookInit());

    int(__cdecl * original)(int) = nullptr;
    CHECK(HookCreateAndEnable(reinterpret_cast<void*>(&Target),
                              reinterpret_cast<void*>(&Detour),
                              reinterpret_cast<void**>(&original)));

    CHECK(g_target(5) == 15);
    CHECK(g_hook_calls == 1);
    CHECK(original != nullptr);
    if (original != nullptr)
        CHECK(original(5) == 10);

    HookUninit();
}
