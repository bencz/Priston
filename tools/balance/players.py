"""Players against the monsters of their fields.

Each class's build at a level (design/players.json: the gear families, worn while their requirements leave the reserve
percent of the level's points for the class's stat weights; the skills trained in order; the attack skills it hunts
with; the tier from each level) is made and measured by PristonBalanceModel (tools/BalanceModel.cpp), which runs the
game's own stat pipeline, item definitions, skill and combat rules. A character wears only obtainable items: what the
NPC shops sell and what the monsters that spawn, bosses aside, drop, but no special item (premium, time-limited, boss or
event: design/drops.json). A field is measured at the weighted median level of its spawns: every monster it spawns
against a character of that level, weighted as the spawn file weighs it. A monster attacks once for each of the
player's attacks; its skill rate of them are its skill attack, which always hits but can be blocked. The calibration finds, for a level, the life and
attack of a normal monster that give the median class the design's attacks a kill and kills a life.
"""

from __future__ import annotations

import json
import math
import statistics
import subprocess
from dataclasses import dataclass
from pathlib import Path

from combat import SKILL_KEYS, SKILL_RATE_KEYS, STAT_KEYS, stat_numbers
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
    skill_rate: int = 0
    skill: tuple[int, int] = (0, 0)

    @staticmethod
    def of(monster: Monster) -> "MonsterStats | None":
        """The stats the server reads, or None for a monster that lacks one (siege objects, crystals)."""
        values = {stat: [value for value, _, _ in stat_numbers(monster.text, keys, count)]
                  for stat, (keys, count) in STAT_KEYS.items()}
        if monster.level is None or any(not numbers for numbers in values.values()) or values["life"][0] <= 0:
            return None
        rate = [value for value, _, _ in stat_numbers(monster.text, *SKILL_RATE_KEYS)]
        skill = [value for value, _, _ in stat_numbers(monster.text, *SKILL_KEYS)]
        skill_rate = min(max(rate[0], 0), 100) if rate and skill and skill[0] <= skill[1] else 0
        return MonsterStats(name=monster.english, level=monster.level, life=values["life"][0],
                            attack=(values["attack"][0], values["attack"][1]), defence=values["defense"][0],
                            absorption=values["absorb"][0], accuracy=values["accuracy"][0], skill_rate=skill_rate,
                            skill=(skill[0], skill[1]) if skill_rate else (0, 0))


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
                   f"{monster.defence} {monster.absorption} {monster.accuracy} {monster.skill_rate} "
                   f"{monster.skill[0]} {monster.skill[1]}")
        if slot is None:
            return self.ask(request)
        return self.ask(f"{request} {slot} {(cast or Cast()).options()}".rstrip(), errors=True)

    def close(self) -> None:
        self.process.stdin.close()
        self.process.wait()
        self.process.stdout.close()


@dataclass
class Matchup:
    """A class at a field with one attack (a skill or the normal attack): the attacks a kill takes, the kills one full
    life lasts at one attack of each monster fighting the player for each of the player's attacks, and the kills one
    full mana pool pays for; the life and mana a kill costs."""
    attack: str
    attacks_to_kill: float
    kills_per_life: float
    kills_per_mana: float
    life_per_kill: float
    mana_per_kill: float


def _per_kill(fight: dict, skill: dict | None, design: PlayerDesign) -> tuple[float, int, float]:
    """The damage an attack (all the packets of one cast) deals to each monster it hits, how many monsters it hits,
    and the life its landed packets cost the character. An area skill strikes the clicked monster and
    area_targets - 1 others."""
    if skill is None:
        return fight["hit"] * fight["damage"], 1, 0.0
    cast = design.cast(skill["name"])
    rolled = cast.rolled if cast.rolled is not None else not skill["area"]
    landed = (fight["hit"] if rolled else 1.0) * skill["hits"]
    cost = landed * skill["life_cost"]
    if not skill["area"]:
        return landed * skill["damage"], 1, cost
    targets = design.area_targets
    return landed * (skill["damage"] + (targets - 1) * skill["area_damage"]) / targets, targets, cost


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
        damage, targets, cost = _per_kill(fight, skill, design)
        rounds = monster.life / damage if damage > 0 else float("inf")
        attacks += rounds / targets * weight / total
        rate = fight["monster_skill_rate"]
        hurt = (1 - fight["block"]) * ((1 - rate) * fight["monster_hit"] * fight["monster_damage"] +
                                       rate * fight["monster_skill_damage"])
        taken += (rounds * hurt + rounds / targets * cost) * weight / total
        mana += (rounds / targets * skill["mana"] if skill else 0.0) * weight / total
    return Matchup(attack=name, attacks_to_kill=attacks,
                   kills_per_life=player["life"] / taken if taken > 0 else float("inf"),
                   kills_per_mana=player["mana"] / mana if mana > 0 else float("inf"),
                   life_per_kill=taken, mana_per_kill=mana)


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


