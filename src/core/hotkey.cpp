#include "hotkey.hpp"

#include "util.hpp"
#include "vk.hpp"

namespace pcs {
namespace {
struct NamedKey { const char* name; unsigned vk; };
const NamedKey kNamed[] = {
    {"Up", vk::Up}, {"Down", vk::Down}, {"Left", vk::Left}, {"Right", vk::Right},
    {"Home", vk::Home}, {"End", vk::End}, {"PgUp", vk::Prior}, {"PgDn", vk::Next},
    {"Ins", vk::Insert}, {"Del", vk::Delete}, {"Esc", vk::Escape}, {"Tab", vk::Tab},
    {"Space", vk::Space}, {"Enter", vk::Return}, {"Backspace", vk::Back},
    {"Plus", vk::OemPlus}, {"Minus", vk::OemMinus}, {"Comma", vk::OemComma},
    {"Period", vk::OemPeriod}, {"Slash", vk::Oem2}, {"Semicolon", vk::Oem1},
    {"Quote", vk::Oem7}, {"Backslash", vk::Oem5}, {"Backtick", vk::Oem3},
    {"LBracket", vk::Oem4}, {"RBracket", vk::Oem6}, {"PrtSc", vk::Snapshot},
};
}  // namespace

std::string HotkeyKeyName(unsigned v) {
  if (v >= 'A' && v <= 'Z') return std::string(1, static_cast<char>(v));
  if (v >= '0' && v <= '9') return std::string(1, static_cast<char>(v));
  if (v >= vk::F1 && v <= vk::F24) return "F" + std::to_string(v - vk::F1 + 1);
  if (v >= vk::Numpad0 && v <= vk::Numpad9) return "Num" + std::to_string(v - vk::Numpad0);
  for (auto& k : kNamed) if (k.vk == v) return k.name;
  return "";
}

std::string FormatHotkey(const Hotkey& h) {
  std::string s;
  if (h.mods & kModCtrl) s += "Ctrl+";
  if (h.mods & kModAlt) s += "Alt+";
  if (h.mods & kModShift) s += "Shift+";
  if (h.mods & kModWin) s += "Win+";
  return s + HotkeyKeyName(h.vk);
}

std::optional<Hotkey> ParseHotkey(const std::string& text) {
  if (text.empty() || text.size() > 40) return std::nullopt;
  std::vector<std::string> parts;
  size_t start = 0;
  for (;;) {
    size_t p = text.find('+', start);
    parts.push_back(Trim(text.substr(start, p == std::string::npos ? p : p - start)));
    if (p == std::string::npos) break;
    start = p + 1;
  }
  if (parts.size() < 2) return std::nullopt;
  Hotkey h;
  for (size_t i = 0; i + 1 < parts.size(); ++i) {
    std::string m = ToLowerAscii(parts[i]);
    unsigned f = 0;
    if (m == "ctrl" || m == "control") f = kModCtrl;
    else if (m == "alt") f = kModAlt;
    else if (m == "shift") f = kModShift;
    else if (m == "win" || m == "windows" || m == "super") f = kModWin;
    else return std::nullopt;
    if (h.mods & f) return std::nullopt;  // duplicate modifier
    h.mods |= f;
  }
  std::string key = ToLowerAscii(parts.back());
  if (key.empty()) return std::nullopt;
  for (unsigned v = 0x30; v <= vk::F24; ++v) {
    std::string n = HotkeyKeyName(v);
    if (!n.empty() && ToLowerAscii(n) == key) { h.vk = v; return h; }
  }
  for (auto& k : kNamed) if (ToLowerAscii(k.name) == key) { h.vk = k.vk; return h; }
  return std::nullopt;
}

std::vector<size_t> FindHotkeyProblems(const std::vector<std::string>& hotkeys) {
  std::vector<size_t> bad;
  std::vector<Hotkey> seen;
  for (size_t i = 0; i < hotkeys.size(); ++i) {
    auto h = ParseHotkey(hotkeys[i]);
    if (!h) { bad.push_back(i); continue; }
    bool dup = false;
    for (auto& s : seen) if (s == *h) dup = true;
    if (dup) bad.push_back(i); else seen.push_back(*h);
  }
  return bad;
}

}  // namespace pcs
