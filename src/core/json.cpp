#include "json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace pcs {

namespace {
void AppendUtf8(std::string& out, unsigned cp) {
  if (cp < 0x80) out += static_cast<char>(cp);
  else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
}
void Escape(std::string& out, const std::string& s) {
  out += '"';
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04x", c);
          out += buf;
        } else out += static_cast<char>(c);
    }
  }
  out += '"';
}
}  // namespace

class JsonParser {
 public:
  explicit JsonParser(const std::string& t) : s_(t) {}
  bool run(Json& out, std::string* err) {
    skipWs();
    if (!value(out, 0)) { report(err); return false; }
    skipWs();
    if (p_ != s_.size()) { fail("trailing characters"); report(err); return false; }
    return true;
  }

 private:
  const std::string& s_;
  size_t p_ = 0;
  std::string err_;

  void report(std::string* e) const {
    if (e) *e = err_ + " at offset " + std::to_string(p_);
  }
  bool fail(const char* m) { if (err_.empty()) err_ = m; return false; }
  void skipWs() {
    while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\n' || s_[p_] == '\r')) ++p_;
  }
  bool lit(const char* w) {
    size_t n = std::char_traits<char>::length(w);
    if (s_.compare(p_, n, w) == 0) { p_ += n; return true; }
    return false;
  }
  bool value(Json& out, int depth) {
    if (depth > 48) return fail("nesting too deep");
    if (p_ >= s_.size()) return fail("unexpected end");
    char c = s_[p_];
    if (c == '{') return object(out, depth);
    if (c == '[') return array(out, depth);
    if (c == '"') { std::string str; if (!string(str)) return false; out = Json::MakeString(std::move(str)); return true; }
    if (c == 't') { if (lit("true")) { out = Json::MakeBool(true); return true; } return fail("bad literal"); }
    if (c == 'f') { if (lit("false")) { out = Json::MakeBool(false); return true; } return fail("bad literal"); }
    if (c == 'n') { if (lit("null")) { out = Json(); return true; } return fail("bad literal"); }
    return number(out);
  }
  bool number(Json& out) {
    size_t st = p_;
    if (p_ < s_.size() && s_[p_] == '-') ++p_;
    size_t digits = 0;
    while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) { ++p_; ++digits; }
    if (p_ < s_.size() && s_[p_] == '.') {
      ++p_;
      while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) { ++p_; ++digits; }
    }
    if (digits == 0) { p_ = st; return fail("invalid value"); }
    if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
      ++p_;
      if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-')) ++p_;
      size_t ed = 0;
      while (p_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[p_]))) { ++p_; ++ed; }
      if (!ed) return fail("bad exponent");
    }
    double d = std::strtod(s_.substr(st, p_ - st).c_str(), nullptr);
    if (!std::isfinite(d)) return fail("number out of range");
    out = Json::MakeNumber(d);
    return true;
  }
  bool hex4(unsigned& v) {
    if (p_ + 4 > s_.size()) return fail("bad \\u escape");
    v = 0;
    for (int i = 0; i < 4; ++i) {
      char c = s_[p_++];
      v <<= 4;
      if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
      else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
      else return fail("bad hex digit");
    }
    return true;
  }
  bool string(std::string& out) {
    ++p_;  // opening quote
    while (p_ < s_.size()) {
      unsigned char c = static_cast<unsigned char>(s_[p_++]);
      if (c == '"') return true;
      if (c < 0x20) return fail("control character in string");
      if (c != '\\') { out += static_cast<char>(c); continue; }
      if (p_ >= s_.size()) break;
      char e = s_[p_++];
      switch (e) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          unsigned cp;
          if (!hex4(cp)) return false;
          if (cp >= 0xD800 && cp < 0xDC00) {
            if (s_.compare(p_, 2, "\\u") != 0) return fail("lone surrogate");
            p_ += 2;
            unsigned lo;
            if (!hex4(lo)) return false;
            if (lo < 0xDC00 || lo > 0xDFFF) return fail("bad surrogate pair");
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) return fail("lone surrogate");
          AppendUtf8(out, cp);
          break;
        }
        default: return fail("bad escape");
      }
    }
    return fail("unterminated string");
  }
  bool array(Json& out, int depth) {
    ++p_;
    out = Json::MakeArray();
    skipWs();
    if (p_ < s_.size() && s_[p_] == ']') { ++p_; return true; }
    for (;;) {
      Json v;
      skipWs();
      if (!value(v, depth + 1)) return false;
      out.push(std::move(v));
      skipWs();
      if (p_ >= s_.size()) return fail("unterminated array");
      if (s_[p_] == ',') { ++p_; continue; }
      if (s_[p_] == ']') { ++p_; return true; }
      return fail("expected , or ]");
    }
  }
  bool object(Json& out, int depth) {
    ++p_;
    out = Json::MakeObject();
    skipWs();
    if (p_ < s_.size() && s_[p_] == '}') { ++p_; return true; }
    for (;;) {
      skipWs();
      if (p_ >= s_.size() || s_[p_] != '"') return fail("expected key");
      std::string k;
      if (!string(k)) return false;
      skipWs();
      if (p_ >= s_.size() || s_[p_] != ':') return fail("expected :");
      ++p_;
      skipWs();
      Json v;
      if (!value(v, depth + 1)) return false;
      out.set(k, std::move(v));
      skipWs();
      if (p_ >= s_.size()) return fail("unterminated object");
      if (s_[p_] == ',') { ++p_; continue; }
      if (s_[p_] == '}') { ++p_; return true; }
      return fail("expected , or }");
    }
  }
};

bool Json::parse(const std::string& text, Json& out, std::string* err) {
  JsonParser p(text);
  Json tmp;
  if (!p.run(tmp, err)) return false;
  out = std::move(tmp);
  return true;
}

void Json::dumpTo(std::string& out, int indent, int level) const {
  auto nl = [&](int lv) {
    if (indent > 0) { out += '\n'; out.append(static_cast<size_t>(lv * indent), ' '); }
  };
  switch (t_) {
    case Type::Null: out += "null"; break;
    case Type::Bool: out += b_ ? "true" : "false"; break;
    case Type::Number: {
      char buf[40];
      if (n_ == std::floor(n_) && std::fabs(n_) < 1e15) std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(n_));
      else std::snprintf(buf, sizeof buf, "%.10g", n_);
      out += buf;
      break;
    }
    case Type::String: Escape(out, s_); break;
    case Type::Array:
      if (vals_.empty()) { out += "[]"; break; }
      out += '[';
      for (size_t i = 0; i < vals_.size(); ++i) {
        nl(level + 1);
        vals_[i].dumpTo(out, indent, level + 1);
        if (i + 1 < vals_.size()) out += ',';
      }
      nl(level);
      out += ']';
      break;
    case Type::Object:
      if (keys_.empty()) { out += "{}"; break; }
      out += '{';
      for (size_t i = 0; i < keys_.size(); ++i) {
        nl(level + 1);
        Escape(out, keys_[i]);
        out += indent > 0 ? ": " : ":";
        vals_[i].dumpTo(out, indent, level + 1);
        if (i + 1 < keys_.size()) out += ',';
      }
      nl(level);
      out += '}';
      break;
  }
}

std::string Json::dump(int indent) const {
  std::string s;
  dumpTo(s, indent, 0);
  if (indent > 0) s += '\n';
  return s;
}

}  // namespace pcs
