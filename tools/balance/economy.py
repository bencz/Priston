"""Economy: what a field's kills pay against the potions they cost, the gear its level wears and the gear it drops.

A kill pays its gold (`*골드` on death and the table's `돈` lines) and the NPC sale of the items it drops: the table's
`*아이템카운터` rolls over its lines, a line's weight shared by the codes the catalogue knows as the server's loader
shares it, and each `*추가아이템 percent code` at percent in 10,000; an item sells for a fifth of its `*가격` (the
client's GetInvenItemPrice at full durability). The income a kill should pay is what its potions cost over the design's
potion share, and at least what lets the gear of its level cost the design's share of the income of the GEAR_BAND
levels before it (level_income).

A potion (GameServer/OpenItem `*생명력상승` or `*기력상승 min max`) restores min + rand() % (max - min), as the client's
sinUsePotion (a life potion `pl` its life, a mana potion `pm` its mana); the NPC shops sell it at its `*가격`. Both are
design/potions.json's (plan_potion). A character drinks when it has lost DRINK_SHARE of its pool, so a
potion restores at most that share, and buys the potion the shops sell that costs it the least gold a point. A kill
costs the life and mana the fight takes (players.matchup) less what the character regenerates over the kill's time
(3600 / kills_per_hour seconds, the client's sinRegen and sinSetRegen).

Unique definitions (`*유니크`) never drop, so an item is its first definition that is not unique (drops.load_items).
A class finds a piece of gear when a kill drops an item of a chain it wears (drops.GEAR_CHAINS), not special, of a level
within the GEAR_BAND levels up to its own.
"""

from __future__ import annotations

import json
import re
import statistics
from dataclasses import dataclass, field
from pathlib import Path

from drops import GEAR_BAND, GEAR_CHAINS, Item, code_weights, line_codes, parse_table, sale_price
from gamedata import Monster, read_text
from players import Calibration, ClassBuild, Matchup, Model, PlayerDesign, best_matchup, reference_monster

KEY_LIFE = "*생명력상승"
KEY_MANA = "*기력상승"
DRINK_SHARE = 0.5


@dataclass(frozen=True)
class Potion:
    code: str
    price: int
    life: float
    mana: float


def _mean_restore(text: str, key: str) -> float:
    found = re.search(r"^" + re.escape(key) + r"[ \t]+(\d+)[ \t]+(\d+)", text, re.M)
    if not found:
        return 0.0
    least, most = int(found.group(1)), int(found.group(2))
    if most <= least:
        raise ValueError(f"{key} {least} {most}: the client draws rand() % (max - min)")
    return least + (most - least - 1) / 2


def load_potions(directory: Path, sold: set[str]) -> list[Potion]:
    """The life and mana potions (GameServer/OpenItem) that the shops sell."""
    potions = []
    for path in sorted(directory.iterdir()):
        if not path.is_file() or path.suffix.lower() != ".txt":
            continue
        text = read_text(path)
        code = re.search(r'^\*코드\s+"?([A-Za-z0-9]+)', text, re.M)
        if not code or code.group(1).lower() not in sold or not code.group(1).lower().startswith(("pl", "pm")):
            continue
        price = re.findall(r"^\*가격[ \t]+(\d+)", text, re.M)
        life = code.group(1).lower().startswith("pl")
        potion = Potion(code.group(1).lower(), int(price[-1]) if price else 0,
                        _mean_restore(text, KEY_LIFE) if life else 0.0, 0.0 if life else _mean_restore(text, KEY_MANA))
        if potion.life or potion.mana:
            potions.append(potion)
    return potions


@dataclass(frozen=True)
class PotionDesign:
    restore: tuple[int, int]
    price: int


def load_potion_design(path: Path) -> dict[str, PotionDesign]:
    data = json.loads(path.read_text(encoding="utf-8"))["potions"]
    return {code.lower(): PotionDesign((int(entry["restore"][0]), int(entry["restore"][1])), int(entry["price"]))
            for code, entry in data.items()}


