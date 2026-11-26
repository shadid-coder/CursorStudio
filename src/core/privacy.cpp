#include "privacy.hpp"

#include "util.hpp"
#include "vk.hpp"

namespace pcs {

namespace {
const std::vector<std::string> kBlocked = {
    "keepass.exe", "keepassxc.exe", "1password.exe", "bitwarden.exe", "lastpass.exe", "dashlane.exe",
    "enpass.exe", "nordpass.exe", "roboform.exe", "logonui.exe", "consent.exe", "credentialuibroker.exe",
    "credwiz.exe", "mstsc.exe", "vmconnect.exe", "winlogon.exe", "lockapp.exe", "putty.exe", "winscp.exe",
    "veracrypt.exe", "kleopatra.exe", "teamviewer.exe", "anydesk.exe", "openconnect-gui.exe"};
const char* const kBrowsers[] = {"chrome.exe", "msedge.exe", "firefox.exe", "brave.exe", "opera.exe",
                                 "vivaldi.exe", "iexplore.exe", "arc.exe", "chromium.exe", "librewolf.exe",
                                 "waterfox.exe", "zen.exe"};
const char* const kSensitiveTitle[] = {
    "password", "passcode", "passphrase", "sign in", "sign-in", "signin", "log in", "log-in", "login",
    "logon", "credential", "verification code", "one-time", "otp", "2fa", "two-factor", "authenticat",
    "unlock", "security code", "recovery phrase", "seed phrase", "private key", "secret", "vault",
    "bank", "payment", "checkout", "credit card", "card number", "cvv", "paypal", "wallet", "sudo",
    // a few common non-English equivalents
    "contraseña", "iniciar sesión", "mot de passe", "connexion", "passwort", "anmelden", "senha", "palavra-passe",
    "пароль", "密码", "パスワード", "পাসওয়ার্ড"};
}  // namespace

const std::vector<std::string>& BuiltinBlockedApps() { return kBlocked; }

bool IsModifierKey(unsigned v) {
  return v == vk::Shift || v == vk::Control || v == vk::Menu || v == vk::LShift || v == vk::RShift ||
         v == vk::LControl || v == vk::RControl || v == vk::LMenu || v == vk::RMenu || v == vk::LWin ||
         v == vk::RWin;
}

bool IsTextKey(unsigned v) {
  if (v >= 'A' && v <= 'Z') return true;
  if (v >= '0' && v <= '9') return true;
  if (v >= vk::Numpad0 && v <= vk::Numpad9) return true;
  if (v >= vk::Multiply && v <= vk::Divide && v != 0x6C) return true;
  if (v >= vk::Oem1 && v <= vk::Oem3) return true;
  if (v >= vk::Oem4 && v <= vk::Oem7) return true;
  return v == vk::Space;
}

bool IsBrowserApp(const std::string& e) {
  for (auto* b : kBrowsers) if (e == b) return true;
  return false;
}

bool IsBuiltinBlockedApp(const std::string& e) {
  for (auto& b : kBlocked) if (e == b) return true;
  return Contains(e, "passw") || Contains(e, "pinentry") || Contains(e, "credential") ||
         Contains(e, "keychain") || Contains(e, "authenticator") || Contains(e, "keepass");
}

bool IsSensitiveTitle(const std::string& t) {
  for (auto* p : kSensitiveTitle) if (Contains(t, p)) return true;
  return false;
}

bool IsExcludedApp(const std::string& e, const std::vector<std::string>& user) {
  if (IsBuiltinBlockedApp(e)) return true;
  for (auto& u : user) if (!u.empty() && ToLowerAscii(u) == e) return true;
  return false;
}

std::string KeyDisplayName(unsigned v) {
  if (v >= 'A' && v <= 'Z') return std::string(1, static_cast<char>(v));
  if (v >= '0' && v <= '9') return std::string(1, static_cast<char>(v));
  if (v >= vk::F1 && v <= vk::F24) return "F" + std::to_string(v - vk::F1 + 1);
  if (v >= vk::Numpad0 && v <= vk::Numpad9) return "Num " + std::to_string(v - vk::Numpad0);
  switch (v) {
    case vk::Back: return "Backspace";
    case vk::Tab: return "Tab";
    case vk::Return: return "Enter";
    case vk::Escape: return "Esc";
    case vk::Space: return "Space";
    case vk::Prior: return "PgUp";
    case vk::Next: return "PgDn";
    case vk::End: return "End";
    case vk::Home: return "Home";
    case vk::Left: return "\xE2\x86\x90";   // ←
    case vk::Up: return "\xE2\x86\x91";     // ↑
    case vk::Right: return "\xE2\x86\x92";  // →
    case vk::Down: return "\xE2\x86\x93";   // ↓
    case vk::Snapshot: return "PrtSc";
    case vk::Insert: return "Ins";
    case vk::Delete: return "Del";
    case vk::Apps: return "Menu";
    case vk::Multiply: return "*";
    case vk::Add: return "+";
    case vk::Subtract: return "-";
    case vk::Decimal: return ".";
    case vk::Divide: return "/";
    case vk::Oem1: return ";";
    case vk::OemPlus: return "=";
    case vk::OemComma: return ",";
    case vk::OemMinus: return "-";
    case vk::OemPeriod: return ".";
    case vk::Oem2: return "/";
    case vk::Oem3: return "`";
    case vk::Oem4: return "[";
    case vk::Oem5: return "\\";
    case vk::Oem6: return "]";
    case vk::Oem7: return "'";
    default: return "";
  }
}

namespace {
// Keys that carry no typed text and are fine to show on their own.
bool IsStandaloneSafeKey(unsigned v) {
  if (v >= vk::F1 && v <= vk::F24) return true;
  switch (v) {
    case vk::Escape: case vk::Snapshot: case vk::Left: case vk::Right: case vk::Up: case vk::Down:
    case vk::Home: case vk::End: case vk::Prior: case vk::Next: case vk::Insert: case vk::Delete:
      return true;
    default: return false;
  }
}
std::string ModPrefix(const KeyEvent& e) {
  std::string s;
  if (e.ctrl) s += "Ctrl+";
  if (e.alt) s += "Alt+";
  if (e.shift) s += "Shift+";
  if (e.win) s += "Win+";
  return s;
}
}  // namespace

std::optional<std::string> DescribeKey(const KeyEvent& ev, const ForegroundInfo& fg, const KeyPolicy& pol) {
  if (IsModifierKey(ev.vk)) return std::nullopt;
  if (ev.vk == vk::ProcessKey || ev.vk == vk::Packet) return std::nullopt;  // IME / synthetic text
  // Context checks come first: they can never be overridden by the mode.
  if (fg.unknown || fg.passwordFocus) return std::nullopt;
  if (IsExcludedApp(fg.exeLower, pol.excludedApps)) return std::nullopt;
  if (pol.sensitiveTitles && IsSensitiveTitle(fg.titleLower)) return std::nullopt;

  const bool browser = IsBrowserApp(fg.exeLower);
  const bool command = ev.ctrl || ev.alt || ev.win;
  const std::string name = KeyDisplayName(ev.vk);
  if (name.empty()) return std::nullopt;

  if (IsTextKey(ev.vk)) {
    if (command) {
      if (ev.ctrl && ev.alt && !ev.win) return std::nullopt;  // may be AltGr-typed character
      return ModPrefix(ev) + name;
    }
    if (pol.mode == KeyMode::ShortcutsOnly) return std::nullopt;
    if (browser && pol.pauseInBrowsers) return std::nullopt;
    if (ev.vk >= 'A' && ev.vk <= 'Z') {
      bool upper = ev.shift != ev.capsLock;
      char c = static_cast<char>(upper ? ev.vk : ev.vk - 'A' + 'a');
      return std::string(1, c);
    }
    return ev.shift ? "Shift+" + name : name;
  }

  // Named (non-text) keys.
  if (command || IsStandaloneSafeKey(ev.vk)) return ModPrefix(ev) + name;
  if (pol.mode == KeyMode::ShortcutsOnly) return std::nullopt;  // Enter/Backspace/Tab alone
  if (browser && pol.pauseInBrowsers) return std::nullopt;
  return ModPrefix(ev) + name;
}

}  // namespace pcs
