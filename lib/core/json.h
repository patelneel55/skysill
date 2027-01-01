// Writes JSON a piece at a time, straight into one string. It sees to the
// commas and the quoting.
//
//   JsonWriter j;
//   j.object().field("name", name).array("legs");
//   for (int m : minutes) j.item(m);
//   j.end().end();
//   return j.text();
#pragma once
#include <cstdio>
#include <string>
#include <type_traits>

class JsonWriter {
 public:
  JsonWriter& object(const char* key = nullptr) { return open(key, '{', '}'); }
  JsonWriter& array(const char* key = nullptr) { return open(key, '[', ']'); }
  JsonWriter& end() {
    out_ += closers_.back();
    closers_.pop_back();
    comma_ = true;
    return *this;
  }

  template <class T>
  JsonWriter& field(const std::string& key, const T& value) { return name(key), add(value); }
  template <class T>
  JsonWriter& item(const T& value) { return separate(), add(value); }

  const std::string& text() const { return out_; }

 private:
  void separate() {
    if (comma_) out_ += ',';
    comma_ = true;
  }
  void name(const std::string& key) {
    separate();
    quote(key);
    out_ += ':';
  }
  JsonWriter& open(const char* key, char opener, char closer) {
    if (key) name(key);
    else separate();
    out_ += opener;
    closers_ += closer;
    comma_ = false;
    return *this;
  }
  void quote(const std::string& s) {
    out_ += '"';
    for (const char c : s) {
      if (c == '"' || c == '\\') out_ += '\\';
      out_ += static_cast<unsigned char>(c) < 32 ? ' ' : c;
    }
    out_ += '"';
  }
  template <class T>
  JsonWriter& add(const T& value) {
    if constexpr (std::is_same_v<T, bool>) out_ += value ? "true" : "false";
    else if constexpr (std::is_same_v<T, std::nullptr_t>) out_ += "null";
    else if constexpr (std::is_integral_v<T>) out_ += std::to_string(value);
    else if constexpr (std::is_floating_point_v<T>) {
      char number[32];
      std::snprintf(number, sizeof number, "%.6g", static_cast<double>(value));
      out_ += number;
    } else quote(value);
    return *this;
  }

  std::string out_, closers_;
  bool comma_ = false;
};
