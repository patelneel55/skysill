// Reads what a browser sends: "person=Leah&flight=UA%202834".
#pragma once
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>

inline std::string urlDecoded(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '+') out += ' ';
    else if (s[i] == '%' && i + 2 < s.size()) out += static_cast<char>(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)), i += 2;
    else out += s[i];
  }
  return out;
}
inline void readForm(const std::string& text, std::map<std::string, std::string>& out) {
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('&', at), text.size());
    const std::string pair = text.substr(at, end - at);
    if (const size_t eq = pair.find('='); eq != std::string::npos) out[urlDecoded(pair.substr(0, eq))] = urlDecoded(pair.substr(eq + 1));
    at = end + 1;
  }
}
