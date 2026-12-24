"""Exercise WinGet release selection without making GitHub requests."""
import runpy
import unittest
from pathlib import Path
from unittest.mock import Mock

candidate = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/winget-status.py"))["candidate"]


class ReleaseGate(unittest.TestCase):
    def setUp(self):
        self.release = dict(tag_name="v0.5.1", draft=False, prerelease=False, assets=[
            dict(state="uploaded", size=100, browser_download_url=
                 "https://github.com/bong000/Kitski/releases/download/v0.5.1/Oryn-Setup.exe")])
        self.history = [dict(name="0.4.2")]
        self.queue = dict(total_count=0, incomplete_results=False)

    def check(self, merged=True):
        return candidate(Mock(side_effect=[dict(merged_at=merged), self.release, self.history, self.queue]))[0]

    def test_catch_up(self):
        self.assertIsNone(self.check(False))
        self.assertEqual(self.check(), "v0.5.1")
        self.queue["total_count"] = 1
        self.assertIsNone(self.check())

    def test_kitski_upgrade(self):
        self.release.update(tag_name="v0.7.0")
        asset = self.release["assets"][0]
        asset["browser_download_url"] = "https://github.com/bong000/Kitski/releases/download/v0.7.0/Kitski-Setup.exe"
        self.assertEqual(self.check(), "v0.7.0")

    def test_already_published(self):
        for version in ("0.5.1", "0.10.0"):
            self.history = [dict(name=version)]
            self.assertIsNone(self.check())

    def test_release_filters(self):
        for field in ("draft", "prerelease"):
            self.release[field] = True
            self.assertIsNone(self.check())
            self.release[field] = False
        self.release["assets"].clear()
        with self.assertRaises(ValueError):
            self.check()

    def test_incomplete_search(self):
        self.queue["incomplete_results"] = True
        with self.assertRaises(RuntimeError):
            self.check()


if __name__ == "__main__":
    unittest.main()
