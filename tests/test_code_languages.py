# SPDX-License-Identifier: GPL-3.0-or-later
"""Words kept in code, not in .po files, exist in all of Raye's languages.

    python3 -m pytest -q tests/test_code_languages.py

The files are searched, not listed: a language map in QML, JavaScript or
Python, a `case` on the locale in a shell script, Name[xx] in a desktop
file or in metadata, xml:lang in the MIME types, and the boot screen's
strings-* files. Where one has French, it needs the other languages too,
and every key its English has.
"""
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANGUAGES = ["de", "es", "fr", "hu", "it", "pt_BR", "ru", "uk"]
SKIP = {".git", "po", "tests", "test", "debian", "work", "out", "__pycache__",
        ".pytest_cache", "third-party"}
INI = (".desktop", ".desktop.in", ".directory", ".colors", ".colorscheme",
       ".themerc", ".theme", ".profile")


def files():
    for path in sorted(ROOT.rglob("*")):
        rel = path.relative_to(ROOT)
        if not path.is_file() or any(p in SKIP or p.startswith(("build", "obj-")) for p in rel.parts[:-1]):
            continue
        if not path.name.startswith("test_"):
            yield path


def read(path):
    try:
        return path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return ""


def name(path):
    return str(path.relative_to(ROOT))


# --- object literals of QML, JavaScript and Python -------------------------

def tokens(text, python):
    comment = r"#[^\n]*" if python else r"//[^\n]*|/\*.*?\*/"
    string = r'""".*?"""|\'\'\'.*?\'\'\'|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|`(?:\\.|[^`\\])*`'
    # a slash after one of these starts a regular expression, not a division
    regex = r"" if python else r"|(?P<regex>(?<=[(,=:\[!&|?;{}])[ \t]*/(?![/*])(?:\\.|\[(?:\\.|[^\]\\\n])*\]|[^/\\\n])+/)"
    pattern = "(?P<comment>%s)|(?P<string>%s)%s|(?P<word>\\w+)|(?P<punct>\\S)" % (comment, string, regex)
    for m in re.finditer(pattern, text, re.S):
        if m.lastgroup != "comment":
            yield m.lastgroup, m.group()


def objects(text, python=False):
    """Every {...} as a dict: key -> the object it holds, or None."""
    found, stack, last, pending = [], [], None, None
    for kind, value in tokens(text, python):
        if value == "{":
            obj = {}
            if pending is not None and stack:
                stack[-1][pending] = obj
            found.append(obj)
            stack.append(obj)
            last = pending = None
        elif value == "}":
            if stack:
                stack.pop()
            last = pending = None
        elif value == ":" and last is not None and stack:
            stack[-1].setdefault(last, None)
            pending, last = last, None
        elif value == "(" and pending is not None:
            continue
        else:
            last = value.strip("\"'") if kind in ("word", "string") else None
            pending = None
    return found


def map_problems(obj):
    have = set(obj) | ({"pt_BR"} if "pt" in obj else set())
    problems = ["no %s" % lang for lang in LANGUAGES if lang not in have]
    english = obj.get("en")
    if english:
        for lang in LANGUAGES:
            table = obj.get(lang)
            if table is not None:
                problems += ["%s lacks %s" % (lang, k) for k in sorted(set(english) - set(table))]
    return problems


def code_maps():
    for path in files():
        if path.suffix in (".qml", ".js", ".py"):
            text = read(path)
            if re.search(r"\bfr\b", text):
                for obj in objects(text, path.suffix == ".py"):
                    if "fr" in obj:
                        yield path, obj


def test_the_search_finds_the_known_maps():
    found = {name(path) for path, _ in code_maps()}
    for known in ("signin/org/raye/signin/Strings.qml", "lockscreen/hints.js",
                  "qml/org/raye/ui/InfoBar.qml", "qml/org/raye/ui/Switch.qml",
                  "sddm/raye/NameField.qml", "session/polkit/qml/Prompt.qml"):
        assert known in found


def test_code_maps_have_every_language_and_key():
    problems = ["%s: %s" % (name(path), p) for path, obj in code_maps() for p in map_problems(obj)]
    assert not problems, "\n".join(problems)


def test_the_sign_in_screens_pick_every_language():
    text = read(ROOT / "signin/org/raye/signin/Strings.qml")
    listed = re.search(r"property var languages: \[(.*?)\]", text).group(1)
    assert set(re.findall(r'"(\w+)"', listed)) == set(LANGUAGES) | {"en"}


