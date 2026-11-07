"""Monster combat stats: life, attack, defence, absorption, accuracy and skill attack against curves by level.

A curve (design/combat.json) is either level_1 x growth^(level - 1) or a table by_level, read geometrically between
its levels and along its end segments past them. A normal monster from from_level on keeps each stat within its band
(bands, else band) of its level's curve (the starting fields' monsters are weak by design and keep theirs); a spawn boss has boss_life times
the curve's life and an attack from boss_attack_least times the curve's to that times the attack band. The skill attack
(the damage of the share of attacks the skill rate gives, which always hits) follows the attack's curve times
skill.ratio with the attack's band and boss range; skill.rate is the rate of a level's monster in the data (between
its levels, linearly), which the calibration's reference monster uses.
"""

from __future__ import annotations

import bisect
import json
import math
import re
from dataclasses import dataclass
from pathlib import Path

from curve import round_significant
from gamedata import Monster

# A stat within this share of its target keeps its value, so rounding never moves a balanced monster again. Values under
# 100 round to whole units, so their share is at least one unit of the smallest value.
SLACK = 0.01
# The keys the server reads for each stat (fileread.cpp) and how many numbers it takes from the line.
STAT_KEYS = {"life": (("*생명력", "*라이프"), 1), "attack": (("*공격력",), 2), "defense": (("*방어력",), 1),
             "absorb": (("*흡수율",), 1), "accuracy": (("*명중력",), 1)}
SKILL_KEYS = (("*기술공격력",), 2)
SKILL_RATE_KEYS = (("*기술공격률",), 1)


@dataclass
class Curve:
    level_1: float = 0.0
    growth: float = 1.0
    by_level: dict[int, float] | None = None

    @staticmethod
    def of(data: dict) -> "Curve":
        if "by_level" in data:
            return Curve(by_level={int(level): float(value) for level, value in data["by_level"].items()})
        return Curve(level_1=float(data["level_1"]), growth=float(data["growth"]))

    def at(self, level: int) -> float:
        level = max(1, level)
        if self.by_level is None:
            return self.level_1 * self.growth ** (level - 1)
        levels = sorted(self.by_level)
        if len(levels) == 1:
            return self.by_level[levels[0]]
        index = min(max(bisect.bisect_right(levels, level) - 1, 0), len(levels) - 2)
        low, high = levels[index], levels[index + 1]
        share = (level - low) / (high - low)
        return math.exp(math.log(self.by_level[low]) * (1 - share) + math.log(self.by_level[high]) * share)


@dataclass
class CombatDesign:
    curves: dict[str, Curve]
    band: float
    bands: dict[str, float]
    from_level: int
    boss_life: float
    boss_attack_least: float
    significant_digits: int
    skill_ratio: float
    skill_rates: dict[int, float]

    @staticmethod
    def load(path: Path) -> "CombatDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        return CombatDesign(
            curves={name: Curve.of(curve) for name, curve in data["curves"].items()},
            band=float(data["band"]), bands={stat: float(band) for stat, band in data.get("bands", {}).items()},
            from_level=int(data["from_level"]), boss_life=float(data["boss_life"]),
            boss_attack_least=float(data["boss_attack_least"]), significant_digits=int(data["significant_digits"]),
            skill_ratio=float(data["skill"]["ratio"]),
            skill_rates={int(level): float(rate) for level, rate in data["skill"]["rate"].items()})

    def band_of(self, stat: str) -> float:
        return self.bands.get("attack" if stat == "skill" else stat, self.band)

    def curve(self, stat: str, level: int) -> float:
        """A stat's curve; "skill" is the attack's times the ratio and "skill_rate" the data's rate."""
        if stat == "skill":
            return self.curves["attack"].at(level) * self.skill_ratio
        if stat == "skill_rate":
            return self.skill_rate(level)
        return self.curves[stat].at(level)

    def skill_rate(self, level: int) -> float:
        levels = sorted(self.skill_rates)
        if level <= levels[0]:
            return self.skill_rates[levels[0]]
        if level >= levels[-1]:
            return self.skill_rates[levels[-1]]
        index = bisect.bisect_right(levels, level) - 1
        low, high = levels[index], levels[index + 1]
        share = (level - low) / (high - low)
        return self.skill_rates[low] * (1 - share) + self.skill_rates[high] * share

    def rounded(self, value: float) -> int:
        return max(1, round_significant(value, self.significant_digits) if value >= 100 else round(value))


def stat_numbers(text: str, keys: tuple[str, ...], count: int) -> list[tuple[int, int, int]]:
    """The words the server reads from the last line of any of the keys (the one it keeps), as (value, start, end);
    empty when one of them is not a whole number (a decimal the server truncates is left as written)."""
    pattern = r"^[ \t]*(?:" + "|".join(re.escape(key) for key in keys) + r")[ \t]+([^\r\n]*)"
    lines = list(re.finditer(pattern, text, re.M))
    if not lines:
        return []
    line = lines[-1]
    words = list(re.finditer(r"\S+", line.group(1)))[:count]
    if len(words) < count or not all(re.fullmatch(r"\d+", word.group(0)) for word in words):
        return []
    return [(int(word.group(0)), line.start(1) + word.start(), line.start(1) + word.end()) for word in words]


def plan_combat(monster: Monster, design: CombatDesign, boss: bool, level: int | None = None) -> list[tuple[int, int, str]]:
    """level replaces the monster's own (an event monster's override, the level of the fields it appears in)."""
    level = monster.level if level is None else level
    if level is None or not monster.experience or monster.experience <= 0:
        return []
    edits = []
    keys_of = dict(STAT_KEYS)
    rate = stat_numbers(monster.text, *SKILL_RATE_KEYS)
    if rate and rate[0][0] > 0:
        keys_of["skill"] = SKILL_KEYS
    for stat, (keys, count) in keys_of.items():
        numbers = stat_numbers(monster.text, keys, count)
        if not numbers or not all(value > 0 for value, _, _ in numbers):
            continue
        current = sum(value for value, _, _ in numbers) / len(numbers)
        slack = max(SLACK, 1 / min(value for value, _, _ in numbers))
        curve = design.curve(stat, level)
        if boss and stat == "life":
            target = curve * design.boss_life
            if abs(current - target) <= target * slack:
                continue
        elif boss and stat in ("attack", "skill"):
            least = curve * design.boss_attack_least
            most = least * design.band_of(stat)
            if least * (1 - slack) <= current <= most * (1 + slack):
                continue
            target = min(max(current, least), most)
        elif level >= design.from_level and not curve / design.band_of(stat) * (1 - slack) <= current <= curve * design.band_of(stat) * (1 + slack):
            target = min(max(current, curve / design.band_of(stat)), curve * design.band_of(stat))
        else:
            continue
        scale = target / current
        for value, start, end in numbers:
            planned = design.rounded(value * scale)
            if planned != value:
                edits.append((start, end, str(planned)))
    return edits
