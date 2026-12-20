# Architecture

## Two layers

    +------------------------------------------------------------+
    | RASTER.exe  (OpenGL + FreeGLUT)                            |
    |   main.cpp  Renderer  SceneRenderer  EffectsRenderer       |
    |   XRayOverlay  UIManager  Hud  Screens                     |
    +------------------------------+-----------------------------+
                                   | reads const Game&
    +------------------------------v-----------------------------+
    | raster_core  (no OpenGL, fully unit-testable)              |
    |   Game -> World -> entities, weapons, systems              |
    |   RasterAlgorithms  Viewport  InputManager  MenuLayout     |
    +------------------------------------------------------------+

Gameplay never calls OpenGL and rendering never changes gameplay. This is why the
rules can be tested without opening a window.

`ParticleSystem` and `RasterAlgorithms` live under `graphics/` but are pure
calculation, so they belong to `raster_core`.

## Responsibilities

| Module | Job |
|---|---|
| `main.cpp` | Window, callbacks, timer loop, mouse-to-world conversion |
| `core/Game` | State machine, input meaning, wave/win/lose transitions |
| `core/World` | All objects of one run; per-frame update; weapon actions |
| `core/Config` | Tunable constants |
| `core/InputManager` | Which controls are held, mouse position |
| `core/DemoTour` | Scripted screenshot run (`--tour`) |
| `graphics/RasterAlgorithms` | Bresenham, midpoint circle, Bezier, arc length |
| `graphics/Renderer` | OpenGL helpers: points, polygons, glow, panels, text |
| `entities/*` | Player, Enemy, EnergyCore, Projectile |
| `weapons/*` | Laser, Shield, BezierMissile, DrawingTool |
| `systems/CollisionSystem` | Pure collision mathematics |
| `systems/CombatSystem` | Applies that mathematics to the World |
| `systems/WaveManager` | Wave table, formation, spawn timer, dive orders |
| `systems/BossController` | Boss attack patterns |
| `systems/EnergySystem`, `ScoreSystem` | Resources and scoring |
| `systems/CoinBoard` | Coin-drop physics: gates, pegs, bins |
| `systems/Upgrades` | Upgrade catalogue, owned levels, shop offers |
| `audio/SoundEvents` | Sound queue filled by gameplay, drained by `main.cpp` |
| `audio/Audio` | Synthesised effects and music, mixer thread (winmm) |
| `ui/*` | Menu layout, HUD, screens |

There is no inheritance hierarchy and no manual `new`/`delete`: objects are
plain structs held in `std::vector`.

## State machine

    MainMenu <--> HowToPlay
        |
        v
    ModeSelect
        |            (Boss Rush starts in Shop)
        v
     Playing --wave cleared--> WaveComplete --> CoinDrop --> Shop --> Playing (next wave)
        |  ^
        |  +--> Paused (also from WaveComplete)
        +--> GameOver   (core destroyed or no lives)
        +--> Victory    (final wave cleared)

`R` returns to `Playing` through `Game::startRun`, which calls `World::reset`.
`ESC` returns to `MainMenu`.

## One frame

1. `tick()` reads `glutGet(GLUT_ELAPSED_TIME)`, computes `dt`, clamps it to 0.05 s.
2. `Game::update(dt)`; paused and menu states do not advance the simulation.
3. `World::update`: energy, player, wave manager, enemies, boss, projectiles,
   missiles, collisions, particles, then removal of dead objects.
4. `glutPostRedisplay()` -> `ui::render` -> `glutSwapBuffers()`.
5. `glutTimerFunc` schedules the next tick against an ideal 60 Hz timeline. On
   Windows `timeBeginPeriod(1)` gives the timer 1 ms resolution.

**Deferred destruction:** during iteration objects are only flagged
(`alive = false`); `World::removeDead` erases them afterwards. Boss
reinforcements are collected in a temporary vector and appended after the loop.

## Coordinate systems

| Space | Origin | Y | Units |
|---|---|---|---|
| Screen (GLUT mouse) | top-left | down | window pixels |
| Viewport (`glViewport`) | bottom-left | up | window pixels |
| World | bottom-left | up | 1280 x 720 |

**Projection.** `reshape` computes `s = min(W/1280, H/720)`, a viewport of size
`(1280 s, 720 s)` centred in the window, then `gluOrtho2D(0, 1280, 0, 720)`.
One scale for both axes keeps circles circular. The area outside is black, and a
scissor test stops drawing leaking into it.

**Mouse to world** (`math/Viewport.cpp`):

    glX = mouseX + 0.5
    glY = windowHeight - mouseY - 0.5        (flip Y)
    u = (glX - viewport.x) / viewport.width
    v = (glY - viewport.y) / viewport.height
    world = (clamp(u,0,1) * 1280, clamp(v,0,1) * 720)

If `u` or `v` is outside [0,1] the click is in a letterbox bar and is ignored.
A drag that ends there is clamped to the arena edge.

Example: window 1280 x 1000 gives s = 1, viewport y = 140. A click at screen
(600, 500) gives glY = 499.5, v = (499.5 - 140)/720 = 0.499, world y = 359.5.

## Transformation hierarchy

    Player                    glTranslatef(position)
    +-- Hull group            glRotatef(bank)
    |   +-- Engine            glTranslatef(0,-22)
    |   |   +-- Exhaust       glTranslatef, glScalef(1, flicker)
    |   +-- Left wing         glTranslatef, glScalef(-1,1), glRotatef(flap)
    |   +-- Right wing        glTranslatef, glScalef(+1,1), glRotatef(flap)
    |   +-- Main body
    |   +-- Turret            glTranslatef, glRotatef(aim - 90 - bank)
    +-- Health segments       (outside the bank rotation)

Each level is wrapped in `glPushMatrix` / `glPopMatrix`
(`scene::drawPlayer`). The matrices compose as
`M = T(position) R(bank) T(offset) S R`, so a child inherits everything above it.
The turret subtracts `bank` so that it still points exactly at the mouse.

The energy core (`drawEnergyCore`), enemies (`drawEnemy`), boss
(`drawBossModel`) and missile (`drawMissiles`) use the same technique.

## OpenGL context

The program uses FreeGLUT's default context, which is a compatibility context;
`glBegin`, `glEnd` and the matrix stack are therefore available. No core profile
is requested.

## Team ownership (planned)

| Member | Area | Main files |
|---|---|---|
| 1 | Architecture, rendering, transformations, timing | `main.cpp`, `Game`, `Renderer`, `SceneRenderer`, `Viewport` |
| 2 | Laser, player controls, cannon | `RasterAlgorithms` (line), `Laser`, `Player`, `InputManager` |
| 3 | Shield, collisions, energy | `Shield`, `CollisionSystem`, `CombatSystem`, `EnergySystem` |
| 4 | Missile, waves, HUD and menus | `BezierMissile`, `Enemy`, `WaveManager`, `BossController`, `ui/` |

This is the intended split, not a record of who wrote what. Record actual
contributions in the report (`docs/report/team_info.json`).
