# Algorithms and oral-exam notes

All three algorithms are in `src/graphics/RasterAlgorithms.cpp`. Every team
member should be able to derive them and trace the worked examples by hand.
Press `X` in game to watch the same code run on live geometry.

---

## 1. Bresenham line (laser)

### Idea
Pixels are integers, a line is not. At each step choose the neighbour closest to
the ideal line, using only integer addition and comparison.

### Derivation
With `Dx = x1-x0`, `Dy = y1-y0`, the line is `F(x,y) = Dx (y-y0) - Dy (x-x0) = 0`.
`F` measures (scaled) how far a point is from the line and which side it is on.
Moving one pixel changes `F` by a constant (`-Dy` in x, `Dx` in y), so it can be
updated incrementally.

The code keeps `err` with `dx = |Dx|`, `dy = -|Dy|`:

    err = dx + dy
    loop:
        plot(x, y)
        if x == x1 and y == y1: stop
        e2 = 2 * err
        if e2 >= dy:  err += dy;  x += sx     // step in x
        if e2 <= dx:  err += dx;  y += sy     // step in y

### Line by line
| Code | Reason |
|---|---|
| `dx = abs(...)`, `dy = -abs(...)` | Work with magnitudes; the sign convention makes one formula serve both axes |
| `sx`, `sy` | Direction of travel: this is how all eight octants are handled |
| `err = dx + dy` | Error of the first diagonal candidate |
| `visit(...)` then `break` | Both end points are plotted; a zero-length line stops after one pixel |
| `e2 = 2 * err` | Compares against half-pixel thresholds without fractions |
| two independent `if`s | Both true = diagonal step; this keeps the line 8-connected |

### Worked example: (0,0) to (5,2)
`dx = 5, dy = -2, err = 3`

| Pixel | err | e2 | x step (e2 >= -2) | y step (e2 <= 5) |
|---|---:|---:|---|---|
| (0,0) | 3 | 6 | yes | no |
| (1,0) | 1 | 2 | yes | yes |
| (2,1) | 4 | 8 | yes | no |
| (3,1) | 2 | 4 | yes | yes |
| (4,2) | 5 | 10 | yes | no |
| (5,2) | 3 | - | stop | |

### Properties
- Pixel count is `max(|Dx|, |Dy|) + 1`.
- Each pixel is within half a pixel of the line on the minor axis (tested for
  every end point in a 49 x 49 neighbourhood).
- Time O(max(|Dx|,|Dy|)), integer only.
- Reversing the end points keeps the ends and count; pixels at exact ties may differ.

### In the game
`makeLaser` stores the pixel list. It is drawn with `GL_POINTS` and the same list
is the hit region: an enemy is hit if any pixel is within `radius + 5` of its
centre. Damage is applied once, in `World::fireLaser`.

---

## 2. Midpoint circle (shield)

### Derivation
`f(x,y) = x^2 + y^2 - r^2`: negative inside, positive outside.
Start at `(0, r)` and walk the octant where `x <= y`. The next pixel is E
`(x+1, y)` or SE `(x+1, y-1)`. Test the midpoint between them:

    d = f(x+1, y-1/2)

- `d < 0`: midpoint inside, circle passes above it, choose E.
- `d >= 0`: choose SE.

**Initial value:** `d0 = f(1, r-1/2) = 1 + r^2 - r + 1/4 - r^2 = 5/4 - r`.
Because `d` only changes by integers, `1 - r` gives the same decisions.

**Update for E:** `f(x+2, y-1/2) - f(x+1, y-1/2) = 2x + 3`.
**Update for SE:** `f(x+2, y-3/2) - f(x+1, y-1/2) = 2x - 2y + 5`.

### Eight-way symmetry
A circle is symmetric about both axes and both diagonals, so `(x,y)` gives
`(+-x, +-y)` and `(+-y, +-x)`. On an axis (`x = 0`) or a diagonal (`x = y`) some
coincide; the code removes duplicates with `sort` + `unique`.

### Worked example: r = 5
| (x, y) | d | Choice | Change |
|---|---:|---|---:|
| (0,5) | -4 | E | +3 |
| (1,5) | -1 | E | +5 |
| (2,5) | 4 | SE | -1 |
| (3,4) | 3 | SE | +3 |

Next would be (4,3), where `x > y`, so the octant is finished.

### Edge cases
`r = 0` gives one pixel; `r < 0` or `r > 4096` gives an empty list.

