// The Gloop's processor, an ARM Cortex-M7, as far as a firmware built for a Daisy Seed uses it.
// Every instruction is worked out once, before it starts, into something quick to carry out. It writes no machine code of its own,
// so it is allowed to run anywhere a plugin is.
#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace board
{
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t; using i32 = int32_t; using i64 = int64_t;

struct Bus // everything on the board that isn't plain memory
{
    virtual ~Bus() = default;
    virtual u32 read (u32 address, int bytes) = 0;
    virtual void write (u32 address, u32 value, int bytes) = 0;
};

// The names of what an instruction can turn into. The three sums forms: a number, a register, a shifted register. F sets the flags.
#define CHIP_SUMS(X) X (AND) X (BIC) X (ORR) X (ORN) X (EOR) X (ADD) X (ADC) X (SBC) X (SUB) X (RSB)
#define CHIP_SUM_FORMS(n) n##_I, n##_R, n##_S, n##F_I, n##F_R, n##F_S,
#define CHIP_FLOATS(X) X (VADD) X (VSUB) X (VMUL) X (VNMUL) X (VMLA) X (VMLS) X (VNMLA) X (VNMLS) X (VDIV) X (VFMA) X (VFMS) X (VFNMA) X (VFNMS) \
    X (VMOV) X (VABS) X (VNEG) X (VSQRT) X (VCMP) X (VCMPZ) X (VTOS) X (VTOU) X (VTOSR) X (VTOUR) X (VOFS) X (VOFU) X (VSEL) X (VMAX) X (VMIN) X (VRINT) X (VFIX) X (VUNFIX)
#define CHIP_REST(X) X (UNKNOWN) X (IT) X (WHEN) X (NOP) X (MOVI) X (MOVIF) X (MOV) X (MOVF) X (MOVT) X (MVN) X (MVNF) X (SHIFT) X (SHIFTF) X (SHIFTR) X (SHIFTRF) \
    X (CMP_I) X (CMP_R) X (CMP_S) X (CMN_I) X (CMN_S) X (TST_I) X (TST_S) X (TEQ_I) X (TEQ_S) \
    X (B) X (BL) X (BX) X (BLX) X (CBZ) X (CBNZ) X (TBB) X (TBH) \
    X (BEQ) X (BNE) X (BCS) X (BCC) X (BMI) X (BPL) X (BVS) X (BVC) X (BHI) X (BLS) X (BGE) X (BLT) X (BGT) X (BLE) \
    X (LDR) X (LDRB) X (LDRH) X (LDRSB) X (LDRSH) X (STR) X (STRB) X (STRH) X (LDRX) X (LDRBX) X (LDRHX) X (LDRSBX) X (LDRSHX) X (STRX) X (STRBX) X (STRHX) \
    X (LDRW) X (LDRBW) X (LDRHW) X (LDRSBW) X (LDRSHW) X (STRW) X (STRBW) X (STRHW) X (LDRD) X (STRD) X (LDM) X (STM) X (STREX) X (LDPC) \
    X (MUL) X (MLA) X (MLS) X (SMULL) X (UMULL) X (SMLAL) X (UMLAL) X (UMAAL) X (SDIV) X (UDIV) X (SMULXY) X (SMLAXY) X (SMULW) X (SMLALXY) X (SMMUL) X (SMLAD) \
    X (CLZ) X (RBIT) X (REV) X (REV16) X (REVSH) X (BFI) X (SBFX) X (UBFX) X (SSAT) X (USAT) X (EXTEND) X (PKH) X (UADD8) X (SEL) X (QADD) \
    X (MRS) X (MSR) X (CPS) X (VLDR) X (VSTR) X (VLDRD) X (VSTRD) X (VLDM) X (VSTM) X (VMOVI) X (VMOVID) X (VTOR) X (VFROMR) X (VTORR) X (VFROMRR) X (VMRS) X (VMSR) X (VWIDEN) X (VNARROW)

enum Do : u16
{
#define X(n) CHIP_SUM_FORMS (n)
    CHIP_SUMS (X)
#undef X
#define X(n) n, n##D,
    CHIP_FLOATS (X)
#undef X
#define X(n) n,
    CHIP_REST (X)
#undef X
    kDos
};
} // namespace board

