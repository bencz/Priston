import dataclasses
import re
import shutil
import struct
import sys
import tempfile
import json
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
REPOSITORY = TOOLS.parent
sys.path.insert(0, str(TOOLS / "balance"))
import balance  # noqa: E402
from combat import CombatDesign, Curve, plan_combat  # noqa: E402
from content import ContentDesign, MonsterDesign, SpawnDesign, monster_from_template, spawn_text  # noqa: E402
from curve import ExperienceDesign, level_table_header  # noqa: E402
from drops import (DropDesign, GearFinds, Item, _shared_weights, apply_edits, catalogue_codes, load_items,  # noqa: E402
                   parse_table, plan_monster, plan_repairs)
from economy import (Potion, PotionDesign, cheapest, drop_value, field_economy, field_value, gear_chains,  # noqa: E402
                     kill_cost, load_potions, plan_potion, usable_gear)
from fields import FieldDesign, field_medians, field_stages, field_table_text, plan_entries, weighted_median  # noqa: E402
from gamedata import Monster, SpawnFile, load_monsters, load_spawns, spawn_bosses, spawned_definitions  # noqa: E402
from levels import LevelDesign, plan_levels  # noqa: E402
from players import ClassBuild, Matchup, MonsterStats, matchup, reference_monster  # noqa: E402
from shops import plan_shop  # noqa: E402

DESIGN = ExperienceDesign.load(TOOLS / "balance" / "design" / "experience.json")
DROPS = DropDesign.load(TOOLS / "balance" / "design" / "drops.json")
COMBAT = CombatDesign.load(TOOLS / "balance" / "design" / "combat.json")


def write_cp949(path: Path, text: str) -> None:
    path.write_bytes(text.encode("cp949"))


def design_without_content(folder: Path) -> Path:
    """A copy of the design whose content design names nothing, for a server made in a test."""
    design = folder / "design"
    shutil.copytree(TOOLS / "balance" / "design", design)
    (design / "content.json").write_text('{"monsters": {}, "fields": {}}', encoding="utf-8")
    return design


def monster_text(name: str, level: int, experience: int) -> str:
    return (f'*이름\t\t\t"{name}"\r\n*레벨\t\t\t{level}\r\n//몬스터 사망시 경험치\r\n'
            f'*경험치\t\t\t{experience}\r\n*아이템\t\t1515\t없음\r\n')


class CurveTests(unittest.TestCase):
    def test_every_level_takes_longer_and_costs_more(self):
        minutes = DESIGN.minutes_per_level()
        costs = DESIGN.level_costs()
        self.assertEqual(len(DESIGN.thresholds()), DESIGN.level_max)
        self.assertTrue(all(b > a for a, b in zip(minutes, minutes[1:])))
        self.assertTrue(all(b > a for a, b in zip(costs, costs[1:])))

    def test_anchors_hold(self):
        for level, hours in DESIGN.hours_to_reach.items():
            if level > 1:
                self.assertAlmostEqual(DESIGN.hours_to(level) / hours, 1.0, delta=0.08, msg=f"level {level}")

    def test_generated_table_matches_the_design(self):
        table = (REPOSITORY / "src" / "game" / "actors" / "progression" / "LevelTable.h").read_text(encoding="utf-8")
        self.assertEqual(table, level_table_header(DESIGN.thresholds()), "LevelTable.h is not the design's curve")
        playsub = (REPOSITORY / "src" / "game" / "world" / "playsub.h").read_bytes().decode("cp949")
        self.assertIn(f"#define CHAR_LEVEL_MAX {DESIGN.level_max}", playsub)


