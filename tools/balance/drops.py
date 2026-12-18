"""Monster drops: the gold a kill pays and the level and chance of the equipment it drops.

A monster's table (`*아이템카운터` rolls of `*아이템 weight ...` lines) and its gold on death (`*골드 min max percent`)
are read the way the server reads them: codes outside the item catalogue are left out, and a line none of whose codes
the catalogue knows weighs nothing.
"""

from __future__ import annotations

import json
import re
import statistics
from dataclasses import dataclass, field
from pathlib import Path

from combat import Curve
from curve import round_significant
from gamedata import Monster, read_text, server_order

KEY_ROLLS = "*아이템카운터"
KEY_DROP = "*아이템"
KEY_GOLD_ON_DEATH = "*골드"
KEY_PLUS_ITEM = "*추가아이템"
PLUS_ITEM_SCALE = 10000
# The server keeps a drop line's first LINE_CODES_MOST known codes and a monster's first PLUS_ITEMS_MOST extra lines.
LINE_CODES_MOST = 32
PLUS_ITEMS_MOST = 3
# An NPC buys an item for a fifth of its price (cINVENTORY::GetInvenItemPrice at full durability).
SALE_DIVISOR = 5
WORD_NOTHING = "없음"
WORD_GOLD = "돈"

# A table whose equipment's median level is within this many levels of the monster keeps it; one whose gold is within
# this share of the design keeps it, so a balanced table plans nothing.
LEVEL_TOLERANCE = 5
GOLD_TOLERANCE = 0.05
WEIGHT_TOLERANCE = 0.05
# A piece of gear a class finds is one of its chains with a required level within GEAR_BAND levels up to its own.
GEAR_BAND = 10

# Equipment chains: the families an item moves along to reach a level. Armour and robes continue in da3 and da4.
GEAR_CHAINS = {
    "da1": "armour", "da3": "armour", "da2": "robe", "da4": "robe",
    "db1": "boots", "dg1": "gloves", "ds1": "shield",
    "oa1": "amulet", "oa2": "armlet", "or1": "ring", "om1": "orb",
    "wa1": "axe", "wc1": "claw", "wh1": "hammer", "wm1": "staff", "wp1": "scythe", "ws1": "bow", "ws2": "sword",
    "wt1": "javelin", "wd1": "dagger", "wn1": "phantom", "wv1": "vambrace",
}


@dataclass
class Item:
    code: str
    level: int
    price: int

    @property
    def chain(self) -> str | None:
        return GEAR_CHAINS.get(self.code[:3])


def catalogue_codes(repository: Path) -> set[str]:
    """The codes of the client's item catalogue (`sItem[]`), the only ones the server's drop tables resolve."""
    codes = set()
    entry = re.compile(r'\{\s*sin\w+\s*\|\s*sin\w+\s*,\s*(?:/\*.*?\*/\s*)*"[^"]*"\s*,\s*"([A-Za-z0-9]+)"')
    for source in (repository / "src" / "game" / "items" / "catalog").glob("*.cpp"):
        codes |= {match.group(1).lower() for match in entry.finditer(source.read_text(encoding="utf-8", errors="replace"))}
    return codes


def item_codes(directory: Path) -> set[str]:
    """The codes of every item definition (GameServer/OpenItem), catalogued or not: a code outside both is a typo."""
    codes = set()
    for path in directory.iterdir():
        if path.is_file() and path.suffix.lower() == ".txt":
            code = re.search(r'^\*코드\s+"?([A-Za-z0-9]+)', read_text(path), re.M)
            if code:
                codes.add(code.group(1).lower())
    return codes


def _unique(text: str) -> bool:
    """`*유니크` with no value or a nonzero one (DecodeItemInfo's UniqueItem): the server never drops such a definition."""
    found = re.search(r"^\*유니크[ \t]*(\S*)", text, re.M)
    if not found:
        return False
    value = re.match(r"-?\d+", found.group(1))
    return not found.group(1) or not value or int(value.group(0)) != 0


