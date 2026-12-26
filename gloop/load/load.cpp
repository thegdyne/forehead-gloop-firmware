// The load check: plays a .bin on an imitation of the board, one sound after another, and says how hard the real chip would be working.
// Each sound is tried from the same recording, several at once. scripts/check-load.sh builds and runs it.
#define CHIP_COST
#include "board/Board.h"
#include "Load.h"
#include <sys/wait.h>
#include <unistd.h>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr double kRate = 48000, kTicks = 480e6 / kRate * 48; // in the 48 samples it is given at a time

struct Player
{
    board::Board& gloop;
    uint64_t at = 0;
    uint32_t dice = 1;
    float quiet = 1;
    bool jacks = false;      // something quick and different in each
    double loud = 0, sum = 0; // what came out
    bool broken = false;
    void wait (double seconds)
    {
        float in[480], a[480], b[480];
        for (int n = (int) std::lround (seconds * 100); n > 0; --n)
        {
            for (float& x : in) // words, more or less: a low voice, and breath, so that every filter has something to let through
            {
                const double t = (double) at++ / kRate;
                dice = dice * 1664525u + 1013904223u;
                x = (float) (quiet * std::pow (std::max (0., std::sin (t * 9)), 2) * (.25 * std::sin (t * 2 * M_PI * (150 + 100 * std::floor (std::fmod (t, 3)))) + .1 * ((dice >> 8) / 8388608. - 1)));
            }
            float moving[480 / runr::kJackEvery * runr::kColumns] = {};
            if (jacks)
                for (int i = 0; i < 480 / runr::kJackEvery; ++i)
                    for (int k = 0; k < runr::kColumns; ++k)
                        moving[i * runr::kColumns + k] = (float) std::sin (2 * M_PI * (3 + 4 * k) * ((double) at / kRate - (480 - i * runr::kJackEvery) / kRate));
            gloop.play (in, a, b, 480, moving);
            for (int i = 0; i < 480; ++i)
                for (const float x : { a[i], b[i] })
                {
                    if (! (std::fabs (x) <= 1.001f)) broken = true;
                    loud = std::max (loud, (double) std::fabs (x));
                }
        }
    }
    void record() { gloop.record (true, 0); wait (.08); gloop.record (false, 0); wait (.08); }
    void menu() { gloop.setup (true, 0); wait (.08); gloop.setup (false, 0); wait (.2); }
    void click (int k) { gloop.click (k, 0); wait (.15); }
    void turn (int k, int by) { gloop.turn (k, by * 6, 0); }
    void turnAll (int times, int by) // as fast as a hand
    {
        for (; times > 0; --times)
        {
            for (int k = 0; k < runr::kColumns; ++k) turn (k, by);
            wait (.12);
        }
    }
    bool ready() // it has something on its screen, and it stays there
    {
        for (int i = 0; i < 200; ++i)
        {
            wait (.1);
            const uint8_t* d = gloop.draw (0);
            if (std::any_of (d, d + runr::kAcross * runr::kDown, [] (uint8_t x) { return x != 0; }))
            {
                wait (3); // a name at the start, or an effect going to sleep
                return true;
            }
        }
        return false;
    }
    bool says (const char* words) // twice the size, anywhere on the screen, light on dark or dark on light
    {
        struct Words : runr::Screen { using Screen::dots, Screen::text; } w;
        w.text (words, 0, 0, 2);
        const uint8_t* d = gloop.draw (0);
        const int across = std::min (runr::kAcross, (int) std::strlen (words) * 12 + 12); // and nothing after it
        for (int y = 0; y + 16 <= runr::kDown; ++y)
            for (int x = 0; x + across - 12 <= runr::kAcross; ++x)
                for (int flip = 0; flip < 2; ++flip)
                {
                    bool same = true;
                    for (int j = 0; j < 16 && same; ++j)
                        for (int i = 0; i < across - 12 && same; ++i) same = ((d[(y + j) * runr::kAcross + x + i] != 0) != (w.dots[j * runr::kAcross + i] != 0)) == (flip != 0);
                    if (same) return true;
                }
        return false;
    }
    bool find (int k, const char* words) // turns a knob until the screen says so
    {
        for (int i = 0; i < 90; ++i)
        {
            if (says (words)) return true;
            turn (k, 1);
            wait (.1);
        }
        return false;
    }
};
} // namespace

