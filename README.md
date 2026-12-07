# Fair Game

Firmware for the Fair Game board (ESP32-WROOM-32E driving a four-channel
R/G/B/W light through MOSFETs). Four toggle switches choose which colours
take turns on the light: red, green, blue and yellow.

## Behaviour

| Switches on | Light |
| ----------- | ----- |
| None        | Off |
| One         | That colour, steadily |
| Two or more | Cycles red → green → blue → yellow (skipping colours that are off), 5 minutes each |

- For the last 10 seconds of a turn the light jumps to the next colour once a
  second and ramps back to the current colour over that second, then
  crossfades to the next colour.
- Switching off the colour that is currently showing moves straight to the
  next colour, which gets a full turn.
- Switching other colours on or off does not disturb the current turn.
- Going from one switch to two keeps the current colour and starts a full turn.
- All changes fade (1 second). Nothing is remembered across power cycles.

## Wiring

Each switch connects its pin to GND when on (internal pull-ups are used).
All four are on header H2, next to the GND on H2 pin 7.

| Colour | GPIO | H2 pin |
| ------ | ---- | ------ |
| Red    | IO19 | 8  |
| Green  | IO18 | 9  |
| Blue   | IO17 | 11 |
| Yellow | IO16 | 12 |

Light outputs (already on the board): red IO26, green IO27, blue IO25,
white IO14.

## Tweaking

- `main/config.h`: pins, the `{R, G, B, W}` mix for each colour (yellow is
  red + green by default; white is unused), fade and flash timings.
- `idf.py menuconfig` → **Fair Game**: turn length and warning length. Set the
  turn to something like 20 seconds for bench testing.

## Build and flash

```sh
idf.py build
idf.py -p PORT flash monitor
```

## Tests

The cycle rules live in `main/cycle.c`, which has no ESP-IDF dependencies and
is tested on the host:

```sh
cmake -S test -B test/build && cmake --build test/build && ./test/build/test_cycle
```
