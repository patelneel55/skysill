// A map drawn for one route. lib/maps makes them; test/ also has the simulator's.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct MapPoint { double x, y; };  // display pixels
struct MapSpan {                   // what is flown over from this progress on
  double from;
  std::string name;
  bool land = true;
};

struct RouteMap {
  std::array<uint8_t, 512> outline{};  // 128 x 32, one bit per pixel, most significant bit first
  std::vector<MapPoint> path;          // evenly spaced along the route, two or more
  std::vector<MapSpan> spans;          // one or more, the first from 0

  bool border(int x, int y) const { return outline[(y * 128 + x) >> 3] >> (7 - (x & 7)) & 1; }

  MapPoint at(double progress) const {
    double i = progress * (path.size() - 1);
    if (i > path.size() - 1.001) i = path.size() - 1.001;
    const size_t k = static_cast<size_t>(i);
    const double f = i - k;
    return {path[k].x * (1 - f) + path[k + 1].x * f, path[k].y * (1 - f) + path[k + 1].y * f};
  }

  size_t spanAt(double progress) const {
    size_t i = 0;
    while (i + 1 < spans.size() && progress >= spans[i + 1].from) i++;
    return i;
  }
};
