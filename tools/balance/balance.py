"""Game balancing: generate the experience table and rewrite the server's game data to the design.

    balance.py curve [--design DIR] [--out FILE]
        Writes src/game/actors/progression/LevelTable.h from design/experience.json and prints the curve.
    balance.py content --server DIR [--design DIR] [--apply]
        Prints the monsters and spawn files of design/content.json the server lacks (a monster made from its
        template, see content.py); with --apply writes them, and the spawn points of each of its fields that has none
        (PristonFieldSpawns, built into DIR). Run levels, experience, drops and combat after it.
    balance.py levels --server DIR [--design DIR] [--apply]
        Plans every monster's level from design/levels.json: a file's entry, or for a file a field spawns with none
        yet, its level in the Korean range above 110 stretched to the level cap; with --apply rewrites the changed
        *레벨 values in DIR/GameServer/Monster and adds the new entries to the design. Run experience, drops and combat
        after it.
    balance.py experience --server DIR [--design DIR] [--apply]
        Plans every monster's kill experience from its level and role (a spawn file's boss gets boss_kills kills'
        worth, an event monster its override's level and kills); with --apply rewrites the changed *경험치 values in
        DIR/GameServer/Monster.
    balance.py drops --server DIR [--design DIR] [--apply]
        Plans every monster's drops (design/drops.json): a normal kill's gold and sales the gold_share and the rest of
        the income by level, a spawn boss's gold worth boss_gold_kills kills; a normal monster's last (rarest)
        equipment line at its level and as likely as the median class needs to find a piece every gear_hours, the
        other equipment lines sale_levels_below levels lower and as likely as the sales need; a boss's equipment at
        its level. With --apply rewrites the changed values in DIR/GameServer/Monster.
    balance.py combat --server DIR [--design DIR] [--apply]
        Holds every monster's life, attack, defence, absorption and accuracy to design/combat.json: a normal monster
        within a band of its level's curve (an event monster's at its experience override's level), a spawn boss's
        life a multiple of it; with --apply rewrites the changed values in DIR/GameServer/Monster.
    balance.py fields --server DIR [--design DIR] [--out FILE]
        Writes src/game/world/FieldLevelTable.h (FieldLimitLevel_Table) from design/fields.json and prints each
        field's entry level beside the weighted median level of the monsters DIR/GameServer/Field spawns there.
    balance.py shops --server DIR [--apply]
        Removes the codes that name no item from the NPC shops and sells each life potion's mana potion of the
        same tier beside it; with --apply rewrites DIR/GameServer/NPC.
    balance.py potions --server DIR [--design DIR] [--apply]
        Prints every potion definition whose restore or price is not design/potions.json's; with --apply rewrites them
        in DIR/GameServer/OpenItem.
    balance.py players --server DIR [--design DIR] [--model FILE] [--variant shop|roll|perfect] [--builds]
        Builds every class of design/players.json with PristonBalanceModel (built into DIR), wearing only what the
        NPC shops sell and the spawned monsters (bosses aside) drop and trained in its skills, and prints, for each
        field with spawns at the field's median spawn level, the attacks a kill takes with the class's quickest attack,
        the kills one full life lasts (one attack of each monster fighting it for each of the player's), the kills one
        mana pool pays for, and the attack; --builds also prints each class's build every ten levels.
    balance.py calibrate --server DIR [--design DIR] [--model FILE] [--variant shop|roll|perfect] [--apply]
        Finds, at each level of design/combat.json calibration, the life and mean attack of a normal monster (the
        curves' defence, absorption and accuracy) that give the median class of design/players.json the target attacks
        a kill and kills a life; with --apply writes them as the life and attack curves (by_level).
    balance.py income --server DIR [--design DIR] [--model FILE] [--variant shop|roll|perfect] [--apply]
        Finds, at levels 1, 5 and each level of design/combat.json calibration, the median class's potion gold a
        kill of the curves' normal monster costs (as economy counts it) and the income a kill pays for the potions
        to be design/drops.json potion_share of it, at least enough for the median class's gear to cost gear_share
        of the income of the ten levels before (of gear_least_hours, when they are shorter), and never below a lower
        level's; with --apply writes it as income_per_kill (by_level).
    balance.py economy --server DIR [--design DIR] [--model FILE] [--variant shop|roll|perfect]
        Prints, for each field with spawns at the field's median spawn level, what a kill pays (its gold and the NPC
        sale of the items it drops, weighed as the spawn weighs the monsters), the classes' median gold and number of
        the cheapest shop potions that buy back a kill's life and mana past their regeneration (and the most a class
        spends), the median shop price of the gear they wear and the hours it takes to buy with what the kills leave
        past the potions, the hours of the ten levels below, and the pieces of gear the classes find an hour (median
        and fewest).
    balance.py verify --server DIR [--design DIR]
        Fails when design/content.json names a monster or spawn file the server lacks, a monster's level is not
        design/levels.json's, a spawn file names a monster no definition has, a
        spawn boss's name belongs to more than one definition (the server would spawn the last), a monster's
        experience, drops or combat stats are not the design's, a shop needs the shops command, a potion is not
        design/potions.json's, or FieldLevelTable.h is not design/fields.json's.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from combat import CombatDesign, plan_combat  # noqa: E402
from content import ContentDesign, monster_from_template, spawn_points, spawn_text  # noqa: E402
from curve import ExperienceDesign, level_table_header, round_significant  # noqa: E402
from drops import (GEAR_BAND, DropDesign, GearFinds, apply_edits, catalogue_codes, item_codes, load_items,  # noqa: E402
                   plan_monster, plan_repairs)
from economy import (field_economy, field_value, gear_chains, kill_cost, level_income, load_potion_design,  # noqa: E402
                     load_potions, plan_potion, usable_gear)
from fields import FieldDesign, field_medians, field_stages, field_table_text, plan_entries, spawns_by_stage  # noqa: E402
from gamedata import (Monster, first_definitions, load_monsters, load_spawns, read_text, server_order,  # noqa: E402
                      spawn_bosses, spawned_definitions, write_text)
from levels import LevelDesign, plan_levels  # noqa: E402
from players import (Calibration, Model, MonsterStats, PlayerDesign, best_matchup, calibrate_level,  # noqa: E402
                     obtainable_items, spawn_fights)
from shops import load_shops, plan_shop, shop_codes  # noqa: E402

TOOL = Path(__file__).resolve().parent
REPOSITORY = TOOL.parents[1]
DESIGN = TOOL / "design"
# The income curve also starts below the calibration's first level.
INCOME_LEVELS = (1, 5)
LEVEL_TABLE = REPOSITORY / "src" / "game" / "actors" / "progression" / "LevelTable.h"
FIELD_TABLE = REPOSITORY / "src" / "game" / "world" / "FieldLevelTable.h"
FIELD_CONFIGURATIONS = REPOSITORY / "src" / "game" / "world" / "fields"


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


def plan_drops(design_directory: Path, server: Path) -> list[tuple[Monster, list[tuple[int, int, str]]]]:
    """A table's repairs first (the plan after them reads the repaired table), then its gold and equipment."""
    design = DropDesign.load(design_directory / "drops.json")
    experience = ExperienceDesign.load(design_directory / "experience.json")
    overrides = experience.overrides
    finds = GearFinds(tuple(gear_chains(build) for build in PlayerDesign.load(design_directory / "players.json").classes),
                      1 / (design.gear_hours * experience.kills_per_hour))
    known = catalogue_codes(REPOSITORY)
    items = load_items(server / "GameServer" / "OpenItem", known)
    named = known | item_codes(server / "GameServer" / "OpenItem")
    monsters = load_monsters(server / "GameServer" / "Monster")
    bosses = spawn_bosses(monsters, load_spawns(server / "GameServer" / "Field"))
    plans = []
    for monster in monsters:
        level = overrides.get(monster.path.name, {}).get("level")
        edits = plan_repairs(monster, named) or plan_monster(monster, design, items, known, monster.path in bosses,
                                                             finds, None if level is None else int(level))
        if edits:
            plans.append((monster, edits))
    return plans


