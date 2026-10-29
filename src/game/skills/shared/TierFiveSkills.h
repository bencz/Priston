#pragma once

struct sSKILL;
class smCHAR;

// Client dispatch of the eight original classes' tier-5 skills (SkillSub, BeginSkill, EventSkill).
int IsTierFiveSkill( DWORD code );
int IsTierFivePlay( int play );
int OpenPlayTierFiveSkill( sSKILL *lpSkill );
int PlayTierFiveSkillAttack( sSKILL *lpSkill , smCHAR *lpChar );
int TierFiveSkillRange( sSKILL *lpSkill , int attackRange );
void BeginTierFiveSkill( smCHAR *lpChar , int skillCode );
int EventTierFiveSkill( smCHAR *lpChar );
void TierFivePartyMember( smCHAR *lpChar , int play , int point );
// Holy Benedic, Talaria or Third Anima given to the local player by the server or a party member; a running one is kept.
void TierFiveBuffGranted( int play , int point );
// Attack motion speed bonus (%) of a running Hyper Sonic with one of its weapons.
int TierFiveMotionSpeedPercent( DWORD weaponCode );
// The weapons of Hyper Sonic and Power Enhancement (axe, claw, hammer, spear, sword, bow, javelin).
bool TierFiveSpeedWeapon( DWORD code );
