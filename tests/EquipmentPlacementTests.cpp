#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/playsub.h"
#include "game/actors/ActorInternalState.h"
#include "WikiItemFixtures.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}

// Exercise SetPattern/SetTool and native catalogue resolution without loading
// assets or starting a renderer. Each cached tool has a distinct model path.
void CacheTool(const sITEM& item)
{
    char path[64]{};
    Require(sinGetItemInfo(item.CODE, path) != 0, "Missing tool path");
    if (smPattern.FindFromName(path) >= 0) return;
    const int slot = smPattern.GetNew();
    Require(slot >= 0, "Synthetic pattern cache exhausted");
    auto& cached = smPattern.DinaPat[slot];
    cached.Pat = new smPAT3D;
    cached.Pat->AddObject(new smOBJ3D(0, 0));
    lstrcpy(cached.szPatName, path);
    cached.dwSpeedFindSum = GetSpeedSum(path);
    cached.UseCount = 1; // Cache-owned reference, retained across equipment changes.
}

void CheckPlacement(smCHAR& actor, const sITEM& item, DWORD expected)
{
    CacheTool(item);
    Require(actor.SetTool(0, hvPOSI_RHAND) != 0 && actor.SetTool(0, hvPOSI_LHAND) != 0,
        "Cannot clear synthetic tools");
    const bool left = item.SetModelPosi == INVENTORY_POS_LHAND;
    Require(actor.SetTool(item.CODE, left ? hvPOSI_LHAND : hvPOSI_RHAND) != 0,
        std::string(item.LastCategory) + ": equipment request failed");
    const auto& tool = left ? actor.HvLeftHand : actor.HvRightHand;
    Require(tool.dwItemCode == item.CODE && tool.PatTool && actor.dwActionItemCode == item.CODE,
        std::string(item.LastCategory) + ": wrong action weapon");
    Require(tool.ObjBip == actor.AnimPattern->GetObjectFromName(
        left ? szBipName_LeftHand : szBipName_RightHand), "Wrong active hand attachment");
    if (actor.dwItemSetting != expected)
        std::cerr << item.LastCategory << " carry=" << actor.dwItemSetting << " expected=" << expected << '\n';
    Require(actor.dwItemSetting == expected, std::string(item.LastCategory) + ": wrong town attachment policy");
    if (expected)
    {
        char bone[32];
        lstrcpy(bone, expected == 1 ? "Bip in01" : expected == 2 ? "Bip in-cro" : "Bip in-bow");
        Require(actor.BackObjBip[expected - 1] == actor.AnimPattern->GetObjectFromName(bone),
            "Town attachment names/order changed");
    }
}
}