def plan_combats(design_directory: Path, server: Path) -> list[tuple[Monster, list[tuple[int, int, str]]]]:
    design = CombatDesign.load(design_directory / "combat.json")
    overrides = ExperienceDesign.load(design_directory / "experience.json").overrides
    monsters = load_monsters(server / "GameServer" / "Monster")
    bosses = spawn_bosses(monsters, load_spawns(server / "GameServer" / "Field"))
    plans = []
    for monster in monsters:
        level = overrides.get(monster.path.name, {}).get("level")
        edits = plan_combat(monster, design, monster.path in bosses, None if level is None else int(level))
        if edits:
            plans.append((monster, edits))
    return plans


def plan_fields(design_directory: Path) -> tuple[str, list[int], dict[int, str], list[str]]:
    """The generated field table's text, the entry levels, the field stages and the design's unknown fields."""
    stages = field_stages(FIELD_CONFIGURATIONS)
    entries, problems = plan_entries(FieldDesign.load(design_directory / "fields.json"), stages)
    return field_table_text(entries, stages), entries, stages, problems


def _find(root: Path, relative: str) -> Path | None:
    """A file under root by a game path (backslashes, any case), as the server's file system finds it."""
    current = root
    for part in relative.replace("\\", "/").split("/"):
        if not current.is_dir():
            return None
        current = next((child for child in current.iterdir() if child.name.lower() == part.lower()), None)
        if current is None:
            return None
    return current


