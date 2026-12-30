# raye-desktop-shortcut: add, remove and sync of desktop shortcuts.

import importlib.machinery
import importlib.util
import os
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
_loader = importlib.machinery.SourceFileLoader("shortcut", os.path.join(HERE, "..", "raye-desktop-shortcut"))
_spec = importlib.util.spec_from_loader("shortcut", _loader)
shortcut = importlib.util.module_from_spec(_spec)
_loader.exec_module(shortcut)

ENTRY = "[Desktop Entry]\nType=Application\nName=%s\nExec=%s\n%s"


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = self.tmp.name
        self.apps = os.path.join(root, "apps")
        self.desktop = os.path.join(root, "Desktop")
        os.makedirs(self.apps)
        os.makedirs(self.desktop)
        self.env = shortcut.Env(apps_dirs=[self.apps], desktop=self.desktop,
                                state=os.path.join(root, "state.json"), enabled=True)

    def tearDown(self):
        self.tmp.cleanup()

    def app(self, name, extra=""):
        with open(os.path.join(self.apps, name + ".desktop"), "w") as f:
            f.write(ENTRY % (name, name.lower(), extra))

    def on_desktop(self):
        return sorted(os.listdir(self.desktop))


class Add(Base):
    def test_add_copies_the_launcher_and_marks_it(self):
        self.app("Kate")
        self.assertTrue(shortcut.add(self.env, "Kate.desktop"))
        self.assertEqual(self.on_desktop(), ["Kate.desktop"])
        path = os.path.join(self.desktop, "Kate.desktop")
        self.assertIn("X-Raye-Shortcut=true", open(path).read())
        self.assertTrue(os.access(path, os.X_OK))

    def test_add_accepts_an_id_without_suffix(self):
        self.app("Kate")
        self.assertTrue(shortcut.add(self.env, "Kate"))

    def test_add_never_overwrites_a_file_of_the_user(self):
        self.app("Kate")
        mine = os.path.join(self.desktop, "Kate.desktop")
        open(mine, "w").write("mine")
        shortcut.add(self.env, "Kate")
        self.assertEqual(open(mine).read(), "mine")
        shortcut.remove(self.env, "Kate")
        self.assertEqual(open(mine).read(), "mine")

    def test_unknown_app_is_refused(self):
        self.assertFalse(shortcut.add(self.env, "Nope"))
        self.assertFalse(shortcut.add(self.env, "../etc/passwd"))
        self.assertEqual(self.on_desktop(), [])


class Remove(Base):
    def test_remove_deletes_only_our_shortcut(self):
        self.app("Kate")
        shortcut.add(self.env, "Kate")
        shortcut.remove(self.env, "Kate")
        self.assertEqual(self.on_desktop(), [])


class Sync(Base):
    def test_first_run_only_notes_what_is_installed(self):
        self.app("Kate")
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), [])

    def test_new_app_gets_a_shortcut_when_on(self):
        self.app("Kate")
        shortcut.sync(self.env)
        self.app("Gimp")
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Gimp.desktop"])

    def test_translated_names_before_the_type_do_not_hide_an_app(self):
        # GNOME's order: Name[ab]=... first, Type= after ninety languages
        shortcut.sync(self.env)
        with open(os.path.join(self.apps, "Mines.desktop"), "w") as f:
            f.write("# a comment\n\n[Desktop Entry]\nName[fr]=Mines\nName=Mines\nExec=mines\nType=Application\n"
                    "\n[Desktop Action small]\nName=Small\nExec=mines --small\nNoDisplay=true\n")
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Mines.desktop"])

    def test_an_app_that_came_with_another_gets_none(self):
        states = os.path.join(self.tmp.name, "extended_states")
        with open(states, "w") as f:
            f.write("Package: yelp\nArchitecture: amd64\nAuto-Installed: 1\n\n"
                    "Package: mines\nArchitecture: amd64\nAuto-Installed: 0\n")
        self.env.auto_states = states
        self.env.owner = lambda path: os.path.basename(path)[:-8].lower()
        shortcut.sync(self.env)
        self.app("Yelp")
        self.app("Mines")
        self.app("Portable")  # no package at all
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Mines.desktop", "Portable.desktop"])

    def test_apps_that_arrive_meanwhile_are_not_missed(self):
        shortcut.sync(self.env)
        self.app("Kate")

        def owner(path):
            self.app("Gimp")  # dpkg goes on unpacking
            return None
        self.env.auto_states = os.path.join(self.tmp.name, "extended_states")
        with open(self.env.auto_states, "w") as f:
            f.write("Package: yelp\nAuto-Installed: 1\n")
        self.env.owner = owner
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Gimp.desktop", "Kate.desktop"])

    def test_an_app_of_another_desktop_gets_none(self):
        shortcut.sync(self.env)
        self.app("Help", "OnlyShowIn=GNOME;Unity;\n")
        self.app("Tweaks", "NotShowIn=KDE;\n")
        self.app("Kate", "OnlyShowIn=KDE;\n")
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Kate.desktop"])

    def test_new_app_gets_nothing_when_off(self):
        self.app("Kate")
        shortcut.sync(self.env)
        self.app("Gimp")
        self.env.enabled = False
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), [])

    def test_hidden_apps_are_skipped(self):
        shortcut.sync(self.env)
        self.app("Helper", "NoDisplay=true\n")
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), [])

    def test_removed_app_loses_its_shortcut_even_when_off(self):
        shortcut.sync(self.env)
        self.app("Gimp")
        shortcut.sync(self.env)
        os.remove(os.path.join(self.apps, "Gimp.desktop"))
        self.env.enabled = False
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), [])

    def test_removed_app_keeps_a_file_that_is_not_ours(self):
        self.app("Gimp")
        shortcut.sync(self.env)
        open(os.path.join(self.desktop, "Gimp.desktop"), "w").write("mine")
        os.remove(os.path.join(self.apps, "Gimp.desktop"))
        shortcut.sync(self.env)
        self.assertEqual(self.on_desktop(), ["Gimp.desktop"])