# --- shell scripts ---------------------------------------------------------

def test_shell_scripts_answer_every_locale():
    problems, seen = [], 0
    for path in files():
        text = read(path)
        if not re.match(r"#!.*\b(ba|da)?sh\b", text):
            continue
        for block in re.findall(r"^[ \t]*case\b.*?\besac\b", text, re.S | re.M):
            arms = set(re.findall(r"^[ \t]*([a-z]{2})(?:_[A-Z]{2})?\*\)", block, re.M))
            if "fr" not in arms:
                continue
            seen += 1
            problems += ["%s: no %s" % (name(path), lang) for lang in LANGUAGES
                         if lang.split("_")[0] not in arms]
    assert seen >= 3, "the scripts that choose words by locale were not found"
    assert not problems, "\n".join(problems)


# --- Name[xx] --------------------------------------------------------------

def localised(keys):
    """'Name[xx]' keys: every base name that has a translation."""
    return {m.group(1) for m in (re.fullmatch(r"(.+)\[[a-z]{2}(?:_[A-Z]{2})?\]", k) for k in keys) if m}


def missing(keys):
    return ["%s[%s]" % (base, lang) for base in sorted(localised(keys))
            for lang in LANGUAGES if "%s[%s]" % (base, lang) not in keys]


def json_objects(data):
    if isinstance(data, dict):
        yield data
        data = list(data.values())
    if isinstance(data, list):
        for value in data:
            yield from json_objects(value)


def test_desktop_files_and_metadata_are_translated():
    problems = []
    for path in files():
        if path.name.endswith(INI):
            for section in re.split(r"(?m)^(?=\[)", read(path)):
                keys = set(re.findall(r"(?m)^([\w-]+(?:\[\w+\])?)\s*=", section))
                problems += ["%s: %s" % (name(path), k) for k in missing(keys)]
        elif path.suffix == ".json" and "[fr]" in read(path):
            for obj in json_objects(json.loads(read(path))):
                problems += ["%s: %s" % (name(path), k) for k in missing(set(obj))]
    assert not problems, "\n".join(problems)


def test_the_generators_write_every_language():
    # the desktop and metadata files drawn by a script keep their words there
    problems = []
    for path in files():
        if path.suffix == ".py":
            text = read(path)
            if re.search(r"\[(\{lang\}|%+s)\]", text):
                continue  # it loops over the languages
            keys = set(re.findall(r"[A-Z]\w+\[[a-z]{2}(?:_[A-Z]{2})?\]", text))
            french = {k[:-4] for k in keys if k.endswith("[fr]")}
            problems += ["%s: %s" % (name(path), k) for k in missing(keys)
                         if k.split("[")[0] in french]
    assert not problems, "\n".join(problems)


def test_mime_comments_are_translated():
    lang_of = "{http://www.w3.org/XML/1998/namespace}lang"
    problems = []
    for path in files():
        if path.suffix != ".xml" or "xml:lang" not in read(path):
            continue
        for parent in ET.parse(path).getroot().iter():
            for tag in {c.tag for c in parent if c.get(lang_of)}:
                have = {c.get(lang_of) for c in parent if c.tag == tag and (c.text or "").strip()}
                problems += ["%s: %s no %s" % (name(path), parent.get("type"), lang)
                             for lang in LANGUAGES if lang not in have]
    assert not problems, "\n".join(problems)


# --- the boot screen ---------------------------------------------------------

def words(path):
    return dict(line.split("=", 1) for line in read(path).splitlines()
                if "=" in line and not line.startswith("#"))


def test_boot_screen_has_every_language_and_key():
    english = [p for p in files() if p.name == "strings-en"]
    assert english
    problems = []
    for source in english:
        en = words(source)
        for lang in LANGUAGES:
            # the initramfs names Brazilian Portuguese "pt"
            path = source.with_name("strings-" + lang.split("_")[0])
            have = words(path) if path.is_file() else {}
            for key, value in en.items():
                if not have.get(key):
                    problems.append("%s: no %s" % (name(path), key))
                elif sorted(re.findall(r"\{\w+\}", have[key])) != sorted(re.findall(r"\{\w+\}", value)):
                    problems.append("%s: placeholders of %s" % (name(path), key))
    assert not problems, "%d problems\n%s" % (len(problems), "\n".join(problems[:60]))
