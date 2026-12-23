# The sound sets of the other looks: what art/looksounds.py composes and the
# files committed for it.

import configparser
import json
import os
import shutil
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import looksounds  # noqa: E402
import sounds  # noqa: E402
from test_sounds import _decode  # noqa: E402

# the events each look has a sound of its own for
EVENTS = {
    "desktop-login", "desktop-logout", "notification", "message-new-instant",
    "dialog-error", "dialog-warning", "dialog-question", "device-added",
    "device-removed", "trash-empty", "audio-volume-change", "battery-low",
}
EVERY = [(theme, name) for theme in looksounds.SETS for name in sorted(EVENTS)]


def folder(theme):
    return os.path.join(looksounds.SOUNDS_DIR, theme)


@pytest.fixture(scope="module")
def rendered():
    return {key: looksounds.render(*key) for key in EVERY}


def test_every_set_has_every_event():
    for theme, (table, _, _) in looksounds.SETS.items():
        assert set(table) == EVENTS, theme


def test_sets_sound_different_from_each_other(rendered):
    for name in EVENTS:
        seen = [sounds.render(name if name in sounds.SOUNDS else "bell")]
        seen += [rendered[theme, name] for theme in looksounds.SETS]
        for i, a in enumerate(seen):
            for b in seen[i + 1:]:
                assert len(a) != len(b) or not np.allclose(a, b, atol=0.01), name


def test_level_and_no_click(rendered):
    edge = int(0.005 * sounds.RATE)
    for key, x in rendered.items():
        target = looksounds.LUFS[key[1]]
        lufs = sounds.loudness(x)
        limited = sounds.peak_dbfs(x) >= sounds.PEAK_DBFS - 0.05
        assert sounds.peak_dbfs(x) <= sounds.PEAK_DBFS + 0.01, key
        assert lufs <= target + 0.5, key
        assert lufs >= target - 1.0 or (limited and lufs >= -36), (key, lufs)
        assert abs(x[0]) < 0.01 and np.max(np.abs(x[-edge:])) < 0.01, key
        assert abs(np.mean(x)) < 0.01, key


def test_index_and_files():
    for theme in looksounds.SETS:
        cp = configparser.ConfigParser(interpolation=None)
        cp.optionxform = str
        with open(os.path.join(folder(theme), "index.theme"), encoding="utf-8") as f:
            text = f.read()
        assert text == looksounds.index(theme), theme
        cp.read_string(text)
        assert cp["Sound Theme"]["Inherits"] == "raye"
        stereo = os.path.join(folder(theme), "stereo")
        files = {f[:-4] for f in os.listdir(stereo) if f.endswith(".oga")}
        assert files == EVENTS | set(looksounds.ALIASES), theme
        for alias, target in looksounds.ALIASES.items():
            assert os.readlink(os.path.join(stereo, alias + ".oga")) == target + ".oga"


def test_looks_name_a_set_that_exists():
    looks = os.path.join(sounds.ROOT, "looks")
    for look in ("windows10", "windows7"):
        with open(os.path.join(looks, look, "look.json"), encoding="utf-8") as f:
            assert json.load(f)["sounds"] in looksounds.SETS, look


def test_the_package_ships_every_set():
    with open(os.path.join(sounds.ROOT, "debian", "raye-sound-theme.install")) as f:
        text = f.read()
    for theme in looksounds.SETS:
        assert f"sounds/{theme} usr/share/sounds" in text


@pytest.mark.skipif(not shutil.which("oggdec"), reason="needs oggdec")
def test_committed_files_match_the_code(rendered, tmp_path):
    for (theme, name), x in rendered.items():
        path = os.path.join(folder(theme), "stereo", name + ".oga")
        rate, ch, y = _decode(path, tmp_path)
        assert (rate, ch) == (sounds.RATE, 1), (theme, name)
        assert abs(len(y) - len(x)) <= 1, (theme, name)
        assert sounds.peak_dbfs(y) <= -5.8, (theme, name)
        assert abs(sounds.loudness(y) - sounds.loudness(x)) < 1.0, (theme, name)