#ifdef CHIP_COST // only for the load check
 #include "Cost.h"
 #define CHIP_STEP { cost.step (o->what == WHEN ? o->then : o->what, HERE); }
 #define CHIP_WENT cost.went();
 #define CHIP_TOUCH(address, writes) cost.touch (address, writes);
#else
 #define CHIP_STEP
 #define CHIP_WENT
 #define CHIP_TOUCH(address, writes)
#endif

namespace board
{

class Chip
{
public:
    static constexpr u32 kFlash = 0x08000000, kFlashSize = 0x20000, kReturn = 0x1fff0000; // kReturn: where an interrupt goes back to

    u32 r[17] = {}; // 13 is the stack, 14 where to go back to, 15 where it is, and 16 is always 0
    alignas (8) u32 s[32] = {};
    u32 nz = 1, c = 0, v = 0, ge = 0, fpscr = 0, off = 0; // off: interrupts held back
    u32 stopped = 0;              // the address of something it doesn't know, if it met one
    u64 steps = 0;

    explicit Chip (Bus& b) : bus (b) {}

    void memory (u32 address, u8* p, u32 size) // size is a power of two. It repeats through its 16 MB
    {
        map[address >> 24] = { p, size - 1 };
    }
    void load (const u8* flash) // all kFlashSize of it
    {
        code.assign (kFlashSize / 2 + 2, {});
        std::memcpy (rom.data(), flash, kFlashSize);
        // Numbers sit among the instructions, so every place is read as if it might be a beginning
        for (u32 at = 0; at < kFlashSize; at += 2) code[at / 2] = decode (at);
    }

    void start (u32 pc) { r[15] = pc & ~1u; stopped = 0; }

    // Goes on from r[15] for about this many steps. True if it came to kReturn
    bool run (i64 enough);

    // An interrupt: the whole function at pc, and then everything is as it was
    bool call (u32 pc)
    {
        struct Kept { u32 r[17], s[32], nz, c, v, ge, fpscr; } k;
        std::memcpy (k.r, r, sizeof (r));
        std::memcpy (k.s, s, sizeof (s));
        k.nz = nz, k.c = c, k.v = v, k.ge = ge, k.fpscr = fpscr;
        r[13] = (r[13] - 0x70) & ~7u;
        r[14] = kReturn | 1;
        r[15] = pc & ~1u;
        const bool done = run (50000000);
        std::memcpy (r, k.r, sizeof (r));
        std::memcpy (s, k.s, sizeof (s));
        nz = k.nz, c = k.c, v = k.v, ge = k.ge, fpscr = k.fpscr;
        return done;
    }

    template <typename T> T read (u32 a)
    {
        CHIP_TOUCH (a, false)
        const auto& m = map[a >> 24];
        if (m.p) { T t; std::memcpy (&t, m.p + (a & m.mask), sizeof (T)); return t; }
        return (T) bus.read (a, sizeof (T));
    }
    template <typename T> void write (u32 a, T t)
    {
        CHIP_TOUCH (a, true)
        const auto& m = map[a >> 24];
        if (m.p) std::memcpy (m.p + (a & m.mask), &t, sizeof (T));
        else bus.write (a, (u32) t, sizeof (T));
    }

    // For the check: one instruction, w, put at the address in r[15] and carried out
    void one (u32 w, int bytes)
    {
        const u32 at = r[15] - kFlash;
        std::memcpy (rom.data() + at, &w, (size_t) bytes);
        code[at / 2] = decode (at);
        code[at / 2 + code[at / 2].len] = {};
        run (1);
    }

    struct Op { u16 what = UNKNOWN; u8 d = 0, n = 0, m = 0, k = 0, len = 1, cond = 14; u16 then = 0; u32 imm = 0; };
    Op decode (u32 at) const; // for the check, too

private:
    struct Block { u8* p = nullptr; u32 mask = 0; };
    Bus& bus;
    Block map[256];
    std::vector<Op> code;
    std::vector<u8> rom = std::vector<u8> (kFlashSize + 8);

