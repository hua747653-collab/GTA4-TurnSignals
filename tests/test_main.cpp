#include "test_main.h"

int g_failures = 0;

int main()
{
    TestMemory();
    TestMinHook();
    TestSettings();
    TestTap();
    TestController();
    TestNativeResolve();

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
