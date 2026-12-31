# SCOPE: LED flight display

A long, low LED matrix that tracks the flights of people I care about, and shows planes overhead when nobody is flying. It runs entirely on an ESP32. There is no backend server.

Name: **Skysill**, at `skysill.local`. The name is in one place, `lib/app/app.h`.

Written 31 December 2026. Prices, API limits and terms below were looked up around that date, so check them again before relying on them.

## Status of decisions

**Decided**
- LED matrix, not LCD.
- 128 × 32 pixels. 256 × 64 was designed first and rejected as physically too large.
- No backend server. The ESP32 fetches data, stores settings and serves its own UI.
- Several people can be tracked at once.
- When nobody is flying, show overhead planes.
- Screens: Flight, Map, Aircraft, Flight deck, Pickup, Everyone, Overhead.
- Everything is set up from a phone on the home Wi-Fi. No shared calendar, and no adding flights from outside.
- Tracking starts 1 hour before departure.
- With several people, each gets their Flight screen plus one extra that changes every time around.
- Pickup appears only when someone is being picked up and there is a drive time, either set for that airport or worked out from the home location.
- Drive times come from OpenStreetMap routing, plus a "minutes to spare" setting because it knows nothing about traffic.
- Airline logos are fetched and turned into pixels automatically. There is nothing to set.
- Overhead goes through every plane in range, 10 seconds each. Range and time are settings.
- A FlightAware key is optional. Without one, flights are followed from live ADS-B once they are in the air.
- No scraping of FlightAware. Its terms allow the website only through a browser operated by a person.

**Proposed, still open**
- Panels: two P2.5 64 × 32 (320 × 80 mm total). Not ordered yet.
- Controller: Waveshare ESP32-S3-RGB-Matrix.
- Data: adsb.fi and FlightAware AeroAPI.

## Reference design

`simulator.html` is the visual source of truth. Open it in a browser. It draws every screen into a real 128 × 32 buffer, so its coordinates carry straight over to firmware.

- The 128 × 32 screens are `sFlight`, `sAll`, `sOver`, `sMap`, `sPlane`, `sDeck`, `sPick` and `sAuto`.
- Ignore the 256 × 64 versions unless the size decision changes.
- Neel's route, aircraft, registration and landing time come from UA2834 on 26 December 2026. All other values and people are samples.

## Hardware

| Part | Choice | Notes |
|---|---|---|
| Panels | 2 × P2.5 64 × 32 HUB75, chained | 1/16 scan, 5V, about 2.5A each at full load. Buy together so colors match |
| Controller | Waveshare ESP32-S3-RGB-Matrix | ESP32-S3, octal PSRAM, HUB75 connector |
| Power | 5V, 6A or more | Feed the panels directly, not through the controller's USB port |
| Front | Smoked acrylic or diffuser | Test samples before choosing |
| Case | To be designed | Must leave Wi-Fi antenna clear of metal |

**Before ordering**
- Mock up the size in cardboard: 12.6 × 3.1 in.
- Confirm the panel driver chip. FM6124, FM6126A/ICN2038S and DP3246 are supported by the usual library. Avoid any PWM or S-PWM chip.
- If P2 panels are used instead (256 × 64 mm total), confirm each one measures 128 × 64 mm.

## How it behaves

### Choosing what to show

| People currently active | Display |
|---|---|
| 0 | Overhead |
| 1 | That person's Flight, Map, Aircraft and Flight deck screens in turn. Pickup joins after 60% of the flight |
| 2 or more | Everyone, then for each person: Flight, and one of Map, Aircraft or Flight deck, taking turns. Pickup joins after 60% of that flight |

- Each screen stays up for 30 seconds by default, with a short wipe between them. The duration is a setting, from 5 to 60 seconds.
- Flight deck waits for takeoff, since it would only show zeros.
- A person is active from 1 hour before departure until 45 minutes after landing. Make both settings.
- Everyone shows 3 people per page. Add pages for more.
- A flight in its last 30 minutes should get more screen time than the others.

### Flight phases

