#include "keymap.hpp"

#include <X11/keysym.h>

#include "../core/hotkey.hpp"
#include "../core/vk.hpp"

namespace pcs::lx {
namespace {
struct Pair { unsigned vk; KeySym ks; };
const Pair kPairs[] = {
    {vk::Up, XK_Up}, {vk::Down, XK_Down}, {vk::Left, XK_Left}, {vk::Right, XK_Right}, {vk::Home, XK_Home}, {vk::End, XK_End},
    {vk::Prior, XK_Prior}, {vk::Next, XK_Next}, {vk::Insert, XK_Insert}, {vk::Delete, XK_Delete}, {vk::Escape, XK_Escape},
    {vk::Tab, XK_Tab}, {vk::Space, XK_space}, {vk::Return, XK_Return}, {vk::Back, XK_BackSpace}, {vk::OemPlus, XK_equal},
    {vk::OemMinus, XK_minus}, {vk::OemComma, XK_comma}, {vk::OemPeriod, XK_period}, {vk::Oem2, XK_slash},
    {vk::Oem1, XK_semicolon}, {vk::Oem7, XK_apostrophe}, {vk::Oem5, XK_backslash}, {vk::Oem3, XK_grave},
    {vk::Oem4, XK_bracketleft}, {vk::Oem6, XK_bracketright}, {vk::Snapshot, XK_Print}, {vk::Capital, XK_Caps_Lock},
    {vk::Apps, XK_Menu}, {vk::NumLock, XK_Num_Lock}, {vk::Scroll, XK_Scroll_Lock},
    {vk::LShift, XK_Shift_L}, {vk::RShift, XK_Shift_R}, {vk::LControl, XK_Control_L}, {vk::RControl, XK_Control_R},
    {vk::LMenu, XK_Alt_L}, {vk::RMenu, XK_Alt_R}, {vk::LWin, XK_Super_L}, {vk::RWin, XK_Super_R},
    {vk::Multiply, XK_KP_Multiply}, {vk::Add, XK_KP_Add}, {vk::Subtract, XK_KP_Subtract}, {vk::Divide, XK_KP_Divide},
    {vk::Decimal, XK_KP_Decimal},
};
}  // namespace

KeySym VkToKeysym(unsigned v) {
  if (v >= 'A' && v <= 'Z') return XK_a + (v - 'A');
  if (v >= '0' && v <= '9') return XK_0 + (v - '0');
  if (v >= vk::F1 && v <= vk::F24) return XK_F1 + (v - vk::F1);
  if (v >= vk::Numpad0 && v <= vk::Numpad9) return XK_KP_0 + (v - vk::Numpad0);
  for (const auto& p : kPairs) if (p.vk == v) return p.ks;
  return 0;
}

unsigned KeysymToVk(KeySym ks) {
  if (ks >= XK_a && ks <= XK_z) return 'A' + static_cast<unsigned>(ks - XK_a);
  if (ks >= XK_A && ks <= XK_Z) return 'A' + static_cast<unsigned>(ks - XK_A);
  if (ks >= XK_0 && ks <= XK_9) return '0' + static_cast<unsigned>(ks - XK_0);
  if (ks >= XK_F1 && ks <= XK_F24) return vk::F1 + static_cast<unsigned>(ks - XK_F1);
  if (ks >= XK_KP_0 && ks <= XK_KP_9) return vk::Numpad0 + static_cast<unsigned>(ks - XK_KP_0);
  for (const auto& p : kPairs) if (p.ks == ks) return p.vk;
  return 0;
}

unsigned ModsToX(unsigned m) {
  unsigned r = 0;
  if (m & kModCtrl) r |= ControlMask;
  if (m & kModAlt) r |= Mod1Mask;
  if (m & kModShift) r |= ShiftMask;
  if (m & kModWin) r |= Mod4Mask;
  return r;
}

}  // namespace pcs::lx
