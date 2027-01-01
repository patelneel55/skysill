// A tiny plane to look after. Turn to choose, click to do it. It gets grumpy
// when it is forgotten, but it never dies.
#pragma once
#include <array>

#include "mode.h"

enum class Care { Fuel, Wash, Fly, Nap };
constexpr int kCares = 4;

struct PetStage {
  const char* name;
  int growth;  // what it takes to get there, at up to three a day
};
constexpr PetStage kPetStages[] = {{"PAPER PLANE", 0}, {"LITTLE PROP", 6}, {"BABY JET", 20}, {"JUMBO", 45}};
constexpr int kPetStageCount = 4;

struct PetMood {
  bool asleep = false, still = false, sad = false, dirty = false;
};
void drawPet(Canvas&, float x, float y, int stage, const PetMood&, float t);

struct PetView {
  std::array<float, kCares> level{};  // 0 to 1
  int stage = 0, choice = 0;
  int doing = -1;       // what is being done for it, or -1
  float doingFor = 0;   // seconds
  float hop = 0, grew = 0;  // seconds left of each
  bool napping = false;
};
void drawPetRoom(Canvas&, const PetView&, float t);

class PetMode : public Mode {
 public:
  void open(int, const ModeContext&) override { t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void knock(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void background(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext& in) const override { drawPetRoom(c, view(in.now), t_); }
  PetView view(Utc now) const;
  std::string saved() const override;
  void restore(const std::string&) override;

 private:
  float level(int care, Utc now) const;
  void settle(Utc now);  // makes now the time that `level_` is for
  void grow(const ModeContext&, bool needed);
  void wake(const ModeContext&);

  // As they were at `at_`. What is left now follows from that, so this only
  // changes, and is only saved, when somebody does something.
  std::array<float, kCares> level_ = {.5f, .45f, .6f, .7f};
  Utc at_ = 0;  // 0 until the time is known
  int growth_ = 0, grownToday_ = 0;
  int64_t day_ = 0;  // that `grownToday_` is for
  int choice_ = 0, doing_ = -1;
  double doingFor_ = 0, napFor_ = -1, hop_ = 0, grew_ = 0;
  Ticker t_;
};
