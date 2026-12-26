// The one source file of a firmware: whichever folder is given as the place to look holds TheFirmware.h.
#include "File.h"
#include "TheFirmware.h"

#if RUNR_BUILT_IN // the one that Runr starts with
const runr::File* builtInFirmware()
#else
extern "C" __attribute__ ((visibility ("default"))) const runr::File* gloopFirmware()
#endif
{
    static const runr::File file { runr::kFit, TheFirmware::name,
                                   []() -> runr::Firmware* { return new TheFirmware; },
                                   [] (runr::Firmware* f) { delete f; } };
    return &file;
}
