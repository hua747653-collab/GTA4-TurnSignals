#pragma once

#include <cstddef>
#include <cstdint>

// Finds the first occurrence of a byte pattern such as "55 8B EC ? 8B".
// '?' matches any single byte. Returns nullptr for an empty or malformed
// pattern (including half-byte wildcards like '6?') or when not found.
const uint8_t* ScanPattern(const uint8_t* base, size_t size, const char* pattern);

// Same, but returns the occurrence_index-th match (0 = first).
const uint8_t* ScanPatternNth(const uint8_t* base, size_t size, const char* pattern,
                              int occurrence_index);

// MinHook lifecycle: call once, HookCreateAndEnable per target, HookUninit
// before unload.
bool HookInit();
bool HookCreateAndEnable(void* target, void* detour, void** original);
void HookUninit();
