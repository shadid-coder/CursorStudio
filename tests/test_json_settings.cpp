#include <cmath>
#include <filesystem>
#include <fstream>

#include "../src/core/json.hpp"
#include "../src/core/settings.hpp"
#include "../src/core/store.hpp"
#include "test_framework.hpp"

using namespace pcs;
namespace fs = std::filesystem;

static fs::path TempDir(const char* tag) {
  fs::path p = fs::temp_directory_path() / (std::string("pcs_test_") + tag);
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p);
  return p;
}

TEST(json_roundtrip) {
  Json o = Json::MakeObject();
  o.set("a", Json::MakeNumber(1.5));
  o.set("s", Json::MakeString("he\"llo\n\u00e9"));
  Json arr = Json::MakeArray();
  arr.push(Json::MakeBool(true));
  o.set("arr", arr);
  Json back;
  std::string err;
  CHECK(Json::parse(o.dump(), back, &err));
  CHECK_EQ(back.find("a")->asNumber(), 1.5);
  CHECK_EQ(back.find("s")->asString(), std::string("he\"llo\n\u00e9"));
  CHECK(back.find("arr")->items()[0].asBool());
}

TEST(json_rejects_malformed) {
  const char* bad[] = {"", "{", "{\"a\":}", "[1,]", "{\"a\":1,}", "\"abc", "{'a':1}", "nul", "1e", "{\"a\" 1}",
                       "[1 2]", "{\"a\":1} x", "\"\\ud800\"", "\"\\x\"", "-", "{\"a\":\"\x01\"}"};
  for (auto* t : bad) { Json j; CHECK(!Json::parse(t, j)); }
}

TEST(json_depth_limit_no_crash) {
  std::string deep(5000, '[');
  Json j;
  CHECK(!Json::parse(deep, j));
}

TEST(json_unicode_escapes) {
  Json j;
  CHECK(Json::parse("\"\\u00e9\\ud83d\\ude00\"", j));
  CHECK_EQ(j.asString(), std::string("\xC3\xA9\xF0\x9F\x98\x80"));
}

TEST(settings_defaults_are_privacy_safe) {
  Settings s;
  CHECK(!s.kvEnabled);                 // keystroke display OFF by default
  CHECK_EQ(s.kvMode, 0);               // shortcuts only
  CHECK(s.kvPauseInBrowsers);
  CHECK(s.kvSensitiveTitles);
  CHECK(!s.startWithWindows);          // no autostart unless user opts in
  CHECK(s.hideDashboardFromCapture);
  CHECK(!s.ctEnabled);
}

TEST(settings_roundtrip_all_fields) {
  Settings a;
  a.hlRadius = 77; a.hlColor = 0x123456; a.kvEnabled = true; a.kvExcludedApps = {"foo.exe", "bar.exe"};
  a.hotkeys.toggleDraw = "Ctrl+Shift+F10"; a.activePreset = "Teaching"; a.maxFps = 90;
  Json j = SettingsToJson(a);
  Json parsed;
  CHECK(Json::parse(j.dump(), parsed));
  Settings b;
  CHECK_EQ(SettingsFromJson(parsed, b), 0);
  CHECK_EQ(b.hlRadius, 77.0);
  CHECK_EQ(b.hlColor, 0x123456u);
  CHECK(b.kvEnabled);
  CHECK_EQ(b.kvExcludedApps.size(), size_t{2});
  CHECK_EQ(b.hotkeys.toggleDraw, std::string("Ctrl+Shift+F10"));
  CHECK_EQ(b.activePreset, std::string("Teaching"));
  CHECK_EQ(b.maxFps, 90);
}

TEST(settings_clamps_hostile_values) {
  Json j;
  CHECK(Json::parse(R"({"hlRadius":1e9,"hlThickness":-50,"maxFps":0,"opacity":"x","hlColor":"#ZZZZZZ",
                        "kvDurationMs":99999999,"unknownKey":1,"kvExcludedApps":[1,"ok.exe","\u0001bad"]})", j));
  Settings s;
  int issues = SettingsFromJson(j, s);
  CHECK(issues >= 3);
  CHECK_EQ(s.hlRadius, 160.0);
  CHECK_EQ(s.hlThickness, 1.0);
  CHECK_EQ(s.maxFps, 20);
  CHECK_EQ(s.opacity, 1.0);        // wrong type ignored
  CHECK_EQ(s.hlColor, 0xFFD60Au);  // invalid colour ignored
  CHECK_EQ(s.kvDurationMs, 6000);
  CHECK_EQ(s.kvExcludedApps.size(), size_t{2});
  CHECK_EQ(s.kvExcludedApps[1], std::string("bad"));  // control char stripped
}

TEST(idle_hide_setting_roundtrips_and_clamps) {
  Settings a;
  CHECK_EQ(a.hlIdleHideSec, 0);  // off by default
  a.hlIdleHideSec = 7;
  Json parsed;
  CHECK(Json::parse(SettingsToJson(a).dump(), parsed));
  Settings b;
  SettingsFromJson(parsed, b);
  CHECK_EQ(b.hlIdleHideSec, 7);
  Json hostile;
  CHECK(Json::parse(R"({"hlIdleHideSec": 9999})", hostile));
  SettingsFromJson(hostile, b);
  CHECK_EQ(b.hlIdleHideSec, 30);
}

TEST(settings_nan_inf_rejected) {
  Json j;
  CHECK(!Json::parse(R"({"hlRadius":1e999})", j));  // overflow to inf is rejected by the parser
}

