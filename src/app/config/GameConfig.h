#pragma once

#include "platform/Platform.h"
#include "core/GameUnits.h"

// Game configuration contract retained from the original smLib integration.
// This is process configuration, not serialized geometry; its integer widths
// deliberately follow the original 32-bit fields on every host architecture.
#define CONFIG_KEY_MONSTER_MAX 5
struct smCONFIG
{
	int WinMode;
	POINT ScreenSize;
	DWORD ScreenColorBit;

	int TextureQuality;
	int BGM_Mode;
	int NetworkQuality;
	int WeatherSwitch;

	char szFile_BackGround[2][64];
	char szFile_Menu[64];
	char szFile_Player[64];
	POINT Posi_Player;
	char szFile_Enemy[64];
	POINT Posi_Enemy;

	char szFile_Stage[64];
	POINT Posi_Stage;
	char szFile_StageObject[100][64];
	int StageObjCnt;
	int IsStageAniObject[100];

	int MapBright;
	int MapContrast;
	POINT3D MapLightVector;

	char szServerIP[32];
	DWORD dwServerPort;
	char szDataServerIP[32];
	DWORD dwDataServerPort;
	char szUserServerIP[32];
	DWORD dwUserServerPort;
	char szExtendServerIP[32];
	DWORD dwExtendServerPort;

	DWORD DebugMode;
	char szCmdOpenMonster[CONFIG_KEY_MONSTER_MAX][32];
	int CmdMonsterCount;
};

