"""Monster drops: the gold a kill pays and the level of the equipment it drops.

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

from curve import round_significant
from gamedata import Monster, read_text, server_order

KEY_ROLLS = "*아이템카운터"
KEY_DROP = "*아이템"
KEY_GOLD_ON_DEATH = "*골드"
WORD_NOTHING = "없음"
WORD_GOLD = "돈"

# A table whose equipment's median level is within this many levels of the monster keeps it; one whose gold is within
# this share of the design keeps it, so a balanced table plans nothing.
LEVEL_TOLERANCE = 5
GOLD_TOLERANCE = 0.05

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
    entry = re.compile(r'\{\s*sin\w+\s*\|\s*sin\w+\s*,\s*"[^"]*"\s*,\s*"([A-Za-z0-9]+)"')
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
        table.lines.append(DropLine(int(line.group(1)), words))
    gold = list(re.finditer(r"^[ \t]*" + re.escape(KEY_GOLD_ON_DEATH) + r"[ \t]+([^\r\n]*)", text, re.M))
    if gold:
        values = gold[-1].group(1).split()
        if len(values) >= 3:
            table.gold_on_death = (int(values[0]), int(values[1]), int(values[2]))
        table.gold_on_death_span = (gold[-1].start(1), gold[-1].end(1))
    return table


@dataclass
class DropDesign:
    gold_level_1: float
    gold_growth: float
    gold_spread: float
    boss_gold_kills: float
    significant_digits: int
    special_items: frozenset[str] = frozenset()

    @staticmethod
    def load(path: Path) -> "DropDesign":
        data = json.loads(path.read_text(encoding="utf-8"))
        return DropDesign(gold_level_1=float(data["gold_per_kill"]["level_1"]),
                          gold_growth=float(data["gold_per_kill"]["growth"]),
                          gold_spread=float(data["gold_per_kill"]["spread"]),
                          boss_gold_kills=float(data["boss_gold_kills"]),
                          significant_digits=int(data["significant_digits"]),
                          special_items=frozenset(code.lower() for group in data["special_items"].values() for code in group))

    def in_chain(self, item: Item) -> bool:
        """Equipment of a chain with a level that is not special (premium, time-limited, boss or event): a table's
        special item keeps its place and no item moves onto one."""
        return bool(item.chain) and item.level > 0 and item.code not in self.special_items

    def kill_gold(self, level: int) -> float:
        """A normal monster's gold per kill on average."""
        return self.gold_level_1 * self.gold_growth ** (max(1, level) - 1)


def _target_level(chain_items: list[Item], level: float) -> int:
    """The chain's highest level at or below level, or its lowest."""
    below = [item.level for item in chain_items if item.level <= level]
    return max(below) if below else min(item.level for item in chain_items)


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


def plan_monster(monster: Monster, design: DropDesign, items: dict[str, Item], catalogued: set[str],
                 boss: bool, level: int | None = None) -> list[tuple[int, int, str]]:
    """The edits that give a monster its design gold and equipment at its level, as (start, end, text) spans. items
    are the catalogued items with a definition; catalogued holds every code the server's tables resolve. level
    replaces the monster's own (an event monster's override, the level of the fields it appears in)."""
    level = monster.level if level is None else level
    if level is None or not monster.experience or monster.experience <= 0:
        return []
    table = parse_table(monster)
    edits: list[tuple[int, int, str]] = []

    chains: dict[str, list[Item]] = {}
    for item in items.values():
        if design.in_chain(item):
            chains.setdefault(item.chain, []).append(item)
    gear = [(word, items[word.text.lower()]) for line in table.lines if line.kind() == "items" for word in line.words
            if word.text.lower() in items and design.in_chain(items[word.text.lower()])]
    if gear:
        for (word, item), target in zip(gear, _aligned([item for _, item in gear], chains, level)):
            if target.code != item.code:
                edits.append((word.start, word.end, _same_case(word.text, target.code)))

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
