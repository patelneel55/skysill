// How the Waveshare ESP32-S3-RGB-Matrix board is wired, from its schematic.
#pragma once

namespace board {
// The plug for the panels.
constexpr int R1 = 4, G1 = 5, B1 = 6, R2 = 7, G2 = 15, B2 = 16;
constexpr int A = 18, B = 8, C = 3, D = 42, E = 9, LAT = 40, OE = 2, CLK = 41;

// The plug marked GPIO has 3.3 V, GND, IO45 and IO46. The chip looks at both of
// those while it starts: 45 sets the voltage of its memory, which is fixed in
// this module, so that is the one for a wire that is high at rest. 46 stays free.
constexpr int kFromKnob = 45;

// On the board itself: the motion sensor and the microphones.
constexpr int SDA_CHIPS = 47, SCL_CHIPS = 48;
constexpr int MIC_MCLK = 12, MIC_BCLK = 43, MIC_WS = 38, MIC_DATA = 39;
}  // namespace board
