// How long the real chip would take, for the load check only (scripts/check-load.sh). Runr itself doesn't have this in it.
// Counting instructions isn't enough: most of the waiting is for memory. So this keeps the chip's two caches as well, 16 KB each,
// and adds up what every instruction and every miss costs, in quarters of a tick of the 480 MHz clock.
// The costs are rough ones, from what is known of the chip, and were checked against a real Gloop on 26 December 2026, in per cent:
//   looping 23 (real 23), Heat 44 (50), Hall 89 (82 to 86), Heat + Hall 112 (113 to 114),
//   and with lighter reverbs, Heat + Hall 66 (78 to 79), Heat + Deep Space 96 (90 to 95). So give it 10 either way.
#pragma once

namespace board
{
struct Cost
{
    u64 spent = 0, most = 0;
    u64 counts[4] = {}; // instructions, and misses for code, for the chip's own memory and for the big memory

    template <int Sets, int Ways> struct Cache
    {
        u32 lines[Sets][Ways] = {}; // the newest first. The top bit is spare in every address used, and says it has been written to
        // True if it was there. dirty: something written had to go back first
        bool touch (u32 address, bool writes, bool& dirty)
        {
            const u32 line = (address >> 5) + 1;
            u32* const w = lines[(address >> 5) % Sets];
            for (int i = 0; i < Ways; ++i)
                if ((w[i] & 0x7fffffff) == line)
                {
                    const u32 x = w[i] | (writes ? 0x80000000u : 0);
                    for (; i > 0; --i) w[i] = w[i - 1];
                    w[0] = x;
                    return true;
                }
            dirty = w[Ways - 1] >> 31;
            for (int i = Ways - 1; i > 0; --i) w[i] = w[i - 1];
            w[0] = line | (writes ? 0x80000000u : 0);
            return false;
        }
    };
    Cache<256, 2> code;
    Cache<128, 4> data;
    u32 last = ~0u;

    static constexpr u64 kFlashWait = 25 * 4, kChipWait = 20 * 4, kBigWait = 90 * 4;

    void fetch (u32 address)
    {
        if (address >> 5 == last) return;
        last = address >> 5;
        bool dirty = false;
        if (! code.touch (address, false, dirty)) spent += kFlashWait, ++counts[1];
    }
    void touch (u32 address, bool writes)
    {
        const u32 where = address >> 24;
        if (where == 0x20 || where == 0) return; // as fast as the chip
        if (where != 0x24 && where != 0x08 && where != 0x30 && where >> 2 != 0x30) { spent += 10 * 4; return; }
        bool dirty = false;
        if (data.touch (address, writes, dirty)) return;
        const bool big = where >> 2 == 0x30;
        const u64 wait = big ? kBigWait : where == 8 ? kFlashWait : kChipWait;
        spent += dirty ? wait + wait / 2 : wait;
        ++counts[big ? 3 : 2];
    }
    void step (u32 what, u32 address)
    {
        fetch (address);
        ++counts[0];
        spent += each[what];
    }
    void went() { spent += 4; }

    u8 each[kDos];
    Cost()
    {
        for (u32 i = 0; i < kDos; ++i) each[i] = i < VADD ? 3 : 4;
        for (u32 i : { VDIV, VSQRT }) each[i] = 14 * 4;
        for (u32 i : { VDIVD, VSQRTD }) each[i] = 28 * 4;
        for (u32 i : { VADDD, VSUBD }) each[i] = 3 * 4;
        for (u32 i : { VMULD, VNMULD }) each[i] = 7 * 4;
        for (u32 i : { VMLAD, VMLSD, VNMLAD, VNMLSD, VFMAD, VFMSD, VFNMAD, VFNMSD }) each[i] = 10 * 4;
        for (u32 i : { VMLA, VMLS, VNMLA, VNMLS, VFMA, VFMS, VFNMA, VFNMS }) each[i] = 6;
        for (u32 i : { SDIV, UDIV }) each[i] = 7 * 4;
        for (u32 i : { LDM, STM, VLDM, VSTM }) each[i] = 4 * 4;
        for (u32 i : { MOVI, MOVIF, MOV, MOVF, CMP_I, CMP_R, IT, NOP }) each[i] = 2;
    }
};
inline Cost cost;
} // namespace board