int RunEquipmentPlacementTests()
{
    const int savedServerMode = ServerMode;
    // Keep a cache-owned reference and release actor references synchronously;
    // this does not select _W_SERVER branches or change equipment logic.
    ServerMode = TRUE;
    InitPatterns();
    struct Restore
    {
        int serverMode;
        ~Restore() { ClosePatterns(); ServerMode = serverMode; }
    } restore{savedServerMode};
    smPAT3D skeleton;
    for (const char* name : {szBipName_RightHand, szBipName_LeftHand, szBipName_Shield,
        szBipName_BackSpine, szBipName_BackSpineBow, szBipName_BackSpineCross})
    {
        auto* bone = new smOBJ3D(0, 0);
        lstrcpy(bone->NodeName, name);
        skeleton.AddObject(bone);
    }
    auto actor = std::make_unique<smCHAR>();
    actor->smCharInfo.State = smCHAR_STATE_USER;
    actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
    actor->OnStageField = -1;
    smMOTIONINFO motion{};
    motion.State = CHRMOTION_STATE_DEAD; // Suppress animation selection, tested separately.
    actor->MotionInfo = &motion;
    Require(actor->SetPattern(&skeleton) != 0, "Cannot attach synthetic actor skeleton");
    unsigned added = 0, weapons = 0, shields = 0, orbs = 0, bodies = 0, statsOnly = 0;
    for (const auto& item : sItem)
    {
        if (!WikiItemFixtures::IsAdded(item.CODE)) continue;
        ++added;
        const DWORD family = item.CODE & sinITEM_MASK2;
        if ((item.CODE & sinITEM_MASK1) == sinITEM_WEAPON)
        {
            CheckPlacement(*actor, item, family == sinWC1 ? 0 : family == sinWS1 ? 3 : 1);
            ++weapons;
        }
        else if (family == sinDS1 || family == sinOM1)
        {
            Require(item.SetModelPosi == INVENTORY_POS_LHAND, "Off-hand catalogue attachment changed");
            const auto action = actor->dwActionItemCode;
            const auto carry = actor->dwItemSetting;
            CacheTool(item);
            Require(actor->SetTool(item.CODE, hvPOSI_LHAND) != 0, "Off-hand equipment failed");
            Require(actor->dwActionItemCode == action && actor->dwItemSetting == carry,
                "Shield/orb replaced the main weapon's carry policy");
            if (family == sinDS1)
            {
                Require(actor->HvLeftHand.PatTool && actor->HvLeftHand.dwItemCode == item.CODE &&
                    actor->HvLeftHand.ObjBip == skeleton.GetObjectFromName(szBipName_Shield),
                    "Shield did not attach to the left forearm");
                ++shields;
            }
            else
            {
                Require(!actor->HvLeftHand.PatTool && !actor->HvLeftHand.dwItemCode,
                    "Orb became a visible equipped weapon");
                ++orbs;
            }
        }
        else if (family == sinDA1 || family == sinDA2)
        {
            Require(item.Class == ITEM_CLASS_ARMOR && item.SetModelPosi == INVENTORY_POS_ARMOR,
                "Body item entered the hand/back attachment path");
            ++bodies;
        }
        else
        {
            Require(item.SetModelPosi == 0, "Stat-only equipment entered the model attachment path");
            ++statsOnly;
        }
    }
    Require(added == WikiItemFixtures::AddedCount && weapons == 56 && shields == 7 &&
        orbs == 1 && bodies == 16 && statsOnly == 39, "Placement audit missed an added category");

    // All claws, including older late tiers and timed variants, stay on the hand.
    unsigned claws = 0;
    for (const auto& item : sItem)
        if ((item.CODE & sinITEM_MASK2) == sinWC1)
        {
            CheckPlacement(*actor, item, 0);
            ++claws;
        }
    // Preserve authored hand exceptions and both bow/crossbow attachment types.
    struct Control { DWORD code, carry; };
    const Control controls[] = {
        {sinWM1 | sin01, 0}, {sinWM1 | sin06, 0}, {sinWM1 | sin26, 1},
        {sinWS2 | sin01, 0}, {sinWS2 | sin03, 0}, {sinWS2 | sin04, 1},
        {sinWS1 | sin02, 0}, {sinWS1 | sin03, 0}, {sinWS1 | sin09, 0},
        {sinWS1 | sin04, 2}, {sinWS1 | sin17, 2}, {sinWS1 | sin20, 2},
        {sinWS1 | sin01, 3}, {sinWS1 | sin16, 3}, {sinWS1 | sin18, 3},
        {sinWS1 | sin51, 3}, {sinWA1 | sin01, 1}, {sinWT1 | sin01, 1},
    };
    for (const auto& control : controls)
    {
        const int index = GetSinItemNumFromCode(control.code);
        Require(index >= 0, "Missing placement control");
        CheckPlacement(*actor, sItem[index], control.carry);
    }
    actor->Close();
    std::cout << added << " added items audited; " << weapons << " weapons, " << shields
        << " shields, " << orbs << " orb, " << bodies << " body entries, " << statsOnly
        << " stat-only entries; " << claws << " claws and attachment controls passed.\n";
    return 0;
}
