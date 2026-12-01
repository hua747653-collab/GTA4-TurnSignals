#pragma once

// Detects a "tap": the key was pressed, held for less than threshold_ms, and
// released. A press that is held for threshold_ms or longer is not a tap.
class TapDetector
{
public:
    void Update(bool pressed, float dt_ms, int threshold_ms = 300);
    bool ConsumeTap();
    void Reset();

private:
    bool prev_pressed_ = false;
    float hold_ms_ = 0.0f;
    bool tapped_ = false;
};
