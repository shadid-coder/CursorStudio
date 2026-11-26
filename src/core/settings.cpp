#include "settings.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "hotkey.hpp"

namespace pcs {

const std::vector<HotkeyDef>& HotkeyDefs() {
  static const std::vector<HotkeyDef> defs = {
      {"toggleEffects", "Toggle all effects", &Hotkeys::toggleEffects},
      {"toggleSpotlight", "Toggle spotlight", &Hotkeys::toggleSpotlight},
      {"toggleZoom", "Toggle zoom lens", &Hotkeys::toggleZoom},
      {"zoomIn", "Zoom in", &Hotkeys::zoomIn},
      {"zoomOut", "Zoom out", &Hotkeys::zoomOut},
      {"toggleDraw", "Drawing mode", &Hotkeys::toggleDraw},
      {"clearDrawing", "Clear drawings", &Hotkeys::clearDrawing},
      {"togglePresentation", "Presentation mode", &Hotkeys::togglePresentation},
      {"toggleKeys", "Toggle keystroke display", &Hotkeys::toggleKeys},
      {"resetCounter", "Reset click counter", &Hotkeys::resetCounter},
      {"showDashboard", "Show dashboard", &Hotkeys::showDashboard},
      {"emergencyHide", "EMERGENCY HIDE (all overlays + hooks)", &Hotkeys::emergencyHide},
      {"quitApp", "Quit the application", &Hotkeys::quitApp},
  };
  return defs;
}

namespace {
struct Writer {
  Json& o;
  void B(const char* k, bool& f) { o.set(k, Json::MakeBool(f)); }
  void I(const char* k, int& f, int, int) { o.set(k, Json::MakeNumber(f)); }
  void D(const char* k, double& f, double, double) { o.set(k, Json::MakeNumber(std::round(f * 10000.0) / 10000.0)); }
  void C(const char* k, uint32_t& f) {
    char b[16];
    std::snprintf(b, sizeof b, "#%06X", f & 0xFFFFFFu);
    o.set(k, Json::MakeString(b));
  }
  void S(const char* k, std::string& f, size_t) { o.set(k, Json::MakeString(f)); }
  void L(const char* k, std::vector<std::string>& f, size_t, size_t) {
    Json a = Json::MakeArray();
    for (auto& s : f) a.push(Json::MakeString(s));
    o.set(k, std::move(a));
  }
};

struct Reader {
  const Json& o;
  int issues = 0;
  void B(const char* k, bool& f) {
    if (auto* p = o.find(k)) { if (p->isBool()) f = p->asBool(); else ++issues; }
  }
  void I(const char* k, int& f, int lo, int hi) {
    if (auto* p = o.find(k)) {
      if (p->isNumber() && std::isfinite(p->asNumber())) f = Clamp(static_cast<int>(std::lround(p->asNumber())), lo, hi);
      else ++issues;
    }
  }
  void D(const char* k, double& f, double lo, double hi) {
    if (auto* p = o.find(k)) {
      if (p->isNumber() && std::isfinite(p->asNumber())) f = Clamp(p->asNumber(), lo, hi);
      else ++issues;
    }
  }
  void C(const char* k, uint32_t& f) {
    auto* p = o.find(k);
    if (!p) return;
    if (p->isString()) {
      const std::string& s = p->asString();
      if (s.size() == 7 && s[0] == '#') {
        bool ok = true;
        for (size_t i = 1; i < 7; ++i) ok = ok && std::isxdigit(static_cast<unsigned char>(s[i]));
        if (ok) { f = static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 16)); return; }
      }
      ++issues;
    } else if (p->isNumber() && p->asNumber() >= 0 && p->asNumber() <= 16777215) f = static_cast<uint32_t>(p->asNumber());
    else ++issues;
  }
  static std::string Clean(const std::string& s, size_t maxLen) {
    std::string r;
    for (unsigned char c : s) {
      if (c < 0x20 || c == 0x7F) continue;
      if (r.size() >= maxLen) break;
      r += static_cast<char>(c);
    }
    return r;
  }
  void S(const char* k, std::string& f, size_t maxLen) {
    if (auto* p = o.find(k)) { if (p->isString()) f = Clean(p->asString(), maxLen); else ++issues; }
  }
  void L(const char* k, std::vector<std::string>& f, size_t maxItems, size_t maxLen) {
    auto* p = o.find(k);
    if (!p) return;
    if (!p->isArray()) { ++issues; return; }
    std::vector<std::string> out;
    for (auto& it : p->items()) {
      if (!it.isString()) { ++issues; continue; }
      std::string c = Clean(it.asString(), maxLen);
      if (!c.empty() && out.size() < maxItems) out.push_back(c);
    }
    f = out;
  }
};
}  // namespace

