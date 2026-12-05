"""Builds docs/Technical_Report.pdf.

    pip install reportlab pillow
    python docs/report/make_report.py

Team details come from team_info.json (blank fields are printed as lines to fill
in). Screenshots come from docs/screenshots, captured from the real game with
`RASTER.exe --tour <folder>`.
"""
import io
import json
from pathlib import Path

from PIL import Image as PILImage, ImageDraw, ImageFont
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (Image, KeepTogether, PageBreak, Paragraph, Preformatted,
                                SimpleDocTemplate, Spacer, Table, TableStyle)

HERE = Path(__file__).resolve().parent
DOCS = HERE.parent
SHOTS = DOCS / "screenshots"
FONTS = Path("C:/Windows/Fonts")

for name, file in [("Body", "segoeui.ttf"), ("Bold", "segoeuib.ttf"),
                   ("Italic", "segoeuii.ttf"), ("Mono", "consola.ttf")]:
    pdfmetrics.registerFont(TTFont(name, str(FONTS / file)))
pdfmetrics.registerFontFamily("Body", normal="Body", bold="Bold", italic="Italic",
                              boldItalic="Bold")

INK = colors.HexColor("#0E1630")
ACCENT = colors.HexColor("#4B33C9")
RULE = colors.HexColor("#C9D0E6")
SHADE = colors.HexColor("#F1F3FA")

BODY = ParagraphStyle("body", fontName="Body", fontSize=9.4, leading=12.6, textColor=INK, spaceAfter=4)
H1 = ParagraphStyle("h1", parent=BODY, fontName="Bold", fontSize=13.5, leading=17, textColor=ACCENT,
                    spaceBefore=6, spaceAfter=5)
H2 = ParagraphStyle("h2", parent=BODY, fontName="Bold", fontSize=10.5, leading=13, spaceBefore=3, spaceAfter=3)
SMALL = ParagraphStyle("small", parent=BODY, fontSize=8, leading=10.2, spaceAfter=0)
CAPTION = ParagraphStyle("cap", parent=SMALL, fontName="Italic", textColor=colors.HexColor("#4A5678"),
                         spaceAfter=5)
CODE = ParagraphStyle("code", fontName="Mono", fontSize=8.2, leading=10.2, textColor=INK,
                      backColor=SHADE, borderPadding=5, leftIndent=5, spaceBefore=4, spaceAfter=9)
WIDTH = A4[0] - 3.2 * cm


def P(text, style=BODY):
    return Paragraph(text, style)


def code(text):
    return Preformatted(text.strip("\n"), CODE)


def table(rows, widths, header=True, size=8.4):
    cell = ParagraphStyle("cell", parent=BODY, fontSize=size, leading=size + 2.4, spaceAfter=0)
    head = ParagraphStyle("head", parent=cell, fontName="Bold")
    data = [[P(str(v), head if header and r == 0 else cell) for v in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("GRID", (0, 0), (-1, -1), 0.5, RULE), ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
             ("TOPPADDING", (0, 0), (-1, -1), 2.2), ("BOTTOMPADDING", (0, 0), (-1, -1), 2.8)]
    if header:
        style.append(("BACKGROUND", (0, 0), (-1, 0), SHADE))
    t.setStyle(TableStyle(style))
    return t


def picture(image, width):
    buffer = io.BytesIO()
    image.convert("RGB").save(buffer, "JPEG", quality=91)
    buffer.seek(0)
    return Image(buffer, width=width, height=width * image.height / image.width)


def shot(name, width, crop=None):
    image = PILImage.open(SHOTS / f"{name}.png")
    return picture(image.crop(crop) if crop else image, width)


def annotated(name, marks):
    """Draws numbered callouts at pixel positions of a 1280x720 screenshot."""
    image = PILImage.open(SHOTS / f"{name}.png").convert("RGB")
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype(str(FONTS / "segoeuib.ttf"), 30)
    for number, (x, y) in enumerate(marks, start=1):
        draw.ellipse([x - 23, y - 23, x + 23, y + 23], fill=(255, 255, 255), outline=(75, 51, 201), width=5)
        draw.text((x, y - 1), str(number), fill=(14, 22, 48), font=font, anchor="mm")
    return image


def screenshot_block(title, name, marks, legend):
    items = [P(f"<b>{title}</b>", SMALL), Spacer(1, 3)]
    items += [P(f"<b>{i}</b>&nbsp; {text}", SMALL) for i, text in enumerate(legend, start=1)]
    row = Table([[picture(annotated(name, marks), 11.2 * cm), items]], colWidths=[11.5 * cm, WIDTH - 11.5 * cm])
    row.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0),
                             ("BOTTOMPADDING", (0, 0), (-1, -1), 5)]))
    return row


