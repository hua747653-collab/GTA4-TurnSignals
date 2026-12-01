#include "test_main.h"

#include "../src/controller.h"

#include <cstddef>
#include <vector>

struct FakeSink : LampSink
{
    std::vector<bool> ind;
    std::vector<bool> haz;
    void SetIndicator(bool on) override { ind.push_back(on); }
    void SetHazard(bool on) override { haz.push_back(on); }
};

void TestController()
{
    // left tap turns the left blinker on; it toggles every 400ms
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s);
        CHECK(c.CurrentBlinker() == 1);
        CHECK(!s.ind.empty() && s.ind.back() == true);
        c.Update(true, 400, false, false, s);
        CHECK(s.ind.back() == false);
        c.Update(true, 400, false, false, s);
        CHECK(s.ind.back() == true);
        CHECK(!c.HazardOn());
    }

    // tapping the left key again turns it off
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s);
        c.Update(true, 16, true, false, s);
        CHECK(c.CurrentBlinker() == 0);
        CHECK(s.ind.back() == false);
    }

    // switching left to right: finish the current on/off cycle first
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s); // left on
        c.Update(true, 400, false, false, s); // wait past the hazard window
        c.Update(true, 16, false, true, s); // right tapped -> pending
        CHECK(c.CurrentBlinker() == 1); // still left
        c.Update(true, 400, false, false, s); // off half is done -> right activates
        CHECK(c.CurrentBlinker() == 2);
        CHECK(s.ind.back() == true);
    }

    // both taps in one frame toggles hazard on, then off
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, true, s);
        CHECK(c.HazardOn());
        CHECK(s.haz.back() == true);
        CHECK(c.CurrentBlinker() == 0);
        c.Update(true, 16, true, true, s);
        CHECK(!c.HazardOn());
        CHECK(s.haz.back() == false);
    }

    // hazard on, then left tap: hazard off, left blinker on
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, true, s);
        c.Update(true, 16, true, false, s);
        CHECK(!c.HazardOn());
        CHECK(c.CurrentBlinker() == 1);
    }

    // leaving the vehicle turns everything off and resets
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s);
        c.Update(false, 16, false, false, s);
        CHECK(c.CurrentBlinker() == 0 && !c.HazardOn());
        CHECK(s.ind.back() == false);
        CHECK(s.haz.back() == false);

        const size_t ind_size = s.ind.size();
        const size_t haz_size = s.haz.size();
        c.Update(false, 16, false, false, s);
        CHECK(s.ind.size() == ind_size && s.haz.size() == haz_size); // idle: no repeated calls
    }

    // hazard on, then leaving: both off
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, true, s);
        c.Update(false, 16, false, false, s);
        CHECK(!c.HazardOn());
        CHECK(s.haz.back() == false);
    }

    // sequential taps within 300ms toggle hazard: left, then right 200ms later
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s); // left tap opens left
        CHECK(c.CurrentBlinker() == 1);
        c.Update(true, 200, false, false, s); // 200ms pass
        c.Update(true, 16, false, true, s); // right tap within window -> hazard
        CHECK(c.HazardOn());
        CHECK(c.CurrentBlinker() == 0);
        CHECK(!s.haz.empty() && s.haz.back() == true);
        CHECK(!s.ind.empty() && s.ind.back() == false); // the left blinker opened a moment ago is cancelled
    }

    // sequential taps outside the window do not combine
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, false, s); // left tap
        c.Update(true, 400, false, false, s); // too late
        c.Update(true, 16, false, true, s); // right tap -> normal switch, no hazard
        CHECK(!c.HazardOn());
        CHECK(c.CurrentBlinker() == 1); // still finishing the left cycle
    }

    // sequential taps toggle hazard off too
    {
        FakeSink s;
        TurnSignalController c;
        c.Update(true, 16, true, true, s); // hazard on
        CHECK(c.HazardOn());
        c.Update(true, 16, true, false, s); // left tap turns hazard off, opens left
        CHECK(!c.HazardOn());
        c.Update(true, 100, false, false, s);
        c.Update(true, 16, false, true, s); // right tap within window -> hazard back on
        CHECK(c.HazardOn());
        CHECK(c.CurrentBlinker() == 0);
        CHECK(!s.haz.empty() && s.haz.back() == true);
    }
}
