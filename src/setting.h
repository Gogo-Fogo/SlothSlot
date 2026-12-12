#pragma once
#include <3ds.h>

// SlothSlot keeps its SD files next to the Homebrew Launcher app.
#define SLOTHSLOT_DIR "/3ds/SlothSlot"
// Present: auto-launch is off. Absent (or folder missing): on. The HOME Menu patch checks the
// same path once per card insertion (homepatch/sloth_home.s), so keep the two in sync.
#define SLOTHSLOT_OFF_PATH SLOTHSLOT_DIR "/disabled"

static inline Result slothSlotReadSetting(bool* enabled) {
    Handle file;
    Result result = FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, NULL),
        fsMakePath(PATH_ASCII, SLOTHSLOT_OFF_PATH), FS_OPEN_READ, 0);
    if (R_SUCCEEDED(result)) {
        FSFILE_Close(file);
        *enabled = false;
        return 0;
    }
    if (R_SUMMARY(result) == RS_NOTFOUND) {
        *enabled = true;
        return 0;
    }
    return result;
}