def plan_potion(text: str, design: dict[str, PotionDesign]) -> list[tuple[int, int, str]]:
    """The edits that give a potion definition its design restore and price: the numbers of the last `*생명력상승` (a
    life potion) or `*기력상승` (a mana potion) and `*가격` lines."""
    code = re.search(r'^\*코드\s+"?([A-Za-z0-9]+)', text, re.M)
    if not code or code.group(1).lower() not in design:
        return []
    entry = design[code.group(1).lower()]
    key = KEY_LIFE if code.group(1).lower().startswith("pl") else KEY_MANA
    restore = list(re.finditer(r"^" + re.escape(key) + r"([ \t]+)(\d*)([ \t]*)(\d*)", text, re.M))
    price = list(re.finditer(r"^\*가격[ \t]+(\d+)", text, re.M))
    if not restore or not price:
        raise ValueError(f"{code.group(1)}: no {key} or *가격 line")
    line = restore[-1]
    edits = [(line.start(2), line.end(4), f"{entry.restore[0]}{line.group(3) or chr(9)}{entry.restore[1]}"),
             (price[-1].start(1), price[-1].end(1), str(entry.price))]
    return [edit for edit in edits if text[edit[0]:edit[1]] != edit[2]]


def cheapest(potions: list[Potion], kind: str, pool: int) -> tuple[float, float, Potion | None]:
    """The gold a point and the potions a point of the cheapest potion of a kind ("life" or "mana") for a pool."""
    best: tuple[float, float, Potion | None] = (float("inf"), float("inf"), None)
    for potion in potions:
        restore = min(getattr(potion, kind), pool * DRINK_SHARE)
        if restore > 0 and potion.price / restore < best[0]:
            best = (potion.price / restore, 1 / restore, potion)
    return best


@dataclass
class DropValue:
    """A kill's gold, the NPC sale of its items, and the items it drops a kill."""
    gold: float = 0.0
    sales: float = 0.0
    items: dict[str, float] = field(default_factory=dict)

    @property
    def income(self) -> float:
        return self.gold + self.sales


def drop_value(monster: Monster, items: dict[str, Item], catalogued: set[str]) -> DropValue:
    table = parse_table(monster)
    value = DropValue(gold=table.table_gold(catalogued))
    if table.gold_on_death:
        least, most, percent = table.gold_on_death
        value.gold += (least + most) / 2 * min(max(percent, 0), 100) / 100

    def add(code: str, count: float) -> None:
        value.items[code] = value.items.get(code, 0.0) + count
        value.sales += count * sale_price(items, code)

    total = table.counted_weight(catalogued)
    if total:
        for line in table.lines:
            codes = line_codes([word.text for word in line.words], catalogued) if line.kind() == "items" else []
            for code, weight in zip(codes, code_weights(codes, line.weight)):
                add(code, table.rolls * weight / total)
    for chance, code in table.known_plus_items(catalogued):
        add(code, chance)
    return value


def field_value(fights: list[tuple[Monster, int]], items: dict[str, Item], catalogued: set[str]) -> DropValue:
    """A field's kill on average: its monsters' drops weighed as its spawn weighs them."""
    weights = sum(weight for _, weight in fights)
    value = DropValue()
    for monster, weight in fights:
        one = drop_value(monster, items, catalogued)
        value.gold += one.gold * weight / weights
        value.sales += one.sales * weight / weights
        for code, count in one.items.items():
            value.items[code] = value.items.get(code, 0.0) + count * weight / weights
    return value


def gear_chains(build: ClassBuild) -> frozenset[str]:
    return frozenset(GEAR_CHAINS[family] for slot in build.gear for family in slot.split("|") if family in GEAR_CHAINS)


