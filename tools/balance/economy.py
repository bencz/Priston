"""Economy: what a field's kills pay against the potions they cost, the gear its level wears and the gear it drops.

A kill pays its gold (`*골드` on death and the table's `돈` lines) and the NPC sale of the items it drops: the table's
`*아이템카운터` rolls over its lines, a line's weight shared by the codes the catalogue knows as the server's loader
shares it, and each `*추가아이템 percent code` at percent in 10,000; an item sells for a fifth of its `*가격` (the
client's GetInvenItemPrice at full durability).

A potion (GameServer/OpenItem `*생명력상승` or `*기력상승 min max`) restores min + rand() % (max - min), as the client's
sinUsePotion (a life potion `pl` its life, a mana potion `pm` its mana); the NPC shops sell it at its `*가격`. A character drinks when it has lost DRINK_SHARE of its pool, so a
potion restores at most that share, and buys the potion the shops sell that costs it the least gold a point. A kill
costs the life and mana the fight takes (players.matchup) less what the character regenerates over the kill's time
(3600 / kills_per_hour seconds, the client's sinRegen and sinSetRegen).

Unique definitions (`*유니크`) never drop, so an item is its first definition that is not unique (drops.load_items).
A class finds a piece of gear when a kill drops an item of a chain it wears (drops.GEAR_CHAINS), not special, of a level
within the GEAR_BAND levels up to its own.
"""

from __future__ import annotations

import re
import statistics
from dataclasses import dataclass, field
from pathlib import Path

from drops import GEAR_CHAINS, Item, parse_table
from gamedata import Monster, read_text
from players import ClassBuild, Matchup

KEY_LIFE = "*생명력상승"
KEY_MANA = "*기력상승"
KEY_PLUS_ITEM = "*추가아이템"
PLUS_ITEM_SCALE = 10000
# The server keeps a drop line's first LINE_CODES_MOST known codes and a monster's first PLUS_ITEMS_MOST extra lines.
LINE_CODES_MOST = 32
PLUS_ITEMS_MOST = 3
SALE_DIVISOR = 5
DRINK_SHARE = 0.5
GEAR_BAND = 10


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
        value.sales += count * (items[code].price // SALE_DIVISOR if code in items else 0)

    total = table.counted_weight(catalogued)
    if total:
        for line in table.lines:
            if line.kind() != "items":
                continue
            codes = [word.text.lower() for word in line.words if word.text.lower() in catalogued][:LINE_CODES_MOST]
            for index, code in enumerate(codes):
                weight = line.weight // len(codes) + (1 if index < line.weight % len(codes) else 0)
                add(code, table.rolls * weight / total)
    pluses = re.findall(r"^[ \t]*" + re.escape(KEY_PLUS_ITEM) + r"[ \t]+(\d+)[ \t]+(\S+)", monster.text, re.M)
    for percent, code in [(int(percent), code.lower()) for percent, code in pluses if code.lower() in catalogued][
            :PLUS_ITEMS_MOST]:
        add(code, min(percent, PLUS_ITEM_SCALE) / PLUS_ITEM_SCALE)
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


def gear_chains(build: ClassBuild) -> set[str]:
    return {GEAR_CHAINS[family] for slot in build.gear for family in slot.split("|") if family in GEAR_CHAINS}


def usable_gear(value: DropValue, items: dict[str, Item], chains: set[str], level: int, special: frozenset[str]) -> float:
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
