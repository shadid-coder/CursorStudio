#include "store.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace pcs {
namespace fs = std::filesystem;

LoadResult LoadSettingsFile(const fs::path& file, Settings& s) {
  LoadResult r;
  std::error_code ec;
  if (!fs::exists(file, ec)) { r.status = LoadStatus::Missing; return r; }
  auto size = fs::file_size(file, ec);
  if (ec) { r.status = LoadStatus::IoError; r.message = "cannot stat settings file"; return r; }
  std::string text;
  if (size <= kMaxSettingsBytes) {
    std::ifstream in(file, std::ios::binary);
    if (!in) { r.status = LoadStatus::IoError; r.message = "cannot open settings file"; return r; }
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
  } else text = "<too large>";
  Json j;
  std::string perr;
  if (size > kMaxSettingsBytes || !Json::parse(text, j, &perr) || !j.isObject()) {
    r.status = LoadStatus::Corrupt;
    r.message = size > kMaxSettingsBytes ? "settings file too large" : (perr.empty() ? "not a JSON object" : perr);
    fs::path bad = file;
    bad += ".corrupt";
    fs::remove(bad, ec);
    fs::rename(file, bad, ec);  // keep the bad file for inspection; start fresh with defaults
    return r;
  }
  r.issues = SettingsFromJson(j, s);
  r.status = LoadStatus::Ok;
  return r;
}

bool SaveSettingsFile(const fs::path& file, Settings& s, std::string* err) {
  std::error_code ec;
  if (file.has_parent_path()) fs::create_directories(file.parent_path(), ec);
  fs::path tmp = file;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) { if (err) *err = "cannot create temp file"; return false; }
    std::string text = SettingsToJson(s).dump(2);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.flush();
    if (!out) { if (err) *err = "write failed (disk full?)"; fs::remove(tmp, ec); return false; }
  }
  fs::rename(tmp, file, ec);  // atomic replace
  if (ec) { if (err) *err = "rename failed: " + ec.message(); fs::remove(tmp, ec); return false; }
  return true;
}

std::string SanitizePresetName(const std::string& name) {
  std::string out;
  for (unsigned char c : name) {
    bool ok = std::isalnum(c) || c == ' ' || c == '_' || c == '-';
    if (!ok) return "";
    out += static_cast<char>(c);
  }
  size_t a = out.find_first_not_of(' ');
  if (a == std::string::npos) return "";
  size_t b = out.find_last_not_of(' ');
  out = out.substr(a, b - a + 1);
  if (out.size() > 40) return "";
  return out;
}

bool PresetStore::IsBuiltin(const std::string& name) const {
  const auto& n = BuiltinPresetNames();
  return std::find(n.begin(), n.end(), name) != n.end();
}

std::vector<std::string> PresetStore::UserPresetNames() const {
  std::vector<std::string> out;
  std::error_code ec;
  if (!fs::is_directory(dir_, ec)) return out;
  for (auto& e : fs::directory_iterator(dir_, ec)) {
    if (!e.is_regular_file() || e.path().extension() != ".json") continue;
    std::string stem = e.path().stem().string();
    if (SanitizePresetName(stem) == stem && !IsBuiltin(stem)) out.push_back(stem);
  }
  std::sort(out.begin(), out.end());
  return out;
}

bool PresetStore::Load(const std::string& name, Settings& look) const {
  Settings tmp;
  if (BuiltinPreset(name, tmp)) { ApplyLook(look, tmp); return true; }
  std::string clean = SanitizePresetName(name);
  if (clean.empty()) return false;
  std::ifstream in(FileFor(clean), std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  if (ss.str().size() > kMaxSettingsBytes) return false;
  Json j;
  if (!Json::parse(ss.str(), j) || !j.isObject()) return false;
  LookFromJson(j, tmp);
  ApplyLook(look, tmp);
  return true;
}

bool PresetStore::SaveUser(const std::string& name, Settings& s, std::string* err) const {
  std::string clean = SanitizePresetName(name);
  if (clean.empty()) { if (err) *err = "Use letters, numbers, spaces, - or _ (max 40)."; return false; }
  if (IsBuiltin(clean)) { if (err) *err = "That name is reserved by a built-in preset."; return false; }
  std::error_code ec;
  fs::create_directories(dir_, ec);
  std::ofstream out(FileFor(clean), std::ios::binary | std::ios::trunc);
  if (!out) { if (err) *err = "cannot write preset file"; return false; }
  std::string text = LookToJson(s).dump(2);
  out.write(text.data(), static_cast<std::streamsize>(text.size()));
  out.flush();
  if (!out) { if (err) *err = "write failed"; return false; }
  return true;
}

bool PresetStore::DeleteUser(const std::string& name) const {
  std::string clean = SanitizePresetName(name);
  if (clean.empty() || IsBuiltin(clean)) return false;
  std::error_code ec;
  return fs::remove(FileFor(clean), ec) && !ec;
}

}  // namespace pcs
