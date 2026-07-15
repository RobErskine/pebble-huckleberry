#!/usr/bin/env python3
"""Generate Huckleberry's app icons from the berry-and-leaves logo: a 25x25
white menu icon (transparent) for the launcher, and 80/144 marketing icons
(the colored logo on a white rounded square)."""
import os
from PIL import Image, ImageDraw

BERRY = (53, 182, 206, 255)   # cyan berry
LEAF = (196, 214, 46, 255)    # chartreuse leaves
WHITE = (255, 255, 255, 255)


def draw_logo(size, berry, leaf, bg=None, bg_radius=0):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if bg is not None:
        d.rounded_rectangle([0, 0, size - 1, size - 1], radius=bg_radius, fill=bg)

    s = size / 25.0

    # A single leaf drawn vertically on its own canvas, then rotated + pasted so
    # the two leaves form the logo's upward V.
    def make_leaf():
        lw, lh = max(5, int(6.5 * s)), max(11, int(17 * s))
        t = Image.new("RGBA", (lw, lh), (0, 0, 0, 0))
        dt = ImageDraw.Draw(t)
        dt.ellipse([1, 1, lw - 2, lh - 2], fill=leaf)  # long thin oval = leaf
        return t

    leafimg = make_leaf()
    r_leaf = leafimg.rotate(-45, expand=True, resample=Image.BICUBIC)
    l_leaf = leafimg.rotate(45, expand=True, resample=Image.BICUBIC)

    cx = 12.5 * s
    base_y = int(0.3 * s)
    # Right leaf tips up-right; left leaf tips up-left; bases meet near center.
    img.alpha_composite(r_leaf, (int(cx - r_leaf.width * 0.15), base_y))
    img.alpha_composite(l_leaf, (int(cx - l_leaf.width * 0.85), base_y))

    # Berry: circle in the lower-center.
    br = 7.2 * s
    bcx, bcy = 12.5 * s, 17.4 * s
    d.ellipse([bcx - br, bcy - br, bcx + br, bcy + br], fill=berry)
    return img


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    img_dir = os.path.join(here, "resources", "images")
    os.makedirs(img_dir, exist_ok=True)

    # Launcher menu icon: white silhouette, transparent background.
    menu = draw_logo(25, berry=WHITE, leaf=WHITE)
    menu.save(os.path.join(img_dir, "menu_icon.png"))

    # A larger white silhouette preview for visual verification.
    draw_logo(120, berry=WHITE, leaf=WHITE, bg=(40, 40, 40, 255), bg_radius=20) \
        .save(os.path.join(here, "menu_icon_preview.png"))

    # Marketing icons: colored logo on white rounded square.
    draw_logo(80, BERRY, LEAF, bg=WHITE, bg_radius=16).save(os.path.join(here, "icon_80.png"))
    draw_logo(144, BERRY, LEAF, bg=WHITE, bg_radius=28).save(os.path.join(here, "icon_144.png"))

    print("wrote menu_icon.png, menu_icon_preview.png, icon_80.png, icon_144.png")


if __name__ == "__main__":
    main()
