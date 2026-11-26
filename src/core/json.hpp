// Minimal, dependency-free JSON value + parser + writer.
// Used only for local settings/preset files. Never touches the network.
#pragma once
#include <string>
#include <vector>

namespace pcs {

class Json {
 public:
  enum class Type { Null, Bool, Number, String, Array, Object };

  Json() = default;
  static Json MakeBool(bool v) { Json j; j.t_ = Type::Bool; j.b_ = v; return j; }
  static Json MakeNumber(double v) { Json j; j.t_ = Type::Number; j.n_ = v; return j; }
  static Json MakeString(std::string v) { Json j; j.t_ = Type::String; j.s_ = std::move(v); return j; }
  static Json MakeArray() { Json j; j.t_ = Type::Array; return j; }
  static Json MakeObject() { Json j; j.t_ = Type::Object; return j; }

  Type type() const { return t_; }
  bool isObject() const { return t_ == Type::Object; }
  bool isArray() const { return t_ == Type::Array; }
  bool isString() const { return t_ == Type::String; }
  bool isNumber() const { return t_ == Type::Number; }
  bool isBool() const { return t_ == Type::Bool; }

  bool asBool(bool def = false) const { return t_ == Type::Bool ? b_ : def; }
  double asNumber(double def = 0) const { return t_ == Type::Number ? n_ : def; }
  const std::string& asString() const { return s_; }
  const std::vector<Json>& items() const { return vals_; }

  const Json* find(const std::string& key) const {
    if (t_ != Type::Object) return nullptr;
    for (size_t i = 0; i < keys_.size(); ++i)
      if (keys_[i] == key) return &vals_[i];
    return nullptr;
  }
  void set(const std::string& key, Json v) {
    if (t_ != Type::Object) return;
    for (size_t i = 0; i < keys_.size(); ++i)
      if (keys_[i] == key) { vals_[i] = std::move(v); return; }
    keys_.push_back(key);
    vals_.push_back(std::move(v));
  }
  void push(Json v) { if (t_ == Type::Array) vals_.push_back(std::move(v)); }

  std::string dump(int indent = 2) const;
  // Parses text. Returns false and fills *err on malformed input. Never throws.
  static bool parse(const std::string& text, Json& out, std::string* err = nullptr);

 private:
  Type t_ = Type::Null;
  bool b_ = false;
  double n_ = 0;
  std::string s_;
  std::vector<std::string> keys_;  // object keys (parallel to vals_)
  std::vector<Json> vals_;         // array items or object values

  void dumpTo(std::string& out, int indent, int level) const;
  friend class JsonParser;
};

}  // namespace pcs
