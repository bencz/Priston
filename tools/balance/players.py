"""Players against the monsters of their fields.

Each class's build at a level (design/players.json: the gear families, worn while their requirements leave the reserve
percent of the level's points for the class's stat weights; the skills trained in order; the attack skills it hunts
with; the tier from each level) is made and measured by PristonBalanceModel (tools/BalanceModel.cpp), which runs the
game's own stat pipeline, item definitions, skill and combat rules. A character wears only obtainable items: what the
NPC shops sell and what the monsters that spawn, bosses aside, drop, but no special item (premium, time-limited, boss or
event: design/drops.json). A field is measured at the weighted median level of its spawns: every monster it spawns
against a character of that level, weighted as the spawn file weighs it.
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
    train: list[str]
    attack: list[str]


@dataclass
class Cast:
    """How the client sends an attack skill (its event code holds no table of it): the packet's Power2 source, whether
    an area skill names the clicked monster as main target, the column the packet's parameter is rolled from, the
    packets one cast sends (a count or a skill column), and whether the client rolls the accuracy (default: single
    target skills do, area skills do not)."""
    power2: str | None = None
    main: bool = False
    param: str | None = None
    hits: int | str = 1
    rolled: bool | None = None

    def options(self) -> str:
        words = [f"power2={self.power2}"] if self.power2 else []
        words += ["main=1"] if self.main else []
        words += [f"param={self.param}"] if self.param else []
        words += [f"hits={self.hits}"] if self.hits != 1 else []
        return " ".join(words)


@dataclass
class PlayerDesign:
    classes: list[ClassBuild]
    tiers: dict[int, int]
    reserve: int
    area_targets: int
    casts: dict[str, Cast]

    @staticmethod
    def load(path: Path) -> "PlayerDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        classes = [ClassBuild(name=name, job=int(build["job"]), weights=[int(weight) for weight in build["weights"]],
                              gear=list(build["gear"]), train=list(build["train"]), attack=list(build["attack"]))
                   for name, build in data["classes"].items()]
        return PlayerDesign(classes=classes, tiers={int(level): int(tier) for level, tier in data["tiers"].items()},
                            reserve=int(data["reserve"]), area_targets=int(data["area_targets"]),
                            casts={name: Cast(**cast) for name, cast in data["casts"].items()})

    def cast(self, name: str) -> Cast:
        return self.casts.get(name, Cast())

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
        self.process = subprocess.Popen([str(executable.resolve())], cwd=server, stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, text=True, encoding="utf-8")
        self.slots: dict[int, dict[str, int]] = {}

    def ask(self, request: str, errors: bool = False) -> dict:
        """The answer to one request; an error answer raises, or is returned when errors is set."""
        self.process.stdin.write(request + "\n")
        self.process.stdin.flush()
        line = self.process.stdout.readline()
        if not line:
            raise RuntimeError(f"PristonBalanceModel ended on: {request}")
        answer = json.loads(line)
        if "error" in answer and not errors:
            raise RuntimeError(f"PristonBalanceModel: {answer['error']} ({request})")
        return answer

    def allow(self, codes: set[str]) -> None:
        self.ask("allow " + " ".join(sorted(codes)))

    def slot(self, job: int, name: str) -> int:
        """The class's skill slot of a skill by its name (as the game lists it, case ignored)."""
        if job not in self.slots:
            self.slots[job] = {skill["name"].lower(): skill["slot"] for skill in self.ask(f"skills {job}")["skills"]}
        if name.lower() not in self.slots[job]:
            raise ValueError(f"job {job} has no skill named {name!r}")
        return self.slots[job][name.lower()]

    def player(self, build: ClassBuild, level: int, tier: int, variant: str, reserve: int) -> dict:
        weights = " ".join(str(weight) for weight in build.weights)
        train = " ".join(str(self.slot(build.job, name)) for name in build.train)
        return self.ask(f"player {build.job} {level} {tier} {variant} {reserve} {weights} {' '.join(build.gear)} "
                        f"train {train}")

    def versus(self, monster: MonsterStats, slot: int | None = None, cast: Cast | None = None) -> dict:
        request = (f"versus {monster.level} {monster.life} {monster.attack[0]} {monster.attack[1]} "
                   f"{monster.defence} {monster.absorption} {monster.accuracy}")
        if slot is None:
            return self.ask(request)
        return self.ask(f"{request} {slot} {(cast or Cast()).options()}".rstrip(), errors=True)

    def close(self) -> None:
        self.process.stdin.close()
        self.process.wait()


@dataclass
class Matchup:
    """A class at a field with one attack (a skill or the normal attack): the attacks a kill takes, the kills one full
    life lasts at one attack of each monster fighting the player for each of the player's attacks, and the kills one
    full mana pool pays for."""
    attack: str
    attacks_to_kill: float
    kills_per_life: float
    kills_per_mana: float


def _per_kill(fight: dict, skill: dict | None, design: PlayerDesign) -> tuple[float, float]:
    """The damage an attack (all the packets of one cast) deals to each monster it hits, and how many monsters it hits.
    An area skill strikes the clicked monster and area_targets - 1 others."""
    if skill is None:
        return fight["hit"] * fight["damage"], 1
    cast = design.cast(skill["name"])
    rolled = cast.rolled if cast.rolled is not None else not skill["area"]
    hit = fight["hit"] if rolled else 1.0
    if not skill["area"]:
        return hit * skill["hits"] * skill["damage"], 1
    targets = design.area_targets
    return hit * skill["hits"] * (skill["damage"] + (targets - 1) * skill["area_damage"]) / targets, targets


def matchup(player: dict, fights: list[tuple[MonsterStats, dict, int]], design: PlayerDesign,
            skill_slot: int | None = None) -> Matchup:
    """fights: (monster, the model's versus answer (with the skill's when one is used), the spawn weight)."""
    total = sum(weight for _, _, weight in fights)
    attacks = taken = mana = 0.0
    name = "normal attack"
    for monster, fight, weight in fights:
        skill = fight.get("skill") if skill_slot is not None else None
        if skill:
            name = skill["name"]
        damage, targets = _per_kill(fight, skill, design)
        rounds = monster.life / damage if damage > 0 else float("inf")
        attacks += rounds / targets * weight / total
        taken += rounds * fight["monster_hit"] * (1 - fight["block"]) * fight["monster_damage"] * weight / total
        mana += (rounds / targets * skill["mana"] if skill else 0.0) * weight / total
    return Matchup(attack=name, attacks_to_kill=attacks,
                   kills_per_life=player["life"] / taken if taken > 0 else float("inf"),
                   kills_per_mana=player["mana"] / mana if mana > 0 else float("inf"))


def best_matchup(model: Model, build: ClassBuild, player: dict, fights: list[tuple[MonsterStats, int]],
                 design: PlayerDesign) -> Matchup:
    """The class's quickest way to kill the field's monsters: its normal attack or the trained attack skill (of the
    design's) that takes the fewest attacks a kill."""
    best = matchup(player, [(monster, model.versus(monster), weight) for monster, weight in fights], design)
    for name in build.attack:
        slot = model.slot(build.job, name)
        if not player["points"][slot - 1]:
            continue
        answers = [(monster, model.versus(monster, slot, design.cast(name)), weight) for monster, weight in fights]
        if any("error" in answer for _, answer, _ in answers):
            continue
        result = matchup(player, answers, design, slot)
        if result.attacks_to_kill < best.attacks_to_kill:
            best = result
    return best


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