def load_items(directory: Path, known: set[str]) -> dict[str, Item]:
    """Each catalogued code's definition a drop makes: the first that is not unique, in the server's load order."""
    items = {}
    for path in sorted((path for path in directory.iterdir() if path.is_file() and path.suffix.lower() == ".txt"),
                       key=server_order):
        text = read_text(path)
        code = re.search(r'^\*코드\s+"?([A-Za-z0-9]+)', text, re.M)
        if not code or code.group(1).lower() not in known or code.group(1).lower() in items or _unique(text):
            continue
        level = re.findall(r"^\*레벨[ \t]+(\d+)", text, re.M)
        price = re.findall(r"^\*가격[ \t]+(\d+)", text, re.M)
        item = Item(code.group(1).lower(), int(level[-1]) if level else 0, int(price[-1]) if price else 0)
        items[item.code] = item
    return items


@dataclass
class Word:
    text: str
    start: int
    end: int


@dataclass
class DropLine:
    weight: int
    words: list[Word]
    weight_span: tuple[int, int] = (0, 0)

    def kind(self) -> str:
        if not self.words:
            return "empty"
        first = self.words[0].text
        if first == WORD_NOTHING:
            return "nothing"
        if first == WORD_GOLD:
            return "gold"
        return "items"


@dataclass
class DropTable:
    rolls: int
    lines: list[DropLine] = field(default_factory=list)
    gold_on_death: tuple[int, int, int] | None = None
    gold_on_death_span: tuple[int, int] | None = None
    plus_items: list[tuple[int, str]] = field(default_factory=list)

    def known_plus_items(self, catalogued: set[str]) -> list[tuple[float, str]]:
        """The extra drops the server keeps: each known code's chance a kill."""
        known = [(percent, code) for percent, code in self.plus_items if code in catalogued][:PLUS_ITEMS_MOST]
        return [(min(max(percent, 0), PLUS_ITEM_SCALE) / PLUS_ITEM_SCALE, code) for percent, code in known]

    def counted_weight(self, catalogued: set[str]) -> int:
        """The weight the server rolls over: a line of codes outside the catalogue weighs nothing."""
        total = 0
        for line in self.lines:
            if line.kind() not in ("items", "empty") or any(word.text.lower() in catalogued for word in line.words):
                total += line.weight
        return total

    def table_gold(self, catalogued: set[str]) -> float:
        """The gold a kill drops from the table on average."""
        total = self.counted_weight(catalogued)
        if not total:
            return 0.0
        gold = 0.0
        for line in self.lines:
            if line.kind() == "gold" and len(line.words) >= 3:
                low, high = int(line.words[1].text), int(line.words[2].text)
                gold += line.weight / total * (low + high) / 2
        return self.rolls * gold


def parse_table(monster: Monster) -> DropTable:
    text = monster.text
    rolls = re.findall(r"^[ \t]*" + re.escape(KEY_ROLLS) + r"[ \t]+(\d+)", text, re.M)
    table = DropTable(rolls=int(rolls[-1]) if rolls else 0)
    for line in re.finditer(r"^[ \t]*" + re.escape(KEY_DROP) + r"[ \t]+(\d+)[ \t]+([^\r\n]*)", text, re.M):
        words = [Word(match.group(0), line.start(2) + match.start(), line.start(2) + match.end())
                 for match in re.finditer(r"\S+", line.group(2))]
        table.lines.append(DropLine(int(line.group(1)), words, (line.start(1), line.end(1))))
    gold = list(re.finditer(r"^[ \t]*" + re.escape(KEY_GOLD_ON_DEATH) + r"[ \t]+([^\r\n]*)", text, re.M))
    if gold:
        values = gold[-1].group(1).split()
        if len(values) >= 3:
            table.gold_on_death = (int(values[0]), int(values[1]), int(values[2]))
        table.gold_on_death_span = (gold[-1].start(1), gold[-1].end(1))
    table.plus_items = [(int(percent), code.lower()) for percent, code in
                        re.findall(r"^[ \t]*" + re.escape(KEY_PLUS_ITEM) + r"[ \t]+(-?\d+)[ \t]+(\S+)", text, re.M)]
    return table


def line_codes(words: list[str], catalogued: set[str]) -> list[str]:
    """A drop line's codes the server keeps: the first LINE_CODES_MOST it knows."""
    return [word.lower() for word in words if word.lower() in catalogued][:LINE_CODES_MOST]


