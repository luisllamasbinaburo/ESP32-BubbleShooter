# Simulator

Runs the real `BubbleShooter` sketch on a PC and records the screen, to generate the images of the README.

## Build and run

Needs CMake and a C++17 compiler (Visual Studio, GCC or Clang). From the repository root:

```bash
bash tools/simulator/make_images.sh
```

or by hand:

```bash
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/bubble_sim docs/images      # tools/simulator/build/bubble_sim with GCC/Clang
magick docs/images/demo.gif -layers Optimize docs/images/demo.gif   # optional, ~5 MB -> ~0.2 MB
magick docs/images/gameover.png -define png:compression-level=9 docs/images/gameover.png   # optional, PNG is written uncompressed
```

It writes:

| File | Content |
|---|---|
| `demo.gif` | About 15 seconds of play, inside a drawn M5StickC Plus body |
| `gameover.png` | The game over screen |

## How it works

- `main.cpp` includes `BubbleShooter.ino` and the `.cpp` files of the sketch are compiled as they are.
- `fake/M5Unified.h` implements only what the sketch uses: a 135x240 RGB565 display, `M5Canvas`, the accelerometer, buttons A and B and a silent speaker. Text uses the classic 5x7 font (`fake/glcdfont.h`, from Adafruit GFX, BSD license), the same as the default font on the device.
- `fake/Arduino.h` gives a simulated `millis()` and a seeded `random()`, so every run produces the same frames.
- A small auto-player tries every angle on a copy of the game, picks the best one, then tilts the virtual device until the aim settles and presses A, like a person would. The game over screen comes from letting it play badly on purpose.
- `GifWriter.h` is a tiny GIF encoder (from [ESP32_Faces](https://github.com/luisllamasbinaburo/ESP32_Faces)), with a transparent colour added for the background around the device.
