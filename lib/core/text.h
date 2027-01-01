// Small helpers for text that came from a person or the web.
#pragma once
#include <algorithm>
#include <string>

inline std::string upper(std::string s) {
  for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
  return s;
}

inline std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(' ') - a + 1);
}

// The display's font only has plain ASCII.
inline bool showable(const std::string& s) {
  return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= 32 && c < 127; });
}

// The panel's letters have only the straight apostrophe.
inline std::string plain(std::string s) {
  for (size_t at; (at = s.find("\u2019")) != std::string::npos;) s.replace(at, 3, "'");
  return s;
}
