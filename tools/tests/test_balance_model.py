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
                                      "versus 40 5000 100 100 100 0 300", "versus 40 5000 100 100 100 50 300")
        # A monster's absorption is a percent of the hit (critical hits included).
        self.assertAlmostEqual(armoured["damage"], bare["damage"] / 2, delta=1)
        self.assertTrue(0.31 <= bare["hit"] <= 0.96)
        # At the player's level the block chance is the character's; absorption is taken from the monster's hit.
        self.assertAlmostEqual(bare["block"], fighter["block"] / 100)
        self.assertEqual(bare["monster_damage"], 100 - fighter["absorption"])
        # A monster's chance rises with its accuracy, tops at 95 (a hit on 0..95) and keeps nothing from the last
        # lookup.
        _, high, low, again = ask("player 1 40 2 shop 0 3 0 0 0 1 wa1", "versus 40 5000 100 100 100 0 5000",
                                  "versus 40 5000 100 100 100 0 1", "versus 40 5000 100 100 100 0 5000")
        self.assertEqual(high["monster_hit"], 0.96)
        self.assertLess(low["monster_hit"], high["monster_hit"])
        self.assertEqual(again, high)
        # A staff in hand sends no critical chance, so it never crits; an axe does.
        self.assertGreater(bare["critical"], 0)
        magician, staff = ask("player 7 40 2 shop 0 0 3 0 0 1 wm1", "versus 40 5000 100 100 100 0 300")
        self.assertTrue(magician["items"][0].startswith("wm1"))
        self.assertEqual(staff["critical"], 0)

    def test_every_level_quest_counts(self):
        # From level 90 a level brings 5 points and 5 of the level quests; the elite quest adds 10 at level 114.
        before, after = ask("player 1 113 3 shop 0 1 0 0 0 0", "player 1 114 3 shop 0 1 0 0 0 0")
        self.assertEqual(after["stats"][0] - before["stats"][0], 20)

    def test_bad_requests_are_errors(self):
        unknown, no_player, bad_level = ask("jump", "versus 40 5000 100 100 100 0 300", "player 1 999 0 shop 0 1 0 0 0 0")
        for answer in (unknown, no_player, bad_level):
            self.assertIn("error", answer)


if __name__ == "__main__":
    unittest.main()