def footer(canvas, document):
    canvas.setFont("Body", 7.5)
    canvas.setFillColor(colors.HexColor("#6C7698"))
    canvas.drawString(1.6 * cm, 0.9 * cm, "RASTER: Draw to Survive  -  Technical Report")
    canvas.drawRightString(A4[0] - 1.6 * cm, 0.9 * cm, str(document.page))


def build():
    info = json.loads((HERE / "team_info.json").read_text(encoding="utf-8"))
    blank = lambda v, n=18: v if v else "_" * n
    members = info["members"]
    story = []

    # ------------------------------------------------------------ 1. cover
    story += [Spacer(1, 0.6 * cm),
              P("RASTER", ParagraphStyle("t", parent=H1, fontSize=46, leading=52, alignment=1)),
              P("Draw to Survive", ParagraphStyle("s", parent=BODY, fontName="Bold", fontSize=18,
                                                  leading=22, alignment=1)),
              P("Your drawings are your weapons.", ParagraphStyle("g", parent=CAPTION, fontSize=11,
                                                                  leading=14, alignment=1)),
              Spacer(1, 0.5 * cm), shot("01_start_screen", WIDTH), Spacer(1, 0.7 * cm),
              P("Computer Graphics coursework - Option 7: Space Invaders / Galaga remake<br/>"
                "C++17, OpenGL compatibility pipeline, FreeGLUT, CMake, Windows",
                ParagraphStyle("c", parent=BODY, alignment=1)), Spacer(1, 0.6 * cm),
              table([["Team name", blank(info["team_name"], 40)], ["Course", blank(info["course"], 40)],
                     ["Section", blank(info["section"], 40)], ["Instructor", blank(info["instructor"], 40)]],
                    [4 * cm, WIDTH - 4 * cm], header=False, size=9.5),
              Spacer(1, 0.4 * cm),
              table([["Member name", "Student ID", "Section"]] +
                    [[blank(m["name"], 30), blank(m["id"], 16), blank(m["section"], 10)] for m in members],
                    [9 * cm, 4.8 * cm, WIDTH - 13.8 * cm], size=9.5),
              PageBreak()]

    # ------------------------------------------------- 2. concept, controls
    story += [P("1. Game concept and rules", H1),
              P("The player defends an energy core at the bottom of the arena against waves of aliens. "
                "A starfighter fires a basic cannon, but the decisive weapons are <b>shapes the player draws</b>, "
                "each generated by a hand-written graphics algorithm. Drawing costs energy (maximum 100, "
                "regenerating 8 per second), so the player must choose which shape to spend it on."),
              table([["Weapon", "Algorithm", "Gesture", "Cost", "Effect"],
                     ["Laser", "Bresenham line", "Drag A to B", "20", "3 damage to every enemy crossed, once"],
                     ["Shield", "Midpoint circle", "Centre, drag radius", "25-45",
                      "Blocks enemy fire and divers; 8 hit points, 8 s, max. 3"],
                     ["Missile", "Cubic Bezier", "Click P0-P3", "35",
                      "6 direct, 3 splash; clears shots in the blast"]],
                    [2 * cm, 2.9 * cm, 3.1 * cm, 1.3 * cm, WIDTH - 9.3 * cm]),
              Spacer(1, 6),
              table([["Enemy", "HP", "Behaviour", "Score"],
                     ["Scout", "1", "Fast, weaves, swoops at the ship", "100"],
                     ["Striker", "3", "Holds formation and fires at the ship", "150"],
                     ["Tank", "10", "Slow, armoured, advances on the core", "300"],
                     ["Diver", "2", "Breaks formation and rushes the core", "200"],
                     ["Overmind (boss)", "150", "Ring burst, aimed fan, core barrage, summons divers", "5000"]],
                    [3 * cm, 1.2 * cm, WIDTH - 5.8 * cm, 1.6 * cm]),
              Spacer(1, 6),
              P("Five progressively harder waves are followed by a boss wave. The player has three lives "
                "(100 hull each) and the core has 100 integrity. <b>Victory:</b> clear wave 6. "
                "<b>Defeat:</b> core destroyed or all lives lost. Bonuses: 500 x wave number per cleared wave "
                "and 20 x core integrity at victory. Kills within 2.5 s build a combo multiplier up to x4. "
                "A cleared wave restores 45 hull. The session high score is kept."),
              P("2. Controls", H1),
              table([["Input", "Action"], ["A / D, Left / Right", "Move the ship"], ["Space", "Fire cannon"],
                     ["Mouse", "Aim turret, draw weapons, place control points"],
                     ["1 / 2 / 3", "Select laser / shield / missile"], ["Right click", "Cancel drawing"],
                     ["P", "Pause / resume"], ["R", "Restart"], ["X", "Algorithm X-Ray overlay"],
                     ["ESC", "Return to menu; exit from the menu"], ["F11 / F12", "Fullscreen / screenshot"]],
                    [4.6 * cm, WIDTH - 4.6 * cm]),
              PageBreak()]

    # ---------------------------------------- 3. architecture, coordinates
    story += [P("3. Graphics architecture", H1),
              P("The code has two layers. <b>raster_core</b> (game state, entities, weapons, collision, "
                "algorithms) makes no OpenGL calls, so all rules are unit-tested without a window. The "
                "executable adds rendering, which only <i>reads</i> the game state."),
              code("main.cpp (GLUT callbacks, 60 Hz timer) --> Game (state machine, input) --> World\n"
                   "    |                                          World: entities, weapons, systems\n"
                   "    +--> UIManager --> Scene / Effects / XRay renderers --> Renderer (OpenGL)"),
              P("States: MainMenu, HowToPlay, Playing, Paused, WaveComplete, GameOver, Victory. The loop uses "
                "<font name='Mono'>glutTimerFunc</font> and delta time from "
                "<font name='Mono'>glutGet(GLUT_ELAPSED_TIME)</font>, clamped to 0.05 s, with double "
                "buffering and no busy waiting. Rendering uses <font name='Mono'>glBegin/glEnd</font>; glow is "
                "simulated by drawing the same geometry several times with additive blending. Dead objects are "
                "flagged during iteration and erased afterwards."),
              P("4. Coordinate systems and projection", H1),
              P("World space is 1280 x 720, origin bottom-left, y up, used by gameplay, collision, rendering "
                "and mouse input. On resize one uniform scale preserves the aspect ratio; unused area becomes "
                "black letterbox or pillarbox bars:"),
              code("s  = min(W / 1280, H / 720)\n"
                   "vp = ((W - 1280s)/2, (H - 720s)/2, 1280s, 720s)      glViewport\n"
                   "gluOrtho2D(0, 1280, 0, 720)"),
              P("GLUT reports the mouse with y pointing <i>down</i>, so it is flipped before scaling:"),
              code("glX = mouseX + 0.5            glY = H - mouseY - 0.5\n"
                   "u   = (glX - vp.x) / vp.w     v   = (glY - vp.y) / vp.h\n"
                   "world = (1280u, 720v);   click ignored if u or v is outside [0, 1]"),
              P("Example: in a 1280 x 1000 window the viewport starts at y = 140; a click at (600, 500) gives "
                "v = (499.5 - 140) / 720 = 0.499, i.e. world y = 359.5."),
              P("5. Hierarchical object transformations", H1),
              code("Player             Translate(position)\n"
                   " +- Hull           Rotate(bank)\n"
                   " |   +- Engine     Translate(0,-22)\n"
                   " |   |   +- Exhaust      Translate, Scale(1, flicker)\n"
                   " |   +- Left wing        Translate(-10,-4), Scale(-1,1), Rotate(flap)\n"
                   " |   +- Right wing       Translate(+10,-4), Scale(+1,1), Rotate(flap)\n"
                   " |   +- Main body\n"
                   " |   +- Turret           Translate(0,6), Rotate(aim - 90 - bank)\n"
                   " +- Health segments      (not banked)"),
              P("Each node is isolated with <font name='Mono'>glPushMatrix / glPopMatrix</font>, so a child "
                "inherits its parents' transforms without affecting siblings. The left wing reuses the right "
                "wing's model through a negative x scale. The turret subtracts the bank angle so it still points "
                "at the mouse. The core (rotating rings, pulsing heart), enemies, boss and missile use the "
                "same technique."),
              PageBreak()]

    # ------------------------------------------- 4. Bresenham and midpoint
    half = (WIDTH - 0.3 * cm) / 2
    story += [P("6. Bresenham line algorithm - laser", H1),
              P("The line satisfies F(x,y) = Dx(y - y0) - Dy(x - x0) = 0. One pixel step changes F by a "
                "constant, so an integer error term can be updated incrementally. With dx = |x1 - x0| and "
                "dy = -|y1 - y0|:"),
              code("sx = sign(x1-x0);  sy = sign(y1-y0);  err = dx + dy\n"
                   "repeat: plot(x,y); stop at (x1,y1)\n"
                   "        e2 = 2*err\n"
                   "        if e2 >= dy: err += dy; x += sx\n"
                   "        if e2 <= dx: err += dx; y += sy"),
              P("The step signs cover all eight octants; both tests firing gives a diagonal step; identical end "
                "points give one pixel. No floating point is used. Hand trace (0,0)-(5,2), err starting at 3: "
                "pixels (0,0), (1,0), (2,1), (3,1), (4,2), (5,2) with err = 3, 1, 4, 2, 5, 3. The same pixel list "
                "is drawn with GL_POINTS <i>and</i> used as the hit region: an enemy is hit if a pixel lies "
                "within its radius + 5. Damage is applied once, at firing time."),
              P("7. Midpoint circle algorithm - shield", H1),
              P("f(x,y) = x\u00b2 + y\u00b2 - r\u00b2. From (0, r), the next pixel is E or SE, decided by f at the "
                "midpoint d = f(x+1, y - 1/2). Initially d = 5/4 - r, and since all increments are integers, "
                "d = 1 - r gives identical decisions."),
              code("x = 0; y = r; d = 1 - r\n"
                   "while x <= y:  plot 8 symmetric points (\u00b1x,\u00b1y), (\u00b1y,\u00b1x)\n"
                   "    if d < 0:  d += 2x + 3              # E\n"
                   "    else:      d += 2(x - y) + 5; y--   # SE\n"
                   "    x++"),
              P("Hand trace r = 5: (x,y,d) = (0,5,-4), (1,5,-1), (2,5,4), (3,4,3). Duplicates on axes and "
                "diagonals are removed. Radius 0 yields one point; negative radii are rejected. Gameplay limits "
                "the radius to 40-170 and charges 25 + 20(r - 40)/130 energy."),
              Spacer(1, 4),
              Table([[shot("06_xray_bresenham", half, (0, 128, 1180, 600)),
                      shot("07_xray_midpoint", half, (0, 128, 1180, 600))]], colWidths=[half + 0.15 * cm] * 2,
                    style=TableStyle([("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), 0)])),
              P("X-Ray mode (key X) showing the live decision variables of the geometry being drawn: "
                "Bresenham (left) and midpoint circle with its octants (right).", CAPTION),
              PageBreak()]

    # ---------------------------------------------- 5. Bezier and collision
    story += [P("8. Cubic Bezier curve - guided missile", H1),
              code("B(t)  = (1-t)\u00b3 P0 + 3(1-t)\u00b2t P1 + 3(1-t)t\u00b2 P2 + t\u00b3 P3,      0 <= t <= 1\n"
                   "B'(t) = 3(1-t)\u00b2 (P1-P0) + 6(1-t)t (P2-P1) + 3t\u00b2 (P3-P2)"),
              P("The Bernstein weights sum to 1, so the curve stays in the convex hull of the control points, "
                "starts at P0 heading to P1 and ends at P3 arriving from P2. Example: P0(0,0), P1(0,100), "
                "P2(100,100), P3(100,0) gives B(0.5) = (50, 75). Because equal steps of t are not equal "
                "distances, 192 samples build a cumulative chord-length table; the travelled distance s is "
                "converted to t by binary search and interpolation, giving nearly constant speed. The missile "
                "is rotated by atan2(B'y, B'x). No OpenGL evaluators are used."),
              Table([[shot("08_xray_bezier", 10.6 * cm, (0, 90, 1100, 600))]],
                    style=TableStyle([("ALIGN", (0, 0), (-1, -1), "CENTER")])),
              P("X-Ray view of a launched curve: control polygon, de Casteljau construction, position and tangent.",
                CAPTION),
              P("9. Collision detection", H1),
              table([["Test", "Condition", "Used for"],
                     ["Circle-circle", "|c2 - c1|\u00b2 <= (r1 + r2)\u00b2", "Enemy vs player and core"],
                     ["AABB-AABB", "Intervals overlap on x and y", "Library function, unit-tested"],
                     ["Circle-AABB", "q = clamp(c, min, max); |c - q| <= r", "Laser early rejection"],
                     ["Segment-circle", "t = clamp((c-a)\u00b7(b-a)/|b-a|\u00b2, 0, 1); |c - a - t(b-a)| <= r",
                      "Missile, enemy shot vs core"],
                     ["Swept circles", "Relative segment (a0-b0, a1-b1) vs radius ra + rb",
                      "Bullets vs enemies and ship"],
                     ["Moving circle-ring", "dMin <= R + r and dMax >= R - r", "Shield vs shots and divers"],
                     ["Raster-circle", "Any laser pixel p with |p - c| <= r + 5", "Laser"]],
                    [3.1 * cm, 8.6 * cm, WIDTH - 11.7 * cm], size=8),
              Spacer(1, 4),
              P("The ring test cannot be tunnelled: distance to the centre varies continuously along a frame's "
                "path, so if its range overlaps the band [R - r, R + r] the boundary was touched. Missiles also "
                "advance in sub-steps of at most 6 units."),
              P(f"<b>Verification.</b> 79 automated tests ({4273 + 38 + 285} checks) in three suites pass on "
                "MSYS2 UCRT64 g++ 16.2; details in docs/TESTING.md."),
              PageBreak()]

    # --------------------------------------- 6. screenshots, contributions
    story += [P("10. Annotated screenshots", H1),
              P("Captured from the real executable by its built-in screenshot tour, which stages each scenario "
                "(it jumps between waves and, for Game Over, destroys the core on command).", CAPTION),
              screenshot_block("Start screen", "01_start_screen",
                               [(235, 165), (440, 395), (440, 461), (410, 655)],
                               ["Title scan-converted with our Bresenham function", "Start Game", "How to Play",
                                "The three algorithms"]),
              screenshot_block("Gameplay", "05_gameplay",
                               [(305, 40), (460, 35), (975, 40), (380, 650), (780, 650), (330, 80), (500, 560), (290, 342)],
                               ["Score, best, combo", "Wave and hostiles left", "Core integrity",
                                "Lives, hull, energy", "Weapon cards and costs", "Bresenham laser",
                                "Midpoint shield around the core", "Bezier missile in flight"]),
              screenshot_block("Game over", "12_game_over",
                               [(430, 95), (365, 225), (365, 400), (845, 545)],
                               ["Outcome and cause", "Final and best score", "Waves, kills, weapon statistics",
                                "Restart or return to menu"]),
              KeepTogether([P("11. Team contributions", H1),
                            table([["Member", "Planned role", "Actual contribution"]] +
                                  [[blank(m["name"], 16), m["planned_role"],
                                    blank(m["actual_contribution"], 34)] for m in members],
                                  [3.6 * cm, 6.2 * cm, WIDTH - 9.8 * cm], size=8)])]

    out = DOCS / "Technical_Report.pdf"
    document = SimpleDocTemplate(str(out), pagesize=A4, leftMargin=1.6 * cm, rightMargin=1.6 * cm,
                                 topMargin=1.3 * cm, bottomMargin=1.4 * cm,
                                 title="RASTER: Draw to Survive - Technical Report")
    document.build(story, onFirstPage=footer, onLaterPages=footer)
    print(f"wrote {out} ({document.page} pages)")


if __name__ == "__main__":
    build()
