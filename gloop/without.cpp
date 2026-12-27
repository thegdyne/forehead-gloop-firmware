// Parts of libDaisy a Gloop doesn't use. The linker sends their callers here, so none of it takes up room (scripts/make-bin.sh).
#include <cmath>
extern "C"
{
// pow() brings a table of its own, 5 KB with the code. These two are here already, and agree with it to 14 figures.
double __wrap_pow (double a, double b)
{
    if (b == 0) return 1;
    if (a == 0) return b < 0 ? HUGE_VAL : 0;
    const double size = std::exp (b * std::log (std::fabs (a)));
    if (a > 0) return size;
    const double half = b / 2; // below nothing, only whole powers have an answer, and the odd ones keep the sign
    if (b != std::floor (b)) return NAN;
    return half == std::floor (half) ? size : -size;
}

void __wrap_HAL_QSPI_IRQHandler (void*) {}
void __wrap_HAL_PCD_IRQHandler (void*) {}
void __wrap_HAL_HCD_IRQHandler (void*) {}
void __wrap_HAL_UART_IRQHandler (void*) {}
void __wrap_dsy_uart_global_init() {}
void __wrap_HAL_I2C_EV_IRQHandler (void*) {}
void __wrap_HAL_DAC_IRQHandler (void*) {}
void __wrap_HAL_SD_IRQHandler (void*) {}
}

// Clearing memory. The small library does it a byte at a time, and there are 57 MB of recording to clear at the start: that is seconds.
extern "C" __attribute__ ((optimize ("O2", "no-tree-loop-distribute-patterns"))) void* __wrap_memset (void* to, int with, unsigned n)
{
    auto* p = static_cast<unsigned char*> (to);
    for (; n && (reinterpret_cast<unsigned long> (p) & 3); --n) *p++ = static_cast<unsigned char> (with);
    typedef unsigned __attribute__ ((may_alias)) Word;
    const Word all = static_cast<unsigned char> (with) * 0x01010101u;
    auto* w = reinterpret_cast<Word*> (p);
    for (; n >= 32; n -= 32, w += 8) w[0] = w[1] = w[2] = w[3] = w[4] = w[5] = w[6] = w[7] = all;
    for (; n >= 4; n -= 4) *w++ = all;
    for (p = reinterpret_cast<unsigned char*> (w); n; --n) *p++ = static_cast<unsigned char> (with);
    return to;
}
