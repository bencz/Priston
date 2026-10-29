#pragma once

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

extern int Stinger_UseMana[10];
extern int Running_Hit_UseMana[10];
extern int Wisp_UseMana[10];
extern int Venom_Talon_UseMana[10];
extern int Alas_UseMana[10];
extern int Soul_Shock_UseMana[10];
extern int Sore_Sword_UseMana[10];
extern int Beat_Up_UseMana[10];
extern int Inpes_UseMana[10];
extern int Blind_UseMana[10];
extern int Frost_Wind_UseMana[10];
extern int Pollution_UseMana[10];
extern int Pasting_Shadow_UseMana[10];
extern int Stinger_Damage[10][2];
extern int Running_Hit_Damage[10];
extern int Dagger_Mastery_Damage[10];
extern int Wisp_Damage[10];
extern int Wisp_Range[10];
extern int Wisp_Time[10];
extern int Venom_Talon_Damage[10];
extern int Alas_Evasion[10];
extern int Alas_Time[10];
extern int Soul_Shock_Range[10];
extern int Soul_Shock_Time[10];
extern int Attack_Mastery_Accuracy[10];
extern int Attack_Mastery_Evasion[10];
extern int Sore_Sword_Damage[10];
extern int Beat_Up_Damage[10];
// Radius of Beat Up's shock wave around the target.
constexpr int Beat_Up_Range = 70;
extern int Inpes_Speed[10];
extern int Inpes_Time[10];
extern int Blind_Damage[10];
extern int Blind_Sight[10];
extern int Blind_Time[10];
extern int Frost_Wind_Damage[10];
extern int Fatal_Mastery_Critical[10];
extern int Pollution_Damage[10][2];
extern int Pollution_Hits[10];
extern int Pollution_Time[10];
extern int Pollution_Range[10];
extern int Pasting_Shadow_Damage[10];
extern int Shadow_Bomb_UseMana[10];
extern int Shadow_Bomb_Range[10];
extern int Shadow_Bomb_Damage[10][2];
extern int Shadow_Bomb_MaxHits[10];
extern int Rising_Slash_UseMana[10];
extern int Rising_Slash_Damage[10];
extern int Violent_Stab_UseMana[10];
extern int Violent_Stab_Damage[10];
extern int Storm_UseMana[10];
extern int Storm_Damage[10];
