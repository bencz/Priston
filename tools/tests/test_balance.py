import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
REPOSITORY = TOOLS.parent
sys.path.insert(0, str(TOOLS / "balance"))
import balance  # noqa: E402
from curve import ExperienceDesign, level_table_header  # noqa: E402
from gamedata import Monster, load_monsters, load_spawns, spawn_bosses  # noqa: E402

DESIGN = ExperienceDesign.load(TOOLS / "balance" / "design" / "experience.json")


def write_cp949(path: Path, text: str) -> None:
    path.write_bytes(text.encode("cp949"))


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
            self.assertEqual(balance.verify(DESIGN, server), [])

    def test_verify_finds_missing_names_shared_bosses_and_stale_experience(self):
        with tempfile.TemporaryDirectory() as folder:
            server = Path(folder)
            monsters = server / "GameServer" / "Monster"
            fields = server / "GameServer" / "Field"
            monsters.mkdir(parents=True)
            fields.mkdir(parents=True)
            write_cp949(monsters / "50_Boss.inf", monster_text("두목", 50, DESIGN.kill_experience(50)))
            write_cp949(monsters / "51_Boss.inf", monster_text("두목", 51, DESIGN.kill_experience(51)))
            write_cp949(fields / "f.ase.spm", '*출연자두목\t"두목"\t"없는 졸개"\t2\t0 1 2\r\n')
            problems = balance.verify(DESIGN, server)
            self.assertTrue(any("'없는 졸개'" in problem for problem in problems), problems)
            self.assertTrue(any("names 2 monsters" in problem for problem in problems), problems)
            self.assertTrue(any(problem.startswith("51_Boss.inf: experience") for problem in problems), problems)


if __name__ == "__main__":
    unittest.main()
