// Privacy policy for the optional keystroke display.
//
// DESIGN RULES (enforced by tests):
//  * Plain typing is never displayed in the default "shortcuts only" mode.
//  * Nothing is displayed for password fields, password managers, credential
//    prompts, remote-desktop clients, user-excluded apps or sensitive window titles.
//  * The result is a short display label held in memory only; nothing is logged.
#pragma once
#include <optional>
#include <string>
#include <vector>

namespace pcs {

enum class KeyMode { ShortcutsOnly = 0, AllKeysExceptSensitive = 1 };

struct KeyEvent {
  unsigned vk = 0;
  bool ctrl = false, alt = false, shift = false, win = false;
  bool capsLock = false;
};

struct ForegroundInfo {
  std::string exeLower;    // file name only, lower-case, e.g. "chrome.exe"
  std::string titleLower;  // lower-cased window title
  bool passwordFocus = false;  // focused control has the Win32 ES_PASSWORD style
  bool unknown = false;        // no foreground window (secure desktop / lock screen)
};

struct KeyPolicy {
  KeyMode mode = KeyMode::ShortcutsOnly;
  bool pauseInBrowsers = true;
  bool sensitiveTitles = true;
  std::vector<std::string> excludedApps;  // user exclusions, lower-case exe names
};

bool IsModifierKey(unsigned vk);
bool IsTextKey(unsigned vk);       // keys that normally produce characters
bool IsBrowserApp(const std::string& exeLower);
bool IsBuiltinBlockedApp(const std::string& exeLower);
bool IsSensitiveTitle(const std::string& titleLower);
bool IsExcludedApp(const std::string& exeLower, const std::vector<std::string>& user);
std::string KeyDisplayName(unsigned vk);
const std::vector<std::string>& BuiltinBlockedApps();

// Returns the label to display, or nullopt when the key must be ignored.
std::optional<std::string> DescribeKey(const KeyEvent& ev, const ForegroundInfo& fg, const KeyPolicy& policy);

}  // namespace pcs