def plan_content(design_directory: Path, server: Path) -> tuple[list[tuple[Path, str]], list[str], list[str]]:
    """The monster and spawn files of the content design the server lacks, with their text, and the design's problems
    (a missing template or model), and its fields without spawn points. Files are found whatever their case, as the
    server's file system finds them."""
    design = ContentDesign.load(design_directory / "content.json")
    files: list[tuple[Path, str]] = []
    problems: list[str] = []
    unplaced: list[str] = []
    monsters = server / "GameServer" / "Monster"
    for name, entry in design.monsters.items():
        model = entry.model[:-4] + ".inx" if entry.model.lower().endswith(".ini") else entry.model
        if not _find(server, model):
            problems.append(f"{name}: the model {entry.model} is not in the server")
        if _find(server, f"GameServer/Monster/{name}"):
            continue
        template = _find(server, f"GameServer/Monster/{entry.template}")
        if not template:
            problems.append(f"{name}: the template {entry.template} does not exist")
            continue
        files.append((monsters / name, monster_from_template(read_text(template), entry)))
    for stage, spawn in design.fields.items():
        if not _find(server, f"GameServer/Field/{stage}.spm"):
            files.append((server / "GameServer" / "Field" / f"{stage}.spm", spawn_text(spawn)))
        points = _find(server, f"GameServer/Field/{stage}.spp")
        if not points or not spawn_points(points):
            unplaced.append(stage)
    return files, problems, unplaced


def plan_potions(design_directory: Path, server: Path) -> list[tuple[Path, str, list[tuple[int, int, str]]]]:
    design = load_potion_design(design_directory / "potions.json")
    plans = []
    for path in sorted((path for path in (server / "GameServer" / "OpenItem").iterdir()
                        if path.is_file() and path.suffix.lower() == ".txt"), key=server_order):
        text = read_text(path)
        edits = plan_potion(text, design)
        if edits:
            plans.append((path, text, edits))
    return plans


def plan_shops(server: Path) -> list[tuple[Path, str, list[tuple[int, int, str]]]]:
    known = catalogue_codes(REPOSITORY)
    named = known | item_codes(server / "GameServer" / "OpenItem")
    plans = []
    for path, text in load_shops(server / "GameServer" / "NPC"):
        edits = plan_shop(text, named, known)
        if edits:
            plans.append((path, text, edits))
    return plans


def verify(design_directory: Path, server: Path) -> list[str]:
    files, content_problems, unplaced = plan_content(design_directory, server)
    design = ExperienceDesign.load(design_directory / "experience.json")
    monsters = load_monsters(server / "GameServer" / "Monster")
    spawns = load_spawns(server / "GameServer" / "Field")
    definitions: dict[str, int] = {}
    for monster in monsters:
        definitions[monster.name] = definitions.get(monster.name, 0) + 1
    changes, added = plan_levels(LevelDesign.load(design_directory / "levels.json"), monsters,
                                 spawned_definitions(monsters, spawns))
    problems = content_problems + [f"{path.name}: the content design's file is missing (run the content command)"
                                   for path, _ in files]
    problems += [f"{stage}: the content design's field has no spawn points (run the content command)"
                 for stage in unplaced]
    problems += [f"{monster.path.name}: level {monster.level} is not the design's {level}"
                for monster, level in changes if monster.path.name not in added]
    problems += [f"{name}: the level design has no entry (run the levels command)" for name in added]
    for spawn in spawns:
        names = [name for name, _ in spawn.actors] + [name for boss in spawn.bosses for name in boss if name]
        problems += [f"{spawn.path.name}: no monster is named {name!r}" for name in names if name not in definitions]
        problems += [f"{spawn.path.name}: the boss {boss!r} names {definitions[boss]} monsters"
                     for boss, _ in spawn.bosses if definitions.get(boss, 0) > 1]
    problems += [f"{monster.path.name}: experience {monster.experience} is not the design's {planned}"
                 for monster, planned in plan_experience(design, server)]
    problems += [f"{monster.path.name}: {len(edits)} drop values are not the design's"
                 for monster, edits in plan_drops(design_directory, server)]
    problems += [f"{monster.path.name}: {len(edits)} combat values are not the design's"
                 for monster, edits in plan_combats(design_directory, server)]
    problems += [f"{path.name}: the shop lists need the shops command" for path, _, _ in plan_shops(server)]
    problems += [f"{path.name}: the potion is not the design's" for path, _, _ in plan_potions(design_directory, server)]
    return problems


