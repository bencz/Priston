#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/playsub.h"
#include "game/actors/ActorInternalState.h"
#include "core/GameMath.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "smLib3d/Math.h"
#include "WikiItemFixtures.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <chrono>
#include <filesystem>
#include <initializer_list>
#include "platform/FileSystem.h"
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

// Exercise the real native loader with isolated serialized equipment fixtures.
// Every catalogue path resolves normally; no cache internals are substituted.
void CacheTool(const sITEM& item, const char* prefix = "it")
{
    char path[64]{};
    Require(sinGetItemInfo(item.CODE, path, prefix) != 0, "Missing tool path");
    auto stored = std::filesystem::path(Priston::Platform::NormalizeAssetPath(path));
    stored.replace_extension(".smd");
    if (std::filesystem::exists(stored)) return;
    std::filesystem::create_directories(stored.parent_path());
    smLib3d::Asset asset;
    asset.texturesMigrated = true;
    asset.nodes.resize(1);
    asset.meshes.resize(1);
    asset.meshes[0].node = 0;
    asset.meshes[0].positions = {{-1, 0, 0}, {1, 0, 0}, {0, 10, 0}};
    asset.meshes[0].indices = {0, 1, 2};
    asset.meshes[0].primitives = {{0, 3, smLib3d::NoIndex}};
    asset.authoredBounds.Include(smLib3d::Vec3{-2, -12, -3});
    asset.authoredBounds.Include(smLib3d::Vec3{2, 12, 3});
    smLib3d::Save(stored, asset);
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
    Require(tool.dwItemCode == item.CODE && tool.Model && actor.dwActionItemCode == item.CODE,
        std::string(item.LastCategory) + ": wrong action weapon");
    Require(tool.SizeMax == 12 * fONE && tool.Model->widthFixed == 3 * fONE,
        "Equipment dimensions were recomputed from rendered geometry");
    Require(tool.Socket == actor.BodyModel->model->FindNode(
        left ? szBipName_LeftHand : szBipName_RightHand), "Wrong active hand attachment");
    if (actor.dwItemSetting != expected)
        std::cerr << item.LastCategory << " carry=" << actor.dwItemSetting << " expected=" << expected << '\n';
    Require(actor.dwItemSetting == expected, std::string(item.LastCategory) + ": wrong town attachment policy");
    if (expected)
    {
        char bone[32];
        lstrcpy(bone, expected == 1 ? "Bip in01" : expected == 2 ? "Bip in-cro" : "Bip in-bow");
        Require(actor.BackSockets[expected - 1] == actor.BodyModel->model->FindNode(bone),
            "Town attachment names/order changed");
    }
}
}

