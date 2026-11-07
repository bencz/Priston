"""PristonBalanceModel against the original item and character data of tests/assets_test/Server.

Run from that directory with the tool's path as the only argument (CTest balance-model).
"""

from __future__ import annotations

import json
import subprocess
import sys
import unittest
from pathlib import Path

MODEL = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else None
BALANCE = Path(__file__).resolve().parents[1] / "balance"
sys.path.insert(0, str(BALANCE))

from combat import CombatDesign  # noqa: E402
from players import Calibration, Model, PlayerDesign, calibrate_level  # noqa: E402
from drops import catalogue_codes, load_items  # noqa: E402
from economy import level_income, load_potions  # noqa: E402


def ask(*requests: str) -> list[dict]:
    result = subprocess.run([str(MODEL)], input="\n".join(requests) + "\n", capture_output=True, text=True,
                            encoding="utf-8", check=True, timeout=100)
    return [json.loads(line) for line in result.stdout.splitlines()]


class BalanceModelTests(unittest.TestCase):
    def test_starting_character(self):
        # A level 1 Fighter keeps the starting stats (28 6 21 17 27); life is LifeFunction 1:
        # 1*2.1 + 27*2.4 + 28*0.8 - 10 = 79.3.
        fighter, = ask("player 1 1 0 shop 0 1 0 0 0 0")
        self.assertEqual(fighter["stats"], [28, 6, 21, 17, 27])
        self.assertEqual(fighter["life"], 79)
        self.assertEqual(fighter["items"], [])
        # sinRegen: (1 + 28/2 + 27)/180/1.5 life and (1 + 6*1.2 + 27/2)/115 mana a second; a step adds a 17th of it
        # 17.5 times a second, gained in whole points.
        self.assertAlmostEqual(fighter["life_per_second"], 42 / 180 / 1.5 * 17.5 / 17, delta=1 / 3600)
        self.assertAlmostEqual(fighter["mana_per_second"], 21.7 / 115 * 17.5 / 17, delta=1 / 3600)

    def test_points_follow_the_weights(self):
        # Level 10 brings 45 points; with no gear they all go to the one weighted stat.
        fighter, = ask("player 1 10 0 shop 0 1 0 0 0 0")
        self.assertEqual(fighter["stats"], [73, 6, 21, 17, 27])
        split, = ask("player 1 10 0 shop 0 1 0 0 0 1")
        self.assertEqual(split["stats"][0] + split["stats"][4], 28 + 27 + 45)

    def test_gear_is_the_family_s_best_wearable_item(self):
        naked, armed, perfect = ask("player 3 30 1 shop 0 0 0 0 3 1", "player 3 30 1 shop 0 0 0 0 3 1 ws1",
                                    "player 3 30 1 perfect 0 0 0 0 3 1 ws1")
        self.assertEqual(armed["items"], ["ws109"])
        self.assertGreater(armed["damage"][1], naked["damage"][1])
        self.assertGreaterEqual(perfect["damage"][1], armed["damage"][1])
        # A robe class wears no armour, and the refusal is reported.
        magician, = ask("player 7 30 1 shop 0 0 3 0 0 1 da1 da2")
        self.assertEqual(magician["unworn"], ["da1"])
        self.assertTrue(magician["items"][0].startswith("da2"))

    def test_versus_uses_the_game_rules(self):
        fighter, bare, armoured = ask("player 1 40 2 shop 0 3 0 0 0 1 wa1",
                                      "versus 40 5000 100 100 100 0 300 0 0 0", "versus 40 5000 100 100 100 50 300 0 0 0")
        # A monster's absorption is a percent of the hit (critical hits included).
        self.assertAlmostEqual(armoured["damage"], bare["damage"] / 2, delta=1)
        self.assertTrue(0.31 <= bare["hit"] <= 0.96)
        # At the player's level the block chance is the character's; absorption is taken from the monster's hit.
        self.assertAlmostEqual(bare["block"], fighter["block"] / 100)
        self.assertEqual(bare["monster_damage"], 100 - fighter["absorption"])
        # The skill attacks are the rate's share, absorbed like any hit; a bad rate or range is refused.
        self.assertEqual(bare["monster_skill_rate"], 0)
        _, skilled, over, reversed_range = ask("player 1 40 2 shop 0 3 0 0 0 1 wa1",
                                               "versus 40 5000 100 100 100 0 300 40 200 200",
                                               "versus 40 5000 100 100 100 0 300 101 200 200",
                                               "versus 40 5000 100 100 100 0 300 40 300 200")
        self.assertEqual(skilled["monster_skill_rate"], 0.4)
        self.assertEqual(skilled["monster_skill_damage"], 200 - fighter["absorption"])
        self.assertIn("error", over)
        self.assertIn("error", reversed_range)
        # A monster's chance rises with its accuracy, tops at 95 (a hit on 0..95) and keeps nothing from the last
        # lookup.
        _, high, low, again = ask("player 1 40 2 shop 0 3 0 0 0 1 wa1", "versus 40 5000 100 100 100 0 5000 0 0 0",
                                  "versus 40 5000 100 100 100 0 1 0 0 0", "versus 40 5000 100 100 100 0 5000 0 0 0")
        self.assertEqual(high["monster_hit"], 0.96)
        self.assertLess(low["monster_hit"], high["monster_hit"])
        self.assertEqual(again, high)
        # A staff in hand sends no critical chance, so it never crits; an axe does.
        self.assertGreater(bare["critical"], 0)
        magician, staff = ask("player 7 40 2 shop 0 0 3 0 0 1 wm1", "versus 40 5000 100 100 100 0 300 0 0 0")
        self.assertTrue(magician["items"][0].startswith("wm1"))
        self.assertEqual(staff["critical"], 0)

    def test_every_level_quest_counts(self):
        # From level 90 a level brings 5 points and 5 of the level quests; the elite quest adds 10 at level 114.
        before, after = ask("player 1 113 3 shop 0 1 0 0 0 0", "player 1 114 3 shop 0 1 0 0 0 0")
        self.assertEqual(after["stats"][0] - before["stats"][0], 20)

    def test_skills_are_trained_and_cast_with_the_server_rules(self):
        skills, = ask("skills 1")
        names = {skill["name"]: skill for skill in skills["skills"]}
        self.assertEqual(names["Melee Mastery"]["slot"], 1)
        self.assertFalse(names["Melee Mastery"]["plays"])
        self.assertEqual(names["Raving"]["level"], 14)
        # Level 60 brings 26 + 1 (the level 55 quest) normal points and 1 elite point. A slot opens once the one before
        # it has a point: Melee Mastery 10; Brutal Swing (slot 6) first gives slots 2-5 one each, then takes 10;
        # Raving (slot 3) takes the 3 left; Destroyer (slot 13) would need slots 7-12 and gets nothing.
        plain, trained, raving, mastery = ask(
            "player 1 60 3 shop 30 3 0 0 0 1 wa1", "player 1 60 3 shop 30 3 0 0 0 1 wa1 train 1 6 3 13",
            "versus 60 5000 150 180 500 30 700 0 0 0 3 hits=Speed", "versus 60 5000 150 180 500 30 700 0 0 0 1")
        self.assertEqual(trained["points"][:13], [10, 1, 4, 1, 1, 10, 0, 0, 0, 0, 0, 0, 0])
        self.assertGreater(trained["damage"][1], plain["damage"][1])
        self.assertEqual(raving["skill"]["name"], "Raving")
        self.assertFalse(raving["skill"]["area"])
        self.assertEqual(raving["skill"]["hits"], 3)
        self.assertGreater(raving["skill"]["damage"], raving["damage"])
        self.assertGreater(raving["skill"]["mana"], 0)
        self.assertIn("error", mastery)
        # Fire Ball names the clicked monster as main target: it takes the main hit and the area hit.
        _, alone, clicked = ask("player 7 60 3 shop 30 0 3 0 0 1 wm1 train 4",
                                "versus 60 5000 150 180 500 30 700 0 0 0 4 power2=weapon",
                                "versus 60 5000 150 180 500 30 700 0 0 0 4 power2=weapon main=1")
        self.assertTrue(clicked["skill"]["area"])
        self.assertAlmostEqual(alone["skill"]["damage"], alone["skill"]["area_damage"])
        self.assertGreater(clicked["skill"]["damage"], clicked["skill"]["area_damage"] * 2)
        # Multi Spark multiplies its power by the sparks the client rolls into the packet.
        _, none, sparks = ask("player 8 60 3 shop 30 0 3 0 0 1 wm1 train 3",
                              "versus 60 5000 150 180 500 30 700 0 0 0 3 power2=weapon",
                              "versus 60 5000 150 180 500 30 700 0 0 0 3 power2=weapon param=Num")
        self.assertEqual(none["skill"]["damage"], 0)
        self.assertGreater(sparks["skill"]["damage"], 0)
        _, bad = ask("player 8 60 3 shop 30 0 3 0 0 1 wm1 train 3",
                     "versus 60 5000 150 180 500 30 700 0 0 0 3 power2=nothing")
        self.assertIn("error", bad)

    def test_dropped_items_and_casts_repeat(self):
        first = ask("player 1 60 3 roll 30 3 0 0 0 1 wa1 da1 train 3", "versus 60 5000 150 180 500 30 700 0 0 0 3 hits=Speed")
        second = ask("player 1 60 3 roll 30 3 0 0 0 1 wa1 da1 train 3", "versus 60 5000 150 180 500 30 700 0 0 0 3 hits=Speed")
        self.assertEqual(first, second)
        # Raving costs the character a share of its most life on each landed strike.
        self.assertGreater(first[1]["skill"]["life_cost"], 0)

    def test_calibration_meets_its_targets(self):
        design = PlayerDesign.load(BALANCE / "design" / "players.json")
        curve = CombatDesign.load(BALANCE / "design" / "combat.json").curve
        calibration = Calibration(attacks_per_kill=4, kills_per_life=10, attack_spread=0.1, levels=[30])
        model = Model(MODEL, Path.cwd())
        try:
            life, attack, attacks, kills = calibrate_level(model, design, curve, calibration, 30, "roll")
            # A lower level's stronger monster is the floor: the medians are those of the floor's values.
            floored = calibrate_level(model, design, curve, calibration, 30, "roll", least_life=life * 3,
                                      least_attack=attack * 2)
        finally:
            model.close()
        self.assertAlmostEqual(attacks, 4, delta=0.3)
        # The median moves in steps, from one class's kills to another's.
        self.assertTrue(8 <= kills <= 14, kills)
        self.assertEqual(floored[0], life * 3)
        self.assertEqual(floored[1], attack * 2)
        self.assertGreater(floored[2], attacks * 2)
        self.assertLess(floored[3], kills)

    def test_income_pays_for_the_potions_and_the_gear(self):
        design = PlayerDesign.load(BALANCE / "design" / "players.json")
        curve = CombatDesign.load(BALANCE / "design" / "combat.json").curve
        calibration = Calibration(attacks_per_kill=4, kills_per_life=10, attack_spread=0.1, levels=[40])
        openitem = Path.cwd() / "GameServer" / "OpenItem"
        potions = load_potions(openitem, {f"p{kind}10{tier}" for kind in "lm" for tier in range(1, 5)})
        prices = {code: item.price for code, item in load_items(openitem, catalogue_codes(BALANCE.parents[1])).items()}
        model = Model(MODEL, Path.cwd())
        try:
            row = level_income(model, design, curve, calibration, 40, "roll", potions, prices, 10, 720, 0.3, 0.5)
            rich = level_income(model, design, curve, calibration, 40, "roll", potions, prices, 10, 1e9, 0.3, 0.5)
        finally:
            model.close()
        self.assertGreater(row.potion_gold, 0)
        self.assertGreater(row.gear_price, 0)
        # The potions are 30% of the income, unless the gear needs more: half of 720 kills' income buys it.
        self.assertAlmostEqual(row.income, max(row.potion_gold / 0.3, row.gear_price / 360))
        self.assertAlmostEqual(rich.income, rich.potion_gold / 0.3)

    def test_bad_requests_are_errors(self):
        unknown, no_player, bad_level = ask("jump", "versus 40 5000 100 100 100 0 300 0 0 0", "player 1 999 0 shop 0 1 0 0 0 0")
        for answer in (unknown, no_player, bad_level):
            self.assertIn("error", answer)


if __name__ == "__main__":
    unittest.main()