OLD_BIN = """[Desktop Entry]
Type=Link
Name=Recycle Bin
Name[fr]=Corbeille
Comment=Deleted files, until you empty it
Comment[fr]=Fichiers supprimés, jusqu'à ce que vous la vidiez
Icon=user-trash-full
EmptyIcon=user-trash
URL=trash:/
"""


class RecycleBin(Base):
    """An account made before the shortcut had more languages keeps its file."""

    def setUp(self):
        super().setUp()
        self.new = os.path.join(self.tmp.name, "new.desktop")
        with open(self.new, "w", encoding="utf-8") as f:
            f.write(OLD_BIN.replace("Name[fr]", "Name[uk]=Кошик\nName[fr]"))
        self.bin = os.path.join(self.desktop, "trash.desktop")

    def put(self, text):
        with open(self.bin, "w", encoding="utf-8") as f:
            f.write(text)

    def read(self):
        with open(self.bin, encoding="utf-8") as f:
            return f.read()

    def test_the_old_one_gets_the_new_names(self):
        self.put(OLD_BIN)
        shortcut.refresh_bin(self.env, self.new)
        self.assertIn("Name[uk]=Кошик", self.read())
        self.assertEqual(os.listdir(self.desktop), ["trash.desktop"])

    def test_one_the_person_changed_stays(self):
        self.put(OLD_BIN.replace("Recycle Bin", "Old stuff"))
        before = self.read()
        shortcut.refresh_bin(self.env, self.new)
        self.assertEqual(self.read(), before)

    def test_a_removed_one_does_not_come_back(self):
        shortcut.refresh_bin(self.env, self.new)
        self.assertEqual(self.on_desktop(), [])

    def test_without_the_new_one_nothing_changes(self):
        self.put(OLD_BIN)
        shortcut.refresh_bin(self.env, self.new + ".none")
        self.assertEqual(self.read(), OLD_BIN)


class Setting(unittest.TestCase):
    def test_default_is_on_and_the_key_turns_it_off(self):
        with tempfile.TemporaryDirectory() as d:
            rc = os.path.join(d, "rayeshellrc")
            self.assertTrue(shortcut.read_enabled([rc]))
            open(rc, "w").write("[Desktop]\nAddNewApps=false\n")
            self.assertFalse(shortcut.read_enabled([rc]))
            open(rc, "w").write("[Desktop]\nAddNewApps=true\n")
            self.assertTrue(shortcut.read_enabled([rc]))


class Watcher(unittest.TestCase):
    """An upgrade changes the apps folder dozens of times in a few seconds."""

    def test_a_burst_of_changes_never_stops_the_watcher(self):
        with open(os.path.join(HERE, "..", "raye-desktop-shortcuts.service")) as f:
            unit, service = f.read().split("[Service]")
        self.assertIn("StartLimitIntervalSec=0", unit.splitlines())
        # the wait gathers a burst; a sign-in has no TRIGGER_PATH and never waits
        pre = [l for l in service.splitlines() if l.startswith("ExecStartPre=")]
        self.assertEqual(len(pre), 1)
        self.assertIn('[ -z "$$TRIGGER_PATH" ] || sleep 2', pre[0])


if __name__ == "__main__":
    unittest.main()
