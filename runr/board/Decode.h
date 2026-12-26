// From the firmware's own instructions to Chip's. After the ARMv7-M Architecture Reference Manual, chapter A5.
#pragma once

namespace board
{
inline Chip::Op Chip::decode (u32 at) const { return decode (at, false); }

// quiet: inside an IT block, where the short sums leave the flags alone
inline Chip::Op Chip::decode (u32 at, bool quiet) const
{
    const u32 h = half (at), pc = kFlash + at + 4, near = pc & ~3u;
    Op o;
    const auto bits = [] (u32 x, int low, int count) { return x >> low & ((1u << count) - 1); };
    const auto make = [&] (u32 what, u32 d, u32 n, u32 m, u32 imm = 0, u32 k = 0) {
        o.what = (u16) what, o.d = (u8) d, o.n = (u8) n, o.m = (u8) m, o.imm = imm, o.k = (u8) k;
        return o;
    };
    const auto flags = [&] (u32 what) { return quiet ? what : what + 3; }; // the F form of a sum
    // A word read from beside the code never changes, so it is known already
    const auto constant = [&] (u32 d, u32 from) {
        return d == 15 ? make (LDPC, 0, 0, 0, from) : make (MOVI, d, 0, 0, word (from - kFlash));
    };

    // ---- 16 bits
    if (h >> 11 < 29)
    {
        o.len = 1;
        const u32 d = h & 7, n = bits (h, 3, 3), m = bits (h, 6, 3), i8 = h & 255, big = bits (h, 8, 3);
        switch (h >> 11)
        {
            case 0: case 1: case 2:
            {
                const u32 k = bits (h, 6, 5) << 2 | h >> 11;
                if (! k) return make (quiet ? MOV : MOVF, d, 0, n);
                return make (quiet ? SHIFT : SHIFTF, d, 0, n, 0, k);
            }
            case 3:
                if (h >> 10 & 1) return make (flags (h >> 9 & 1 ? SUB_I : ADD_I), d, n, 0, m);
                return make (flags (h >> 9 & 1 ? SUB_R : ADD_R), d, n, m);
            case 4: return make (quiet ? MOVI : MOVIF, big, 0, 0, i8, 2);
            case 5: return make (CMP_I, 0, big, 0, i8);
            case 6: return make (flags (ADD_I), big, big, 0, i8);
            case 7: return make (flags (SUB_I), big, big, 0, i8);
            case 8:
                if (! (h >> 10 & 1))
                {
                    const u32 x = d, y = n;
                    switch (bits (h, 6, 4))
                    {
                        case 0: return make (flags (AND_R), x, x, y);
                        case 1: return make (flags (EOR_R), x, x, y);
                        case 2: return make (quiet ? SHIFTR : SHIFTRF, x, x, y, 0, 0);
                        case 3: return make (quiet ? SHIFTR : SHIFTRF, x, x, y, 0, 1);
                        case 4: return make (quiet ? SHIFTR : SHIFTRF, x, x, y, 0, 2);
                        case 5: return make (flags (ADC_R), x, x, y);
                        case 6: return make (flags (SBC_R), x, x, y);
                        case 7: return make (quiet ? SHIFTR : SHIFTRF, x, x, y, 0, 3);
                        case 8: return make (TST_S, 0, x, y);
                        case 9: return make (flags (RSB_I), x, y, 0, 0);
                        case 10: return make (CMP_R, 0, x, y);
                        case 11: return make (CMN_S, 0, x, y);
                        case 12: return make (flags (ORR_R), x, x, y);
                        case 13: return make (MUL, x, x, y, 0, ! quiet);
                        case 14: return make (flags (BIC_R), x, x, y);
                        default: return make (quiet ? MVN : MVNF, x, 0, y);
                    }
                }
                {
                    const u32 x = d | (h >> 4 & 8), y = bits (h, 3, 4);
                    switch (bits (h, 8, 2))
                    {
                        case 0:
                            if (y == 15) // WHEN is what works out where it is, and 14 is always
                            {
                                make (WHEN, x, x, 15);
                                o.then = ADD_R;
                                return o;
                            }
                            return x == 15 ? unknown (1) : make (ADD_R, x, x, y);
                        case 1: return make (CMP_R, 0, x, y);
                        case 2: return x == 15 ? make (BX, 0, 0, y) : y == 15 ? make (MOVI, x, 0, 0, pc) : make (MOV, x, 0, y);
                        default: return make (h >> 7 & 1 ? BLX : BX, 0, 0, y);
                    }
                }
            case 9: return constant (big, near + i8 * 4);
            case 10: case 11:
            {
                static const u16 way[] = { STRX, STRHX, STRBX, LDRSBX, LDRX, LDRHX, LDRBX, LDRSHX };
                return make (way[bits (h, 9, 3)], d, n, m);
            }
            case 12: return make (STR, d, n, 0, bits (h, 6, 5) * 4);
            case 13: return make (LDR, d, n, 0, bits (h, 6, 5) * 4);
            case 14: return make (STRB, d, n, 0, bits (h, 6, 5));
            case 15: return make (LDRB, d, n, 0, bits (h, 6, 5));
            case 16: return make (STRH, d, n, 0, bits (h, 6, 5) * 2);
            case 17: return make (LDRH, d, n, 0, bits (h, 6, 5) * 2);
            case 18: return make (STR, big, 13, 0, i8 * 4);
            case 19: return make (LDR, big, 13, 0, i8 * 4);
            case 20: return make (MOVI, big, 0, 0, near + i8 * 4);
            case 21: return make (ADD_I, big, 13, 0, i8 * 4);
            case 22: case 23:
                if ((h & 0xff00) == 0xb000) return make (h >> 7 & 1 ? SUB_I : ADD_I, 13, 13, 0, (h & 127) * 4);
                if ((h & 0xf500) == 0xb100) return make (h >> 11 & 1 ? CBNZ : CBZ, 0, d, 0, pc + (bits (h, 3, 5) | (h >> 4 & 32)) * 2);
                if ((h & 0xff00) == 0xb200)
                {
                    static const u8 how[] = { 2, 3, 0, 1 }; // 1: a byte, 2: signed
                    return make (EXTEND, d, 15, n, 0, how[bits (h, 6, 2)]);
                }
                if ((h & 0xfe00) == 0xb400) return make (STM, 0, 13, 0, i8 | (h >> 8 & 1) << 14, 5) /* 1: keep where it got to, 4: downwards */;
                if ((h & 0xfe00) == 0xbc00) return make (LDM, 0, 13, 0, i8 | (h >> 8 & 1) << 15, 1);
                if ((h & 0xffe8) == 0xb660) return make (CPS, 0, 0, 0, h >> 4 & 1);
                if ((h & 0xff00) == 0xba00) return bits (h, 6, 2) == 2 ? unknown (1) : make (bits (h, 6, 2) == 0 ? REV : bits (h, 6, 2) == 1 ? REV16 : REVSH, d, 0, n);
                if ((h & 0xff00) == 0xbf00) return make (h & 15 ? IT : NOP, 0, 0, 0);
                return unknown (1);
            case 24: return make (STM, 0, big, 0, i8, 1);
            case 25: return make (LDM, 0, big, 0, i8, i8 >> big & 1 ? 0 : 1);
            case 26: case 27:
            {
                const u32 cond = bits (h, 8, 4);
                if (cond >= 14) return unknown (1);
                return make (BEQ + cond, 0, 0, 0, pc + (u32) ((i32) (i8 << 24) >> 23));
            }
            case 28: return make (B, 0, 0, 0, pc + (u32) ((i32) (h << 21) >> 20));
        }
        return unknown (1);
    }

    // ---- 32 bits
    const u32 l = half (at + 2), n = h & 15, d = bits (l, 8, 4), t = l >> 12, m = l & 15;
    o.len = 2;
    const u32 shift = (bits (l, 12, 3) << 2 | bits (l, 6, 2)) << 2 | bits (l, 4, 2);
    u32 carry = 2; // out of a number: 2 leaves it
    const auto expand = [&] {
        const u32 i = (h >> 10 & 1) << 11 | bits (l, 12, 3) << 8 | (l & 255), b = i & 255;
        if (! (i >> 10)) return i >> 8 == 0 ? b : i >> 8 == 1 ? b * 0x10001u : i >> 8 == 2 ? b * 0x1000100u : b * 0x1010101u;
        const u32 x = std::rotr (128 | (b & 127), (int) (i >> 7));
        carry = x >> 31;
        return x;
    };
    const auto sum = [&] (u32 kind, bool set, bool number) -> Op {
        const u32 imm = number ? expand() : 0, form = number ? 0 : shift ? 2 : 1, k = number ? carry : shift;
        const auto as = [&] (u32 what) { return make (what + form + (set ? 3 : 0), d, n, m, imm, k); };
        const auto test = [&] (u32 i, u32 s1) { return make (number ? i : s1, 0, n, m, imm, k); };
        switch (kind)
        {
            case 0: return d == 15 && set ? test (TST_I, TST_S) : as (AND_I);
            case 1: return as (BIC_I);
            case 2:
                if (n != 15) return as (ORR_I);
                if (number) return make (set ? MOVIF : MOVI, d, 0, 0, imm, k);
                if (! shift) return d == 15 ? make (BX, 0, 0, m) : make (set ? MOVF : MOV, d, 0, m);
                return make (set ? SHIFTF : SHIFT, d, 0, m, 0, k);
            case 3:
                if (n != 15) return as (ORN_I);
                if (number) return make (set ? MOVIF : MOVI, d, 0, 0, ~imm, k);
                if (! shift) return make (set ? MVNF : MVN, d, 0, m);
                return make (ORN_S + (set ? 3 : 0), d, 16, m, 0, k); // 16: from nothing
            case 4: return d == 15 && set ? test (TEQ_I, TEQ_S) : as (EOR_I);
            case 6: return number ? unknown (2) : make (PKH, d, n, m, 0, k);
            case 8: return d == 15 && set ? test (CMN_I, CMN_S) : as (ADD_I);
            case 10: return as (ADC_I);
            case 11: return as (SBC_I);
            case 13: return d == 15 && set ? (number ? make (CMP_I, 0, n, 0, imm) : make (shift ? CMP_S : CMP_R, 0, n, m, 0, k)) : as (SUB_I);
            case 14: return as (RSB_I);
            default: return unknown (2);
        }
    };

    if ((h & 0xfe00) == 0xea00) return sum (bits (h, 5, 4), h >> 4 & 1, false);

    if ((h & 0xfe00) == 0xe800)
    {
        if (! (h >> 6 & 1)) // many at once
        {
            const u32 kind = bits (h, 7, 2);
            const bool load = h >> 4 & 1, back = h >> 5 & 1;
            if (kind != 1 && kind != 2) return unknown (2);
            return make (load ? LDM : STM, 0, n, 0, l, (back ? 1 : 0) | (kind == 2 ? 4 : 0));
        }
        const u32 op1 = bits (h, 7, 2), op2 = bits (h, 4, 2), away = (l & 255) * 4;
        if ((op1 >= 2) || (op2 >= 2)) // two at once. k: 1 before, 2 keep
        {
            const u32 by = h >> 7 & 1 ? away : 0u - away;
            if (n == 15)
            {
                make (LDRD, t, 15, d, near + by, 4);
                return o;
            }
            return make (h >> 4 & 1 ? LDRD : STRD, t, n, d, by, (h >> 8 & 1) | (h >> 5 & 1) << 1);
        }
        if (op1 == 0) return op2 ? make (LDR, t, n, 0, away) : make (STREX, d, n, t, away, 4);
        if (op1 == 1 && op2 == 1)
            switch (bits (l, 4, 4))
            {
                case 0: return make (TBB, 0, n, m);
                case 1: return make (TBH, 0, n, m);
                case 4: return make (LDRB, t, n, 0, 0);
                case 5: return make (LDRH, t, n, 0, 0);
            }
        if (op1 == 1 && op2 == 0 && bits (l, 4, 4) == 4) return make (STREX, m, n, t, 0, 1);
        if (op1 == 1 && op2 == 0 && bits (l, 4, 4) == 5) return make (STREX, m, n, t, 0, 2);
        return unknown (2);
    }

    if ((h & 0xf800) == 0xf000 && ! (l >> 15))
    {
        if (! (h >> 9 & 1)) return sum (bits (h, 5, 4), h >> 4 & 1, true);
        const u32 i12 = (h >> 10 & 1) << 11 | bits (l, 12, 3) << 8 | (l & 255), i16 = n << 12 | i12, low = bits (l, 12, 3) << 2 | bits (l, 6, 2);
        switch (bits (h, 4, 5))
        {
            case 0: return n == 15 ? make (MOVI, d, 0, 0, near + i12) : make (ADD_I, d, n, 0, i12);
            case 4: return make (MOVI, d, 0, 0, i16);
            case 10: return n == 15 ? make (MOVI, d, 0, 0, near - i12) : make (SUB_I, d, n, 0, i12);
            case 12: return make (MOVT, d, 0, 0, i16);
            case 16: case 18: return make (SSAT, d, 0, n, l & 31, low << 2 | (h >> 5 & 1) << 1);
            case 20: return make (SBFX, d, 0, n, l & 31, low);
            case 22: return (l & 31) < low ? unknown (2) : make (BFI, d, n == 15 ? 16 : n, 0, (2u << ((l & 31) - low)) - 1, low);
            case 24: case 26: return make (USAT, d, 0, n, l & 31, low << 2 | (h >> 5 & 1) << 1);
            case 28: return make (UBFX, d, 0, n, l & 31, low);
        }
        return unknown (2);
    }

    if ((h & 0xf800) == 0xf000) // branches
    {
        const u32 S = h >> 10 & 1, j1 = l >> 13 & 1, j2 = l >> 11 & 1;
        if (l >> 12 & 1)
        {
            const u32 by = (S ? 0xff000000u : 0) | (~(j1 ^ S) & 1) << 23 | (~(j2 ^ S) & 1) << 22 | (h & 0x3ff) << 12 | (l & 0x7ff) << 1;
            return make (l >> 14 & 1 ? BL : B, 0, 0, 0, pc + by);
        }
        if (l >> 14 & 1) return unknown (2);
        const u32 cond = bits (h, 6, 4);
        if (cond < 14) return make (BEQ + cond, 0, 0, 0, pc + ((S ? 0xfff00000u : 0) | j2 << 19 | j1 << 18 | (h & 63) << 12 | (l & 0x7ff) << 1));
        if ((h & 0xfff0) == 0xf3a0) return make (NOP, 0, 0, 0);
        if ((h & 0xfff0) == 0xf3b0) return make (NOP, 0, 0, 0); // memory is always in order here
        if ((h & 0xffe0) == 0xf3e0) return make (MRS, d, 0, 0, l & 255);
        if ((h & 0xffe0) == 0xf380) return make (MSR, 0, n, 0, l & 255);
        return unknown (2);
    }

    if ((h & 0xfe00) == 0xf800) // one at a time
    {
        const u32 size = bits (h, 5, 2);
        const bool load = h >> 4 & 1, sign = h >> 8 & 1;
        if (size == 3 || (sign && (! load || size == 2))) return unknown (2);
        static const u16 plain[] = { STRB, STRH, STR, 0, LDRB, LDRH, LDR, 0, 0, 0, 0, 0, LDRSB, LDRSH };
        const u32 what = plain[size + (load ? 4 : 0) + (sign ? 8 : 0)];
        const u32 indexed = what + (LDRX - LDR), writes = what + (LDRW - LDR);
        if (load && n == 15)
        {
            const u32 from = h >> 7 & 1 ? near + (l & 0xfff) : near - (l & 0xfff);
            if (t == 15 && size != 2) return make (NOP, 0, 0, 0);
            if (from < kFlash || from >= kFlash + kFlashSize) return unknown (2);
            const u32 w = word (from - kFlash);
            return size == 2 ? constant (t, from) : make (MOVI, t, 0, 0, size == 0 ? (sign ? (u32) (i32) (int8_t) w : w & 255) : (sign ? (u32) (i32) (int16_t) w : w & 0xffff));
        }
        if (load && t == 15 && size != 2) return make (NOP, 0, 0, 0); // a hint
        if (h >> 7 & 1) return make (what, t, n, 0, l & 0xfff);
        if (! (l >> 11 & 1)) return bits (l, 6, 5) ? unknown (2) : make (indexed, t, n, m, 0, bits (l, 4, 2));
        const bool before = l >> 10 & 1, up = l >> 9 & 1, keep = l >> 8 & 1;
        const u32 by = up ? l & 255 : 0u - (l & 255);
        if (before && ! keep) return make (what, t, n, 0, by);
        return make (writes, t, n, 0, by, before);
    }

    if ((h & 0xff00) == 0xfa00)
    {
        const u32 o1 = bits (h, 4, 4), o2 = bits (l, 4, 4);
        if (! (h >> 7 & 1))
        {
            if (! o2) return make (h >> 4 & 1 ? SHIFTRF : SHIFTR, d, n, m, 0, bits (h, 5, 2));
            if (o2 & 8 && o1 < 6)
            {
                static const u8 way[] = { 2, 0, 4, 4, 3, 1 }; // sxth uxth sxtb16 uxtb16 sxtb uxtb
                return way[o1] == 4 ? unknown (2) : make (EXTEND, d, n, m, 0, way[o1] | (o2 & 3) << 2);
            }
            return unknown (2);
        }
        if (o1 == 8 && o2 == 4) return make (UADD8, d, n, m);
        if (o1 == 8 && o2 >= 8 && o2 < 12) return make (QADD, d, m, n, 0, o2 & 3);
        if (o1 == 9 && o2 >= 8 && o2 < 12) return make (o2 == 8 ? REV : o2 == 9 ? REV16 : o2 == 10 ? RBIT : REVSH, d, 0, m);
        if (o1 == 10 && o2 == 8) return make (SEL, d, n, m);
        if (o1 == 11 && o2 == 8) return make (CLZ, d, 0, m);
        return unknown (2);
    }
    if ((h & 0xff80) == 0xfb00)
    {
        const u32 o2 = bits (l, 4, 2), which = bits (h, 4, 3);
        switch (which)
        {
            case 0: return o2 == 0 ? (t == 15 ? make (MUL, d, n, m) : make (MLA, d, n, m, t)) : o2 == 1 ? make (MLS, d, n, m, t) : unknown (2);
            case 1: return t == 15 ? make (SMULXY, d, n, m, 0, o2) : make (SMLAXY, d, n, m, t, o2);
            case 2: return make (SMLAD, d, n, m, t, o2);
            case 3: return make (SMULW, d, n, m, t, o2);
            case 4: return make (SMLAD, d, n, m, t, o2 | 4);
            case 5: return make (SMMUL, d, n, m, t, o2);
            case 6: return make (SMMUL, d, n, m, t, o2 | 4);
        }
        return unknown (2);
    }
    if ((h & 0xff80) == 0xfb80)
    {
        const u32 o2 = bits (l, 4, 4);
        switch (bits (h, 4, 3))
        {
            case 0: return make (SMULL, t, n, m, d);
            case 1: return make (SDIV, d, n, m);
            case 2: return make (UMULL, t, n, m, d);
            case 3: return make (UDIV, d, n, m);
            case 4: return o2 == 0 ? make (SMLAL, t, n, m, d) : (o2 & 12) == 8 ? make (SMLALXY, t, n, m, d, o2 & 3) : unknown (2);
            case 6: return o2 == 0 ? make (UMLAL, t, n, m, d) : o2 == 6 ? make (UMAAL, t, n, m, d) : unknown (2);
        }
        return unknown (2);
    }

    // ---- the floating point half. There are 16 doubles, and they share their room with the 32 floats
    if ((h & 0xec00) != 0xec00 || (bits (l, 8, 4) & 14) != 10) return unknown (2);
    const bool wide = l >> 8 & 1;
    const u32 D = h >> 6 & 1, N = l >> 7 & 1, M = l >> 5 & 1;
    const u32 fd = wide ? t * 2 : t << 1 | D, fn = wide ? n * 2 : n << 1 | N, fm = wide ? m * 2 : m << 1 | M;
    const u32 sd = t << 1 | D, sm = m << 1 | M;
    const auto sized = [&] (u32 what) { return what + (wide ? 1 : 0); };


    if ((h & 0xff00) == 0xfe00)
    {
        if (l >> 4 & 1) return unknown (2);
        if (! (h >> 7 & 1)) return make (sized (VSEL), fd, fn, fm, 0, bits (h, 4, 2));
        if (bits (h, 4, 2) == 0) return make (sized (l >> 6 & 1 ? VMIN : VMAX), fd, fn, fm);
        if (bits (h, 4, 2) != 3) return unknown (2);
        if ((n & 12) == 8) return make (sized (VRINT), fd, 0, fm, 0, (n & 3) == 1 ? 1 : n & 3);
        if ((n & 12) == 12) return make (sized (l >> 7 & 1 ? VTOSR : VTOUR), sd, 0, fm, 0, (n & 3) == 1 ? 1 : n & 3);
        return unknown (2);
    }
    if ((h & 0xfe00) == 0xec00)
    {
        const u32 P = h >> 8 & 1, U = h >> 7 & 1, W = h >> 5 & 1, L = h >> 4 & 1, by = (l & 255) * 4;
        if (! P && ! U && D && ! W) // two registers at a time
        {
            if (! (l >> 4 & 1)) return unknown (2);
            return make (L ? VTORR : VFROMRR, fm, n, t);
        }
        if (P && ! W)
        {
            const u32 to = U ? by : 0u - by;
            if (n == 15)
            {
                const u32 from = near + to;
                if (! L || from < kFlash || from >= kFlash + kFlashSize) return unknown (2);
                return wide ? make (VMOVID, fd, 0, 0, from) : make (VMOVI, fd, 0, 0, word (from - kFlash));
            }
            return make (wide ? (L ? VLDRD : VSTRD) : (L ? VLDR : VSTR), fd, n, 0, to);
        }
        if (P == U) return unknown (2);
        return make (L ? VLDM : VSTM, fd, n, (l & 255) & (wide ? ~1u : ~0u), by, W | P << 1); // k: 1 keep, 2 downwards
    }
    if (l >> 4 & 1) // one register across
    {
        const u32 a = bits (h, 5, 3), L = h >> 4 & 1;
        if (! wide && a == 0) return make (L ? VTOR : VFROMR, t, n << 1 | N, 0);
        if (! wide && a == 7 && n == 1) return make (L ? VMRS : VMSR, t, 0, 0);
        if (wide && a <= 1 && ! (l >> 5 & 3)) return make (L ? VTOR : VFROMR, t, n * 2 + (h >> 5 & 1), 0);
        return unknown (2);
    }
    const u32 minus = l >> 6 & 1;
    switch ((h >> 7 & 1) << 2 | bits (h, 4, 2))
    {
        case 0: return make (sized (minus ? VMLS : VMLA), fd, fn, fm);
        case 1: return make (sized (minus ? VNMLA : VNMLS), fd, fn, fm);
        case 2: return make (sized (minus ? VNMUL : VMUL), fd, fn, fm);
        case 3: return make (sized (minus ? VSUB : VADD), fd, fn, fm);
        case 4: return minus ? unknown (2) : make (sized (VDIV), fd, fn, fm);
        case 5: return make (sized (minus ? VFNMA : VFNMS), fd, fn, fm);
        case 6: return make (sized (minus ? VFMS : VFMA), fd, fn, fm);
    }
    if (! minus) // a number
    {
        const u32 i = n << 4 | m;
        if (! wide) return make (VMOVI, fd, 0, 0, (i >> 7) << 31 | (i >> 6 & 1 ? 0x1fu : 0x20u) << 25 | (i & 63) << 19);
        return make (VMOVID, fd, 0, 1, (i >> 7) << 31 | (i >> 6 & 1 ? 0xffu : 0x100u) << 22 | (i & 63) << 16);
    }
    switch (n)
    {
        case 0: return make (sized (N ? VABS : VMOV), fd, 0, fm);
        case 1: return make (sized (N ? VSQRT : VNEG), fd, 0, fm);
        case 4: return make (sized (VCMP), fd, 0, fm);
        case 5: return make (sized (VCMPZ), fd, 0, 0);
        case 6: return make (sized (VRINT), fd, 0, fm, 0, N ? 4 : 1);
        case 7: return ! N ? make (sized (VRINT), fd, 0, fm, 0, 1) : wide ? make (VNARROW, sd, 0, fm) : make (VWIDEN, t * 2, 0, sm);
        case 8: return make (sized (N ? VOFS : VOFU), fd, 0, sm);
        case 10: case 11: case 14: case 15: // fixed point, in place
        {
            const u32 size = l >> 7 & 1 ? 32 : 16, part = size - ((l & 15) << 1 | M);
            return make (sized (n >= 14 ? VFIX : VUNFIX), fd, 0, 0, part, (n & 1) | (size == 32 ? 2 : 0));
        }
        case 12: return N ? make (sized (VTOU), sd, 0, fm) : make (sized (VTOUR), sd, 0, fm, 0, 1);
        case 13: return N ? make (sized (VTOS), sd, 0, fm) : make (sized (VTOSR), sd, 0, fm, 0, 1);
    }
    return unknown (2);
}
} // namespace board
