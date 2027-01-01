#include "registry.h"

#include "clocks/alarm.h"
#include "clocks/countdown.h"
#include "clocks/timer.h"
#include "clocks/world_clock.h"
#include "flights/fame.h"
#include "flights/follow.h"
#include "flights/live.h"
#include "games/landing.h"
#include "games/reaction.h"
#include "games/routes.h"
#include "games/tails.h"
#include "games/tower.h"
#include "menu.h"
#include "play/music.h"
#include "play/pet.h"
#include "play/sketch.h"
#include "scenes/fireworks.h"
#include "scenes/scenes.h"
#include "scenes/window_seat.h"
#include "sky/constellations.h"
#include "sky/moon.h"
#include "sky/planets.h"
#include "sky/station.h"

namespace {
template <class T>
std::unique_ptr<Mode> make() { return std::make_unique<T>(); }
}  // namespace

// Saved data goes by id, so keep the ids as they are.
const std::vector<MenuFolder>& menuFolders() {
  static const std::vector<MenuFolder> folders = {
      {"FLIGHTS", flightsIcon, {
          {"LIVE FLIGHTS", "live", make<LiveMode>},
          {"FOLLOW A PLANE", "follow", make<FollowMode>},
          {"HALL OF FAME", "fame", make<FameMode>}}},
      {"CLOCKS", clocksIcon, {
          {"DESK TIMER", "timer", make<TimerMode>},
          {"WORLD CLOCK", "world", make<WorldClockMode>},
          {"COUNTDOWN", "countdown", make<CountdownMode>},
          {"SUNRISE ALARM", "alarm", make<AlarmMode>}}},
      {"GAMES", gamesIcon, {
          {"LAND THE PLANE", "landing", make<LandingMode>},
          {"GUESS THE TAIL", "tails", make<TailsMode>},
          {"AIR CONTROL", "tower", make<TowerMode>},
          {"GUESS ROUTE", "routes", make<RoutesMode>},
          {"REACTION TEST", "reaction", make<ReactionMode>}}},
      {"SCENES", scenesIcon, {
          {"NIGHT SKY", "scenes", make<SceneMode>, kNightSky},
          {"SUNSET CLOUDS", "scenes", make<SceneMode>, kSunsetClouds},
          {"RUNWAY AT DUSK", "scenes", make<SceneMode>, kRunwayAtDusk},
          {"WINDOW SEAT", "window", make<WindowSeatMode>},
          {"FIREWORKS", "fireworks", make<FireworksMode>},
          {"AURORA", "scenes", make<SceneMode>, kAurora},
          {"CITY AT NIGHT", "scenes", make<SceneMode>, kCityAtNight},
          {"RAINY WINDOW", "scenes", make<SceneMode>, kRainyWindow}}},
      {"SKY", skyIcon, {
          {"MOON", "moon", make<MoonMode>},
          {"PLANETS", "planets", make<PlanetsMode>},
          {"CONSTELLATIONS", "constellations", make<ConstellationsMode>},
          {"SPACE STATION", "station", make<StationMode>}}},
      {"PLAY", playIcon, {
          {"DESK PET", "pet", make<PetMode>},
          {"SKETCHPAD", "sketch", make<SketchMode>},
          {"MUSIC", "music", make<MusicMode>}}}};
  return folders;
}
