#pragma once

// Starts the initialization thread: waits for the game, resolves patterns,
// installs the two hooks. Returns immediately.
void StartInitialization();

// Called from DllMain(PROCESS_DETACH).
void ShutdownGame();
