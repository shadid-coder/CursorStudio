// All user-configurable state. One field list (Visit*) drives load, save, clamping and presets.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "json.hpp"
#include "util.hpp"

namespace pcs {

enum class HighlightStyle { Ring = 0, Disc = 1, Crosshair = 2, Dashed = 3, Laser = 4 };
enum class TrailStyle { Solid = 0, Rainbow = 1 };
enum class ScreenPos { BottomCenter = 0, BottomLeft = 1, BottomRight = 2, TopCenter = 3, TopLeft = 4, TopRight = 5 };
enum class MonitorMode { All = 0, CursorOnly = 1 };

struct Hotkeys {
  std::string toggleEffects = "Ctrl+Alt+F1", toggleSpotlight = "Ctrl+Alt+F2", toggleZoom = "Ctrl+Alt+F3",
              toggleDraw = "Ctrl+Alt+F4", togglePresentation = "Ctrl+Alt+F5", toggleKeys = "Ctrl+Alt+F6",
              resetCounter = "Ctrl+Alt+F7", clearDrawing = "Ctrl+Alt+F8", showDashboard = "Ctrl+Alt+F9",
              emergencyHide = "Ctrl+Alt+Shift+H", zoomIn = "Ctrl+Alt+Up", zoomOut = "Ctrl+Alt+Down",
              quitApp = "Ctrl+Alt+Q";
};
struct HotkeyDef {
  const char* id;
  const char* label;
  std::string Hotkeys::*member;
};
const std::vector<HotkeyDef>& HotkeyDefs();

struct Settings {
  // ---- look (saved in presets) ----
  double opacity = 1.0;  // global multiplier
  double speed = 1.0;    // global animation speed multiplier
  // highlight
  bool hlEnabled = true;
  int hlStyle = 0;
  bool hlPredict = true;  // compensate display latency by extrapolating the cursor a few ms ahead
  double hlRadius = 38, hlThickness = 4, hlOpacity = 0.85, hlFill = 0.15, hlPulseSpeed = 1.0, hlSmoothing = 0.0;
  bool hlPulse = true;
  int hlIdleHideSec = 0;  // 0 = never hide; otherwise fade the highlight out after this many idle seconds
  uint32_t hlColor = 0xFFD60A;
  // click ripple
  bool rpEnabled = true, rpHoldRing = true;
  uint32_t rpLeftColor = 0x30D158, rpRightColor = 0xFF453A, rpMidColor = 0x0A84FF;
  double rpMaxRadius = 60, rpThickness = 4, rpOpacity = 0.9;
  int rpDurationMs = 600;
  // trail
  bool trEnabled = false;
  int trStyle = 0, trLifetimeMs = 450;
  double trWidth = 10, trOpacity = 0.8;
  uint32_t trColor = 0x64D2FF;
  // spotlight
  bool spEnabled = false;
  double spRadius = 170, spDim = 0.65, spFeather = 0.25;
  uint32_t spColor = 0x000000;
  // zoom lens
  bool zmEnabled = false, zmBorder = true;
  double zmFactor = 2.5, zmRadius = 140, zmBorderWidth = 3;
  uint32_t zmBorderColor = 0xFFFFFF;
  // drawing
  int dwTool = 0, dwFadeSeconds = 0;
  double dwWidth = 5, dwHlWidth = 22;
  uint32_t dwColor = 0xFF453A;
  bool dwHint = true;
  // keystrokes (OFF by default)
  bool kvEnabled = false, kvPauseInBrowsers = true, kvSensitiveTitles = true;
  int kvMode = 0, kvPosition = 0, kvDurationMs = 1800, kvMaxItems = 4;
  double kvSize = 1.0;
  std::vector<std::string> kvExcludedApps;
  // click counter
  bool ctEnabled = false, ctShowButtons = true;
  int ctPosition = 5;

  // ---- system (not part of presets) ----
  bool masterEnabled = true, startWithWindows = false, startHidden = false, hideDashboardFromCapture = true;
  bool firstRunDone = false;
  int uiTheme = 0;  // 0 dark, 1 light
  int maxFps = 60;
  int closeAction = 0;  // when the dashboard window is closed: 0 ask, 1 keep running in the tray, 2 exit
  int monitorMode = 0;
  std::string activePreset = "Default";

  Hotkeys hotkeys;

