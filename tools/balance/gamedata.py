"""The server's game data as the balancing reads and rewrites it.

Monster definitions (`GameServer/Monster/*.inf`) and spawn files (`GameServer/Field/*.spm`) are CP949 text with
Korean keys. A value is rewritten in place: only the digits of that one key change, every other byte stays.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path

ENCODING = "cp949"

KEY_NAME = "*이름"
KEY_ENGLISH_NAME = "*Name"
KEY_LEVEL = "*레벨"
KEY_EXPERIENCE = "*경험치"
KEY_ACTOR = ("*출연자", "*ACTOR")
KEY_BOSS_ACTOR = ("*출연자두목", "*BOSS_ACTOR")

_QUOTED = re.compile(r'"([^"]*)"')
_WORD = re.compile(r'"([^"]*)"?|(\S+)')


def read_text(path: Path) -> str:
    return path.read_bytes().decode(ENCODING, errors="surrogateescape")


def write_text(path: Path, text: str) -> None:
    path.write_bytes(text.encode(ENCODING, errors="surrogateescape"))


def _key_lines(text: str, key: str) -> list[re.Match]:
    """Every line that starts with the key, its value (group 1) None when the key stands alone."""
    return list(re.finditer(r"^[ \t]*" + re.escape(key) + r"(?:[ \t]+([^\r\n]*))?(?=\r?\n|\Z)", text, re.M))


def _key_line(text: str, key: str) -> re.Match | None:
    """The last line that starts with the key followed by whitespace: the server reads every line, the last one stays."""
    lines = [line for line in _key_lines(text, key) if line.group(1) is not None]
    return lines[-1] if lines else None


def with_key_value(text: str, key: str, value: str) -> str:
    """The text with the value of the key's last line (the rest of that line) replaced, or the line added before the
    drop table (at the end when there is none)."""
    lines = _key_lines(text, key)
    if lines:
        line = lines[-1]
        if line.group(1) is None:
            return text[:line.end()] + "\t\t" + value + text[line.end():]
        return text[:line.start(1)] + value + text[line.end():]
    newline = "\r\n" if "\r\n" in text else "\n"
    anchor = re.search(r"^[ \t]*\*아이템", text, re.M)
    position = anchor.start() if anchor else len(text)
    prefix = "" if position == 0 or text[position - 1] == "\n" else newline
    return text[:position] + f"{prefix}{key}\t\t{value}{newline}" + text[position:]


def without_key(text: str, key: str) -> str:
    """The text without the key's lines."""
    return re.sub(r"^[ \t]*" + re.escape(key) + r"(?=[ \t\r\n]|\Z)[^\r\n]*(?:\r?\n|\Z)", "", text, flags=re.M)


def _config_words(value: str) -> list[tuple[str, bool]]:
    """A line's values as the server's GetConfigWord reads them: a quoted string or one word, and whether it was quoted."""
    return [(quoted, True) if quoted is not None else (word, False)
            for quoted, word in ((match.group(1), match.group(2)) for match in _WORD.finditer(value))]


def _is_key(key: str, names: tuple[str, str]) -> bool:
    korean, english = names
    return key == korean or key.upper() == english


def _first_integer(value: str) -> int | None:
    match = re.match(r"\s*(-?\d+)", value)
    return int(match.group(1)) if match else None


def _quoted_or_word(value: str) -> str:
    match = _QUOTED.match(value.strip())
    if match:
        return match.group(1)
    return value.split()[0] if value.split() else ""


