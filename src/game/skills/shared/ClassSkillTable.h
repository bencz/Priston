#pragma once

#include <cstddef>

// Shared by the new classes' skill modules (Assassin, Shaman, Martial Artist): their casts' motion speed, which
// motion events run a skill's action, and lookups in their skill tables (rows with Code and Play).
namespace ClassSkillTable
{
constexpr int CastMotionSpeed = 70;

// Bit n: the action runs on motion event n+1.
constexpr int Event1 = 1, Event2 = 2, Events12 = 3, Events123 = 7, Events1234 = 15;

inline bool ActsOnEvent( int actionEvents , int motionEvent )
{
	return motionEvent>=1 && motionEvent<=4 && (actionEvents & (1<<(motionEvent-1)));
}

template<class Skill, std::size_t N>
const Skill *FindByCode( const Skill (&table)[N] , DWORD code )
{
	for ( const auto &skill : table )
		if ( skill.Code==code ) return &skill;
	return nullptr;
}

template<class Skill, std::size_t N>
const Skill *FindByPlay( const Skill (&table)[N] , int play )
{
	for ( const auto &skill : table )
		if ( skill.Play==play ) return &skill;
	return nullptr;
}
}
