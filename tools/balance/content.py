"""New fields' monsters and spawns, made from design/content.json.

A monster is its template's definition (GameServer/Monster) with the design's name, English name, level, model, sound
and keys: the last line of each key the server reads takes the value; a sound of null removes the sound lines (no
client has sound files for it); the template's *연결파일 (its name file) and *구별코드 (the class code quests count
kills by) go, so the new monster is no other. Levels are the Korean service's, which the levels command stretches, and
the experience, drops and combat commands give the monster its numbers. A field's spawn file (GameServer/Field/
<stage>.spm) lists its actors with their weights and its bosses with their slaves and hours, as the original files do.
Nothing that exists is overwritten.
"""

from __future__ import annotations

import json
import struct
from dataclasses import dataclass, field
from pathlib import Path

from gamedata import KEY_ENGLISH_NAME, KEY_LEVEL, KEY_NAME, with_key_value, without_key

KEY_MODEL = "*모양파일"
KEY_SOUNDS = ("*효과음", "*소리")
# A spawn point file holds this many records of (state, x, z) (STG_START_POINT_MAX).
POINT_RECORD = struct.Struct("<iii")
DROPPED_KEYS = ("*연결파일", "*구별코드")


@dataclass
class MonsterDesign:
    template: str
    name: str
    english: str
    level: int
    model: str
    sound: str | None
    keys: dict[str, str] = field(default_factory=dict)


@dataclass
class SpawnDesign:
    comment: str
    actors: list[tuple[str, int]]
    bosses: list[tuple[str, str, int, list[int]]]


@dataclass
class ContentDesign:
    monsters: dict[str, MonsterDesign]
    fields: dict[str, SpawnDesign]

    @staticmethod
    def load(path: Path) -> "ContentDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        monsters = {name: MonsterDesign(entry["template"], entry["name"], entry["english"], int(entry["level"]),
                                        entry["model"], entry["sound"], dict(entry.get("keys", {})))
                    for name, entry in data["monsters"].items()}
        fields = {stage: SpawnDesign(entry["comment"], [(name, int(weight)) for name, weight in entry["actors"]],
                                     [(boss, slave, int(count), [int(hour) for hour in hours])
                                      for boss, slave, count, hours in entry["bosses"]])
                  for stage, entry in data["fields"].items()}
        return ContentDesign(monsters, fields)


def monster_from_template(template: str, design: MonsterDesign) -> str:
    text = template
    for key in DROPPED_KEYS:
        text = without_key(text, key)
    text = with_key_value(text, KEY_MODEL, f'"{design.model}"')
    text = with_key_value(text, KEY_NAME, f'"{design.name}"')
    text = with_key_value(text, KEY_ENGLISH_NAME, f'"{design.english}"')
    text = with_key_value(text, KEY_LEVEL, str(design.level))
    if design.sound is None:
        for key in KEY_SOUNDS:
            text = without_key(text, key)
    else:
        for key in KEY_SOUNDS[1:]:
            text = without_key(text, key)
        text = with_key_value(text, KEY_SOUNDS[0], design.sound)
    for key, value in design.keys.items():
        text = with_key_value(text, key, value)
    return text


def spawn_text(design: SpawnDesign) -> str:
    """A spawn file as the original ones are written: the field's limits, its actors and its bosses."""
    lines = ["//몬스터 출현 비율", f"//{design.comment}", "", "*최대동시출현수\t\t200",
             "//출현간격 범위 9-1 1차이당 2배씩 빨라짐", "*출현간격\t\t5\t5", "*출현수\t\t\t2", "",
             "//\t\t몬스터 이름          출현빈도"]
    lines += [f'*출연자\t\t"{name}"\t\t{weight}' for name, weight in design.actors]
    lines += ["", "//\t\t몬스터 이름             대동몬스터 이름\t\t대동몬스터출현수\t출현시간"]
    lines += [f'*출연자두목\t"{boss}"\t\t"{slave}"\t\t\t{count}\t\t  ' + " ".join(str(hour) for hour in hours)
              for boss, slave, count, hours in design.bosses]
    return "\r\n".join(lines) + "\r\n"


def spawn_points(path: Path) -> int:
    """The active records of a spawn point file (GameServer/Field/<stage>.spp)."""
    data = path.read_bytes()
    return sum(1 for offset in range(0, len(data) - POINT_RECORD.size + 1, POINT_RECORD.size)
               if POINT_RECORD.unpack_from(data, offset)[0])
