"""The Christmas hat of the boot screen: its days, and what it draws."""

import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).parent))
import render_frames as rf  # noqa: E402
from plyscript import Plymouth  # noqa: E402

REPO = Path(__file__).resolve().parents[2]
THEME = REPO / "plymouth" / "raye"
DATES = REPO / "shell/plasmoids/org.raye.start/contents/ui/christmasdates.js"
CHOOSER = REPO / "initramfs/scripts/init-top/raye-christmas"
MONTREAL = "EST5EDT,M3.2.0,M11.1.0"


def theme_dir(tmp_path: Path, dates: str | None = None) -> Path:
    d = tmp_path / "theme"
    d.mkdir()
    shutil.copy(THEME / "hat.png", d)
    (d / "christmasdates.js").write_text(DATES.read_text() if dates is None else dates)
    return d


def choose(d: Path, day: str, tmp_path: Path, rtc: str | None = None) -> list[str]:
    """Runs the boot script with a PC clock that says day."""
    b = tmp_path / "bin"
    b.mkdir(exist_ok=True)
    (b / "date").write_text(f'#!/bin/sh\necho "$TZ" > "{tmp_path}/tz"\necho "{day}"\n')
    (b / "date").chmod(0o755)
    clock = tmp_path / "rtc"
    clock.write_text((rtc or "") + "\n")
    r = subprocess.run(["sh", str(CHOOSER)], capture_output=True, text=True, check=False,
                       env={"PATH": f"{b}:/usr/bin:/bin", "RAYE_THEME_DIR": str(d), "RAYE_RTC": str(clock)})
    assert (r.returncode, r.stdout, r.stderr) == (0, "", "")
    return sorted(p.name for p in d.glob("hat-*.png"))


@pytest.mark.parametrize("day,picture", [
    ("20261223", None), ("20261224", "christmas"), ("20261226", "christmas"),
    ("20261227", "holidays"), ("20261230", "holidays"),
    ("20261231", "new-year"), ("20270101", "new-year"),
    ("20270102", None),
    # a PC clock that is wrong, and the next Christmas without an update
    ("19700101", None), ("20000101", None), ("20991225", None), ("20271225", None),
])
def test_the_days_of_the_hat(tmp_path, day, picture):
    assert choose(theme_dir(tmp_path), day, tmp_path) == ([f"hat-{picture}.png"] if picture else [])


def test_the_hardware_clock_when_there_is_no_date_program(tmp_path):
    d = theme_dir(tmp_path)
    assert choose(d, "", tmp_path, rtc="2027-01-02") == []
    assert choose(d, "", tmp_path, rtc="") == []
    assert choose(d, "", tmp_path, rtc="2026-12-28") == ["hat-holidays.png"]


@pytest.mark.parametrize("dates", ["", "const first = soon\n", "const first = 20261224\n"])
def test_dates_that_cannot_be_read_show_no_hat(tmp_path, dates):
    assert choose(theme_dir(tmp_path, dates), "20261225", tmp_path) == []


def test_the_days_are_those_of_the_time_zone_of_the_pc(tmp_path):
    d = theme_dir(tmp_path)
    (d / "time-zone").write_text(MONTREAL + "\n")
    choose(d, "20261225", tmp_path)
    assert (tmp_path / "tz").read_text().strip() == MONTREAL


def test_no_hat_picture_no_hat(tmp_path):
    d = theme_dir(tmp_path)
    (d / "hat.png").unlink()
    assert choose(d, "20261225", tmp_path) == []


def test_both_sides_read_one_file():
    install = (REPO / "debian/plymouth-theme-raye.install").read_text().splitlines()
    assert f"{DATES.relative_to(REPO)} usr/share/plymouth/themes/raye" in install
    text = DATES.read_text()
    for name in ("first", "last", "holidays", "newYear"):
        assert re.search(rf"^const {name} = \d{{8}}$", text, re.M), name


# ---- what the screen draws ----

def screen(tmp_path: Path, picture: str | None, size=(1920, 1080)) -> Plymouth:
    d = tmp_path / "raye"
    shutil.copytree(THEME, d)
    if picture:
        (d / f"hat-{picture}.png").symlink_to("hat.png")
    return Plymouth(rf.script_text(), d, [size], mode="boot")


def hat(p: Plymouth) -> float:
    return p.globals["hat_sprite"].opacity if p.globals["hat"] else 0


def greeting(p: Plymouth) -> float:
    g = p.globals.get("greeting")
    return g["sprite"].opacity if g and g.get("sprite") else 0