def verify_fields(design_directory: Path, table_path: Path = FIELD_TABLE) -> list[str]:
    """The design names configured fields and the generated table is current."""
    table, _, _, problems = plan_fields(design_directory)
    if not table_path.exists() or table_path.read_text(encoding="utf-8") != table:
        problems.append(f"{table_path.name} is not the design's: run the fields command")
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


def command_content(arguments: argparse.Namespace) -> int:
    files, problems, unplaced = plan_content(arguments.design, arguments.server)
    for problem in problems:
        print(problem)
    for path, _ in files:
        print(f"{path.parent.name}/{path.name}")
    print(f"{len(files)} files to write")
    if problems:
        return 1
    if arguments.apply:
        for path, text in files:
            write_text(path, text)
        stages = {stage.lower(): number for number, stage in field_stages(FIELD_CONFIGURATIONS).items()}
        tool = arguments.server / ("PristonFieldSpawns.exe" if os.name == "nt" else "PristonFieldSpawns")
        for stage in ContentDesign.load(arguments.design / "content.json").fields:
            points = arguments.server / "GameServer" / "Field" / f"{stage}.spp"
            if stage not in unplaced:
                continue
            if stage.lower() not in stages:
                print(f"{stage}: no configured field has this stage")
                return 1
            result = subprocess.run([str(tool.resolve()), str(stages[stage.lower()]), str(points.resolve())],
                                    cwd=arguments.server, capture_output=True, text=True)
            print(result.stdout.strip() or result.stderr.strip())
            if result.returncode:
                return result.returncode
        print(f"Applied to {arguments.server / 'GameServer'}")
    return 0


def command_levels(arguments: argparse.Namespace) -> int:
    path = arguments.design / "levels.json"
    design = LevelDesign.load(path)
    monsters = load_monsters(arguments.server / "GameServer" / "Monster")
    changes, added = plan_levels(design, monsters,
                                 spawned_definitions(monsters, load_spawns(arguments.server / "GameServer" / "Field")))
    for monster, level in changes:
        print(f"{monster.path.name:36s} L{monster.level} -> L{level}" + ("  (new entry)" if monster.path.name in added else ""))
    print(f"{len(changes)} monsters change, {len(added)} new entries")
    if arguments.apply:
        for monster, level in changes:
            write_text(monster.path, monster.with_level(level))
        if added:
            design.monsters.update(added)
            with open(path, "w", encoding="utf-8", newline="\n") as out:
                out.write(design.to_json())
        print(f"Applied to {arguments.server / 'GameServer' / 'Monster'}")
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


def command_drops(arguments: argparse.Namespace) -> int:
    plans = plan_drops(arguments.design, arguments.server)
    for monster, edits in plans:
        changes = ", ".join(f"{monster.text[start:end] or '+'} -> {text.strip()}" for start, end, text in sorted(edits)[:6])
        print(f"{monster.path.name:36s} L{monster.level:<4d} {changes}")
    print(f"{len(plans)} monsters change")
    if arguments.apply:
        locked = [monster.path.name for monster, _ in plans if not os.access(monster.path, os.W_OK)]
        if locked:
            print(f"Nothing applied: read-only files {', '.join(locked)}")
            return 1
        for _ in range(4):
            for monster, edits in plans:
                write_text(monster.path, apply_edits(monster.text, edits))
            plans = plan_drops(arguments.design, arguments.server)
            if not plans:
                break
        if plans:
            print(f"{len(plans)} monsters still change after four passes: {plans[0][0].path.name}")
            return 1
        print(f"Applied to {arguments.server / 'GameServer' / 'Monster'}")
    return 0


