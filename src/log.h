#pragma once

// Appends one timestamped line to GTA4.TurnSignals.log next to the .asi.
// Thread-safe; silently does nothing if the file cannot be opened.
void Log(const char* fmt, ...);
