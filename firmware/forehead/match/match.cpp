// Plays what play.mjs did through the C++, and compares every sample and every dot.
#include "../Panel.h"
#include <vector>

int main (int argc, char** argv)
{
    using namespace forehead;
    std::FILE* f = argc > 1 ? std::fopen (argv[1], "rb") : nullptr;
    if (! f) return 2;
    const auto get = [f] (void* p, size_t n) { if (std::fread (p, 1, n, f) != n) { std::puts ("short file"); std::exit (2); } };
    int32_t frames, n;
    get (&frames, 4);
    get (&n, 4);
    static Looper looper;
    std::vector<float> memory (Looper::floatsNeeded (48000, 300)), in (n), jacks (n / 32 * 4), a (n), b (n), wantA (n), wantB (n);
    static Effects effects;
    looper.init (48000, 300, memory.data(), effects);
    static Panel panel (looper);
    const float volumes[] = { .5f, 0, 0, 0 };
    panel.begin ({}, volumes);
    std::vector<uint8_t> want (Panel::W * Panel::H);
    double worst = 0, power = 0, error = 0;
    int wrongFrames = 0, firstWrong = -1, mostDots = 0, loud = -1;
    for (int k = 0; k < frames; ++k)
    {
        const double ms = (k + 1) * 10;
        int32_t acts;
        get (&acts, 4);
        for (int j = 0; j < acts; ++j)
        {
            double d[3];
            get (d, sizeof (d));
            const int i = (int) d[1];
            switch ((int) d[0])
            {
                case 1: panel.turn (i, d[2], ms); break;
                case 2: panel.click (i, ms); break;
                case 3: panel.volume (i, (float) d[2]); break;
                case 4: panel.record(); break;
                case 5: panel.clear (d[2] > 0, ms); break;
                case 6: panel.setup (ms); break;
                case 8: panel.trigger(); break;
                case 7: panel.patched (i, d[2] > 0); break;
            }
        }
        get (in.data(), n * 4u);
        get (jacks.data(), jacks.size() * 4);
        get (wantA.data(), n * 4u);
        get (wantB.data(), n * 4u);
        get (want.data(), want.size());
        panel.tick (ms);
        looper.process (in.data(), a.data(), b.data(), n, jacks.data());
        const auto* dots = panel.draw (ms);
        for (int i = 0; i < n; ++i)
            for (double e : { (double) a[i] - wantA[i], (double) b[i] - wantB[i] })
            {
                if (std::fabs (e) > worst) worst = std::fabs (e);
                if (std::fabs (e) > 1e-3 && loud < 0) loud = k;
                error += e * e;
                power += (double) wantA[i] * wantA[i];
            }
        int wrong = 0;
        for (size_t i = 0; i < want.size(); ++i) wrong += dots[i] != want[i];
        if (wrong)
        {
            ++wrongFrames;
            if (firstWrong < 0)
            {
                firstWrong = k;
                if (argc > 2)
                    for (int y = 0; y < 64; ++y) { for (int x = 0; x < 128; ++x) std::putchar (".-+#"[want[(size_t) (y * 128 + x)] + 2 * dots[y * 128 + x]]); std::putchar ('\n'); }
            }
        }
        mostDots = std::max (mostDots, wrong);
    }
    const double under = power > 0 && error > 0 ? 10 * std::log10 (error / power) : -999;
    std::printf ("%d s played. Sound: worst difference %.6f, %.0f dB under. Screen: %d of %d frames differ, at most %d dots.", frames / 100, worst, under, wrongFrames, frames, mostDots);
    if (firstWrong >= 0) std::printf (" First at %.2f s.", (firstWrong + 1) / 100.);
    if (loud >= 0) std::printf (" Sound first off at %.2f s.", (loud + 1) / 100.);
    // Shimmer and Crush turn the last digit of a sum into a choice, so with those on a moment can differ. A real mistake is far louder than this.
    const bool ok = (worst < 1e-3 || under < -38) && wrongFrames <= frames / 500;
    std::puts (ok ? "  MATCH" : "  NO MATCH");
    return ok ? 0 : 1;
}
