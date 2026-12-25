"""The holiday icons: made from today's icons, a hat only where it reads."""
import os
import xml.etree.ElementTree as ET

import holiday
import lib


def test_app_icons_are_current():
    for path, text in holiday.draw().items():
        if path.endswith("raye-eye.svg"):
            continue  # holds a PNG, whose bytes follow the zlib of the machine
        with open(os.path.join(holiday.OUT, path), encoding="utf-8") as fh:
            assert fh.read() == text, f"run art/icons/holiday.py: {path}"


def test_every_file_is_whole_and_wanted():
    found = {os.path.relpath(os.path.join(d, f), holiday.OUT) for d, _, fs in os.walk(holiday.OUT) for f in fs}
    assert found == set(holiday.draw())
    for path in found:
        text = open(os.path.join(holiday.OUT, path), encoding="utf-8").read()
        ET.fromstring(text)
        size = path.split("/")[0]
        assert ("url(#hat)" in text) == (size not in ("16", "22")), path


def test_only_raye_names():
    theme = os.path.join(lib.OUT, "Raye", "apps", "48")
    for name, source in holiday.APPS.items():
        assert os.path.realpath(os.path.join(theme, name + ".svg")).endswith(f"/{source}.svg"), name


def test_a_folder_of_the_themes_for_every_size():
    assert set(os.listdir(holiday.OUT)) == set(lib.HOLIDAY_SIZES)
