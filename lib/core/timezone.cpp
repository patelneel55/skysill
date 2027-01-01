#include "timezone.h"

#include <cctype>
#include <cstdlib>

#include "dates.h"

namespace {
void skipName(const char*& p) {
  if (*p == '<') {
    while (*p && *p != '>') p++;
    if (*p) p++;
  } else {
    while (std::isalpha(static_cast<unsigned char>(*p))) p++;
  }
}

// "5", "-3:30" or "+1:00:00", in seconds
int readClock(const char*& p) {
  const int sign = *p == '-' ? -1 : 1;
  if (*p == '-' || *p == '+') p++;
  int total = 0;
  for (int unit = 3600; unit; unit /= 60) {
    char* end;
    total += static_cast<int>(std::strtol(p, &end, 10)) * unit;
    p = end;
    if (*p != ':') break;
    p++;
  }
  return sign * total;
}

int number(const char*& p) {
  char* end;
  const int n = static_cast<int>(std::strtol(p, &end, 10));
  p = end;
  return n;
}

bool leap(int y) { return (y % 4 == 0 && y % 100) || y % 400 == 0; }

// When a change happens in year `y`, on the clock that is in use until then.
int64_t readChange(const char*& p, int y) {
  if (*p == ',') p++;
  int64_t day;
  if (*p == 'M') {  // month.week.weekday, where week 5 is the last one
    p++;
    const int m = number(p);
    if (*p == '.') p++;
    const int week = number(p);
    if (*p == '.') p++;
    const int weekday = number(p);
    const int64_t first = daysSince1970(y, m, 1), next = m == 12 ? daysSince1970(y + 1, 1, 1) : daysSince1970(y, m + 1, 1);
    day = first + (weekday - (first + 4) % 7 + 7) % 7 + (week - 1) * 7;
    while (day >= next) day -= 7;
  } else if (*p == 'J') {  // 1 to 365, never counting 29 February
    p++;
    const int n = number(p);
    day = daysSince1970(y, 1, 1) + n - 1 + (leap(y) && n > 59);
  } else {
    day = daysSince1970(y, 1, 1) + number(p);
  }
  int at = 2 * 3600;
  if (*p == '/') at = readClock(++p);
  return day * 86400 + at;
}
}  // namespace

int utcOffset(const char* rule, int64_t utc) {
  const char* p = rule;
  if (!p || !*p) return 0;
  skipName(p);
  const int usual = -readClock(p);  // the rule counts westward
  if (!*p) return usual;
  skipName(p);
  int summer = usual + 3600;
  if (*p && *p != ',') summer = -readClock(p);
  if (*p != ',') return usual;
  int y = 1970;
  if (std::sscanf(writeTime(utc + usual).c_str(), "%d", &y) != 1) return usual;
  const int64_t start = readChange(p, y) - usual, end = readChange(p, y) - summer;
  const bool on = start < end ? utc >= start && utc < end : utc >= start || utc < end;
  return on ? summer : usual;
}
