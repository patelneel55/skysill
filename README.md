# Skysill

A small LED display for the windowsill that follows the flights your family and friends are on. When nobody is flying, it shows the planes passing over your home.

![Skysill going through its screens: one flight, its map, the aircraft, altitude and speed, a pickup countdown, three people at once, and planes overhead](docs/tour.gif)

*Every screen in turn, six seconds each, played at 60 times normal speed. This is the real drawing code with made-up flights.*

It is designed for a 128 × 32 LED panel driven by an ESP32-S3. There is no app to install and no server to run: the display serves its own settings page to phones on your Wi-Fi, and gets flight data straight from public services.

> **Status:** the software runs today in a simulator on a computer. It has not been built for the ESP32 yet. See [what's left](#whats-left).

## What it shows

| Screen | What's on it |
|---|---|
| **Flight** | Who is flying, the route, how far along they are, and the time left |
| **Map** | The route over state and country borders, with the name of the one below the plane |
| **Aircraft** | The type, registration and callsign, with a drawing that matches the kind of plane |
| **Flight deck** | Altitude, speed and the shape of the climb and descent |
| **Pickup** | A countdown to landing and when to leave for the airport |
| **Everyone** | Up to three people per screen, one line each |
| **Overhead** | A radar of the planes near you, one at a time, with route, altitude and distance |

If a flight is cancelled or diverted, an alert takes over the display until you press the button. This needs a FlightAware key.

The Aircraft screen has six drawings: narrow-body (in three lengths), wide-body, turboprop, rear-engine jet, 747 and A380.

## How it behaves

- **Following a flight** starts an hour before departure and ends 45 minutes after landing.
- **One person flying:** the display goes through all of their screens.
- **Several people flying:** it shows Everyone, then each person's Flight screen plus one more. That extra screen changes each time around.
- **Nobody flying:** it shows Overhead.
- **Pickup** appears late in the flight, and only for people you've said you are collecting. Drive times come from road routes and don't include traffic, so you can add minutes to spare.
- **Lost signal:** when no receiver can hear a plane, the display keeps counting down and estimates its altitude and speed.

## The knob and the button

There is one knob, which also clicks, and one button.

| Action | What it does |
|---|---|
| **Turn the knob** | Moves through the screens, and stays on the one you choose |
| **Click the knob** | Lets the display change by itself again |
| **Hold the knob and turn it** | Changes the brightness, on any screen |
| **Press the button** | Opens the menu, goes back a level, then closes it |
| **Hold the button** | Goes straight back to live flights |

| Menu | What's in it |
|---|---|
| **Flights** | Live flights, and **Follow a plane**: turn through the planes on the radar and hold the knob on one. It then joins your screens until it lands. |
| **Clocks** | A **desk timer** from 5 to 95 minutes, flown as a flight. A **world clock** for home and the cities people are flying to: click it, then turn, to find a good hour to call. A **countdown** to New Year and to dates you add: hold the knob to add one, and click one to remove it. A **sunrise alarm** that fills the display with dawn over half an hour. |
| **Games** | **Land the plane**, with the knob as your height. **Guess the tail** and **Guess the route**. **Air traffic control**: clear planes to land without letting two meet or one run dry. A **reaction test** for up to four people. |
| **Scenes** | Night sky, sunset clouds, a runway at dusk, northern lights, a city at night and a rainy window. Click to show the time. **Window seat** is the view past the wing, with your real weather, sunrise and sunset: turn to look up to a day ahead or back. **Fireworks** go up when you click. |

The timer and the alarm keep going while you do something else, and take over the display when it's time. When the alarm is up, the button snoozes it for nine minutes and a click stops it. It makes no sound.

**It remembers.** After a power cut, Skysill carries on where it was: your flights, including ones already in the air, your settings and location, the FlightAware key, alarms, countdowns, and the clock or scene that was on. A timer that was running, a game in progress and a plane picked from the radar are not kept.

The design these follow is in [`docs/knob`](docs/knob).

## Settings on your phone

![The phone page: the list of flights, one flight in detail, a diverted flight, and dark mode](docs/phone-flights.png)

The page will be at `skysill.local` on your home Wi-Fi. [See every page](docs/phone-screens.png).

- **First-time setup:** scan the QR code on the display, choose your Wi-Fi, and set your location.
- **Add a flight:** enter the flight number, who's on it and the day.
- **Choose the screens:** turn each one on or off, with a preview of how it looks right now.
- **Adjust the display:** brightness, night dimming, time on each screen (30 seconds unless you change it), how far to look for planes, and time on each plane.

## Try the simulator

You need a C++17 compiler, `make` and `curl`. It has been run on macOS so far.

```sh
make sim
```

Then open <http://localhost:8032>. The page shows the display with its knob and button, next to the phone page, starting with live flights. You can switch to sample flights to speed up time, delay, cancel or divert a flight, or go through first-time setup. What the display remembers with live flights is kept in `build/saved`, which can include your location and FlightAware key. Git ignores that folder. Delete it to start afresh. Sample flights and first-time setup save nothing.

| Command | What it does |
|---|---|
| `make test` | Runs the tests |
| `make approve` | Accepts how the drawings in `test/pictures` look now, after a change you meant |
| `make png` | Saves a picture of each screen to `build/png` |
| `make gif` | Records the tour above again (needs `ffmpeg`) |
| `make maps` | Rebuilds the map and airport data (needs Node.js) |

## Where the data comes from

| Data | Source |
|---|---|
| Live planes | [adsb.fi](https://adsb.fi), for personal, non-commercial use |
| Routes | [adsb.lol](https://adsb.lol), then [adsbdb](https://www.adsbdb.com) |
| Schedules, delays, gates and bags | [FlightAware AeroAPI](https://www.flightaware.com/commercial/aeroapi/), optional, with your own key |
| Drive times | [OSRM](https://project-osrm.org), using © OpenStreetMap contributors |
| Weather for Window seat | [Open-Meteo](https://open-meteo.com) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), for non-commercial use |
| Place search | [Nominatim](https://nominatim.org), using © OpenStreetMap contributors |
| Borders and airports | [Natural Earth](https://www.naturalearthdata.com), [OurAirports](https://ourairports.com/data/) and [mwgg/Airports](https://github.com/mwgg/Airports) |
| Airline logos | Google and Aviasales image addresses, which are not official services |

Skysill works without an account. The free route lists are sometimes wrong, so it checks a route against where the plane is and which way it's heading. A FlightAware key adds what only the airline knows: scheduled times, delays, cancellations, gates and baggage belts.

## What's left

- Build it for the ESP32-S3 and drive a real panel. Log how long each screen takes to draw, and make the maps of real flights outside the drawing loop: one can take a few tenths of a second. Everything in `App` belongs to one thread, so the web server has to hand its requests to the drawing loop, along with their `Host` and `Origin` headers.
- Read the real knob and button. They work in the simulator, but nothing reads the hardware yet.
- Give the device its own [`Storage`](lib/core/storage.h), on top of the ESP32's NVS. Names stay within its 15 characters and records within its 4,000 bytes. At the start, call `startSetup` if `needsSetup()`, and consider flash encryption, since the FlightAware key is among what is saved.
- Test FlightAware with a real key. It is written from their documentation and tested against sample answers.
- Host `web/locate.html`, so "Use my location" can use the phone's GPS. Until then you search for your address.
- Get the arrival weather for real flights. Only the sample flights have it.

## What it remembers

Everything that must survive a power cut, apart from what belongs to one mode, is in `State` ([`state.h`](lib/app/state.h)). `App` works the rest out from that, the time and the web. To remember something new, add a field there and to the matching list in [`state.cpp`](lib/app/state.cpp), which both writes and reads. Saves from before the field existed still load. A mode keeps its own things with `saved()` and `restore()`.

[`Keeper`](lib/core/keeper.h) does the writing: every two seconds at most, and only the records that changed. Each flight is a record of its own, and damage to one record loses only that one. [`test_saving.cpp`](test/test_saving.cpp) pulls the plug in the middle of things.

## Adding a flight screen or a setting

A flight screen is a value in `Screen` ([`settings.h`](lib/core/settings.h)), a line in `kScreens` and in `drawScreen` ([`screens.cpp`](lib/render/screens.cpp)), its drawing, and when to show it ([`playlist.cpp`](lib/core/playlist.cpp)). The phone page lists it, with its preview and its switch, and the simulator names it, without being told.

A setting that is a number is a field and a line in `kNumberSettings`, both in `settings.h`, and a control on the phone page.

Colors, small pictures and shapes that more than one drawing uses are in [`art.h`](lib/render/art.h). To hold a new drawing to how it looks today, add a line to `cases()` in [`test_pictures.cpp`](test/test_pictures.cpp) and run `make approve`.

## Adding to the menu

Each thing in the menu is a class with a file of its own, in `lib/modes/` under `flights`, `clocks`, `games` or `scenes`. It says what turning, clicking and holding do, how it changes over time, and how it is drawn. To add one, write its file and give it a line in [`registry.cpp`](lib/modes/registry.cpp). [`mode.h`](lib/modes/mode.h) has everything it can use: the time, the planes overhead, the sun and weather, and saving.

The rules of a game are kept apart from its drawing, so either can change alone. What it asks and how hard it is are tables and settings near the top: airlines in `games/tails.cpp`, routes in `games/routes.cpp`, and `TowerRules` in `games/tower.h`. The guessing games share [`quiz.h`](lib/modes/games/quiz.h), so another one needs only its questions and a picture.

## Code layout

| Folder | What's in it |
|---|---|
| `lib/` | Everything meant for the device. It doesn't depend on Arduino or the desktop. |
| `lib/core/` | Flights, settings, the knob, time, and the interfaces that a device fills in: `FlightSource`, `HttpClient` and `Storage` |
| `lib/maps/` | Airports, time zones and the route maps |
| `lib/render/` | The drawing kit and the flight screens |
| `lib/sources/` | The web services: flights, drive times, weather and logos |
| `lib/modes/` | The menu and everything in it |
| `lib/app/` | The whole device, and the web API. It may use all of the above, and none of them use it |
| `data/` | The phone page |
| `desktop/` | The simulator and the picture and GIF tools |
| `test/` | Tests, including pictures of the screens to compare against |
| `tools/` | Scripts that generate the map data, fonts and test pictures |
| `web/` | The small page that asks the phone for its location |

`simulator.html` is the original design mock-up. The tests hold most screens to it.

## License

[MIT](LICENSE). Some files keep their own terms: the Overpass font in `data/` is under the [SIL Open Font License](data/overpass-OFL.txt), and the libraries in `lib/third_party/` state theirs at the top of each file. The data services above have their own rules too.
