"""raye-holiday-icons: the link is there on the holidays only."""
import os
import sys
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DATES = os.path.join(HERE, "../../plasmoids/org.raye.start/contents/ui/christmasdates.js")
PROGRAM = os.path.abspath(sys.argv.pop(1))


class HolidayIcons(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.icons = os.path.join(tmp.name, "holiday")
        self.link = os.path.join(tmp.name, "run")
        os.mkdir(self.icons)

    def on(self, day, dates=DATES):
        r = subprocess.run([PROGRAM, dates, self.icons, self.link, day], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stderr), (0, ""))
        return os.path.islink(self.link)

    def test_days(self):
        for day, shown in (("20261223", False), ("20261224", True), ("20270101", True), ("20270102", False),
                           ("19700101", False), ("20271225", False), ("junk", False)):
            self.assertEqual(self.on(day), shown, day)

    def test_a_clock_set_right_later(self):
        self.assertFalse(self.on("19700101"))
        self.assertTrue(self.on("20261228"))
        self.assertFalse(self.on("20270103"))

    def test_nothing_is_written_when_nothing_changes(self):
        self.on("20261225")
        before = os.lstat(self.link)
        self.on("20261226")
        self.assertEqual((before.st_ino, before.st_mtime_ns),
                         (os.lstat(self.link).st_ino, os.lstat(self.link).st_mtime_ns))

    def test_no_dates_or_no_icons_is_no_hat(self):
        self.assertFalse(self.on("20261225", "/nonexistent"))
        os.rmdir(self.icons)
        self.assertFalse(self.on("20261225"))

    def test_a_folder_in_the_place_of_the_link_is_left_alone(self):
        os.mkdir(self.link)
        r = subprocess.run([PROGRAM, DATES, self.icons, self.link, "20270102"], capture_output=True)
        self.assertEqual(r.returncode, 0)
        self.assertTrue(os.path.isdir(self.link))


if __name__ == "__main__":
    unittest.main()
