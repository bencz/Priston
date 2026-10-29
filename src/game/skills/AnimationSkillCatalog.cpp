#include "platform/Types.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "app/config/fileread.h"
#include "assets/models/ModelIndex.h"
#include "AnimationSkillCatalog.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

namespace Priston::Game
{
namespace
{
struct ImportedSkill { unsigned char index; const char* name; };
// Explicit asset IDs, not network SKILL_PLAY values. Passives without an
// engine binding stay unbound (zero).
constexpr ImportedSkill importedSkills[] = {
    // Mechanician
    {1, "ExtremeShield"},
    {2, "MechanicBomb"},
    {3, "PhysicalAbsorption"},
    {4, "PoisonAttribute"},
    {5, "roundimpact"},
    {6, "Maximize"},
    {7, "Automation"},
    {8, "Spark"},
    {9, "MetalArmor"},
    {10, "GrandSmash"},
    {12, "SparkShield"},
    {13, "IMPULSION"},
    {14, "COMPULSION"},
    {15, "MAGNETICSPHERE"},
    {16, "METALGOLEM"},
    // Fighter
    {21, "MeleeMastery"},
    {22, "FireAttribute"},
    {23, "Raving"},
    {24, "Impact"},
    {25, "TripleImpact"},
    {26, "BrutalSwing"},
    {27, "Roar"},
    {28, "RageofZecram"},
    {29, "Concentration"},
    {30, "AvangingCrash"},
    {31, "SwiftAxe"},
    {32, "BoneSmash"},
    {33, "DESTROYER"},
    {34, "BERSERKER"},
    {35, "CYCLONESTRIKE"},
    // Pikeman
    {41, "PikeWind"},
    {42, "IceAttribute"},
    {43, "CriticalHit"},
    {44, "JumpingCrash"},
    {45, "GroundPike"},
    {46, "Tornado"},
    {47, "WeaponDefenceMastery"},
    {48, "Expansion"},
    {49, "VenomSpear"},
    {50, "Vanish"},
    {52, "ChainLance"},
    {53, "ASSASSINEYE"},
    {54, "CHARGINGSTRIKE"},
    {55, "VAGUE"},
    {56, "SHADOWMASTER"},
    // Archer
    {61, "ScoutHawk"},
    {62, "ShootingMastery"},
    {63, "WindArrow"},
    {64, "PerfectAim"},
    {65, "DionsEye"},
    {66, "Falcon"},
    {67, "ArrowofRage"},
    {68, "Avalanche"},
    {69, "ElementalShot"},
    {70, "GoldenFalcon"},
    {71, "BombShot"},
    {72, "Perforation"},
    {73, "RECALLWOLVERIN"},
    {75, "PHOENIXSHOT"},
    {76, "FORCEOFNATURE"},
    // Knight (includes three Divine Piercing motions)
    {81, "SwordBlast"},
    {82, "HolyBody"},
    {83, "PhysicalTraning"},
    {84, "DoubleCrash"},
    {85, "holyteam"},
    {86, "Brandish"},
    {87, "Piercing"},
    {88, "DrasticSpirit"},
    {90, "Divineinhalation"},
    {91, "HolyIncantation"},
    {92, "GrandCross"},
    {93, "DIVINEPIERCING"},
    {94, "DIVINEPIERCING2"},
    {95, "DIVINEPIERCING3"},
    {96, "GODLYSHIELD"},
    {97, "GODSBLESS"},
    {98, "SWORDOFJUSTICE"},
    // Atalanta
    {103, "ShieldStrike"},
    {104, "Farina"},
    {105, "ThrowingMastery"},
    {106, "VigorSpear"},
    {107, "Windy"},
    {108, "TwistJavelin"},
    {109, "SoulSucker"},
    {110, "FireJavelin"},
    {111, "SplitJavelin"},
    {112, "TriumphOfValhalla"},
    {113, "LightningJavelin"},
    {114, "StormJavelin"},
    {115, "HALLOFVALHALLA"},
    {116, "XRAGE"},
    {117, "FROSTJAVELIN"},
    {118, "VENGEANCE"},
    // Priestess
    {123, "Healing"},
    {124, "HolyBolt"},
    {125, "MultiSpark"},
    {126, "HolyMind"},
    {127, "Meditation"},
    {128, "DivineLightning"},
    {129, "HolyReflection"},
    {130, "GrandHealing"},
    {131, "VigorBall"},
    {132, "Resurrection"},
    {133, "Extinction"},
    {134, "VirtualLife"},
    {135, "GLACIALSPIKE"},
    {136, "REGENERATIONFIELD"},
    {137, "CHAINLIGHTNING"},
    {138, "SUMMONMUSPELL"},
    // Magician
    {143, "Agony"},
    {144, "FireBolt"},
    {145, "Zenith"},
    {146, "FireBall"},
    {147, "MentalMastery"},
    {148, "ColumnOfWater"},
    {149, "EnchantWeapon"},
    {150, "DeadRay"},
    {151, "EnergyShield"},
    {152, "Diastrophism"},
    {153, "SpiritElemental"},
    {154, "DancingSword"},
    {155, "FIREELEMENTAL"},
    {156, "FLAMEWAVE"},
    {157, "DISTORTION"},
    {158, "METEO"},
    // Assassin
    {163, "Stingger"},
    {164, "RunningHit"},
    {165, "DualSwordMastery"},
    {166, "Wisp"},
    {167, "VenomThrone"},
    {168, "Alas"},
    {169, "SoulShock"},
    {170, "AttackMastery"},
    {171, "SoreSword"},
    {172, "BeatUp"},
    {173, "Inpes"},
    {174, "Blind"},
    {175, "FrostWind"},
    {176, "CriticalMastery"},
    {177, "Polluted"},
    {178, "PastingShadow"},
    // Shaman
    {183, "DarkBolt"},
    {184, "DarkWave"},
    {185, "CurseLazy"},
    {186, "InnerPeace"},
    {187, "SpiritualFlare"},
    {188, "SoulManacle"},
    {189, "ChasingHunt"},
    {190, "AdventMigal"},
    {191, "RainMaker"},
    {192, "LandOfGhost"},
    {193, "Haunt"},
    {194, "Scratch"},
    {195, "RecallBloodyKnight"},
    {196, "Judgement"},
    {197, "AdventMidranda"},
    {198, "MourningOfPray"},
    // MartialArtist
    {203, "Lowkick"},
    {204, "StrengthMastery"},
    {205, "DoubleBackspinBlow"},
    {206, "HyperStraight"},
    {207, "RageUp"},
    {208, "Patriot"},
    {209, "RushElbow"},
    {210, "StaminaMastery"},
    {211, "InstantBulkUp"},
    {212, "TigerCannon"},
    {213, "WarCry"},
    {214, "JumpingHeelKick"},
    {215, "Combination"},
    {216, "Steelers"},
    {217, "BodyCheck"},
    {218, "Typhoon"},
    // Mechanician tier 5
    {17, "LandMining"},
    {18, "HyperSonic"},
    {19, "RollingSmash"},
    {20, "PowerEnhance"},
    // Fighter tier 5
    {37, "DOWNHIT"},
    {38, "POWERDASH"},
    {39, "MOTALBLOW"},
    {40, "BLOODYBERSERKER"},
    // Pikeman tier 5
    {57, "DANCINGREAPER"},
    {58, "FINALSPEAR"},
    {59, "AMPLIFIED"},
    {60, "SIDESPINATTACK"},
    // Archer tier 5
    {77, "EVADESHOT"},
    {78, "THUNDERROOP"},
    {79, "NATURESPLASH"},
    {80, "CIRCLETRAP"},
    // Knight tier 5
    {99, "SOULBREAKER"},
    {100, "CRESCENTMOON"},
    {101, "SAINTBLADE"},
    {102, "HOLYBENEDIC"},
    // Atalanta tier 5
    {119, "TALARIA"},
    {120, "GALAXYCOUP"},
    {121, "SUMMONARCUDA"},
    {122, "SNIPPYFEAR"},
    // Priestess tier 5
    {139, "SpiritImpact"},
    {140, "PiercingIce"},
    {141, "SummonRamiel"},
    {142, "BlessingKrishna"},
    // Magician tier 5
    {159, "Silraphim"},
    {160, "Vistenus"},
    {161, "Primaignis"},
    {162, "Thirdanima"},
    // Assassin tier 5
    {179, "ShadowBomb"},
    {180, "RisingSlash"},
    {181, "ViolenceStab"},
    {182, "Storm"},
    // Shaman tier 5
    {199, "Creed"},
    {200, "PressOfDeity"},
    {201, "GhostyNail"},
    {202, "HighRegeneration"},
    // MartialArtist tier 5
    {219, "DefenceMastery"},
    {220, "HuntingHawk"},
    {221, "LineBreaking"},
    {222, "HardTraining"},
};

const std::array<unsigned char, 256>& ImportedIndices()
{
    static const auto indices = [] {
        std::array<unsigned char, 256> result{};
        for (const auto& imported : importedSkills)
            for (unsigned index = 1; index < SkillDataCodeCount; ++index)
                if (std::strcmp(imported.name, SkillDataCode[index].szSkillName) == 0)
                {
                    result[imported.index] = static_cast<unsigned char>(index);
                    break;
                }
        return result;
    }();
    return indices;
}

bool HasPair(const smMODELINFO& model, unsigned first, unsigned second)
{
    for (unsigned i = 0; i < model.MotionCount; ++i)
    {
        const auto& codes = model.MotionInfo[i].SkillCodeList;
        if (std::find(std::begin(codes), std::end(codes), first) != std::end(codes) &&
            std::find(std::begin(codes), std::end(codes), second) != std::end(codes))
            return true;
    }
    return false;
}

bool HasRange(const smMODELINFO& model, unsigned first, unsigned last)
{
    for (unsigned i = 0; i < model.MotionCount; ++i)
        for (const auto code : model.MotionInfo[i].SkillCodeList)
            if (code >= first && code <= last) return true;
    return false;
}

bool IsImportedCatalog(const char* path, const smMODELINFO& model)
{
    std::string_view name(path);
    const auto separator = name.find_last_of("/\\");
    if (separator != std::string_view::npos) name.remove_prefix(separator + 1);
    char lower[10]{};
    if (name.size() != 9) return false;
    for (std::size_t i = 0; i < name.size(); ++i)
        lower[i] = name[i] >= 'A' && name[i] <= 'Z' ? name[i] + ('a' - 'A') : name[i];
    if (lower[0] != 'm' || std::strcmp(lower + 2, "bip.inx") != 0) return false;
    // Distinctive bindings from these unversioned imported catalogs also
    // distinguish already-normalized tables and older files with the same name.
    switch (lower[1])
    {
    case '1': return HasPair(model, 12, 15);
    case '2': return HasPair(model, 69, 72);
    case '3': return HasRange(model, 143, 162);
    case '4': return HasPair(model, 41, 50);
    case '5': return HasRange(model, 123, 142);
    case '6': return HasRange(model, 163, 182);
    case '7': return HasRange(model, 183, 202);
    // Normalized M8 tables reach SkillDataCode's tier-5 names (215 and up).
    case '8': return HasRange(model, 203, 214);
    default: return false;
    }
}
}

bool NormalizeImportedAnimationSkills(const char* path, std::size_t fileSize, smMODELINFO& model)
{
    if (!path || fileSize != ModelIndex::LegacyFileSize104 || model.MotionCount > MOTION_INFO_MAX ||
        !IsImportedCatalog(path, model)) return false;
    const auto& indices = ImportedIndices();
    for (unsigned i = 0; i < model.MotionCount; ++i)
    {
        auto& codes = model.MotionInfo[i].SkillCodeList;
        unsigned written = 0;
        for (const auto code : codes)
        {
            if (!code) break;
            if (indices[code]) codes[written++] = indices[code];
        }
        std::fill(std::begin(codes) + written, std::end(codes), 0);
    }
    return true;
}

bool MotionSupportsSkill(const smMOTIONINFO& motion, unsigned playSkill)
{
    if (!playSkill) return false;
    for (const auto index : motion.SkillCodeList)
    {
        if (!index) break;
        if (index < SkillDataCodeCount && SkillDataCode[index].dwPlaySkillCode == playSkill)
            return true;
    }
    return false;
}
}
