#pragma once

#include <cstdint>

// Resolves a native handler from a script native table laid out as pairs
// [hash, function] with open addressing (same algorithm as FusionFix).
void* ResolveNative(void** table, uint32_t table_size, uint32_t hash);

// Points the invoker at the game's scrEngine globals. Call once after the
// patterns for ms_dwNativeTableSize / ms_pNatives have been resolved.
void NativeInit(uint32_t* table_size_ptr, uintptr_t** natives_ptr);

// The game's own native lookup function (stdcall, hash -> handler). Preferred
// over table indexing when found; pass nullptr to disable.
void NativeSetLookup(void* lookup_function);

// Calls a game native by hash. Args are raw 32-bit values in call order
// (ints, handles, bools as 0/1, floats bit-cast). Result (if any) is a
// 32-bit value written to *result.
void InvokeNative(uint32_t hash, void* result, const uint32_t* args, int argc);

void N_SetIndicatorLights(uint32_t vehicle, bool on);
void N_SetHazardLights(uint32_t vehicle, bool on);
uint32_t N_GetPlayerId();
uint32_t N_ConvertToPlayerIndex(uint32_t player_id);
bool N_GetPlayerChar(uint32_t player_index, uint32_t* ped);
bool N_GetCarCharIsUsing(uint32_t ped, uint32_t* vehicle);
float N_Timestep();
