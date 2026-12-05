# Testing record

Recorded 5 December 2026 on Windows 11 (build 26200), Intel Core i7-1355U,
1920x1200 display at 150 %, MSYS2 UCRT64 g++ 16.2.0, CMake 4.4.4.

## 1. Automated tests

Run with `.\build.ps1` or `ctest --test-dir build`. No window or OpenGL context
is needed. Full output: [test_results.txt](test_results.txt).

| Suite | Tests | Checks | Failed |
|---|---:|---:|---:|
| RasterTests | 32 | 4273 | 0 |
| CollisionTests | 9 | 38 | 0 |
| GameplayTests | 38 | 285 | 0 |

### Requirement coverage

| Requirement | Test names |
|---|---|
| Bresenham: horizontal, vertical, diagonal, +/- slope | `bresenham_horizontal`, `_vertical`, `_diagonal`, `_known_pixels_positive_slope`, `_negative_slope` |
| Reversed, all octants, identical end points | `bresenham_reversed_endpoints`, `_all_eight_octants`, `_identical_endpoints` |
| End points and connectivity | `bresenham_exhaustive_neighbourhood` (2401 lines) |
| Circle radius 0, 1, many, symmetry, translation | `circle_radius_zero`, `_radius_one`, `_multiple_radii...`, `_eight_way_symmetry`, `_center_translation` |
| Negative and maximum radius | `circle_rejects_negative_radius`, `circle_maximum_radius` |
| Bezier end points, midpoint, line, count | `bezier_endpoints`, `_midpoint_value`, `_straight_line_configuration`, `_sample_count` |
| Smoothness, degenerate, constant speed | `bezier_trajectory_is_smooth`, `_degenerate_control_points`, `_arc_length_gives_constant_speed` |
| Collision functions and tunnelling | all of `CollisionTests` |
| Energy use, regeneration, refusal | `energy_consumption`, `energy_regeneration_and_cap`, `insufficient_energy_is_refused_with_feedback` |
| Shield expiry, durability, blocking | `shield_*` |
| Laser damage once, scoring | `laser_*`, `score_combo_and_high_score` |
| Missile movement and splash | `missile_*`, `four_clicks_launch_a_missile` |
| Wave progression, victory, defeat | `wave_*`, `clearing_every_wave_wins`, `core_destruction_ends_the_game`, `losing_all_lives_ends_the_game` |
| Pause, resume, restart, delta clamp | `pause_freezes_simulation`, `restart_resets_everything`, `large_delta_time_is_clamped` |
| Resizing and mouse mapping | `viewport_*`, `mouse_mapping_*`, `resized_window_maps_mouse_correctly` |

## 2. Real window test

`python tools/window_test.py <full path to RASTER.exe> <new folder>` sends
Windows mouse and keyboard messages to the running game.

| Step | Result observed |
|---|---|
| Resize to a tall window | Letterbox bars, no stretching |
| Click Start Game in the resized window | Game started |
| Drag a shield around the core, then drag a laser | Both appeared where dragged |
| Resize to a wide window, place 4 control points | Pillarbox bars; missile launched along the curve |
| `P` | Paused |
| Close the window | Exit code 0 |
| Frame rate | 59.4 FPS (resizing run), 59.7 FPS (1728x972, 25 s of play) |

`RASTER.exe --tour <existing folder>` drives every screen and saves 13
screenshots; all were inspected by eye. The tour stages situations (wave jumps,
refilled energy, destroying enemies or the core on command), so it shows that the
screens render, not that a person played to them.

## 3. Clean checkout build

Fresh `git clone` of both `main` and the `phase1-prototype` tag: configured,
built with `-Wall -Wextra -Wpedantic -Wshadow` and no warnings, tests passed.

`objdump -p RASTER.exe` lists only Windows system DLLs (KERNEL32, USER32, GDI32,
ADVAPI32, WINMM, OPENGL32, GLU32 and the Universal CRT).

## 4. Balance simulation

A throwaway scripted player (not part of the project) played 10 seeded runs per
level using the real game logic. It aims faster than a person but never dodges.

| Simulated player | Outcome |
|---|---|
| Does nothing | 10/10 lost on wave 2 |
| Cannon only | 10/10 lost on wave 5 |
| Occasional drawing weapons | 5/10 won |
| Frequent drawing weapons | 9/10 won |

This is a guide, not a substitute for people playing it.

## 5. Defects found and fixed during testing

- Closing the window with the X button exited with an error, because the pending
  timer called `glutPostRedisplay` with no window. Fixed with `glutCloseFunc`.
- Initial balance let the cannon alone win. Enemy health, fire rate and waves
  were retuned.

## 6. NOT yet tested

- [ ] A clean Windows PC without MSYS2 installed
- [ ] Windows 10
- [ ] AMD graphics, or a machine with no multisampling
- [ ] Building with Visual Studio / vcpkg
- [ ] Play sessions by people (difficulty, readability, control feel)

## 7. Manual checklist for the team

Fill this in on the machine used for the demonstration.

| # | Check | Pass? | Tester / date |
|---|---|---|---|
| 1 | `release\RASTER.exe` starts on a clean PC | | |
| 2 | Resize and `F11`: nothing stretches | | |
| 3 | Hold A, then Left, release A: ship keeps moving | | |
| 4 | Each weapon works and costs energy | | |
| 5 | Low energy shows a warning | | |
| 6 | Right click cancels a half-drawn curve | | |
| 7 | Pause for 30 s, resume: nothing jumps | | |
| 8 | Restart gives a fresh game | | |
| 9 | Complete a full run to Victory | | |
| 10 | Lose to reach Game Over | | |