  template <class V> void VisitLook(V& v) {
    v.D("opacity", opacity, 0.1, 1.0);
    v.D("speed", speed, 0.25, 3.0);
    v.B("hlEnabled", hlEnabled); v.B("hlPredict", hlPredict); v.I("hlStyle", hlStyle, 0, 4);
    v.D("hlRadius", hlRadius, 12, 160); v.D("hlThickness", hlThickness, 1, 20);
    v.D("hlOpacity", hlOpacity, 0.05, 1.0); v.D("hlFill", hlFill, 0, 0.8);
    v.D("hlPulseSpeed", hlPulseSpeed, 0.2, 4.0); v.D("hlSmoothing", hlSmoothing, 0, 0.9);
    v.B("hlPulse", hlPulse); v.I("hlIdleHideSec", hlIdleHideSec, 0, 30); v.C("hlColor", hlColor);
    v.B("rpEnabled", rpEnabled); v.B("rpHoldRing", rpHoldRing);
    v.C("rpLeftColor", rpLeftColor); v.C("rpRightColor", rpRightColor); v.C("rpMidColor", rpMidColor);
    v.D("rpMaxRadius", rpMaxRadius, 20, 200); v.D("rpThickness", rpThickness, 1, 16);
    v.D("rpOpacity", rpOpacity, 0.05, 1.0); v.I("rpDurationMs", rpDurationMs, 150, 2000);
    v.B("trEnabled", trEnabled); v.I("trStyle", trStyle, 0, 1); v.I("trLifetimeMs", trLifetimeMs, 100, 2000);
    v.D("trWidth", trWidth, 2, 40); v.D("trOpacity", trOpacity, 0.05, 1.0); v.C("trColor", trColor);
    v.B("spEnabled", spEnabled); v.D("spRadius", spRadius, 60, 600); v.D("spDim", spDim, 0.1, 0.95);
    v.D("spFeather", spFeather, 0, 1.0); v.C("spColor", spColor);
    v.B("zmEnabled", zmEnabled); v.B("zmBorder", zmBorder); v.D("zmFactor", zmFactor, 1.25, 8.0);
    v.D("zmRadius", zmRadius, 60, 400); v.D("zmBorderWidth", zmBorderWidth, 1, 10); v.C("zmBorderColor", zmBorderColor);
    v.I("dwTool", dwTool, 0, 4); v.I("dwFadeSeconds", dwFadeSeconds, 0, 60);
    v.D("dwWidth", dwWidth, 1, 40); v.D("dwHlWidth", dwHlWidth, 8, 80); v.C("dwColor", dwColor); v.B("dwHint", dwHint);
    v.B("kvEnabled", kvEnabled); v.B("kvPauseInBrowsers", kvPauseInBrowsers); v.B("kvSensitiveTitles", kvSensitiveTitles);
    v.I("kvMode", kvMode, 0, 1); v.I("kvPosition", kvPosition, 0, 5); v.I("kvDurationMs", kvDurationMs, 600, 6000);
    v.I("kvMaxItems", kvMaxItems, 1, 8); v.D("kvSize", kvSize, 0.6, 2.0);
    v.L("kvExcludedApps", kvExcludedApps, 64, 80);
    v.B("ctEnabled", ctEnabled); v.B("ctShowButtons", ctShowButtons); v.I("ctPosition", ctPosition, 0, 5);
  }
  template <class V> void VisitSystem(V& v) {
    v.B("masterEnabled", masterEnabled); v.B("startWithWindows", startWithWindows); v.B("startHidden", startHidden);
    v.B("hideDashboardFromCapture", hideDashboardFromCapture); v.B("firstRunDone", firstRunDone);
    v.I("uiTheme", uiTheme, 0, 1); v.I("maxFps", maxFps, 20, 144); v.I("monitorMode", monitorMode, 0, 1); v.I("closeAction", closeAction, 0, 2);
    v.S("activePreset", activePreset, 40);
  }
  template <class V> void VisitHotkeys(V& v) {
    for (const auto& d : HotkeyDefs()) v.S((std::string("hk.") + d.id).c_str(), hotkeys.*(d.member), 40);
  }
};

// ---- (de)serialisation ----
Json SettingsToJson(Settings& s);                 // look + system + hotkeys
Json LookToJson(Settings& s);                     // look only (presets)
int SettingsFromJson(const Json& j, Settings& s);  // returns number of invalid/ignored fields
int LookFromJson(const Json& j, Settings& s);
void ApplyLook(Settings& dst, Settings& src);      // copy the look portion only
void SanitizeHotkeys(Settings& s);                 // invalid or duplicate shortcuts -> defaults

// ---- themes & presets ----
const std::vector<std::string>& ThemeNames();
bool ApplyTheme(Settings& s, const std::string& name);  // changes colours only
const std::vector<std::string>& BuiltinPresetNames();
bool BuiltinPreset(const std::string& name, Settings& out);  // out = defaults + preset look

}  // namespace pcs
