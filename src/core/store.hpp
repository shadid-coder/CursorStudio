// Local file persistence for settings and presets (atomic writes, corruption recovery).
#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "settings.hpp"

namespace pcs {

enum class LoadStatus { Ok, Missing, Corrupt, IoError };
struct LoadResult {
  LoadStatus status = LoadStatus::Missing;
  std::string message;
  int issues = 0;
};

constexpr size_t kMaxSettingsBytes = 1 << 20;  // refuse to parse files bigger than 1 MiB

LoadResult LoadSettingsFile(const std::filesystem::path& file, Settings& s);
bool SaveSettingsFile(const std::filesystem::path& file, Settings& s, std::string* err = nullptr);

// Returns "" if the name is unusable. Allowed: letters, digits, space, '_' and '-', max 40 chars.
std::string SanitizePresetName(const std::string& name);

class PresetStore {
 public:
  explicit PresetStore(std::filesystem::path dir) : dir_(std::move(dir)) {}
  std::vector<std::string> UserPresetNames() const;
  bool IsBuiltin(const std::string& name) const;
  bool Load(const std::string& name, Settings& look) const;  // built-in or user preset
  bool SaveUser(const std::string& name, Settings& s, std::string* err = nullptr) const;
  bool DeleteUser(const std::string& name) const;
 private:
  std::filesystem::path dir_;
  std::filesystem::path FileFor(const std::string& clean) const { return dir_ / (clean + ".json"); }
};

}  // namespace pcs
