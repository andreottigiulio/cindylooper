#pragma once
// Minimal JSON reader for project.json: no dependencies, no exceptions.
// Only what the importer needs: values, arrays, objects and typed accessors.

#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace json {

struct Value {
  enum class Type { Null, Bool, Number, String, Array, Object };

  Type type = Type::Null;
  bool boolean = false;
  double number = 0.0;
  std::string text;
  std::vector<Value> items;
  std::vector<std::pair<std::string, Value>> members;

  bool IsNull() const { return type == Type::Null; }

  std::string Str(const char* fallback = "") const {
    return type == Type::String ? text : fallback;
  }
  double Num(double fallback = 0.0) const {
    return type == Type::Number ? number : fallback;
  }
  bool Bool(bool fallback = false) const {
    return type == Type::Bool ? boolean : fallback;
  }

  // Returns the member with this key, or nullptr when absent/not an object.
  const Value* Find(const char* key) const {
    if (type != Type::Object) return nullptr;
    for (const auto& m : members)
      if (m.first == key) return &m.second;
    return nullptr;
  }
};

class Parser {
 public:
  Parser(const char* begin, const char* end) : p_(begin), end_(end) {}

  bool ParseDocument(Value& out) {
    SkipWs();
    if (!ParseValue(out, 0)) return false;
    SkipWs();
    return p_ == end_;
  }

 private:
  static constexpr int kMaxDepth = 32;

  const char* p_;
  const char* end_;

  void SkipWs() {
    while (p_ < end_ &&
           (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r'))
      ++p_;
  }

  bool Consume(char c) {
    if (p_ < end_ && *p_ == c) { ++p_; return true; }
    return false;
  }

  bool Literal(const char* lit) {
    const size_t n = std::strlen(lit);
    if (static_cast<size_t>(end_ - p_) < n || std::memcmp(p_, lit, n) != 0)
      return false;
    p_ += n;
    return true;
  }

  bool ParseValue(Value& v, int depth) {
    if (depth > kMaxDepth) return false;
    SkipWs();
    if (p_ >= end_) return false;
    switch (*p_) {
      case '{': return ParseObject(v, depth + 1);
      case '[': return ParseArray(v, depth + 1);
      case '"':
        v.type = Value::Type::String;
        return ParseString(v.text);
      case 't':
        if (!Literal("true")) return false;
        v.type = Value::Type::Bool;
        v.boolean = true;
        return true;
      case 'f':
        if (!Literal("false")) return false;
        v.type = Value::Type::Bool;
        v.boolean = false;
        return true;
      case 'n':
        if (!Literal("null")) return false;
        v.type = Value::Type::Null;
        return true;
      default:
        return ParseNumber(v);
    }
  }

  bool ParseObject(Value& v, int depth) {
    if (!Consume('{')) return false;
    v.type = Value::Type::Object;
    SkipWs();
    if (Consume('}')) return true;
    for (;;) {
      SkipWs();
      std::string key;
      if (!ParseString(key)) return false;
      SkipWs();
      if (!Consume(':')) return false;
      Value item;
      if (!ParseValue(item, depth)) return false;
      v.members.emplace_back(std::move(key), std::move(item));
      SkipWs();
      if (Consume(',')) continue;
      return Consume('}');
    }
  }

  bool ParseArray(Value& v, int depth) {
    if (!Consume('[')) return false;
    v.type = Value::Type::Array;
    SkipWs();
    if (Consume(']')) return true;
    for (;;) {
      Value item;
      if (!ParseValue(item, depth)) return false;
      v.items.push_back(std::move(item));
      SkipWs();
      if (Consume(',')) continue;
      return Consume(']');
    }
  }

  bool ParseString(std::string& out) {
    out.clear();
    if (!Consume('"')) return false;
    while (p_ < end_) {
      const unsigned char c = static_cast<unsigned char>(*p_++);
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
      if (p_ >= end_) return false;
      const char e = *p_++;
      switch (e) {
        case '"':  out.push_back('"');  break;
        case '\\': out.push_back('\\'); break;
        case '/':  out.push_back('/');  break;
        case 'b':  out.push_back('\b'); break;
        case 'f':  out.push_back('\f'); break;
        case 'n':  out.push_back('\n'); break;
        case 'r':  out.push_back('\r'); break;
        case 't':  out.push_back('\t'); break;
        case 'u': {
          unsigned cp = 0;
          if (!Hex4(cp)) return false;
          if (cp >= 0xD800 && cp <= 0xDBFF) {   // surrogate pair
            unsigned lo = 0;
            if (!Consume('\\') || !Consume('u')) return false;
            if (!Hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
            cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
          }
          AppendUtf8(out, cp);
          break;
        }
        default:
          return false;
      }
    }
    return false;
  }

  bool Hex4(unsigned& cp) {
    if (end_ - p_ < 4) return false;
    cp = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = p_[i];
      cp <<= 4;
      if (c >= '0' && c <= '9')       cp |= static_cast<unsigned>(c - '0');
      else if (c >= 'a' && c <= 'f')  cp |= static_cast<unsigned>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F')  cp |= static_cast<unsigned>(c - 'A' + 10);
      else return false;
    }
    p_ += 4;
    return true;
  }

  static void AppendUtf8(std::string& out, unsigned cp) {
    if (cp <= 0x7F) {
      out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }

  bool ParseNumber(Value& v) {
    const char* start = p_;
    if (p_ < end_ && *p_ == '-') ++p_;
    while (p_ < end_ && *p_ >= '0' && *p_ <= '9') ++p_;
    if (p_ < end_ && *p_ == '.') {
      ++p_;
      while (p_ < end_ && *p_ >= '0' && *p_ <= '9') ++p_;
    }
    if (p_ < end_ && (*p_ == 'e' || *p_ == 'E')) {
      ++p_;
      if (p_ < end_ && (*p_ == '+' || *p_ == '-')) ++p_;
      while (p_ < end_ && *p_ >= '0' && *p_ <= '9') ++p_;
    }
    if (p_ == start) return false;

    const std::string token(start, static_cast<size_t>(p_ - start));
    char* stop = nullptr;
    const double d = std::strtod(token.c_str(), &stop);
    if (!stop || *stop != '\0') return false;
    v.type = Value::Type::Number;
    v.number = d;
    return true;
  }
};

inline bool Parse(const std::string& src, Value& out) {
  out = Value{};
  Parser p(src.data(), src.data() + src.size());
  return p.ParseDocument(out);
}

}  // namespace json
