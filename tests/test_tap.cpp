#include "test_main.h"

#include "../src/tap_detector.h"

void TestTap()
{
    TapDetector t;
    t.Update(true, 100);
    t.Update(false, 16);
    CHECK(t.ConsumeTap()); // 100ms tap
    CHECK(!t.ConsumeTap()); // consumed once

    t.Update(true, 290);
    t.Update(false, 16);
    CHECK(t.ConsumeTap()); // 290ms still a tap

    t.Update(true, 300);
    t.Update(false, 16);
    CHECK(!t.ConsumeTap()); // exactly 300ms is not a tap

    t.Update(true, 301);
    t.Update(false, 16);
    CHECK(!t.ConsumeTap()); // held too long

    t.Update(true, 100);
    t.Update(true, 500);
    t.Update(false, 16);
    CHECK(!t.ConsumeTap()); // continuous hold is not a tap

    t.Update(false, 16);
    CHECK(!t.ConsumeTap()); // released without ever pressing is not a tap

    t.Reset();
    t.Update(true, 10);
    t.Update(false, 16);
    CHECK(t.ConsumeTap()); // works after Reset

    // custom threshold
    TapDetector c;
    c.Update(true, 200, 100);
    c.Update(false, 16, 100);
    CHECK(!c.ConsumeTap()); // 200ms > 100ms threshold
}
