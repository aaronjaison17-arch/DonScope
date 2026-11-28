#include "hotkeys.h"

static const int kIds[4] = { 1, 2, 3, 4 };

void Hotkeys::clearAll() {
    if (owner_) {
        for (int i = 0; i < 4; ++i) {
            if (ok_[i]) UnregisterHotKey(owner_, kIds[i]);
            ok_[i] = false;
        }
    }
    for (int i = 0; i < 4; ++i) combos_[i] = 0;
}

int Hotkeys::rebind(int toggleOverlay, int toggleCross, int resetPos, int nextPreset) {
    clearAll();
    combos_[0] = toggleOverlay;
    combos_[1] = toggleCross;
    combos_[2] = resetPos;
    combos_[3] = nextPreset;
    if (!owner_) return 0;

    int count = 0;
    for (int i = 0; i < 4; ++i) {
        int combo = combos_[i];
        if (!combo) continue;
        int vk = combo & 0xFF;
        int mods = (combo >> 8) & 0xFF;
        if (vk == 0) continue;
        mods |= MOD_NOREPEAT;
        if (RegisterHotKey(owner_, kIds[i], mods, vk)) {
            ok_[i] = true;
            count++;
        }
    }
    return count;
}