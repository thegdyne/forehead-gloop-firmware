#!/usr/bin/env bash
# Makes a firmware into the .bin that goes on the real Gloop, and in Runr to try it first.
#   scripts/make-bin.sh forehead     makes build/firmware/forehead.bin
# Needs git, make and Arm's compiler (arm-none-eabi-gcc). LIBDAISY=<folder> uses a copy of libDaisy you have already.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 1; }
command -v arm-none-eabi-g++ >/dev/null || { echo "error: arm-none-eabi-g++ not found" >&2; exit 1; }
commit=d74d16d43e4b3079725552ea9bbabc0114292ce7
daisy=${LIBDAISY:-build/libDaisy}
if [ ! -f "$daisy/build/libdaisy.a" ]; then
  [ -d "$daisy/.git" ] || git clone -q https://github.com/electro-smith/libDaisy "$daisy"
  git -C "$daisy" checkout -q "$commit"
  git -C "$daisy" submodule update -q --init --recursive
  make -s -C "$daisy" -j4 OPT=-Os >/dev/null
fi
out=build/gloop/$name
mkdir -p "$out" build/firmware
chip=(-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
flags=("${chip[@]}" ${OPT:--Os} -DNDEBUG -DRUNR_MODULE -DUSE_HAL_DRIVER -DSTM32H750xx -DHSE_VALUE=16000000 -DCORE_CM7 -DSTM32H750IB -DARM_MATH_CM7 -DUSE_FULL_LL_DRIVER -DFILEIO_ENABLE_FATFS_READER
  '-DRUMINATION_FAST=__attribute__ ((optimize ("O2")))'
  -ffunction-sections -fdata-sections -include stm32h7xx.h)
for i in . src src/sys src/usbd src/usbh Drivers/CMSIS_5/CMSIS/Core/Include Drivers/CMSIS-DSP/Include Drivers/CMSIS-Device/ST/STM32H7xx/Include Drivers/STM32H7xx_HAL_Driver/Inc \
  Middlewares/ST/STM32_USB_Device_Library/Core/Inc Middlewares/ST/STM32_USB_Host_Library/Core/Inc Middlewares/Third_Party/FatFs/src core; do flags+=(-isystem "$daisy/$i"); done
arm-none-eabi-gcc -c "${flags[@]}" -w "$daisy/core/startup_stm32h750xx.c" -o "$out/startup.o"
# the same short enums as libDaisy, or the two would disagree about its settings
arm-none-eabi-g++ -c -std=gnu++20 "${flags[@]}" -Wall -Wextra -Wno-register -Wno-volatile -fshort-enums -fno-exceptions -fno-rtti -fno-unwind-tables -fno-threadsafe-statics -fno-lifetime-dse \
  "-Ifirmware/$name" -Irunr gloop/main.cpp -o "$out/main.o"
arm-none-eabi-g++ -c -Os "${chip[@]}" gloop/without.cpp -o "$out/without.o"
without=()
for f in $(sed -n 's/.*__wrap_\([A-Za-z0-9_]*\).*/\1/p' gloop/without.cpp); do without+=("-Wl,--wrap=$f"); done
arm-none-eabi-g++ "${chip[@]}" "$out/startup.o" "$out/main.o" "$out/without.o" "${without[@]}" --specs=nano.specs --specs=nosys.specs "-T$daisy/core/STM32H750IB_flash.lds" "-L$daisy/build" -ldaisy -lc -lm -lnosys \
  -Wl,--gc-sections "-Wl,-Map=$out/map.txt" -Wl,--print-memory-usage -Wl,--no-warn-rwx-segments -o "$out/$name.elf" 2>&1 | grep -vE 'is not implemented and will always fail|in function|does not take linker|warning: _' || true
[ -f "$out/$name.elf" ]
arm-none-eabi-objcopy -O binary -S "$out/$name.elf" "build/firmware/$name.bin"
echo "READY: build/firmware/$name.bin, $(wc -c <"build/firmware/$name.bin" | tr -d ' ') of 131072 bytes"
