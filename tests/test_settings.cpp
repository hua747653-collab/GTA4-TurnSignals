#include "test_main.h"

#include "../src/settings.h"

void TestSettings()
{
    Settings d = ParseSettings("");
    CHECK(d.left_key == 0xDB && d.right_key == 0xDD);
    CHECK(d.blink_interval_ms == 400 && d.tap_threshold_ms == 300);
    CHECK(d.enable_gamepad && !d.debug_log);

    Settings s = ParseSettings(
        "[Keys]\nLeft=0x41\nRight=66\n"
        "[Behavior]\nBlinkIntervalMs=250\nTapThresholdMs=0\nEnableGamepad=0\nDebugLog=1\n");
    CHECK(s.left_key == 0x41);
    CHECK(s.right_key == 66);
    CHECK(s.blink_interval_ms == 250);
    CHECK(s.tap_threshold_ms == 300); // 0 is out of range
    CHECK(!s.enable_gamepad && s.debug_log);

    Settings bad = ParseSettings("garbage\n[Behavior]\nBlinkIntervalMs=abc\nTapThresholdMs=-5\n");
    CHECK(bad.blink_interval_ms == 400 && bad.tap_threshold_ms == 300);
}