def code_weights(codes: list[str], weight: int) -> list[int]:
    """A line's weight shared by its codes as the server's loader shares it, the remainder to the first ones."""
    return [weight // len(codes) + (1 if index < weight % len(codes) else 0) for index in range(len(codes))]


def sale_price(items: dict[str, Item], code: str) -> int:
    return items[code].price // SALE_DIVISOR if code in items else 0


@dataclass
class DropDesign:
    income: Curve
    potion_share: float
    gear_share: float
    gear_least_hours: float
    gold_share: float
    gold_spread: float
    boss_gold_kills: float
    significant_digits: int
    gear_hours: float
    sale_levels_below: int
    special_items: frozenset[str] = frozenset()

    @staticmethod
    def load(path: Path) -> "DropDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        for key in ("potion_share", "gear_share", "gold_share"):
            if not 0 < float(data[key]) <= 1:
                raise ValueError(f"{path.name}: {key} {data[key]} is not a share in (0, 1]")
        return DropDesign(income=Curve.of(data["income_per_kill"]), potion_share=float(data["potion_share"]),
                          gear_share=float(data["gear_share"]), gear_least_hours=float(data["gear_least_hours"]),
                          gold_share=float(data["gold_share"]), gold_spread=float(data["gold_spread"]),
                          boss_gold_kills=float(data["boss_gold_kills"]),
                          significant_digits=int(data["significant_digits"]),
                          gear_hours=float(data["gear_hours"]), sale_levels_below=int(data["sale_levels_below"]),
                          special_items=frozenset(code.lower() for group in data["special_items"].values() for code in group))

    def in_chain(self, item: Item) -> bool:
        """Equipment of a chain with a level that is not special (premium, time-limited, boss or event): a table's
        special item keeps its place and no item moves onto one."""
        return bool(item.chain) and item.level > 0 and item.code not in self.special_items

    def kill_gold(self, level: int) -> float:
        """A normal monster's gold per kill on average: its gold_share of the income."""
        return self.gold_share * self.income.at(level)

    def kill_sales(self, level: int) -> float:
        """What the items a normal monster's kill drops sell for on average: the rest of the income."""
        return (1 - self.gold_share) * self.income.at(level)


@dataclass(frozen=True)
class GearFinds:
    """Who finds a normal monster's gear: each class's chains, and the pieces a kill drops for the median class
    (one every gear_hours at the design's kills an hour)."""
    class_chains: tuple[frozenset[str], ...]
    per_kill: float


def _usable_weight(codes: list[str], weight: int, items: dict[str, Item], chains: frozenset[str], level: int) -> int:
    """The part of a line of the weight (split among its codes as the server splits it) that drops gear of the chains
    a class of the level finds."""
    if not codes or weight <= 0:
        return 0
    return sum(share for code, share in zip(codes, code_weights(codes, weight)) if code in items
               and items[code].chain in chains and level - GEAR_BAND < items[code].level <= level)


def _line_sale(codes: list[str], weight: int, items: dict[str, Item]) -> float:
    """What one roll of a line of the weight sells for, summed over its codes' shares of the weight."""
    return sum(share * sale_price(items, code) for code, share in zip(codes, code_weights(codes, weight))) if codes else 0.0


def _move_weight(weights: dict[int, int], index: int, wanted: int, givers: list[int]) -> None:
    """Line index takes wanted (at most what the givers have above 1), the givers give or take the difference."""
    wanted = min(max(1, wanted), weights[index] + sum(weights[giver] - 1 for giver in givers))
    if not givers or abs(wanted - weights[index]) <= max(1, WEIGHT_TOLERANCE * weights[index]):
        return
    for giver, weight in zip(givers, _shared_weights([weights[giver] for giver in givers], weights[index] - wanted)):
        weights[giver] = weight
    weights[index] = wanted


def _shared_weights(weights: list[int], change: int) -> list[int]:
    """The weights with change added in proportion to them (the remainder on the heaviest), or taken in proportion to
    what each has above 1 (the remainder from those with the most left): none goes below 1 when the change fits."""
    if change >= 0:
        total = sum(weights)
        shared = [weight + change * weight // total for weight in weights] if change else list(weights)
        shared[max(range(len(weights)), key=lambda index: weights[index])] += change - (sum(shared) - sum(weights))
        return shared
    room = [weight - 1 for weight in weights]
    shared = [weight + max(int(change * part / sum(room)), -part) if part > 0 else weight
              for weight, part in zip(weights, room)]
    left = change - (sum(shared) - sum(weights))
    while left < 0:
        index = max(range(len(shared)), key=lambda at: shared[at])
        taken = min(shared[index] - 1, -left)
        if taken <= 0:
            raise ValueError("the change takes more than the weights have above 1")
        shared[index] -= taken
        left += taken
    return shared


def _target_level(chain_items: list[Item], level: float) -> int:
    """The chain's highest level at or below level, or its lowest."""
    below = [item.level for item in chain_items if item.level <= level]
    return max(below) if below else min(item.level for item in chain_items)


def _placed(gear: list[Item], chains: dict[str, list[Item]], level: int) -> list[Item]:
    """Each item moved to its chain's highest level at or below the level (or the chain's lowest). Of several items of
    that level, a moving item takes the first (by code) the line does not hold yet."""
    targets = [_target_level(chains[item.chain], level) for item in gear]
    held = {item.code for item, target in zip(gear, targets) if item.level == target}
    placed = []
    for item, target in zip(gear, targets):
        if item.level == target:
            placed.append(item)
            continue
        group = sorted((other for other in chains[item.chain] if other.level == target), key=lambda other: other.code)
        choice = next((other for other in group if other.code not in held), group[0])
        held.add(choice.code)
        placed.append(choice)
    return placed


def _aligned(gear: list[Item], chains: dict[str, list[Item]], level: int) -> list[Item]:
    """The table's equipment moved along its chains until its median is within LEVEL_TOLERANCE of the level, or no
    item can move further (a chain ends): applying the result again moves nothing. Of several items of a level, a
    moving item takes the first (by code) the table does not hold yet, so its items stay different while the level
    has enough of them."""
    current = list(gear)
    for _ in range(64):
        shift = level - statistics.median(item.level for item in current)
        if abs(shift) <= LEVEL_TOLERANCE:
            break
        levels = [_target_level(chains[item.chain], item.level + shift) for item in current]
        held = {item.code for item, target in zip(current, levels) if target == item.level}
        moved = []
        for item, target in zip(current, levels):
            if target == item.level:
                moved.append(item)
                continue
            group = sorted((other for other in chains[item.chain] if other.level == target), key=lambda other: other.code)
            choice = next((other for other in group if other.code not in held), group[0])
            held.add(choice.code)
            moved.append(choice)
        if moved == current:
            break
        current = moved
    return current


def _rescale_sales(table: DropTable, weights: dict[int, int], sales: list[int], nothing: list[int], planned,
                   usable, items: dict[str, Item], catalogued: set[str], total: int, target: float) -> bool:
    """One step of the sale lines' and nothing lines' weights toward the target sales a kill; whether it moved any."""
    per_weight = {index: table.rolls / total * _line_sale(planned(index), weights[index], items) / weights[index]
                  for index in weights if table.lines[index].kind() == "items" and weights[index] > 0}
    fixed = sum(weights[index] * value for index, value in per_weight.items() if index not in sales)
    fixed += sum(chance * sale_price(items, code) for chance, code in table.known_plus_items(catalogued))
    scaling = sales
    if target - fixed > sum(weights[index] * per_weight[index] for index in sales):
        # More sales come only from lines the median class cannot wear (at a chain's lowest levels they can).
        scaling = [index for index in sales if not usable(index, weights[index])]
        fixed += sum(weights[index] * per_weight[index] for index in sales if index not in scaling)
    selling = sum(weights[index] * per_weight[index] for index in scaling)
    if selling <= 0:
        return False
    held = sum(weights[index] for index in scaling)
    room = sum(weights[index] - 1 for index in nothing)
    scale = min(max(0.0, target - fixed) / selling, (held + room) / held)
    if abs(scale - 1) <= WEIGHT_TOLERANCE:
        return False
    scaled = [max(1, round(weights[index] * scale)) for index in scaling]
    change = sum(scaled) - held
    if change > room:
        heaviest = max(range(len(scaled)), key=lambda at: scaled[at])
        scaled[heaviest] -= change - room
        change = room
    if not change:
        return False
    for index, weight in zip(scaling, scaled):
        weights[index] = weight
    for index, weight in zip(nothing, _shared_weights([weights[index] for index in nothing], -change)):
        weights[index] = weight
    return True


def _gear_edits(table: DropTable, design: DropDesign, items: dict[str, Item], catalogued: set[str], boss: bool,
                level: int, finds: GearFinds) -> list[tuple[int, int, str]]:
    """A boss's equipment moves along its chains until the table's median is its level. A normal monster's
    last equipment line of some weight (the find: the tables list their rarest last) has each item at its chain's highest level up to
    the monster's, and holds the weight that drops the median class finds.per_kill pieces a kill;
    each other equipment line (for sale) has its items at sale_levels_below levels under the monster's, and together
    they take the weight the find gives up, or give what it needs (a table without them, its nothing line)."""
    chains: dict[str, list[Item]] = {}
    for item in items.values():
        if design.in_chain(item):
            chains.setdefault(item.chain, []).append(item)

    def gear(line: DropLine) -> list[tuple[Word, Item]]:
        return [(word, items[word.text.lower()]) for word in line.words
                if word.text.lower() in items and design.in_chain(items[word.text.lower()])]

    lines = [line for line in table.lines if line.kind() == "items" and gear(line)]
    if not lines:
        return []
    if boss:
        groups = [(lines, level)]
        find = None
    else:
        find = next((line for line in reversed(lines) if line.weight > 0), None)
        groups = ([([find], level)] if find else []) + [([line], level - design.sale_levels_below) for line in lines
                                                        if line is not find]
    edits = []
    codes: dict[int, str] = {}
    for group, target_level in groups:
        words = [pair for line in group for pair in gear(line)]
        place = _aligned if boss else _placed
        for (word, item), target in zip(words, place([item for _, item in words], chains, target_level)):
            codes[word.start] = target.code
            if target.code != item.code:
                edits.append((word.start, word.end, _same_case(word.text, target.code)))
    total = table.counted_weight(catalogued)
    if find is None or not table.rolls or not total:
        return edits
    position = {id(line): index for index, line in enumerate(table.lines)}
    weights = {index: line.weight for index, line in enumerate(table.lines)}
    sales = [position[id(line)] for line in lines if line is not find and line.weight > 0]
    nothing = [index for index, line in enumerate(table.lines) if line.kind() == "nothing" and line.weight > 0]

    def planned(index: int) -> list[str]:
        return line_codes([codes.get(word.start, word.text) for word in table.lines[index].words], catalogued)

    def usable(index: int, weight: int) -> float:
        return statistics.median(_usable_weight(planned(index), weight, items, chains, level)
                                 for chains in finds.class_chains)

    # The least weight that drops the median class finds.per_kill pieces a kill, the most the givers allow.
    at = position[id(find)]
    givers = sales or nothing
    most = weights[at] + sum(weights[giver] - 1 for giver in givers)
    need = finds.per_kill * total / table.rolls
    if givers and usable(at, most) > 0:
        least = 1
        while least < most:
            middle = (least + most) // 2
            if usable(at, middle) >= need:
                most = middle
            else:
                least = middle + 1
        _move_weight(weights, at, least, givers)
    for _ in range(4) if sales and nothing else ():
        if not _rescale_sales(table, weights, sales, nothing, planned, usable, items, catalogued, total,
                              design.kill_sales(level)):
            break
    for index, weight in weights.items():
        if weight != table.lines[index].weight:
            edits.append((*table.lines[index].weight_span, str(weight)))
    return edits


def plan_monster(monster: Monster, design: DropDesign, items: dict[str, Item], catalogued: set[str],
                 boss: bool, finds: GearFinds, level: int | None = None) -> list[tuple[int, int, str]]:
    """The edits that give a monster its design gold and equipment at its level, as (start, end, text) spans. items
    are the catalogued items with a definition; catalogued holds every code the server's tables resolve. level
    replaces the monster's own (an event monster's override, the level of the fields it appears in)."""
    level = monster.level if level is None else level
    if level is None or not monster.experience or monster.experience <= 0:
        return []
    table = parse_table(monster)
    edits = _gear_edits(table, design, items, catalogued, boss, level, finds)

    target_gold = design.kill_gold(level) * (design.boss_gold_kills if boss else 1)
    table_gold = table.table_gold(catalogued)
    if table_gold > 0:
        scale = target_gold / table_gold
        if abs(scale - 1) <= GOLD_TOLERANCE:
            scale = 1.0
        for line in table.lines:
            if line.kind() == "gold" and len(line.words) >= 3:
                for word in line.words[1:3]:
                    if scale != 1.0:
                        value = max(1, round_significant(int(word.text) * scale, design.significant_digits))
                        edits.append((word.start, word.end, str(value)))
        if table.gold_on_death and table.gold_on_death[2] != 0:
            start, end = table.gold_on_death_span
            edits.append((start, end, "0 0 0"))
    elif not table.gold_on_death or abs((table.gold_on_death[0] + table.gold_on_death[1]) / 2 * table.gold_on_death[2] / 100
                                         / target_gold - 1) > GOLD_TOLERANCE:
        low = max(1, round_significant(target_gold * (1 - design.gold_spread), design.significant_digits))
        high = max(low, round_significant(target_gold * (1 + design.gold_spread), design.significant_digits))
        value = f"{low} {high} 100"
        if table.gold_on_death_span:
            start, end = table.gold_on_death_span
            edits.append((start, end, value))
        else:
            newline = "\r\n" if "\r\n" in monster.text else "\n"
            anchor = re.search(r"^[ \t]*" + re.escape(KEY_ROLLS) + r"[ \t]", monster.text, re.M)
            position = anchor.start() if anchor else len(monster.text)
            prefix = "" if position == 0 or monster.text[position - 1] == "\n" else newline
            edits.append((position, position, f"{prefix}{KEY_GOLD_ON_DEATH}\t\t{value}{newline}"))
    return [edit for edit in edits if monster.text[edit[0]:edit[1]] != edit[2]]


def apply_edits(text: str, edits: list[tuple[int, int, str]]) -> str:
    for start, end, replacement in sorted(edits, key=lambda edit: edit[0], reverse=True):
        text = text[:start] + replacement + text[end:]
    return text


def _same_case(original: str, code: str) -> str:
    return code.upper() if original.isupper() else code


def plan_repairs(monster: Monster, known: set[str]) -> list[tuple[int, int, str]]:
    """Edits that make a table say what it was written to say: the roll count written with a space, a gold line
    without its word, codes run together, and codes that name no item at all (known holds the catalogue's codes and
    the item definitions'; a defined item the catalogue lacks stays, the server leaves it out until it is catalogued)."""
    text = monster.text
    edits: list[tuple[int, int, str]] = []
    for split in re.finditer(r"^([ \t]*)" + re.escape(KEY_DROP) + r"([ \t]+)카운터", text, re.M):
        edits.append((split.start(), split.end(), split.group(1) + KEY_ROLLS))
    for line in parse_table(monster).lines:
        if line.kind() != "items":
            continue
        words = [word.text for word in line.words]
        if len(words) == 2 and all(word.isdigit() for word in words):
            edits.append((line.words[0].start, line.words[0].start, WORD_GOLD + "\t"))
            continue
        kept = []
        for word in line.words:
            code = word.text.lower()
            if code in known:
                kept.append(word.text)
            elif len(code) % 5 == 0 and len(code) > 5 and all(code[i:i + 5] in known for i in range(0, len(code), 5)):
                kept += [word.text[i:i + 5] for i in range(0, len(word.text), 5)]
        if kept == words:
            continue
        start = line.words[0].start
        end = line.words[-1].end
        if kept:
            edits.append((start, end, " ".join(kept)))
        else:
            line_start = text.rfind("\n", 0, start) + 1
            line_end = text.find("\n", end)
            edits.append((line_start, len(text) if line_end < 0 else line_end + 1, ""))
    return edits
