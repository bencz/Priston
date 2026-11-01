#pragma once

#include "game/skills/SkillCodes.h"
#include "game/skills/SkillSlots.h"
#include "game/skills/SpellDamage.h"
#include "platform/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>

// The skills' per-level values: one row per skill code and named column, read by the learned level minus one.
// A column has one shape: whole numbers, min-max pairs, rates or spell damage. The rules name the row at compile
// time (SkillLevels<SKILL_X, SkillColumn::Y>()), so a row that does not exist fails to build.
using SkillLevelInts = std::array<int, SKILL_POINT_MAX>;
using SkillLevelPairs = std::array<std::array<int, 2>, SKILL_POINT_MAX>;
using SkillLevelFloats = std::array<float, SKILL_POINT_MAX>;
using SkillLevelSpellDamage = std::array<SPELL_DAMAGE, SKILL_POINT_MAX>;

enum class SkillColumn : std::uint8_t
{
    Absorb,
    AbsorbPercent,
    Accuracy,
    AddAbsorb,
    AddAttack,
    AddCritical,
    AddDamage,
    AddEvasion,
    AddHit,
    AddLife,
    AddPercent,
    Agility,
    Amount,
    Area,
    AreaDamage,
    ArrowNum,
    AttackDelay,
    AttackNum,
    AttackRange,
    AttackRate,
    AttackRating,
    Block,
    BlockPercent,
    BlockRate,
    ChargingDamagePercent,
    ConvLife,
    Critical,
    Damage,
    DamageFire,
    DamageIce,
    DamageLightning,
    DamagePercent,
    DamageSubPercent,
    DecDamage,
    Defense,
    Delay,
    DemonDamage,
    Element,
    Evasion,
    EvasionPercent,
    FalconAddDamage,
    Fire,
    FireDamage,
    Heal,
    Hit,
    Hits,
    IceAddDamage,
    IceDamage,
    IceTime,
    LevelDivisor,
    Life,
    LifeAbsorb,
    LifeRegen,
    Lightning,
    LightningDamage,
    LightningNum,
    Mana,
    ManaLoss,
    ManaRegen,
    Mastery,
    MaxHits,
    MonsterSubCritical,
    Num,
    Percent,
    PushLength,
    Range,
    Rate,
    Rating,
    RatingPercent,
    Regen,
    RegenMana,
    ReturnDamage,
    ShadowNum,
    ShootingRange,
    Sight,
    Size,
    Slow,
    Speed,
    SpeedSubPercent,
    Spirit,
    SpiritBonus,
    Stamina,
    Strength,
    SubAbsorb,
    Success,
    Time,
    Undead,
    UndeadAbsorbPercent,
    UndeadDamage,
    UseLife,
    UseMana,
};

template <typename Levels>
struct SkillRow
{
    DWORD Code;
    SkillColumn Column;
    Levels Values;
};