`SCHEDULED → BOARDING → CLIMB → CRUISE → DESCENT → LANDED → DONE`, plus `DELAYED`, `CANCELLED` and `DIVERTED`.

Cancelled and diverted flights take over the display until the user dismisses them in the web UI.

### When something goes wrong

| Problem | Behavior |
|---|---|
| No Wi-Fi settings, or repeated failure to join | Start setup network and show its name |
| Data older than 15 minutes | Keep the last known data and dim the time text |
| No live position | Estimate position from times along the great-circle route |
| API key rejected or budget used up | Show a short notice and keep using free data |
| Unknown aircraft or airline | Show the raw code and a generic tail |

Never show an estimated value as live. Mark it in the web UI.

## Screens at 128 × 32

Coordinates are `x, y` from the top left. `y` is the top of the font cell, not the baseline. "Right" means right-aligned to x = 128.

**Fonts:** X11 misc-fixed `5x7`, `6x13` and `10x20`. The BDF files are in `hzeller/rpi-rgb-led-matrix/fonts`. U8g2 also ships versions of them; compare its output with the simulator.

**Colors**

| Use | Hex |
|---|---|
| Primary text | `#FFFFFF` |
| People, progress, warnings, late | `#FFB020` |
| On time, countdown | `#3EE07F` |
| Aircraft, places | `#6DB7FF` |
| Secondary text, remaining route | `#8A93A8` |

**Flight**
- Logo 24 × 24 at 0, 4
- Flight number `5x7` at 28, 0. Name `5x7` right, 0
- Origin `6x13` at 28, 8. Destination `6x13` right, 8
- Progress line x 52 to 102 at y 14, with a 7 × 5 plane
- Time left or status `5x7` at 28, 24
- Rotating detail `5x7` right, 24: aircraft type, early or late, state below. After landing: gate, bags
- On landing: green ripple from the end of the progress line

**Everyone**
- Rows 11 pixels apart, centered vertically
- Name at 0 (5 letters maximum), origin at 29, progress x 47 to 79, destination at 84, time left right. All `5x7`
- Time turns amber when late

**Overhead**
- Radar, radius 15, centered at 15, 15.5, with a rotating sweep. North is up
- Flight number `6x13` at 36, -2. Aircraft type `5x7` right, 1
- Route `5x7` at y 13, altitude at 36, 24, distance and direction right, 24
- Changes plane every 4 seconds, nearest first

**Map**
- State lines, current state filled dark blue, flown route amber, remaining route dotted
- State name `5x7` at 0, 0. Time left `5x7` right, 24. Both on black boxes

**Aircraft**
- Side view on the left, drifting clouds behind it
- Type at y 0, registration at y 12, callsign at y 24. All `5x7`, right
- Start with one silhouette each for narrow-body, wide-body, regional jet and turboprop

**Flight deck**
- Altitude `6x13` at 0, -2, with FT. Speed `6x13` ending at x 111, with MPH
- Altitude profile across the full width, y 16 to 31, filled up to the current point

**Pickup**
- "NAME LANDS IN" `5x7` at 0, 0
- Countdown `10x20` at 0, 5
- "LEAVE IN 25M" or a flashing "TIME TO LEAVE" `5x7` at 0, 25
- Gate, bags and temperature `5x7` right, at y 0, 12 and 25
- "Leave in" is landing time minus the user's drive-time setting

## Data

Confirm every endpoint, field and limit against current documentation before coding.

