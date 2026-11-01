#pragma once

#include "game/skills/SkillTable.h"

struct sSKILL;
class smCHAR;

// Client dispatch of the Martial Artist skills (SkillSub, BeginSkill, EventSkill).
int IsMartialArtistSkill( DWORD code );
int IsMartialArtistPlay( int play );
int OpenPlayMartialArtistSkill( sSKILL *lpSkill );
int MartialArtistSkillRange( sSKILL *lpSkill );
int PlayMartialArtistSkillAttack( sSKILL *lpSkill , smCHAR *lpChar );
void BeginMartialArtistSkill( smCHAR *lpChar , int skillCode );
int EventMartialArtistSkill( smCHAR *lpChar );
// Attack motion speed bonus (%) of an active Rage with a vambrace.
int MartialArtistMotionSpeedPercent( DWORD weaponCode );
// Draws a running buff (player) or War Cry (monster) from its kept-skill entry (smTRANSCODE_EFFECT_KEEPSKILL).
int KeepMartialArtistSkill( smCHAR *lpChar , DWORD play , int remainingMs );
void MartialArtistPartyMember( smCHAR *lpChar , int point );
// A stat raised by a running Hard Training (Strength, Agility or Spirit table).
int HardTrainingStat( int value , const int *percent );

int F_Low_Kick();
int F_Strength_Mastery();
int F_Double_Backspin_Blow();
int F_Hyper_Punch();
int F_Rage();
int F_Twister_Kick();
int F_Elbow_Rush();
int F_Stamina_Mastery();
int F_Deep_Breath();
int F_Tiger_Cannon();
int F_War_Cry();
int F_Leap_Smash();
int F_Barrage();
int F_Nerves_Of_Steel();
int F_Shoulder_Charge();
int F_Typhoon_Kick();
int F_Defense_Mastery();
int F_Hunting_Hawk();
int F_Line_Break();
int F_Hard_Training();
