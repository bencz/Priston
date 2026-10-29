#pragma once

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

extern int Low_Kick_UseMana[10];
extern int Double_Backspin_Blow_UseMana[10];
extern int Hyper_Punch_UseMana[10];
extern int Rage_UseMana[10];
extern int Twister_Kick_UseMana[10];
extern int Elbow_Rush_UseMana[10];
extern int Deep_Breath_UseMana[10];
extern int Tiger_Cannon_UseMana[10];
extern int War_Cry_UseMana[10];
extern int Leap_Smash_UseMana[10];
extern int Barrage_UseMana[10];
extern int Nerves_Of_Steel_UseMana[10];
extern int Shoulder_Charge_UseMana[10];
extern int Typhoon_Kick_UseMana[10];
extern int Low_Kick_Damage[10][2];
extern int Strength_Mastery_Damage[10];
extern int Double_Backspin_Blow_Damage[10];
extern int Hyper_Punch_Damage[10];
extern int Hyper_Punch_Accuracy[10];
extern int Rage_Time[10];
extern int Rage_Speed[10];
extern int Twister_Kick_Damage[10];
extern int Twister_Kick_Critical[10];
extern int Elbow_Rush_Damage[10];
extern int Stamina_Mastery_Stamina[10];
extern int Stamina_Mastery_Accuracy[10];
extern int Deep_Breath_Time[10];
extern int Deep_Breath_Life[10];
extern int Tiger_Cannon_Damage[10];
extern int War_Cry_Time[10];
extern int War_Cry_Range[10];
extern int War_Cry_Damage[10];
extern int War_Cry_Critical[10];
extern int Leap_Smash_Damage[10];
extern int Barrage_Damage[10];
extern int Nerves_Of_Steel_Time[10];
extern int Nerves_Of_Steel_Defense[10];
extern int Nerves_Of_Steel_Absorb[10];
extern int Shoulder_Charge_Damage[10];
extern int Shoulder_Charge_Critical[10];
extern int Typhoon_Kick_Damage[10];
extern int Typhoon_Kick_Accuracy[10];
extern int Defense_Mastery_Defense[10];
extern int Hunting_Hawk_UseMana[10];
extern int Hunting_Hawk_Damage[10];
extern int Line_Break_UseMana[10];
extern int Line_Break_Rate[10];
extern int Line_Break_Damage[10][2];
extern int Line_Break_MaxHits[10];
extern int Line_Break_Range[10];
extern int Hard_Training_UseMana[10];
extern int Hard_Training_Strength[10];
extern int Hard_Training_Agility[10];
extern int Hard_Training_Spirit[10];
extern int Hard_Training_Range[10];
extern int Hard_Training_Time[10];
