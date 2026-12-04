# ESP32-BubbleShooter

A bubble shooter game for the M5StickC Plus: tilt the stick to aim, press the button to shoot, and pop groups of three or more bubbles of the same colour.

<p align="center">
  <img src="docs/images/demo.gif" alt="Bubble shooter on an M5StickC Plus: the aim follows the tilt of the device, shots bounce off the side walls, groups of the same colour pop and the bubbles left hanging fall" width="260">
  &nbsp;&nbsp;
  <img src="docs/images/gameover.png" alt="Game over screen with the board turned grey and the final score" width="260">
</p>

<p align="center">
  <img alt="Platform: ESP32" src="https://img.shields.io/badge/platform-ESP32-E7352C">
  <img alt="Device: M5StickC Plus" src="https://img.shields.io/badge/device-M5StickC%20Plus-FF6A13">
  <img alt="Framework: Arduino" src="https://img.shields.io/badge/framework-Arduino-00979D">
  <img alt="License: AGPL-3.0" src="https://img.shields.io/badge/license-AGPL--3.0-blue">
</p>

The classic arcade puzzle on a screen the size of a finger. The accelerometer turns the whole device into the launcher: tilt it left or right and the dotted guide shows where the bubble will go, bounces included. Shots stick to a hexagonal grid, matching groups pop, and everything that is no longer hanging from the ceiling falls with them. Every few shots a new row pushes the board down, until it crosses the red line.

## Features

- Aim by tilting the device, with a low-pass filter so the aim does not jitter. It works with the stick upright or lying flat.
- Aim guide that follows the shot through wall bounces until it hits a bubble.
- Hexagonal grid with snapping, flood fill matching and dropping of floating bubbles.
- Next bubble preview and swap button.
- A new row every 8 shots, with pips that count down to it. Clearing the board refills it with a bonus.
- Score, game over and restart. Short beeps on the buzzer.
- Board size computed from the screen, so it fits 80x160, 135x240 and larger displays.
- A PC simulator that runs the same code and generates the images of this README.

## How it works

<p align="center">
  <img src="docs/images/hex-grid.svg" alt="Offset row layout of the hex grid: row 1 is shifted half a bubble to the right; cell 1,1 is highlighted with its six neighbours 1,0, 1,2, 0,1, 0,2, 2,1 and 2,2" width="600">
</p>

**The grid.** Bubbles pack as a hexagonal grid, stored as a plain 2D array of "offset rows": every other row is shifted half a bubble to the right and holds one bubble less (8 and 7 on every screen). Rows are `sqrt(3)/2` diameters apart, so neighbouring bubbles touch. When a new row is pushed from the top, all rows move down one place and a parity bit flips, so every row keeps the shift it had.

**The shot.** The bubble moves in sub-steps of a quarter of a bubble, so it can never jump through a gap between two bubbles. Hitting a side wall mirrors the horizontal speed. It stops when it touches the ceiling or comes closer than 0.85 diameters to any bubble.

**Snapping.** The bubble goes to the nearest free cell that touches the ceiling or another bubble.

**Matching and dropping.** A flood fill from the new bubble collects its group of the same colour. If it has 3 or more, they pop. Then a second flood fill starts from every bubble in the top row: anything it does not reach is no longer attached to the ceiling and falls. Popped bubbles score 10 points, dropped ones 20.

**Colours.** The next bubble is always one of the colours still on the board, so the end of a round does not get stuck waiting for a colour that is not there.

**Aiming.** The roll of the device is `atan2(ax, sqrt(ay² + az²))`, which gives the left/right tilt whether the stick is held upright or lying on the table. The aim angle is the roll times 1.6, limited to ±75°, so a comfortable tilt covers the whole board.

The game logic (`BubbleGame`) has no drawing and no hardware code, which is what lets the simulator run it on a PC.

## Hardware

| Device | Status | Notes |
|---|---|---|
| M5StickC Plus | ✅ tested on hardware | Main target, 135x240 |
| M5StickC Plus2 | 🟡 compiles, not tested on hardware | Same screen and IMU as the Plus |
| M5StickC | 🟡 compiles, not tested on hardware | 80x160, smaller bubbles |
| M5Stack Core2 | 🟡 compiles, not tested on hardware | Portrait 240x320. Tilt axes may not match, see `TILT_SIGN` |
| Boards without IMU (Cardputer...) | ❌ | Aiming needs the accelerometer |

It uses [M5Unified](https://github.com/m5stack/M5Unified), so the board is detected at run time and the same code runs on any of them.

## Controls

| Input | Action |
|---|---|
| Tilt left / right | Aim |
| Button A (front) | Shoot. After game over, start again |
| Button B (side) | Swap the loaded bubble with the next one |

The game is played in portrait, with button A below the screen.

## Getting started (Arduino IDE)

1. **ESP32 core.** In *File → Preferences → Additional boards manager URLs* add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`,
   then install **esp32** by Espressif Systems from *Tools → Board → Boards Manager*. Built with version 4.0.0.
2. **Libraries.** From *Sketch → Include Library → Manage Libraries*, install:
   - **M5Unified** by M5Stack, 0.3.1 or later
   - **M5GFX** by M5Stack, 0.3.1 or later (normally installed with M5Unified)
3. **Board.** *Tools → Board → esp32 → M5StickCPlus* (or `M5StickCPlus2`, `M5StickC`, `M5Core2`).
4. Open `BubbleShooter/BubbleShooter.ino`, select the port and upload.

With `arduino-cli`:

```bash
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus BubbleShooter
arduino-cli upload  -b esp32:esp32:m5stack_stickc_plus -p <PORT> BubbleShooter
```

## Configuration

In `BubbleShooter/Config.h`:

| Constant | Default | Meaning |
|---|---|---|
| `NUM_COLORS` | `6` | Bubble colours, 2 to 6. Fewer is easier |
| `START_ROWS` | `5` | Rows filled at the start of each round |
| `SHOTS_PER_NEW_ROW` | `8` | A new row is pushed every N shots |
| `MIN_MATCH` | `3` | Bubbles of the same colour needed to pop |
| `SHOT_SPEED` | `14` | Bubble diameters per second |
| `MAX_AIM_DEG` | `75` | Aim limit, from vertical |
| `AIM_GAIN` | `1.6` | Aim angle = tilt × gain. Higher = less tilt needed |
| `AIM_SMOOTHING_S` | `0.08` | Time constant of the aim filter, in seconds |
| `TILT_SIGN` | `1` | Set to `-1` if the aim moves the wrong way on your board |
| `SOUND_ENABLED`, `SOUND_VOLUME` | `true`, `64` | Beeps |

The colours are in `BubbleShooter/Renderer.cpp`.

## Simulator

`tools/simulator` compiles the real sketch for the PC against a minimal fake of M5Unified. A small auto-player tilts the virtual device and presses the buttons, and the screen is recorded to GIF. To regenerate `docs/images` (needs CMake, a C++17 compiler and, optionally, ImageMagick to shrink the GIF):

```bash
bash tools/simulator/make_images.sh
```

See [tools/simulator/README.md](tools/simulator/README.md) for details.

## Project structure

```
BubbleShooter/
├── BubbleShooter.ino   setup() and loop(): IMU, buttons, sound, frame timing
├── Config.h            game and control settings
├── BubbleGame.*        game logic: grid, shot, matching, dropping, score
└── Renderer.*          draws a frame into an off-screen canvas
tools/simulator/        PC simulator that generates the README images
docs/images/            README images
```

## License

[GNU Affero General Public License v3.0](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es).
