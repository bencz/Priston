#pragma once

#include "game/skills/SpellDamage.h"

struct sSKILL;
class smCHAR;

// Client dispatch of the Shaman skills (SkillSub, BeginSkill, EventSkill).
int IsShamanSkill( DWORD code );
int IsShamanPlay( int play );
int OpenPlayShamanSkill( sSKILL *lpSkill );
int PlayShamanSkillAttack( sSKILL *lpSkill , smCHAR *lpChar );
int ShamanSkillRange( sSKILL *lpSkill );
void BeginShamanSkill( smCHAR *lpChar , int skillCode );
int EventShamanSkill( smCHAR *lpChar );
void ShamanPartyMember( smCHAR *lpChar , int play , int point , int weaponMin , int weaponMax );
// Attack motion speed an active Advent Midranda adds (the original adds the table's value as is).
int ShamanMotionSpeedBonus();
// Draws another player's running buff from its kept-skill entry (smTRANSCODE_EFFECT_KEEPSKILL).
int KeepShamanSkill( smCHAR *lpChar , DWORD play , int remainingMs );

int F_Dark_Bolt();
int F_Dark_Wave();
int F_Curse_Lazy();
int F_Inner_Peace();
int F_Spiritual_Flare();
int F_Soul_Manacle();
int F_Chasing_Hunt();
int F_Advent_Migal();
int F_Rain_Maker();
int F_Land_Of_Ghost();
int F_Haunt();
int F_Scratch();
int F_Recall_BloodyKnight();
int F_Judgement();
int F_Advent_Midranda();
int F_Mourning_Of_Pray();
int F_Creed();
int F_Press_Of_Deity();
int F_Ghostly_Nail();
int F_High_Regeneration();

extern int Dark_Bolt_UseMana[10];
extern int Dark_Wave_UseMana[10];
extern int Curse_Lazy_UseMana[10];
extern int Spiritual_Flare_UseMana[10];
extern int Soul_Manacle_UseMana[10];
extern int Chasing_Hunt_UseMana[10];
extern int Advent_Migal_UseMana[10];
extern int Rain_Maker_UseMana[10];
extern int Land_Of_Ghost_UseMana[10];
extern int Haunt_UseMana[10];
extern int Scratch_UseMana[10];
extern int Recall_BloodyKnight_UseMana[10];
extern int Judgement_UseMana[10];
extern int Advent_Midranda_UseMana[10];
extern int Mourning_Of_Pray_UseMana[10];
extern SPELL_DAMAGE Dark_Bolt_Damage[10];
extern int Dark_Bolt_Range[10];
extern SPELL_DAMAGE Dark_Wave_Damage[10];
extern int Dark_Wave_Range[10];
extern int Dark_Wave_Area[10];
extern int Curse_Lazy_Speed[10];
extern int Curse_Lazy_Area[10];
extern int Curse_Lazy_Time[10];
extern int Inner_Peace_Mana[10];
extern SPELL_DAMAGE Spiritual_Flare_Damage[10];
extern int Spiritual_Flare_Range[10];
extern int Spiritual_Flare_Area[10];
extern int Soul_Manacle_Time[10];
extern int Chasing_Hunt_Range[10];
extern int Chasing_Hunt_Time[10];
extern int Advent_Migal_Damage[10];
extern int Advent_Migal_Time[10];
extern int Rain_Maker_Absorb[10];
extern int Rain_Maker_ManaLoss[10];
extern int Rain_Maker_Time[10];
extern SPELL_DAMAGE Land_Of_Ghost_Damage[10];
extern int Land_Of_Ghost_Area[10];
extern int Haunt_Damage[10][2];
extern int Haunt_LifeAbsorb[10];
extern SPELL_DAMAGE Scratch_Damage[10];
extern int Bloody_Knight_Damage[10][2];
extern int Bloody_Knight_Hit[10];
extern int Bloody_Knight_Defense[10];
extern int Bloody_Knight_Life[10];
extern SPELL_DAMAGE Judgement_Damage[10];
extern int Judgement_Range[10];
extern int Advent_Midranda_Speed[10];
extern int Advent_Midranda_Time[10];
extern SPELL_DAMAGE Mourning_Of_Pray_Damage[10];
extern int Mourning_Of_Pray_Area[10];
extern int Creed_UseMana[10];
extern int Creed_Time[10];
extern int Creed_Mana[10];
extern int Creed_Stamina[10];
extern int Press_Of_Deity_UseMana[10];
extern int Press_Of_Deity_Range[10];
extern SPELL_DAMAGE Press_Of_Deity_Damage[10];
extern int Ghostly_Nail_UseMana[10];
extern SPELL_DAMAGE Ghostly_Nail_Damage[10];
extern int High_Regeneration_Life[10];
