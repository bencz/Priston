"""Monster levels above the Korean content's range, stretched to the level cap.

The data's monsters follow the Korean service's scale, whose content above `above` (110) ends at `from_top` (140,
Land of Nurwn's boss). `design/levels.json` stretches that range onto `above` .. `to_top` (180, the level cap) in
proportion, so every level up to the cap has its field and the fields keep their order. The scale is the fields':
it covers the monsters a field spawn file brings (gamedata.spawned_definitions), not quest, event or summoned ones. A
monster file's level is its entry in `monsters`; a spawned file with a level in the stretched range and no entry yet (a
newly added monster, at its Korean level) gets the stretched level, once.
"""

from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path

from gamedata import Monster


@dataclass
class LevelDesign:
    above: int
    from_top: int
    to_top: int
    monsters: dict[str, int] = field(default_factory=dict)

    @staticmethod
    def load(path: Path) -> "LevelDesign":
        return LevelDesign.of_text(path.read_text(encoding="utf-8"))

    @staticmethod
    def of_text(text: str) -> "LevelDesign":
        data = json.loads(text)
        scale = data["scale"]
        return LevelDesign(above=int(scale["above"]), from_top=int(scale["from_top"]), to_top=int(scale["to_top"]),
                           monsters={name: int(level) for name, level in data.get("monsters", {}).items()})

    def stretched(self, level: int) -> int:
        """A Korean level's level on the stretched scale; one outside (above, from_top] stays."""
        if level <= self.above or level > self.from_top:
            return level
        return round(self.above + (level - self.above) * (self.to_top - self.above) / (self.from_top - self.above))

    def to_json(self) -> str:
        """The design file: the scale, then each monster on its own line in file name order."""
        lines = ",\n".join(f"    {json.dumps(name, ensure_ascii=False)}: {level}"
                           for name, level in sorted(self.monsters.items()))
        scale = json.dumps({"above": self.above, "from_top": self.from_top, "to_top": self.to_top})
        return "{\n  \"scale\": " + scale + ",\n  \"monsters\": {\n" + lines + "\n  }\n}\n"


def plan_levels(design: LevelDesign, monsters: list[Monster], spawned: set[Path]) -> tuple[list[tuple[Monster, int]],
                                                                                          dict[str, int]]:
    """The monsters whose level is not the design's, with the level; and the entries a newly stretched spawned file
    adds."""
    changes = []
    added = {}
    for monster in monsters:
        name = monster.path.name
        if name in design.monsters:
            level = design.monsters[name]
        elif monster.path in spawned and monster.level is not None and design.stretched(monster.level) != monster.level:
            level = added[name] = design.stretched(monster.level)
        else:
            continue
        if monster.level != level:
            changes.append((monster, level))
    return changes, added
