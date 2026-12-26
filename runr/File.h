// A firmware as one file, to drop onto Runr. scripts/make-firmware.sh makes it.
#pragma once
#include "Firmware.h"

namespace runr
{
constexpr int kFit = 1; // goes up if Firmware.h ever changes. A file made for another one isn't opened

struct File
{
    int fit;
    const char* name;
    Firmware* (*make)();
    void (*end) (Firmware*);
};
using Open = const File* (*)();
constexpr const char* kOpen = "gloopFirmware"; // what Runr looks for in the file
} // namespace runr
