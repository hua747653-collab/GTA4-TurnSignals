#include "tap_detector.h"

void TapDetector::Update(bool pressed, float dt_ms, int threshold_ms)
{
    if (pressed)
    {
        if (!prev_pressed_)
            hold_ms_ = 0.0f;
        hold_ms_ += dt_ms;
    }
    else if (prev_pressed_ && hold_ms_ < static_cast<float>(threshold_ms))
    {
        tapped_ = true;
    }

    prev_pressed_ = pressed;
}

bool TapDetector::ConsumeTap()
{
    const bool tapped = tapped_;
    tapped_ = false;
    return tapped;
}

void TapDetector::Reset()
{
    prev_pressed_ = false;
    hold_ms_ = 0.0f;
    tapped_ = false;
}