Json SettingsToJson(Settings& s) {
  Json o = Json::MakeObject();
  o.set("schemaVersion", Json::MakeNumber(1));
  Writer w{o};
  s.VisitSystem(w);
  s.VisitLook(w);
  s.VisitHotkeys(w);
  return o;
}
Json LookToJson(Settings& s) {
  Json o = Json::MakeObject();
  o.set("schemaVersion", Json::MakeNumber(1));
  Writer w{o};
  s.VisitLook(w);
  return o;
}
int SettingsFromJson(const Json& j, Settings& s) {
  if (!j.isObject()) return 1;
  Reader r{j};
  s.VisitSystem(r);
  s.VisitLook(r);
  s.VisitHotkeys(r);
  SanitizeHotkeys(s);
  return r.issues;
}
int LookFromJson(const Json& j, Settings& s) {
  if (!j.isObject()) return 1;
  Reader r{j};
  s.VisitLook(r);
  return r.issues;
}
void ApplyLook(Settings& dst, Settings& src) {
  Json j = LookToJson(src);
  LookFromJson(j, dst);
}

void SanitizeHotkeys(Settings& s) {
  const auto& defs = HotkeyDefs();
  std::vector<std::string> v;
  for (auto& d : defs) v.push_back(s.hotkeys.*(d.member));
  if (FindHotkeyProblems(v).empty()) return;
  // Repair: invalid -> default; any remaining duplicate -> reset everything (guaranteed unique).
  Hotkeys def;
  for (size_t i = 0; i < defs.size(); ++i)
    if (!ParseHotkey(v[i])) s.hotkeys.*(defs[i].member) = def.*(defs[i].member);
  v.clear();
  for (auto& d : defs) v.push_back(s.hotkeys.*(d.member));
  if (!FindHotkeyProblems(v).empty()) s.hotkeys = def;
}

// ---------------- themes ----------------
const std::vector<std::string>& ThemeNames() {
  static const std::vector<std::string> n = {"Neon", "Classic", "Ocean", "Sunset", "Mono"};
  return n;
}
bool ApplyTheme(Settings& s, const std::string& name) {
  struct T { const char* n; uint32_t hl, l, r, m, trail, zoomB; };
  static const T themes[] = {
      {"Neon", 0x00F5D4, 0x39FF14, 0xFF2E93, 0xFEE440, 0x9B5DE5, 0x00F5D4},
      {"Classic", 0xFFD60A, 0x30D158, 0xFF453A, 0x0A84FF, 0xFFD60A, 0xFFFFFF},
      {"Ocean", 0x64D2FF, 0x5AC8FA, 0xFF9F0A, 0xBF5AF2, 0x0A84FF, 0x64D2FF},
      {"Sunset", 0xFF9F0A, 0xFFD60A, 0xFF375F, 0xBF5AF2, 0xFF6482, 0xFF9F0A},
      {"Mono", 0xFFFFFF, 0xFFFFFF, 0xBBBBBB, 0x888888, 0xFFFFFF, 0xFFFFFF},
  };
  for (auto& t : themes) {
    if (name == t.n) {
      s.hlColor = t.hl; s.rpLeftColor = t.l; s.rpRightColor = t.r; s.rpMidColor = t.m;
      s.trColor = t.trail; s.zmBorderColor = t.zoomB;
      return true;
    }
  }
  return false;
}

// ---------------- presets ----------------
const std::vector<std::string>& BuiltinPresetNames() {
  static const std::vector<std::string> n = {"Default", "Presentation", "Screen Recording", "Teaching",
                                             "Streaming", "Minimal"};
  return n;
}
bool BuiltinPreset(const std::string& name, Settings& out) {
  Settings s;  // defaults for every look field
  if (name == "Default") {
  } else if (name == "Presentation") {
    s.hlEnabled = true; s.hlStyle = 0; s.hlRadius = 52; s.hlThickness = 6; s.hlFill = 0.2;
    s.rpEnabled = true; s.rpMaxRadius = 90; s.rpDurationMs = 700;
    s.spEnabled = true; s.spRadius = 230; s.spDim = 0.55; s.spFeather = 0.3;
    s.ctEnabled = false; s.trEnabled = false; s.kvEnabled = false;
  } else if (name == "Screen Recording") {
    s.hlEnabled = true; s.hlRadius = 34; s.hlThickness = 3; s.hlOpacity = 0.8;
    s.rpEnabled = true; s.rpMaxRadius = 55; s.trEnabled = true; s.trWidth = 8; s.trLifetimeMs = 350;
  } else if (name == "Teaching") {
    s.hlEnabled = true; s.hlStyle = 1; s.hlRadius = 44; s.hlFill = 0.25;
    s.rpEnabled = true; s.dwFadeSeconds = 0; s.dwWidth = 6; s.ctEnabled = true; s.ctPosition = 5;
  } else if (name == "Streaming") {
    s.hlEnabled = true; s.hlStyle = 3; s.hlRadius = 36; s.hlThickness = 3; s.hlColor = 0x9B5DE5;
    s.rpEnabled = true; s.rpLeftColor = 0x00F5D4; s.rpRightColor = 0xFF2E93; s.trEnabled = true; s.trStyle = 1;
  } else if (name == "Minimal") {
    s.hlEnabled = true; s.hlRadius = 26; s.hlThickness = 2; s.hlOpacity = 0.6; s.hlFill = 0; s.hlPulse = false;
    s.rpEnabled = true; s.rpMaxRadius = 40; s.rpThickness = 2; s.rpOpacity = 0.7;
  } else return false;
  out = s;
  return true;
}

}  // namespace pcs
