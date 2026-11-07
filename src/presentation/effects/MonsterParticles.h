#pragma once

#include "platform/Types.h"

#include <vector>

class smCHAR;

// The particle scripts the ePT client plays for its later monsters (ePT BeginAttack 0x41e285, BeginSkill 0x41e3dd,
// EventSkill 0x426f06, EventAttack 0x43079b and the actor-info body setup 0x41befd).
namespace MonsterParticles
{
enum class Moment { AttackBegin, SkillBegin, SkillEvent, AttackEvent };
enum class Place { Self, Target };

struct Script
{
    DWORD Sound;
    Moment When;
    char Key;     // the motion's key code, 0 for any
    int Event;    // the motion's event count, 0 for any
    Place Where;
    bool NeedsTarget;
    const char *Name;
};

struct BodyScript
{
    DWORD Sound;
    const char *Bone;
    const char *Name;
};

struct DeathScript
{
    DWORD Sound;
    char Key;
    const char *Name;
};

const std::vector<Script> &Scripts();
const std::vector<BodyScript> &BodyScripts();
const std::vector<DeathScript> &DeathScripts();

std::vector<const Script *> Matching(DWORD sound, Moment when, char key, int event, bool hasTarget);
// A player's summoned Draxos, Greedy or Midranda strikes instead of playing the monster's scripts.
bool StrikesWhenSummoned(DWORD sound, Moment when);

void LoadScripts();
void Play(smCHAR *actor, Moment when);
void StartBody(smCHAR *actor);
// Once in the dying motion, as the ePT draw does (0x42034e).
void PlayDeath(smCHAR *actor);
}
