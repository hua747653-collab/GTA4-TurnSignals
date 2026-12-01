#pragma once

#include <cstdint>

struct Settings
{
    uint32_t left_key = 0xDB;
    uint32_t right_key = 0xDD;
    int blink_interval_ms = 400;
    int tap_threshold_ms = 300;
    bool enable_gamepad = true;
    bool debug_log = false;
};

// Parses an ini-like text (sections [Keys] / [Behavior]); unknown keys are
// ignored and invalid values fall back to the defaults above.
Settings ParseSettings(const char* text);

// Reads the ini file; a missing or unreadable file yields defaults.
Settings LoadSettings(const wchar_t* ini_path);
