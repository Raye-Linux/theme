# SPDX-License-Identifier: GPL-3.0-or-later
"""run.sh mounts over /run: it may only do so in a mount namespace of its own.

Only the lines before the first mount are run here, with stand-ins for
readlink and unshare, so nothing is ever mounted."""
import os
import subprocess
from pathlib import Path

import pytest

RUN = Path(__file__).with_name("run.sh").read_text()


def guard():
    start = RUN.index('mkdir -p "$out"\n') + len('mkdir -p "$out"\n')
    return RUN[start:RUN.index("work=$(mktemp")]


def run(tmp_path, own_namespace, marked=False):
    for name, body in (
        ("unshare", "echo unshared\n"),
        ("readlink", 'case $1 in */1/*) echo first ;; *) echo %s ;; esac\n'
         % ("own" if own_namespace else "first")),
    ):
        stub = tmp_path / name
        stub.write_text("#!/bin/sh\n" + body)
        stub.chmod(0o755)
    env = {"PATH": f"{tmp_path}:{os.environ['PATH']}"}
    if marked:
        env["RAYE_PLYMOUTH_NS"] = "1"
    script = "set -eu\nout=/nonexistent sizes=\n" + guard() + "echo mounts-next\n"
    return subprocess.run(["sh", "-c", script], env=env, capture_output=True, text=True)


def test_the_first_namespace_is_left_before_any_mount(tmp_path):
    assert run(tmp_path, own_namespace=False).stdout == "unshared\n"


def test_it_stops_when_leaving_did_not_work(tmp_path):
    done = run(tmp_path, own_namespace=False, marked=True)
    assert done.returncode != 0 and done.stdout == ""


def test_in_its_own_namespace_it_goes_on(tmp_path):
    assert run(tmp_path, own_namespace=True).stdout == "mounts-next\n"


def test_nothing_is_mounted_before_the_guard():
    before = RUN[:RUN.index("work=$(mktemp")]
    assert not [line for line in before.splitlines() if line.lstrip().startswith("mount ")]
