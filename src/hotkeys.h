#pragma once
#include <windows.h>

// combo encoding: low byte = virtual-key, high byte = MOD_* flags. 0 = unset.
class Hotkeys {
public:
    void setOwner(HWND h) { owner_ = h; }
    // Registers the four hotkeys. Returns number successfully registered.
    int rebind(int toggleOverlay, int toggleCross, int resetPos, int nextPreset);
    void clearAll();
    bool registered(int slot) const { return ok_[slot]; }

private:
    HWND owner_ = nullptr;
    int combos_[4] = { 0, 0, 0, 0 };
    bool ok_[4] = { false, false, false, false };
};