def command_combat(arguments: argparse.Namespace) -> int:
    plans = plan_combats(arguments.design, arguments.server)
    for monster, edits in plans:
        changes = ", ".join(f"{monster.text[start:end]} -> {text}" for start, end, text in sorted(edits))
        print(f"{monster.path.name:36s} L{monster.level:<4d} {changes}")
    print(f"{len(plans)} monsters change")
    if arguments.apply:
        locked = [monster.path.name for monster, _ in plans if not os.access(monster.path, os.W_OK)]
        if locked:
            print(f"Nothing applied: read-only files {', '.join(locked)}")
            return 1
        for monster, edits in plans:
            write_text(monster.path, apply_edits(monster.text, edits))
        print(f"Applied to {arguments.server / 'GameServer' / 'Monster'}")
    return 0


def command_fields(arguments: argparse.Namespace) -> int:
    table, entries, stages, problems = plan_fields(arguments.design)
    for problem in problems:
        print(problem)
    if problems:
        return 1
    medians = field_medians(stages, load_spawns(arguments.server / "GameServer" / "Field"),
                            load_monsters(arguments.server / "GameServer" / "Monster"))
    print("field stage                            entry  spawn median")
    for field, level in enumerate(entries):
        median = f"{medians[field]:6.1f}" if field in medians else "     -"
        print(f"{field:5d} {stages.get(field, '-'):32s} {level:5d}  {median}")
    with open(arguments.out, "w", encoding="utf-8", newline="\n") as header:
        header.write(table)
    print(f"Wrote {len(entries)} entry levels to {arguments.out}")
    return 0


def command_shops(arguments: argparse.Namespace) -> int:
    plans = plan_shops(arguments.server)
    for path, text, edits in plans:
        for start, end, replacement in edits:
            print(f"{path.name:28s} {text[start:end]} -> {replacement}")
    print(f"{len(plans)} shops change")
    if arguments.apply:
        locked = [path.name for path, _, _ in plans if not os.access(path, os.W_OK)]
        if locked:
            print(f"Nothing applied: read-only files {', '.join(locked)}")
            return 1
        for path, text, edits in plans:
            write_text(path, apply_edits(text, edits))
        print(f"Applied to {arguments.server / 'GameServer' / 'NPC'}")
    return 0


def command_potions(arguments: argparse.Namespace) -> int:
    plans = plan_potions(arguments.design, arguments.server)
    for path, text, edits in plans:
        print(f"{path.name:16s} " + ", ".join(f"{text[start:end]!r} -> {value!r}" for start, end, value in edits))
    print(f"{len(plans)} potions change")
    if arguments.apply:
        for path, text, edits in plans:
            write_text(path, apply_edits(text, edits))
        print(f"Applied to {arguments.server / 'GameServer' / 'OpenItem'}")
    return 0


def open_model(arguments: argparse.Namespace, monsters: list[Monster], spawns: list) -> Model:
    """PristonBalanceModel in the server directory, its gear limited to the obtainable items."""
    executable = arguments.model or arguments.server / ("PristonBalanceModel.exe" if os.name == "nt" else "PristonBalanceModel")
    model = Model(executable, arguments.server)
    model.allow(obtainable_items(monsters, spawns, spawn_bosses(monsters, spawns),
                                 load_shops(arguments.server / "GameServer" / "NPC"),
                                 DropDesign.load(arguments.design / "drops.json").special_items))
    return model


def command_players(arguments: argparse.Namespace) -> int:
    design = PlayerDesign.load(arguments.design / "players.json")
    spawns = load_spawns(arguments.server / "GameServer" / "Field")
    monsters = load_monsters(arguments.server / "GameServer" / "Monster")
    stages = field_stages(FIELD_CONFIGURATIONS)
    medians = field_medians(stages, spawns, monsters)
    by_stage = spawns_by_stage(spawns)
    level_max = ExperienceDesign.load(arguments.design / "experience.json").level_max
    model = open_model(arguments, monsters, spawns)
    try:
        if arguments.builds:
            for build in design.classes:
                print(build.name)
                for level in [1] + list(range(10, level_max + 1, 10)):
                    player = model.player(build, level, design.tier(level), arguments.variant, design.reserve)
                    print(f"  L{level:3d} stats {player['stats']} damage {player['damage'][0]}-{player['damage'][1]} "
                          f"rating {player['attack_rating']} crit {player['critical']} defence {player['defence']} "
                          f"absorb {player['absorption']} block {player['block']} life {player['life']} "
                          f"items {' '.join(player['items'])}" + (f" unworn {' '.join(player['unworn'])}" if player['unworn'] else ""))
        print("Attacks a kill takes / kills one life lasts / kills one mana pool pays for, with the quickest attack")
        print(f"{'field':34s} {'lvl':>4s} " + " ".join(f"{build.name[:16]:>17s}" for build in design.classes))
        used: list[tuple[int, str, list[str]]] = []
        for field in sorted(medians, key=lambda number: medians[number]):
            level = round(medians[field])
            fights = spawn_fights(by_stage[stages[field].lower()], monsters)
            if not fights:
                continue
            cells = []
            attacks = []
            for build in design.classes:
                player = model.player(build, level, design.tier(level), arguments.variant, design.reserve)
                result = best_matchup(model, build, player, fights, design)
                cells.append(f"{min(result.attacks_to_kill, 999):5.1f}/{min(result.kills_per_life, 999):5.1f}/"
                             f"{min(result.kills_per_mana, 999):5.1f}")
                attacks.append(result.attack)
            print(f"{field:3d} {stages[field]:30s} {level:4d} " + " ".join(cells))
            used.append((field, stages[field], attacks))
        print("The attack each class uses")
        for field, stage, attacks in used:
            print(f"{field:3d} {stage:30s} " + " | ".join(f"{attack[:16]:16s}" for attack in attacks))
    finally:
        model.close()
    return 0