@dataclass
class Monster:
    path: Path
    text: str
    name: str
    english: str
    level: int | None
    experience: int | None

    @staticmethod
    def load(path: Path) -> "Monster":
        text = read_text(path)

        def value(key: str) -> str | None:
            line = _key_line(text, key)
            return line.group(1) if line else None

        name = value(KEY_NAME)
        english = value(KEY_ENGLISH_NAME)
        level = value(KEY_LEVEL)
        experience = value(KEY_EXPERIENCE)
        return Monster(path=path, text=text, name=_quoted_or_word(name) if name else "",
                       english=_quoted_or_word(english) if english else path.stem,
                       level=_first_integer(level) if level else None,
                       experience=_first_integer(experience) if experience else None)

    def with_experience(self, experience: int) -> str:
        return self._with_number(KEY_EXPERIENCE, experience)

    def with_level(self, level: int) -> str:
        return self._with_number(KEY_LEVEL, level)

    def _with_number(self, key: str, number: int) -> str:
        """The file's text with the number of the key's line the server reads replaced, every other byte kept."""
        line = _key_line(self.text, key)
        if not line:
            raise ValueError(f"{self.path.name} has no {key}")
        digits = re.match(r"(\s*)(-?\d+)", line.group(1))
        if not digits:
            raise ValueError(f"{self.path.name}: {key} has no number")
        start = line.start(1) + digits.start(2)
        end = line.start(1) + digits.end(2)
        return self.text[:start] + str(number) + self.text[end:]


def server_order(path: Path) -> tuple[str, str]:
    """The order the server loads files in: NTFS lists a directory by upper-cased name."""
    return path.name.upper(), path.name


def load_monsters(directory: Path) -> list[Monster]:
    """Every top-level definition the server loads (subfolders are not read), in its load order."""
    return [Monster.load(path) for path in sorted(_files(directory, ".inf"), key=server_order)]


def _files(directory: Path, suffix: str) -> list[Path]:
    """The folder's files with the suffix in any case, as the server's wildcard matches them."""
    return [path for path in directory.iterdir() if path.is_file() and path.suffix.lower() == suffix]


@dataclass
class SpawnFile:
    path: Path
    actors: list[tuple[str, int]] = field(default_factory=list)
    bosses: list[tuple[str, str]] = field(default_factory=list)


def load_spawns(directory: Path) -> list[SpawnFile]:
    spawns = []
    for path in sorted(_files(directory, ".spm"), key=server_order):
        spawn = SpawnFile(path=path)
        for line in read_text(path).splitlines():
            stripped = line.strip()
            if not stripped.startswith("*"):
                continue
            key = stripped.split(None, 1)[0]
            words = _config_words(stripped[len(key):])
            if not words:
                continue
            if _is_key(key, KEY_BOSS_ACTOR):
                slave = words[1] if len(words) > 1 and (words[1][1] or not words[1][0].isdigit()) else ("", False)
                spawn.bosses.append((words[0][0], slave[0]))
            elif _is_key(key, KEY_ACTOR):
                weight = _first_integer(words[1][0]) if len(words) > 1 else None
                spawn.actors.append((words[0][0], weight or 0))
        spawns.append(spawn)
    return spawns


def first_definitions(monsters: list[Monster]) -> dict[str, Monster]:
    """Each name's definition for a spawn's *출연자 actor: the first loaded file with the name."""
    first: dict[str, Monster] = {}
    for monster in monsters:
        first.setdefault(monster.name, monster)
    return first


def spawned_definitions(monsters: list[Monster], spawns: list[SpawnFile]) -> set[Path]:
    """The files the fields spawn: an actor's first loaded definition, a boss's and its slave's last."""
    first = first_definitions(monsters)
    last = {monster.name: monster.path for monster in monsters}
    paths = {first[name].path for spawn in spawns for name, weight in spawn.actors if name in first and weight > 0}
    return paths | {last[name] for spawn in spawns for boss in spawn.bosses for name in boss if name in last}


def spawn_bosses(monsters: list[Monster], spawns: list[SpawnFile]) -> set[Path]:
    """The files the server spawns as bosses: a boss name resolves to the last loaded file with that name."""
    last = {monster.name: monster.path for monster in monsters}
    return {last[boss] for spawn in spawns for boss, _ in spawn.bosses if boss in last}
