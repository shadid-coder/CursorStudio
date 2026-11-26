#include "../src/core/hotkey.hpp"
#include "../src/core/privacy.hpp"
#include "../src/core/vk.hpp"
#include "test_framework.hpp"

using namespace pcs;

static ForegroundInfo Fg(const char* exe = "notepad.exe", const char* title = "untitled - notepad") {
  ForegroundInfo f;
  f.exeLower = exe; f.titleLower = title;
  return f;
}
static KeyEvent Key(unsigned vkc, bool ctrl = false, bool alt = false, bool shift = false, bool win = false) {
  KeyEvent e; e.vk = vkc; e.ctrl = ctrl; e.alt = alt; e.shift = shift; e.win = win;
  return e;
}

TEST(privacy_default_mode_never_shows_plain_typing) {
  KeyPolicy p;  // shortcuts only
  for (unsigned v = 0; v < 256; ++v) {
    if (!IsTextKey(v)) continue;
    CHECK(!DescribeKey(Key(v), Fg(), p).has_value());
    CHECK(!DescribeKey(Key(v, false, false, true), Fg(), p).has_value());  // Shift+letter is still typing
  }
}

TEST(privacy_default_mode_hides_enter_backspace_tab_space) {
  KeyPolicy p;
  CHECK(!DescribeKey(Key(vk::Return), Fg(), p));
  CHECK(!DescribeKey(Key(vk::Back), Fg(), p));
  CHECK(!DescribeKey(Key(vk::Tab), Fg(), p));
  CHECK(!DescribeKey(Key(vk::Space), Fg(), p));
}

TEST(privacy_shortcuts_are_shown) {
  KeyPolicy p;
  CHECK_EQ(*DescribeKey(Key('C', true), Fg(), p), std::string("Ctrl+C"));
  CHECK_EQ(*DescribeKey(Key('S', true, false, true), Fg(), p), std::string("Ctrl+Shift+S"));
  CHECK_EQ(*DescribeKey(Key((vk::F1 + 4)), Fg(), p), std::string("F5"));
  CHECK_EQ(*DescribeKey(Key('D', false, false, false, true), Fg(), p), std::string("Win+D"));
  CHECK_EQ(*DescribeKey(Key(vk::Back, true), Fg(), p), std::string("Ctrl+Backspace"));
}

TEST(privacy_altgr_combo_not_shown_as_text) {
  KeyPolicy p;
  CHECK(!DescribeKey(Key('E', true, true), Fg(), p));  // Ctrl+Alt+E may be AltGr-typed "€"
}

TEST(privacy_modifiers_alone_ignored) {
  KeyPolicy p;
  for (unsigned v : {vk::Shift, vk::Control, vk::Menu, vk::LWin, vk::RControl}) CHECK(!DescribeKey(Key(v), Fg(), p));
}

TEST(privacy_ime_and_synthetic_ignored_in_all_modes) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  CHECK(!DescribeKey(Key(vk::ProcessKey), Fg(), p));
  CHECK(!DescribeKey(Key(vk::Packet), Fg(), p));
}

TEST(privacy_password_focus_blocks_everything_in_all_modes) {
  for (auto mode : {KeyMode::ShortcutsOnly, KeyMode::AllKeysExceptSensitive}) {
    KeyPolicy p; p.mode = mode;
    ForegroundInfo f = Fg(); f.passwordFocus = true;
    for (unsigned v = 0; v < 256; ++v) CHECK(!DescribeKey(Key(v), f, p));
    CHECK(!DescribeKey(Key('C', true), f, p));
    CHECK(!DescribeKey(Key((vk::F1 + 4)), f, p));
  }
}

TEST(privacy_unknown_foreground_blocks_everything) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  ForegroundInfo f = Fg(); f.unknown = true;
  for (unsigned v = 0; v < 256; ++v) CHECK(!DescribeKey(Key(v), f, p));
}

TEST(privacy_builtin_blocked_apps) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  for (auto& app : BuiltinBlockedApps()) CHECK(!DescribeKey(Key('A', true), Fg(app.c_str()), p));
  CHECK(!DescribeKey(Key('A'), Fg("somepasswordtool.exe"), p));
  CHECK(!DescribeKey(Key('A'), Fg("gpg-pinentry-qt.exe"), p));
}