def usable_gear(value: DropValue, items: dict[str, Item], chains: frozenset[str], level: int,
                special: frozenset[str]) -> float:
    """The pieces of gear a kill drops for a class of the chains at the level."""
    return sum(count for code, count in value.items.items()
               if code in items and items[code].chain in chains and code not in special
               and level - GEAR_BAND < items[code].level <= level)


@dataclass
class KillCost:
    """A class's kill: the life and mana it costs past regeneration, the gold and the number of potions that buys
    back, and the shop price of the gear it wears."""
    life: float
    mana: float
    gold: float
    potions: float
    gear_price: int


def kill_cost(player: dict, result: Matchup, potions: list[Potion], seconds: float, prices: dict[str, int]) -> KillCost:
    life = max(0.0, result.life_per_kill - player["life_per_second"] * seconds)
    mana = max(0.0, result.mana_per_kill - player["mana_per_second"] * seconds)
    life_gold, life_potions, _ = cheapest(potions, "life", player["life"])
    mana_gold, mana_potions, _ = cheapest(potions, "mana", player["mana"])
    gold = (life * life_gold if life else 0.0) + (mana * mana_gold if mana else 0.0)
    count = (life * life_potions if life else 0.0) + (mana * mana_potions if mana else 0.0)
    return KillCost(life=life, mana=mana, gold=gold, potions=count,
                    gear_price=sum(prices.get(code.lower(), 0) for code in player["items"]))


@dataclass
class FieldEconomy:
    """A field's kill for the classes: what it pays, their median potion gold (and the most a class spends) and
    potions, the median price of the gear they wear, and the median (and fewest) pieces of gear they find an hour."""
    income: float
    potion_gold: float
    potion_gold_most: float
    potions: float
    gear_price: float
    gear_per_hour: float
    gear_per_hour_least: float

    @property
    def potion_share(self) -> float:
        return self.potion_gold / self.income if self.income else float("inf")

    def gear_hours(self, kills_per_hour: float) -> float:
        """The hours the gear takes to buy with what the kills leave past their potions."""
        net = (self.income - self.potion_gold) * kills_per_hour
        return self.gear_price / net if net > 0 else float("inf")


def field_economy(income: float, costs: list[KillCost], gear_per_hour: list[float]) -> FieldEconomy:
    return FieldEconomy(income=income, potion_gold=statistics.median(cost.gold for cost in costs),
                        potion_gold_most=max(cost.gold for cost in costs),
                        potions=statistics.median(cost.potions for cost in costs),
                        gear_price=statistics.median(cost.gear_price for cost in costs),
                        gear_per_hour=statistics.median(gear_per_hour), gear_per_hour_least=min(gear_per_hour))


@dataclass
class LevelIncome:
    """A level's normal kill: the classes' median potion gold and gear price, and the income it pays."""
    potion_gold: float
    gear_price: float
    income: float


def level_income(model: Model, design: PlayerDesign, curve, calibration: Calibration, level: int, variant: str,
                 potions: list[Potion], prices: dict[str, int], seconds: float, band_kills: float, potion_share: float,
                 gear_share: float) -> LevelIncome:
    """The classes' median potion gold a kill of the curves' normal monster of the level costs (each class with its
    quickest attack) and median shop price of the gear they wear; the income pays for the potions to be potion_share
    of it, and at least for the gear to cost gear_share of the band_kills kills before the level."""
    monster = reference_monster(curve, level, curve("life", level), curve("attack", level), calibration.attack_spread)
    costs = []
    for build in design.classes:
        player = model.player(build, level, design.tier(level), variant, design.reserve)
        costs.append(kill_cost(player, best_matchup(model, build, player, [(monster, 1)], design), potions, seconds,
                               prices))
    potion_gold = statistics.median(cost.gold for cost in costs)
    gear_price = statistics.median(cost.gear_price for cost in costs)
    income = potion_gold / potion_share
    if band_kills > 0:
        income = max(income, gear_price / (gear_share * band_kills))
    return LevelIncome(potion_gold=potion_gold, gear_price=gear_price, income=income)
