"""The start screen makes every PC write its start file again. Without raye-system's
check, a full /boot cut that file and the PC could not start: such a raye-system
is replaced first. Two lines of versions are out, and 1.0.48.1.1 (fixed) sorts
below 1.0.53.1 (not fixed), so the versions are named one by one."""
import os
import re
import subprocess

CONTROL = os.path.join(os.path.dirname(__file__), "..", "..", "debian", "control")
OPERATORS = {"<<": "lt", "=": "eq"}


def broken(version):
    text = open(CONTROL, encoding="utf-8").read()
    part = next(p for p in text.split("\n\n") if p.startswith("Package: plymouth-theme-raye\n"))
    found = re.search(r"^Breaks: (.*(?:\n .*)*)", part, re.M)
    rules = re.findall(r"raye-system \((<<|=) ([^)]+)\)", found.group(1)) if found else []
    return any(subprocess.run(["dpkg", "--compare-versions", version, OPERATORS[op], than], check=False).returncode == 0
               for op, than in rules)


def test_versions_without_the_check_go_first():
    for version in ("1.0.47", "1.0.48", "1.0.48.1", "1.0.48.2", "1.0.52", "1.0.53", "1.0.53.1"):
        assert broken(version), version


def test_versions_with_the_check_stay():
    for version in ("1.0.48.1.1", "1.0.48.3", "1.0.53.2", "1.0.57", "1.1.0~dev13"):
        assert not broken(version), version
