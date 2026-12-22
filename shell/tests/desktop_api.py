#!/usr/bin/python3
"""raye-shell still has what lib/data/desktop-api promises to Raye Desktop.
  desktop_api.py <shell folder> <debian/control>"""
import pathlib
import re
import sys

shell, control = map(pathlib.Path, sys.argv[1:3])
DEFINED = r"^\s*(?:(?:default |required |readonly )*property \S+|signal|function) (\w+)"
wrong = []


def names_of(file):
    """What a QML file or a C++ class offers, its Raye base type included."""
    text = file.read_text()
    if file.suffix == ".h":
        return set(re.findall(r"\w+", re.sub(r"//.*", "", text)))
    names = set(re.findall(DEFINED, text, re.M))
    root = re.search(r"^([A-Z]\w+) \{", text, re.M)
    for folder in (file.parent, shell / "lib/qml"):
        base = folder / f"{root[1]}.qml" if root else None
        if base and base.exists() and base != file:
            return names | names_of(base)
    return names


def asked_in(folder):
    names = set()
    for file in folder.rglob("*"):
        # main.qml is Plasma's side: it has its own controller
        if file.suffix not in (".qml", ".js") or file.name == "main.qml":
            continue
        text = re.sub(r"(?<!:)//.*", "", file.read_text())
        guarded = set(re.findall(r"typeof [\w.]*controller\.(\w+)", text))
        asked = re.findall(r"\bcontroller\.(\w+)", text) + re.findall(r'\bonWindow\([^,]+, "(\w+)"\)', text)
        names |= {f"{name}?" if name in guarded else name for name in asked}
    return names


number = None
for line in (shell / "lib/data/desktop-api").read_text().splitlines():
    kind, *rest = line.split() or [""]
    if kind == "interface":
        number = rest[0]
    elif kind == "give":
        file = shell / rest[0]
        if not file.exists():
            wrong.append(f"{rest[0]} is gone")
        else:
            wrong += [f"{rest[0]} has no {name} any more" for name in rest[1:] if name not in names_of(file)]
    elif kind == "ask":
        asked = asked_in(shell / rest[0])
        listed = set(rest[1:])
        wrong += [f"{rest[0]} asks for controller.{name}, not in the list" for name in sorted(asked - listed)]
        wrong += [f"{rest[0]} does not ask for controller.{name}: take it off the list" for name in sorted(listed - asked)]
if f"raye-shell-api-{number}" not in re.findall(r"raye-shell-api-\d+", control.read_text()):
    wrong.append(f"debian/control does not provide raye-shell-api-{number}")
print("\n".join(wrong) or f"interface {number}: complete")
if wrong:
    print("See the top of shell/lib/data/desktop-api: does the interface need a new number?")
sys.exit(bool(wrong))
