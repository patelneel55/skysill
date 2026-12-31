#pragma once
#include <iostream>

inline int failures = 0;
#define CHECK(cond) \
  do { if (!(cond)) { failures++; std::cerr << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; } } while (0)
#define CHECK_EQ(a, b) \
  do { const auto a_ = (a); const auto b_ = (b); \
    if (!(a_ == b_)) { failures++; std::cerr << __FILE__ << ":" << __LINE__ << ": " #a " is " << a_ << ", expected " << b_ << "\n"; } } while (0)
