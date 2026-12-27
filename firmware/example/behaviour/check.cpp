// Does Four Tones do what BEHAVIOUR.md says? Each line there is checked here by the same words, and each row of the table by its name.
// Leave one out of either and the build stops. runr/Behaviour.h has the hands that play it.
#include "../../../runr/Behaviour.h"
#include "../TheFirmware.h"

struct Rig : runr::Hands<TheFirmware>
{
    Rig() { listening = true; pots (.8f, 0, 0, 0); wait (200); }
    double note() // the first column's, from the sound: how often it comes up through nothing
    {
        std::vector<float> tape;
        wait (60);
        tapeA = &tape;
        wait (500);
        tapeA = nullptr;
        double first = -1, last = -1;
        int times = 0;
        for (size_t i = 1; i < tape.size(); ++i)
            if (tape[i - 1] < 0 && tape[i] >= 0)
            {
                last = (double) i - tape[i] / (tape[i] - tape[i - 1]);
                if (first < 0) first = last;
                else ++times;
            }
        return times ? 12 * std::log2 (times * kRate / (last - first) / 110) : -99;
    }
    void twist (int way, double howLong = 500)
    {
        for (int n = 0; n < runr::kHalfTurn; ++n)
        {
            count (0, way);
            wait (howLong / runr::kHalfTurn);
        }
    }
};
bool near (double a, double b) { return std::fabs (a - b) < .05; }

int main (int, char** args)
{
    runr::Agreed agreed (args[1]);

    std::array<double, 3> went {};
    for (size_t k = 0; k < 3; ++k)
    {
        Rig r;
        r.wait (1000);
        const double was = r.note();
        r.twist (1, runr::kHandSpeeds[k]);
        went[k] = r.note() - was;
    }
    agreed.halfTurn ("Note", went);

    Rig r;
    const double first = r.note();
    bool oneWay = true, ends = true;
    for (const int way : { 1, -1 })
    {
        double was = r.note();
        for (int n = 0; n < 7; ++n)
        {
            r.twist (way);
            const double is = r.note();
            oneWay = oneWay && (is - was) * way > -.05;
            if (n > 4) ends = ends && near (is, way > 0 ? 48 : 0);
            was = is;
        }
    }
    agreed.is (oneWay, "Turning a silver knob to the right never lowers the note, and to the left never raises it.");
    agreed.is (ends, "The note goes from 0 to 48, and stays at each end.");
    r.twist (1);
    r.press (0);
    agreed.is (near (r.note(), first), "Pressing a silver knob goes back to its first note.");

    r.volts[0] = 1 / runr::kJackVolts;
    agreed.is (near (r.note(), first + 12), "One volt in a jack raises its note an octave.");
    r.volts[0] = 0;

    r.record();
    const bool stopped = r.heard (500) < 1e-3f;
    r.record();
    agreed.is (stopped && r.heard (500) > .1f, "Record stops the tones, and starts them again.");

    bool sides = true;
    for (int i = 0; i < runr::kColumns; ++i)
    {
        r.pots (i == 0, i == 1, i == 2, i == 3);
        r.wait (300);
        r.heard (300);
        sides = sides && (i % 2 ? r.loudB > .1f && r.loudA < 1e-3f : r.loudA > .1f && r.loudB < 1e-3f);
    }
    agreed.is (sides, "Columns 1 and 3 come out of A only, and 2 and 4 out of B only.");
    r.pots (0, 0, 0, 0);
    r.wait (300);
    agreed.is (r.heard (300) < 1e-4f, "A white knob right down is silent.");
    return agreed.finish();
}