@dataclass
class Calibration:
    """The targets a normal monster of a level is held to against the median class at that level: the attacks a kill
    takes and the kills one life lasts (design/combat.json calibration)."""
    attacks_per_kill: float
    kills_per_life: float
    attack_spread: float
    levels: list[int]

    @staticmethod
    def of(data: dict) -> "Calibration":
        return Calibration(attacks_per_kill=float(data["attacks_per_kill"]), kills_per_life=float(data["kills_per_life"]),
                           attack_spread=float(data["attack_spread"]), levels=[int(level) for level in data["levels"]])


def reference_monster(curve, level: int, life: float, attack: float, spread: float) -> MonsterStats:
    """A normal monster of the level with the curves' defence, absorption, accuracy and skill rate (curve(stat,
    level)), and the skill attack the curves give for its attack."""
    skill = attack * curve("skill", level) / curve("attack", level)
    rate = round(curve("skill_rate", level))
    return MonsterStats(name="reference", level=level, life=max(1, round(life)),
                        attack=(max(1, round(attack * (1 - spread))), max(1, round(attack * (1 + spread)))),
                        defence=round(curve("defense", level)), absorption=round(curve("absorb", level)),
                        accuracy=round(curve("accuracy", level)), skill_rate=rate,
                        skill=(max(1, round(skill * (1 - spread))), max(1, round(skill * (1 + spread)))) if rate
                        else (0, 0))


# The attack's bisection searches this many times either side of the curve's.
ATTACK_SEARCH = 64.0


def calibrate_level(model: Model, design: PlayerDesign, curve, calibration: Calibration, level: int, variant: str,
                    least_life: float = 0.0, least_attack: float = 0.0) -> tuple[float, float, float, float]:
    """The life and mean attack of a normal monster of the level, at least least_life and least_attack (a lower
    level's), that give the median of the classes' attacks a kill and the median of their kills a life the targets
    (each class with its quickest attack), with the medians they give: life scales the attacks in proportion; the
    attack is found by bisection, the kills falling as it rises."""

    def medians(life: float, attack: float) -> tuple[float, float]:
        monster = reference_monster(curve, level, life, attack, calibration.attack_spread)
        results = []
        for build in design.classes:
            # The model answers for the character it built last, so each class is built before it fights.
            player = model.player(build, level, design.tier(level), variant, design.reserve)
            results.append(best_matchup(model, build, player, [(monster, 1)], design))
        return (statistics.median(result.attacks_to_kill for result in results),
                statistics.median(result.kills_per_life for result in results))

    life = curve("life", level)
    attack = curve("attack", level)
    for _ in range(3):
        attacks, _ = medians(life, attack)
        life *= calibration.attacks_per_kill / attacks
    life = max(life, least_life)
    low, high = -math.log(ATTACK_SEARCH), math.log(ATTACK_SEARCH)
    for _ in range(16):
        middle = (low + high) / 2
        _, kills = medians(life, attack * math.exp(middle))
        if kills > calibration.kills_per_life:
            low = middle
        else:
            high = middle
    if high - low > 0 and (low >= math.log(ATTACK_SEARCH) - 1e-3 or high <= -math.log(ATTACK_SEARCH) + 1e-3):
        raise RuntimeError(f"level {level}: no attack within {ATTACK_SEARCH:g} times the curve's meets the target")
    attack = max(attack * math.exp((low + high) / 2), least_attack)
    attacks, kills = medians(life, attack)
    return life, attack, attacks, kills
