"""Players against the monsters of their fields.

Each class's build at a level (design/players.json: the gear families, worn while their requirements leave the
reserve percent of the level's points for the class's stat weights, and the tier from each level) is made and measured by PristonBalanceModel (tools/BalanceModel.cpp), which runs the
game's own stat pipeline, item definitions and combat rules. A character wears only obtainable items: what the NPC
shops sell and what the monsters that spawn, bosses aside, drop, but no special item (premium, time-limited, boss or
event: design/drops.json). A field is measured at the weighted median level of its
spawns: every monster it spawns against a character of that level, weighted as the spawn file weighs it.
"""

from __future__ import annotations

import json
import subprocess
from dataclasses import dataclass
from pathlib import Path

from combat import STAT_KEYS, stat_numbers
from drops import parse_table
from gamedata import Monster, SpawnFile, first_definitions
from shops import shop_codes


@dataclass
class ClassBuild:
    name: str
    job: int
    weights: list[int]
    gear: list[str]


@dataclass
class PlayerDesign:
    classes: list[ClassBuild]
    tiers: dict[int, int]
    reserve: int

    @staticmethod
    def load(path: Path) -> "PlayerDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        classes = [ClassBuild(name=name, job=int(build["job"]), weights=[int(weight) for weight in build["weights"]],
                              gear=list(build["gear"])) for name, build in data["classes"].items()]
        return PlayerDesign(classes=classes, tiers={int(level): int(tier) for level, tier in data["tiers"].items()},
                            reserve=int(data["reserve"]))

    def tier(self, level: int) -> int:
        return max((tier for start, tier in self.tiers.items() if start <= level), default=0)


@dataclass
class MonsterStats:
    name: str
    level: int
    life: int
    attack: tuple[int, int]
    defence: int
    absorption: int
    accuracy: int

    @staticmethod
    def of(monster: Monster) -> "MonsterStats | None":
        """The stats the server reads, or None for a monster that lacks one (siege objects, crystals)."""
        values = {stat: [value for value, _, _ in stat_numbers(monster.text, keys, count)]
                  for stat, (keys, count) in STAT_KEYS.items()}
        if monster.level is None or any(not numbers for numbers in values.values()) or values["life"][0] <= 0:
            return None
        return MonsterStats(name=monster.english, level=monster.level, life=values["life"][0],
                            attack=(values["attack"][0], values["attack"][1]), defence=values["defense"][0],
                            absorption=values["absorb"][0], accuracy=values["accuracy"][0])


class Model:
    """A running PristonBalanceModel in the server directory, asked one request a line."""

    def __init__(self, executable: Path, server: Path):
        self.process = subprocess.Popen([str(executable.resolve())], cwd=server, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        text=True, encoding="utf-8")

    def ask(self, request: str) -> dict:
        self.process.stdin.write(request + "\n")
        self.process.stdin.flush()
        line = self.process.stdout.readline()
        if not line:
            raise RuntimeError(f"PristonBalanceModel ended on: {request}")
        answer = json.loads(line)
        if "error" in answer:
            raise RuntimeError(f"PristonBalanceModel: {answer['error']} ({request})")
        return answer

    def allow(self, codes: set[str]) -> None:
        self.ask("allow " + " ".join(sorted(codes)))

    def player(self, build: ClassBuild, level: int, tier: int, variant: str, reserve: int) -> dict:
        weights = " ".join(str(weight) for weight in build.weights)
        return self.ask(f"player {build.job} {level} {tier} {variant} {reserve} {weights} {' '.join(build.gear)}")

    def versus(self, monster: MonsterStats) -> dict:
        return self.ask(f"versus {monster.level} {monster.life} {monster.attack[0]} {monster.attack[1]} "
                        f"{monster.defence} {monster.absorption} {monster.accuracy}")

    def close(self) -> None:
        self.process.stdin.close()
        self.process.wait()


@dataclass
class Matchup:
    """A class at a field: the normal attacks a kill takes and the kills one full life lasts, at one attack of the
    monster for each attack of the player."""
    attacks_to_kill: float
    kills_per_life: float


def matchup(player: dict, fights: list[tuple[MonsterStats, dict, int]]) -> Matchup:
    """fights: (monster, the model's versus answer, the spawn weight)."""
    total = sum(weight for _, _, weight in fights)
    attacks = 0.0
    taken = 0.0
    for monster, fight, weight in fights:
        dealt = fight["hit"] * fight["damage"]
        kill = monster.life / dealt if dealt > 0 else float("inf")
        attacks += kill * weight / total
        taken += kill * fight["monster_hit"] * (1 - fight["block"]) * fight["monster_damage"] * weight / total
    return Matchup(attacks_to_kill=attacks, kills_per_life=player["life"] / taken if taken > 0 else float("inf"))


def spawn_fights(spawn: SpawnFile, monsters: list[Monster]) -> list[tuple[MonsterStats, int]]:
    """The spawn's monsters with their weights; a name resolves to the first loaded file with it, as the server's."""
    first = first_definitions(monsters)
    fights = []
    for name, weight in spawn.actors:
        stats = MonsterStats.of(first[name]) if name in first and weight > 0 else None
        if stats:
            fights.append((stats, weight))
    return fights


def obtainable_items(monsters: list[Monster], spawns: list[SpawnFile], bosses: set[Path],
                     shops: list[tuple[Path, str]], special: frozenset[str]) -> set[str]:
    """The codes the NPC shops sell and the monsters that spawn (the first loaded file of each name, bosses aside)
    drop, special items (design/drops.json) aside."""
    codes = {code for _, text in shops for code in shop_codes(text)}
    first = first_definitions(monsters)
    spawned = {first[name].path: first[name] for spawn in spawns for name, weight in spawn.actors
               if name in first and weight > 0}
    for monster in spawned.values():
        if monster.path in bosses:
            continue
        codes |= {word.text.lower() for line in parse_table(monster).lines if line.kind() == "items" for word in line.words}
    return codes - special