| Need | Source | Limits found |
|---|---|---|
| Planes overhead | adsb.fi open data: `/v3/lat/{lat}/lon/{lon}/dist/{nm}` (the v2 address is deprecated) | 1 request per second. Personal, non-commercial use only. Must credit and link adsb.fi. Up to 250 nautical miles |
| Live position, altitude and speed of a tracked flight | adsb.fi: `/v2/callsign/{callsign}` | Same. Little or no coverage over oceans |
| Schedule, status, gate, bags, registration, type | FlightAware AeroAPI: `/flights/{ident}` | Personal tier: $5 free a month, about $0.005 per result set, 10 result sets a minute |
| Route of a plane, without a key | adsb.lol route files: `vrs-standing-data.adsb.lol/routes/{first two letters}/{callsign}.json`, then adsbdb: `/v0/callsign/{callsign}` | Free, no key. adsb.lol's data is CC0. Often missing or out of date, so allow "unknown" |
| Airport time zones | mwgg/Airports, stored in flash | MIT |
| Airport weather | Open-Meteo (not yet researched) | Check terms |
| Drive time | OSRM public server, `/route/v1/driving` | Light use, name the app, credit OSRM and OpenStreetMap |
| Address search and place names | Nominatim, called by the phone | 1 request a second, no search-as-you-type, credit OpenStreetMap. [Usage policy](https://operations.osmfoundation.org/policies/nominatim/) |
| Airline logos | gstatic.com flight logos, pics.avs.io for a few | No key, but neither is an official API, so either may stop |

Alternatives checked: adsb.lol allows about 500 requests a day without a key. airplanes.live is reportedly no longer public.

**Rules**
- **Look up by flight number and date.** Numbers are reused: UA2834 was LGA to DEN on an A321neo in July 2026, and PHX to EWR on a 737 MAX 9 in December.
- **Convert codes.** People type `UA2834`, but aircraft broadcast `UAL2834`. Keep an IATA to ICAO airline table. Prefer the callsign or registration AeroAPI returns, since some callsigns don't match the flight number.
- **Save far-off flights and resolve them later.** AeroAPI may only return flights a day or two ahead.
- **Store times in UTC.** Show departure and arrival in each airport's local time.
- **Check free routes against the plane's position.** On 31 December 2026, adsbdb listed AAL2027 as DCA to LGA while adsb.fi had it on final approach to Chicago O'Hare. Both responses are in `test/fixtures/live/`. If the plane is nowhere near the route, show the route as unknown. That night, adsb.lol had a fitting route for 29 of 36 planes in the air, and adsbdb for 17. adsb.lol's `routeset` service answered with nothing, so it is not used.
- **Request one page of results** and filter JSON while parsing.
- **Without a key,** times are worked out from position and speed: takeoff from the distance flown, landing from the distance left. A flight run by a partner airline (UA5553 flown as SKW5553) is only found with a key, or by typing the partner's callsign.
- **After midnight,** "today" can mean last evening's flight or the next one with that number. When one is in the air, ask which.

**Polling**

| Situation | AeroAPI | adsb.fi |
|---|---|---|
| 24 to 3 hours before departure | Every 4 hours | None |
| Last 3 hours before departure | Every 20 minutes | None |
| In the air | Every 10 minutes | Every 30 seconds |
| Last 45 minutes | Every 5 minutes | Every 15 seconds |
| After landing | 3 times, for gate and bags | None |
| Nobody flying | None | Every 10 seconds, 5 to 50 miles around home (10 by default) |

A five-hour flight uses about 50 AeroAPI lookups. Enforce a monthly cap, 900 by default, which covers about 17 such trips. Back off on errors and `429` responses. The count is kept in memory for now; it has to move to flash, and show in the web UI, before this runs unattended.

## Web UI

Served by the ESP32 at `http://skysill.local`, designed for a phone. No app and no build step: plain HTML, CSS and JavaScript stored on the device.

**First-time setup**
1. The display shows a QR code for its own Wi-Fi network, `SKYSILL`, with a new 8-digit password each time. Scanning it joins the network and the setup page opens by itself.
2. The user picks their home Wi-Fi and enters its password. The display keeps the setup network up while it tries, so a wrong password can be reported on the same page.
3. The display joins, shows a second QR code for `http://skysill.local`, and closes the setup network.
4. The user sets the location, by GPS or by searching. Then they add a first flight.

Browsers refuse GPS to plain `http` pages, which is what the display can serve. `web/locate.html` is a small static page to host on https: it asks for GPS and passes the result back to the display in the address, without sending it to any server. Until it is hosted (`kLocateUrl`), the real device offers search only.

**Pages**
- **Flights:** list with route and progress. Each opens to a map, times, gate, pickup, pause and remove.
- **Screens:** brightness, night dimming, time per screen, and every screen with a switch and a preview below it. Overhead also has how far to look and the time on each plane.
- **Settings:** location and minutes to spare, optional FlightAware key, Wi-Fi.
- **System:** Wi-Fi, firmware version, update, restart, factory reset.

**Security**
- The API key and Wi-Fi password can be set but never read back.
- Verify TLS certificates on every outgoing call.
- Optional PIN for changes, since anyone on the home network can open the page.
- Never commit keys. Provide `secrets.example.h`.

## Firmware

**Suggested stack:** PlatformIO, Arduino framework, C++17, `ESP32-HUB75-MatrixPanel-DMA`, ArduinoJson with filters, LittleFS for logos and web files, NVS for settings.

**Structure**

```
/
├── SCOPE.md
├── simulator.html
├── platformio.ini
├── src/            entry point, Wi-Fi, web server, storage
├── lib/core/       models, phases, screen choice, polling budget
├── lib/render/     drawing into a 128 x 32 RGB buffer
├── lib/maps/       borders, airports and the map for each route
├── lib/app/        flights, settings, logos and the web API
├── lib/sources/    adsb.fi, AeroAPI, routes, airline codes
├── desktop/        simulator: `make sim`, then http://localhost:8032
├── data/           web UI, logos, map outlines
├── tools/          font, logo and map converters
└── test/           fixtures and desktop tests
```

**Requirements**
- `core` and `render` must not depend on Arduino, so they compile and run on a computer. A desktop build should write each screen to PNG.
- Networking and drawing run in separate tasks. A slow request must never freeze an animation.
- Double-buffer the display. Aim for 30 frames per second.
- Saved API responses in `test/` allow full development without a key or hardware.

**Map:** `lib/maps` draws a map for any route from outlines stored in flash (about 290 KB with airports, from Natural Earth and OurAirports, both public domain). `make maps` rebuilds them. States show on routes up to 5,000 km, country borders on longer ones, and only coastlines on the longest.

**Logos:** airline logos are trademarks. Fetch them at run time for personal use, never ship them, and fall back to generic colored tails. Hand-tune the common ones, because 24 pixels only suits simple shapes.

## Build order

1. **Renderer on the desktop.** All seven screens render to PNG from fixtures. *Done when they match the simulator.*
2. **Panel test.** Both panels show the Flight screen from fixtures. *Done when colors, orientation and chaining are right and it runs for an hour without flicker.*
3. **Wi-Fi and web UI.** Setup network, saved settings, add and delete flights. *Done when a new phone can set it up without instructions.*
4. **Overhead.** Live planes near home. *Done when it runs for 24 hours without a restart.*
5. **One tracked flight.** Lookup, phases, live position, call budget. *Done when it follows a real flight from boarding to landing.*
6. **Several people and automatic mode.** *Done when tests cover 0, 1, 2, 3 and 4 people, and a cancelled flight.*
7. **Polish.** Logos, takeoff and landing animations, night dimming, firmware updates.
8. **Case and diffuser.**

Steps 1 and 3 to 6 can start before the hardware arrives.

## Later

- Where the incoming plane is, as an early sign of a delay
- Aircraft age and first flight date, tailwind, runways
- Trains, packages, calendar and other non-flight screens
- A local ADS-B receiver as a source

## Out of scope

- A cloud backend, user accounts or a mobile app
- Selling it. That would need commercial data licenses, a safe way to handle keys, and permission to use airline logos
- Changing settings from outside the home network

## Questions for me

1. Is 12.6 × 3.1 in the right size, or should it be the smaller 10 × 2.5 in P2 version?
2. Where should the GPS page (`web/locate.html`) be hosted? Any free static https host works.
3. Shelf, desk or wall?
4. Which upcoming flight should be the first live test? AAL2027 was picked on 31 December 2026 but was already landing.
5. Is a FlightAware personal key acceptable, including adding a payment card if they ask for one?

## Start here

Read this file and `simulator.html`, ask me anything that blocks step 1, then build the desktop renderer.