inline constexpr SkillRow<SkillLevelInts> SkillIntRows[] = {
    {SKILL_EXTREME_SHIELD, SkillColumn::BlockRate, {{2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}},
    {SKILL_EXTREME_SHIELD, SkillColumn::Time, {{30, 50, 70, 90, 110, 130, 150, 170, 190, 210}}},
    {SKILL_EXTREME_SHIELD, SkillColumn::UseMana, {{12, 14, 17, 20, 23, 26, 30, 34, 39, 44}}},

    {SKILL_MECHANIC_BOMB, SkillColumn::AttackRange, {{50, 53, 56, 59, 62, 64, 66, 68, 70, 72}}},
    {SKILL_MECHANIC_BOMB, SkillColumn::UseMana, {{8, 10, 12, 14, 17, 20, 23, 26, 29, 33}}},

    {SKILL_PHYSICAL_ABSORB, SkillColumn::Time, {{30, 50, 70, 90, 110, 130, 150, 170, 190, 210}}},
    {SKILL_PHYSICAL_ABSORB, SkillColumn::UseMana, {{20, 24, 28, 32, 36, 40, 44, 48, 52, 56}}},

    {SKILL_POISON_ATTRIBUTE, SkillColumn::Percent, {{9, 17, 24, 30, 35, 39, 42, 44, 45, 46}}},

    {SKILL_GREAT_SMASH, SkillColumn::AttackRate, {{60, 70, 80, 90, 100, 120, 140, 160, 180, 200}}},
    {SKILL_GREAT_SMASH, SkillColumn::AddDamage, {{8, 16, 24, 32, 40, 48, 56, 64, 72, 80}}},
    {SKILL_GREAT_SMASH, SkillColumn::UseMana, {{22, 25, 28, 31, 34, 38, 42, 46, 50, 54}}},

    {SKILL_MAXIMIZE, SkillColumn::Damage, {{15, 20, 25, 30, 35, 40, 45, 50, 55, 60}}},
    {SKILL_MAXIMIZE, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_MAXIMIZE, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 43, 47, 51, 56}}},

    {SKILL_AUTOMATION, SkillColumn::Damage, {{30, 35, 40, 44, 48, 52, 55, 58, 63, 66}}},
    {SKILL_AUTOMATION, SkillColumn::Speed, {{1, 1, 1, 1, 1, 2, 2, 2, 2, 2}}},
    {SKILL_AUTOMATION, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_AUTOMATION, SkillColumn::UseMana, {{24, 27, 30, 33, 36, 39, 42, 45, 48, 51}}},

    {SKILL_SPARK, SkillColumn::Area, {{50, 54, 58, 62, 66, 70, 74, 78, 82, 86}}},
    {SKILL_SPARK, SkillColumn::UseMana, {{26, 28, 31, 34, 37, 40, 44, 46, 50, 55}}},

    {SKILL_METAL_ARMOR, SkillColumn::Defense, {{6, 11, 16, 20, 24, 28, 31, 34, 36, 38}}},
    {SKILL_METAL_ARMOR, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_METAL_ARMOR, SkillColumn::UseMana, {{32, 35, 38, 41, 44, 48, 52, 56, 60, 64}}},

    {SKILL_GRAND_SMASH, SkillColumn::AttackRate, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_GRAND_SMASH, SkillColumn::Damage, {{43, 49, 55, 61, 67, 73, 79, 85, 91, 97}}},
    {SKILL_GRAND_SMASH, SkillColumn::UseMana, {{26, 29, 32, 35, 38, 41, 44, 47, 50, 53}}},

    {SKILL_MECHANIC_WEAPON, SkillColumn::Mastery, {{5, 9, 13, 17, 21, 25, 29, 33, 37, 41}}},

    {SKILL_SPARK_SHIELD, SkillColumn::Damage, {{30, 42, 54, 66, 78, 90, 102, 114, 126, 138}}},
    {SKILL_SPARK_SHIELD, SkillColumn::Defense, {{8, 16, 24, 32, 40, 48, 56, 64, 72, 80}}},
    {SKILL_SPARK_SHIELD, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_SPARK_SHIELD, SkillColumn::UseMana, {{34, 36, 38, 41, 44, 47, 51, 55, 59, 64}}},

    {SKILL_MELEE_MASTERY, SkillColumn::DamagePercent, {{6, 10, 14, 18, 21, 24, 26, 28, 30, 32}}},

    {SKILL_FIRE_ATTRIBUTE, SkillColumn::Percent, {{9, 17, 24, 30, 35, 39, 42, 44, 45, 46}}},

    {SKILL_RAVING, SkillColumn::Damage, {{13, 16, 19, 22, 25, 28, 31, 34, 37, 40}}},
    {SKILL_RAVING, SkillColumn::Speed, {{2, 2, 2, 3, 3, 3, 4, 4, 4, 4}}},
    {SKILL_RAVING, SkillColumn::UseMana, {{14, 16, 18, 20, 22, 24, 26, 29, 32, 35}}},

    {SKILL_IMPACT, SkillColumn::AttackRating, {{20, 40, 60, 80, 100, 120, 140, 160, 180, 200}}},
    {SKILL_IMPACT, SkillColumn::Damage, {{20, 25, 29, 33, 37, 41, 45, 49, 52, 55}}},
    {SKILL_IMPACT, SkillColumn::UseMana, {{18, 20, 22, 24, 26, 29, 33, 37, 41, 45}}},

    {SKILL_TRIPLE_IMPACT, SkillColumn::Damage, {{35, 40, 25, 30, 35, 25, 30, 35, 40, 45}}},
    {SKILL_TRIPLE_IMPACT, SkillColumn::Hit, {{1, 1, 2, 2, 2, 3, 3, 3, 3, 3}}},
    {SKILL_TRIPLE_IMPACT, SkillColumn::UseMana, {{22, 24, 26, 29, 32, 35, 38, 41, 44, 47}}},

    {SKILL_BRUTAL_SWING, SkillColumn::Damage, {{10, 16, 22, 28, 34, 40, 45, 50, 55, 60}}},
    {SKILL_BRUTAL_SWING, SkillColumn::Critical, {{3, 7, 10, 13, 16, 19, 21, 24, 27, 30}}},
    {SKILL_BRUTAL_SWING, SkillColumn::UseMana, {{24, 26, 28, 31, 34, 38, 42, 47, 52, 58}}},

    {SKILL_ROAR, SkillColumn::Range, {{50, 60, 70, 80, 90, 100, 108, 116, 124, 130}}},
    {SKILL_ROAR, SkillColumn::Time, {{4, 6, 8, 10, 12, 14, 16, 18, 20, 22}}},
    {SKILL_ROAR, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 42, 45, 49, 53}}},

    {SKILL_RAGE_OF_ZECRAM, SkillColumn::Damage, {{14, 28, 42, 56, 70, 84, 98, 112, 126, 140}}},
    {SKILL_RAGE_OF_ZECRAM, SkillColumn::UseMana, {{29, 31, 33, 36, 39, 42, 45, 49, 53, 58}}},

    {SKILL_CONCENTRATION, SkillColumn::AttackRate, {{16, 32, 48, 64, 80, 96, 112, 128, 144, 160}}},
    {SKILL_CONCENTRATION, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_CONCENTRATION, SkillColumn::UseMana, {{35, 38, 41, 44, 47, 50, 53, 56, 59, 62}}},

    {SKILL_AVANGING_CRASH, SkillColumn::Damage, {{50, 55, 60, 65, 70, 75, 80, 85, 90, 95}}},
    {SKILL_AVANGING_CRASH, SkillColumn::AttackRate, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_AVANGING_CRASH, SkillColumn::UseMana, {{32, 34, 36, 38, 41, 44, 47, 50, 53, 56}}},

    {SKILL_SWIFT_AXE, SkillColumn::Speed, {{2, 4, 6, 8, 10, 11, 12, 13, 14, 15}}},
    {SKILL_SWIFT_AXE, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_SWIFT_AXE, SkillColumn::UseMana, {{40, 44, 48, 52, 56, 60, 64, 68, 72, 76}}},

    {SKILL_BONE_CRASH, SkillColumn::Damage, {{50, 55, 60, 65, 70, 75, 80, 85, 90, 95}}},
    {SKILL_BONE_CRASH, SkillColumn::DemonDamage, {{20, 25, 30, 35, 40, 45, 50, 55, 60, 65}}},
    {SKILL_BONE_CRASH, SkillColumn::UseMana, {{34, 36, 38, 41, 44, 47, 50, 53, 56, 59}}},

    {SKILL_PIKE_WIND, SkillColumn::PushLength, {{70, 75, 80, 85, 90, 95, 100, 105, 110, 120}}},
    {SKILL_PIKE_WIND, SkillColumn::UseMana, {{14, 16, 18, 20, 23, 26, 29, 32, 35, 39}}},

    {SKILL_ICE_ATTRIBUTE, SkillColumn::Percent, {{8, 15, 21, 26, 30, 33, 36, 39, 42, 45}}},

    {SKILL_CRITICAL_HIT, SkillColumn::Critical, {{15, 19, 23, 26, 29, 32, 34, 36, 38, 40}}},
    {SKILL_CRITICAL_HIT, SkillColumn::UseMana, {{14, 16, 18, 20, 23, 26, 29, 33, 37, 41}}},

    {SKILL_JUMPING_CRASH, SkillColumn::UseMana, {{16, 18, 20, 23, 26, 29, 32, 35, 39, 43}}},
    {SKILL_JUMPING_CRASH, SkillColumn::AttackRating, {{10, 20, 30, 40, 50, 55, 60, 65, 70, 75}}},
    {SKILL_JUMPING_CRASH, SkillColumn::Damage, {{40, 50, 60, 70, 80, 90, 100, 110, 120, 130}}},

    {SKILL_GROUND_PIKE, SkillColumn::Range, {{80, 82, 84, 86, 88, 90, 92, 94, 96, 98}}},
    {SKILL_GROUND_PIKE, SkillColumn::UseMana, {{19, 21, 23, 25, 28, 31, 34, 38, 42, 46}}},
    {SKILL_GROUND_PIKE, SkillColumn::Time, {{6, 7, 8, 9, 10, 11, 12, 13, 14, 15}}},

    {SKILL_TORNADO, SkillColumn::Damage, {{20, 29, 37, 44, 50, 55, 59, 62, 64, 65}}},
    {SKILL_TORNADO, SkillColumn::Range, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},
    {SKILL_TORNADO, SkillColumn::UseMana, {{23, 25, 27, 29, 32, 35, 38, 42, 46, 51}}},

    {SKILL_WEAPONE_DEFENCE_MASTERY, SkillColumn::Block, {{2, 4, 6, 8, 10, 11, 12, 13, 14, 15}}},

    {SKILL_EXPANSION, SkillColumn::Size, {{30, 38, 46, 54, 62, 70, 78, 86, 94, 102}}},
    {SKILL_EXPANSION, SkillColumn::Damage, {{30, 35, 40, 45, 50, 55, 60, 65, 70, 75}}},
    {SKILL_EXPANSION, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 43, 47, 50, 53}}},

    {SKILL_VENOM_SPEAR, SkillColumn::Num, {{3, 3, 3, 4, 4, 4, 5, 5, 5, 5}}},
    {SKILL_VENOM_SPEAR, SkillColumn::Time, {{5, 5, 5, 5, 6, 6, 6, 6, 7, 7}}},
    {SKILL_VENOM_SPEAR, SkillColumn::Range, {{90, 94, 98, 102, 106, 110, 114, 118, 122, 126}}},
    {SKILL_VENOM_SPEAR, SkillColumn::UseMana, {{30, 33, 36, 39, 42, 45, 48, 51, 54, 57}}},

    {SKILL_VANISH, SkillColumn::Damage, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},
    {SKILL_VANISH, SkillColumn::Range, {{-40, -46, -52, -58, -64, -70, -75, -80, -85, -90}}},
    {SKILL_VANISH, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_VANISH, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 62, 66, 70}}},

    {SKILL_CRITICAL_MASTERY, SkillColumn::Critical, {{9, 11, 12, 13, 14, 15, 16, 17, 18, 19}}},

    {SKILL_CHAIN_LANCE, SkillColumn::Damage, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},
    {SKILL_CHAIN_LANCE, SkillColumn::UseMana, {{32, 35, 38, 41, 44, 47, 50, 53, 56, 59}}},

    {SKILL_SCOUT_HAWK, SkillColumn::AttackRate, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},
    {SKILL_SCOUT_HAWK, SkillColumn::Time, {{5, 6, 7, 8, 9, 10, 11, 12, 13, 14}}},
    {SKILL_SCOUT_HAWK, SkillColumn::UseMana, {{14, 16, 18, 20, 23, 26, 30, 34, 39, 44}}},

    {SKILL_SHOOTING_MASTERY, SkillColumn::DamagePercent, {{4, 8, 12, 16, 20, 24, 28, 32, 36, 40}}},

    {SKILL_WIND_ARROW, SkillColumn::Speed, {{2, 2, 2, 3, 3, 3, 4, 4, 4, 5}}},
    {SKILL_WIND_ARROW, SkillColumn::Damage, {{15, 24, 32, 39, 45, 50, 54, 57, 59, 60}}},
    {SKILL_WIND_ARROW, SkillColumn::UseMana, {{12, 14, 16, 18, 20, 23, 26, 29, 32, 35}}},

    {SKILL_PERFECT_AIM, SkillColumn::AttackRate, {{26, 27, 29, 32, 36, 41, 47, 54, 62, 71}}},
    {SKILL_PERFECT_AIM, SkillColumn::Damage, {{4, 6, 8, 10, 12, 14, 16, 18, 19, 20}}},
    {SKILL_PERFECT_AIM, SkillColumn::LevelDivisor, {{8, 8, 8, 8, 7, 7, 7, 6, 6, 6}}},
    {SKILL_PERFECT_AIM, SkillColumn::UseMana, {{14, 16, 18, 20, 22, 25, 28, 31, 35, 39}}},

    {SKILL_DIONS_EYE, SkillColumn::AttackRate, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},

    {SKILL_FALCON, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_FALCON, SkillColumn::UseMana, {{24, 26, 28, 30, 33, 36, 39, 43, 47, 52}}},

    {SKILL_ARROW_OF_RAGE, SkillColumn::Damage, {{6, 6, 6, 6, 5, 5, 5, 5, 4, 4}}},
    {SKILL_ARROW_OF_RAGE, SkillColumn::Area, {{55, 59, 63, 67, 70, 73, 76, 79, 82, 85}}},
    {SKILL_ARROW_OF_RAGE, SkillColumn::UseMana, {{24, 26, 28, 31, 34, 37, 40, 44, 48, 53}}},

    {SKILL_AVALANCHE, SkillColumn::Speed, {{1, 1, 1, 2, 2, 2, 3, 3, 3, 4}}},
    {SKILL_AVALANCHE, SkillColumn::Damage, {{15, 19, 23, 27, 31, 35, 39, 43, 47, 51}}},
    {SKILL_AVALANCHE, SkillColumn::ArrowNum, {{3, 3, 3, 4, 4, 4, 5, 5, 5, 6}}},
    {SKILL_AVALANCHE, SkillColumn::UseMana, {{25, 28, 31, 34, 38, 42, 46, 51, 56, 61}}},

    {SKILL_ELEMENTAL_SHOT, SkillColumn::UseMana, {{27, 29, 31, 33, 36, 39, 42, 45, 48, 51}}},

    {SKILL_GOLDEN_FALCON, SkillColumn::Damage, {{120, 125, 130, 135, 140, 145, 150, 155, 160, 165}}},
    {SKILL_GOLDEN_FALCON, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_GOLDEN_FALCON, SkillColumn::UseMana, {{33, 36, 39, 42, 46, 50, 54, 59, 64, 70}}},

    {SKILL_BOMB_SHOT, SkillColumn::Damage, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_BOMB_SHOT, SkillColumn::DemonDamage, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_BOMB_SHOT, SkillColumn::Area, {{82, 84, 86, 88, 90, 92, 94, 96, 98, 100}}},
    {SKILL_BOMB_SHOT, SkillColumn::UseMana, {{28, 31, 34, 37, 40, 43, 46, 49, 52, 53}}},

    {SKILL_PERFORATION, SkillColumn::Damage, {{10, 16, 22, 28, 34, 40, 46, 52, 58, 64}}},
    {SKILL_PERFORATION, SkillColumn::Critical, {{3, 6, 9, 12, 15, 18, 21, 24, 27, 30}}},
    {SKILL_PERFORATION, SkillColumn::UseMana, {{28, 31, 34, 37, 40, 43, 46, 49, 52, 53}}},
    {SKILL_PERFORATION, SkillColumn::AttackRange, {{30, 34, 38, 42, 46, 50, 54, 58, 62, 66}}},

    {SKILL_SWORD_BLAST, SkillColumn::UseMana, {{8, 10, 12, 15, 18, 21, 25, 29, 33, 38}}},
    {SKILL_SWORD_BLAST, SkillColumn::ShootingRange, {{80, 84, 88, 92, 96, 100, 104, 108, 112, 116}}},

    {SKILL_HOLY_BODY, SkillColumn::UseMana, {{18, 21, 24, 27, 30, 34, 38, 42, 46, 50}}},
    {SKILL_HOLY_BODY, SkillColumn::Absorb, {{8, 12, 16, 19, 22, 25, 27, 29, 31, 33}}},
    {SKILL_HOLY_BODY, SkillColumn::Time, {{30, 50, 70, 90, 110, 130, 150, 170, 190, 210}}},

    {SKILL_PHYSICAL_TRANING, SkillColumn::Stamina, {{5, 8, 11, 14, 17, 20, 23, 26, 28, 30}}},

    {SKILL_DOUBLE_CRASH, SkillColumn::UseMana, {{18, 20, 22, 24, 27, 30, 33, 36, 39, 42}}},
    {SKILL_DOUBLE_CRASH, SkillColumn::Damage, {{10, 14, 18, 22, 25, 28, 31, 34, 37, 40}}},
    {SKILL_DOUBLE_CRASH, SkillColumn::Critical, {{3, 3, 4, 4, 5, 5, 6, 6, 7, 7}}},

    {SKILL_HOLY_VALOR, SkillColumn::Damage, {{18, 22, 26, 30, 34, 38, 42, 46, 50, 54}}},
    {SKILL_HOLY_VALOR, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_HOLY_VALOR, SkillColumn::UseMana, {{23, 26, 29, 32, 35, 38, 41, 44, 47, 50}}},

    {SKILL_BRANDISH, SkillColumn::Range, {{70, 72, 74, 76, 78, 80, 82, 84, 86, 88}}},
    {SKILL_BRANDISH, SkillColumn::Damage, {{10, 16, 22, 28, 34, 40, 46, 52, 58, 64}}},
    {SKILL_BRANDISH, SkillColumn::UseMana, {{22, 24, 26, 28, 30, 33, 36, 39, 42, 45}}},

    {SKILL_PIERCING, SkillColumn::Damage, {{10, 17, 24, 31, 38, 45, 52, 59, 66, 73}}},
    {SKILL_PIERCING, SkillColumn::AttackRating, {{40, 50, 60, 70, 80, 90, 100, 110, 120, 130}}},
    {SKILL_PIERCING, SkillColumn::UseMana, {{24, 26, 28, 30, 32, 34, 36, 38, 40, 42}}},

    {SKILL_DRASTIC_SPIRIT, SkillColumn::Defense, {{6, 9, 12, 15, 18, 20, 22, 23, 24, 25}}},
    {SKILL_DRASTIC_SPIRIT, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_DRASTIC_SPIRIT, SkillColumn::UseMana, {{25, 27, 29, 32, 35, 38, 41, 45, 49, 54}}},

    {SKILL_SWORD_MASTERY, SkillColumn::DamagePercent, {{11, 14, 17, 20, 23, 26, 29, 32, 35, 38}}},

    {SKILL_DIVINE_INHALATION, SkillColumn::Life, {{9, 18, 27, 36, 45, 54, 63, 72, 81, 90}}},
    {SKILL_DIVINE_INHALATION, SkillColumn::Block, {{2, 2, 3, 3, 4, 4, 5, 5, 6, 6}}},
    {SKILL_DIVINE_INHALATION, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_DIVINE_INHALATION, SkillColumn::UseMana, {{30, 33, 36, 39, 43, 47, 51, 55, 60, 65}}},

    {SKILL_HOLY_INCANTATION, SkillColumn::Success, {{45, 54, 62, 69, 75, 80, 84, 88, 92, 96}}},
    {SKILL_HOLY_INCANTATION, SkillColumn::AddLife, {{100, 120, 140, 160, 180, 200, 220, 240, 260, 280}}},
    {SKILL_HOLY_INCANTATION, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_HOLY_INCANTATION, SkillColumn::UseMana, {{36, 39, 42, 45, 48, 52, 56, 60, 65, 70}}},

    {SKILL_GRAND_CROSS, SkillColumn::Damage, {{35, 40, 45, 50, 55, 60, 65, 70, 75, 80}}},
    {SKILL_GRAND_CROSS, SkillColumn::AttackRate, {{35, 40, 45, 50, 55, 60, 65, 70, 75, 80}}},
    {SKILL_GRAND_CROSS, SkillColumn::UndeadDamage, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_GRAND_CROSS, SkillColumn::UseMana, {{28, 31, 34, 37, 40, 43, 46, 49, 52, 55}}},

    {SKILL_SHIELD_STRIKE, SkillColumn::UseMana, {{16, 18, 20, 22, 24, 27, 30, 33, 36, 40}}},

    {SKILL_FARINA, SkillColumn::UseMana, {{17, 19, 21, 23, 26, 29, 32, 35, 38, 41}}},
    {SKILL_FARINA, SkillColumn::Speed, {{1, 1, 1, 1, 2, 2, 2, 2, 2, 2}}},
    {SKILL_FARINA, SkillColumn::AttackRate, {{30, 40, 50, 60, 70, 80, 90, 100, 110, 120}}},

    {SKILL_THROWING_MASTERY, SkillColumn::Damage, {{18, 22, 26, 30, 34, 38, 41, 44, 47, 50}}},

    {SKILL_VIGOR_SPEAR, SkillColumn::UseMana, {{19, 21, 23, 25, 28, 31, 34, 37, 40, 43}}},

    {SKILL_WINDY, SkillColumn::AttackRating, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},
    {SKILL_WINDY, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_WINDY, SkillColumn::UseMana, {{24, 26, 28, 30, 32, 34, 37, 40, 44, 48}}},

    {SKILL_TWIST_JAVELIN, SkillColumn::Damage, {{10, 22, 34, 46, 58, 70, 82, 94, 106, 118}}},
    {SKILL_TWIST_JAVELIN, SkillColumn::AttackRating, {{10, 22, 34, 46, 58, 70, 82, 94, 106, 118}}},
    {SKILL_TWIST_JAVELIN, SkillColumn::UseMana, {{20, 22, 24, 27, 30, 33, 36, 40, 44, 48}}},

    {SKILL_SOUL_SUCKER, SkillColumn::Absorb, {{10, 13, 16, 19, 22, 25, 28, 31, 34, 37}}},
    {SKILL_SOUL_SUCKER, SkillColumn::UseMana, {{25, 28, 31, 34, 38, 42, 46, 50, 55, 60}}},

    {SKILL_FIRE_JAVELIN, SkillColumn::UseMana, {{25, 27, 29, 32, 35, 38, 41, 44, 47, 50}}},

    {SKILL_SPLIT_JAVELIN, SkillColumn::AttackNum, {{3, 3, 3, 3, 3, 3, 3, 3, 3, 3}}},
    {SKILL_SPLIT_JAVELIN, SkillColumn::Damage, {{8, 14, 20, 26, 32, 38, 44, 50, 56, 62}}},
    {SKILL_SPLIT_JAVELIN, SkillColumn::AttackRate, {{-10, -7, -4, -1, 2, 5, 8, 12, 16, 20}}},
    {SKILL_SPLIT_JAVELIN, SkillColumn::UseMana, {{30, 33, 36, 39, 42, 45, 48, 51, 54, 57}}},

    {SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::Damage, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_TRIUMPH_OF_VALHALLA, SkillColumn::UseMana, {{32, 34, 36, 39, 42, 45, 49, 54, 59, 65}}},

    {SKILL_LIGHTNING_JAVELIN, SkillColumn::UseMana, {{30, 32, 34, 37, 40, 43, 47, 50, 53, 56}}},

    {SKILL_STORM_JAVELIN, SkillColumn::Damage, {{22, 28, 34, 40, 46, 52, 58, 64, 70, 76}}},
    {SKILL_STORM_JAVELIN, SkillColumn::UseMana, {{34, 36, 38, 41, 44, 47, 50, 53, 56, 59}}},

    {SKILL_HEALING, SkillColumn::UseMana, {{11, 14, 17, 20, 24, 28, 32, 37, 42, 47}}},

    {SKILL_HOLY_BOLT, SkillColumn::UseMana, {{14, 17, 20, 23, 27, 31, 35, 40, 45, 50}}},

    {SKILL_MULTISPARK, SkillColumn::UseMana, {{16, 19, 22, 25, 29, 33, 37, 42, 47, 52}}},
    {SKILL_MULTISPARK, SkillColumn::Num, {{4, 4, 4, 5, 5, 5, 6, 6, 7, 7}}},

    {SKILL_HOLY_MIND, SkillColumn::UseMana, {{22, 25, 28, 32, 36, 40, 45, 50, 55, 60}}},
    {SKILL_HOLY_MIND, SkillColumn::DecDamage, {{10, 13, 16, 19, 22, 25, 28, 30, 32, 34}}},

    {SKILL_DIVINE_LIGHTNING, SkillColumn::Num, {{3, 3, 3, 4, 4, 4, 5, 5, 5, 6}}},
    {SKILL_DIVINE_LIGHTNING, SkillColumn::UseMana, {{24, 26, 28, 31, 34, 37, 40, 44, 48, 53}}},

    {SKILL_HOLY_REFLECTION, SkillColumn::ReturnDamage, {{20, 30, 40, 50, 60, 70, 80, 90, 100, 110}}},
    {SKILL_HOLY_REFLECTION, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_HOLY_REFLECTION, SkillColumn::UseMana, {{24, 27, 30, 33, 36, 40, 44, 48, 52, 57}}},

    {SKILL_GRAND_HEALING, SkillColumn::Range, {{300, 310, 320, 330, 340, 350, 360, 370, 380, 390}}},
    {SKILL_GRAND_HEALING, SkillColumn::UseMana, {{24, 26, 29, 32, 36, 40, 44, 49, 54, 59}}},

    {SKILL_VIGOR_BALL, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 42, 45, 48, 51}}},

    {SKILL_RESURRECTION, SkillColumn::Percent, {{40, 47, 54, 61, 67, 73, 79, 84, 89, 94}}},
    {SKILL_RESURRECTION, SkillColumn::UseMana, {{70, 66, 62, 58, 54, 50, 46, 42, 38, 34}}},

    {SKILL_EXTINCTION, SkillColumn::Percent, {{60, 64, 68, 72, 76, 80, 84, 88, 92, 96}}},
    {SKILL_EXTINCTION, SkillColumn::Amount, {{20, 25, 30, 34, 38, 41, 44, 47, 50, 52}}},
    {SKILL_EXTINCTION, SkillColumn::UseMana, {{30, 32, 34, 37, 40, 43, 47, 51, 55, 60}}},

    {SKILL_VIRTUAL_LIFE, SkillColumn::Percent, {{12, 14, 16, 18, 20, 22, 24, 26, 28, 30}}},
    {SKILL_VIRTUAL_LIFE, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_VIRTUAL_LIFE, SkillColumn::UseMana, {{60, 63, 66, 69, 73, 77, 81, 86, 91, 97}}},

    {SKILL_AGONY, SkillColumn::UseMana, {{5, 6, 7, 8, 9, 10, 11, 12, 13, 14}}},
    {SKILL_AGONY, SkillColumn::ConvLife, {{4, 8, 12, 16, 20, 24, 28, 32, 36, 40}}},

    {SKILL_FIRE_BOLT, SkillColumn::UseMana, {{16, 18, 20, 22, 25, 28, 31, 34, 38, 42}}},

    {SKILL_ZENITH, SkillColumn::UseMana, {{18, 20, 22, 25, 28, 31, 35, 39, 43, 48}}},
    {SKILL_ZENITH, SkillColumn::Element, {{2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}},
    {SKILL_ZENITH, SkillColumn::Time, {{30, 50, 70, 90, 110, 130, 150, 170, 190, 210}}},

    {SKILL_FIRE_BALL, SkillColumn::UseMana, {{22, 24, 26, 28, 31, 34, 38, 42, 46, 50}}},
    {SKILL_FIRE_BALL, SkillColumn::Area, {{70, 72, 74, 76, 78, 80, 82, 84, 86, 88}}},
    {SKILL_FIRE_BALL, SkillColumn::Range, {{163, 166, 169, 172, 175, 178, 181, 184, 187, 190}}},

    {SKILL_MENTAL_MASTERY, SkillColumn::Mana, {{5, 8, 11, 14, 17, 20, 23, 26, 29, 32}}},

    {SKILL_WATORNADO, SkillColumn::Area, {{70, 72, 74, 76, 78, 80, 82, 84, 86, 88}}},
    {SKILL_WATORNADO, SkillColumn::Range, {{170, 174, 178, 182, 186, 190, 194, 198, 202, 206}}},
    {SKILL_WATORNADO, SkillColumn::UseMana, {{25, 27, 29, 32, 35, 38, 42, 46, 50, 55}}},

    {SKILL_ENCHANT_WEAPON, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_ENCHANT_WEAPON, SkillColumn::UseMana, {{30, 32, 34, 37, 40, 44, 48, 53, 58, 64}}},

    {SKILL_DEAD_RAY, SkillColumn::Range, {{185, 190, 195, 200, 205, 210, 215, 220, 225, 230}}},
    {SKILL_DEAD_RAY, SkillColumn::UseMana, {{26, 29, 32, 35, 39, 43, 47, 51, 55, 59}}},

    {SKILL_ENERGY_SHIELD, SkillColumn::DecDamage, {{10, 13, 16, 19, 21, 24, 26, 28, 29, 30}}},
    {SKILL_ENERGY_SHIELD, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_ENERGY_SHIELD, SkillColumn::UseMana, {{34, 37, 40, 43, 47, 51, 55, 60, 66, 72}}},

    {SKILL_DIASTROPHISM, SkillColumn::Area, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},
    {SKILL_DIASTROPHISM, SkillColumn::UseMana, {{30, 33, 36, 39, 43, 47, 51, 56, 61, 67}}},

    {SKILL_SPIRIT_ELEMENTAL, SkillColumn::Damage, {{2, 4, 6, 8, 10, 13, 16, 19, 22, 25}}},
    {SKILL_SPIRIT_ELEMENTAL, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_SPIRIT_ELEMENTAL, SkillColumn::UseMana, {{36, 39, 42, 45, 48, 51, 54, 57, 60, 63}}},

    {SKILL_SILRAPHIM, SkillColumn::UseMana, {{120, 125, 130, 135, 140, 145, 150, 155, 160, 165}}},
    {SKILL_SILRAPHIM, SkillColumn::Range, {{110, 120, 130, 140, 150, 160, 170, 180, 190, 200}}},

    {SKILL_VIS_TENUS, SkillColumn::UseMana, {{135, 139, 143, 147, 151, 155, 159, 163, 167, 171}}},
    {SKILL_VIS_TENUS, SkillColumn::Life, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},
    {SKILL_VIS_TENUS, SkillColumn::Damage, {{10, 13, 16, 19, 22, 25, 28, 31, 34, 37}}},
    {SKILL_VIS_TENUS, SkillColumn::Time, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},

    {SKILL_PRIMA_IGNIS, SkillColumn::UseMana, {{152, 156, 160, 164, 168, 172, 176, 180, 184, 188}}},
    {SKILL_PRIMA_IGNIS, SkillColumn::Percent, {{200, 270, 340, 410, 480, 550, 620, 690, 760, 830}}},

    {SKILL_THIRD_ANIMA, SkillColumn::UseMana, {{166, 170, 174, 178, 182, 186, 190, 194, 198, 202}}},
    {SKILL_THIRD_ANIMA, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_THIRD_ANIMA, SkillColumn::Damage, {{15, 30, 45, 60, 75, 90, 105, 120, 135, 150}}},
    {SKILL_THIRD_ANIMA, SkillColumn::ManaLoss, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},
    {SKILL_THIRD_ANIMA, SkillColumn::SpiritBonus, {{8, 11, 14, 17, 20, 23, 26, 29, 32, 35}}},

    {SKILL_DANCING_SWORD, SkillColumn::AttackDelay, {{5, 5, 5, 5, 4, 4, 4, 4, 3, 3}}},
    {SKILL_DANCING_SWORD, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_DANCING_SWORD, SkillColumn::UseMana, {{35, 37, 39, 42, 45, 48, 52, 56, 61, 66}}},

    {SKILL_IMPULSION, SkillColumn::Range, {{130, 135, 140, 145, 150, 155, 160, 165, 170, 175}}},
    {SKILL_IMPULSION, SkillColumn::LightningNum, {{3, 3, 4, 4, 5, 5, 6, 6, 7, 7}}},
    {SKILL_IMPULSION, SkillColumn::UseMana, {{35, 38, 40, 43, 46, 49, 53, 57, 61, 65}}},

    {SKILL_COMPULSION, SkillColumn::AddAbsorb, {{5, 7, 9, 11, 13, 15, 17, 19, 21, 23}}},
    {SKILL_COMPULSION, SkillColumn::Area, {{150, 160, 170, 180, 190, 200, 210, 220, 230, 240}}},
    {SKILL_COMPULSION, SkillColumn::Time, {{16, 24, 32, 40, 48, 57, 66, 75, 84, 93}}},
    {SKILL_COMPULSION, SkillColumn::UseMana, {{50, 54, 58, 62, 66, 70, 74, 78, 82, 86}}},

    {SKILL_MAGNETIC_SPHERE, SkillColumn::Area, {{80, 80, 85, 85, 90, 90, 95, 95, 100, 100}}},
    {SKILL_MAGNETIC_SPHERE, SkillColumn::AttackDelay, {{6, 6, 6, 5, 5, 5, 4, 4, 4, 3}}},
    {SKILL_MAGNETIC_SPHERE, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_MAGNETIC_SPHERE, SkillColumn::UseMana, {{60, 65, 70, 75, 80, 85, 90, 95, 100, 105}}},

    {SKILL_METAL_GOLEM, SkillColumn::Hit, {{660, 680, 700, 720, 740, 760, 780, 800, 820, 840}}},
    {SKILL_METAL_GOLEM, SkillColumn::Defense, {{355, 400, 445, 490, 535, 580, 625, 670, 715, 760}}},
    {SKILL_METAL_GOLEM, SkillColumn::Life, {{4100, 4300, 4500, 4700, 4900, 5100, 5300, 5500, 5700, 5900}}},
    {SKILL_METAL_GOLEM, SkillColumn::UseMana, {{60, 64, 68, 72, 76, 80, 84, 88, 92, 96}}},

    {SKILL_LAND_MINING, SkillColumn::UseMana, {{55, 58, 61, 64, 67, 70, 73, 76, 79, 82}}},
    {SKILL_LAND_MINING, SkillColumn::Range, {{80, 90, 100, 110, 120, 130, 140, 150, 160, 170}}},
    {SKILL_LAND_MINING, SkillColumn::Rate, {{30, 38, 46, 54, 62, 70, 78, 86, 94, 102}}},
    {SKILL_LAND_MINING, SkillColumn::MaxHits, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},

    {SKILL_HYPER_SONIC, SkillColumn::UseMana, {{80, 85, 90, 95, 100, 105, 110, 115, 120, 125}}},
    {SKILL_HYPER_SONIC, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_HYPER_SONIC, SkillColumn::Speed, {{3, 6, 9, 11, 13, 15, 16, 17, 18, 19}}},

    {SKILL_ROLLING_SMASH, SkillColumn::UseMana, {{60, 63, 66, 69, 72, 75, 78, 81, 84, 87}}},
    {SKILL_ROLLING_SMASH, SkillColumn::Damage, {{50, 70, 90, 110, 130, 150, 170, 190, 210, 230}}},
    {SKILL_ROLLING_SMASH, SkillColumn::Rating, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},
    {SKILL_ROLLING_SMASH, SkillColumn::RatingPercent, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},

    {SKILL_POWER_ENHANCEMENT, SkillColumn::UseMana, {{85, 90, 95, 100, 105, 110, 115, 120, 125, 130}}},
    {SKILL_POWER_ENHANCEMENT, SkillColumn::Range, {{200, 220, 240, 260, 280, 300, 320, 340, 360, 380}}},
    {SKILL_POWER_ENHANCEMENT, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_POWER_ENHANCEMENT, SkillColumn::Damage, {{4, 10, 16, 22, 28, 34, 40, 46, 52, 58}}},

    {SKILL_DETORYER, SkillColumn::DamagePercent, {{15, 30, 45, 60, 75, 90, 105, 120, 135, 150}}},
    {SKILL_DETORYER, SkillColumn::AddCritical, {{10, 12, 14, 16, 18, 20, 22, 24, 26, 28}}},
    {SKILL_DETORYER, SkillColumn::UseMana, {{46, 48, 50, 52, 54, 56, 58, 60, 62, 64}}},

    {SKILL_BERSERKER, SkillColumn::AddAttack, {{20, 24, 28, 32, 36, 40, 44, 48, 52, 56}}},
    {SKILL_BERSERKER, SkillColumn::SubAbsorb, {{-2, -4, -6, -8, -10, -12, -14, -16, -18, -20}}},
    {SKILL_BERSERKER, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_BERSERKER, SkillColumn::UseMana, {{52, 55, 58, 61, 64, 67, 70, 73, 76, 79}}},

    {SKILL_CYCLONE_STRIKE, SkillColumn::DamagePercent, {{15, 22, 29, 36, 43, 50, 57, 64, 71, 78}}},
    {SKILL_CYCLONE_STRIKE, SkillColumn::AttackNum, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},
    {SKILL_CYCLONE_STRIKE, SkillColumn::Area, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},
    {SKILL_CYCLONE_STRIKE, SkillColumn::UseMana, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},

    {SKILL_BOOST_HEALTH, SkillColumn::Life, {{10, 20, 30, 40, 50, 70, 90, 110, 130, 150}}},

    {SKILL_DOWN_HIT, SkillColumn::UseMana, {{58, 61, 64, 67, 70, 73, 76, 79, 82, 85}}},
    {SKILL_DOWN_HIT, SkillColumn::Damage, {{50, 80, 110, 140, 170, 200, 230, 260, 290, 320}}},
    {SKILL_DOWN_HIT, SkillColumn::Accuracy, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},

    {SKILL_POWER_DASH, SkillColumn::UseMana, {{70, 75, 80, 85, 90, 95, 100, 105, 110, 115}}},
    {SKILL_POWER_DASH, SkillColumn::Damage, {{15, 30, 45, 60, 75, 90, 105, 120, 135, 150}}},
    {SKILL_POWER_DASH, SkillColumn::Time, {{10, 13, 16, 19, 22, 25, 28, 31, 34, 37}}},

    {SKILL_MORTAL_BLOW, SkillColumn::UseMana, {{63, 66, 69, 72, 75, 78, 81, 84, 87, 90}}},
    {SKILL_MORTAL_BLOW, SkillColumn::Damage, {{40, 60, 80, 100, 120, 140, 160, 180, 200, 220}}},
    {SKILL_MORTAL_BLOW, SkillColumn::MaxHits, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},
    {SKILL_MORTAL_BLOW, SkillColumn::Range, {{120, 130, 140, 150, 160, 170, 180, 190, 200, 210}}},

    {SKILL_BLOODY_BERSERKER, SkillColumn::UseMana, {{86, 90, 94, 98, 102, 106, 110, 114, 118, 122}}},
    {SKILL_BLOODY_BERSERKER, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_BLOODY_BERSERKER, SkillColumn::Absorb, {{-5, -7, -9, -11, -13, -15, -17, -19, -21, -23}}},
    {SKILL_BLOODY_BERSERKER, SkillColumn::Damage, {{110, 140, 170, 200, 230, 260, 290, 320, 350, 380}}},

    {SKILL_ASSASSIN_EYE, SkillColumn::AddCritical, {{10, 14, 18, 22, 26, 30, 34, 38, 42, 46}}},
    {SKILL_ASSASSIN_EYE, SkillColumn::MonsterSubCritical, {{-4, -5, -6, -7, -8, -9, -10, -11, -12, -13}}},
    {SKILL_ASSASSIN_EYE, SkillColumn::Time, {{12, 13, 14, 15, 16, 17, 18, 19, 20, 21}}},
    {SKILL_ASSASSIN_EYE, SkillColumn::UseMana, {{47, 49, 51, 53, 55, 57, 59, 61, 63, 65}}},

    {SKILL_CHARGING_STRIKE, SkillColumn::DamagePercent, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},
    {SKILL_CHARGING_STRIKE, SkillColumn::ChargingDamagePercent, {{30, 45, 60, 75, 90, 105, 120, 135, 150, 165}}},
    {SKILL_CHARGING_STRIKE, SkillColumn::Time, {{9, 18, 27, 36, 45, 54, 63, 72, 81, 90}}},
    {SKILL_CHARGING_STRIKE, SkillColumn::UseMana, {{48, 51, 54, 57, 60, 63, 66, 69, 72, 75}}},

    {SKILL_VAGUE, SkillColumn::EvasionPercent, {{6, 8, 10, 12, 14, 17, 20, 23, 26, 29}}},
    {SKILL_VAGUE, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_VAGUE, SkillColumn::UseMana, {{55, 58, 61, 64, 67, 70, 73, 76, 79, 82}}},

    {SKILL_SHADOW_MASTER, SkillColumn::DamagePercent, {{10, 15, 20, 25, 25, 30, 35, 40, 40, 45}}},
    {SKILL_SHADOW_MASTER, SkillColumn::ShadowNum, {{3, 3, 4, 4, 5, 5, 6, 6, 7, 7}}},
    {SKILL_SHADOW_MASTER, SkillColumn::UseMana, {{52, 55, 58, 61, 64, 67, 70, 73, 76, 79}}},

    {SKILL_DANCING_REAPER, SkillColumn::UseMana, {{58, 61, 64, 67, 70, 73, 76, 79, 82, 85}}},
    {SKILL_DANCING_REAPER, SkillColumn::Damage, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},

    {SKILL_FINAL_SPEAR, SkillColumn::UseMana, {{63, 66, 69, 72, 75, 78, 81, 84, 87, 90}}},
    {SKILL_FINAL_SPEAR, SkillColumn::Range, {{120, 130, 140, 150, 160, 170, 180, 190, 200, 210}}},
    {SKILL_FINAL_SPEAR, SkillColumn::MaxHits, {{6, 6, 6, 6, 6, 6, 6, 6, 6, 6}}},

    {SKILL_AMPLIFIED, SkillColumn::UseMana, {{86, 90, 94, 98, 102, 106, 110, 114, 118, 122}}},
    {SKILL_AMPLIFIED, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_AMPLIFIED, SkillColumn::Absorb, {{-5, -7, -9, -11, -13, -15, -17, -19, -21, -23}}},
    {SKILL_AMPLIFIED, SkillColumn::Accuracy, {{30, 35, 40, 45, 50, 55, 60, 65, 70, 75}}},
    {SKILL_AMPLIFIED, SkillColumn::Damage, {{30, 40, 50, 60, 70, 80, 90, 100, 110, 120}}},

    {SKILL_SIDE_SPIN_ATTACK, SkillColumn::UseMana, {{70, 75, 80, 85, 90, 95, 100, 105, 110, 115}}},
    {SKILL_SIDE_SPIN_ATTACK, SkillColumn::Damage, {{40, 60, 80, 100, 120, 140, 160, 180, 200, 220}}},
    {SKILL_SIDE_SPIN_ATTACK, SkillColumn::LifeAbsorb, {{10, 13, 16, 19, 22, 25, 28, 31, 34, 37}}},

    {SKILL_RECALL_WOLVERIN, SkillColumn::Hit, {{900, 1000, 1100, 1200, 1300, 1400, 1500, 1600, 1700, 1800}}},
    {SKILL_RECALL_WOLVERIN, SkillColumn::Defense, {{1000, 1050, 1100, 1150, 1200, 1250, 1300, 1350, 1400, 1450}}},
    {SKILL_RECALL_WOLVERIN, SkillColumn::Life, {{2000, 2200, 2400, 2600, 2800, 3000, 3200, 3400, 3600, 3800}}},
    {SKILL_RECALL_WOLVERIN, SkillColumn::UseMana, {{52, 56, 60, 64, 68, 72, 76, 80, 84, 88}}},

    {SKILL_EVASION_MASTERY, SkillColumn::AddPercent, {{11, 13, 15, 17, 19, 21, 23, 24, 25, 26}}},

    {SKILL_PHOENIX_SHOT, SkillColumn::DamagePercent, {{50, 62, 74, 86, 98, 110, 122, 134, 146, 158}}},
    {SKILL_PHOENIX_SHOT, SkillColumn::Time, {{9, 18, 27, 36, 45, 54, 63, 72, 81, 90}}},
    {SKILL_PHOENIX_SHOT, SkillColumn::UseMana, {{33, 35, 37, 40, 43, 46, 50, 54, 58, 62}}},

    {SKILL_FORCE_OF_NATURE, SkillColumn::AddDamage, {{12, 15, 18, 21, 24, 27, 30, 33, 36, 39}}},
    {SKILL_FORCE_OF_NATURE, SkillColumn::AddHit, {{20, 30, 40, 50, 60, 70, 80, 90, 100, 110}}},
    {SKILL_FORCE_OF_NATURE, SkillColumn::FalconAddDamage, {{22, 26, 30, 34, 38, 42, 46, 50, 54, 58}}},
    {SKILL_FORCE_OF_NATURE, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_FORCE_OF_NATURE, SkillColumn::UseMana, {{51, 54, 57, 60, 63, 66, 69, 72, 75, 78}}},

    {SKILL_EVADE_SHOT, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 61, 64, 67}}},
    {SKILL_EVADE_SHOT, SkillColumn::Damage, {{65, 78, 91, 104, 117, 130, 143, 156, 169, 182}}},
    {SKILL_EVADE_SHOT, SkillColumn::Time, {{4, 6, 8, 10, 12, 13, 14, 15, 16, 17}}},

    {SKILL_THUNDER_ROOP, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 61, 64, 67}}},
    {SKILL_THUNDER_ROOP, SkillColumn::Accuracy, {{55, 57, 61, 67, 75, 85, 97, 111, 127, 145}}},
    {SKILL_THUNDER_ROOP, SkillColumn::Damage, {{80, 105, 130, 155, 180, 205, 230, 255, 280, 305}}},
    {SKILL_THUNDER_ROOP, SkillColumn::Range, {{20, 25, 30, 35, 40, 45, 50, 55, 60, 65}}},

    {SKILL_NATURE_SPLASH, SkillColumn::UseMana, {{45, 48, 51, 54, 57, 60, 63, 66, 69, 72}}},
    {SKILL_NATURE_SPLASH, SkillColumn::Range, {{95, 100, 105, 110, 115, 120, 125, 130, 135, 140}}},
    {SKILL_NATURE_SPLASH, SkillColumn::Damage, {{70, 90, 110, 130, 150, 170, 190, 210, 230, 250}}},

    {SKILL_CIRCLE_TRAP, SkillColumn::UseMana, {{83, 85, 87, 89, 91, 93, 95, 97, 99, 101}}},
    {SKILL_CIRCLE_TRAP, SkillColumn::Damage, {{115, 135, 155, 175, 195, 215, 235, 255, 275, 295}}},
    {SKILL_CIRCLE_TRAP, SkillColumn::Range, {{95, 100, 105, 110, 115, 120, 125, 130, 135, 140}}},
    {SKILL_CIRCLE_TRAP, SkillColumn::Slow, {{10, 12, 14, 16, 18, 20, 22, 24, 26, 28}}},

    {SKILL_DIVINE_PIERCING, SkillColumn::DamagePercent, {{10, 14, 18, 22, 20, 25, 30, 35, 30, 35}}},
    {SKILL_DIVINE_PIERCING, SkillColumn::AttackNum, {{3, 3, 3, 3, 5, 5, 5, 5, 7, 7}}},
    {SKILL_DIVINE_PIERCING, SkillColumn::UseMana, {{45, 47, 49, 51, 53, 55, 57, 59, 61, 63}}},

    {SKILL_SOUL_BREAKER, SkillColumn::UseMana, {{58, 61, 64, 67, 70, 73, 76, 79, 82, 85}}},
    {SKILL_SOUL_BREAKER, SkillColumn::Damage, {{45, 70, 95, 120, 145, 170, 195, 220, 245, 270}}},
    {SKILL_SOUL_BREAKER, SkillColumn::Accuracy, {{40, 45, 50, 55, 60, 65, 70, 75, 80, 85}}},

    {SKILL_CRESCENT_MOON, SkillColumn::UseMana, {{63, 66, 69, 72, 75, 78, 81, 84, 87, 90}}},
    {SKILL_CRESCENT_MOON, SkillColumn::Damage, {{170, 180, 190, 200, 210, 220, 230, 240, 250, 260}}},
    {SKILL_CRESCENT_MOON, SkillColumn::Range, {{150, 155, 160, 165, 170, 175, 180, 185, 190, 195}}},

    {SKILL_SAINT_BLADE, SkillColumn::UseMana, {{58, 61, 64, 67, 70, 73, 76, 79, 82, 85}}},
    {SKILL_SAINT_BLADE, SkillColumn::Damage, {{50, 85, 120, 155, 190, 225, 260, 295, 330, 365}}},
    {SKILL_SAINT_BLADE, SkillColumn::Undead, {{5, 10, 15, 20, 25, 30, 35, 40, 45, 50}}},

    {SKILL_HOLY_BENEDIC, SkillColumn::UseMana, {{86, 90, 94, 98, 102, 106, 110, 114, 118, 122}}},
    {SKILL_HOLY_BENEDIC, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_HOLY_BENEDIC, SkillColumn::Undead, {{25, 30, 35, 40, 45, 50, 55, 60, 65, 70}}},

    {SKILL_GODLY_SHIELD, SkillColumn::AbsorbPercent, {{2, 4, 6, 8, 10, 12, 14, 16, 18, 20}}},
    {SKILL_GODLY_SHIELD, SkillColumn::Time, {{100, 110, 120, 130, 140, 150, 160, 170, 180, 190}}},
    {SKILL_GODLY_SHIELD, SkillColumn::UseMana, {{47, 50, 53, 56, 59, 62, 65, 68, 71, 74}}},

    {SKILL_GOD_BLESS, SkillColumn::AddDamage, {{6, 9, 12, 15, 18, 21, 24, 27, 30, 33}}},
    {SKILL_GOD_BLESS, SkillColumn::Time, {{120, 130, 140, 150, 160, 170, 180, 190, 200, 210}}},
    {SKILL_GOD_BLESS, SkillColumn::UseMana, {{57, 60, 63, 66, 69, 72, 75, 78, 81, 84}}},

    {SKILL_SWORD_OF_JUSTICE, SkillColumn::DamagePercent, {{100, 110, 120, 130, 140, 150, 160, 170, 180, 190}}},
    {SKILL_SWORD_OF_JUSTICE, SkillColumn::Area, {{130, 135, 140, 145, 150, 155, 160, 165, 170, 175}}},
    {SKILL_SWORD_OF_JUSTICE, SkillColumn::UseMana, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},

    {SKILL_HALL_OF_VALHALLA, SkillColumn::AddEvasion, {{5, 8, 11, 14, 17, 20, 23, 26, 29, 32}}},
    {SKILL_HALL_OF_VALHALLA, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_HALL_OF_VALHALLA, SkillColumn::UseMana, {{36, 39, 42, 45, 48, 52, 56, 60, 65, 70}}},

    {SKILL_X_RAGE, SkillColumn::DamagePercent, {{70, 80, 90, 100, 110, 120, 130, 140, 150, 160}}},
    {SKILL_X_RAGE, SkillColumn::Area, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},
    {SKILL_X_RAGE, SkillColumn::UseMana, {{34, 36, 38, 41, 44, 47, 50, 54, 58, 62}}},

    {SKILL_FROST_JAVELIN, SkillColumn::SpeedSubPercent, {{7, 8, 9, 10, 11, 12, 13, 14, 15, 16}}},
    {SKILL_FROST_JAVELIN, SkillColumn::IceTime, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},
    {SKILL_FROST_JAVELIN, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_FROST_JAVELIN, SkillColumn::UseMana, {{33, 36, 39, 42, 44, 48, 52, 56, 60, 65}}},

    {SKILL_VENGEANCE, SkillColumn::DamagePercent, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},
    {SKILL_VENGEANCE, SkillColumn::Range, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},
    {SKILL_VENGEANCE, SkillColumn::UseMana, {{33, 35, 37, 39, 41, 43, 45, 47, 49, 51}}},
    {SKILL_VENGEANCE, SkillColumn::AddCritical, {{2, 4, 6, 8, 10, 13, 16, 19, 22, 25}}},

    {SKILL_TALARIA, SkillColumn::UseMana, {{55, 57, 59, 62, 65, 68, 72, 76, 80, 84}}},
    {SKILL_TALARIA, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_TALARIA, SkillColumn::Speed, {{1, 1, 1, 2, 2, 2, 3, 3, 3, 4}}},

    {SKILL_GALAXY_COUP, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 61, 64, 67}}},
    {SKILL_GALAXY_COUP, SkillColumn::Damage, {{80, 95, 110, 125, 140, 155, 170, 185, 200, 215}}},
    {SKILL_GALAXY_COUP, SkillColumn::Range, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},
    {SKILL_GALAXY_COUP, SkillColumn::Accuracy, {{30, 45, 60, 75, 90, 105, 120, 135, 150, 165}}},

    {SKILL_SUMMON_ARCUDA, SkillColumn::Hit, {{1000, 1100, 1200, 1300, 1400, 1500, 1600, 1700, 1800, 1900}}},
    {SKILL_SUMMON_ARCUDA, SkillColumn::Defense, {{1300, 1400, 1500, 1600, 1700, 1800, 1900, 2000, 2100, 2200}}},
    {SKILL_SUMMON_ARCUDA, SkillColumn::Life, {{2500, 2700, 2900, 3100, 3300, 3500, 3700, 3900, 4100, 4300}}},
    {SKILL_SUMMON_ARCUDA, SkillColumn::UseMana, {{73, 75, 77, 80, 83, 86, 90, 94, 98, 102}}},

    {SKILL_SNIPPY_FEAR, SkillColumn::UseMana, {{45, 48, 51, 54, 57, 60, 63, 66, 69, 72}}},
    {SKILL_SNIPPY_FEAR, SkillColumn::Damage, {{115, 135, 155, 175, 195, 215, 235, 255, 275, 295}}},
    {SKILL_SNIPPY_FEAR, SkillColumn::Range, {{20, 25, 30, 35, 40, 45, 50, 55, 60, 65}}},
    {SKILL_SNIPPY_FEAR, SkillColumn::Critical, {{5, 8, 11, 14, 17, 20, 23, 26, 29, 32}}},

    {SKILL_GLACIAL_SPIKE, SkillColumn::Area, {{150, 155, 160, 165, 170, 175, 180, 185, 190, 195}}},
    {SKILL_GLACIAL_SPIKE, SkillColumn::UseMana, {{65, 68, 71, 74, 77, 80, 83, 86, 89, 92}}},

    {SKILL_REGENERATION_FIELD, SkillColumn::Time, {{35, 40, 45, 50, 55, 60, 65, 70, 75, 80}}},
    {SKILL_REGENERATION_FIELD, SkillColumn::Area, {{250, 260, 270, 280, 290, 300, 310, 320, 330, 340}}},
    {SKILL_REGENERATION_FIELD, SkillColumn::UseMana, {{100, 104, 108, 112, 116, 120, 124, 128, 132, 136}}},

    {SKILL_CHAIN_LIGHTNING, SkillColumn::Num, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},
    {SKILL_CHAIN_LIGHTNING, SkillColumn::Range, {{140, 145, 150, 155, 160, 165, 170, 175, 180, 185}}},
    {SKILL_CHAIN_LIGHTNING, SkillColumn::UseMana, {{76, 79, 82, 85, 88, 91, 94, 97, 100, 103}}},

    {SKILL_SUMMON_MUSPELL, SkillColumn::AttackDelay, {{7, 7, 7, 6, 6, 6, 5, 5, 5, 4}}},
    {SKILL_SUMMON_MUSPELL, SkillColumn::UndeadAbsorbPercent, {{10, 14, 18, 22, 26, 30, 34, 38, 42, 46}}},
    {SKILL_SUMMON_MUSPELL, SkillColumn::BlockPercent, {{5, 6, 7, 8, 9, 10, 11, 12, 13, 14}}},
    {SKILL_SUMMON_MUSPELL, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_SUMMON_MUSPELL, SkillColumn::UseMana, {{110, 114, 118, 122, 126, 130, 134, 138, 140, 146}}},

    {SKILL_SPIRIT_IMPACT, SkillColumn::UseMana, {{120, 125, 130, 135, 140, 145, 150, 155, 160, 165}}},
    {SKILL_SPIRIT_IMPACT, SkillColumn::Range, {{170, 175, 180, 185, 190, 195, 200, 205, 210, 215}}},

    {SKILL_PIERCING_ICE, SkillColumn::UseMana, {{135, 139, 143, 147, 151, 155, 159, 163, 167, 171}}},
    {SKILL_PIERCING_ICE, SkillColumn::Percent, {{200, 270, 340, 410, 480, 550, 620, 690, 760, 830}}},

    {SKILL_SUMMON_RAMIEL, SkillColumn::UseMana, {{152, 156, 160, 164, 168, 172, 176, 180, 184, 188}}},
    {SKILL_SUMMON_RAMIEL, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_SUMMON_RAMIEL, SkillColumn::Delay, {{7, 7, 7, 6, 6, 6, 5, 5, 5, 4}}},
    {SKILL_SUMMON_RAMIEL, SkillColumn::Block, {{5, 6, 7, 8, 9, 10, 11, 12, 13, 14}}},

    {SKILL_BLESSING_KRISHNA, SkillColumn::UseMana, {{166, 170, 174, 178, 182, 186, 190, 194, 198, 202}}},
    {SKILL_BLESSING_KRISHNA, SkillColumn::Time, {{240, 280, 320, 360, 400, 440, 480, 520, 560, 600}}},
    {SKILL_BLESSING_KRISHNA, SkillColumn::Defense, {{10, 15, 20, 25, 30, 35, 40, 45, 50, 55}}},
    {SKILL_BLESSING_KRISHNA, SkillColumn::Absorb, {{2, 2, 2, 5, 5, 5, 8, 8, 8, 10}}},

    {SKILL_FIRE_ELEMENTAL, SkillColumn::Hit, {{500, 550, 600, 650, 700, 750, 800, 850, 900, 950}}},
    {SKILL_FIRE_ELEMENTAL, SkillColumn::Life, {{2000, 2200, 2400, 2600, 2800, 3000, 3200, 3400, 3600, 3800}}},
    {SKILL_FIRE_ELEMENTAL, SkillColumn::UseMana, {{52, 56, 60, 64, 68, 72, 76, 80, 84, 88}}},

    {SKILL_FLAME_WAVE, SkillColumn::Area, {{110, 120, 130, 140, 150, 160, 170, 180, 190, 200}}},
    {SKILL_FLAME_WAVE, SkillColumn::UseMana, {{75, 79, 83, 87, 91, 95, 99, 103, 107, 111}}},

    {SKILL_DISTORTION, SkillColumn::SpeedSubPercent, {{4, 6, 8, 10, 12, 14, 16, 18, 20, 22}}},
    {SKILL_DISTORTION, SkillColumn::DamageSubPercent, {{5, 6, 7, 8, 9, 10, 11, 12, 13, 14}}},
    {SKILL_DISTORTION, SkillColumn::Area, {{120, 125, 130, 135, 140, 145, 150, 155, 160, 165}}},
    {SKILL_DISTORTION, SkillColumn::Time, {{4, 6, 8, 10, 12, 14, 16, 18, 20, 22}}},
    {SKILL_DISTORTION, SkillColumn::UseMana, {{105, 110, 115, 120, 125, 130, 135, 140, 145, 150}}},

    {SKILL_M_METEO, SkillColumn::Area, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},
    {SKILL_M_METEO, SkillColumn::UseMana, {{100, 104, 108, 112, 116, 120, 124, 128, 132, 136}}},

    {SKILL_STINGER, SkillColumn::UseMana, {{8, 10, 12, 15, 18, 21, 25, 29, 33, 38}}},

    {SKILL_RUNNING_HIT, SkillColumn::UseMana, {{14, 16, 18, 20, 23, 26, 29, 32, 35, 39}}},

    {SKILL_WISP, SkillColumn::UseMana, {{18, 20, 22, 24, 26, 29, 33, 37, 41, 45}}},

    {SKILL_VENOM_TALON, SkillColumn::UseMana, {{22, 25, 28, 31, 34, 38, 42, 46, 50, 54}}},

    {SKILL_ALAS, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 43, 47, 51, 56}}},

    {SKILL_SOUL_SHOCK, SkillColumn::UseMana, {{26, 28, 30, 33, 36, 39, 42, 45, 49, 53}}},

    {SKILL_SORE_SWORD, SkillColumn::UseMana, {{28, 31, 34, 37, 40, 43, 46, 49, 52, 55}}},

    {SKILL_BEAT_UP, SkillColumn::UseMana, {{32, 34, 36, 38, 41, 44, 47, 50, 53, 56}}},

    {SKILL_INPES, SkillColumn::UseMana, {{32, 35, 38, 41, 44, 48, 52, 56, 60, 64}}},

    {SKILL_BLIND, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 62, 66, 70}}},

    {SKILL_FROST_WIND, SkillColumn::UseMana, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},

    {SKILL_POLLUTION, SkillColumn::UseMana, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},

    {SKILL_PASTING_SHADOW, SkillColumn::UseMana, {{52, 55, 58, 61, 64, 67, 70, 73, 76, 79}}},

    {SKILL_RUNNING_HIT, SkillColumn::Damage, {{12, 15, 18, 21, 24, 27, 30, 33, 36, 39}}},

    {SKILL_DAGGER_MASTERY, SkillColumn::Damage, {{5, 7, 9, 11, 14, 17, 20, 23, 27, 31}}},

    {SKILL_WISP, SkillColumn::Damage, {{6, 9, 12, 15, 18, 20, 22, 24, 26, 28}}},
    {SKILL_WISP, SkillColumn::Range, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},
    {SKILL_WISP, SkillColumn::Time, {{15, 15, 15, 15, 15, 15, 15, 15, 15, 15}}},

    {SKILL_VENOM_TALON, SkillColumn::Damage, {{10, 14, 18, 22, 25, 28, 31, 34, 37, 40}}},

    {SKILL_ALAS, SkillColumn::Evasion, {{2, 3, 4, 5, 6, 8, 10, 12, 14, 16}}},
    {SKILL_ALAS, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},

    {SKILL_SOUL_SHOCK, SkillColumn::Range, {{40, 48, 56, 64, 72, 80, 88, 96, 104, 112}}},
    {SKILL_SOUL_SHOCK, SkillColumn::Time, {{4, 6, 8, 10, 12, 14, 16, 18, 20, 22}}},

    {SKILL_ATTACK_MASTERY, SkillColumn::Accuracy, {{8, 14, 20, 26, 32, 38, 44, 50, 56, 62}}},
    {SKILL_ATTACK_MASTERY, SkillColumn::Evasion, {{2, 3, 4, 5, 6, 8, 10, 12, 14, 16}}},

    {SKILL_SORE_SWORD, SkillColumn::Damage, {{47, 52, 57, 62, 67, 72, 77, 82, 87, 92}}},

    {SKILL_BEAT_UP, SkillColumn::Damage, {{55, 60, 65, 70, 75, 80, 85, 90, 95, 100}}},

    {SKILL_INPES, SkillColumn::Speed, {{2, 4, 6, 8, 10, 11, 12, 13, 14, 15}}},
    {SKILL_INPES, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},

    {SKILL_BLIND, SkillColumn::Damage, {{10, 20, 30, 40, 50, 60, 70, 80, 90, 100}}},
    {SKILL_BLIND, SkillColumn::Sight, {{-40, -46, -52, -58, -64, -70, -75, -80, -85, -90}}},
    {SKILL_BLIND, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},

    {SKILL_FROST_WIND, SkillColumn::Damage, {{10, 23, 36, 49, 62, 75, 88, 101, 114, 127}}},

    {SKILL_FATAL_MASTERY, SkillColumn::Critical, {{8, 11, 14, 17, 20, 23, 26, 29, 32, 35}}},

    {SKILL_POLLUTION, SkillColumn::Hits, {{3, 3, 3, 4, 4, 4, 5, 5, 5, 5}}},
    {SKILL_POLLUTION, SkillColumn::Time, {{5, 5, 5, 5, 6, 6, 6, 6, 7, 7}}},
    {SKILL_POLLUTION, SkillColumn::Range, {{90, 94, 98, 102, 106, 110, 114, 118, 122, 126}}},

    {SKILL_PASTING_SHADOW, SkillColumn::Damage, {{15, 30, 45, 60, 75, 90, 105, 120, 135, 150}}},

    {SKILL_SHADOW_BOMB, SkillColumn::UseMana, {{55, 58, 61, 64, 67, 70, 73, 76, 79, 82}}},
    {SKILL_SHADOW_BOMB, SkillColumn::Range, {{80, 90, 100, 110, 120, 130, 140, 150, 160, 170}}},
    {SKILL_SHADOW_BOMB, SkillColumn::MaxHits, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},

    {SKILL_RISING_SLASH, SkillColumn::UseMana, {{60, 63, 66, 69, 72, 75, 78, 81, 84, 87}}},
    {SKILL_RISING_SLASH, SkillColumn::Damage, {{120, 160, 200, 240, 280, 320, 360, 400, 440, 480}}},

    {SKILL_VIOLENT_STAB, SkillColumn::UseMana, {{60, 63, 66, 69, 72, 75, 78, 81, 84, 87}}},
    {SKILL_VIOLENT_STAB, SkillColumn::Damage, {{40, 80, 120, 160, 200, 240, 280, 320, 360, 400}}},

    {SKILL_STORM, SkillColumn::UseMana, {{83, 85, 87, 89, 91, 93, 95, 97, 99, 101}}},
    {SKILL_STORM, SkillColumn::Damage, {{100, 130, 160, 190, 220, 260, 300, 340, 380, 420}}},

    {SKILL_DARK_BOLT, SkillColumn::UseMana, {{14, 16, 18, 20, 22, 24, 26, 28, 30, 32}}},

    {SKILL_DARK_WAVE, SkillColumn::UseMana, {{22, 24, 26, 28, 31, 34, 38, 42, 46, 50}}},

    {SKILL_CURSE_LAZY, SkillColumn::UseMana, {{25, 28, 32, 36, 40, 45, 50, 55, 60, 65}}},

    {SKILL_SPIRITUAL_FLARE, SkillColumn::UseMana, {{25, 27, 29, 32, 35, 38, 42, 46, 50, 55}}},

    {SKILL_SOUL_MANACLE, SkillColumn::UseMana, {{24, 27, 30, 33, 36, 40, 44, 48, 52, 57}}},

    {SKILL_CHASING_HUNT, SkillColumn::UseMana, {{24, 26, 29, 32, 36, 40, 44, 49, 54, 59}}},

    {SKILL_ADVENT_MIGAL, SkillColumn::UseMana, {{30, 32, 34, 37, 40, 44, 48, 53, 58, 64}}},

    {SKILL_RAIN_MAKER, SkillColumn::UseMana, {{60, 63, 66, 69, 73, 77, 81, 86, 91, 97}}},

    {SKILL_LAND_OF_GHOST, SkillColumn::UseMana, {{30, 33, 36, 39, 43, 47, 51, 56, 61, 67}}},

    {SKILL_HAUNT, SkillColumn::UseMana, {{65, 68, 71, 74, 77, 80, 83, 86, 89, 92}}},

    {SKILL_SCRATCH, SkillColumn::UseMana, {{75, 79, 83, 87, 91, 95, 99, 103, 107, 111}}},

    {SKILL_RECALL_BLOODYKNIGHT, SkillColumn::UseMana, {{76, 79, 82, 85, 88, 91, 94, 97, 100, 103}}},

    {SKILL_JUDGEMENT, SkillColumn::UseMana, {{100, 104, 108, 112, 116, 120, 124, 128, 132, 136}}},

    {SKILL_ADVENT_MIDRANDA, SkillColumn::UseMana, {{100, 104, 108, 112, 116, 120, 124, 128, 132, 136}}},

    {SKILL_MOURNING_OF_PRAY, SkillColumn::UseMana, {{110, 114, 118, 122, 126, 130, 134, 138, 142, 146}}},

    {SKILL_DARK_BOLT, SkillColumn::Range, {{180, 180, 180, 180, 180, 180, 180, 180, 180, 180}}},

    {SKILL_DARK_WAVE, SkillColumn::Range, {{163, 166, 169, 172, 175, 178, 181, 184, 187, 190}}},
    {SKILL_DARK_WAVE, SkillColumn::Area, {{70, 72, 74, 76, 78, 80, 82, 84, 86, 88}}},

    {SKILL_CURSE_LAZY, SkillColumn::Speed, {{2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}},
    {SKILL_CURSE_LAZY, SkillColumn::Area, {{80, 85, 90, 95, 100, 105, 110, 115, 120, 125}}},
    {SKILL_CURSE_LAZY, SkillColumn::Time, {{3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}},

    {SKILL_INNER_PEACE, SkillColumn::Mana, {{4, 7, 10, 13, 16, 19, 22, 25, 28, 31}}},

    {SKILL_SPIRITUAL_FLARE, SkillColumn::Range, {{185, 190, 195, 200, 205, 210, 215, 220, 225, 230}}},
    {SKILL_SPIRITUAL_FLARE, SkillColumn::Area, {{65, 67, 69, 71, 73, 75, 77, 79, 81, 83}}},

    {SKILL_SOUL_MANACLE, SkillColumn::Time, {{1, 1, 2, 2, 3, 3, 4, 4, 5, 5}}},

    {SKILL_CHASING_HUNT, SkillColumn::Range, {{150, 155, 160, 165, 170, 175, 180, 185, 190, 195}}},
    {SKILL_CHASING_HUNT, SkillColumn::Time, {{8, 11, 14, 17, 20, 23, 26, 29, 32, 35}}},

    {SKILL_ADVENT_MIGAL, SkillColumn::Damage, {{30, 33, 36, 39, 42, 45, 48, 51, 54, 57}}},
    {SKILL_ADVENT_MIGAL, SkillColumn::Time, {{60, 80, 100, 120, 140, 160, 180, 200, 220, 240}}},

    {SKILL_RAIN_MAKER, SkillColumn::Absorb, {{4, 5, 6, 7, 8, 9, 10, 11, 12, 13}}},
    {SKILL_RAIN_MAKER, SkillColumn::ManaLoss, {{2, 4, 6, 8, 10, 12, 14, 16, 18, 20}}},
    {SKILL_RAIN_MAKER, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},

    {SKILL_LAND_OF_GHOST, SkillColumn::Area, {{100, 105, 110, 115, 120, 125, 130, 135, 140, 145}}},

    {SKILL_HAUNT, SkillColumn::LifeAbsorb, {{10, 13, 16, 19, 22, 25, 28, 31, 34, 37}}},

    {SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Hit, {{500, 550, 600, 650, 700, 750, 800, 850, 900, 950}}},
    {SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Defense, {{1300, 1400, 1500, 1600, 1700, 1800, 1900, 2000, 2100, 2200}}},
    {SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Life, {{2500, 2800, 3100, 3400, 3700, 4000, 4300, 4600, 4900, 5200}}},

    {SKILL_JUDGEMENT, SkillColumn::Range, {{185, 190, 195, 200, 205, 210, 215, 220, 225, 230}}},

    {SKILL_ADVENT_MIDRANDA, SkillColumn::Speed, {{2, 5, 8, 11, 14, 17, 20, 23, 26, 29}}},
    {SKILL_ADVENT_MIDRANDA, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},

    {SKILL_MOURNING_OF_PRAY, SkillColumn::Area, {{110, 120, 130, 140, 150, 160, 170, 180, 190, 200}}},

    {SKILL_CREED, SkillColumn::UseMana, {{105, 110, 115, 120, 125, 130, 135, 140, 145, 150}}},
    {SKILL_CREED, SkillColumn::Time, {{90, 110, 130, 150, 170, 190, 210, 230, 250, 270}}},
    {SKILL_CREED, SkillColumn::Mana, {{10, 12, 14, 16, 18, 20, 22, 24, 26, 28}}},
    {SKILL_CREED, SkillColumn::Stamina, {{10, 12, 14, 16, 18, 20, 22, 24, 26, 28}}},

    {SKILL_PRESS_OF_DEITY, SkillColumn::UseMana, {{120, 125, 130, 135, 140, 145, 150, 155, 160, 165}}},
    {SKILL_PRESS_OF_DEITY, SkillColumn::Range, {{170, 175, 180, 185, 190, 195, 200, 205, 210, 215}}},

    {SKILL_GHOSTLY_NAIL, SkillColumn::UseMana, {{152, 156, 160, 164, 168, 172, 176, 180, 184, 188}}},

    {SKILL_HIGH_REGENERATION, SkillColumn::Life, {{5, 8, 11, 14, 17, 20, 23, 26, 29, 32}}},

    {SKILL_LOW_KICK, SkillColumn::UseMana, {{9, 12, 15, 18, 21, 24, 27, 30, 33, 36}}},

    {SKILL_STRENGTH_MASTERY, SkillColumn::Damage, {{10, 14, 18, 22, 26, 30, 34, 38, 42, 46}}},

    {SKILL_DOUBLE_BACKSPIN_BLOW, SkillColumn::UseMana, {{12, 14, 16, 18, 20, 23, 26, 29, 32, 35}}},
    {SKILL_DOUBLE_BACKSPIN_BLOW, SkillColumn::Damage, {{13, 16, 19, 22, 25, 28, 31, 34, 37, 40}}},

    {SKILL_HYPER_PUNCH, SkillColumn::UseMana, {{18, 20, 22, 24, 26, 29, 32, 35, 38, 41}}},
    {SKILL_HYPER_PUNCH, SkillColumn::Damage, {{30, 42, 54, 66, 78, 90, 102, 114, 126, 138}}},
    {SKILL_HYPER_PUNCH, SkillColumn::Accuracy, {{8, 16, 24, 32, 40, 48, 56, 64, 72, 80}}},

    {SKILL_RAGE, SkillColumn::UseMana, {{20, 22, 24, 26, 28, 31, 34, 37, 40, 43}}},
    {SKILL_RAGE, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_RAGE, SkillColumn::Speed, {{2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}},

    {SKILL_TWISTER_KICK, SkillColumn::UseMana, {{24, 26, 28, 30, 32, 35, 38, 41, 44, 47}}},
    {SKILL_TWISTER_KICK, SkillColumn::Damage, {{13, 18, 23, 28, 33, 38, 43, 48, 53, 58}}},
    {SKILL_TWISTER_KICK, SkillColumn::Critical, {{5, 7, 9, 11, 13, 16, 19, 22, 25, 28}}},

    {SKILL_ELBOW_RUSH, SkillColumn::UseMana, {{26, 28, 30, 32, 34, 37, 40, 43, 46, 49}}},
    {SKILL_ELBOW_RUSH, SkillColumn::Damage, {{5, 13, 21, 29, 37, 45, 53, 61, 69, 77}}},

    {SKILL_STAMINA_MASTERY, SkillColumn::Stamina, {{3, 6, 9, 12, 15, 18, 21, 24, 27, 30}}},
    {SKILL_STAMINA_MASTERY, SkillColumn::Accuracy, {{6, 10, 14, 18, 22, 26, 30, 34, 38, 42}}},

    {SKILL_DEEP_BREATH, SkillColumn::UseMana, {{28, 31, 34, 37, 40, 43, 46, 49, 52, 55}}},
    {SKILL_DEEP_BREATH, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_DEEP_BREATH, SkillColumn::Life, {{10, 20, 30, 40, 50, 65, 80, 95, 110, 125}}},

    {SKILL_TIGER_CANNON, SkillColumn::UseMana, {{32, 34, 36, 38, 41, 44, 47, 50, 53, 56}}},
    {SKILL_TIGER_CANNON, SkillColumn::Damage, {{35, 43, 51, 59, 67, 75, 83, 91, 99, 107}}},

    {SKILL_WAR_CRY, SkillColumn::UseMana, {{32, 35, 38, 41, 44, 48, 52, 56, 60, 64}}},
    {SKILL_WAR_CRY, SkillColumn::Time, {{15, 15, 15, 15, 15, 15, 15, 15, 15, 15}}},
    {SKILL_WAR_CRY, SkillColumn::Range, {{60, 63, 66, 69, 72, 75, 78, 81, 84, 87}}},
    {SKILL_WAR_CRY, SkillColumn::Damage, {{7, 10, 13, 16, 19, 22, 25, 28, 31, 34}}},
    {SKILL_WAR_CRY, SkillColumn::Critical, {{-3, -4, -5, -6, -7, -8, -9, -10, -11, -12}}},

    {SKILL_LEAP_SMASH, SkillColumn::UseMana, {{40, 43, 46, 49, 52, 55, 58, 62, 66, 70}}},
    {SKILL_LEAP_SMASH, SkillColumn::Damage, {{50, 55, 60, 65, 70, 75, 80, 85, 90, 95}}},

    {SKILL_BARRAGE, SkillColumn::UseMana, {{50, 53, 56, 59, 62, 65, 68, 71, 74, 77}}},
    {SKILL_BARRAGE, SkillColumn::Damage, {{7, 13, 19, 25, 31, 37, 43, 49, 55, 61}}},

    {SKILL_NERVES_OF_STEEL, SkillColumn::UseMana, {{50, 54, 58, 62, 66, 70, 74, 78, 82, 86}}},
    {SKILL_NERVES_OF_STEEL, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
    {SKILL_NERVES_OF_STEEL, SkillColumn::Defense, {{5, 11, 17, 23, 29, 35, 41, 47, 53, 59}}},
    {SKILL_NERVES_OF_STEEL, SkillColumn::Absorb, {{5, 7, 9, 11, 13, 15, 17, 19, 21, 23}}},

    {SKILL_SHOULDER_CHARGE, SkillColumn::UseMana, {{60, 65, 70, 75, 80, 85, 90, 95, 100, 105}}},
    {SKILL_SHOULDER_CHARGE, SkillColumn::Damage, {{15, 24, 33, 42, 51, 60, 69, 78, 87, 96}}},
    {SKILL_SHOULDER_CHARGE, SkillColumn::Critical, {{12, 14, 16, 18, 20, 22, 24, 26, 28, 30}}},

    {SKILL_TYPHOON_KICK, SkillColumn::UseMana, {{52, 55, 58, 61, 64, 67, 70, 73, 76, 79}}},
    {SKILL_TYPHOON_KICK, SkillColumn::Damage, {{15, 28, 41, 54, 67, 80, 93, 106, 119, 132}}},
    {SKILL_TYPHOON_KICK, SkillColumn::Accuracy, {{5, 8, 11, 14, 17, 20, 23, 26, 29, 32}}},

    {SKILL_DEFENSE_MASTERY, SkillColumn::Defense, {{20, 25, 30, 35, 40, 45, 50, 55, 60, 65}}},

    {SKILL_HUNTING_HAWK, SkillColumn::UseMana, {{70, 75, 80, 85, 90, 95, 100, 105, 110, 115}}},
    {SKILL_HUNTING_HAWK, SkillColumn::Damage, {{65, 90, 115, 140, 165, 190, 215, 240, 265, 290}}},

    {SKILL_LINE_BREAK, SkillColumn::UseMana, {{80, 85, 90, 95, 100, 105, 110, 115, 120, 125}}},
    {SKILL_LINE_BREAK, SkillColumn::Rate, {{35, 55, 75, 95, 115, 135, 155, 175, 195, 215}}},
    {SKILL_LINE_BREAK, SkillColumn::MaxHits, {{5, 5, 6, 6, 7, 7, 8, 8, 9, 9}}},
    {SKILL_LINE_BREAK, SkillColumn::Range, {{100, 110, 120, 130, 140, 150, 160, 170, 180, 190}}},

    {SKILL_HARD_TRAINING, SkillColumn::UseMana, {{85, 90, 95, 100, 105, 110, 115, 120, 125, 130}}},
    {SKILL_HARD_TRAINING, SkillColumn::Strength, {{3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}},
    {SKILL_HARD_TRAINING, SkillColumn::Agility, {{3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}},
    {SKILL_HARD_TRAINING, SkillColumn::Spirit, {{3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}},
    {SKILL_HARD_TRAINING, SkillColumn::Range, {{200, 220, 240, 260, 280, 300, 320, 340, 360, 380}}},
    {SKILL_HARD_TRAINING, SkillColumn::Time, {{120, 140, 160, 180, 200, 220, 240, 260, 280, 300}}},
};

inline constexpr SkillRow<SkillLevelPairs> SkillPairRows[] = {
    {SKILL_MECHANIC_BOMB, SkillColumn::Damage,
        {{{5, 29}, {6, 33}, {7, 37}, {8, 42}, {9, 47}, {10, 53}, {11, 60}, {12, 68}, {13, 77}, {14, 87}}}},

    {SKILL_PHYSICAL_ABSORB, SkillColumn::Absorb,
        {{{3, 4}, {3, 5}, {4, 6}, {4, 7}, {5, 8}, {5, 9}, {6, 10}, {6, 11}, {7, 12}, {7, 13}}}},

    {SKILL_SPARK, SkillColumn::Damage,
        {{{30, 82}, {33, 89}, {36, 96}, {38, 103}, {40, 110}, {42, 117}, {44, 123}, {46, 129}, {48, 135}, {50, 141}}}},

    {SKILL_PIKE_WIND, SkillColumn::Damage,
        {{{3, 20}, {5, 27}, {7, 34}, {9, 41}, {11, 48}, {13, 52}, {15, 59}, {17, 66}, {19, 73}, {21, 80}}}},

    {SKILL_GROUND_PIKE, SkillColumn::Damage,
        {{{10, 40}, {13, 45}, {16, 50}, {19, 55}, {22, 60}, {25, 65}, {28, 70}, {31, 75}, {34, 80}, {37, 85}}}},

    {SKILL_VENOM_SPEAR, SkillColumn::Damage,
        {{{17, 20}, {19, 22}, {21, 24}, {23, 26}, {25, 28}, {27, 30}, {29, 32}, {31, 34}, {33, 36}, {35, 38}}}},

    {SKILL_FALCON, SkillColumn::Damage,
        {{{10, 36}, {12, 40}, {14, 44}, {16, 48}, {18, 52}, {20, 56}, {22, 60}, {24, 64}, {26, 68}, {28, 72}}}},

    {SKILL_ELEMENTAL_SHOT, SkillColumn::Fire,
        {{{12, 22}, {17, 27}, {22, 32}, {27, 37}, {32, 42}, {37, 47}, {42, 52}, {47, 57}, {52, 62}, {57, 67}}}},
    {SKILL_ELEMENTAL_SHOT, SkillColumn::Lightning,
        {{{5, 17}, {9, 22}, {13, 27}, {17, 32}, {21, 37}, {25, 42}, {29, 47}, {33, 52}, {37, 57}, {41, 62}}}},

    {SKILL_BOMB_SHOT, SkillColumn::AddDamage,
        {{{15, 27}, {18, 31}, {21, 35}, {24, 39}, {27, 43}, {30, 47}, {33, 51}, {36, 55}, {39, 59}, {42, 63}}}},

    {SKILL_SWORD_BLAST, SkillColumn::Damage,
        {{{12, 16}, {15, 20}, {18, 24}, {21, 28}, {24, 32}, {27, 36}, {30, 40}, {33, 44}, {36, 48}, {39, 52}}}},

    {SKILL_SHIELD_STRIKE, SkillColumn::Damage,
        {{{4, 20}, {5, 25}, {6, 30}, {8, 35}, {10, 40}, {12, 45}, {14, 50}, {16, 55}, {18, 60}, {20, 65}}}},

    {SKILL_VIGOR_SPEAR, SkillColumn::Damage,
        {{{4, 10}, {6, 15}, {8, 20}, {10, 25}, {11, 30}, {12, 35}, {13, 40}, {14, 45}, {15, 50}, {16, 55}}}},

    {SKILL_FIRE_JAVELIN, SkillColumn::Damage,
        {{{20, 30}, {25, 35}, {30, 40}, {35, 45}, {40, 50}, {45, 55}, {50, 60}, {55, 65}, {60, 70}, {65, 75}}}},

    {SKILL_LIGHTNING_JAVELIN, SkillColumn::Damage,
        {{{20, 40}, {23, 46}, {26, 52}, {29, 58}, {32, 64}, {35, 70}, {38, 76}, {41, 82}, {44, 88}, {47, 96}}}},

    {SKILL_HEALING, SkillColumn::Heal, {{
        {64, 86}, {72, 98}, {80, 110}, {88, 122}, {96, 134},
        {104, 146}, {112, 158}, {120, 170}, {128, 182}, {136, 194},
    }}},

    {SKILL_HOLY_BOLT, SkillColumn::Damage,
        {{{10, 22}, {13, 25}, {16, 28}, {19, 31}, {22, 34}, {25, 37}, {28, 41}, {31, 45}, {34, 49}, {37, 53}}}},

    {SKILL_MULTISPARK, SkillColumn::Damage,
        {{{5, 10}, {6, 12}, {7, 14}, {8, 16}, {9, 18}, {10, 20}, {11, 21}, {12, 22}, {13, 23}, {14, 34}}}},

    {SKILL_DIVINE_LIGHTNING, SkillColumn::Damage,
        {{{20, 40}, {23, 44}, {26, 48}, {29, 52}, {32, 56}, {35, 60}, {38, 64}, {41, 68}, {44, 72}, {47, 76}}}},

    {SKILL_GRAND_HEALING, SkillColumn::Heal, {{
        {40, 50}, {50, 60}, {60, 70}, {70, 80}, {80, 90},
        {90, 100}, {100, 110}, {110, 120}, {120, 130}, {130, 140},
    }}},

    {SKILL_VIGOR_BALL, SkillColumn::Damage,
        {{{46, 71}, {50, 75}, {54, 79}, {58, 83}, {62, 87}, {66, 91}, {70, 95}, {74, 99}, {78, 103}, {82, 107}}}},

    {SKILL_FIRE_BOLT, SkillColumn::Damage,
        {{{10, 20}, {13, 24}, {16, 28}, {19, 32}, {21, 36}, {24, 40}, {27, 44}, {30, 48}, {33, 52}, {36, 56}}}},

    {SKILL_FIRE_BALL, SkillColumn::Damage,
        {{{26, 50}, {30, 57}, {34, 64}, {38, 71}, {42, 78}, {46, 85}, {50, 92}, {54, 99}, {58, 106}, {62, 113}}}},

    {SKILL_WATORNADO, SkillColumn::Damage,
        {{{30, 56}, {34, 63}, {38, 70}, {42, 77}, {46, 84}, {50, 91}, {54, 98}, {58, 105}, {62, 112}, {66, 119}}}},

    {SKILL_ENCHANT_WEAPON, SkillColumn::DamageIce,
        {{{3, 8}, {6, 12}, {9, 16}, {12, 20}, {15, 24}, {18, 28}, {21, 32}, {24, 36}, {27, 40}, {30, 44}}}},
    {SKILL_ENCHANT_WEAPON, SkillColumn::DamageFire,
        {{{4, 10}, {8, 16}, {12, 22}, {16, 28}, {20, 34}, {24, 40}, {28, 46}, {32, 52}, {36, 58}, {40, 64}}}},
    {SKILL_ENCHANT_WEAPON, SkillColumn::DamageLightning,
        {{{4, 8}, {6, 13}, {8, 18}, {10, 23}, {12, 28}, {14, 33}, {16, 38}, {18, 43}, {20, 48}, {22, 53}}}},

    {SKILL_DEAD_RAY, SkillColumn::Damage, {{
        {65, 89}, {70, 95}, {75, 101}, {80, 107}, {85, 113},
        {90, 119}, {95, 125}, {100, 131}, {105, 137}, {110, 143},
    }}},

    {SKILL_DIASTROPHISM, SkillColumn::Damage,
        {{{20, 56}, {27, 64}, {34, 72}, {41, 80}, {48, 88}, {55, 96}, {62, 104}, {69, 112}, {76, 120}, {83, 128}}}},

    {SKILL_PRIMA_IGNIS, SkillColumn::Damage, {{
        {400, 500}, {450, 550}, {500, 600}, {550, 650}, {600, 700},
        {650, 750}, {700, 800}, {750, 850}, {800, 900}, {850, 950},
    }}},

    {SKILL_DANCING_SWORD, SkillColumn::IceDamage,
        {{{20, 26}, {22, 29}, {24, 32}, {26, 35}, {28, 38}, {30, 41}, {32, 44}, {34, 47}, {36, 50}, {38, 53}}}},
    {SKILL_DANCING_SWORD, SkillColumn::FireDamage,
        {{{20, 26}, {23, 30}, {26, 34}, {29, 38}, {32, 42}, {35, 46}, {38, 50}, {41, 54}, {44, 58}, {47, 62}}}},

    {SKILL_IMPULSION, SkillColumn::LightningDamage, {{
        {140, 180}, {150, 190}, {160, 200}, {170, 210}, {180, 220},
        {190, 230}, {200, 240}, {210, 250}, {220, 260}, {230, 270},
    }}},

    {SKILL_MAGNETIC_SPHERE, SkillColumn::AddDamage,
        {{{30, 40}, {40, 50}, {50, 60}, {60, 70}, {70, 80}, {80, 90}, {90, 100}, {100, 110}, {110, 120}, {120, 130}}}},

    {SKILL_METAL_GOLEM, SkillColumn::Damage, {{
        {95, 115}, {100, 120}, {105, 125}, {110, 130}, {115, 135},
        {120, 140}, {125, 145}, {130, 150}, {135, 155}, {140, 160},
    }}},

    {SKILL_LAND_MINING, SkillColumn::Damage, {{
        {300, 350}, {320, 380}, {340, 410}, {360, 440}, {380, 470},
        {400, 500}, {420, 530}, {440, 560}, {460, 590}, {480, 620},
    }}},

    {SKILL_CYCLONE_STRIKE, SkillColumn::AreaDamage, {{
        {120, 150}, {135, 165}, {150, 180}, {165, 195}, {180, 210},
        {195, 225}, {210, 240}, {225, 255}, {240, 270}, {255, 285},
    }}},

    {SKILL_MORTAL_BLOW, SkillColumn::AreaDamage, {{
        {150, 200}, {170, 230}, {190, 260}, {210, 290}, {230, 320},
        {250, 350}, {270, 380}, {290, 410}, {310, 440}, {330, 470},
    }}},

    {SKILL_FINAL_SPEAR, SkillColumn::Damage, {{
        {250, 300}, {270, 350}, {290, 400}, {310, 450}, {330, 500},
        {350, 550}, {370, 600}, {390, 650}, {410, 700}, {430, 750},
    }}},

    {SKILL_RECALL_WOLVERIN, SkillColumn::Damage,
        {{{50, 75}, {55, 80}, {60, 85}, {65, 90}, {70, 95}, {75, 100}, {80, 105}, {85, 110}, {90, 115}, {95, 120}}}},

    {SKILL_FROST_JAVELIN, SkillColumn::IceAddDamage,
        {{{40, 50}, {42, 54}, {44, 58}, {46, 62}, {48, 66}, {50, 70}, {52, 74}, {54, 78}, {56, 82}, {58, 86}}}},

    {SKILL_SUMMON_ARCUDA, SkillColumn::Damage, {{
        {120, 140}, {130, 150}, {140, 160}, {150, 170}, {160, 180},
        {170, 190}, {180, 200}, {190, 210}, {200, 220}, {210, 230},
    }}},

    {SKILL_GLACIAL_SPIKE, SkillColumn::Damage, {{
        {80, 100}, {90, 110}, {100, 120}, {110, 130}, {120, 140},
        {130, 150}, {140, 160}, {150, 170}, {160, 180}, {170, 190},
    }}},

    {SKILL_CHAIN_LIGHTNING, SkillColumn::Damage, {{
        {100, 130}, {108, 138}, {116, 146}, {124, 154}, {132, 162},
        {140, 170}, {148, 178}, {156, 186}, {164, 194}, {172, 202},
    }}},

    {SKILL_SUMMON_MUSPELL, SkillColumn::Damage, {{
        {70, 95}, {76, 100}, {82, 105}, {88, 110}, {94, 115},
        {100, 120}, {106, 125}, {112, 130}, {118, 135}, {124, 140},
    }}},

    {SKILL_PIERCING_ICE, SkillColumn::Damage, {{
        {420, 530}, {470, 580}, {520, 630}, {570, 680}, {620, 730},
        {670, 780}, {720, 830}, {770, 880}, {820, 930}, {870, 980},
    }}},

    {SKILL_SUMMON_RAMIEL, SkillColumn::Damage, {{
        {170, 210}, {190, 230}, {210, 250}, {230, 270}, {250, 290},
        {270, 310}, {290, 330}, {310, 350}, {330, 370}, {350, 390},
    }}},

    {SKILL_FIRE_ELEMENTAL, SkillColumn::Damage, {{
        {80, 95}, {85, 100}, {90, 105}, {95, 110}, {100, 115},
        {105, 120}, {110, 125}, {115, 130}, {120, 135}, {125, 140},
    }}},

    {SKILL_FLAME_WAVE, SkillColumn::FireDamage, {{
        {110, 126}, {120, 138}, {130, 150}, {140, 162}, {150, 174},
        {160, 186}, {170, 198}, {180, 210}, {190, 222}, {200, 234},
    }}},

    {SKILL_M_METEO, SkillColumn::Damage, {{
        {116, 146}, {128, 158}, {140, 170}, {152, 182}, {164, 194},
        {176, 206}, {188, 218}, {200, 230}, {212, 242}, {224, 254},
    }}},

    {SKILL_STINGER, SkillColumn::Damage,
        {{{10, 25}, {14, 30}, {18, 35}, {22, 40}, {26, 45}, {30, 50}, {34, 55}, {38, 60}, {42, 65}, {46, 70}}}},

    {SKILL_POLLUTION, SkillColumn::Damage,
        {{{43, 47}, {46, 51}, {49, 55}, {52, 59}, {55, 63}, {58, 67}, {61, 71}, {64, 75}, {67, 79}, {70, 83}}}},

    {SKILL_SHADOW_BOMB, SkillColumn::Damage, {{
        {300, 350}, {320, 380}, {340, 410}, {360, 440}, {380, 470},
        {400, 500}, {420, 530}, {440, 560}, {460, 590}, {480, 620},
    }}},

    {SKILL_HAUNT, SkillColumn::Damage, {{
        {85, 115}, {91, 123}, {97, 131}, {103, 139}, {109, 147},
        {115, 155}, {121, 163}, {127, 171}, {133, 179}, {139, 187},
    }}},

    {SKILL_RECALL_BLOODYKNIGHT, SkillColumn::Damage, {{
        {80, 100}, {90, 110}, {100, 120}, {110, 130}, {120, 140},
        {130, 150}, {140, 160}, {150, 170}, {160, 180}, {170, 190},
    }}},

    {SKILL_LOW_KICK, SkillColumn::Damage,
        {{{12, 23}, {16, 28}, {20, 33}, {24, 38}, {28, 43}, {32, 48}, {36, 53}, {40, 58}, {44, 63}, {48, 68}}}},

    {SKILL_LINE_BREAK, SkillColumn::Damage, {{
        {150, 200}, {170, 230}, {190, 260}, {210, 290}, {230, 320},
        {250, 350}, {270, 380}, {290, 410}, {310, 440}, {330, 470},
    }}},
};

inline constexpr SkillRow<SkillLevelFloats> SkillFloatRows[] = {
    {SKILL_RAVING, SkillColumn::UseLife, {{1.f, 1.3f, 1.6f, 1.9f, 2.2f, 2.5f, 2.8f, 3.1f, 3.4f, 3.7f}}},

    {SKILL_GOLDEN_FALCON, SkillColumn::LifeRegen, {{1.0f, 1.3f, 1.6f, 1.9f, 2.2f, 2.5f, 2.8f, 3.1f, 3.4f, 3.7f}}},

    {SKILL_MEDITATION, SkillColumn::Regen, {{0.6f, 1.0f, 1.4f, 1.8f, 2.2f, 2.6f, 3.0f, 3.4f, 3.8f, 4.2f}}},

    {SKILL_SPIRIT_ELEMENTAL, SkillColumn::RegenMana, {{0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 1.2f, 1.4f, 1.6f, 1.8f, 2.0f}}},

    {SKILL_CIRCLE_TRAP, SkillColumn::Time, {{0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f}}},

    {SKILL_REGENERATION_FIELD, SkillColumn::LifeRegen,
        {{1.2f, 2.4f, 3.6f, 4.8f, 6.0f, 7.2f, 8.4f, 9.6f, 10.8f, 12.0f}}},
    {SKILL_REGENERATION_FIELD, SkillColumn::ManaRegen, {{1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f}}},
};

inline constexpr SkillRow<SkillLevelSpellDamage> SkillSpellRows[] = {
    {SKILL_SILRAPHIM, SkillColumn::Damage, {{
        {{350, 410}, 100, {2, 1}, {2, 2}},
        {{390, 450}, 100, {2, 1}, {2, 2}},
        {{430, 490}, 100, {2, 1}, {2, 2}},
        {{470, 530}, 100, {2, 1}, {3, 3}},
        {{510, 570}, 100, {2, 1}, {3, 3}},
        {{550, 610}, 100, {2, 1}, {3, 3}},
        {{590, 650}, 100, {2, 1}, {4, 4}},
        {{630, 690}, 100, {2, 1}, {4, 4}},
        {{670, 730}, 100, {2, 1}, {4, 4}},
        {{710, 770}, 100, {2, 1}, {5, 5}},
    }}},

    {SKILL_SPIRIT_IMPACT, SkillColumn::Damage, {{
        {{350, 410}, 50, {2, 1}, {2, 2}},
        {{390, 450}, 50, {2, 1}, {2, 2}},
        {{430, 490}, 50, {2, 1}, {2, 2}},
        {{470, 530}, 50, {2, 1}, {3, 3}},
        {{510, 570}, 50, {2, 1}, {3, 3}},
        {{550, 610}, 50, {2, 1}, {3, 3}},
        {{590, 650}, 50, {2, 1}, {4, 4}},
        {{630, 690}, 50, {2, 1}, {4, 4}},
        {{670, 730}, 50, {2, 1}, {4, 4}},
        {{710, 770}, 50, {2, 1}, {5, 5}},
    }}},

    {SKILL_DARK_BOLT, SkillColumn::Damage, {{
        {{7, 20}, 0, {8, 6}, {1, 1}},
        {{10, 23}, 0, {8, 6}, {1, 1}},
        {{13, 26}, 0, {8, 6}, {1, 1}},
        {{16, 29}, 0, {8, 6}, {2, 2}},
        {{19, 32}, 0, {8, 6}, {2, 2}},
        {{22, 35}, 0, {8, 6}, {2, 2}},
        {{25, 38}, 0, {8, 6}, {3, 3}},
        {{28, 41}, 0, {8, 6}, {3, 3}},
        {{31, 44}, 0, {8, 6}, {3, 3}},
        {{34, 47}, 0, {8, 6}, {4, 4}},
    }}},

    {SKILL_DARK_WAVE, SkillColumn::Damage, {{
        {{20, 45}, 50, {6, 4}, {0, 0}},
        {{24, 51}, 50, {6, 4}, {0, 0}},
        {{28, 57}, 50, {6, 4}, {0, 0}},
        {{32, 63}, 100, {6, 4}, {0, 0}},
        {{36, 69}, 100, {6, 4}, {0, 0}},
        {{40, 75}, 100, {6, 4}, {0, 0}},
        {{44, 81}, 200, {6, 4}, {0, 0}},
        {{48, 87}, 200, {6, 4}, {0, 0}},
        {{52, 93}, 200, {6, 4}, {0, 0}},
        {{56, 99}, 300, {6, 4}, {0, 0}},
    }}},

    {SKILL_SPIRITUAL_FLARE, SkillColumn::Damage, {{
        {{30, 45}, 50, {5, 4}, {0, 0}},
        {{33, 53}, 50, {5, 4}, {0, 0}},
        {{36, 61}, 50, {5, 4}, {0, 0}},
        {{39, 69}, 50, {4, 3}, {0, 0}},
        {{42, 77}, 50, {4, 3}, {0, 0}},
        {{45, 85}, 50, {4, 3}, {0, 0}},
        {{48, 93}, 50, {3, 2}, {0, 0}},
        {{51, 101}, 50, {3, 2}, {0, 0}},
        {{54, 109}, 50, {3, 2}, {0, 0}},
        {{57, 117}, 50, {2, 1}, {0, 0}},
    }}},

    {SKILL_LAND_OF_GHOST, SkillColumn::Damage, {{
        {{50, 75}, 50, {6, 3}, {1, 1}},
        {{60, 90}, 50, {6, 3}, {1, 1}},
        {{70, 105}, 50, {6, 3}, {1, 1}},
        {{80, 120}, 50, {6, 3}, {2, 2}},
        {{90, 135}, 50, {6, 3}, {2, 2}},
        {{100, 150}, 50, {6, 3}, {2, 2}},
        {{110, 165}, 50, {6, 3}, {3, 3}},
        {{120, 180}, 50, {6, 3}, {3, 3}},
        {{130, 195}, 50, {6, 3}, {3, 3}},
        {{140, 210}, 50, {6, 3}, {4, 4}},
    }}},

    {SKILL_SCRATCH, SkillColumn::Damage, {{
        {{120, 164}, 50, {3, 2}, {1, 1}},
        {{128, 173}, 50, {3, 2}, {1, 1}},
        {{136, 182}, 50, {3, 2}, {1, 1}},
        {{144, 191}, 50, {3, 2}, {2, 2}},
        {{152, 200}, 50, {3, 2}, {2, 2}},
        {{160, 209}, 50, {3, 2}, {2, 2}},
        {{168, 218}, 50, {3, 2}, {3, 3}},
        {{176, 227}, 50, {3, 2}, {3, 3}},
        {{184, 236}, 50, {3, 2}, {3, 3}},
        {{192, 245}, 50, {3, 2}, {4, 4}},
    }}},

    {SKILL_JUDGEMENT, SkillColumn::Damage, {{
        {{120, 160}, 50, {3, 2}, {1, 2}},
        {{130, 175}, 50, {3, 2}, {1, 2}},
        {{140, 190}, 50, {3, 2}, {1, 2}},
        {{150, 205}, 50, {3, 2}, {2, 3}},
        {{160, 220}, 50, {3, 2}, {2, 3}},
        {{170, 235}, 50, {3, 2}, {2, 3}},
        {{180, 250}, 50, {3, 2}, {3, 4}},
        {{190, 265}, 50, {3, 2}, {3, 4}},
        {{200, 280}, 50, {3, 2}, {3, 4}},
        {{210, 295}, 50, {3, 2}, {4, 5}},
    }}},

    {SKILL_MOURNING_OF_PRAY, SkillColumn::Damage, {{
        {{332, 390}, 100, {3, 2}, {1, 1}},
        {{347, 406}, 100, {3, 2}, {1, 1}},
        {{362, 422}, 100, {3, 2}, {2, 2}},
        {{377, 438}, 100, {3, 2}, {2, 2}},
        {{392, 454}, 100, {3, 2}, {3, 3}},
        {{407, 470}, 100, {3, 2}, {3, 3}},
        {{422, 486}, 100, {3, 2}, {4, 4}},
        {{437, 502}, 100, {3, 2}, {4, 4}},
        {{452, 518}, 100, {3, 2}, {5, 5}},
        {{467, 534}, 100, {3, 2}, {5, 5}},
    }}},

    {SKILL_PRESS_OF_DEITY, SkillColumn::Damage, {{
        {{450, 510}, 100, {2, 1}, {2, 2}},
        {{490, 550}, 100, {2, 1}, {2, 2}},
        {{530, 590}, 100, {2, 1}, {3, 3}},
        {{570, 630}, 100, {2, 1}, {3, 3}},
        {{610, 670}, 100, {2, 1}, {4, 4}},
        {{650, 710}, 100, {2, 1}, {4, 4}},
        {{690, 750}, 100, {2, 1}, {5, 5}},
        {{730, 790}, 100, {2, 1}, {5, 5}},
        {{770, 830}, 100, {2, 1}, {6, 6}},
        {{810, 870}, 100, {2, 1}, {6, 6}},
    }}},

    {SKILL_GHOSTLY_NAIL, SkillColumn::Damage, {{
        {{520, 630}, 100, {2, 1}, {4, 4}},
        {{570, 680}, 100, {2, 1}, {5, 5}},
        {{620, 730}, 100, {2, 1}, {6, 6}},
        {{670, 780}, 100, {2, 1}, {7, 7}},
        {{720, 830}, 100, {2, 1}, {8, 8}},
        {{770, 880}, 100, {2, 1}, {9, 9}},
        {{820, 930}, 100, {2, 1}, {10, 10}},
        {{870, 980}, 100, {2, 1}, {11, 11}},
        {{920, 1030}, 100, {2, 1}, {12, 12}},
        {{970, 1080}, 100, {2, 1}, {13, 13}},
    }}},
};

template <typename Levels, std::size_t N>
constexpr std::size_t SkillRowIndex(const SkillRow<Levels> (&rows)[N], DWORD code, SkillColumn column)
{
    for (std::size_t i = 0; i < N; ++i)
        if (rows[i].Code == code && rows[i].Column == column) return i;
    return N;
}

template <DWORD Code, SkillColumn Column>
constexpr const SkillLevelInts &SkillLevels()
{
    constexpr std::size_t row = SkillRowIndex(SkillIntRows, Code, Column);
    static_assert(row < std::size(SkillIntRows), "the skill has no such column of whole numbers");
    return SkillIntRows[row].Values;
}

template <DWORD Code, SkillColumn Column>
constexpr const SkillLevelPairs &SkillLevelRanges()
{
    constexpr std::size_t row = SkillRowIndex(SkillPairRows, Code, Column);
    static_assert(row < std::size(SkillPairRows), "the skill has no such column of min-max pairs");
    return SkillPairRows[row].Values;
}

template <DWORD Code, SkillColumn Column>
constexpr const SkillLevelFloats &SkillLevelRates()
{
    constexpr std::size_t row = SkillRowIndex(SkillFloatRows, Code, Column);
    static_assert(row < std::size(SkillFloatRows), "the skill has no such column of rates");
    return SkillFloatRows[row].Values;
}

template <DWORD Code, SkillColumn Column>
constexpr const SkillLevelSpellDamage &SkillLevelSpells()
{
    constexpr std::size_t row = SkillRowIndex(SkillSpellRows, Code, Column);
    static_assert(row < std::size(SkillSpellRows), "the skill has no such column of spell damage");
    return SkillSpellRows[row].Values;
}

// A column of whole numbers named at run time; nullptr when the skill has none (a passive has no mana cost).
constexpr const SkillLevelInts *FindSkillLevels(DWORD code, SkillColumn column)
{
    const std::size_t row = SkillRowIndex(SkillIntRows, code, column);
    return row < std::size(SkillIntRows) ? &SkillIntRows[row].Values : nullptr;
}
