#!/usr/bin/env python3
"""Make the HOME menu icons (256x256 JPEG) for the Deus Ex NSPs from the game's own
manual cover.

    make_icon.py [--game deusex/game] [--out deusex/nsp]

Writes icon.jpg (the game) and icon-setup.jpg (the same picture with a SETUP band).
The cover is the right half of Manual/Manual Cover v.5.pdf in the GOG version:
the logo over JC Denton. The PDF is drawn with macOS's Quick Look (qlmanage).
Needs Pillow. The icons are made from the player's own copy of the game and are not
part of the repository.
"""
import argparse, os, subprocess, sys, tempfile

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COVER = os.path.join("Manual", "Manual Cover v.5.pdf")
SIZE = 2800            # the drawing's width; the cover is its right half
# the square cut from the right half, as fractions of the page width: left, top, side
CROP = (0.5, 0.26, 0.5)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=os.path.join(HERE, "game"))
    ap.add_argument("--out", default=os.path.join(HERE, "nsp"))
    a = ap.parse_args()

    pdf = os.path.join(a.game, COVER)
    if not os.path.isfile(pdf):
        sys.exit(f"нет {pdf}")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["qlmanage", "-t", "-s", str(SIZE), "-o", tmp, pdf], check=True, capture_output=True)
        page = Image.open(os.path.join(tmp, os.path.basename(pdf) + ".png")).convert("RGB")
    w = page.width
    left, top, side = (round(f * w) for f in CROP)
    icon = page.crop((left, top, left + side, top + side)).resize((256, 256), Image.LANCZOS)
    os.makedirs(a.out, exist_ok=True)
    game = os.path.join(a.out, "icon.jpg")
    icon.save(game, "JPEG", quality=92)
    print(f"иконка: {game} ({os.path.getsize(game)} байт)")

    setup = icon.convert("RGBA")
    band = Image.new("RGBA", setup.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(band)
    draw.rectangle((0, 188, 256, 240), fill=(20, 60, 130, 225))
    font = ImageFont.load_default(size=38)
    width = draw.textlength("SETUP", font=font)
    draw.text(((256 - width) / 2, 193), "SETUP", font=font, fill=(255, 255, 255, 255))
    setup = Image.alpha_composite(setup, band).convert("RGB")
    path = os.path.join(a.out, "icon-setup.jpg")
    setup.save(path, "JPEG", quality=92)
    print(f"иконка настройки: {path} ({os.path.getsize(path)} байт)")


if __name__ == "__main__":
    main()
