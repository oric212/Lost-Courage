"""The player's folders, beside this repository's README; git ignores them all.

    data/            the disc image: any .iso; the right one is recognised by what is in it, not by its name
    data/textures/   HD texture packs, each in its own folder
    saves/           memory cards, a folder each; exported saves and backups lie beside them
    user/            settings, the last run's messages, records of glitches

prepare() makes what is missing and never changes what is there. What older versions kept in user/ and what
../BT2-Recomp has is copied once; the originals stay.
"""
import os
import re
import shutil
import struct
from pathlib import Path

GAME = "SLUS_214.41"  # The game's program on the disc, and its size: the USA version.
GAME_SIZE = 2675936
SECTOR = 2048
SAVE = "BASLUS-21441DBZT2"  # The game's save on a memory card.


class NoDisc(Exception):
    """What to tell the player."""


class Folders:
    def __init__(self, home, recomp=None):
        self.data, self.saves, self.user = home / "data", home / "saves", home / "user"
        self.textures, self.settings = self.data / "textures", self.user / "settings"
        self.older_discs = [home / "disc"] + ([recomp / "rom"] if recomp else [])
        self.recomp = recomp

    def prepare(self):
        for folder in (self.textures, self.saves, self.user):
            folder.mkdir(parents=True, exist_ok=True)
        if not self.settings.exists():
            old = self.recomp / "user/settings" if self.recomp else None
            if old and old.is_file():
                shutil.copy2(old, self.settings)
            else:
                self.settings.write_text("", encoding="utf-8")
        for file in entries(self.user / "saves"):  # Exports and backups.
            if file.is_file() and not (self.saves / file.name).exists():
                shutil.copy2(file, self.saves / file.name)

    def setting(self, name):
        for line in self.settings.read_text(encoding="utf-8", errors="replace").splitlines():
            key, equals, value = line.partition("=")
            if equals and key.strip() == name:
                return value.strip()
        return ""

    def set(self, name, value):
        """Writes one setting into the player's file, whose other lines stay byte for byte."""
        lines, new = self.settings.read_bytes().splitlines(keepends=True), f"{name} = {value}".encode()
        for n, line in enumerate(lines):
            if line.partition(b"=")[0].strip() == name.encode():
                lines[n] = new + line[len(line.rstrip(b"\r\n")):]
                break
        else:
            if lines and not lines[-1].endswith(b"\n"):
                lines[-1] += b"\n"
            lines.append(new + b"\n")
        part = self.settings.with_name(self.settings.name + ".part")
        try:
            part.write_bytes(b"".join(lines))
            os.replace(part, self.settings)
        except OSError:  # Not writable: chosen again the next time, in the same way.
            part.unlink(missing_ok=True)

    def card(self):
        """The memory card's folder: the settings' one. The first time the best in saves/, else a new one, and the settings
        name it from then on: a folder that appears later, such as the player's copy of a card, is never played on."""
        older = [self.user / "cards"] + ([self.recomp / "build/probe/Release/saves"] if self.recomp else [])
        name = self.setting("memory_card")
        if not name or name in (".", "..") or re.search(r'[/\\:*?"<>|\0]', name):
            cards = next(filter(None, (sorted(filter(is_card, entries(place)), key=likely) for place in (self.saves, older[0]))), None)
            name = cards[0].name if cards else "Card 1"
            self.set("memory_card", name)
        card = self.saves / name
        if not card.exists():
            source = next((place / name for place in older if (place / name).is_dir()), None)
            if source:  # Under another name first: a copy cut short is not taken for the card.
                part = self.saves / (name + ".part")
                shutil.rmtree(part, ignore_errors=True)
                shutil.copytree(source, part)
                part.rename(card)
            else:
                card.mkdir()
        return card

    def texture_pack(self):
        """The first pack: a folder with a `replacements` folder, however deep its archive put it; else any folder."""
        places = [self.textures, self.user / "textures"]
        if self.recomp:
            places.append(self.recomp / "build/probe/Release/data/textures")
        for place in places:
            level = [place]
            for _ in range(4):
                for folder in level:
                    if (folder / "replacements").is_dir():
                        return folder
                level = [p for folder in level for p in entries(folder) if p.is_dir()]
        for place in places:
            for folder in entries(place):
                if folder.is_dir():
                    return folder
        return None

    def disc(self):
        """The game's disc image. Raises NoDisc with what the player can do."""
        chosen, refused = self.setting("disc") if self.settings.exists() else "", []
        for place in [self.data, *self.older_discs]:
            images = [p for p in entries(place) if p.is_file() and p.suffix.lower() == ".iso"]
            images.sort(key=lambda p: p.name != chosen)  # The settings' one first.
            for image in images:
                wrong = problem(image)
                if not wrong:
                    return image
                refused.append(f"  {image.name}: {wrong}")
        if refused:
            raise NoDisc("None of the disc images is the game's USA version (SLUS-21441):\n" + "\n".join(refused) +
                         f"\nPut the right .iso into {self.data}")
        others = [p.name for p in entries(self.data) if p.suffix.lower() in (".bin", ".cue", ".chd", ".cso", ".zso", ".gz", ".zip", ".7z", ".rar")]
        raise NoDisc(f"No disc image. Put the .iso of your own copy (USA, SLUS-21441) into {self.data}" +
                     (f"\nIt has to be an .iso; found there: {', '.join(others)}" if others else ""))


def entries(folder):
    return sorted(folder.iterdir()) if folder.is_dir() else []


def is_card(folder):
    return folder.is_dir() and not folder.name.endswith(".part")  # A copy cut short.


def likely(card):
    """Sorts cards: with the game's save first (also one that an import cut short had moved aside), then "Card 1", "Card 2", ..."""
    number = re.fullmatch(r"Card (\d+)", card.name)
    return not any((card / (SAVE + end)).is_dir() for end in ("", ".bt2-old")), not number, int(number[1]) if number else 0, card.name


def problem(image):
    """Why this is not the game's disc image; empty when it is. The program checks the game's code itself as well."""
    try:
        with open(image, "rb") as f:
            f.seek(16 * SECTOR)
            volume = f.read(SECTOR)
            if len(volume) < SECTOR or volume[:6] != b"\x01CD001":
                return "not a disc image, or a damaged one"
            at, size = struct.unpack_from("<I", volume, 156 + 2)[0], struct.unpack_from("<I", volume, 156 + 10)[0]
            f.seek(at * SECTOR)
            root = f.read(min(size, 64 * SECTOR))
            length = f.seek(0, 2)
    except OSError as e:
        return f"cannot be read ({e.strerror})"
    names, place = {}, 0
    while place < len(root):
        record = root[place]
        if record < 34:  # The rest of this sector is empty.
            place = (place // SECTOR + 1) * SECTOR
            continue
        entry = root[place:place + record]
        if len(entry) < record:
            break
        name = entry[33:33 + entry[32]].decode("ascii", "replace").split(";")[0].upper()
        names[name] = struct.unpack_from("<I", entry, 2)[0], struct.unpack_from("<I", entry, 10)[0]
        place += record
    if GAME not in names:
        other = next((n for n in names if len(n) == 11 and n[4] == "_" and n[8] == "."), None)
        return f"another game or another version ({other})" if other else "another disc"
    start, size = names[GAME]
    if size != GAME_SIZE:
        return "another edition of the game"
    if start * SECTOR + size > length:
        return "cut short"
    return ""
