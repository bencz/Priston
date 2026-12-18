#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "core/Random.h"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require( bool condition , const std::string &message )
{
	if ( !condition ) throw std::runtime_error( message );
}

// CP949 keys of a monster definition.
const std::string NAME = "*\xC0\xCC\xB8\xA7";
const std::string ROLLS = "*\xBE\xC6\xC0\xCC\xC5\xDB\xC4\xAB\xBF\xEE\xC5\xCD";
const std::string DROP = "*\xBE\xC6\xC0\xCC\xC5\xDB";
const std::string NOTHING = "\xBE\xF8\xC0\xBD";
const std::string GOLD = "\xB5\xB7";
const std::string GOLD_ON_DEATH = "*\xB0\xF1\xB5\xE5";
const std::string PLUS_ITEM = "*\xC3\xDF\xB0\xA1\xBE\xC6\xC0\xCC\xC5\xDB";

// A drop line keeps its whole weight among the items the catalogue knows; a line none of whose items it knows weighs
// nothing instead of an invisible chance of nothing. *gold (*goldeu) is gold on death on top of the table.
void TestDropWeights()
{
	char file[] = "drop-weights.inf";
	const std::string text = NAME + "\t\"test\"\r\n" + ROLLS + "\t1\r\n" +
		DROP + "\t1000\t" + NOTHING + "\r\n" +
		DROP + "\t3000\t" + GOLD + "\t100 200\r\n" +
		DROP + "\t1001\twa101 da101 xx999\r\n" +
		DROP + "\t500\txx998 xx997\r\n" +
		GOLD_ON_DEATH + "\t100 200 50\r\n";
	if ( FILE *out = fopen( file , "wb" ) ) {
		fwrite( text.data() , 1 , text.size() , out );
		fclose( out );
	}
	auto character = std::make_unique<smCHAR_INFO>();
	auto monster = std::make_unique<smCHAR_MONSTER_INFO>();
	const int decoded = smCharDecode( file , character.get() , monster.get() );
	std::remove( file );
	Require( decoded!=0 , "the monster did not decode" );
	Require( monster->FallItemMax==1 && monster->FallItemCount==4 , "the drop lines were not read" );
	Require( monster->FallItemPerMax==1000+3000+1001 , "weight without an item counts in the roll: " +
		std::to_string( monster->FallItemPerMax ) );
	Require( monster->FallItems[2].dwItemCode==( sinWA1|sin01 ) && monster->FallItems[2].Percentage==501 &&
		monster->FallItems[3].dwItemCode==( sinDA1|sin01 ) && monster->FallItems[3].Percentage==500 ,
		"a line's weight was not shared by its known items" );
	Require( monster->GoldMin==100 && monster->GoldMax==200 && monster->GoldPercent==50 , "the gold on death was not read" );
}

// A monster holds FALLITEM2_MAX extra drops; a line past them changes nothing else of the monster.
void TestExtraDropLines()
{
	char file[] = "extra-drops.inf";
	const std::string text = NAME + "\t\"test\"\r\n" + GOLD_ON_DEATH + "\t100 200 50\r\n" +
		PLUS_ITEM + "\t10\twa101\r\n" + PLUS_ITEM + "\t20\tda101\r\n" + PLUS_ITEM + "\t30\twa101\r\n" +
		PLUS_ITEM + "\t777\tda101\r\n";
	if ( FILE *out = fopen( file , "wb" ) ) {
		fwrite( text.data() , 1 , text.size() , out );
		fclose( out );
	}
	auto character = std::make_unique<smCHAR_INFO>();
	auto monster = std::make_unique<smCHAR_MONSTER_INFO>();
	const int decoded = smCharDecode( file , character.get() , monster.get() );
	std::remove( file );
	Require( decoded!=0 , "the monster did not decode" );
	Require( monster->FallItemPlusCount==FALLITEM2_MAX && monster->FallItems_Plus[2].Percentage==30 &&
		monster->FallItems_Plus[2].dwItemCode==( sinWA1|sin01 ) , "the extra drop lines were not read" );
	Require( monster->GoldMin==100 && monster->GoldMax==200 && monster->GoldPercent==50 ,
		"an extra drop line past the limit overwrote the gold on death" );
}

// The drop and gold rolls are uniform over their whole range on every platform.
void TestRolls()
{
	int seen[10] = {};
	for ( int draw=0;draw<20000;draw++ ) {
		const int value = Priston::Random::Below( 10 );
		Require( value>=0 && value<10 , "a roll left its range" );
		seen[value]++;
	}
	Require( *std::min_element( std::begin( seen ) , std::end( seen ) )>1700 &&
		*std::max_element( std::begin( seen ) , std::end( seen ) )<2300 , "the roll is not uniform" );
	Require( Priston::Random::Below( 0 )==0 && Priston::Random::Below( -5 )==0 , "an empty range rolled a value" );
	// A seed repeats the rolls that follow it.
	int first[8];
	Priston::Random::Seed( 7 );
	for ( int &value : first ) value = Priston::Random::Below( 1000 );
	Priston::Random::Seed( 7 );
	for ( int value : first ) Require( Priston::Random::Below( 1000 )==value , "a seed did not repeat its rolls" );
	int largest = 0;
	for ( int draw=0;draw<200;draw++ ) {
		const int gold = GetRandomPos( 1 , 100000 );
		Require( gold>=1 && gold<=100000 , "gold left its range" );
		largest = std::max( largest , gold );
	}
	Require( largest>32767 , "gold never passes 32767, the 15-bit rand() limit" );
	for ( int draw=0;draw<50;draw++ ) {
		const int reversed = GetRandomPos( 10 , 5 );
		Require( reversed>=10 && reversed<=13 , "a reversed range left the values GetTopPos allows" );
	}
	Require( GetRandomPos( 11 , 10 )==10 , "a range whose minimum is its maximum plus one is not its maximum" );
}
} // namespace

int RunDropTableTests()
{
	TestDropWeights();
	TestExtraDropLines();
	TestRolls();
	std::cout << "Drop lines keep their weight and the rolls are uniform.\n";
	return 0;
}