TEST(hotkeys_repaired_when_invalid_or_duplicate) {
  Settings s;
  s.hotkeys.toggleZoom = "garbage";
  s.hotkeys.toggleDraw = s.hotkeys.toggleSpotlight;  // duplicate
  SanitizeHotkeys(s);
  Settings d;
  CHECK_EQ(s.hotkeys.toggleZoom, d.hotkeys.toggleZoom);
  CHECK_EQ(s.hotkeys.toggleDraw, d.hotkeys.toggleDraw);
}

TEST(presets_builtin_all_load_and_differ) {
  for (auto& n : BuiltinPresetNames()) {
    Settings s;
    CHECK(BuiltinPreset(n, s));
  }
  Settings pres, def;
  BuiltinPreset("Presentation", pres);
  CHECK(pres.spEnabled);
  CHECK(!def.spEnabled);
  Settings none;
  CHECK(!BuiltinPreset("nope", none));
}

TEST(presets_never_touch_system_or_hotkeys) {
  Settings target;
  target.hotkeys.toggleZoom = "Ctrl+Alt+Z";
  target.maxFps = 30;
  target.masterEnabled = false;
  Settings src;
  BuiltinPreset("Presentation", src);
  ApplyLook(target, src);
  CHECK(target.spEnabled);
  CHECK_EQ(target.hotkeys.toggleZoom, std::string("Ctrl+Alt+Z"));
  CHECK_EQ(target.maxFps, 30);
  CHECK(!target.masterEnabled);
}

TEST(themes_change_colours_only) {
  Settings s;
  double r = s.hlRadius;
  CHECK(ApplyTheme(s, "Neon"));
  CHECK_EQ(s.hlColor, 0x00F5D4u);
  CHECK_EQ(s.hlRadius, r);
  CHECK(!ApplyTheme(s, "Nope"));
}

TEST(store_save_load_and_atomic_tmp_removed) {
  auto dir = TempDir("store");
  auto f = dir / "settings.json";
  Settings a;
  a.hlRadius = 99;
  std::string err;
  CHECK(SaveSettingsFile(f, a, &err));
  CHECK(!fs::exists(dir / "settings.json.tmp"));
  Settings b;
  auto r = LoadSettingsFile(f, b);
  CHECK(r.status == LoadStatus::Ok);
  CHECK_EQ(b.hlRadius, 99.0);
}

TEST(store_missing_file) {
  auto dir = TempDir("missing");
  Settings s;
  CHECK(LoadSettingsFile(dir / "nope.json", s).status == LoadStatus::Missing);
}

TEST(store_corrupt_file_is_quarantined_and_defaults_kept) {
  auto dir = TempDir("corrupt");
  auto f = dir / "settings.json";
  { std::ofstream o(f); o << "{ this is not json"; }
  Settings s;
  auto r = LoadSettingsFile(f, s);
  CHECK(r.status == LoadStatus::Corrupt);
  CHECK(fs::exists(dir / "settings.json.corrupt"));
  CHECK(!fs::exists(f));
  CHECK_EQ(s.hlRadius, 38.0);
}

TEST(store_oversized_file_rejected) {
  auto dir = TempDir("big");
  auto f = dir / "settings.json";
  { std::ofstream o(f); o << std::string(kMaxSettingsBytes + 10, ' ') << "{}"; }
  Settings s;
  CHECK(LoadSettingsFile(f, s).status == LoadStatus::Corrupt);
}

TEST(store_wrong_root_type) {
  auto dir = TempDir("root");
  auto f = dir / "settings.json";
  { std::ofstream o(f); o << "[1,2,3]"; }
  Settings s;
  CHECK(LoadSettingsFile(f, s).status == LoadStatus::Corrupt);
}

TEST(preset_names_sanitised) {
  CHECK_EQ(SanitizePresetName("  My Preset-1 "), std::string("My Preset-1"));
  CHECK_EQ(SanitizePresetName("../evil"), std::string(""));
  CHECK_EQ(SanitizePresetName("a/b"), std::string(""));
  CHECK_EQ(SanitizePresetName("a\\b"), std::string(""));
  CHECK_EQ(SanitizePresetName("CON:"), std::string(""));
  CHECK_EQ(SanitizePresetName(""), std::string(""));
  CHECK_EQ(SanitizePresetName(std::string(41, 'a')), std::string(""));
}

TEST(preset_store_user_presets) {
  auto dir = TempDir("presets");
  PresetStore ps(dir);
  Settings s;
  s.hlRadius = 120; s.kvEnabled = true; s.hotkeys.toggleZoom = "Ctrl+Alt+Z";
  std::string err;
  CHECK(ps.SaveUser("Mine", s, &err));
  CHECK(!ps.SaveUser("Default", s, &err));     // reserved
  CHECK(!ps.SaveUser("../x", s, &err));
  auto names = ps.UserPresetNames();
  CHECK_EQ(names.size(), size_t{1});
  Settings t;
  t.hotkeys.toggleZoom = "Ctrl+Alt+Q";
  CHECK(ps.Load("Mine", t));
  CHECK_EQ(t.hlRadius, 120.0);
  CHECK_EQ(t.hotkeys.toggleZoom, std::string("Ctrl+Alt+Q"));  // preset must not change hotkeys
  CHECK(ps.Load("Presentation", t));
  CHECK(!ps.Load("DoesNotExist", t));
  CHECK(!ps.DeleteUser("Presentation"));
  CHECK(ps.DeleteUser("Mine"));
  CHECK(ps.UserPresetNames().empty());
}