TEST(privacy_user_excluded_apps_case_insensitive) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive; p.excludedApps = {"MyBank.EXE"};
  CHECK(!DescribeKey(Key('A'), Fg("mybank.exe"), p));
  CHECK(DescribeKey(Key('A'), Fg("notepad.exe"), p).has_value());
}

TEST(privacy_sensitive_titles_block) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  for (const char* t : {"sign in to your account", "enter password", "log in - example", "paypal checkout",
                        "two-factor authentication", "verification code", "mot de passe oublié", "密码登录",
                        "unlock vault"}) {
    CHECK(!DescribeKey(Key('A'), Fg("app.exe", t), p));
    CHECK(!DescribeKey(Key('C', true), Fg("app.exe", t), p));
  }
  CHECK(DescribeKey(Key('A'), Fg("app.exe", "my notes"), p).has_value());
  p.sensitiveTitles = false;
  CHECK(DescribeKey(Key('A'), Fg("app.exe", "log in"), p).has_value());
}

TEST(privacy_browsers_paused_for_typing_only) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  auto f = Fg("chrome.exe", "new tab");
  CHECK(!DescribeKey(Key('A'), f, p));
  CHECK(!DescribeKey(Key(vk::Return), f, p));
  CHECK(DescribeKey(Key('T', true), f, p).has_value());   // Ctrl+T is a shortcut
  CHECK(DescribeKey(Key((vk::F1 + 4)), f, p).has_value());
  p.pauseInBrowsers = false;
  CHECK(DescribeKey(Key('A'), f, p).has_value());
}

TEST(privacy_all_keys_mode_labels) {
  KeyPolicy p; p.mode = KeyMode::AllKeysExceptSensitive;
  CHECK_EQ(*DescribeKey(Key('A'), Fg(), p), std::string("a"));
  CHECK_EQ(*DescribeKey(Key('A', false, false, true), Fg(), p), std::string("A"));
  KeyEvent caps = Key('A'); caps.capsLock = true;
  CHECK_EQ(*DescribeKey(caps, Fg(), p), std::string("A"));
  CHECK_EQ(*DescribeKey(Key(vk::Return), Fg(), p), std::string("Enter"));
  CHECK_EQ(*DescribeKey(Key('1', false, false, true), Fg(), p), std::string("Shift+1"));
}

TEST(privacy_fuzz_default_policy_never_emits_a_character_label) {
  // Property test: with the default policy, no combination of modifiers-free keys yields output
  // containing a single letter/digit label. Exhaustive over vk x modifier combinations.
  KeyPolicy p;
  for (unsigned v = 0; v < 256; ++v)
    for (int m = 0; m < 16; ++m) {
      KeyEvent e = Key(v, m & 1, m & 2, m & 4, m & 8);
      auto r = DescribeKey(e, Fg(), p);
      if (r && !(e.ctrl || e.alt || e.win) && IsTextKey(v)) CHECK(false);
      if (r && IsTextKey(v) && e.ctrl && e.alt && !e.win) CHECK(false);
    }
}

TEST(hotkey_parse_format_roundtrip) {
  for (const char* s : {"Ctrl+Alt+F1", "Ctrl+Alt+Shift+H", "Ctrl+Alt+Up", "Shift+Win+Z", "Alt+Plus", "Ctrl+Num5"}) {
    auto h = ParseHotkey(s);
    CHECK(h.has_value());
    if (h) CHECK_EQ(FormatHotkey(*h), std::string(s));
  }
  auto h = ParseHotkey("ctrl + alt + f12");
  CHECK(h.has_value());
  if (h) CHECK_EQ(h->vk, unsigned(vk::F1 + 11));
}

TEST(hotkey_rejects_bad_input) {
  for (const char* s : {"", "F1", "Ctrl", "Ctrl+", "Ctrl+Ctrl+A", "Foo+A", "Ctrl+Alt+NotAKey", "+++", "Ctrl+Alt+F25",
                        "A"}) CHECK(!ParseHotkey(s).has_value());
}

TEST(hotkey_conflict_detection) {
  auto bad = FindHotkeyProblems({"Ctrl+Alt+F1", "Ctrl+Alt+F2", "ctrl+alt+f1", "nonsense"});
  CHECK_EQ(bad.size(), size_t{2});
  CHECK_EQ(bad[0], size_t{2});
  CHECK_EQ(bad[1], size_t{3});
}
