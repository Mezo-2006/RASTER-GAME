# Coursework compliance

Status: **Done** = implemented and verified as stated in the evidence column;
**Team** = needs the team's action.

## Grading criteria

| Criterion (marks) | Implementation | Function | Demonstration | Evidence | Status |
|---|---|---|---|---|---|
| P1 Environment and window (0.5) | `src/main.cpp`, `src/math/Viewport.cpp`, `CMakeLists.txt` | `main`, `reshape`, `computeViewport` | Start, resize, F11 | `viewport_*` tests; window test | Done |
| P1 Scene and object modelling (1.5) | `src/graphics/SceneRenderer.cpp` | `drawPlayer`, `drawEnergyCore`, `drawEnemy`, `drawBackground` | Start a game | Screenshots 03, 05, 11 | Done |
| P1 Transformations and controls (1.0) | `SceneRenderer.cpp`, `Player.cpp`, `InputManager.h` | `drawPlayer`, `Player::update` | Move, aim; watch wings, turret, exhaust | `held_keys_move_smoothly`, `player_stays_inside_arena` | Done |
| P2 Gameplay and collision (3.0) | `core/World.cpp`, `systems/*` | `World::update`, `resolveCollisions`, `updateMissiles` | Play a full run | CollisionTests, GameplayTests | Done |
| P2 Graphics techniques (2.5) | `graphics/RasterAlgorithms.cpp`, `EffectsRenderer.cpp` | `bresenhamLine`, `midpointCircle`, `evaluateBezier` | Press X and use 1, 2, 3 | RasterTests; screenshots 06-08 | Done |
| P2 UI and polish (1.5) | `ui/*`, `ParticleSystem.cpp` | `drawHud`, `drawMainMenu` | Visit every screen | Screenshots 01-13 | Done |
| P2 Code quality (part of 1.5) | whole project | - | Walk through modules | Zero-warning build, 79 tests | Done |
| P2 Oral defence (part of 1.5) | `docs/ALGORITHMS.md` | - | - | - | Team |
| P2 Technical report (1.5) | `docs/Technical_Report.pdf` | `docs/report/make_report.py` | Open PDF | 6 pages | Team: add names, IDs, sections, contributions |

## Phase 1 checklist (due 10 December 2026)

Git tag `phase1-prototype`, executable `release/phase1/RASTER_Phase1.exe`.

| # | Item | Status |
|---|---|---|
| 1-4 | C++/OpenGL, FreeGLUT window, orthographic projection, resizing | Done |
| 5-8 | Arena, spacecraft, hierarchical transforms, energy core | Done |
| 9-12 | Multiple enemies, keyboard movement, mouse aiming, animation | Done |
| 13-14 | Timer-driven loop, initial HUD | Done |
| + | Early Bresenham laser demonstration | Done |

## Technical restrictions

| Restriction | How it is met |
|---|---|
| No engines or high-level frameworks | Only OpenGL, GLU, FreeGLUT, standard C++ |
| Required GL calls | `glTranslatef`, `glRotatef`, `glScalef`, `glPushMatrix`, `glPopMatrix`, `glBegin`, `glEnd` in `SceneRenderer.cpp` and `Renderer.cpp` |
| Laser not made with `GL_LINES` | `drawLasers` draws the `bresenhamLine` list with `GL_POINTS` |
| Shield not made with `gluDisk`, `gluSphere`, `GL_LINE_LOOP` | `drawShields` uses `midpointCircle` pixels with `GL_POINTS`; the tint fan uses the same pixels |
| No `glMap1f` / `glEvalCoord` | Bezier evaluated in `evaluateBezier` |
| `glutGet(GLUT_ELAPSED_TIME)`, `glutTimerFunc` | `main.cpp: tick` |
| Double buffering, no busy waiting | `GLUT_DOUBLE`, timer scheduling |

`GL_LINES` and `GL_LINE_LOOP` are used elsewhere for outlines and the grid, never
to generate a mandatory algorithm's geometry. Library trigonometry
(`std::sin`, `std::cos`) shapes decorative polygons only.

## Mandatory algorithm requirements

| Requirement | Where |
|---|---|
| All octants, reversed, zero length, integer loop | `walkLine` |
| Laser hit region from raster points; single damage | `rasterCircleCollision`, `World::fireLaser` |
| Midpoint init, 8-way symmetry, radius limits | `midpointTrace`, `midpointCircle`, `clampShieldRadius` |
| Shield cost by size, durability, lifetime, no tunnelling, colour change | `Shield`, `shieldCost`, `segmentRingCollision`, `drawShields` |
| Four control points, preview, cancel, arc-length speed, tangent rotation, explosion | `Game::pressInArena`, `missilePreview`, `ArcLengthTable`, `drawMissiles`, `World::explodeMissile` |

## Features

| Feature | Where | Status |
|---|---|---|
| Four enemy classes, formation, dives | `Enemy.cpp`, `WaveManager.cpp` | Done |
| At least five waves | `WaveManager.cpp` (5 + boss) | Done |
| Energy, health, lives, core, scoring, combo, high score | `EnergySystem`, `Player`, `EnergyCore`, `ScoreSystem` | Done |
| State machine with 7 states | `core/Game.cpp` | Done |
| Optional: X-Ray, boss, combo, slow motion | `XRayOverlay.cpp`, `BossController.cpp` | Done |
| Optional: arena themes | - | Not implemented |

## Final deliverables

| Item | Status |
|---|---|
| Source, CMake files, README, executable, report | Done: `.\package.ps1` builds the ZIP |
| Required DLLs | None beyond Windows (static link) |
| `TeamName_RASTER.zip` naming | Team: `.\package.ps1 -TeamName YourName` |
| Executable tested on a clean Windows environment | **Team: not yet done** |
