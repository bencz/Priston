#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "app/playmain.h"
#include "game/combat/damage.h"
#include "presentation/effects/AssaParticle.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "presentation/effects/controllers/HoEffectManager.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

void ClearEffects()
{
    HoEffectManager::GetInstance()->Clear();
    for (auto& effect : cAssaEffect)
    {
        delete effect;
        effect = nullptr;
    }
}

void CheckTargetCopy()
{
    cASSAPARTSHOT shot;
    std::array<smCHAR*, std::size(shot.CharList)> targets{};
    for (unsigned i = 0; i < targets.size(); ++i)
        targets[i] = &chrOtherPlayer[targets.size() - i - 1];
    for (int count = 1; count <= static_cast<int>(targets.size()); ++count)
    {
        std::fill(std::begin(shot.CharList), std::end(shot.CharList), nullptr);
        shot.SetChainLighting(targets.data(), count);
        Require(shot.ChainLightingFlag && shot.CharCount == count, "Chain metadata changed");
        Require(std::equal(targets.begin(), targets.begin() + count, std::begin(shot.CharList)),
            "Chain Lightning truncated the native target pointers");
        Require(std::all_of(std::begin(shot.CharList) + count, std::end(shot.CharList),
            [](smCHAR* target) { return target == nullptr; }), "Chain copy exceeded its target count");
    }
}

void CheckChain(smCHAR& caster, int count, int range)
{
    ClearEffects();
    smMOTIONINFO motion{};
    motion.State = CHRMOTION_STATE_STAND;
    for (int i = 0; i < count; ++i)
    {
        auto& target = chrOtherPlayer[i];
        target.Flag = target.DisplayFlag = TRUE;
        target.dwObjectSerial = 100 + i;
        target.smCharInfo.State = smCHAR_STATE_ENEMY;
        target.smCharInfo.Brood = 0;
        target.smCharInfo.Life[0] = target.smCharInfo.Life[1] = 1000;
        target.MotionInfo = &motion;
        // Each target is in reach of the previous one, not of the first one.
        target.pX = (i + 1) * (range - 1) * fONE;
        target.pY = target.pZ = 0;
    }
    Require(dm_SelectDamageChainCount(&caster, &chrOtherPlayer[0], count, range) == count,
        "Chain selection lost reachable targets");
    for (int i = 0; i < count; ++i)
        Require(lpSelected_Char[i] == &chrOtherPlayer[i], "Chain target order changed");

    const int slot = GetAssaEffect();
    Require(slot >= 0, "Chain projectile pool is full");
    SkillCelestialChainLighting(lpSelected_Char, dmSelected_CharCnt);
    auto* shot = static_cast<cASSAPARTSHOT*>(cAssaEffect[slot]);
    Require(shot && shot->CharCount == count, "Chain projectile was not created");
    Require(std::equal(lpSelected_Char, lpSelected_Char + count, std::begin(shot->CharList)),
        "Chain projectile did not preserve every selected pointer");
    // Drive the actual impact branch and subsequent attached-bolt updates.
    // No rendering or server is needed to dereference all target pairs.
    // The empty-assets host has no spark sprite, so explicitly keep the
    // projectile alive for this update after the resource lookup returns.
    shot->Max_Time = shot->Time + 1;
    shot->Posi = shot->DesPosi;
    shot->Posi.y += fONE;
    shot->Main();
    Require(shot->State == 1, "Chain projectile did not reach its impact branch");
    for (int tick = 0; tick < 80; ++tick)
        HoEffectManager::GetInstance()->Main(1.f / 70.f);
    ClearEffects();
    for (int i = 0; i < count; ++i)
    {
        chrOtherPlayer[i].Flag = FALSE;
        chrOtherPlayer[i].MotionInfo = nullptr;
    }
}
}

int RunChainLightningTests()
{
    CheckTargetCopy();
    auto caster = std::make_unique<smCHAR>();
    struct Cleanup
    {
        smCHAR* previous = lpCurPlayer;
        Priston::Render::EffectMaterialGroup* previousMaterials = smMaterialGroup;
        Priston::Render::EffectMaterialGroup materials{200};
        Cleanup() { smMaterialGroup = &materials; }
        ~Cleanup()
        {
            ClearEffects();
            g_NewParticleMgr.Init();
            lpCurPlayer = previous;
            smMaterialGroup = previousMaterials;
        }
    } cleanup;
    lpCurPlayer = caster.get();
    initSinCos();
    g_NewParticleMgr.Init();
    CheckChain(*caster, 1, SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Range>()[0]);
    CheckChain(*caster, 2, SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Range>()[0]);
    for (unsigned level = 0; level < std::size(SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Num>()); ++level)
        CheckChain(*caster, SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Num>()[level], SkillLevels<SKILL_CHAIN_LIGHTNING, SkillColumn::Range>()[level]);
    std::cout << "Chain Lightning: full-width pointer copies (1..20), one/two-target impacts and all ten skill levels passed.\n";
    return 0;
}