class GameDataTests(unittest.TestCase):
    def test_experience_rewrites_only_its_digits(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "10_Test.inf"
            write_cp949(path, monster_text("테스트", 10, 1234))
            monster = Monster.load(path)
            self.assertEqual((monster.name, monster.level, monster.experience), ("테스트", 10, 1234))
            rewritten = monster.with_experience(987654).encode("cp949")
            self.assertEqual(rewritten, path.read_bytes().replace(b"1234", b"987654"))

    def test_load_order_and_boss_resolution_follow_the_server(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            monsters = root / "Monster"
            fields = root / "Field"
            monsters.mkdir()
            fields.mkdir()
            write_cp949(monsters / "AB.inf", monster_text("보스", 50, 10))
            write_cp949(monsters / "A_b.inf", monster_text("보스", 60, 10))
            write_cp949(monsters / "aa.inf", monster_text("졸개", 40, 10))
            write_cp949(monsters / "Upper.INF", monster_text("대문자", 20, 10) + "*레벨\t\t\t25\r\n")
            write_cp949(fields / "test.ase.spm",
                        '//*출연자두목\t"졸개"\t1 2 3\r\n*출연자두목\t"보스"\t"졸개"\t4\t1 2 3\r\n*출연자\t"졸개"\t10\r\n'
                        '*boss_actor\t대문자\t1 2 3\r\n*Actor\t대문자\t5\r\n')
            loaded = load_monsters(monsters)
            self.assertEqual([monster.path.name for monster in loaded], ["aa.inf", "AB.inf", "A_b.inf", "Upper.INF"])
            self.assertEqual(loaded[3].level, 25, "a repeated key does not keep its last value")
            spawns = load_spawns(fields)
            self.assertEqual(spawns[0].bosses, [("보스", "졸개"), ("대문자", "")])
            self.assertEqual(spawns[0].actors, [("졸개", 10), ("대문자", 5)])
            self.assertEqual(spawn_bosses(loaded, spawns), {monsters / "A_b.inf", monsters / "Upper.INF"})


class ExperiencePlanTests(unittest.TestCase):
    def test_roles_and_application(self):
        with tempfile.TemporaryDirectory() as folder:
            server = Path(folder)
            monsters = server / "GameServer" / "Monster"
            fields = server / "GameServer" / "Field"
            monsters.mkdir(parents=True)
            fields.mkdir(parents=True)
            (server / "GameServer" / "OpenItem").mkdir()
            (server / "GameServer" / "NPC").mkdir()
            write_cp949(monsters / "50_Normal.inf", monster_text("보통", 50, 1))
            write_cp949(monsters / "50_Boss.inf", monster_text("두목", 50, 1))
            write_cp949(monsters / "Siege.inf", monster_text("성문", 80, 0))
            write_cp949(monsters / "Spooky.inf", monster_text("유령", 8, 5))
            write_cp949(fields / "f.ase.spm", '*출연자두목\t"두목"\t"보통"\t2\t0 1 2\r\n')
            changes = {monster.path.name: planned for monster, planned in balance.plan_experience(DESIGN, server)}
            normal = DESIGN.kill_experience(50)
            self.assertEqual(changes["50_Normal.inf"], normal)
            self.assertEqual(changes["50_Boss.inf"], normal * int(DESIGN.boss_kills))
            spooky = DESIGN.overrides["Spooky.inf"]
            self.assertEqual(changes["Spooky.inf"], DESIGN.kill_experience(spooky["level"]) * spooky["kills"])
            self.assertNotIn("Siege.inf", changes)
            balance.main(["experience", "--server", str(server), "--apply"])
            self.assertEqual(balance.plan_experience(DESIGN, server), [])
            text = (monsters / "50_Boss.inf").read_bytes().decode("cp949")
            self.assertIsNotNone(re.search(rf"\*경험치\t\t\t{normal * int(DESIGN.boss_kills)}\r\n", text))
            balance.main(["drops", "--server", str(server), "--apply"])
            self.assertEqual(balance.verify(design_without_content(server), server), [])

    def test_verify_finds_missing_names_shared_bosses_and_stale_experience(self):
        with tempfile.TemporaryDirectory() as folder:
            server = Path(folder)
            monsters = server / "GameServer" / "Monster"
            fields = server / "GameServer" / "Field"
            monsters.mkdir(parents=True)
            fields.mkdir(parents=True)
            (server / "GameServer" / "OpenItem").mkdir()
            (server / "GameServer" / "NPC").mkdir()
            write_cp949(monsters / "50_Boss.inf", monster_text("두목", 50, DESIGN.kill_experience(50)))
            write_cp949(monsters / "51_Boss.inf", monster_text("두목", 51, DESIGN.kill_experience(51)))
            write_cp949(fields / "f.ase.spm", '*출연자두목\t"두목"\t"없는 졸개"\t2\t0 1 2\r\n')
            problems = balance.verify(design_without_content(server), server)
            self.assertTrue(any("'없는 졸개'" in problem for problem in problems), problems)
            self.assertTrue(any("names 2 monsters" in problem for problem in problems), problems)
            self.assertTrue(any(problem.startswith("51_Boss.inf: experience") for problem in problems), problems)



ITEMS = {code: Item(code, level, 100) for code, level in
         (("wa101", 1), ("wa110", 40), ("wa111", 40), ("wa116", 80), ("wa117", 80), ("wa120", 80), ("wa151", 80),
          ("wa125", 100), ("ds110", 40), ("ds116", 80), ("da101", 1), ("da110", 40), ("da120", 98), ("da124", 102), ("da301", 130),
          ("pl104", 0))}


# Three classes: one wears axes and armour, one shields, one axes; the median class finds a piece every 100 kills.
FINDS = GearFinds((frozenset({"axe", "armour"}), frozenset({"shield"}), frozenset({"axe"})), 0.01)


def table_monster(level: int, body: str) -> Monster:
    return Monster(path=Path(f"{level}_Test.inf"), text=f"*레벨\t\t{level}\r\n*경험치\t\t100\r\n" + body, name="시험",
                   english="Test", level=level, experience=100)


def edited(monster: Monster, edits) -> Monster:
    return Monster(monster.path, apply_edits(monster.text, edits), monster.name, monster.english, monster.level,
                   monster.experience)


class DropTests(unittest.TestCase):
    def test_an_item_is_its_first_definition_that_drops(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            # The server loads by upper-cased name ('2' before 'W') and skips unique definitions.
            write_cp949(folder / "2_WA108.txt", '*코드\t"WA108"\r\n*유니크\r\n*레벨\t30\r\n*가격\t30000\r\n')
            write_cp949(folder / "WA108.txt", '*코드\t"WA108"\r\n*레벨\t30\r\n*가격\t22000\r\n')
            write_cp949(folder / "A_DA101.txt", '*코드\t"DA101"\r\n*유니크\t0\r\n*레벨\t1\r\n*가격\t50\r\n')
            write_cp949(folder / "B_DA101.txt", '*코드\t"DA101"\r\n*레벨\t2\r\n*가격\t60\r\n')
            items = load_items(folder, {"wa108", "da101"})
        self.assertEqual(items["wa108"], Item("wa108", 30, 22000))
        self.assertEqual(items["da101"], Item("da101", 1, 50))

    def test_an_empty_line_weighs_nothing(self):
        table = parse_table(table_monster(10, "*아이템카운터\t1\r\n*아이템\t100\t없음\r\n*아이템\t50\r\n"
                                              "*아이템\t100\t돈\t10 20\r\n"))
        self.assertEqual(table.counted_weight(set()), 200)

    def test_catalogue_is_read_from_the_source(self):
        known = catalogue_codes(REPOSITORY)
        self.assertIn("wa101", known)
        self.assertIn("da101", known)
        # Entries with a comment before the name (SpecialItems.cpp).
        self.assertTrue({"bi124", "bi125", "bi143", "bi144", "bi150", "bi180", "bi182", "bi183", "bi186", "bi187",
                         "bi188"} <= known)

    def test_repairs(self):
        monster = table_monster(40, "*아이템\t카운터 1\r\n*아이템\t100\t2000 2500\r\n"
                                    "*아이템\t50\twa101WA110 xx999\r\n*아이템\t30\tyy111\r\n*아이템\t20\tpl104\r\n")
        repaired = edited(monster, plan_repairs(monster, set(ITEMS)))
        self.assertIn("*아이템카운터 1\r\n", repaired.text)
        self.assertIn("*아이템\t100\t돈\t2000 2500\r\n", repaired.text)
        self.assertIn("*아이템\t50\twa101 WA110\r\n", repaired.text)
        self.assertNotIn("yy111", repaired.text)
        self.assertIn("*아이템\t20\tpl104\r\n", repaired.text)
        self.assertEqual(plan_repairs(repaired, set(ITEMS)), [])

    def test_gold_scales_to_the_design_and_equipment_moves_to_the_monster(self):
        monster = table_monster(100, "*아이템카운터\t2\r\n*아이템\t500\t없음\r\n*아이템\t300\t돈\t10 30\r\n"
                                     "*아이템\t200\twa110 da110 pl104\r\n*골드\t5 9 80\r\n")
        moved = edited(monster, plan_monster(monster, DROPS, ITEMS, set(ITEMS), False, FINDS))
        table = parse_table(moved)
        self.assertAlmostEqual(table.table_gold(set(ITEMS)) / DROPS.kill_gold(100), 1.0, delta=0.06)
        self.assertEqual(table.gold_on_death[2], 0, "gold on death stays on top of the table's gold")
        codes = [word.text for line in table.lines if line.kind() == "items" for word in line.words]
        self.assertEqual(codes, ["wa125", "da120", "pl104"])
        # The table's one equipment line is its find: at level 100 the median class wears only its axe, the first of
        # three codes sharing the weight, so the least weight that drops it 0.01 a kill over 2 rolls (5 of 1000) is
        # 13 (5, 4, 4); the nothing line takes the rest.
        self.assertEqual([line.weight for line in table.lines], [687, 300, 13])
        self.assertEqual(plan_monster(moved, DROPS, ITEMS, set(ITEMS), False, FINDS), [], "a balanced table plans more changes")

    def test_a_table_keeps_its_variety_and_never_moves_onto_a_special_item(self):
        # wa110 and wa111 share level 40 and move to the first and second of level 80's items; wa151 is a
        # time-limited premium item (design special_items): it keeps its place and nothing moves onto it.
        monster = table_monster(80, "*아이템카운터\t1\r\n*아이템\t100\twa110 wa111 wa151\r\n")
        moved = edited(monster, plan_monster(monster, DROPS, ITEMS, set(ITEMS), False, FINDS))
        codes = [word.text for line in parse_table(moved).lines if line.kind() == "items" for word in line.words]
        self.assertEqual(codes, ["wa116", "wa117", "wa151"])
        # Items of other chains between them change nothing: the second axe still takes the level's next one.
        mixed = table_monster(80, "*아이템카운터\t1\r\n*아이템\t100\twa110 ds110 ds110 wa111\r\n")
        moved = edited(mixed, plan_monster(mixed, DROPS, ITEMS, set(ITEMS), False, FINDS))
        codes = [word.text for line in parse_table(moved).lines if line.kind() == "items" for word in line.words]
        self.assertEqual(codes, ["wa116", "ds116", "ds116", "wa117"])
        self.assertEqual([edit for edit in plan_monster(moved, DROPS, ITEMS, set(ITEMS), False, FINDS)
                          if edit[2].startswith("wa")], [])

    def test_a_normal_table_has_one_find_and_sells_the_rest(self):
        items = {"wa110": Item("wa110", 40, 1000), "da110": Item("da110", 40, 500), "wa116": Item("wa116", 80, 3000),
                 "wa125": Item("wa125", 100, 5000), "ds116": Item("ds116", 80, 2000), "da120": Item("da120", 98, 4000),
                 "wa101": Item("wa101", 1, 10)}
        monster = table_monster(100, "*아이템카운터\t1\r\n*아이템\t1000\t없음\r\n*아이템\t300\twa110 da110\r\n"
                                     "*아이템\t50\twa116 ds116\r\n")
        design = dataclasses.replace(DROPS, income=Curve(by_level={1: 1070}))
        moved = edited(monster, plan_monster(monster, design, items, set(items), False, FINDS))
        table = parse_table(moved)
        # The last line is the find, at the monster's level (the shield chain ends at 80); the median class wears its
        # axe, the first of two codes, so the least weight that drops it 0.01 a kill (13.5 of 1350) is 27 (14, 13).
        # The sale line stays 30 levels under (its chains have nothing nearer than 40) and takes the find's weight and
        # all the nothing line has above 1: its sales (about 150 a kill) still fall short of the design's 535.
        self.assertEqual([word.text for word in table.lines[2].words], ["wa125", "ds116"])
        self.assertEqual([word.text for word in table.lines[1].words], ["wa110", "da110"])
        self.assertEqual([line.weight for line in table.lines], [1, 1322, 27])
        self.assertEqual(plan_monster(moved, design, items, set(items), False, FINDS), [])
        # Sales worth more than the design's shrink to it, and the nothing line takes their weight.
        dear = dict(items, wa110=Item("wa110", 40, 100_000), da110=Item("da110", 40, 100_000))
        shrunk = edited(monster, plan_monster(monster, design, dear, set(dear), False, FINDS))
        self.assertAlmostEqual(drop_value(shrunk, dear, set(dear)).sales / design.kill_sales(100), 1.0, delta=0.06)
        self.assertEqual(sum(line.weight for line in parse_table(shrunk).lines), 1350)
        self.assertEqual(plan_monster(shrunk, design, dear, set(dear), False, FINDS), [])

    def test_a_sale_line_the_class_can_wear_does_not_grow(self):
        # At level 5 the chains' lowest items are within the band: the sale line takes only what the find gives up
        # (20 -> 12, the least weight at or above 0.01 * 1120), not the nothing line's weight the sales would want.
        monster = table_monster(5, "*아이템카운터\t1\r\n*아이템\t1000\t없음\r\n*아이템\t100\twa110\r\n"
                                   "*아이템\t20\twa116\r\n")
        table = parse_table(edited(monster, plan_monster(monster, DROPS, ITEMS, set(ITEMS), False, FINDS)))
        self.assertEqual([word.text for line in table.lines[1:] for word in line.words], ["wa101", "wa101"])
        self.assertEqual([line.weight for line in table.lines], [1000, 108, 12])

    def test_the_find_is_the_last_weighted_line(self):
        # A line of weight 0 is never rolled: it keeps its weight and the line before it is the find.
        monster = table_monster(100, "*아이템카운터\t1\r\n*아이템\t1000\t없음\r\n*아이템\t40\twa116\r\n"
                                     "*아이템\t0\twa110\r\n")
        table = parse_table(edited(monster, plan_monster(monster, DROPS, ITEMS, set(ITEMS), False, FINDS)))
        self.assertEqual([word.text for line in table.lines[1:] for word in line.words], ["wa125", "wa110"])
        self.assertEqual([line.weight for line in table.lines], [1029, 11, 0])

    def test_shared_weights_keep_the_total_and_one_each(self):
        self.assertEqual(_shared_weights([2, 2, 2], -2), [1, 1, 2])
        self.assertEqual(_shared_weights([10, 1, 3], -3), [7, 1, 3])
        self.assertEqual(_shared_weights([3, 1], 4), [6, 2])
        with self.assertRaises(ValueError):
            _shared_weights([2, 1], -2)

    def test_the_income_splits_into_gold_and_sales(self):
        for level in (1, 37, 100, 180):
            self.assertAlmostEqual(DROPS.kill_gold(level) + DROPS.kill_sales(level), DROPS.income.at(level))
            self.assertAlmostEqual(DROPS.kill_gold(level), DROPS.gold_share * DROPS.income.at(level))

    def test_a_table_without_gold_gets_gold_on_death(self):
        monster = table_monster(130, "*아이템카운터\t6\r\n*아이템\t100\twa120\r\n")
        boss = edited(monster, plan_monster(monster, DROPS, ITEMS, set(ITEMS), True, FINDS))
        gold = parse_table(boss).gold_on_death
        target = DROPS.kill_gold(130) * DROPS.boss_gold_kills
        self.assertEqual(gold[2], 100)
        self.assertAlmostEqual((gold[0] + gold[1]) / 2 / target, 1.0, delta=0.02)
        self.assertLess(boss.text.index("*골드"), boss.text.index("*아이템카운터"))
        self.assertEqual(plan_monster(boss, DROPS, ITEMS, set(ITEMS), True, FINDS), [])



def combat_monster(level: int, life: int, attack: tuple[int, int], defense: int) -> Monster:
    return table_monster(level, f"*생명력\t\t{life}\r\n*공격력\t\t{attack[0]} {attack[1]}\r\n*방어력\t\t{defense}\r\n")


class CombatTests(unittest.TestCase):
    def test_outliers_return_to_the_band_and_the_rest_stays(self):
        curve = COMBAT.curve("life", 100)
        attack = round(COMBAT.curve("attack", 100))
        monster = combat_monster(100, int(curve * 3), (attack - 5, attack + 5), int(COMBAT.curve("defense", 100)))
        moved = edited(monster, plan_combat(monster, COMBAT, boss=False))
        life = int(moved.text.split("*생명력\t\t")[1].split("\r")[0])
        self.assertAlmostEqual(life / (curve * COMBAT.band), 1.0, delta=0.01)
        self.assertIn(f"*공격력\t\t{attack - 5} {attack + 5}\r\n", moved.text)
        self.assertEqual(plan_combat(moved, COMBAT, boss=False), [])

    def test_an_event_monster_pays_at_its_override_level(self):
        monster = table_monster(8, "*골드\t\t10 20 100\r\n")
        moved = edited(monster, plan_monster(monster, DROPS, {}, set(), False, FINDS, level=110))
        low, high, _ = (int(value) for value in moved.text.split("*골드\t\t")[1].split("\r")[0].split())
        self.assertAlmostEqual((low + high) / 2 / DROPS.kill_gold(110), 1.0, delta=0.02)
        self.assertEqual(plan_monster(moved, DROPS, {}, set(), False, FINDS, level=110), [])

    def test_an_event_monster_is_held_to_its_override_level(self):
        monster = combat_monster(8, 2000, (5, 9), 40)
        moved = edited(monster, plan_combat(monster, COMBAT, boss=True, level=110))
        life = int(moved.text.split("*생명력\t\t")[1].split("\r")[0])
        self.assertAlmostEqual(life / (COMBAT.curve("life", 110) * COMBAT.boss_life), 1.0, delta=0.01)
        self.assertEqual(plan_combat(moved, COMBAT, boss=True, level=110), [])

    def test_one_apply_reaches_the_design(self):
        for level in range(10, 181, 7):
            for life_share, attack, boss in ((0.2, (20, 38), False), (5.0, (3, 9), True), (1.0, (1, 400), False),
                                             (0.4, (57, 58), True)):
                curve = COMBAT.curve("life", level)
                monster = combat_monster(level, max(1, int(curve * life_share)), attack, 7)
                moved = edited(monster, plan_combat(monster, COMBAT, boss=boss))
                self.assertEqual(plan_combat(moved, COMBAT, boss=boss), [], f"level {level} {attack} moves again")

    def test_stat_lines_are_read_as_the_server_reads_them(self):
        monster = table_monster(60, "*라이프\t\t40\r\n*흡수율\t\t99.999\r\n*방어력\t\t30 900\r\n")
        moved = edited(monster, plan_combat(monster, COMBAT, boss=False))
        self.assertNotIn("*라이프\t\t40\r\n", moved.text, "the life alias was not read")
        self.assertIn("*흡수율\t\t99.999\r\n", moved.text, "a decimal the server truncates was rewritten")
        defense = moved.text.split("*방어력\t\t")[1].split("\r")[0].split()
        self.assertEqual(defense[1], "900", "a word the server does not read was rewritten")
        self.assertAlmostEqual(int(defense[0]) / (COMBAT.curve("defense", 60) / COMBAT.band), 1.0, delta=0.01)

    def test_a_curve_by_level_is_read_geometrically_between_its_levels(self):
        curve = Curve(by_level={10: 100.0, 20: 400.0, 30: 1600.0})
        self.assertAlmostEqual(curve.at(15), 200.0)
        self.assertAlmostEqual(curve.at(40), 6400.0)
        self.assertAlmostEqual(curve.at(5), 50.0)
        self.assertAlmostEqual(Curve(level_1=2.0, growth=1.5).at(3), 4.5)

    def test_the_design_file_keeps_its_data(self):
        data = json.loads((TOOLS / "balance" / "design" / "combat.json").read_text(encoding="utf-8"))
        written = balance.design_json(data)
        self.assertEqual(json.loads(written), data)
        self.assertIn('"levels": [10, 15, 20', written)
        self.assertEqual(written, (TOOLS / "balance" / "design" / "combat.json").read_text(encoding="utf-8"))

    def test_starting_monsters_keep_their_weakness(self):
        monster = combat_monster(4, 15, (2, 3), 8)
        self.assertEqual(plan_combat(monster, COMBAT, boss=False), [])

    def test_a_boss_has_its_life_and_attack(self):
        monster = combat_monster(180, 30000, (100, 120), int(COMBAT.curve("defense", 180)))
        boss = edited(monster, plan_combat(monster, COMBAT, boss=True))
        life = int(boss.text.split("*생명력\t\t")[1].split("\r")[0])
        self.assertAlmostEqual(life / (COMBAT.curve("life", 180) * COMBAT.boss_life), 1.0, delta=0.01)
        self.assertGreater(life, 32767, "a boss is held to the old 16-bit life")
        low, high = (int(value) for value in boss.text.split("*공격력\t\t")[1].split("\r")[0].split())
        least = COMBAT.curve("attack", 180) * COMBAT.boss_attack_least
        self.assertTrue(least * 0.99 <= (low + high) / 2 <= least * COMBAT.band_of("attack") * 1.01)
        self.assertEqual(plan_combat(boss, COMBAT, boss=True), [])


    def test_a_skill_attack_is_held_to_twice_the_attack(self):
        attack = round(COMBAT.curve("attack", 140))
        skill = COMBAT.curve("skill", 140)
        self.assertAlmostEqual(skill, attack * COMBAT.skill_ratio, delta=COMBAT.skill_ratio)
        lines = f"*기술공격률\t\t50\r\n*기술공격력\t\t{attack * 7} {attack * 8}\r\n"
        monster = table_monster(140, f"*공격력\t\t{attack} {attack}\r\n" + lines)
        moved = edited(monster, plan_combat(monster, COMBAT, boss=False))
        low, high = (int(value) for value in moved.text.split("*기술공격력\t\t")[1].split("\r")[0].split())
        self.assertAlmostEqual((low + high) / 2 / (skill * COMBAT.band_of("skill")), 1.0, delta=0.01)
        self.assertEqual(plan_combat(moved, COMBAT, boss=False), [])
        # Without a skill rate the server never casts it, so the line is left as it is.
        idle = table_monster(140, f"*공격력\t\t{attack} {attack}\r\n*기술공격력\t\t{attack * 7} {attack * 8}\r\n")
        self.assertEqual(plan_combat(idle, COMBAT, boss=False), [])
        boss = edited(monster, plan_combat(monster, COMBAT, boss=True))
        low, high = (int(value) for value in boss.text.split("*기술공격력\t\t")[1].split("\r")[0].split())
        least = skill * COMBAT.boss_attack_least
        self.assertTrue(least * 0.99 <= (low + high) / 2 <= least * COMBAT.band_of("skill") * 1.01)

    def test_the_skill_rate_follows_the_data_between_its_levels(self):
        self.assertEqual(COMBAT.curve("skill_rate", 10), 0)
        self.assertAlmostEqual(COMBAT.curve("skill_rate", 105), 27.5)
        self.assertEqual(COMBAT.curve("skill_rate", 180), 50)
        monster = reference_monster(COMBAT.curve, 140, 9000, 150, 0.1)
        self.assertEqual(monster.skill_rate, 50)
        self.assertEqual(monster.skill, (270, 330))
        self.assertEqual(reference_monster(COMBAT.curve, 20, 200, 15, 0.1).skill, (0, 0))

    def test_a_monster_hurts_with_its_attack_and_its_skill(self):
        stats = MonsterStats("m", 100, 1000, (10, 10), 0, 0, 0, 40, (50, 50))
        fight = {"hit": 1.0, "damage": 500, "monster_hit": 0.5, "block": 0.2, "monster_damage": 100,
                 "monster_skill_rate": 0.4, "monster_skill_damage": 300}
        result = matchup({"life": 1000, "mana": 100}, [(stats, fight, 1)], None)
        # Two rounds a kill; each round 0.8 * (0.6 * 0.5 * 100 + 0.4 * 300) = 120: the skill always hits.
        self.assertAlmostEqual(result.life_per_kill, 240)


class EffectLoaderTests(unittest.TestCase):
    def test_the_effect_sprite_lists_fit_their_buffers(self):
        # InitEffect loads every sprite into fixed buffers; a load past the end fails without a word.
        header = (REPOSITORY / "src" / "assets" / "animation" / "HoAnimData.h").read_bytes().decode("latin-1")
        source = (REPOSITORY / "src" / "presentation" / "effects" / "HoEffect.cpp").read_bytes().decode("latin-1")
        calls = [line.strip() for line in source.splitlines() if not line.strip().startswith("//")]
        for call, limit in (("ImageLoad(", "MAX_IMAGEDATA_BUFFER"), ("SequenceLoad(", "MAX_SEQUENCEDATA_BUFFER")):
            most = int(re.search(r"#define\s+" + limit + r"\s+(\d+)", header).group(1))
            count = sum(1 for line in calls if line.startswith("AnimDataMgr." + call))
            self.assertGreater(count, 0, call)
            self.assertLessEqual(count, most, call)


class FieldTests(unittest.TestCase):
    def test_entry_levels_and_spawn_medians(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            configurations = root / "fields"
            configurations.mkdir()
            (configurations / "Town.cpp").write_text('\tcnt = 0;\n\tsField[cnt].SetName( "town\\\\Town.ase" , "Town" );\n')
            (configurations / "Cave.cpp").write_text(
                '\tcnt = 1;\n\tsField[cnt].SetName( "cave\\\\Cave.ASE" , "Cave" );\n'
                '\tcnt = 2;\n\tsField[cnt].SetName( "cave\\\\Deep.ASE" , "Deep" );\n')
            stages = field_stages(configurations)
            self.assertEqual(stages, {0: "Town.ase", 1: "Cave.ASE", 2: "Deep.ASE"})
            server = root / "GameServer"
            (server / "Monster").mkdir(parents=True)
            (server / "Field").mkdir()
            write_cp949(server / "Monster" / "40_A.inf", monster_text("가", 40, 10))
            write_cp949(server / "Monster" / "60_B.inf", monster_text("나", 60, 10))
            write_cp949(server / "Field" / "cave.ase.spm", '*출연자\t"가"\t1\r\n*출연자\t"나"\t3\r\n')
            medians = field_medians(stages, load_spawns(server / "Field"), load_monsters(server / "Monster"))
            self.assertEqual(medians, {1: 60}, "the weighted median of 40 once and 60 three times is 60")
            entries, problems = plan_entries(FieldDesign(entries={1: 55, 2: 1000}), stages)
            self.assertEqual((entries, problems), ([0, 55, 1000], []))
            self.assertEqual(plan_entries(FieldDesign(entries={7: 10}), stages)[1],
                             ["field 7 has an entry level but no configuration"])
            self.assertEqual(field_table_text(entries, stages).splitlines()[1:],
                             ["0, // 0 Town.ase", "55, // 1 Cave.ASE", "1000, // 2 Deep.ASE"])
            table = root / "FieldLevelTable.h"
            design = root / "design"
            design.mkdir()
            (design / "fields.json").write_text('{"entry_levels": {"15": 60}}')
            self.assertEqual(balance.verify_fields(design, table), ["FieldLevelTable.h is not the design's: run the fields command"])

    def test_weighted_median(self):
        self.assertEqual(weighted_median([(10, 1), (20, 1)]), 15)
        self.assertEqual(weighted_median([(10, 1), (20, 2)]), 20)
        self.assertIsNone(weighted_median([(10, 0)]))


class ShopTests(unittest.TestCase):
    def test_mana_potions_join_life_potions_and_typos_leave(self):
        catalogued = {"pl101", "pl102", "pm101", "pm102", "ps101", "os101"}
        named = catalogued | {"bc118"}
        text = "*무기판매\t없음\r\n*잡화판매\tPL101 PL102\tPS101 bc118 zz999 os101\r\n"
        edits = plan_shop(text, named, catalogued)
        sold = balance.apply_edits(text, edits)
        self.assertIn("*잡화판매\tPL101 PM101 PL102 PM102 PS101 bc118 os101\r\n", sold)
        self.assertIn("*무기판매\t없음\r\n", sold)
        self.assertEqual(plan_shop(sold, named, catalogued), [])

    def test_a_full_list_takes_no_more(self):
        catalogued = {f"os{100 + index}" for index in range(31)} | {"pl101", "pm101"}
        text = "*잡화판매\t" + " ".join(sorted(catalogued - {"pm101"})) + "\r\n"
        self.assertEqual(plan_shop(text, catalogued, catalogued), [])


def potion_text(code: str, price: int, life: str = "", mana: str = "") -> str:
    return (f'*코드\t\t"{code}"\r\n*가격\t\t{price}\r\n*생명력상승\t{life}\r\n*기력상승\t{mana}\r\n'
            f'*근력상승\r\n')


class EconomyTests(unittest.TestCase):
    def test_potions_are_the_sold_ones_with_the_clients_mean(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            write_cp949(folder / "PL101.txt", potion_text("PL101", 25, "60\t70"))
            write_cp949(folder / "PM104.txt", potion_text("PM104", 1000, mana="1500\t2500"))
            write_cp949(folder / "PL104.txt", potion_text("PL104", 300, "1500 2500"))
            write_cp949(folder / "PS101.txt", potion_text("PS101", 25))
            write_cp949(folder / "PL102.txt", potion_text("PL102", 75, "130\t150", "60\t70"))
            potions = load_potions(folder, {"pl101", "pl102", "pm104", "ps101"})
            write_cp949(folder / "PL109.txt", potion_text("PL109", 5, "70\t70"))
            with self.assertRaises(ValueError):
                load_potions(folder, {"pl109"})
        # sinUsePotion restores min + rand() % (max - min), a life potion only its life.
        self.assertEqual(potions, [Potion("pl101", 25, 64.5, 0.0), Potion("pl102", 75, 139.5, 0.0),
                                   Potion("pm104", 1000, 0.0, 1999.5)])

    def test_the_cheapest_potion_a_point_for_the_pool(self):
        potions = [Potion("pl101", 25, 64.5, 0.0), Potion("pl104", 300, 1999.5, 0.0), Potion("pm101", 100, 0.0, 64.5)]
        # A potion restores at most half the pool, so a small pool pays the big potion's whole price for little.
        gold, count, potion = cheapest(potions, "life", 1000)
        self.assertEqual(potion.code, "pl101")
        self.assertAlmostEqual(gold, 25 / 64.5)
        self.assertAlmostEqual(count, 1 / 64.5)
        gold, _, potion = cheapest(potions, "life", 5000)
        self.assertEqual(potion.code, "pl104")
        self.assertAlmostEqual(gold, 300 / 1999.5)
        self.assertEqual(cheapest(potions, "mana", 100)[0], 100 / 50)
        self.assertIsNone(cheapest([], "mana", 100)[2])

    def test_a_kill_costs_what_regeneration_leaves(self):
        potions = [Potion("pl101", 25, 64.5, 0.0), Potion("pm101", 100, 0.0, 64.5)]
        player = {"life": 1000, "mana": 400, "life_per_second": 2.0, "mana_per_second": 3.0,
                  "items": ["WA101", "da101"]}
        fight = Matchup(attack="Raving", attacks_to_kill=4, kills_per_life=10, kills_per_mana=20, life_per_kill=100,
                        mana_per_kill=20)
        cost = kill_cost(player, fight, potions, 10, {"wa101": 300, "da101": 500})
        self.assertEqual((cost.life, cost.mana), (80, 0))
        self.assertAlmostEqual(cost.gold, 80 * 25 / 64.5)
        self.assertAlmostEqual(cost.potions, 80 / 64.5)
        self.assertEqual(cost.gear_price, 800)
        # A cost no sold potion buys back is endless.
        mana_only = kill_cost(dict(player, mana_per_second=0.0), fight, potions[:1], 10, {})
        self.assertEqual(mana_only.gold, float("inf"))

    def test_a_kill_pays_its_gold_and_the_sale_of_its_items(self):
        items = {"wa110": Item("wa110", 40, 1000), "da110": Item("da110", 40, 504), "pl104": Item("pl104", 0, 300)}
        monster = table_monster(40, "*아이템카운터\t2\r\n*아이템\t500\t없음\r\n*아이템\t300\t돈\t10 30\r\n"
                                    "*아이템\t201\twa110 da110 zz999\r\n*아이템\t99\tzz998\r\n"
                                    "*골드\t5 9 50\r\n*추가아이템\t250\tpl104\r\n")
        known = {"wa110", "da110", "pl104"}
        value = drop_value(monster, items, known)
        # The line of no known code weighs nothing; a line's weight is shared by its known codes, the odd one first.
        self.assertAlmostEqual(value.gold, 2 * 300 / 1001 * 20 + 7 * 0.5)
        self.assertAlmostEqual(value.items["wa110"], 2 * 101 / 1001)
        self.assertAlmostEqual(value.items["da110"], 2 * 100 / 1001)
        self.assertAlmostEqual(value.items["pl104"], 0.025)
        self.assertAlmostEqual(value.sales, 2 * 101 / 1001 * 200 + 2 * 100 / 1001 * 100 + 0.025 * 60)
        other = table_monster(40, "*골드\t10 20 100\r\n")
        field = field_value([(monster, 3), (other, 1)], items, known)
        self.assertAlmostEqual(field.gold, value.gold * 0.75 + 15 * 0.25)
        self.assertAlmostEqual(field.items["wa110"], value.items["wa110"] * 0.75)
        self.assertAlmostEqual(field.income, field.gold + field.sales)

    def test_a_kill_drops_what_the_server_keeps_of_a_table(self):
        codes = [f"or1{index:02d}" for index in range(33)]
        items = {code: Item(code, 1, 10) for code in codes}
        pluses = "".join(f"*추가아이템\t1000\t{code}\r\n" for code in codes[:4])
        monster = table_monster(10, "*아이템카운터\t1\r\n*아이템\t3300\t" + " ".join(codes) + "\r\n" + pluses)
        value = drop_value(monster, items, set(codes))
        # A line's first 32 known codes share its weight; a monster's first 3 extra lines drop.
        self.assertAlmostEqual(value.items[codes[0]], 104 / 3300 + 0.1)
        self.assertAlmostEqual(value.items[codes[3]], 104 / 3300)
        self.assertAlmostEqual(value.items[codes[4]], 103 / 3300)
        self.assertNotIn(codes[32], value.items)

    def test_a_class_finds_the_gear_of_its_chains_and_level(self):
        build = ClassBuild("Fighter", 1, [3, 0, 0, 0, 1], ["wa1", "da1|da3", "or1"], [], [])
        self.assertEqual(gear_chains(build), {"axe", "armour", "ring"})
        items = {"wa110": Item("wa110", 40, 1), "wa101": Item("wa101", 1, 1), "da301": Item("da301", 45, 1),
                 "ws110": Item("ws110", 40, 1), "wa151": Item("wa151", 40, 1)}
        value = field_value([(table_monster(40, "*아이템카운터\t1\r\n*아이템\t5\twa110 wa101 da301 ws110 wa151\r\n"),
                              1)], items, set(items))
        # Below the band, above the level, another class's chain or a special item is not found.
        self.assertAlmostEqual(usable_gear(value, items, gear_chains(build), 40, frozenset({"wa151"})), 0.2)
        self.assertAlmostEqual(usable_gear(value, items, gear_chains(build), 45, frozenset({"wa151"})), 0.4)

    def test_a_field_takes_the_median_class(self):
        costs = [kill_cost({"life": 1000, "mana": 100, "life_per_second": 0.0, "mana_per_second": 0.0,
                            "items": []}, Matchup("Raving", 4, 10, 1, life, 0), [Potion("pl101", 25, 64.5, 0.0)], 10, {})
                 for life in (64.5, 129, 645)]
        row = field_economy(100.0, costs, [0.5, 2.0, 1.0])
        self.assertAlmostEqual(row.potion_gold, 50)
        self.assertAlmostEqual(row.potion_gold_most, 250)
        self.assertAlmostEqual(row.potion_share, 0.5)
        self.assertEqual((row.gear_per_hour, row.gear_per_hour_least), (1.0, 0.5))
        self.assertEqual(row.gear_hours(360), 0)
        self.assertEqual(field_economy(0.0, costs, [1.0]).potion_share, float("inf"))


    def test_a_potion_takes_its_design_restore_and_price(self):
        design = {"pl104": PotionDesign((450, 550), 300), "pm101": PotionDesign((60, 70), 50)}
        life = '*코드\t\t"PL104"\r\n*가격\t\t300\r\n*생명력상승\t1500 2500\r\n*기력상승\t\r\n'
        rewritten = apply_edits(life, plan_potion(life, design))
        self.assertEqual(rewritten, life.replace("1500 2500", "450 550"))
        self.assertEqual(plan_potion(rewritten, design), [])
        mana = '*코드\t\t"PM101"\r\n*가격\t\t100\r\n*생명력상승\t\r\n*기력상승\t60\t70\r\n'
        self.assertEqual(apply_edits(mana, plan_potion(mana, design)), mana.replace("\t100", "\t50"))
        self.assertEqual(plan_potion('*코드\t\t"PS101"\r\n*가격\t\t25\r\n', design), [])


class LevelTests(unittest.TestCase):
    def test_the_korean_range_stretches_to_the_cap(self):
        design = LevelDesign(above=110, from_top=140, to_top=180)
        self.assertEqual([design.stretched(level) for level in (60, 110, 111, 119, 124, 130, 140, 141)],
                         [60, 110, 112, 131, 143, 157, 180, 141])

    def test_spawned_monsters_take_the_stretch_once(self):
        def monster(name: str, level: int) -> Monster:
            return Monster(path=Path(name), text=f'*이름\t"{name}"\r\n*레벨\t\t{level}\r\n', name=name, english=name,
                           level=level, experience=100)

        field, slave, kept, quest, low = (monster("119_Dey.inf", 119), monster("124_Sathla.inf", 124),
                                          monster("120_Koon.inf", 131), monster("Fury_QUEST1.inf", 120),
                                          monster("60_Hulk.inf", 60))
        spawn = SpawnFile(path=Path("SeaA.ASE.spm"), actors=[("119_Dey.inf", 10), ("120_Koon.inf", 5), ("60_Hulk.inf", 1)],
                          bosses=[("124_Sathla.inf", "")])
        monsters = [field, slave, kept, quest, low]
        spawned = spawned_definitions(monsters, [spawn])
        self.assertEqual(spawned, {Path("119_Dey.inf"), Path("124_Sathla.inf"), Path("120_Koon.inf"), Path("60_Hulk.inf")})
        design = LevelDesign(above=110, from_top=140, to_top=180, monsters={"120_Koon.inf": 133})
        changes, added = plan_levels(design, monsters, spawned)
        # A file with an entry takes it; a spawned one without gets its stretched level; quest and low ones stay.
        self.assertEqual([(monster.path.name, level) for monster, level in changes],
                         [("119_Dey.inf", 131), ("124_Sathla.inf", 143), ("120_Koon.inf", 133)])
        self.assertEqual(added, {"119_Dey.inf": 131, "124_Sathla.inf": 143})
        self.assertEqual(field.with_level(131), field.text.replace("119\r\n", "131\r\n"))
        design.monsters.update(added)
        self.assertEqual(LevelDesign.of_text(design.to_json()).monsters, design.monsters)


TEMPLATE = ('*모델크기\t\t1.5\r\n*모양파일\t\t"char\\monster\\Dey\\Dey.ini"\r\n*이름\t\t\t"데이"\r\n*Name\t\t\t"Dey"\r\n'
            '*구별코드\t\t55\r\n*레벨\t\t\t119\r\n*크기\t\t\t중대형\r\n*효과음\t\t\tDey\r\n*소리\t\tDey\r\n'
            '*경험치\t\t\t100\r\n*아이템카운터\t\t1\r\n*아이템\t100\t없음\r\n*연결파일\t"name\\119_Dey.zhoon"\r\n')


class ContentTests(unittest.TestCase):
    def test_a_monster_is_its_template_with_the_designs_values(self):
        design = MonsterDesign("119_Dey.inf", "부상당한 데이", "Wounded Dey", 122, "char\\monster\\Dey\\Dey-b.ini", "Dey",
                               {"*크기": "대형", "*몬스터종족": "언데드"})
        written = monster_from_template(TEMPLATE, design)
        self.assertIn('*모양파일\t\t"char\\monster\\Dey\\Dey-b.ini"\r\n', written)
        self.assertIn('*이름\t\t\t"부상당한 데이"\r\n*Name\t\t\t"Wounded Dey"\r\n', written)
        self.assertIn("*레벨\t\t\t122\r\n*크기\t\t\t대형\r\n*효과음\t\t\tDey\r\n", written)
        # A key the template lacks goes before its drop table; its name file, class code and second sound key go.
        self.assertIn("*몬스터종족\t\t언데드\r\n*아이템카운터", written)
        for gone in ("*연결파일", "*구별코드", "*소리"):
            self.assertNotIn(gone, written)
        self.assertIn("*모델크기\t\t1.5\r\n", written)

    def test_a_monster_without_sound_files_has_no_sound(self):
        design = MonsterDesign("119_Dey.inf", "침묵", "Silent", 134, "char\\monster\\Dey\\Dey.ini", None)
        written = monster_from_template(TEMPLATE, design)
        self.assertNotIn("*효과음", written)
        self.assertNotIn("*소리", written)

    def test_every_designed_monster_plays_a_sound_the_server_names(self):
        # The server's table of sound names (dwCharSoundCode), each of which the client binds to a folder.
        table = (REPOSITORY / "src" / "app" / "config" / "fileread.cpp").read_bytes().decode("latin-1")
        names = {name.lower() for name in re.findall(r'\{\s*"([A-Za-z0-9_]+)"\s*,\s*snCHAR_SOUND_', table)}
        design = ContentDesign.load(TOOLS / "balance" / "design" / "content.json")
        for file, monster in design.monsters.items():
            self.assertIn(str(monster.sound).lower(), names, file)

    def test_the_content_plan_writes_what_the_server_lacks(self):
        with tempfile.TemporaryDirectory() as folder:
            server = Path(folder) / "server"
            monsters = server / "GameServer" / "Monster"
            monsters.mkdir(parents=True)
            (server / "GameServer" / "Field").mkdir()
            (server / "char" / "monster" / "Dey").mkdir(parents=True)
            (server / "char" / "monster" / "Dey" / "Dey.inx").write_bytes(b"")
            write_cp949(monsters / "119_Dey.inf", TEMPLATE)
            design = Path(folder) / "design"
            design.mkdir()
            entry = {"template": "119_Dey.inf", "name": "부상당한 데이", "english": "Wounded Dey", "level": 122,
                     "model": "char\\MONSTER\\dey\\Dey.ini", "sound": "Dey"}
            content = {"monsters": {"122_WoundedDey.inf": entry,
                                    "122_Lost.inf": dict(entry, template="999_None.inf"),
                                    "122_Bare.inf": dict(entry, model="char\\monster\\None\\None.ini")},
                       "fields": {"Stemple.ASE": {"comment": "", "actors": [["부상당한 데이", 10]], "bosses": []}}}
            (design / "content.json").write_text(json.dumps(content, ensure_ascii=False), encoding="utf-8")
            files, problems, unplaced = balance.plan_content(design, server)
            # The model is found whatever its case, as the server's file system finds it.
            self.assertEqual(sorted(path.name for path, _ in files),
                             ["122_Bare.inf", "122_WoundedDey.inf", "Stemple.ASE.spm"])
            self.assertEqual(sorted(problem.split(":")[0] for problem in problems), ["122_Bare.inf", "122_Lost.inf"])
            self.assertEqual(unplaced, ["Stemple.ASE"])
            # A file of spawn points without an active one places no monster either.
            (server / "GameServer" / "Field" / "stemple.ase.spp").write_bytes(bytes(12 * 200))
            self.assertEqual(balance.plan_content(design, server)[2], ["Stemple.ASE"])
            (server / "GameServer" / "Field" / "stemple.ase.spp").write_bytes(struct.pack("<iii", 1, 10, 20) + bytes(12 * 199))
            self.assertEqual(balance.plan_content(design, server)[2], [])
            write_cp949(monsters / "122_woundeddey.inf", "*레벨\t\t1\r\n")
            files, _, _ = balance.plan_content(design, server)
            self.assertNotIn("122_WoundedDey.inf", [path.name for path, _ in files])
            # Applied, the monster and spawn files are written (a field with its points runs no layout).
            content["monsters"] = {"122_InsaneDey.inf": dict(entry, name="광기의 데이")}
            (design / "content.json").write_text(json.dumps(content, ensure_ascii=False), encoding="utf-8")
            self.assertEqual(balance.main(["content", "--server", str(server), "--design", str(design), "--apply"]), 0)
            written = (monsters / "122_InsaneDey.inf").read_bytes().decode("cp949")
            self.assertIn('*이름\t\t\t"광기의 데이"\r\n', written)
            self.assertEqual(load_spawns(server / "GameServer" / "Field")[0].actors, [("부상당한 데이", 10)])
            self.assertEqual(balance.plan_content(design, server)[0], [])

    def test_a_spawn_file_reads_as_the_servers(self):
        design = SpawnDesign("불의 심장", [("이그니쿨루스", 17), ("라바 아머", 15)], [("플레임 메이든", "이그니스", 2, [3, 9])])
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "HeartOfFire.ASE.spm"
            write_cp949(path, spawn_text(design))
            spawn = load_spawns(Path(folder))[0]
        self.assertEqual(spawn.actors, [("이그니쿨루스", 17), ("라바 아머", 15)])
        self.assertEqual(spawn.bosses, [("플레임 메이든", "이그니스")])
        self.assertIn('*출연자두목\t"플레임 메이든"\t\t"이그니스"\t\t\t2\t\t  3 9\r\n', spawn_text(design))


if __name__ == "__main__":
    unittest.main()
