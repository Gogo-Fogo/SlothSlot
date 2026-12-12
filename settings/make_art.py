"""Draw SlothSlot's HOME Menu art and banner sound.

Writes into the folder given as the first argument:
  icon.png          48x48 SMDH icon
  banner_backdrop.png  256x128 dark leafy panel behind the banner sprite
  banner_sprite.png    128x128 sloth-and-card sprite (transparent) that spins on the banner
  banner_front.png     256x128 the two together, for the README
  banner.wav        banner chime, stereo 32000 Hz (HOME plays anything else silent)
  bottom.png        320x240 bottom-screen art for the SlothSlot app
  background.bin    the same, rotated BGR8 as the bottom framebuffer stores it
"""
from pathlib import Path
import math
import struct
import sys
import wave

from PIL import Image, ImageDraw, ImageFilter, ImageFont

FUR = (139, 104, 74)
FUR_DARK = (98, 72, 52)
MASK = (236, 222, 196)
PATCH = (58, 40, 30)
NOSE = (45, 30, 24)
CLAW = (246, 236, 214)
CARD = (214, 219, 226)
CARD_SHADE = (176, 183, 194)
LABEL = (250, 250, 247)
LEAF = (31, 74, 56)
LEAF_LIGHT = (52, 112, 80)


def ellipse_points(cx, cy, rx, ry, angle=0.0, steps=48):
    ca, sa = math.cos(angle), math.sin(angle)
    points = []
    for i in range(steps):
        t = 2 * math.pi * i / steps
        x, y = rx * math.cos(t), ry * math.sin(t)
        points.append((cx + x * ca - y * sa, cy + x * sa + y * ca))
    return points


BG_TOP = (16, 36, 30)
BG_BOTTOM = (7, 19, 16)


def background(size, leaves=True):
    """Dark forest green with a few faint leaves."""
    w, h = size
    col = Image.new("RGB", (1, h))
    for y in range(h):
        k = y / max(1, h - 1)
        col.putpixel((0, y), tuple(round(a + (b - a) * k) for a, b in zip(BG_TOP, BG_BOTTOM)))
    img = col.resize((w, h)).convert("RGBA")
    if leaves:
        layer = Image.new("RGBA", size, (0, 0, 0, 0))
        draw = ImageDraw.Draw(layer)
        unit = min(w, h)
        # (x, y, length, angle) as fractions of the image; fixed so every build draws the same leaves.
        for fx, fy, fl, a in [(0.08, 0.18, 0.34, 0.7), (0.9, 0.12, 0.3, 2.3), (0.82, 0.86, 0.36, -0.5),
                              (0.18, 0.88, 0.28, -2.4), (0.5, 0.04, 0.2, 0.2), (0.97, 0.5, 0.22, 1.7),
                              (0.02, 0.55, 0.22, -1.3), (0.62, 0.95, 0.18, 2.9)]:
            x, y, length = fx * w, fy * h, fl * unit
            draw.polygon(ellipse_points(x, y, length / 2, length * 0.19, a), fill=LEAF_LIGHT + (46,))
            dx, dy = math.cos(a) * length * 0.46, math.sin(a) * length * 0.46
            draw.line((x - dx, y - dy, x + dx, y + dy), fill=BG_BOTTOM + (60,), width=max(1, round(unit * 0.008)))
        img.alpha_composite(layer.filter(ImageFilter.GaussianBlur(unit * 0.004)))
    return img.convert("RGB")


def card(draw, x, y, w, h, label_text=None, font=None):
    r = w * 0.08
    draw.rounded_rectangle((x + w * 0.03, y + h * 0.03, x + w * 1.03, y + h * 1.03), r, fill=(0, 0, 0, 255))
    draw.rounded_rectangle((x, y, x + w, y + h), r, fill=CARD)
    # Notched corner, as on a real card.
    draw.polygon([(x + w * 0.82, y), (x + w, y), (x + w, y + h * 0.16)], fill=CARD_SHADE)
    lx0, ly0, lx1, ly1 = x + w * 0.1, y + h * 0.12, x + w * 0.9, y + h * 0.7
    draw.rounded_rectangle((lx0, ly0, lx1, ly1), w * 0.04, fill=LABEL)
    for i in range(4):
        gx = x + w * (0.3 + i * 0.13)
        draw.rounded_rectangle((gx, y + h * 0.78, gx + w * 0.06, y + h * 0.92), w * 0.02, fill=CARD_SHADE)
    if label_text:
        box = draw.textbbox((0, 0), label_text, font=font, stroke_width=1)
        tw, th = box[2] - box[0], box[3] - box[1]
        draw.text(((lx0 + lx1 - tw) / 2 - box[0], (ly0 + ly1 - th) / 2 - box[1]), label_text,
                  font=font, fill=FUR_DARK, stroke_width=1, stroke_fill=FUR_DARK)
    return (lx0, ly0, lx1, ly1)


