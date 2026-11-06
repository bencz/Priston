"""NPC shops: what each sells (`*무기판매`, `*방어구판매`, `*잡화판매` in GameServer/NPC/*.npc).

The server reads at most SHOP_LIST_MOST codes a category and leaves out codes outside the item catalogue.
"""

from __future__ import annotations

import re
from pathlib import Path

from gamedata import read_text

SHOP_KEYS = ("*무기판매", "*방어구판매", "*잡화판매")
GOODS_KEY = "*잡화판매"
WORD_NOTHING = "없음"
SHOP_LIST_MOST = 32


def shop_files(directory: Path) -> list[Path]:
    return sorted((path for path in directory.iterdir() if path.is_file() and path.suffix.lower() == ".npc"),
                  key=lambda path: path.name.upper())


def shop_codes(text: str) -> set[str]:
    """Every code (lower case) a shop's lists name."""
    return {word.lower() for key in SHOP_KEYS
            for line in re.finditer(r"^[ \t]*" + re.escape(key) + r"[ \t]+([^\r\n]*)", text, re.M)
            for word in line.group(1).split()}


def plan_shop(text: str, known: set[str], catalogued: set[str]) -> list[tuple[int, int, str]]:
    """Edits that drop the codes that name no item at all (known: the catalogue's codes and the item definitions') and
    sell each life potion's mana potion of the same tier after it, while the category's list stays within
    SHOP_LIST_MOST codes. catalogued holds the codes a shop can sell."""
    edits = []
    sold = shop_codes(text)
    for key in SHOP_KEYS:
        for line in re.finditer(r"^[ \t]*" + re.escape(key) + r"[ \t]+([^\r\n]*)", text, re.M):
            words = line.group(1).split()
            kept = [word for word in words if word == WORD_NOTHING or word.lower() in known]
            codes = len([word for word in kept if word != WORD_NOTHING])
            if key == GOODS_KEY:
                result = []
                for word in kept:
                    result.append(word)
                    mana = "pm" + word.lower()[2:]
                    if word.lower().startswith("pl1") and mana in catalogued and mana not in sold and codes < SHOP_LIST_MOST:
                        result.append(mana.upper() if word.isupper() else mana)
                        sold.add(mana)
                        codes += 1
                kept = result
            if kept != words:
                edits.append((line.start(1), line.end(1), " ".join(kept)))
    return edits


def load_shops(directory: Path) -> list[tuple[Path, str]]:
    return [(path, read_text(path)) for path in shop_files(directory)]
