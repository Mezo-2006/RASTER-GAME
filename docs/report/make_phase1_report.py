"""Builds docs/Phase1_Report.pdf (3 pages) from team_info.json and docs/screenshots/phase1.

    python docs/report/make_phase1_report.py

Blank team fields are printed as lines to fill in by hand.
"""
import json
from pathlib import Path

from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import cm
from reportlab.platypus import PageBreak, SimpleDocTemplate, Spacer

import make_report as r
from make_report import BODY, CAPTION, H1, H2, SMALL, WIDTH, P, code, table

HERE = Path(__file__).resolve().parent
SHOTS = HERE.parent / "screenshots" / "phase1"
r.SHOTS = SHOTS


def shot(name, width):
    return r.shot(name, width)


def footer(canvas, document):
    canvas.setFont("Body", 7.5)
    canvas.setFillColor(r.colors.HexColor("#6C7698"))
    canvas.drawString(1.6 * cm, 0.9 * cm, "RASTER: Draw to Survive  -  Phase 1 Report")
    canvas.drawRightString(A4[0] - 1.6 * cm, 0.9 * cm, str(document.page))


def build():
    info = json.loads((HERE / "team_info.json").read_text(encoding="utf-8"))
    blank = lambda v, n=18: v if v else "_" * n
    members = info["members"]
    centered = ParagraphStyle("c", parent=BODY, alignment=1)
    story = []

    # ---------------------------------------------------------------- page 1
    story += [P("RASTER: Draw to Survive", ParagraphStyle("t", parent=H1, fontSize=24, leading=28)),
              P("Phase 1 Report: Prototype, Scene Architecture and Basic Motion", H2),
              table([["Project", "RASTER: Draw to Survive"],
                     ["Chosen option", "Option 7: Space Invaders / Galaga remake"],
                     ["Team name", blank(info["team_name"], 40)],
                     ["Technology", "C++17, OpenGL (compatibility profile), FreeGLUT, CMake, Windows"]],
                    [3.6 * cm, WIDTH - 3.6 * cm], header=False, size=9),
              Spacer(1, 5),
              table([["Member (full name)", "ID", "Section"]] +
                    [[blank(m["name"], 34), blank(m["id"], 14), blank(m["section"], 8)] for m in members],
                    [9.4 * cm, 4.6 * cm, WIDTH - 14 * cm], size=9),
              P("Game concept", H1),
              P("An alien fleet descends on an energy core at the bottom of the arena. The player flies a "
                "starfighter along the lower part of the screen, aims its turret with the mouse and, in "
                "later phases, destroys the fleet with weapons that are <b>drawn</b> on screen. Every weapon "
                "is a hand-written raster algorithm: a Bresenham line (laser), a midpoint circle (shield) "
                "and a cubic Bezier curve (guided missile). If the core is destroyed, the game is lost."),
              P("Phase 1 delivers the playable foundation: the window and projection, the full scene, a "
                "hierarchical player model, keyboard and mouse control, a timer-driven loop and an early "
                "Bresenham laser demonstration."),
              shot("p1_start", WIDTH * 0.93),
              P("Figure 1. Start screen of the Phase 1 prototype (the game opens directly in the scene: "
                "formation of 22 enemies, the player ship, the energy core and the initial HUD).", CAPTION),
              PageBreak()]

    # ---------------------------------------------------------------- page 2
    story += [P("Scene and Environment", H1),
              P("Window setup", H2),
              table([["Item", "Implementation"],
                     ["Window size", "1280 x 720 pixels, centred on the screen (<b>glutInitWindowSize</b>)"],
                     ["Projection", "2D orthographic: <b>gluOrtho2D(0, 1280, 0, 720)</b>. The game works in "
                                    "fixed world units, origin at the bottom left, y pointing up."],
                     ["Reshape", "<b>glutReshapeFunc(reshape)</b> recomputes the viewport on every resize. One "
                                 "uniform scale = min(w/1280, h/720) keeps circles round; the rest of the window "
                                 "is left as bars, and <b>glViewport</b> is set to the centred 16:9 area."],
                     ["Double buffering", "<b>GLUT_DOUBLE | GLUT_RGBA | GLUT_MULTISAMPLE</b> (falls back to "
                                          "no multisampling); each frame ends with <b>glutSwapBuffers</b>."],
                     ["Mouse mapping", "Window pixel -> flip y -> subtract viewport offset -> scale to world "
                                       "units, so aiming is exact at any window size."]],
                    [3.2 * cm, WIDTH - 3.2 * cm], size=8.4),
              P("Scene modelling", H1),
              table([["Object", "Drawing function", "Primitives used"],
                     ["Player starfighter", "<b>drawPlayer</b>",
                      "Hull: <b>GL_TRIANGLE_FAN</b> fill + <b>GL_LINE_LOOP</b> outline (7 vertices). Two wings "
                      "(5-vertex polygons), engine quad, turret (quad + octagon), exhaust flame "
                      "(<b>GL_TRIANGLES</b>, additive blend), 5-segment health bar (<b>GL_QUADS</b>)"],
                     ["Energy core (target to protect)", "<b>drawEnergyCore</b>",
                      "Pulsing hexagon heart (fans), two rotating dashed rings (<b>GL_LINE_STRIP</b> arcs), "
                      "four orbiting nodes, integrity arc that shrinks as health drops"],
                     ["Enemies (22): 4 Tanks, 8 Strikers, 10 Scouts", "<b>drawEnemy</b>",
                      "Tank: octagon + 4 turrets; Striker: hexagon + 2 mirrored cannons; Scout: dart "
                      "(4-vertex polygon). Each has a fan fill, line-loop outline and a radial glow"],
                     ["Arena / environment", "<b>drawBackground</b>, <b>drawArenaBorder</b>",
                      "Gradient quad, 230 fixed-seed stars (<b>GL_POINTS</b>, parallax scroll), "
                      "perspective floor grid (<b>GL_LINES</b>), chamfered pulsing border"],
                     ["Laser demo (Bresenham)", "<b>ui::render</b>",
                      "Pixels from <b>bresenhamLine</b>, drawn as <b>GL_POINTS</b> (not GL_LINES)"],
                     ["HUD", "<b>ui::render</b>", "Panels, text, core-integrity bar, controls help, enemy count"]],
                    [3.4 * cm, 3.4 * cm, WIDTH - 6.8 * cm], size=8),
              Spacer(1, 6),
              shot("p1_gameplay", WIDTH * 0.84),
              P("Figure 2. Gameplay scene: the ship has strafed left, the turret follows the mouse and a "
                "Bresenham laser (drag, then release) crosses the fleet.", CAPTION),
              PageBreak()]

    # ---------------------------------------------------------------- page 3
    story += [P("Motion and Controls", H1),
              P("Transformations", H2),
              P("Every object is drawn in its own local coordinates and placed with the matrix stack. "
                "<b>glPushMatrix / glPopMatrix</b> isolate each level, so a child never leaks into its parent:"),
              code("""
Player      glTranslatef(x, y)                    moves the whole ship
 +- Hull    glRotatef(bank)                        leans while strafing
 |   +- Engine   glTranslatef(0,-22) -> Exhaust: glTranslatef + glScalef(1, flicker)
 |   +- Wings    glTranslatef(+-10,-4), glScalef(side,1) mirrors one model, glRotatef(flap)
 |   +- Turret   glTranslatef(0,6), glRotatef(aim - 90 - bank), glTranslatef(0,-recoil)
 +- Health bar (outside the hull group, so it does not tilt)
Core        glTranslatef; glScalef(pulse); glRotatef(+t*40), glRotatef(-t*26) rings; orbit nodes
Enemy       glTranslatef(position), glRotatef(heading); glScalef(1,-1) mirrors the cannons/fins"""),
              P("Timer-driven animation", H2),
              P("<b>glutTimerFunc(0, tick, 0)</b> starts a loop; <b>tick</b> reads <b>glutGet(GLUT_ELAPSED_TIME)</b>, "
                "computes <i>dt = (now - last) / 1000</i> seconds, clamps it to 0.05 s (so a stalled window never "
                "causes a jump), calls <b>Game::update(dt)</b>, then <b>glutPostRedisplay</b> and schedules the next "
                "call 16.67 ms later (60 FPS) against an ideal timeline. There is no busy waiting, and every "
                "speed is multiplied by dt, so the game runs at the same pace at any frame rate."),
              P("Movement equations", H2),
              table([["What", "Equation (dt in seconds)"],
                     ["Ship position", "x += axis * 460 * dt, then clamp to [44, 1236]; axis = -1 (A / Left), "
                                       "+1 (D / Right), 0 if none or both are held"],
                     ["Bank (lean)", "bank += (-axis * 12 - bank) * min(1, 10 * dt)   (smooth exponential approach)"],
                     ["Turret aim", "angle = atan2(mouse - pivot), clamped to [15, 165] degrees so it cannot "
                                    "point into the core"],
                     ["Enemy formation", "position = slot + (90 sin(0.7 t),  8 sin(1.9 t + phase)); Scouts add "
                                         "(16 sin(3.4 t + phase), 12 cos(2.8 t + phase))"],
                     ["Core and effects", "rotation = t * 40 deg/s; pulse = 1 + 0.07 sin(3.4 t); star y = y0 - "
                                          "t * (6 + 46 depth), wrapped (parallax)"]],
                    [3.2 * cm, WIDTH - 3.2 * cm], size=8.4),
              P("Controls", H2),
              table([["Key / input", "Action"],
                     ["A / D or Left / Right arrow", "Move the ship left / right (held keys, smooth)"],
                     ["Mouse move", "Aim the turret"],
                     ["Left drag, release", "Phase 1 laser demo: draws the Bresenham line from press to release"],
                     ["Right click", "Cancel the drag in progress"],
                     ["P", "Pause / resume (the game shows PAUSED and stops updating)"],
                     ["R", "Restart: ship, core and all 22 enemies are reset"],
                     ["ESC", "Exit"],
                     ["F11", "Toggle fullscreen"]],
                    [5.2 * cm, WIDTH - 5.2 * cm], size=8.4),
              Spacer(1, 3),
              P("<b>Verification.</b> The Phase 1 unit test suite (32 tests, 4273 checks) passes; it covers "
                "Bresenham in all octants, the viewport mapping and the letterbox rules. Figures 1 and 2 are "
                "frames captured from the running Phase 1 build while scripted A-key movement, mouse aiming "
                "and a laser drag were applied.", SMALL)]

    out = HERE.parent / "Phase1_Report.pdf"
    document = SimpleDocTemplate(str(out), pagesize=A4, leftMargin=1.6 * cm, rightMargin=1.6 * cm,
                                 topMargin=1.3 * cm, bottomMargin=1.4 * cm,
                                 title="RASTER: Draw to Survive - Phase 1 Report")
    document.build(story, onFirstPage=footer, onLaterPages=footer)
    print(f"wrote {out} ({document.page} pages)")


if __name__ == "__main__":
    build()
