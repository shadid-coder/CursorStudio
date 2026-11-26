// Mapping between the portable (Windows virtual-key based) shortcut model in src/core and X11 keysyms.
#pragma once
#include "../core/json.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

namespace pcs::lx {

KeySym VkToKeysym(unsigned vk);          // 0 when unsupported
unsigned KeysymToVk(KeySym ks);          // 0 when unsupported (used by the optional keystroke display)
unsigned ModsToX(unsigned pcsMods);      // kModCtrl/Alt/Shift/Win -> ControlMask/Mod1Mask/ShiftMask/Mod4Mask

}  // namespace pcs::lx
