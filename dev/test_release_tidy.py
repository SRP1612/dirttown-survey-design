"""Tidy must list by default and only ever delete recognised leftovers."""
import os
from pathlib import Path
import stat
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_policy as policy
import release_tidy as tidy

VERSION = "1.1.0.0"


class Tidy(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch("builtins.print"))
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(policy, "ROOT", root))
        self.root, self.temp, self.downloads, self.private = root, root / "temp", root / "Downloads", root / "Release"
        for folder in (self.temp, self.downloads, self.private, root / "dist", root / "dev/signoff"):
            folder.mkdir(parents=True)
        self.archives = [root / "dist" / name for name in policy.archive_names(VERSION).values()]
        for p in self.archives:
            p.write_bytes(p.name.encode())
        self.signoff = root / f"dev/signoff/{VERSION}.md"
        self.signoff.write_text("".join(f"- {x}\n" for x in policy.checksums(self.archives)))
        self.last("1.1.0.0")

    def last(self, version):
        (self.root / "dev/nexus.toml").write_text(f'last_release = "{version}"')

    def run_tidy(self, *args):
        return tidy.main(list(args), temp=self.temp, downloads=self.downloads, private=self.private,
                         backups=[self.root / "backups", self.root / "more"])

    def folder(self, name, age=2 * tidy.DAY):
        path = self.temp / name
        path.mkdir()
        (path / "file").write_bytes(b"x")
        os.utime(path, (time.time() - age,) * 2)
        return path

    def test_lists_by_default_and_deletes_only_old_known_folders(self):
        old = [self.folder(n) for n in ("guide_pdf_a1_b2c3d", "survey-playtest-12-34", "survey-migration-5-6")]
        keep = [self.folder("guide_pdf_recent12", age=60), self.folder("survey-design-before-width"),
                self.folder("guide_pdf_a1b2c3d4-notes"), self.folder("other")]
        self.assertEqual(self.run_tidy(), 0)
        self.assertTrue(all(p.exists() for p in old + keep))
        self.assertEqual(self.run_tidy("--delete"), 0)
        self.assertFalse(any(p.exists() for p in old))
        self.assertTrue(all(p.exists() for p in keep))

    def zips(self):
        copy = self.downloads / f"Survey Design Complete 397 {VERSION} 2026-12-22T07-33Z abc.zip"
        copy.write_bytes(self.archives[1].read_bytes())
        changed = self.downloads / f"Survey Design Standalone 397 {VERSION} 2026-12-22T07-33Z abc.zip"
        changed.write_bytes(b"different")
        stored = self.private / VERSION / "candidate-1" / self.archives[0].name
        stored.parent.mkdir(parents=True)
        stored.write_bytes(self.archives[0].read_bytes())
        superseded = self.private / VERSION / "candidate-0" / self.archives[0].name
        superseded.parent.mkdir()
        superseded.write_bytes(b"earlier build")
        return [copy, stored], [changed, superseded]

    def test_only_exact_copies_of_the_reviewed_release_go(self):
        same, different = self.zips()
        self.assertEqual(self.run_tidy("--delete"), 0)
        self.assertFalse(any(p.exists() for p in same))
        self.assertTrue(all(p.exists() for p in different + self.archives))

    def test_copies_stay_until_downloads_are_verified_and_signed_off(self):
        same, _ = self.zips()
        self.last("1.0.0.1")
        self.run_tidy("--delete")
        self.assertTrue(all(p.exists() for p in same))
        proof = self.root / f"dist/release-{VERSION}/verified.md"
        proof.parent.mkdir()
        proof.write_text(policy.checksums(self.archives)[0])
        self.run_tidy("--delete")
        self.assertTrue(all(p.exists() for p in same))
        proof.write_text("\n".join(policy.checksums(self.archives)))
        text = self.signoff.read_text()
        self.signoff.write_text("no hashes")
        self.run_tidy("--delete")
        self.assertTrue(all(p.exists() for p in same))
        self.signoff.write_text(text)
        self.run_tidy("--delete")
        self.assertFalse(any(p.exists() for p in same))

    def backup(self, name, root="backups", **files):
        folder = self.root / root / name
        (folder / "saves").mkdir(parents=True)
        (folder / "version.dll").write_bytes(name.encode())
        for stem, data in files.items():
            (folder / "saves" / f"{stem}.save").write_bytes(data)
        return folder

    def test_newest_backups_and_only_copies_stay(self):
        newest = [self.backup(f"before-B00{i}-Complete-2026122{i}-101010-123", "more" if i % 2 else "backups", a=b"shared")
                  for i in range(1, 6)]
        only = self.backup("before-complete-20261216-101010", a=b"shared", b=b"only copy")
        older_copy = self.backup("before-toolbar-20261215-101010", b=b"only copy")
        redundant = self.backup("Before-old-20261214", a=b"shared")
        other = self.backup("flower_hill_saves_20261213", a=b"shared")
        os.utime(redundant)  # a recent modified time does not make an old backup new
        self.run_tidy()
        self.assertTrue(redundant.exists() and older_copy.exists())
        self.assertEqual(self.run_tidy("--delete"), 0)
        self.assertFalse(redundant.exists() or older_copy.exists())
        self.assertTrue(all(p.exists() for p in [*newest, only, other]))

    @unittest.skipUnless(sys.platform == "win32", "Windows folder attribute")
    def test_read_only_onedrive_folders_are_removed(self):
        folder = self.folder("guide_pdf_a1_b2c3d")
        inner = folder / "inner"
        inner.mkdir()
        for path in (inner, folder):
            os.utime(path, (time.time() - 2 * tidy.DAY,) * 2)
            os.chmod(path, stat.S_IREAD)
        with self.assertRaises(PermissionError):
            inner.rmdir()
        self.assertEqual(self.run_tidy("--delete"), 0)
        self.assertFalse(folder.exists())

    def test_unreadable_backup_stops_before_deleting(self):
        for i in range(1, 8):
            self.backup(f"before-x-2026122{i}", a=b"shared")
        with patch.object(tidy, "player_data", side_effect=PermissionError):
            with self.assertRaises(OSError):
                self.run_tidy("--delete")
        self.assertEqual(len(list((self.root / "backups").iterdir())), 7)


if __name__ == "__main__":
    unittest.main()
