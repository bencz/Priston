#pragma once

#include <cstdint>

// Game INI/INX metadata. These records are independent of model geometry.
#define MOTION_LIST_MAX			32
#define MOTION_INFO_MAX			512




// Extended INX records reserve 104 bytes for 52 little-endian item indices.
#define	MOTION_TOOL_MAX			52


#define	MOTION_SKIL_MAX			8







#define NPC_MOTION_INFO_MAX		 30
#define TALK_MOTION_INFO_MAX	 30




#define TALK_MOTION_FILE_MAX	 2
#define TALK_MOTION_FILE		 0
#define FACIAL_MOTION_FILE		 1


struct smMOTIONINFO
{
	std::uint32_t	State;



	std::uint32_t	MotionKeyWord_1;
	std::uint32_t	StartFrame;
	std::uint32_t	MotionKeyWord_2;
	std::uint32_t	EndFrame;


	std::uint32_t	EventFrame[4];

	std::int32_t		ItemCodeCount;
	std::uint16_t	ItemCodeList[MOTION_TOOL_MAX];
	std::uint32_t	dwJobCodeBit;
	std::uint8_t	SkillCodeList[MOTION_SKIL_MAX];


	std::int32_t		MapPosition;

	std::uint32_t	Repeat;
	char	KeyCode;
	std::int32_t		MotionFrame;
};

struct _MODELGROUP
{
	std::int32_t ModelNameCnt;
	char szModelName[4][16];
};

struct smMODELINFO
{
	char szModelFile[64];
	char szMotionFile[64];
	char szSubModelFile[64];

	_MODELGROUP	HighModel;
	_MODELGROUP	DefaultModel;
	_MODELGROUP	LowModel;

	smMOTIONINFO MotionInfo[MOTION_INFO_MAX];
	std::uint32_t MotionCount;

	std::uint32_t FileTypeKeyWord;
	std::uint32_t LinkFileKeyWord;

	char szLinkFile[64];

	char szTalkLinkFile[64];
	char szTalkMotionFile[64];
	smMOTIONINFO TalkMotionInfo[TALK_MOTION_INFO_MAX];
	std::uint32_t TalkMotionCount;

	std::int32_t	NpcMotionRate[NPC_MOTION_INFO_MAX];
	std::int32_t	NpcMotionRateCnt[100];

	std::int32_t	TalkMotionRate[TALK_MOTION_INFO_MAX];
	std::int32_t	TalkMotionRateCnt[TALK_MOTION_FILE_MAX][100];

};





// Reads a game INI/INX metadata graph; preserves the fixed-width INX layout.
int smModelDecode(char *path, smMODELINFO *result);

// Current game animation interval, in 4800-Hz ticks.
struct SMotionStEndInfo
{
	std::uint32_t	StartFrame;
	std::uint32_t	EndFrame;
};


