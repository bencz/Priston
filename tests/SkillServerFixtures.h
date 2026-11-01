#pragma once

#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "network/dispatch/netplay.h"
#include "Server/onserver.h"
#include "Server/svr_Damage.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

// Server-side skill test fixtures: players, monsters and the attack packets rsSetSkillAttack
// and rsSetSkillRangeAttack read.
namespace SkillServerFixtures
{
inline void Require(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}

inline std::unique_ptr<rsPLAYINFO> Player(int job, int level)
{
    auto player = std::make_unique<rsPLAYINFO>();
    ZeroMemory(player.get(), sizeof(rsPLAYINFO));
    player->smCharInfo.JOB_CODE = job;
    player->smCharInfo.Level = level;
    player->sLimitDamage[0] = player->sLimitDamage[1] = 2000;
    std::fill(std::begin(player->bSkillPoint), std::end(player->bSkillPoint), BYTE(SKILL_POINT_MAX));
    return player;
}

inline std::unique_ptr<smCHAR> Monster(DWORD serial, int life = 10000)
{
    auto monster = std::make_unique<smCHAR>();
    monster->dwObjectSerial = serial;
    monster->smCharInfo.State = smCHAR_STATE_ENEMY;
    monster->smCharInfo.Life[0] = monster->smCharInfo.Life[1] = life;
    return monster;
}

inline int SkillCode(int play, int point) { return play | (point << 8); }

struct SingleHit
{
    TRANS_ATTACKDATA attack{};
    TRANS_ATTACKDATA2 packet{};
    SingleHit(int play, int point, int power, int spirit = 0, short weaponMin = 0, short weaponMax = 0)
    {
        attack.Power = power;
        attack.AttackState = 1;
        packet.SkillCode = SkillCode(play, point);
        packet.Critical[1] = static_cast<short>(spirit);
        packet.Power2[0] = weaponMin;
        packet.Power2[1] = weaponMax;
    }
};

struct RangeHit
{
    TRANS_ATTACKDATA attack{};
    TRANS_SKIL_ATTACKDATA area{};
    TRANS_SKIL_ATTACKDATA2 packet{};
    RangeHit(int play, int point, int targets, int spirit = 0, short weaponMin = 100, short weaponMax = 100)
    {
        packet.SkillCode = SkillCode(play, point);
        packet.Power[0] = 100;
        packet.Power[1] = 100;
        packet.Power2[0] = weaponMin;
        packet.Power2[1] = weaponMax;
        packet.Critical[1] = static_cast<short>(spirit);
        area.TargetCount = targets;
        for (int i = 0; i < targets; ++i) area.dwTarObjectSerial[i] = 100 + i;
    }
};

// The required level is one above the server's tier floor (rsCheckSkillLevel).
inline void RequireTier(int job, int play, int level)
{
    Require(!rsCheckSkillLevel(Player(job, level - 1).get(), play), "Skill accepted below its tier: " + std::to_string(play));
    Require(rsCheckSkillLevel(Player(job, level).get(), play), "Skill rejected at its tier: " + std::to_string(play));
}
}