def test_without_the_picture_the_screen_is_the_usual_one(tmp_path):
    p = screen(tmp_path, None)
    p.frames(200)
    assert hat(p) == 0 and greeting(p) == 0


@pytest.mark.parametrize("picture,words", [("christmas", "Merry Christmas"), ("holidays", "Happy holidays"),
                                           ("new-year", "Happy New Year")])
def test_the_hat_lands_with_its_words(tmp_path, picture, words):
    p = screen(tmp_path, picture)
    p.frames(100)
    assert hat(p) == 0 and greeting(p) == 0
    p.frames(140)
    assert hat(p) == 1 and greeting(p) == 1
    assert p.globals["greeting_text"] == words


def test_a_short_start_has_the_hat_at_once_and_no_words(tmp_path):
    p = screen(tmp_path, "christmas")
    p.frames(40)
    p.message("raye:handoff")
    assert hat(p) == 1 and greeting(p) == 0


def dots(p: Plymouth) -> int:
    return sum(1 for b in p.globals["bullet"].values() if b)


@pytest.mark.parametrize("picture", [None, "christmas"])
def test_the_password_field_shows_a_dot_for_each_character(tmp_path, picture):
    p = screen(tmp_path, picture)
    p.frames(400)
    for count in (0, 1, 5, 11, 0):
        p.callback("DisplayPassword", "Please unlock disk", float(count))
        p.frames(5)
        assert dots(p) == count


def test_the_disk_password_hides_the_words(tmp_path):
    p = screen(tmp_path, "christmas")
    p.frames(240)
    p.callback("DisplayPassword", "Please unlock disk", 0.0)
    p.frames(2)
    assert greeting(p) == 0


@pytest.mark.parametrize("size", [(1366, 768), (1024, 768), (800, 600)])
def test_the_hat_stays_on_a_small_screen(tmp_path, size):
    p = screen(tmp_path, "christmas", size)
    p.frames(240)
    p.callback("DisplayPassword", "Please unlock disk", 0.0)
    p.frames(90)
    assert hat(p) == 1 and p.globals["hat_sprite"].y >= 0


def test_no_room_above_the_logo_no_hat(tmp_path):
    p = screen(tmp_path, "christmas")
    p.frames(240)
    p.call(p.globals["hat_draw"], [240.0, 900.0, 5.0])
    assert hat(p) == 0


# ---- a new screen size after the start file is gone ----

NEW_SIZES = [[(800, 600)], [(1024, 768)], [(1366, 768)], [(1920, 1080)], [(2560, 1440)], [(3840, 2160)],
             [(1366, 768), (1920, 1080)], [(3840, 2160), (1280, 800)]]


def hats_seen(p: Plymouth) -> list:
    """What shows above the logo's own pictures (they end at 3)."""
    return [s for s in p.live_sprites() if s.z == 4 and s.img is not None and s.opacity > 0]


def change_screens(p: Plymouth, tmp_path: Path, sizes) -> None:
    """The real system has no hat-christmas.png: only the start file does."""
    (tmp_path / "raye" / "hat-christmas.png").unlink()
    p.set_screens(sizes)
    p.frames(90)


@pytest.mark.parametrize("state", ["start", "password", "updates"])
@pytest.mark.parametrize("sizes", NEW_SIZES, ids=lambda s: "+".join(f"{w}x{h}" for w, h in s))
def test_the_hat_stays_on_the_logo_when_the_screen_changes_size(tmp_path, sizes, state):
    p = screen(tmp_path, "christmas", (1280, 800))
    p.frames(240)
    if state == "password":
        p.callback("DisplayPassword", "Please unlock disk", 3.0)
    elif state == "updates":
        p.message("raye:mode:updates")
        p.callback("SystemUpdate", 96.0)
    change_screens(p, tmp_path, sizes)
    (seen,) = hats_seen(p)
    top, u = p.globals["piece_sprite"][0], p.globals["u"]
    assert abs(seen.x - (top.x + (164 - 90) * u)) <= 2 and abs(seen.y - (top.y - 64 * u)) <= 2
    assert abs(seen.img.pil.width - 196 * u) <= 1


def test_no_hat_after_a_new_size_when_there_was_none(tmp_path):
    p = screen(tmp_path, None, (1280, 800))
    p.frames(240)
    p.set_screens([(1920, 1080)])
    p.frames(90)
    assert hats_seen(p) == []
