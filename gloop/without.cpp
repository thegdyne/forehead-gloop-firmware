// Parts of libDaisy a Gloop doesn't use. The linker sends their callers here, so none of it takes up room (scripts/make-bin.sh).
// The storage chip is one of them: with nothing that can start it, what the original keeps there can't be changed.
extern "C"
{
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
