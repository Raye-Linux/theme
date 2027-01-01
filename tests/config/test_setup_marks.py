# SPDX-License-Identifier: GPL-3.0-or-later
"""config/setup-marks: every mark the scripts of the first sign-in leave is
in the list, so that a reset of the settings gives what a new account has."""
import re
from pathlib import Path

TOP = Path(__file__).resolve().parents[2]
LIST = (TOP / "config/setup-marks").read_text().splitlines()
TAKEN = {line for line in LIST if line and not line.startswith("#")}
STAYS = {m[1] for line in LIST if (m := re.match(r"# stays ([^ :]+):", line))}
SCRIPTS = ["config/raye-shortcut-defaults", "session/raye-tray-defaults", "session/raye-first-login.sh",
           "shell/kwin/org.raye.snap/relay/main.cpp"]


def marks(script):
    text = (TOP / script).read_text()
    found = set(re.findall(r"^\s*\w+=\$state/([\w-]+)$", text, re.M))
    found |= set(re.findall(r"^\w+=\$\{XDG_STATE_HOME:-\$HOME/\.local/state\}/raye/([\w-]+)$", text, re.M))
    found |= set(re.findall(r'stateDir \+ u"/([\w-]+)"_s', text))
    return {f"raye/{name}" for name in found}


def test_every_mark_is_in_the_list():
    for script in SCRIPTS:
        assert marks(script), script
        assert marks(script) <= TAKEN | STAYS, script


def test_names_stay_under_the_state_folder():
    for name in TAKEN | STAYS:
        assert not name.startswith("/") and ".." not in name.split("/"), name
