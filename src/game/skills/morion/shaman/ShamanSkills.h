#pragma once

#include "game/skills/SkillTable.h"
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