    u32 half (u32 at) const { u16 h; std::memcpy (&h, rom.data() + (at & (kFlashSize - 1)), 2); return h; }
    u32 word (u32 at) const { return half (at) | half (at + 2) << 16; }
    void when (u32 at) // IT: which of the next one to four go ahead. Done when it is first come to, because a number can look like one
    {
        const u32 h = half (at), first = h >> 4 & 15;
        u32 mask = h & 15;
        const int count = 4 - std::countr_zero (mask);
        if (first == 15) return;
        for (int i = 0; i < count; ++i)
        {
            const u32 cond = i ? (first & 14) | (mask >> 3 & 1) : first;
            if (i) mask <<= 1;
            at += i ? 0 : 2;
            if (at >= kFlashSize) return;
            Op o = decode (at, true);
            if (cond < 14)
            {
                o.then = o.what;
                o.what = WHEN;
                o.cond = (u8) cond;
            }
            code[at / 2] = o;
            at += o.len * 2;
        }
    }
    Op decode (u32 at, bool quiet) const;
    static Op unknown (int len) { Op o; o.len = (u8) len; return o; }

    bool holds (u32 cond) const
    {
        const bool N = nz >> 31, Z = ! nz;
        switch (cond >> 1)
        {
            case 0: return Z != (cond & 1);
            case 1: return (c != 0) != (cond & 1);
            case 2: return N != (cond & 1);
            case 3: return (v != 0) != (cond & 1);
            case 4: return (c && ! Z) != (cond & 1);
            case 5: return (N == (v != 0)) != (cond & 1);
            case 6: return (! Z && N == (v != 0)) != (cond & 1);
            default: return true;
        }
    }
    static u32 ror (u32 x, u32 n) { return std::rotr (x, (int) (n & 31)); }
    // Shifts by a fixed amount: k is the kind in the low two bits and the amount above. LSR and ASR by 0 mean 32, ROR by 0 means through the carry
    u32 shifted (u32 x, u32 k) const
    {
        const u32 n = k >> 2;
        switch (k & 3)
        {
            case 0: return x << n;
            case 1: return n ? x >> n : 0;
            case 2: return (u32) ((i32) x >> (n ? n : 31));
            default: return n ? ror (x, n) : c << 31 | x >> 1;
        }
    }
    u32 shiftedOut (u32 x, u32 k) const // the carry
    {
        const u32 n = k >> 2;
        switch (k & 3)
        {
            case 0: return n ? x >> (32 - n) & 1 : c;
            case 1: case 2: return n ? x >> (n - 1) & 1 : x >> 31;
            default: return n ? x >> (n - 1) & 1 : x & 1;
        }
    }
    u32 shiftedBy (u32 x, u32 kind, u32 n, u32& out) const // by a register
    {
        n &= 255;
        if (! n) return x;
        switch (kind)
        {
            case 0: out = n > 32 ? 0 : x >> (32 - n) & 1; return n > 31 ? 0 : x << n;
            case 1: out = n > 32 ? 0 : x >> (n - 1) & 1; return n > 31 ? 0 : x >> n;
            case 2: out = n > 31 ? x >> 31 : x >> (n - 1) & 1; return (u32) ((i32) x >> std::min (n, 31u));
            default: x = ror (x, n); out = x >> 31; return x;
        }
    }
    float f (u32 i) const { return std::bit_cast<float> (s[i]); }
    void f (u32 i, float x) { s[i] = std::bit_cast<u32> (x); }
    double g (u32 i) const { double x; std::memcpy (&x, s + i, 8); return x; }
    void g (u32 i, double x) { std::memcpy (s + i, &x, 8); }
    template <typename F> void compare (F a, F b) { fpscr = (fpscr & 0x0fffffff) | (a != a || b != b ? 3u : a == b ? 6u : a < b ? 8u : 2u) << 28; }
    static i32 toSigned (double x) { return x != x ? 0 : x >= 2147483647. ? 2147483647 : x <= -2147483648. ? (i32) 0x80000000 : (i32) x; }
    static u32 toUnsigned (double x) { return x != x || x <= 0 ? 0 : x >= 4294967295. ? 0xffffffffu : (u32) x; }
    template <typename F> static F rounded (F x, u32 how) { return how == 0 ? std::round (x) : how == 2 ? std::ceil (x) : how == 3 ? std::floor (x) : how == 4 ? std::trunc (x) : std::nearbyint (x); }
    u32 special (u32 which) const
    {
        const u32 apsr = (nz >> 31) << 31 | (nz ? 0u : 1u) << 30 | c << 29 | v << 28 | ge << 16;
        return which < 4 ? apsr : which == 8 || which == 9 ? r[13] : which == 16 ? off : which == 20 ? 4 : 0;
    }
};
} // namespace board

#include "Decode.h"
#include "Run.h"