def command_calibrate(arguments: argparse.Namespace) -> int:
    combat_path = arguments.design / "combat.json"
    data = json.loads(combat_path.read_text(encoding="utf-8"))
    combat = CombatDesign.load(combat_path)
    calibration = Calibration.of(data["calibration"])
    design = PlayerDesign.load(arguments.design / "players.json")
    model = open_model(arguments, load_monsters(arguments.server / "GameServer" / "Monster"),
                       load_spawns(arguments.server / "GameServer" / "Field"))
    lives: dict[str, int] = {}
    attacks: dict[str, int] = {}
    try:
        print(f"A normal monster against the median class: {calibration.attacks_per_kill:g} attacks a kill, "
              f"{calibration.kills_per_life:g} kills a life")
        for level in sorted(calibration.levels):
            life, attack, attacks_to_kill, kills_per_life = calibrate_level(
                model, design, combat.curve, calibration, level, arguments.variant,
                least_life=max(lives.values(), default=0), least_attack=max(attacks.values(), default=0))
            lives[str(level)] = combat.rounded(life)
            attacks[str(level)] = combat.rounded(attack)
            print(f"L{level:3d} life {combat.curve('life', level):10,.0f} -> {lives[str(level)]:10,d}  attack "
                  f"{combat.curve('attack', level):7,.0f} -> {attacks[str(level)]:7,d}  "
                  f"({attacks_to_kill:.1f} attacks, {kills_per_life:.1f} kills)")
    finally:
        model.close()
    if arguments.apply:
        data["curves"]["life"] = {"by_level": lives}
        data["curves"]["attack"] = {"by_level": attacks}
        with open(combat_path, "w", encoding="utf-8", newline="\n") as out:
            out.write(design_json(data))
        print(f"Wrote the life and attack curves to {combat_path}")
    return 0


def command_income(arguments: argparse.Namespace) -> int:
    combat_path = arguments.design / "combat.json"
    combat = CombatDesign.load(combat_path)
    calibration = Calibration.of(json.loads(combat_path.read_text(encoding="utf-8"))["calibration"])
    design = PlayerDesign.load(arguments.design / "players.json")
    drops_path = arguments.design / "drops.json"
    drops = DropDesign.load(drops_path)
    data = arguments.server / "GameServer"
    potions = load_potions(data / "OpenItem", set().union(*(shop_codes(text) for _, text in load_shops(data / "NPC"))))
    prices = {code: item.price for code, item in load_items(data / "OpenItem", catalogue_codes(REPOSITORY)).items()}
    experience = ExperienceDesign.load(arguments.design / "experience.json")
    seconds = 3600 / experience.kills_per_hour
    model = open_model(arguments, load_monsters(data / "Monster"), load_spawns(data / "Field"))
    incomes: dict[str, int] = {}
    try:
        print(f"The income a normal kill pays: its potions {drops.potion_share:.0%} of it, the gear at most "
              f"{drops.gear_share:.0%} of the {GEAR_BAND} levels before ({drops.gold_share:.0%} gold, the rest sales)")
        for level in sorted(set(calibration.levels) | set(INCOME_LEVELS)):
            band_kills = max(experience.hours_to(level) - experience.hours_to(max(1, level - GEAR_BAND)),
                             drops.gear_least_hours) * experience.kills_per_hour
            row = level_income(model, design, combat.curve, calibration, level, arguments.variant, potions, prices,
                               seconds, band_kills, drops.potion_share, drops.gear_share)
            incomes[str(level)] = max(round_significant(row.income, drops.significant_digits),
                                      max(incomes.values(), default=1))
            print(f"L{level:3d} potions {row.potion_gold:8,.1f} gear {row.gear_price:12,.0f} -> income "
                  f"{incomes[str(level)]:9,d} ({row.potion_gold / incomes[str(level)]:4.0%} potions; "
                  f"now {drops.income.at(level):9,.0f})")
    finally:
        model.close()
    if arguments.apply:
        text = drops_path.read_text(encoding="utf-8")
        line = re.compile(r'^  "income_per_kill": .*,$', re.M)
        if len(line.findall(text)) != 1:
            raise ValueError(f"{drops_path.name} has no one-line income_per_kill entry")
        text = line.sub(lambda match: '  "income_per_kill": ' + json.dumps({"by_level": incomes}) + ",", text)
        with open(drops_path, "w", encoding="utf-8", newline="\n") as out:
            out.write(text)
        print(f"Wrote the income curve to {drops_path}")
    return 0


