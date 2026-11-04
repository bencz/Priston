"""Game balancing: generate the experience table and rewrite the server's game data to the design.

    balance.py curve [--design DIR] [--out FILE]
        Writes src/game/actors/progression/LevelTable.h from design/experience.json and prints the curve.
    balance.py experience --server DIR [--design DIR] [--apply]
        Plans every monster's kill experience from its level and role (a spawn file's boss gets boss_kills kills'
        worth, an event monster its override's level and kills); with --apply rewrites the changed *경험치 values in
        DIR/GameServer/Monster.
    balance.py verify --server DIR [--design DIR]
        Fails when a spawn file names a monster no definition has, a spawn boss's name belongs to more than one
        definition (the server would spawn the last), or a monster's experience is not the design's.
"""

from __future__ import annotations

import argparse
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from curve import ExperienceDesign, level_table_header  # noqa: E402
from gamedata import Monster, load_monsters, load_spawns, spawn_bosses, write_text  # noqa: E402

TOOL = Path(__file__).resolve().parent
REPOSITORY = TOOL.parents[1]
DESIGN = TOOL / "design"
LEVEL_TABLE = REPOSITORY / "src" / "game" / "actors" / "progression" / "LevelTable.h"


def planned_experience(design: ExperienceDesign, monster: Monster, bosses: set[Path]) -> int | None:
    """The kill experience the design gives a monster, or None to keep its own (no level, or no experience)."""
    if monster.level is None or not monster.experience or monster.experience <= 0:
        return None
    override = design.overrides.get(monster.path.name, {})
    level = int(override.get("level", monster.level))
    kills = override.get("kills", design.boss_kills if monster.path in bosses else 1)
    return design.kill_experience(level) * int(kills)


def plan_experience(design: ExperienceDesign, server: Path) -> list[tuple[Monster, int]]:
    monsters = load_monsters(server / "GameServer" / "Monster")
    bosses = spawn_bosses(monsters, load_spawns(server / "GameServer" / "Field"))
    changes = []
    for monster in monsters:
        planned = planned_experience(design, monster, bosses)
        if planned is not None and planned != monster.experience:
            changes.append((monster, planned))
    return changes


def verify(design: ExperienceDesign, server: Path) -> list[str]:
    monsters = load_monsters(server / "GameServer" / "Monster")
    spawns = load_spawns(server / "GameServer" / "Field")
    definitions: dict[str, int] = {}
    for monster in monsters:
        definitions[monster.name] = definitions.get(monster.name, 0) + 1
    problems = []
    for spawn in spawns:
        names = [name for name, _ in spawn.actors] + [name for boss in spawn.bosses for name in boss if name]
        problems += [f"{spawn.path.name}: no monster is named {name!r}" for name in names if name not in definitions]
        problems += [f"{spawn.path.name}: the boss {boss!r} names {definitions[boss]} monsters"
                     for boss, _ in spawn.bosses if definitions.get(boss, 0) > 1]
    problems += [f"{monster.path.name}: experience {monster.experience} is not the design's {planned}"
                 for monster, planned in plan_experience(design, server)]
    return problems


def command_curve(arguments: argparse.Namespace) -> int:
    design = ExperienceDesign.load(arguments.design / "experience.json")
    thresholds = design.thresholds()
    with open(arguments.out, "w", encoding="utf-8", newline="\n") as table:
        table.write(level_table_header(thresholds))
    minutes = design.minutes_per_level()
    for level in sorted(set(design.hours_to_reach) | {design.level_max}):
        if level > 1:
            print(f"L{level:3d}: {design.hours_to(level):8.1f} h at x1 (design {design.hours_to_reach.get(level, '-')}), "
                  f"level {level - 1} takes {minutes[level - 2]:7.1f} min, a kill gives {design.kill_experience(level - 1):,}")
    print(f"Wrote {len(thresholds)} thresholds to {arguments.out}")
    return 0


def command_experience(arguments: argparse.Namespace) -> int:
    design = ExperienceDesign.load(arguments.design / "experience.json")
    changes = plan_experience(design, arguments.server)
    for monster, planned in changes:
        print(f"{monster.path.name:40s} L{monster.level:<4d} {monster.experience:>15,} -> {planned:>15,}")
    print(f"{len(changes)} monsters change")
    if arguments.apply:
        locked = [monster.path.name for monster, _ in changes if not os.access(monster.path, os.W_OK)]
        if locked:
            print(f"Nothing applied: read-only files {', '.join(locked)}")
            return 1
        for monster, planned in changes:
            write_text(monster.path, monster.with_experience(planned))
        print(f"Applied to {arguments.server / 'GameServer' / 'Monster'}")
    return 0


def command_verify(arguments: argparse.Namespace) -> int:
    problems = verify(ExperienceDesign.load(arguments.design / "experience.json"), arguments.server)
    for problem in problems:
        print(problem)
    print(f"{len(problems)} problems")
    return 1 if problems else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    curve = commands.add_parser("curve")
    curve.add_argument("--design", type=Path, default=DESIGN)
    curve.add_argument("--out", type=Path, default=LEVEL_TABLE)
    curve.set_defaults(run=command_curve)
    experience = commands.add_parser("experience")
    experience.add_argument("--server", type=Path, required=True)
    experience.add_argument("--design", type=Path, default=DESIGN)
    experience.add_argument("--apply", action="store_true")
    experience.set_defaults(run=command_experience)
    check = commands.add_parser("verify")
    check.add_argument("--server", type=Path, required=True)
    check.add_argument("--design", type=Path, default=DESIGN)
    check.set_defaults(run=command_verify)
    arguments = parser.parse_args(argv)
    return arguments.run(arguments)


if __name__ == "__main__":
    sys.exit(main())
