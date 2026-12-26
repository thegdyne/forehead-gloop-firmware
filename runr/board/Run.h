// Carrying instructions out.
#pragma once

namespace board
{
inline bool Chip::run (i64 enough)
{
    static const void* const way[] = {
#define X(n) &&L_##n##_I, &&L_##n##_R, &&L_##n##_S, &&L_##n##F_I, &&L_##n##F_R, &&L_##n##F_S,
        CHIP_SUMS (X)
#undef X
#define X(n) &&L_##n, &&L_##n##D,
        CHIP_FLOATS (X)
#undef X
#define X(n) &&L_##n,
        CHIP_REST (X)
#undef X
    };
    const Op* const base = code.data();
    const Op* o;
    const Op* from; // where it last arrived. What it did since is counted when it leaves
    i64 left = enough;
    u32 to = r[15];

#define GO goto *way[o->what]
#define NEXT { CHIP_STEP o += o->len; GO; }
#define HERE (kFlash + (u32) (o - base) * 2)
#define AFTER (HERE + o->len * 2u)
#define JUMP(address) { CHIP_STEP CHIP_WENT to = (address); left -= o - from + 1; goto arrive; }
#define D r[o->d]
#define N r[o->n]
#define M r[o->m]
#define I o->imm

arrive:
    if ((to - kFlash) >= kFlashSize || left <= 0)
    {
        steps += (u64) (enough - left);
        r[15] = to;
        if (to == kReturn) return true;
        if ((to - kFlash) >= kFlashSize) stopped = to | 1;
        return false;
    }
    o = from = base + ((to - kFlash) >> 1);
    GO;

L_UNKNOWN:
    stopped = r[15] = HERE;
    steps += (u64) (enough - left);
    return false;
L_IT:
    when ((u32) (o - base) * 2);
    code[(size_t) (o - base)].what = NOP;
    NEXT
L_WHEN:
    if (! holds (o->cond)) NEXT
    r[15] = HERE + 4;
    goto *way[o->then];
L_NOP: NEXT

// ---- sums
#define ADDS(a, b, carryIn) { const u32 x_ = a, y_ = b; const u64 t_ = (u64) x_ + y_ + (carryIn); nz = (u32) t_; c = (u32) (t_ >> 32); v = ((x_ ^ nz) & (y_ ^ nz)) >> 31; }
#define LOGIC(name, sum) \
    L_##name##_I: { const u32 y = I; D = sum; } NEXT \
    L_##name##_R: { const u32 y = M; D = sum; } NEXT \
    L_##name##_S: { const u32 y = shifted (M, o->k); D = sum; } NEXT \
    L_##name##F_I: { const u32 y = I; if (o->k < 2) c = o->k; D = nz = sum; } NEXT \
    L_##name##F_R: { const u32 y = M; D = nz = sum; } NEXT \
    L_##name##F_S: { const u32 y = shifted (M, o->k); c = shiftedOut (M, o->k); D = nz = sum; } NEXT
#define ARITH(name, a, b, carryIn) \
    L_##name##_I: { const u32 y = I; D = (a) + (b) + (carryIn); } NEXT \
    L_##name##_R: { const u32 y = M; D = (a) + (b) + (carryIn); } NEXT \
    L_##name##_S: { const u32 y = shifted (M, o->k); D = (a) + (b) + (carryIn); } NEXT \
    L_##name##F_I: { const u32 y = I; ADDS (a, b, carryIn) D = nz; } NEXT \
    L_##name##F_R: { const u32 y = M; ADDS (a, b, carryIn) D = nz; } NEXT \
    L_##name##F_S: { const u32 y = shifted (M, o->k); ADDS (a, b, carryIn) D = nz; } NEXT
    LOGIC (AND, N & y)
    LOGIC (BIC, N & ~y)
    LOGIC (ORR, N | y)
    LOGIC (ORN, N | ~y)
    LOGIC (EOR, N ^ y)
    ARITH (ADD, N, y, 0)
    ARITH (ADC, N, y, c)
    ARITH (SBC, N, ~y, c)
    ARITH (SUB, N, ~y, 1)
    ARITH (RSB, ~N, y, 1)
#undef LOGIC
#undef ARITH
L_MOVI: D = I; NEXT
L_MOVIF: D = nz = I; if (o->k < 2) c = o->k; NEXT
L_MOV: D = M; NEXT
L_MOVF: D = nz = M; NEXT
L_MOVT: D = (D & 0xffff) | I << 16; NEXT
L_MVN: D = ~M; NEXT
L_MVNF: D = nz = ~M; NEXT
L_SHIFT: D = shifted (M, o->k); NEXT
L_SHIFTF: { const u32 x = M; nz = shifted (x, o->k); c = shiftedOut (x, o->k); D = nz; } NEXT
L_SHIFTR: { u32 out = c; D = shiftedBy (N, o->k, M, out); } NEXT
L_SHIFTRF: { u32 out = c; D = nz = shiftedBy (N, o->k, M, out); c = out; } NEXT
L_CMP_I: ADDS (N, ~I, 1) NEXT
L_CMP_R: ADDS (N, ~M, 1) NEXT
L_CMP_S: ADDS (N, ~shifted (M, o->k), 1) NEXT
L_CMN_I: ADDS (N, I, 0) NEXT
L_CMN_S: ADDS (N, shifted (M, o->k), 0) NEXT
L_TST_I: nz = N & I; if (o->k < 2) c = o->k; NEXT
L_TST_S: nz = N & shifted (M, o->k); c = shiftedOut (M, o->k); NEXT
L_TEQ_I: nz = N ^ I; if (o->k < 2) c = o->k; NEXT
L_TEQ_S: nz = N ^ shifted (M, o->k); c = shiftedOut (M, o->k); NEXT

// ---- going somewhere
L_B: JUMP (I)
L_BL: r[14] = AFTER | 1; JUMP (I)
L_BX: JUMP (M & ~1u)
L_BLX: { const u32 a = M; r[14] = AFTER | 1; JUMP (a & ~1u) }
L_CBZ: if (! N) JUMP (I) NEXT
L_CBNZ: if (N) JUMP (I) NEXT
L_TBB: { const u32 b = o->n == 15 ? HERE + 4 : N; JUMP (HERE + 4 + 2 * read<u8> (b + M)) }
L_TBH: { const u32 b = o->n == 15 ? HERE + 4 : N; JUMP (HERE + 4 + 2 * read<u16> (b + 2 * M)) }
L_BEQ: if (! nz) JUMP (I) NEXT
L_BNE: if (nz) JUMP (I) NEXT
L_BCS: if (c) JUMP (I) NEXT
L_BCC: if (! c) JUMP (I) NEXT
L_BMI: if (nz >> 31) JUMP (I) NEXT
L_BPL: if (! (nz >> 31)) JUMP (I) NEXT
L_BVS: if (v) JUMP (I) NEXT
L_BVC: if (! v) JUMP (I) NEXT
L_BHI: if (c && nz) JUMP (I) NEXT
L_BLS: if (! c || ! nz) JUMP (I) NEXT
L_BGE: if (nz >> 31 == v) JUMP (I) NEXT
L_BLT: if (nz >> 31 != v) JUMP (I) NEXT
L_BGT: if (nz && nz >> 31 == v) JUMP (I) NEXT
L_BLE: if (! nz || nz >> 31 != v) JUMP (I) NEXT

// ---- memory
#define LOADS(form, address, after) \
    L_LDR##form: { const u32 a = address; const u32 x = read<u32> (a); after; if (o->d == 15) JUMP (x & ~1u) D = x; } NEXT \
    L_LDRB##form: { const u32 a = address; const u32 x = read<u8> (a); after; D = x; } NEXT \
    L_LDRH##form: { const u32 a = address; const u32 x = read<u16> (a); after; D = x; } NEXT \
    L_LDRSB##form: { const u32 a = address; const u32 x = (u32) (i32) (int8_t) read<u8> (a); after; D = x; } NEXT \
    L_LDRSH##form: { const u32 a = address; const u32 x = (u32) (i32) (int16_t) read<u16> (a); after; D = x; } NEXT \
    L_STR##form: { const u32 a = address; write<u32> (a, D); after; } NEXT \
    L_STRB##form: { const u32 a = address; write<u8> (a, (u8) D); after; } NEXT \
    L_STRH##form: { const u32 a = address; write<u16> (a, (u16) D); after; } NEXT
    LOADS (, N + I, )
    LOADS (X, N + (M << o->k), )
    LOADS (W, o->k ? N + I : N, N += I)
#undef LOADS
L_LDPC: { const u32 x = read<u32> (I); JUMP (x & ~1u) }
L_LDRD:
{
    const u32 b = o->k & 4 ? 0 : N, a = o->k & 5 ? b + I : b, x = read<u32> (a), y = read<u32> (a + 4);
    if (o->k & 2) N = b + I;
    D = x;
    M = y;
}
NEXT
L_STRD:
{
    const u32 b = N, a = o->k & 1 ? b + I : b;
    write<u32> (a, D);
    write<u32> (a + 4, M);
    if (o->k & 2) N = b + I;
}
NEXT
L_LDM:
{
    const u32 list = I & 0xffff, size = (u32) std::popcount (list) * 4, b = N;
    u32 a = o->k & 4 ? b - size : b;
    if (o->k & 1) N = o->k & 4 ? a : b + size;
    for (u32 q = list & 0x7fff; q; q &= q - 1, a += 4) r[std::countr_zero (q)] = read<u32> (a);
    if (list >> 15) { const u32 x = read<u32> (a); JUMP (x & ~1u) }
}
NEXT
L_STM:
{
    const u32 list = I & 0x7fff, size = (u32) std::popcount (list) * 4, b = N;
    u32 a = o->k & 4 ? b - size : b;
    const u32 end = o->k & 4 ? a : b + size;
    for (u32 q = list; q; q &= q - 1, a += 4) write<u32> (a, r[std::countr_zero (q)]);
    if (o->k & 1) N = end;
}
NEXT
L_STREX: // nothing else is ever in the way, so it always works
    if (o->k == 1) write<u8> (N, (u8) M);
    else if (o->k == 2) write<u16> (N, (u16) M);
    else write<u32> (N + I, M);
    D = 0;
    NEXT

// ---- multiplying and the like
#define HIGH(x) ((i64) (i32) (x))
#define PART(x, top) ((i32) (int16_t) ((top) ? (x) >> 16 : (x)))
L_MUL: { const u32 x = N * M; D = x; if (o->k) nz = x; } NEXT
L_MLA: D = N * M + r[I]; NEXT
L_MLS: D = r[I] - N * M; NEXT
L_SMULL: { const i64 x = HIGH (N) * HIGH (M); D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_UMULL: { const u64 x = (u64) N * M; D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_SMLAL: { const u64 x = (u64) (HIGH (N) * HIGH (M)) + ((u64) r[I] << 32 | D); D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_UMLAL: { const u64 x = (u64) N * M + ((u64) r[I] << 32 | D); D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_UMAAL: { const u64 x = (u64) N * M + r[I] + D; D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_SDIV: { const i32 a = (i32) N, b = (i32) M; D = ! b ? 0 : a == INT32_MIN && b == -1 ? (u32) a : (u32) (a / b); } NEXT
L_UDIV: { const u32 b = M; D = b ? N / b : 0; } NEXT
L_SMULXY: D = (u32) (PART (N, o->k & 2) * PART (M, o->k & 1)); NEXT
L_SMLAXY: D = (u32) (PART (N, o->k & 2) * PART (M, o->k & 1)) + r[I]; NEXT
L_SMULW: { const u32 x = (u32) ((HIGH (N) * PART (M, o->k & 1)) >> 16); D = I == 15 ? x : x + r[I]; } NEXT
L_SMLALXY: { const u64 x = (u64) (i64) (PART (N, o->k & 2) * PART (M, o->k & 1)) + ((u64) r[I] << 32 | D); D = (u32) x; r[I] = (u32) (x >> 32); } NEXT
L_SMMUL: // k: 1 rounds, 4 takes away
{
    const i64 x = HIGH (N) * HIGH (M), a = I == 15 ? 0 : (i64) ((u64) r[I] << 32);
    D = (u32) (((u64) (o->k & 4 ? a - x : a + x) + (o->k & 1 ? 0x80000000u : 0)) >> 32);
}
NEXT
L_SMLAD: // k: 1 crosses over, 4 takes away
{
    const u32 a = N, b = o->k & 1 ? ror (M, 16) : M, p = (u32) (PART (a, 0) * PART (b, 0)), q = (u32) (PART (a, 1) * PART (b, 1));
    D = (o->k & 4 ? p - q : p + q) + (I == 15 ? 0 : r[I]);
}
NEXT

// ---- bits
L_CLZ: D = (u32) std::countl_zero (M); NEXT
L_RBIT: { u32 x = M, y = 0; for (int i = 0; i < 32; ++i, x >>= 1) y = y << 1 | (x & 1); D = y; } NEXT
L_REV: { const u32 x = M; D = x >> 24 | (x >> 8 & 0xff00) | (x << 8 & 0xff0000) | x << 24; } NEXT
L_REV16: { const u32 x = M; D = (x >> 8 & 0xff00ff) | (x << 8 & 0xff00ff00); } NEXT
L_REVSH: { const u32 x = M; D = (u32) (i32) (int16_t) ((x >> 8 & 0xff) | x << 8); } NEXT
L_BFI: { const u32 mask = I << o->k; D = (D & ~mask) | (N << o->k & mask); } NEXT
L_SBFX: D = (u32) ((i32) (M << (31 - I - o->k)) >> (31 - I)); NEXT
L_UBFX: D = M >> o->k & ((2u << I) - 1); NEXT
L_SSAT: { const i64 x = (i32) shifted (M, o->k), top = ((i64) 1 << I) - 1; D = (u32) std::clamp (x, -top - 1, top); } NEXT
L_USAT: { const i64 x = (i32) shifted (M, o->k); D = (u32) std::clamp<i64> (x, 0, ((i64) 1 << I) - 1); } NEXT
L_EXTEND:
{
    const u32 x = ror (M, (o->k >> 2) * 8), y = o->k & 1 ? (o->k & 2 ? (u32) (i32) (int8_t) x : x & 255) : (o->k & 2 ? (u32) (i32) (int16_t) x : x & 0xffff);
    D = o->n == 15 ? y : N + y;
}
NEXT
L_PKH: { const u32 y = shifted (M, o->k); D = o->k & 2 ? (N & 0xffff0000) | (y & 0xffff) : (N & 0xffff) | (y & 0xffff0000); } NEXT
L_UADD8:
{
    const u32 a = N, b = M;
    u32 x = 0;
    ge = 0;
    for (int i = 0; i < 4; ++i)
    {
        const u32 t = (a >> i * 8 & 255) + (b >> i * 8 & 255);
        x |= (t & 255) << i * 8;
        ge |= (t >> 8) << i;
    }
    D = x;
}
NEXT
L_SEL:
{
    u32 mask = 0;
    for (int i = 0; i < 4; ++i) mask |= (ge >> i & 1 ? 255u : 0) << i * 8;
    D = (N & mask) | (M & ~mask);
}
NEXT
L_QADD: // k: 1 doubles the second, 2 takes away
{
    const auto fit = [] (i64 x) { return std::clamp<i64> (x, INT32_MIN, INT32_MAX); };
    const i64 b = o->k & 1 ? fit (HIGH (M) * 2) : HIGH (M);
    D = (u32) fit (o->k & 2 ? HIGH (N) - b : HIGH (N) + b);
}
NEXT
L_MRS: D = special (I); NEXT
L_MSR:
    if (I == 16) off = N & 1;
    else if (I == 8) r[13] = N & ~3u;
    else if (I < 4) { const u32 x = N; nz = x >> 30 & 1 ? 0 : x >> 31 ? 0x80000000u : 1; c = x >> 29 & 1; v = x >> 28 & 1; }
    NEXT
L_CPS: off = I; NEXT

// ---- floating point: each once for floats and once for doubles
#define FLOATS(tail, F, f) \
    L_VADD##tail: f (o->d, f (o->n) + f (o->m)); NEXT \
    L_VSUB##tail: f (o->d, f (o->n) - f (o->m)); NEXT \
    L_VMUL##tail: f (o->d, f (o->n) * f (o->m)); NEXT \
    L_VNMUL##tail: f (o->d, -(f (o->n) * f (o->m))); NEXT \
    L_VMLA##tail: { const F x = f (o->n) * f (o->m); f (o->d, f (o->d) + x); } NEXT \
    L_VMLS##tail: { const F x = f (o->n) * f (o->m); f (o->d, f (o->d) - x); } NEXT \
    L_VNMLA##tail: { const F x = f (o->n) * f (o->m); f (o->d, -f (o->d) - x); } NEXT \
    L_VNMLS##tail: { const F x = f (o->n) * f (o->m); f (o->d, -f (o->d) + x); } NEXT \
    L_VDIV##tail: f (o->d, f (o->n) / f (o->m)); NEXT \
    L_VFMA##tail: f (o->d, std::fma (f (o->n), f (o->m), f (o->d))); NEXT \
    L_VFMS##tail: f (o->d, std::fma (-f (o->n), f (o->m), f (o->d))); NEXT \
    L_VFNMA##tail: f (o->d, std::fma (-f (o->n), f (o->m), -f (o->d))); NEXT \
    L_VFNMS##tail: f (o->d, std::fma (f (o->n), f (o->m), -f (o->d))); NEXT \
    L_VMOV##tail: f (o->d, f (o->m)); NEXT \
    L_VABS##tail: f (o->d, std::fabs (f (o->m))); NEXT \
    L_VNEG##tail: f (o->d, -f (o->m)); NEXT \
    L_VSQRT##tail: f (o->d, std::sqrt (f (o->m))); NEXT \
    L_VCMP##tail: compare (f (o->d), f (o->m)); NEXT \
    L_VCMPZ##tail: compare (f (o->d), (F) 0); NEXT \
    L_VTOS##tail: s[o->d] = (u32) toSigned (f (o->m)); NEXT \
    L_VTOU##tail: s[o->d] = toUnsigned (f (o->m)); NEXT \
    L_VTOSR##tail: s[o->d] = (u32) toSigned (rounded (f (o->m), o->k)); NEXT \
    L_VTOUR##tail: s[o->d] = toUnsigned (rounded (f (o->m), o->k)); NEXT \
    L_VOFS##tail: { const F x = (F) (i32) s[o->m]; f (o->d, x); } NEXT \
    L_VOFU##tail: { const F x = (F) s[o->m]; f (o->d, x); } NEXT \
    L_VSEL##tail: { static const u8 cond[] = { 0, 6, 10, 12 }; f (o->d, holds (cond[o->k]) ? f (o->n) : f (o->m)); } NEXT \
    L_VMAX##tail: f (o->d, std::fmax (f (o->n), f (o->m))); NEXT \
    L_VMIN##tail: f (o->d, std::fmin (f (o->n), f (o->m))); NEXT \
    L_VRINT##tail: f (o->d, rounded (f (o->m), o->k)); NEXT \
    L_VFIX##tail: \
    { \
        const double x = std::trunc (std::ldexp ((double) f (o->d), (int) I)); \
        const u32 y = o->k & 2 ? (o->k & 1 ? toUnsigned (x) : (u32) toSigned (x)) : (u32) (o->k & 1 ? std::clamp (x, 0., 65535.) : std::clamp (x, -32768., 32767.)); \
        s[o->d] = y; \
        if (sizeof (F) == 8) s[o->d + 1] = o->k & 1 ? 0 : (u32) ((i32) y >> 31); \
    } \
    NEXT \
    L_VUNFIX##tail: \
    { \
        const u32 x = s[o->d]; \
        const double y = o->k & 2 ? (o->k & 1 ? (double) x : (double) (i32) x) : (o->k & 1 ? (double) (u16) x : (double) (int16_t) x); \
        f (o->d, (F) std::ldexp (y, -(int) I)); \
    } \
    NEXT
    FLOATS (, float, f)
    FLOATS (D, double, g)
#undef FLOATS
L_VLDR: s[o->d] = read<u32> (N + I); NEXT
L_VSTR: write<u32> (N + I, s[o->d]); NEXT
L_VLDRD: { const u32 a = N + I; s[o->d] = read<u32> (a); s[o->d + 1] = read<u32> (a + 4); } NEXT
L_VSTRD: { const u32 a = N + I; write<u32> (a, s[o->d]); write<u32> (a + 4, s[o->d + 1]); } NEXT
L_VLDM:
{
    u32 a = N - (o->k & 2 ? I : 0);
    if (o->k & 1) N = o->k & 2 ? a : a + I;
    for (u32 i = o->d; i < std::min (32u, (u32) o->d + o->m); ++i, a += 4) s[i] = read<u32> (a);
}
NEXT
L_VSTM:
{
    u32 a = N - (o->k & 2 ? I : 0);
    if (o->k & 1) N = o->k & 2 ? a : a + I;
    for (u32 i = o->d; i < std::min (32u, (u32) o->d + o->m); ++i, a += 4) write<u32> (a, s[i]);
}
NEXT
L_VMOVI: s[o->d] = I; NEXT
L_VMOVID:
    if (o->m) { s[o->d] = 0; s[o->d + 1] = I; }
    else { s[o->d] = read<u32> (I); s[o->d + 1] = read<u32> (I + 4); }
    NEXT
L_VTOR: D = s[o->n]; NEXT
L_VFROMR: s[o->n] = D; NEXT
L_VTORR: { const u32 x = s[o->d], y = s[o->d + 1]; M = x; N = y; } NEXT
L_VFROMRR: s[o->d] = M; s[o->d + 1] = N; NEXT
L_VMRS:
    if (o->d == 15) { nz = fpscr >> 30 & 1 ? 0 : fpscr >> 31 ? 0x80000000u : 1; c = fpscr >> 29 & 1; v = fpscr >> 28 & 1; }
    else D = fpscr;
    NEXT
L_VMSR: fpscr = D; NEXT
L_VWIDEN: g (o->d, (double) f (o->m)); NEXT
L_VNARROW: f (o->d, (float) g (o->m)); NEXT

#undef GO
#undef NEXT
#undef HERE
#undef AFTER
#undef JUMP
#undef D
#undef N
#undef M
#undef I
#undef ADDS
#undef HIGH
#undef PART
}
} // namespace board
