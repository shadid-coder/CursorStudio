// Windows virtual-key codes as plain constants, so the core library can reason
// about keys without including <windows.h> (keeps it testable on any OS).
#pragma once
namespace pcs::vk {
constexpr unsigned Back = 0x08, Tab = 0x09, Return = 0x0D, Shift = 0x10, Control = 0x11, Menu = 0x12,
                   Capital = 0x14, Escape = 0x1B, Space = 0x20, Prior = 0x21, Next = 0x22, End = 0x23,
                   Home = 0x24, Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28, Snapshot = 0x2C,
                   Insert = 0x2D, Delete = 0x2E, LWin = 0x5B, RWin = 0x5C, Apps = 0x5D,
                   Numpad0 = 0x60, Numpad9 = 0x69, Multiply = 0x6A, Add = 0x6B, Subtract = 0x6D,
                   Decimal = 0x6E, Divide = 0x6F, F1 = 0x70, F24 = 0x87, NumLock = 0x90, Scroll = 0x91,
                   LShift = 0xA0, RShift = 0xA1, LControl = 0xA2, RControl = 0xA3, LMenu = 0xA4, RMenu = 0xA5,
                   Oem1 = 0xBA, OemPlus = 0xBB, OemComma = 0xBC, OemMinus = 0xBD, OemPeriod = 0xBE,
                   Oem2 = 0xBF, Oem3 = 0xC0, Oem4 = 0xDB, Oem5 = 0xDC, Oem6 = 0xDD, Oem7 = 0xDE,
                   ProcessKey = 0xE5, Packet = 0xE7;
}  // namespace pcs::vk
