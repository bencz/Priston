#pragma once

#include <windows.h>

class smCHAR;
class rsPLAYINFO;

// Existing policy constants and borrowed state; storage remains in character.cpp.
#define DISP_DAMAGE
#define		SUCCUBUS_CURSE_TIME		10
#define		PKMODE_ABSORB			30
#define	AGING_SUB_LEVEL	10

extern BYTE VRKeyBuff[256];
extern int MouseButton[3];
extern DWORD dwPlayServTime;
extern int SkillEventDamageCount;
extern int SkillShadowMasterEvent[9][7];
extern DWORD Ptect_RestartCounter;
extern DWORD Ptect_RestartMask;

int GetDistanceDbl(int x1, int z1, int x2, int z2);
int CheckLocateBox(int x1, int y1, int z1, int x2, int y2, int z2, int size);
int GetResistancePower(int power, int ResCode);
int rsDisplayDamgeToClient(rsPLAYINFO* lpPlayInfo, char* szDmgMsg);
smCHAR* rsOpenSubMonster(smCHAR* lpMainChar, DWORD dwCharSoundCode, int x, int y, int z, int MaxFlag,
    int PreferredLevel = 0);
int rsGetMonCountFlag(smCHAR* lpChar);
int rsSendTransSkillAttack(smCHAR* lpChar, rsPLAYINFO* lpPlayInfo);
int rsProcessAttack_SkillHolyReflection(rsPLAYINFO* lpPlayInfo, smCHAR* lpChar);
smCHAR* rsFindAroundMonster(smCHAR* lpChar, int RoundDist);
smCHAR* rsSkillDamage_AroundMonster(smCHAR* lpChar);
smCHAR* rsSkillMonster_AroundMonster(smCHAR* lpChar, int RoundDist);
