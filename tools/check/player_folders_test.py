"""Checks tools/player_folders.py with made-up disc images and folders: python tools/check/player_folders_test.py"""
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import player_folders as pf  # noqa: E402


def image(path, name, size=pf.GAME_SIZE, cut=False):
    name = (name + ";1").encode()
    record = bytearray(33 + len(name) + (len(name) + 1) % 2)
    record[0] = len(record)
    struct.pack_into("<I", record, 2, 30)
    struct.pack_into("<I", record, 10, size)
    record[32], record[33:33 + len(name)] = len(name), name
    volume = bytearray(pf.SECTOR)
    volume[:6] = b"\x01CD001"
    struct.pack_into("<I", volume, 158, 20)
    struct.pack_into("<I", volume, 166, pf.SECTOR)
    with open(path, "wb") as f:
        f.seek(16 * pf.SECTOR)
        f.write(volume)
        f.seek(20 * pf.SECTOR)
        f.write(record)
        f.truncate(30 * pf.SECTOR + (100 if cut else size))


class Test(unittest.TestCase):
    def setUp(self):
        held = tempfile.TemporaryDirectory()
        self.addCleanup(held.cleanup)
        self.home, self.recomp = Path(held.name) / "game", Path(held.name) / "recomp"
        self.home.mkdir()
        self.f = pf.Folders(self.home, self.recomp)

    def test_first_start(self):
        self.f.prepare()
        self.assertTrue(self.f.textures.is_dir() and self.f.saves.is_dir())
        self.assertRaisesRegex(pf.NoDisc, "No disc image", self.f.disc)
        self.assertEqual(self.f.card(), self.home / "saves/Card 1")
        self.assertTrue(self.f.card().is_dir())
        self.assertIsNone(self.f.texture_pack())

    def test_disc_is_recognised(self):
        self.f.prepare()
        image(self.f.data / "A.iso", "SLES_545.55")
        image(self.f.data / "B.iso", pf.GAME, cut=True)
        (self.f.data / "C.iso").write_bytes(b"nothing")
        with self.assertRaises(pf.NoDisc) as e:
            self.f.disc()
        for text in ("A.iso: another game or another version (SLES_545.55)", "B.iso: cut short", "C.iso: not a disc image"):
            self.assertIn(text, str(e.exception))
        image(self.f.data / "Z.ISO", pf.GAME)
        self.assertEqual(self.f.disc().name, "Z.ISO")
        image(self.f.data / "Y.iso", pf.GAME)
        self.f.settings.write_text("disc = Z.ISO\n", encoding="utf-8")
        self.assertEqual(self.f.disc().name, "Z.ISO")

    def test_older_places(self):
        (self.home / "disc").mkdir()
        image(self.home / "disc/old.iso", pf.GAME)
        (self.home / "user/cards/Mine/SAVE").mkdir(parents=True)
        (self.home / "user/cards/Mine/SAVE/x").write_text("1")
        (self.home / "user/saves").mkdir()
        (self.home / "user/saves/e.psu").write_text("2")
        self.f.prepare()
        self.assertEqual(self.f.disc().name, "old.iso")
        self.assertEqual((self.f.card() / "SAVE/x").read_text(), "1")
        self.assertEqual((self.home / "saves/e.psu").read_text(), "2")
        (self.f.card() / "SAVE/x").write_text("3")
        self.f.prepare()
        self.assertEqual((self.f.card() / "SAVE/x").read_text(), "3")  # Not copied again.
        self.assertEqual((self.home / "user/cards/Mine/SAVE/x").read_text(), "1")

    def test_recomp(self):
        (self.recomp / "user").mkdir(parents=True)
        (self.recomp / "user/settings").write_text("memory_card = Card 2\n")
        (self.recomp / "build/probe/Release/saves/Card 2/S").mkdir(parents=True)
        self.f.prepare()
        self.assertTrue((self.home / "saves/Card 2/S").is_dir() or (self.f.card() / "S").is_dir())
        self.assertEqual(self.f.card().name, "Card 2")

    def cards(self, *names, save=()):
        self.f.prepare()
        for name in names:
            (self.f.saves / name).mkdir()
        for name in save:
            (self.f.saves / name / pf.SAVE).mkdir(parents=True)

    def test_backup_is_not_the_card(self):
        self.cards(save=("Backup of Card 1", "Card 1", "Card 10", "Card 2"))
        self.assertEqual(self.f.card().name, "Card 1")

    def test_card_with_a_save_comes_first(self):
        self.cards("Card 1", save=("Mine",))
        self.assertEqual(self.f.card().name, "Mine")
        self.assertIn("memory_card = Mine", self.f.settings.read_text())
        (self.f.saves / "A copy" / pf.SAVE).mkdir(parents=True)
        self.assertEqual(self.f.card().name, "Mine")  # The settings name it now.

    def test_copy_cut_short(self):
        self.cards("Card 1", save=("Card 0.part",))
        self.assertEqual(self.f.card().name, "Card 1")

    def test_only_a_copy_cut_short(self):
        self.cards(save=("Card 2.part",))
        self.assertEqual(self.f.card().name, "Card 1")

    def test_settings_keep_their_other_lines(self):
        self.cards("Card 3")
        before = b"disc = \xc3\x9c.iso\r\nmemory_card = \r\nwide\xff = 1\r\nlast = 2"
        self.f.settings.write_bytes(before)
        self.f.card()
        self.assertEqual(self.f.settings.read_bytes(), before.replace(b"memory_card = ", b"memory_card = Card 3"))
        self.f.settings.write_bytes(b"last = 2")
        self.f.card()
        self.assertEqual(self.f.settings.read_bytes(), b"last = 2\nmemory_card = Card 3\n")

    def test_settings_that_cannot_be_written(self):
        self.cards("Card 3")
        self.f.settings.chmod(0o444)
        self.addCleanup(self.f.settings.chmod, 0o644)
        self.assertEqual(self.f.card().name, "Card 3")
        self.assertEqual([p.name for p in self.f.user.iterdir()], ["settings"])

    def test_name_that_is_no_folder(self):
        self.cards("Card 3")
        self.f.settings.write_text("memory_card = ../../elsewhere\n")
        self.assertEqual(self.f.card(), self.f.saves / "Card 3")

    def test_textures(self):
        self.f.prepare()
        (self.f.textures / "a").mkdir()
        self.assertEqual(self.f.texture_pack().name, "a")
        (self.f.textures / "b/b/replacements").mkdir(parents=True)
        self.assertEqual(self.f.texture_pack(), self.f.textures / "b/b")


if __name__ == "__main__":
    unittest.main()
