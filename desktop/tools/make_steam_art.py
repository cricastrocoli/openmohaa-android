#!/usr/bin/env python3
"""Steam library art for "Add to Steam" (assets/steam/*.png): the launcher's medal and title on
its olive background. Original art only, nothing from the game.

    python3 desktop/tools/make_steam_art.py
"""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
D = os.path.join(HERE, "..")
OUT = os.path.join(D, "assets", "steam")
MEDAL = Image.open(os.path.join(D, "assets", "medal.png")).convert("RGBA")
BOLD = os.path.join(D, "third_party", "fonts", "NotoSans-Bold.ttf")
INK, GOLD, BG, BG2 = (236, 231, 214), (201, 164, 92), (14, 16, 12), (40, 44, 32)


def background(w, h):
    img = Image.new("RGB", (w, h), BG)
    glow = Image.new("L", (w, h), 0)
    ImageDraw.Draw(glow).ellipse((w * 0.1, h * 0.05, w * 0.9, h * 0.95), fill=255)
    glow = glow.filter(ImageFilter.GaussianBlur(min(w, h) * 0.25))
    img.paste(Image.new("RGB", (w, h), BG2), (0, 0), glow)
    return img.convert("RGBA")


def medal(img, cx, cy, size):
    m = MEDAL.resize((size, size), Image.LANCZOS)
    img.alpha_composite(m, (int(cx - size / 2), int(cy - size / 2)))


def text(img, cx, y, s, size, color, spacing=0.0):
    f = ImageFont.truetype(BOLD, size)
    d = ImageDraw.Draw(img)
    widths = [d.textlength(c, font=f) for c in s]
    total = sum(widths) + spacing * size * (len(s) - 1)
    x = cx - total / 2
    for c, w in zip(s, widths):
        d.text((x, y), c, font=f, fill=color)
        x += w + spacing * size


def title(img, cx, y, size, tag=True):
    text(img, cx, y, "OpenMoHAA", size, INK)
    if tag:
        text(img, cx, y + size * 1.35, "STEAM DECK", int(size * 0.32), GOLD, 0.25)


os.makedirs(OUT, exist_ok=True)
# Portrait capsule 600x900
img = background(600, 900)
medal(img, 300, 340, 300)
title(img, 300, 540, 84)
img.convert("RGB").save(os.path.join(OUT, "capsule.png"))
# Header 460x215
img = background(460, 215)
medal(img, 80, 107, 120)
f = ImageFont.truetype(BOLD, 40)
ImageDraw.Draw(img).text((158, 68), "OpenMoHAA", font=f, fill=INK)
text(img, 158 + ImageDraw.Draw(img).textlength("OpenMoHAA", font=f) / 2, 124, "STEAM DECK", 14, GOLD, 0.25)
img.convert("RGB").save(os.path.join(OUT, "header.png"))
# Hero 1920x620 (no title: Steam draws the logo over it)
img = background(1920, 620)
m = MEDAL.resize((900, 900), Image.LANCZOS)
faded = Image.new("RGBA", m.size)
faded = Image.blend(faded, m, 0.18)
img.alpha_composite(faded, (1180, -140))
img.convert("RGB").save(os.path.join(OUT, "hero.png"))
# Logo, transparent, 300 high and as wide as the medal and title need (the title used to run
# past an 800 wide picture, and Steam showed it cut)
f = ImageFont.truetype(BOLD, 100)
title_w = ImageDraw.Draw(Image.new("RGBA", (1, 1))).textlength("OpenMoHAA", font=f)
img = Image.new("RGBA", (int(250 + title_w + 20), 300), (0, 0, 0, 0))
medal(img, 120, 150, 210)
ImageDraw.Draw(img).text((250, 70), "OpenMoHAA", font=f, fill=INK)
img.save(os.path.join(OUT, "logo.png"))
# Icon 256x256
MEDAL.resize((256, 256), Image.LANCZOS).save(os.path.join(OUT, "icon.png"))
print("ok")
