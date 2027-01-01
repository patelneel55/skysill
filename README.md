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
| **Clocks** | A **desk timer** from 5 to 95 minutes, flown as a flight, and a **world clock** for home and the cities people are flying to. Click it, then turn, to find a good hour to call. |
| **Games** | **Land the plane**, with the knob as your height, and **Guess the tail**. |
| **Scenes** | Night sky, sunset clouds and a runway at dusk. Click to show the time. |

The timer keeps running while you do something else, and takes over the display when it's done. The design these follow is in [`docs/knob`](docs/knob).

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

Then open <http://localhost:8032>. The page shows the display with its knob and button, next to the phone page, starting with live flights. You can switch to sample flights to speed up time, delay, cancel or divert a flight, or go through first-time setup. Nothing is saved when you stop it.

| Command | What it does |
|---|---|
| `make test` | Runs the tests |
| `make png` | Saves a picture of each screen to `build/png` |
| `make gif` | Records the tour above again (needs `ffmpeg`) |
| `make maps` | Rebuilds the map and airport data (needs Node.js). Run `make zones` after it, for the time zones |

## Where the data comes from

| Data | Source |
|---|---|
| Live planes | [adsb.fi](https://adsb.fi), for personal, non-commercial use |
| Routes | [adsb.lol](https://adsb.lol), then [adsbdb](https://www.adsbdb.com) |
| Schedules, delays, gates and bags | [FlightAware AeroAPI](https://www.flightaware.com/commercial/aeroapi/), optional, with your own key |
| Drive times | [OSRM](https://project-osrm.org), using © OpenStreetMap contributors |
| Place search | [Nominatim](https://nominatim.org), using © OpenStreetMap contributors |
| Borders and airports | [Natural Earth](https://www.naturalearthdata.com), [OurAirports](https://ourairports.com/data/) and [mwgg/Airports](https://github.com/mwgg/Airports) |
| Airline logos | Google and Aviasales image addresses, which are not official services |

Skysill works without an account. The free route lists are sometimes wrong, so it checks a route against where the plane is and which way it's heading. A FlightAware key adds what only the airline knows: scheduled times, delays, cancellations, gates and baggage belts.

## What's left

- Build it for the ESP32-S3 and drive a real panel.
- Read the real knob and button. They work in the simulator, but nothing reads the hardware yet.
- Save flights and settings, which are currently lost on every restart.
- Test FlightAware with a real key. It is written from their documentation and tested against sample answers.
- Host `web/locate.html`, so "Use my location" can use the phone's GPS. Until then you search for your address.
- Get the arrival weather for real flights. Only the sample flights have it.

## Code layout

| Folder | What's in it |
|---|---|
| `lib/` | Everything meant for the device: flight logic, drawing, the menu and its modes, data sources, maps and the settings API. It doesn't depend on Arduino or the desktop. |
| `data/` | The phone page |
| `desktop/` | The simulator and the picture and GIF tools |
| `test/` | Tests, including pictures of the screens to compare against |
| `tools/` | Scripts that generate the map data, fonts and test pictures |
| `web/` | The small page that asks the phone for its location |

`simulator.html` is the original design mock-up. The tests hold most screens to it.

## License

[MIT](LICENSE). Some files keep their own terms: the Overpass font in `data/` is under the [SIL Open Font License](data/overpass-OFL.txt), and the libraries in `lib/third_party/` state theirs at the top of each file. The data services above have their own rules too.
