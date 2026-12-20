"""Draws the RASTER app icon (neon space chicken) and writes resources/raster.ico.

Dev tool only (needs Pillow):  python tools/make_icon.py [preview_folder]
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFilter

SIZES = [16, 24, 32, 48, 64, 128, 256]
BASE = 1024  # draw large, then downsample for clean edges


def hexc(v, a=255):
    return ((v >> 16) & 255, (v >> 8) & 255, v & 255, a)


def ellipse_pts(cx, cy, rx, ry, n=48):
    import math
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n)]


def glow_layer(draw_fn, blur):
    layer = Image.new("RGBA", (BASE, BASE), (0, 0, 0, 0))
    draw_fn(ImageDraw.Draw(layer))
    return layer.filter(ImageFilter.GaussianBlur(blur))


def render():
    S = BASE
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    # rounded navy tile
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=int(S * 0.2), fill=255)
    bg = Image.new("RGBA", (S, S), hexc(0x050814))
    top = Image.new("RGBA", (S, S), hexc(0x14204A))
    grad = Image.linear_gradient("L").resize((S, S)).transpose(Image.FLIP_TOP_BOTTOM)
    bg = Image.composite(top, bg, grad.point(lambda v: int(v * 0.8)))
    img.paste(bg, (0, 0), mask)

    cyan, violet, pink = hexc(0x00F5FF), hexc(0x7B61FF), hexc(0xFF2E88)
    red, orange, white = hexc(0xFF405C), hexc(0xFF8A66), hexc(0xE5F4FF)

    # violet ring and cyan laser line
    img.alpha_composite(glow_layer(lambda d: d.ellipse([130, 190, 894, 954], outline=violet, width=36), 22))
    d = ImageDraw.Draw(img)
    d.ellipse([130, 190, 894, 954], outline=violet, width=22)
    img.alpha_composite(glow_layer(lambda d2: d2.rectangle([60, 800, 964, 836], fill=cyan), 20))
    d.rectangle([60, 806, 964, 830], fill=cyan)
    d.rectangle([60, 814, 964, 822], fill=white)

    # chicken
    wing = [(120, 520), (280, 440), (400, 500), (390, 650), (300, 720), (210, 700), (150, 620)]
    d.polygon(wing, fill=hexc(0xC02040), outline=pink)
    d.polygon([(S - x, y) for x, y in wing], fill=hexc(0xC02040), outline=pink)
    for pts in (wing, [(S - x, y) for x, y in wing]):
        d.line(pts + [pts[0]], fill=pink, width=14, joint="curve")
    body = ellipse_pts(512, 600, 250, 230)
    d.polygon(body, fill=red)
    d.line(body + [body[0]], fill=hexc(0xFF8FA0), width=16, joint="curve")
    d.polygon(ellipse_pts(512, 680, 130, 110), fill=hexc(0xD02E4C))
    head = ellipse_pts(512, 380, 190, 170)
    d.polygon(head, fill=red)
    d.line(head + [head[0]], fill=hexc(0xFF8FA0), width=16, joint="curve")
    comb = [(380, 250), (370, 130), (450, 190), (512, 90), (574, 190), (654, 130), (644, 250)]
    d.polygon(comb, fill=pink)
    d.line(comb, fill=hexc(0xFFB0D0), width=10, joint="curve")
    d.polygon([(440, 440), (584, 440), (512, 560)], fill=orange)  # beak
    d.polygon([(500, 560), (524, 560), (512, 610)], fill=pink)
    for ex in (430, 594):  # big eyes
        d.ellipse([ex - 62, 310, ex + 62, 440], fill=white)
        d.ellipse([ex - 28, 360, ex + 28, 426], fill=hexc(0x050814))
        d.ellipse([ex - 38, 334, ex - 10, 362], fill=(255, 255, 255, 255))
    for fx in (420, 604):  # feet
        d.line([(fx, 820), (fx, 880)], fill=orange, width=18)
        for tx in (-50, 0, 50):
            d.line([(fx, 880), (fx + tx, 925)], fill=orange, width=16)
    return img


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "resources", "raster.ico")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    big = render()
    frames = [big.resize((s, s), Image.LANCZOS) for s in SIZES]
    frames[-1].save(out, format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
    print("wrote", os.path.normpath(out))
    if len(sys.argv) > 1:  # optional: folder for PNG previews
        for s in (256, 32):
            big.resize((s, s), Image.LANCZOS).save(os.path.join(sys.argv[1], "icon_%d.png" % s))


if __name__ == "__main__":
    main()
