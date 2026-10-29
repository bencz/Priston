#include "game/quests/ChangeJob5Quest.h"

#include "game/skills/SkillSlots.h"

#include <algorithm>

namespace Priston::ChangeJob5Quest
{
int HuntIndex( int state )
{
	if ( state<STATE_HUNT1 || state>STATE_HUNT3_DONE ) return -1;
	return (state-STATE_HUNT1)/2;
}

bool IsHunting( int state )
{
	return state==STATE_HUNT1 || state==STATE_HUNT2 || state==STATE_HUNT3;
}

bool IsHuntMonster( int hunt , int monsterCode )
{
	if ( hunt<0 || hunt>=HUNT_COUNT ) return false;
	const int *choices = HUNT_MONSTERS[hunt];
	return std::find( choices , choices+HUNT_CHOICES , monsterCode )!=choices+HUNT_CHOICES;
}

int NextHuntState( int state )
{
	switch ( state ) {
		case STATE_NONE:		return STATE_HUNT1;
		case STATE_HUNT1_DONE:	return STATE_HUNT2;
		case STATE_HUNT2_DONE:	return STATE_HUNT3;
	}
	return 0;
}

bool CountsKill( const Progress &progress , int monsterCode )
{
	return IsHunting( progress.State ) && progress.Kills<HUNT_KILLS && monsterCode==progress.MonsterCode;
}

bool HuntComplete( const Progress &progress )
{
	return IsHunting( progress.State ) && progress.Kills>=HUNT_KILLS;
}

bool CanStart( int level , int changeJob , const std::uint8_t *skillPoints )
{
	if ( level<REQUIRED_LEVEL || changeJob!=REQUIRED_CHANGE_JOB ) return false;
	const int learnable = SkillSlotsForChangeJob( REQUIRED_CHANGE_JOB )-1;
	return std::all_of( skillPoints , skillPoints+learnable , []( std::uint8_t points ) { return points>0; } );
}

Progress Restore( const Progress &saved )
{
	Progress progress{};
	if ( saved.State<STATE_NONE || saved.State>STATE_GEM ) return progress;

	progress.State = saved.State==STATE_FIGHTING ? STATE_SEEK_HOSEAN : saved.State;
	if ( IsHunting( progress.State ) ) {
		if ( !IsHuntMonster( HuntIndex( progress.State ) , saved.MonsterCode ) || saved.SecondsLeft<=0 ) {
			// A hunt that can not go on is a hunt that ran out of time.
			progress.State--;
			return progress;
		}
		progress.MonsterCode = saved.MonsterCode;
		progress.Kills = std::clamp( saved.Kills , 0 , HUNT_KILLS );
		progress.SecondsLeft = std::min( saved.SecondsLeft , HUNT_SECONDS );
	}
	return progress;
}
} // namespace Priston::ChangeJob5Quest
