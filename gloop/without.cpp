// Parts of libDaisy a Gloop doesn't use. The linker sends their callers here, so none of it takes up room (scripts/make-bin.sh).
// The storage chip is one of them: with nothing that can start it, what the original keeps there can't be changed.
#include <cmath>
extern "C"
{
// pow() brings a table of its own, 5 KB with the code. These two are here already, and agree with it to 14 figures.
double __wrap_pow (double a, double b) { return a == 0 ? (b == 0 ? 1 : 0) : std::exp (b * std::log (a)); }

int __wrap__ZN5daisy10QSPIHandle4InitERKNS0_6ConfigE (void*, const void*) { return 0; }
void __wrap_HAL_QSPI_IRQHandler (void*) {}
void __wrap_HAL_PCD_IRQHandler (void*) {}
void __wrap_HAL_HCD_IRQHandler (void*) {}
void __wrap_HAL_UART_IRQHandler (void*) {}
void __wrap_dsy_uart_global_init() {}
void __wrap_HAL_I2C_EV_IRQHandler (void*) {}
void __wrap_HAL_DAC_IRQHandler (void*) {}
void __wrap_HAL_SD_IRQHandler (void*) {}
}