int RunEquipmentPlacementTests()
{
    const auto previous = std::filesystem::current_path();
    const auto directory = previous / ("native-equipment-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    std::filesystem::current_path(directory);
    InitPatterns();
    struct Restore
    {
        std::filesystem::path previous, directory;
        ~Restore()
        {
            ClosePatterns();
            DeleteCriticalSection(&cLoadSection);
            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } restore{previous, directory};
    smLib3d::Asset skeleton;
    for (const char* name : std::initializer_list<const char*>{szBipName_RightHand, szBipName_LeftHand, szBipName_Shield,
        szBipName_BackSpine, szBipName_BackSpineBow, szBipName_BackSpineCross,
        "Bip weapon05", "Bip01 L Forearm", "Bip01 R Forearm", "Bip in07", "Bip in08", szBipName_LFoot, szBipName_Head})
    {
        smLib3d::Node node;
        node.name = name;
        skeleton.nodes.push_back(node);
    }
    auto model = std::make_shared<Priston::Assets::CharacterModel>();
    model->model = std::make_shared<const smLib3d::Model>(std::move(skeleton));
    model->metadata.MotionCount = 1;
    model->metadata.MotionInfo[0].State = CHRMOTION_STATE_DEAD;
    auto actor = std::make_unique<smCHAR>();
    actor->smCharInfo.State = smCHAR_STATE_USER;
    actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
    actor->OnStageField = -1;
    actor->SetModels(model);
    unsigned added = 0, weapons = 0, shields = 0, orbs = 0, bodies = 0, statsOnly = 0, questItems = 0;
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
                Require(actor->HvLeftHand.Model && actor->HvLeftHand.dwItemCode == item.CODE &&
                    actor->HvLeftHand.Socket == model->model->FindNode(szBipName_Shield),
                    "Shield did not attach to the left forearm");
                ++shields;
            }
            else
            {
                Require(!actor->HvLeftHand.Model && !actor->HvLeftHand.dwItemCode,
                    "Orb became a visible equipped weapon");
                ++orbs;
            }
        }
        else if (family == (sinQT1 & sinITEM_MASK2))
        {
            Require(item.Class == ITEM_CLASS_QUEST && item.SetModelPosi == 0, "A quest item entered the model attachment path");
            ++questItems;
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
    Require(added == WikiItemFixtures::AddedCount && weapons == 56 + WikiItemFixtures::ClassWeaponCount && shields == 7 &&
        orbs == 1 && bodies == 16 && statsOnly == 39 && questItems == std::size(WikiItemFixtures::QuestTokens),
        "Placement audit missed an added category");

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
    // The Assassin's dagger is held in both hands, the Martial Artist's vambraces sit on both
    // forearms (left model Lit<code>); other classes and weapons keep the left hand free.
    // In town the daggers hang on Bip in07/in08 and the vambraces stay on the forearms (carry 0). The
    // attack bone is the left foot of the Archer, Atalanta, Assassin and Martial Artist, the head of the
    // Magician and Shaman.
    struct Dual
    {
        int job; DWORD code; const char* right; const char* left; unsigned carry; const char* back[2];
        const char* attack;
    };
    const Dual duals[] = {
        {JOBCODE_ASSASSIN, sinWD1 | sin01, szBipName_RightHand, "Bip weapon05", 1, {"Bip in07", "Bip in08"},
            szBipName_LFoot},
        {JOBCODE_MARTIALARTIST, sinWV1 | sin01, "Bip01 R Forearm", "Bip01 L Forearm", 0, {}, szBipName_LFoot},
        {JOBCODE_SHAMAN, sinWN1 | sin01, szBipName_RightHand, nullptr, 1, {}, szBipName_Head},
        {JOBCODE_MECHANICIAN, sinWD1 | sin01, szBipName_RightHand, nullptr, 1, {}, nullptr},
    };
    for (const auto& dual : duals)
    {
        const int index = GetSinItemNumFromCode(dual.code);
        Require(index >= 0, "Missing dual weapon control");
        CacheTool(sItem[index]);
        CacheTool(sItem[index], "Lit");
        actor->smCharInfo.JOB_CODE = dual.job;
        actor->BindModelSockets();
        Require(actor->SetTool(0, hvPOSI_RHAND) && actor->SetTool(0, hvPOSI_LHAND) &&
            actor->SetTool(dual.code, hvPOSI_RHAND), "Dual weapon request failed");
        Require(actor->dwItemSetting == dual.carry, "Dual weapon town carry");
        for (int side = 0; side < 2; ++side)
            Require(actor->DualBackSockets[side] ==
                (dual.back[side] ? model->model->FindNode(dual.back[side]) : smLib3d::NoIndex), "Dual weapon back bones");
        Require(actor->AttackSocket == (dual.attack ? model->model->FindNode(dual.attack) : smLib3d::NoIndex),
            "Attack bone");
        Require(actor->HvRightHand.dwItemCode == dual.code &&
            actor->HvRightHand.Socket == model->model->FindNode(dual.right), "Dual weapon right attachment");
        if (dual.left)
            Require(actor->HvLeftHand.dwItemCode == dual.code && actor->HvLeftHand.Model &&
                (actor->HvLeftHand.Model != actor->HvRightHand.Model) == (dual.job == JOBCODE_MARTIALARTIST) &&
                actor->HvLeftHand.Socket == model->model->FindNode(dual.left), "Dual weapon left copy");
        else
            Require(!actor->HvLeftHand.dwItemCode && !actor->HvLeftHand.Model, "Single weapon filled the left hand");
        Require(actor->SetTool(0, hvPOSI_RHAND) && !actor->HvLeftHand.dwItemCode && !actor->HvLeftHand.Model,
            "Removing a dual weapon left its copy behind");
    }
    actor->smCharInfo.JOB_CODE = JOBCODE_MECHANICIAN;
    actor->BindModelSockets();

    // The phantom offset is the clients' source matrix (RotateY 2250, then Translate 0,0,10) in smLib3d axes.
    smMATRIX source, rotation, move;
    smIdentityMatrix(rotation);
    smRotateYMatrix(rotation, 2250);
    smIdentityMatrix(move);
    smTranslateMatrix(move, 0, 0, 10);
    smMatrixMult(source, rotation, move);
    const std::int32_t* rows = &source._11;
    constexpr int axes[] = {0, 2, 1, 3};
    const smLib3d::Matrix offset = ShamanPhantomOffset();
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            Require(std::abs(offset(row, column) - rows[axes[column] * 4 + axes[row]] / double(fONE)) <= 1.0 / fONE,
                "Shaman phantom offset differs from the clients' matrix");

    actor->Close();
    std::cout << added << " added items audited; " << weapons << " weapons, " << shields
        << " shields, " << orbs << " orb, " << bodies << " body entries, " << statsOnly
        << " stat-only entries; " << claws << " claws and attachment controls passed.\n";
    return 0;
}