def sloth(draw, cx, cy, r):
    """Sloth head centred at (cx, cy) with radius r."""
    draw.polygon(ellipse_points(cx, cy, r * 1.12, r * 0.98), fill=FUR)
    for i in range(-2, 3):
        draw.line((cx + i * r * 0.18, cy - r * 0.98, cx + i * r * 0.24, cy - r * 0.72), fill=FUR_DARK, width=max(1, round(r * 0.07)))
    draw.polygon(ellipse_points(cx, cy + r * 0.12, r * 0.92, r * 0.72), fill=MASK)
    for side in (-1, 1):
        ex, ey = cx + side * r * 0.4, cy + r * 0.04
        draw.polygon(ellipse_points(ex + side * r * 0.1, ey + r * 0.1, r * 0.34, r * 0.19, side * 0.45), fill=PATCH)
        draw.ellipse((ex - r * 0.11, ey - r * 0.11, ex + r * 0.11, ey + r * 0.11), fill=(12, 8, 6))
        draw.ellipse((ex - r * 0.07, ey - r * 0.08, ex - r * 0.01, ey - r * 0.02), fill=(255, 255, 255))
    draw.polygon(ellipse_points(cx, cy + r * 0.3, r * 0.16, r * 0.11), fill=NOSE)
    draw.arc((cx - r * 0.2, cy + r * 0.28, cx + r * 0.2, cy + r * 0.58), 20, 160, fill=NOSE, width=max(1, round(r * 0.06)))


def claws(draw, cx, top, r):
    """Two furry arms with three claws each, hooked over the card's top edge."""
    for side in (-1, 1):
        ax = cx + side * r * 1.05
        draw.polygon(ellipse_points(ax, top - r * 0.05, r * 0.36, r * 0.26), fill=FUR)
        for i in range(3):
            x = ax + (i - 1) * r * 0.2
            draw.rounded_rectangle((x - r * 0.07, top - r * 0.1, x + r * 0.07, top + r * 0.32), r * 0.07, fill=CLAW)


def scene(size, scale, label=None, transparent=False):
    w, h = size[0] * scale, size[1] * scale
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0)) if transparent else background((w, h))
    draw = ImageDraw.Draw(img)
    r = w * 0.27
    head_y = h * 0.33
    card_x, card_y, card_w, card_h = w * 0.16, h * 0.5, w * 0.68, h * 0.46
    sloth(draw, w / 2, head_y, r)
    font = None
    if label:
        font = ImageFont.load_default(size=round(card_w * 0.17))
    card(draw, card_x, card_y, card_w, card_h, label, font)
    claws(draw, w / 2, card_y, r)
    return img.resize(size, Image.LANCZOS)


def banner_backdrop(size=(256, 128), scale=4):
    """The panel behind the spinning sprite: the dark leafy background with rounded corners."""
    w, h = size[0] * scale, size[1] * scale
    img = background((w, h)).convert("RGBA")
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w - 1, h - 1), h * 0.14, fill=255)
    img.putalpha(mask)
    img = img.resize(size, Image.LANCZOS)
    img.putalpha(img.getchannel("A").point(lambda v: 255 if v >= 128 else 0))  # cut-out: RGBA5551 on the 3DS
    return img