int main (int count, char** given)
{
    if (count < 2) return 2;
    std::vector<uint8_t> file (board::Chip::kFlashSize + 1);
    FILE* f = std::fopen (given[1], "rb");
    const size_t size = f ? std::fread (file.data(), 1, file.size(), f) : 0;
    if (f) std::fclose (f);
    if (! board::Board::looksRight (file.data(), size)) { std::fprintf (stderr, "error: %s isn't a Gloop's .bin\n", given[1]); return 2; }
    const double limit = std::getenv ("LIMIT") ? std::atof (std::getenv ("LIMIT")) : 85;
    const char* const only = std::getenv ("ONLY");
    const char* const exact = std::getenv ("EXACT");
    const bool more = std::getenv ("MORE") != nullptr;

    auto gloop = std::make_unique<board::Board> (file.data(), size);
    std::vector<float> memory (gloop->floatsNeeded ((int) kRate));
    gloop->begin ((int) kRate, memory.data(), 1);
    Player p { *gloop };
    if (! p.ready())
    {
        char why[80];
        gloop->describe (why, sizeof (why));
        std::printf ("CAN'T TELL: it never started. %s\nIt may be asking for more memory than there is.\n", why);
        return 3;
    }
    begin (p);

    std::vector<Load> loads = list();
    if (exact) std::erase_if (loads, [&] (const Load& l) { return l.name != exact; });
    if (only) std::erase_if (loads, [&] (const Load& l) { return l.name.find (only) == std::string::npos; });
    struct Result { double load = 0, loud = 0, counts[4] = {}; int went = 0, broken = 0; };
    std::vector<Result> results (loads.size());
    const size_t together = std::max (1u, std::thread::hardware_concurrency());
    struct Going { pid_t who; int from; size_t which; };
    std::vector<Going> going;
    const auto collect = [&] {
        const Going g = going.front();
        going.erase (going.begin());
        if (read (g.from, &results[g.which], sizeof (Result)) != (ssize_t) sizeof (Result)) results[g.which].went = 0;
        close (g.from);
        waitpid (g.who, nullptr, 0);
        const auto& r = results[g.which];
        if (! r.went) std::printf ("%-28s   ?    COULDN'T GET THERE: the screen never showed it\n", loads[g.which].name.c_str());
        else if (r.broken) std::printf ("%-28s %3.0f%%  BROKEN SOUND\n", loads[g.which].name.c_str(), r.load);
        else if (r.loud < .001) std::printf ("%-28s %3.0f%%  SILENT\n", loads[g.which].name.c_str(), r.load);
        else std::printf ("%-28s %3.0f%%  %s\n", loads[g.which].name.c_str(), r.load, r.load > 100 ? "TOO MUCH" : r.load > limit ? "TOO CLOSE" : "ok");
        if (more && r.went) std::printf ("    in 48 samples: %.0f instructions, misses: %.0f code, %.0f chip, %.0f big\n", r.counts[0], r.counts[1], r.counts[2], r.counts[3]);
        std::fflush (stdout);
    };
    std::fflush (stdout);
    for (size_t i = 0; i < loads.size(); ++i)
    {
        if (going.size() == together) collect();
        int pipes[2];
        if (pipe (pipes)) return 2;
        const pid_t who = fork();
        if (who < 0) return 2;
        if (who == 0)
        {
            Result r;
            r.went = loads[i].play (p) && ! *[&] { static char t[80]; gloop->describe (t, sizeof (t)); return t; }();
            p.wait (.5);
            auto& c = board::cost;
            c.most = 0;
            const board::Cost before = c;
            p.loud = 0;
            p.broken = false;
            if (loads[i].during) loads[i].during (p);
            else p.wait (1);
            r.loud = p.loud;
            r.broken = p.broken;
            r.load = 100 * (double) c.most / 4 / kTicks;
            for (int k = 0; k < 4; ++k) r.counts[k] = (double) (c.counts[k] - before.counts[k]) / 1000;
            const bool sent = write (pipes[1], &r, sizeof (r)) == (ssize_t) sizeof (r);
            _exit (sent ? 0 : 1);
        }
        close (pipes[1]);
        going.push_back ({ who, pipes[0], i });
    }
    while (! going.empty()) collect();

    int over = 0, lost = 0, bad = 0;
    size_t top = 0;
    for (size_t i = 0; i < results.size(); ++i)
    {
        const auto& r = results[i];
        if (! r.went) ++lost;
        else if (r.broken || r.loud < .001) ++bad;
        else if (r.load > limit) ++over;
        if (r.load > results[top].load) top = i;
    }
    if (results.empty()) { std::puts ("CAN'T TELL: nothing was tried"); return 3; }
    std::printf ("\n%d tried. The heaviest: %s, %.0f%%. The limit: %.0f%%\n", (int) results.size(), loads[top].name.c_str(), results[top].load, limit);
    if (over) std::printf ("FAIL: %d too heavy\n", over);
    if (bad) std::printf ("FAIL: %d silent or broken\n", bad);
    if (lost) std::printf ("CAN'T TELL: %d couldn't be reached, so they weren't measured. The check needs looking at, not the effects\n", lost);
    if (! over && ! bad && ! lost) std::puts ("PASS");
    return over || bad ? 1 : lost ? 3 : 0;
}
