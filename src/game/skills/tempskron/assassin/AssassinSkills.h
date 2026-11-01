#pragma once

#include "game/skills/SkillTable.h"

struct sSKILL;
class smCHAR;

// Client dispatch of the Assassin skills (SkillSub, BeginSkill, EventSkill).
int IsAssassinSkill( DWORD code );
int OpenPlayAssassinSkill( sSKILL *lpSkill );
int AssassinSkillRange( sSKILL *lpSkill );
int PlayAssassinSkillAttack( sSKILL *lpSkill , smCHAR *lpChar );
void BeginAssassinSkill( smCHAR *lpChar , int skillCode );
int EventAssassinSkill( smCHAR *lpChar );
void AlasPartyMember( smCHAR *lpChar , int point );
// Extra evasion chance (%) from Attack Mastery; Alas is rolled on the server.
int AssassinExtraEvasion();
// Attack motion speed bonus (%) of an active Inpes with a dagger.
int AssassinMotionSpeedPercent( DWORD weaponCode );
// Draws another player's running buff from its kept-skill entry (smTRANSCODE_EFFECT_KEEPSKILL).
int KeepAssassinSkill( smCHAR *lpChar , DWORD play , int remainingMs );

int F_Stinger();
int F_Running_Hit();
int F_Dagger_Mastery();
int F_Wisp();
int F_Venom_Talon();
int F_Alas();
int F_Soul_Shock();
int F_Attack_Mastery();
int F_Sore_Sword();
int F_Beat_Up();
int F_Inpes();
int F_Blind();
int F_Frost_Wind();
int F_Fatal_Mastery();
int F_Pollution();
int F_Pasting_Shadow();
int F_Shadow_Bomb();
int F_Rising_Slash();
int F_Violent_Stab();
int F_Storm();

// Radius of Beat Up's shock wave around the target.
constexpr int Beat_Up_Range = 70;