def command_economy(arguments: argparse.Namespace) -> int:
    design = PlayerDesign.load(arguments.design / "players.json")
    experience = ExperienceDesign.load(arguments.design / "experience.json")
    special = DropDesign.load(arguments.design / "drops.json").special_items
    data = arguments.server / "GameServer"
    spawns = load_spawns(data / "Field")
    monsters = load_monsters(data / "Monster")
    first = first_definitions(monsters)
    stages = field_stages(FIELD_CONFIGURATIONS)
    medians = field_medians(stages, spawns, monsters)
    by_stage = spawns_by_stage(spawns)
    catalogued = catalogue_codes(REPOSITORY)
    items = load_items(data / "OpenItem", catalogued)
    prices = {code: item.price for code, item in items.items()}
    potions = load_potions(data / "OpenItem", set().union(*(shop_codes(text) for _, text in load_shops(data / "NPC"))))
    seconds = 3600 / experience.kills_per_hour
    model = open_model(arguments, monsters, spawns)
    try:
        print(f"A kill of each field's spawns, {seconds:g} s at {experience.kills_per_hour:g} kills an hour; potions and "
              "gear are the classes' median (most potion gold, fewest pieces)")
        print(f"{'field':34s} {'lvl':>4s} {'gold':>8s} {'sales':>9s} {'potion gold':>17s} {'share':>12s} "
              f"{'potions':>7s} {'gear price':>11s} {'gear h':>7s} {f'{GEAR_BAND} lvl h':>8s} {'gear/h':>13s}")
        for number in sorted(medians, key=lambda field: medians[field]):
            spawn = by_stage[stages[number].lower()]
            fights = spawn_fights(spawn, monsters)
            if not fights:
                continue
            level = round(medians[number])
            value = field_value([(first[name], weight) for name, weight in spawn.actors
                                 if name in first and weight > 0 and MonsterStats.of(first[name])], items, catalogued)
            costs = []
            found = []
            for build in design.classes:
                player = model.player(build, level, design.tier(level), arguments.variant, design.reserve)
                costs.append(kill_cost(player, best_matchup(model, build, player, fights, design), potions, seconds,
                                       prices))
                found.append(usable_gear(value, items, gear_chains(build), level, special) * experience.kills_per_hour)
            row = field_economy(value.income, costs, found)
            band = experience.hours_to(level) - experience.hours_to(max(1, level - GEAR_BAND))
            share = f"{row.potion_share:5.0%} ({row.potion_gold_most / row.income:4.0%})" if row.income else "-"
            print(f"{number:3d} {stages[number]:30s} {level:4d} {value.gold:8,.0f} {value.sales:9,.0f} "
                  f"{row.potion_gold:7,.0f} ({row.potion_gold_most:7,.0f}) {share:>12s} {row.potions:7.2f} "
                  f"{row.gear_price:11,.0f} {row.gear_hours(experience.kills_per_hour):7.1f} {band:8.1f} "
                  f"{row.gear_per_hour:5.2f} ({row.gear_per_hour_least:5.2f})")
    finally:
        model.close()
    return 0


