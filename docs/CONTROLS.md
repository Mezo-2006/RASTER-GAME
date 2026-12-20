# Controls

## In game

| Input | Action |
|---|---|
| `A` / `D`, Left / Right | Move the ship |
| `Space` (hold) | Fire the cannon along the turret |
| Mouse move | Aim the turret |
| `1` / `2` / `3` | Select Laser / Shield / Curve missile |
| Click a weapon card | Select that weapon |
| Left drag | Laser: start to end. Shield: centre to radius |
| Left click x4 | Missile control points P0, P1, P2, P3 |
| Right click | Cancel the current drawing |
| `P` | Pause / resume |
| `R` | Restart |
| `X` | Algorithm X-Ray (the view follows the selected weapon) |
| `ESC` | Return to the main menu |
| `M` | Sound on / off |
| `F11` | Fullscreen |
| `F12` | Save `screenshot_N.bmp` in the working folder |

## Menus

Mouse, or `Up`/`Down` (also `W`/`S`) with `Enter` or `Space`. `ESC` on the main
menu exits.

## Coin drop and armory

| Input | Action |
|---|---|
| Mouse, `A` / `D` or arrows | Move the cup |
| Hold left click or `Space` | Pour coins |
| `1` to `4`, or click a card | Buy that upgrade |
| `E` | Reroll the offers (6 coins, +4 each time) |
| `Enter` | Activate the selected button |

Coins per kill: Scout 1, Striker 2, Diver 2, Tank 4, Overmind 30, drumstick 1, plus 8
for each cleared wave. Prices: common 15, rare 35, epic 70, legendary 130. Clearing a
boss wave guarantees a legendary offer. `R` does not restart while the armory is open.

## Modes

| Mode | Rules |
|---|---|
| Campaign | 6 waves, the last one is the Overmind |
| Endless | No last wave. The waves repeat with more, tougher and faster enemies; boss every 6th |
| Boss Rush | 4 bosses. Starts in the armory with 120 coins |
| Hardcore | Campaign with 1 ship, faster enemies and double coins |

## Weapon rules

| Weapon | Energy | Effect |
|---|---:|---|
| Laser | 20 | 3 damage once to every enemy the line crosses. Drags under 14 units are ignored |
| Shield | 25 to 45 | Radius 40 to 170, 8 hit points, 8 seconds, at most 3 at once. A diving enemy costs it 3 points and takes 2 damage |
| Missile | 35 | 6 damage to the enemy hit, 3 to others within the blast, destroys enemy shots in the blast |
| Cannon | 0 | 1 damage, about 4 shots per second |

Energy: maximum 100, regenerating 8 per second.

## Scoring

| Event | Points |
|---|---:|
| Scout / Striker / Tank / Diver / Overmind | 100 / 150 / 300 / 200 / 5000 |
| Combo | kills within 2.5 s chain; x2 from the 5th, x3 from the 9th, x4 from the 13th |
| Wave cleared | 500 x wave number |
| Victory | 20 x remaining core health |

Clearing a wave also repairs 45 hull. The core is only repaired by gifts (+10) and the Core
Patch and Phoenix Core upgrades.

## Winning and losing

Win by clearing the last wave of the mode (Endless has none). Lose when the
core reaches 0 or all ships are lost.

All numbers above live in `include/core/Config.h`, except the enemy table
(`src/entities/Enemy.cpp`) and the wave table (`src/systems/WaveManager.cpp`), and upgrades (`src/systems/Upgrades.cpp`).
