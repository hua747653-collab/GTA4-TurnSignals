#include "test_main.h"

#include "../src/memory.h"

#include <cstdint>

void TestMemory()
{
    uint8_t buf[] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77 };
    CHECK(ScanPattern(buf, sizeof buf, "22 33 ? 55") == buf + 1);
    CHECK(ScanPattern(buf, sizeof buf, "22 33 ? 99") == nullptr);
    CHECK(ScanPattern(buf, sizeof buf, "") == nullptr);
    CHECK(ScanPattern(buf, sizeof buf, "6? 77") == nullptr); // half-byte wildcard unsupported
}
