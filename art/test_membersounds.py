# The installed sound sets (sounds/, by elivr6560) against the sets Raye
# composes itself (sounds-own/): same names, same links, safe levels.
#
#   python3 -m pytest art/test_membersounds.py

import os
import shutil

import pytest

np = pytest.importorskip("numpy")
import sounds  # noqa: E402
from test_sounds import _decode  # noqa: E402

SETS = ("raye", "raye-10", "raye-7", "raye-retro")
NEW = os.path.join(sounds.ROOT, "sounds")
OWN = os.path.join(sounds.ROOT, "sounds-own")


def names(root, theme):
    stereo = os.path.join(root, theme, "stereo")
    return {f: os.readlink(os.path.join(stereo, f))
            if os.path.islink(os.path.join(stereo, f)) else None
            for f in os.listdir(stereo)}


@pytest.mark.parametrize("theme", SETS)
def test_same_names_links_and_index(theme):
    assert names(NEW, theme) == names(OWN, theme)
    with open(os.path.join(NEW, theme, "index.theme"), encoding="utf-8") as a, \
            open(os.path.join(OWN, theme, "index.theme"), encoding="utf-8") as b:
        assert a.read() == b.read()


@pytest.mark.skipif(not shutil.which("oggdec"), reason="needs oggdec")
@pytest.mark.parametrize("theme", SETS)
def test_format_length_and_level(theme, tmp_path):
    for name, link in names(NEW, theme).items():
        if link:
            continue
        rate, ch, x = _decode(os.path.join(NEW, theme, "stereo", name), tmp_path)
        _, _, own = _decode(os.path.join(OWN, theme, "stereo", name), tmp_path)
        assert (rate, ch) == (sounds.RATE, 1), name
        longest = 4.0 if name == "desktop-login.oga" else 3.0
        assert 0.05 <= len(x) / rate <= longest, name
        assert sounds.peak_dbfs(x) <= -6.0, name
        assert abs(x[0]) < 0.01 and np.max(np.abs(x[-240:])) < 0.01, name
        # as loud as the sound it replaces; a peaky one may stay quieter
        diff = sounds.loudness(x) - sounds.loudness(own)
        assert -4.0 <= diff <= 1.0, (name, diff)