### In the game
Cost: `25 + 20 (r - 40) / 130`. The circumference is rendered with `GL_POINTS`;
no `gluDisk` or `GL_LINE_LOOP` is used for the shield. The translucent dome is a
fan through the same midpoint pixels.

---

## 3. Cubic Bezier (missile)

    B(t) = (1-t)^3 P0 + 3(1-t)^2 t P1 + 3(1-t) t^2 P2 + t^3 P3,   0 <= t <= 1

The weights are the Bernstein polynomials: the binomial expansion of
`((1-t) + t)^3`. They are non-negative and sum to 1, so the curve lies inside the
convex hull of the control points.

- `B(0) = P0`, `B(1) = P3`; P1 and P2 pull the curve but are usually not on it.
- `B'(t) = 3(1-t)^2 (P1-P0) + 6(1-t)t (P2-P1) + 3t^2 (P3-P2)`
- So the curve leaves P0 towards P1 and arrives at P3 from P2.

**Worked example:** P0(0,0), P1(0,100), P2(100,100), P3(100,0), t = 0.5.
Weights are 1/8, 3/8, 3/8, 1/8, so `B = (50, 75)`.

**de Casteljau** (drawn in X-Ray): interpolate neighbouring control points by `t`,
repeat on the results until one point remains. It equals `B(t)`.

### Constant speed
Increasing `t` uniformly does **not** move at uniform speed. `ArcLengthTable`
samples 192 points, accumulates chord lengths `L[i]`, and for a travelled
distance `s`:

1. binary search for the first `L[i] >= s`;
2. interpolate: `f = (s - L[i-1]) / (L[i] - L[i-1])`;
3. `t = (i - 1 + f) / (n - 1)`.

### Orientation and degenerate cases
The missile is rotated by `atan2(B'y, B'x)`. If `B'(t)` is zero (for example
`P0 = P1` at `t = 0`) a finite difference is used. If all four points coincide the
length is 0 and the missile explodes immediately.

No OpenGL evaluators (`glMap1f`, `glEvalCoord`) are used.

---

## 4. Collision formulas

| Test | Formula |
|---|---|
| Circle, circle | `|c2-c1|^2 <= (r1+r2)^2` |
| AABB, AABB | intervals overlap on x **and** y |
| Circle, AABB | closest point `q = clamp(c, min, max)`; `|c-q|^2 <= r^2` |
| Point to segment | `t = clamp((p-a).(b-a) / |b-a|^2, 0, 1)`; `d = |p - (a + t(b-a))|` |
| Segment, circle | `d <= r` |
| Swept circles | segment `(a0-b0) -> (a1-b1)` against radius `ra+rb` at the origin |
| Moving circle, ring | `dMin <= R + r` and `dMax >= R - r` |
| Raster, circle | any pixel with `|p-c| <= r + halfWidth` |

**Why the ring test cannot be tunnelled:** along a segment the distance to the
centre varies continuously between its minimum and its maximum (at an end point).
If that interval overlaps the ring band `[R-r, R+r]`, the object touched the
boundary during the frame, however far it moved.

**Swept circles** assume both objects move in straight lines at constant velocity
during one frame, which holds closely at 60 FPS.

---

## 5. Likely oral questions

1. *Why no floating point in Bresenham?* Integers are exact and cheap; the
   decision only needs the sign and size of an integer error.
2. *How are steep lines handled?* The two independent tests let `y` be the axis
   that advances every iteration; no coordinate swapping is needed.
3. *Why is `d0 = 1 - r` allowed instead of `5/4 - r`?* All later increments are
   integers, so `d < 0` gives the same answer.
4. *Why stop at `x > y`?* That is the 45 degree point; symmetry covers the rest.
5. *Why does a Bezier curve stay in the convex hull?* It is a weighted average
   with non-negative weights summing to 1.
6. *Why arc-length tables?* `|B'(t)|` varies, so equal steps in `t` are unequal
   distances.
7. *What is tunnelling?* A fast object jumps past a thin target between frames;
   swept tests check the whole path.
8. *Why push/pop matrices?* So a child's transformation does not affect siblings.
9. *Why does transform order matter?* Matrix multiplication is not commutative:
   translate then rotate spins about the object's own centre.
10. *What does delta time do?* `position += speed * dt` gives the same speed at
    any frame rate.
11. *Why can one laser not hit an enemy twice?* Damage happens once, at firing
    time, in a single pass over the enemies.
12. *Where is the aspect ratio preserved?* `computeViewport` uses one uniform scale.
