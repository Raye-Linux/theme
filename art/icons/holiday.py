#!/usr/bin/env python3
"""The Raye icons with a Christmas hat, drawn from the normal ones into
icons/holiday/<size>. They are no part of the icon themes: raye-holiday-icons
(shell/holidayicons) shows them on the days of christmasdates.js, through the
folders HOLIDAY of the themes' index. Where the hat would only be a red spot
the normal icon stays: under 24 pixels for the logo, 32 for the apps.

    python3 art/icons/holiday.py
"""
import base64
import io
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(REPO, "icons", "holiday")
HAT = os.path.join(REPO, "shell/plasmoids/org.raye.start/contents/ui/christmashat.svg")
LOGO = os.path.join(REPO, "assets/icons")
# file name -> the drawing it is made from
APPS = {
    "system-file-manager": "system-file-manager", "org.raye.files": "system-file-manager",
    "system-software-install": "system-software-install", "org.raye.store": "system-software-install",
    "system-software-update": "system-software-update", "org.raye.update": "system-software-update",
    "preferences-system": "preferences-system",
    "raye-installer": "raye-installer", "org.raye.installer": "raye-installer",
}
APP_SIZES = ("32", "48", "scalable")
LOGO_SIZES = ("24", "32", "48", "scalable")
# the logo as it is: a folder with only a hat at 24 would be used for 16 too
PLAIN_LOGO_SIZES = ("16", "22")
KEEP = 0.86  # what the icon keeps of its size, to leave the hat room


def inner(svg: str) -> str:
    return re.sub(r"^<svg[^>]*>|</svg>\s*$", "", svg.strip())


def hat(x: float, y: float, width: float, turn: float) -> str:
    """The hat, its top left at (x, y), turned about its middle."""
    with open(HAT, encoding="utf-8") as fh:
        art = inner(fh.read()).replace('id="r"', 'id="hat"').replace("url(#r)", "url(#hat)")
    s = width / 200
    return f'<g transform="translate({x:.3f} {y:.3f}) scale({s:.4f}) rotate({turn} 100 80)">{art}</g>'


def page(n: int, body: str) -> str:
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
            f'width="{n}" height="{n}" viewBox="0 0 {n} {n}">{body}</svg>\n')


def app(name: str, size: str) -> str:
    n = lib.px_of(size)
    with open(os.path.join(lib.OUT, "Raye", "apps", size, name + ".svg"), encoding="utf-8") as fh:
        art = inner(fh.read())
    return page(n, f'<g transform="translate(0 {n * (1 - KEEP):.3f}) scale({KEEP})">{art}</g>'
                + hat(n * 0.49, n * 0.02, n * 0.46, 18))


def logo_image(px: float) -> str:
    """The logo as a picture of twice px: sharp at 100 and at 200 %."""
    from PIL import Image
    n = round(px * 2)
    with Image.open(os.path.join(LOGO, "raye-eye-512.png")) as im:
        small = im.convert("RGBA").resize((n, n), Image.LANCZOS)
    buf = io.BytesIO()
    small.save(buf, "PNG", optimize=True)
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()


def logo(size: str, with_hat: bool) -> str:
    n = lib.px_of(size)
    w = n * KEEP if with_hat else n
    body = (f'<image x="{(n - w) / 2:.3f}" y="{n - w:.3f}" width="{w:.3f}" height="{w:.3f}" '
            f'xlink:href="{logo_image(w if size != "scalable" else 128)}"/>')
    return page(n, body + (hat(n * 0.265, 0, n * 0.5, 0) if with_hat else ""))


def draw() -> dict[str, str]:
    """relative path -> file."""
    out = {f"{sd}/{name}.svg": app(src, sd) for sd in APP_SIZES for name, src in APPS.items()}
    out.update({f"{sd}/raye-eye.svg": logo(sd, True) for sd in LOGO_SIZES})
    out.update({f"{sd}/raye-eye.svg": logo(sd, False) for sd in PLAIN_LOGO_SIZES})
    return out


def main() -> None:
    for path, text in draw().items():
        full = os.path.join(OUT, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="utf-8") as fh:
            fh.write(text)


if __name__ == "__main__":
    main()
