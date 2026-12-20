# RASTER: Draw to Survive

**Your drawings are your weapons.**

A neon arcade survival game for Computer Graphics coursework (Option 7, Space
Invaders / Galaga remake). Defend the energy core against waves of space chickens
with weapons that you draw with the mouse. Each weapon is a graphics algorithm
written by hand in C++.

| Key | Weapon | Algorithm | How to use |
|---|---|---|---|
| `1` | Laser | Bresenham line | Drag from A to B and release |
| `2` | Shield | Midpoint circle | Press for the centre, drag for the radius |
| `3` | Guided missile | Cubic Bezier curve | Click P0, P1, P2, P3 |

C++17, OpenGL compatibility pipeline, FreeGLUT, CMake. No engine, no external
assets: everything on screen is built from OpenGL primitives.

## Features

- **Four modes:** Campaign (6 waves), Endless, Boss Rush, Hardcore.
- **Drops:** chickens drop drumsticks (coins) and gifts (hull, energy, overdrive, core, coins).
- **Coin drop:** after each wave, pour your coins through sliding gates. `x2`, `x3` and
  `+N` gates add coins, `HALF` and `-N` gates take them, and the bins at the bottom multiply the rest.
- **Armory:** spend the result on 22 upgrades, from common to legendary.
- **Sound:** every effect and all music is synthesised in C++ (`src/audio/Audio.cpp`).

## Play

For a desktop icon, run `tools\create_shortcut.ps1` once (it needs `release\RASTER.exe`).

Run `release\RASTER.exe`. It is statically linked and needs only DLLs that are
part of Windows.

`release\phase1\RASTER_Phase1.exe` is the separate Phase 1 prototype.

## Controls

`A`/`D` or arrows move, `Space` fires, mouse aims and draws, right click cancels,
`P` pause, `R` restart, `X` Algorithm X-Ray, `ESC` menu (exit from the menu),
`M` sound on/off, `F11` fullscreen, `F12` save a screenshot. Details: [docs/CONTROLS.md](docs/CONTROLS.md).

## Build on Windows (MSYS2 UCRT64)

1. Install [MSYS2](https://www.msys2.org/).
2. In the "MSYS2 UCRT64" terminal:

       pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-freeglut mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja

3. In PowerShell, from this folder:

       .\build.ps1            # configure, build, run all tests
       .\build.ps1 -Run       # ...and start the game
       .\build.ps1 -Package   # ...and refresh release\RASTER.exe

If PowerShell blocks the script: `powershell -ExecutionPolicy Bypass -File .\build.ps1`.
If MSYS2 is not in `C:\msys64`, add `-Msys D:\path\to\msys64\ucrt64`.

Manual CMake equivalent:

    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
    cmake --build build
    ctest --test-dir build --output-on-failure

Visual Studio with `vcpkg install freeglut` should also work through the same
`CMakeLists.txt`, but that route has **not** been tested.

## Dependencies

| Dependency | Why | Licence |
|---|---|---|
| FreeGLUT | Window, input, timer, stroke fonts (required by coursework) | MIT-style (X-Consortium) |
| OpenGL, GLU | Rendering and `gluOrtho2D` | Part of Windows |

The tests use a 70-line framework in `tests/TestFramework.h`; there is nothing
else to install.

## Layout

    include/, src/   core, math, graphics, entities, weapons, systems, ui
    tests/           RasterTests, CollisionTests, GameplayTests
    docs/            architecture, algorithms, controls, testing, compliance, report
    release/         ready-to-run executables

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Algorithms and oral-exam notes](docs/ALGORITHMS.md)
- [Testing record](docs/TESTING.md)
- [Coursework compliance](docs/COURSEWORK_COMPLIANCE.md)
- [Technical report](docs/Technical_Report.pdf)

## Known limitations

- Not yet tested on a clean Windows machine (see docs/TESTING.md), so do not
  mark the build "release-ready" until someone has done that.
- High score is kept for the current session only.
- If the window loses focus while a movement key is held, the ship may keep
  moving until that key is pressed again.
