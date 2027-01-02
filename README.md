# Skysill

A small LED display for the windowsill that follows the flights your family and friends are on. When nobody is flying, it shows the planes passing over your home.

![Skysill going through its screens: one flight, its map, the aircraft, altitude and speed, the view from the cockpit, the plane's day, a pickup countdown, three people at once, and planes overhead](docs/tour.gif)

*Every screen in turn, six seconds each, played at 60 times normal speed. This is the real drawing code with made-up flights.*

It is designed for a 128 × 32 LED panel driven by an ESP32-S3. There is no app to install and no server to run: the display serves its own settings page to phones on your Wi-Fi, and gets flight data straight from public services.

> **Status:** the software runs in a simulator on a computer, and it compiles for the ESP32. It has not been on a real display yet. See [what's left](#whats-left).

## What it shows

| Screen | What's on it |
|---|---|
| **Flight** | Who is flying, the route, how far along they are, and the time left |
| **Map** | The route over state and country borders, with the name of the one below the plane |
| **Aircraft** | The type, registration and callsign, with a drawing that matches the kind of plane |
| **Flight deck** | Altitude, speed and the shape of the climb and descent |
| **Cockpit view** | The pilots' instruments, moving as the plane turns, climbs and descends |
| **This plane's day** | Everywhere the same plane has been today and goes next. This needs a FlightAware key. |
| **Pickup** | A countdown to landing and when to leave for the airport |
| **Everyone** | Up to three people per screen, one line each |
| **Overhead** | A radar of the planes near you, one at a time, with route, altitude and distance, and what it's called on the radio |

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
| **Flights** | Live flights, and **Follow a plane**: turn through the planes on the radar and hold the knob on one. It joins your flights, like one you add on your phone, until 45 minutes after it lands. To stop sooner, hold the knob on one of its screens. **Hall of fame** has eight famous aircraft and what they're known for. |
| **Clocks** | A **desk timer** from 5 to 95 minutes, flown as a flight. A **world clock** for home and the cities people are flying to: click it, then turn, to find a good hour to call. A **countdown** to New Year and to dates you add: hold the knob to add one, and click one to remove it. A **sunrise alarm** that fills the display with dawn over half an hour. |
| **Games** | **Land the plane**, with the knob as your height. **Guess the tail** and **Guess the route**. **Air traffic control**: clear planes to land without letting two meet or one run dry. A **reaction test** for up to four people. |
| **Scenes** | Night sky, sunset clouds, a runway at dusk, northern lights, a city at night and a rainy window. Click to show the time. **Window seat** is the view past the wing, with your real weather, sunrise and sunset: turn to look up to a day ahead or back. **Fireworks** go up when you click. |
| **Sky** | For where you live, tonight: the **Moon**, turn for the nights ahead. The **planets** you can see without a telescope, and the **constellations**, each with when and where to look. The **space station**'s next passes: turn to see the ones after, and click to watch one early. |
| **Play** | A **desk pet**, a small plane that wants fuel, a wash, a flight and a nap. It grows over the days and never gets hurt or leaves. A **sketchpad**: turn to draw, click to change direction, hold for colors, lifting the pen and erasing, or shake the display to erase. **Music** moves with what the microphones hear: turn for another style, click for other colors. |

Knocking on the desk wakes the pet. The microphones are on only while Music is on the display. What they hear becomes bars right away, and is never recorded, saved or sent.

The timer and the alarm keep going while you do something else, and take over the display when it's time. When the alarm is up, the button snoozes it for nine minutes and a click stops it. It makes no sound.

**It remembers.** After a power cut, Skysill carries on where it was: your flights, including ones already in the air, your settings and location, the FlightAware key, alarms, countdowns, the pet, your sketch, and the clock or scene that was on. A timer that was running and a game in progress are not kept.

The design these follow is in [`docs/knob`](docs/knob).

## Settings on your phone

![The phone page: the list of flights, one flight in detail, a diverted flight, and dark mode](docs/phone-flights.png)

The page is at `skysill.local` on your home Wi-Fi. [See every page](docs/phone-screens.png).

- **First-time setup:** scan the QR code on the display, choose your Wi-Fi, and set your location.
- **Add a flight:** enter the flight number, who's on it and the day.
- **Choose the screens:** turn each one on or off, with a preview of how it looks right now.
- **Adjust the display:** brightness, night dimming, time on each screen (30 seconds unless you change it), how far to look for planes, and time on each plane.

## Try the simulator

You need a C++17 compiler, `make` and `curl`. It has been run on macOS so far.

```sh
make sim
```

Then open <http://localhost:8032>. The page shows the display with its knob and button, next to the phone page, starting with live flights. You can switch to sample flights to speed up time, delay, cancel or divert a flight, or go through first-time setup. Two buttons stand in for knocking on the desk and shaking the display, and Music can use the computer's microphone if you let it. What the display remembers with live flights is kept in `build/saved`, which can include your location and FlightAware key. Git ignores that folder. Delete it to start afresh. Sample flights and first-time setup save nothing.

| Command | What it does |
|---|---|
| `make test` | Runs the tests |
| `make approve` | Accepts how the drawings in `test/pictures` look now, after a change you meant |
| `make png` | Saves a picture of each screen to `build/png` |
| `make gif` | Records the tour above again (needs `ffmpeg`) |
| `make maps` | Rebuilds the map and airport data (needs Node.js) |

## Put it on the display

It takes two programs: one for the display, and a small one for the board that reads the knob. The display's own board has only two spare pins, and the knob and button need four.

### Parts

- [Waveshare ESP32-S3-RGB-Matrix](https://github.com/waveshareteam/ESP32-S3-RGB-Matrix), the board behind the panels
- Two 64 × 32 LED panels with a HUB75 plug, 2.5 mm between LEDs
- Seeed XIAO RP2040, the board that reads the knob
- A rotary encoder with a push switch (the knob), and a push button
- A 5 V, 3 A USB-C power supply. White on every LED would take about 5 A, so the program dims a very bright picture to stay within 3.

### Wiring

| XIAO RP2040 | Goes to |
|---|---|
| D0 | Knob, contact A |
| D1 | Knob, contact B |
| D2 | Knob, push switch |
| D3 | Button |
| GND | The knob's middle contact (C), and the other side of both switches |
| D6 | IO45, on the plug marked GPIO on the display's board |
| 3V3 | 3V3, on the same plug |
| GND | GND, on the same plug |

Connect one panel to the board, and the second to the first. Both take their power from the board's two screw terminals.

Two things to avoid:

- **Don't plug in the XIAO's own USB while it is wired to the display.** Put its program on first, or take its 3V3 wire off.
- **Don't run the panels from a computer's USB port.** They can take more than it gives. Plug the power supply into the board's power-only USB-C socket first, then the computer into the other one. They can both be in.

### The programs

You need Python 3.10 or later. The first build downloads several GB of compilers.

```sh
python3 -m venv .pio/tools
.pio/tools/bin/pip install pioarduino
.pio/tools/bin/pio run
```

1. **The knob.** Hold the B button on the XIAO while you plug it into the computer. It shows up as a drive. Copy `.pio/build/knob/firmware.uf2` onto it, and it restarts by itself.
2. **The display.** Plug the computer into the board's USB-C socket for data, and run `.pio/tools/bin/pio run -e display -t upload`. If it finds no board, hold BOOT, press and release RESET, let go of BOOT, and run it again.

After that, the display shows a QR code for setting it up from a phone.

**To move it to another Wi-Fi**, hold the knob and the button in together for 5 seconds. Nothing is forgotten. **To start over**, keep holding for 15 seconds. That erases everything.

### What to check first

`.pio/tools/bin/pio device monitor` shows what the display reports once a minute: how many frames it drew, how long the slowest took, and how much memory is left.

| Look at | If it's wrong |
|---|---|
| The picture goes left to right over both panels | Swap the two panels |
| Colors are right, with no faint copies or a shifted column | Change `driver` or `clkphase` in [`panel.cpp`](firmware/display/panel.cpp) |
| It doesn't flicker, also on a phone's camera | Raise `min_refresh_rate` in the same file |
| One click of the knob is one step | Change `kHalfRounds` in [`firmware/knob/main.cpp`](firmware/knob/main.cpp) |
| Turning clockwise goes forward | Swap the wires on D0 and D1 |
| Bright scenes don't restart it | Lower `kLedAmps` in [`power.h`](lib/render/power.h) |
| Knocking on the desk wakes the pet, and footsteps don't | Change `kKnock` in [`motion.h`](lib/core/motion.h) |
| Shaking it clears a sketch | Lower `kShake` in the same file |
| Music moves with a song, and rests when it's quiet | Change `kQuietest` in [`sound.cpp`](lib/core/sound.cpp) |
| About 1,800 frames a minute, and the slowest under 100 ms | Note which screen was up |

## Where the data comes from

| Data | Source |
|---|---|
| Live planes | [adsb.fi](https://adsb.fi), for personal, non-commercial use |
| Routes | [adsb.lol](https://adsb.lol), then [adsbdb](https://www.adsbdb.com) |
| Schedules, delays, gates and bags | [FlightAware AeroAPI](https://www.flightaware.com/commercial/aeroapi/), optional, with your own key |
| Drive times | [OSRM](https://project-osrm.org), using © OpenStreetMap contributors |
| Weather for Window seat | [Open-Meteo](https://open-meteo.com) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), for non-commercial use |
| The space station's orbit, once a day | [CelesTrak](https://celestrak.org) |
| Names on the radio | The FAA's list of [contractions](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/), and [OpenFlights](https://openflights.org/data.php) |
| Place search | [Nominatim](https://nominatim.org), using © OpenStreetMap contributors |
| Borders and airports | [Natural Earth](https://www.naturalearthdata.com), [OurAirports](https://ourairports.com/data/) and [mwgg/Airports](https://github.com/mwgg/Airports) |
| Airline logos | Google and Aviasales image addresses, which are not official services |

Skysill works without an account. The free route lists are sometimes wrong, so it checks a route against where the plane is and which way it's heading. A FlightAware key adds what only the airline knows: scheduled times, delays, cancellations, gates and baggage belts.

The moon, planets and constellations need no service. Skysill works them out from the time and your location.

## What's left

- Try it on the real board, and go through [what to check first](#what-to-check-first). So far only the drawing and saving have run, on an emulated ESP32-S3. The panels, the knob, Wi-Fi, the microphones and the motion sensor have not.
- Make the maps of real flights outside the drawing loop, if the board shows that one holds up the picture for too long.
- Consider flash encryption. The FlightAware key and the Wi-Fi password are saved on the board as plain text.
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

Each thing in the menu is a class with a file of its own, in `lib/modes/` under `flights`, `clocks`, `games`, `scenes`, `sky` or `play`. It says what turning, clicking and holding do, how it changes over time, and how it is drawn. To add one, write its file and give it a line in [`registry.cpp`](lib/modes/registry.cpp). [`mode.h`](lib/modes/mode.h) has everything it can use: the time, the planes overhead, the sun and weather, where home is, the space station's orbit, sound, knocks and shakes, and saving.

The rules of a game are kept apart from its drawing, so either can change alone. What it asks and how hard it is are tables and settings near the top: airlines in `games/tails.cpp`, routes in `games/routes.cpp`, and `TowerRules` in `games/tower.h`. The guessing games share [`quiz.h`](lib/modes/games/quiz.h), so another one needs only its questions and a picture.

## Code layout

| Folder | What's in it |
|---|---|
| `lib/` | Everything meant for the device. It doesn't depend on Arduino or the desktop. |
| `lib/core/` | Flights, settings, the knob, time, the sky, sound, movement, and the interfaces that a device fills in: `FlightSource`, `HttpClient` and `Storage` |
| `lib/maps/` | Airports, time zones and the route maps |
| `lib/render/` | The drawing kit and the flight screens |
| `lib/sources/` | The web services: flights, drive times, weather, the space station and logos |
| `lib/modes/` | The menu and everything in it |
| `lib/app/` | The whole device, and the web API. It may use all of the above, and none of them use it |
| `firmware/display/` | What the simulator stands in for: the panels, Wi-Fi, the web server, flash memory, the microphones and the motion sensor |
| `firmware/knob/` | The program for the small board that reads the knob and button |
| `data/` | The phone page |
| `desktop/` | The simulator and the picture and GIF tools |
| `test/` | Tests, including pictures of the screens to compare against |
| `tools/` | Scripts that generate the map data, fonts and test pictures |
| `web/` | The small page that asks the phone for its location |

`simulator.html` is the original design mock-up. The tests hold most screens to it.

## License

[MIT](LICENSE). Some files keep their own terms: the Overpass font in `data/` is under the [SIL Open Font License](data/overpass-OFL.txt), and the libraries in `lib/third_party/` state theirs at the top of each file. The data services above have their own rules too.
