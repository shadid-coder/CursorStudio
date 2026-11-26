// Parsing/formatting of global-shortcut strings such as "Ctrl+Alt+F1".
#pragma once
#include <optional>
#include <string>
#include <vector>

namespace pcs {

// Same numeric values as Win32 MOD_ALT/MOD_CONTROL/MOD_SHIFT/MOD_WIN.
constexpr unsigned kModAlt = 1, kModCtrl = 2, kModShift = 4, kModWin = 8;

struct Hotkey {
  unsigned mods = 0;
  unsigned vk = 0;
  bool operator==(const Hotkey& o) const { return mods == o.mods && vk == o.vk; }
};

// Global hotkeys require at least one modifier and a supported key.
std::optional<Hotkey> ParseHotkey(const std::string& text);
std::string FormatHotkey(const Hotkey& h);
// Name used in shortcut strings for a virtual key ("" if unsupported).
std::string HotkeyKeyName(unsigned vk);
// Indices of entries that are invalid or collide with an earlier entry.
std::vector<size_t> FindHotkeyProblems(const std::vector<std::string>& hotkeys);

}  // namespace pcs
