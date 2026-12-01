// Test-only stand-in for log.cpp so production units that call Log() link
// without touching the real log file or the DLL module handle.
void Log(const char*, ...)
{
}