def banner_preview(backdrop, sprite):
    img = backdrop.copy()
    s = sprite.resize((116, 116), Image.LANCZOS)
    img.alpha_composite(s, ((img.width - s.width) // 2, (img.height - s.height) // 2))
    return img


def bottom_screen(scale=4):
    """The app's bottom screen: the icon scene with the name under it."""
    w, h = 320 * scale, 240 * scale
    img = background((w, h))
    art = scene((168, 168), scale).resize((168 * scale, 168 * scale), Image.LANCZOS)
    mask = Image.new("L", art.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, art.size[0] - 1, art.size[1] - 1), 24 * scale, fill=255)
    img.paste(art, ((w - art.size[0]) // 2, 14 * scale), mask)
    draw = ImageDraw.Draw(img)
    font = ImageFont.load_default(size=30 * scale)
    text = "SlothSlot"
    box = draw.textbbox((0, 0), text, font=font)
    draw.text(((w - box[2] + box[0]) / 2 - box[0], 192 * scale - box[1]), text, font=font, fill=LABEL)
    return img.resize((320, 240), Image.LANCZOS)


def framebuffer(img):
    """Bottom framebuffer layout: 320 columns of 240 pixels, bottom row first, BGR."""
    px = img.load()
    out = bytearray()
    for x in range(320):
        for y in range(239, -1, -1):
            r, g, b = px[x, y]
            out += bytes((b, g, r))
    return bytes(out)


def chime(path, rate=32000):
    """A soft three-note mallet chime that dies away to silence, so it never cuts or loops audibly.

    Mallet tone: the fundamental plus a quieter overtone at 4x that fades fast, like a marimba bar.
    Notes rise C5-E5-G5 then settle on a quiet C6, each panned a little apart, with a light echo.
    """
    length = int(rate * 2.8)
    left = [0.0] * length
    right = [0.0] * length
    notes = [(0.00, 523.25, 1.00, -0.25), (0.16, 659.25, 0.85, 0.0),
             (0.32, 783.99, 0.80, 0.25), (0.56, 1046.50, 0.55, 0.0)]
    for start, freq, amp, pan in notes:
        s0 = int(start * rate)
        lg, rg = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
        for i in range(length - s0):
            t = i / rate
            attack = min(1.0, t / 0.006)
            body = math.exp(-t * 3.2) * math.sin(2 * math.pi * freq * t)
            ping = 0.22 * math.exp(-t * 14.0) * math.sin(2 * math.pi * freq * 4 * t)
            v = amp * attack * (body + ping)
            left[s0 + i] += v * lg
            right[s0 + i] += v * rg
    for delay, gain in ((0.11, 0.22), (0.23, 0.12)):  # small room
        n = int(delay * rate)
        for i in range(length - 1, n - 1, -1):
            left[i] += gain * right[i - n]
            right[i] += gain * left[i - n]
    peak = max(max(abs(v) for v in left), max(abs(v) for v in right))
    gain = 0.32 / peak
    fade = int(rate * 0.5)
    frames = bytearray()
    for i in range(length):
        f = min(1.0, (length - i) / fade)
        frames += struct.pack("<hh", round(left[i] * gain * f * 32767), round(right[i] * gain * f * 32767))
    with wave.open(str(path), "wb") as out:
        out.setparams((2, 2, rate, 0, "NONE", "not compressed"))
        out.writeframes(bytes(frames))


def ui_layers(work):
    """Separate layers for the app's stereoscopic top screen, packed by tex3ds into ui.t3x.

    ui_bg      the dark gradient, drawn furthest back
    ui_leaves  only the faint leaves, on transparent, a little closer
    ui_sloth   the sloth holding a blank card, on transparent, popping out of the screen
    """
    w, h = 400, 240
    background((w, h), leaves=False).save(work / "ui_bg.png")
    full = background((w * 4, h * 4)).convert("RGBA")
    flat = background((w * 4, h * 4), leaves=False).convert("RGBA")
    # Leaves alone: where the two differ. Rebuild alpha from the difference so they composite back exactly.
    diff = Image.new("RGBA", full.size, (0, 0, 0, 0))
    fp, bp, dp = full.load(), flat.load(), diff.load()
    for y in range(0, full.size[1]):
        for x in range(0, full.size[0]):
            f, b = fp[x, y], bp[x, y]
            if f != b:
                dp[x, y] = LEAF_LIGHT + (min(255, 4 * max(abs(f[i] - b[i]) for i in range(3)) + 30),)
    diff.resize((w, h), Image.LANCZOS).save(work / "ui_leaves.png")
    scene((128, 128), 4, transparent=True).save(work / "ui_sloth.png")


if __name__ == "__main__":
    work = Path(sys.argv[1])
    scene((48, 48), 8).save(work / "icon.png")
    backdrop = banner_backdrop()
    sprite = scene((128, 128), 4, "SlothSlot", transparent=True)
    backdrop.save(work / "banner_backdrop.png")
    sprite.save(work / "banner_sprite.png")
    banner_preview(backdrop, sprite).save(work / "banner_front.png")
    chime(work / "banner.wav")
    bottom = bottom_screen()
    bottom.save(work / "bottom.png")
    ui_layers(work)