def design_json(data: dict) -> str:
    """A design file's JSON: two-space indents, each curve and each list of numbers on one line."""
    curves = ",\n".join(f'    "{name}": {json.dumps(curve)}' for name, curve in data["curves"].items())
    rest = {key: value for key, value in data.items() if key != "curves"}
    body = re.sub(r"\[([-0-9.,\s]+)\]", lambda match: "[" + ", ".join(part.strip() for part in match.group(1).split(",")) + "]",
                  json.dumps(rest, indent=2)[1:-1].strip())
    return "{\n  \"curves\": {\n" + curves + "\n  },\n  " + body + "\n}\n"


def command_verify(arguments: argparse.Namespace) -> int:
    problems = verify(arguments.design, arguments.server) + verify_fields(arguments.design)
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
    content = commands.add_parser("content")
    content.add_argument("--server", type=Path, required=True)
    content.add_argument("--design", type=Path, default=DESIGN)
    content.add_argument("--apply", action="store_true")
    content.set_defaults(run=command_content)
    levels = commands.add_parser("levels")
    levels.add_argument("--server", type=Path, required=True)
    levels.add_argument("--design", type=Path, default=DESIGN)
    levels.add_argument("--apply", action="store_true")
    levels.set_defaults(run=command_levels)
    experience = commands.add_parser("experience")
    experience.add_argument("--server", type=Path, required=True)
    experience.add_argument("--design", type=Path, default=DESIGN)
    experience.add_argument("--apply", action="store_true")
    experience.set_defaults(run=command_experience)
    drops = commands.add_parser("drops")
    drops.add_argument("--server", type=Path, required=True)
    drops.add_argument("--design", type=Path, default=DESIGN)
    drops.add_argument("--apply", action="store_true")
    drops.set_defaults(run=command_drops)
    combat = commands.add_parser("combat")
    combat.add_argument("--server", type=Path, required=True)
    combat.add_argument("--design", type=Path, default=DESIGN)
    combat.add_argument("--apply", action="store_true")
    combat.set_defaults(run=command_combat)
    fields = commands.add_parser("fields")
    fields.add_argument("--server", type=Path, required=True)
    fields.add_argument("--design", type=Path, default=DESIGN)
    fields.add_argument("--out", type=Path, default=FIELD_TABLE)
    fields.set_defaults(run=command_fields)
    shops = commands.add_parser("shops")
    shops.add_argument("--server", type=Path, required=True)
    shops.add_argument("--apply", action="store_true")
    shops.set_defaults(run=command_shops)
    potions = commands.add_parser("potions")
    potions.add_argument("--server", type=Path, required=True)
    potions.add_argument("--design", type=Path, default=DESIGN)
    potions.add_argument("--apply", action="store_true")
    potions.set_defaults(run=command_potions)
    players = commands.add_parser("players")
    players.add_argument("--server", type=Path, required=True)
    players.add_argument("--design", type=Path, default=DESIGN)
    players.add_argument("--model", type=Path)
    players.add_argument("--variant", choices=("shop", "roll", "perfect"), default="roll")
    players.add_argument("--builds", action="store_true")
    players.set_defaults(run=command_players)
    calibrate = commands.add_parser("calibrate")
    calibrate.add_argument("--server", type=Path, required=True)
    calibrate.add_argument("--design", type=Path, default=DESIGN)
    calibrate.add_argument("--model", type=Path)
    calibrate.add_argument("--variant", choices=("shop", "roll", "perfect"), default="roll")
    calibrate.add_argument("--apply", action="store_true")
    calibrate.set_defaults(run=command_calibrate)
    income = commands.add_parser("income")
    income.add_argument("--server", type=Path, required=True)
    income.add_argument("--design", type=Path, default=DESIGN)
    income.add_argument("--model", type=Path)
    income.add_argument("--variant", choices=("shop", "roll", "perfect"), default="roll")
    income.add_argument("--apply", action="store_true")
    income.set_defaults(run=command_income)
    economy = commands.add_parser("economy")
    economy.add_argument("--server", type=Path, required=True)
    economy.add_argument("--design", type=Path, default=DESIGN)
    economy.add_argument("--model", type=Path)
    economy.add_argument("--variant", choices=("shop", "roll", "perfect"), default="roll")
    economy.set_defaults(run=command_economy)
    check = commands.add_parser("verify")
    check.add_argument("--server", type=Path, required=True)
    check.add_argument("--design", type=Path, default=DESIGN)
    check.set_defaults(run=command_verify)
    sys.stdout.reconfigure(encoding="utf-8")
    arguments = parser.parse_args(argv)
    return arguments.run(arguments)


if __name__ == "__main__":
    sys.exit(main())
