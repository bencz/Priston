#include "game/actors/AnimationItems.h"
#include "game/skills/AnimationSkillCatalog.h"
#include "common.h"

#include "smLib3d/smd3d.h"
#include "network/transport/smwsock.h"

#include "game/actors/character.h"
#include "Sound/Dxwav.h"
#include "presentation/effects/particle.h"
#include "app/config/fileread.h"
#include "app/playmain.h"
#include "presentation/ui/drawing/drawsub.h"
#include "network/dispatch/netplay.h"
#include "game/world/field.h"
#include "app/HoLinkHeader.h"
#include "app/sinLinkHeader.h"

#include "presentation/audio/effectsnd.h"
#include "game/world/playsub.h"
#include "game/skills/SkillSub.h"
#include "Language/language.h"

#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"

#include "game/combat/damage.h"
#include "Server/svr_Damage.h"
#include "Server/onserver.h"
#include "presentation/ui/maps/FullZoomMap.h"		// pluto Try to not open the map when he died

#include "game/actors/ActorInternalState.h"

int AnimObjectTree( smOBJ3D *tObj , int frame , int ax, int ay, int az )
{
	smOBJ3D *ObjList[32];
	smOBJ3D *obj;
	int ObjCnt;
	int cnt;

	ObjCnt = 0;
	obj = tObj;

	while(1) {
		ObjList[ ObjCnt++ ] = obj;
		if ( !obj->pParent ) break;
		obj = obj->pParent;
	}

	for( cnt=ObjCnt-1 ; cnt>=0; cnt-- ) {
		ObjList[ cnt ]->TmAnimation( frame , ax , ay , az );
	}

	return TRUE;
}

int smCHAR::SetDinaPattern( smDPAT	*lpDPat )
{

	//######################################################################################
	//작 성 자 : 오 영 석
	TalkPattern = NULL;	
	TalkFrame = TalkSoundSum = 0;
	lpTalkModelParent = NULL;
	lpTalkMotionInfo = NULL;

	if( smConfig.DebugMode )
	{
		Debug_TalkZoomMode = 0;
		Debug_TalkRepeatMode = 0;
		Debug_TalkRepeatModeType = -1;
	}
	//######################################################################################

	lpDinaPattern = lpDPat;
	smMotionInfo = lpDinaPattern->lpModelInfo;
	SetPattern( lpDPat->Pat );

	SetMotionFromCode( CHRMOTION_STATE_STAND );	

	return TRUE;
}

int smCHAR::SetDinaPattern2( smDPAT	*lpDPat )
{
	lpDinaPattern2 = lpDPat;

	if ( lpDinaPattern2 ) {
		smMotionInfo2 = lpDinaPattern2->lpModelInfo;
		SetPattern2( lpDPat->Pat );

		if ( Pattern->TmParent==Pattern2->TmParent ) {
			AnimDispMode = 0;				//같이 출력
			PatDispMode =DISP_MODE_PATMAIN|DISP_MODE_PATSUB;
		}
		else {
			AnimDispMode = 1;				//하나씩 출력
			PatDispMode =DISP_MODE_PATMAIN;
		}
	}
	else {
		AnimDispMode = 0;				//같이 출력
		PatDispMode =DISP_MODE_PATMAIN;
		SetPattern2( 0 );
	}

	//######################################################################################
	//작 성 자 : 오 영 석
	if( lpDinaPattern->lpTalkLink )
	{
        PatDispMode |= DISP_MODE_PATTALK;
		TalkPattern = lpDinaPattern->lpTalkLink->Pat;
	}
	else if( lpDinaPattern2 && lpDinaPattern2->lpTalkLink )
	{
		PatDispMode |= DISP_MODE_PATTALK;
		TalkPattern = lpDinaPattern2->lpTalkLink->Pat;
	}

	if( TalkPattern && (PatDispMode & DISP_MODE_PATTALK) )
	{
		if( smMotionInfo->szTalkLinkFile[0] )
			lpTalkModelParent = smMotionInfo;
		else if( smMotionInfo2 && smMotionInfo2->szTalkLinkFile[0] )
			lpTalkModelParent = smMotionInfo2;
		else
		{
			// 에러 처리. 작동되지 않게끔.
			PatDispMode &= (~DISP_MODE_PATTALK);
			TalkPattern = NULL;
		}
	}
	//######################################################################################

	return TRUE;
}

int smCHAR::ChangeMotion( int Motion , int DpMode )
{

	if ( DpMode ) {
		//다중 모델일 경우 움직임 선택
		if ( MotionSelectFrame ) {
			MotionInfo = &smMotionInfo2->MotionInfo[ Motion ];
			PatDispMode = DISP_MODE_PATSUB;
		}
		else {
			MotionInfo = &smMotionInfo->MotionInfo[ Motion ];
			PatDispMode = DISP_MODE_PATMAIN;
		}
	}
	else {
		//기본 모델 움직임으로 설정
		if ( AnimDispMode )
			PatDispMode = DISP_MODE_PATMAIN;

		MotionInfo = &smMotionInfo->MotionInfo[ Motion ];
		MotionSelectFrame = 0;
	}

	frame = MotionInfo->StartFrame*160;
	action	=	Motion;
	FrameCounter = 0;

	AttackSkil = 0;
	HideWeapon = 0;
	MotionLoop = 0;

	dwEventFrameExt[0] = 0;
	dwEventFrameExt[1] = 0;
	dwEventFrameExt[2] = 0;
	dwEventFrameExt[3] = 0;

	//######################################################################################
	//작 성 자 : 오 영 석
	FrameInfo.StartFrame = frame;
	FrameInfo.EndFrame = MotionInfo->EndFrame*160;
	//######################################################################################

	return TRUE;
}

int smCHAR::AutoChangeTalkMotion( int TalkModeType )
{
	if( TalkPattern == NULL )
		return 0;

	int TalkCnt = 0;
	if( lpTalkModelParent->TalkMotionRate[ CHRMOTION_EXT ] )
	{
		TalkCnt = rand() % 100;
		TalkCnt = lpTalkModelParent->TalkMotionRateCnt[ TalkModeType ][ TalkCnt ];
	}
	else
		TalkCnt = rand() % lpTalkModelParent->TalkMotionCount;

	lpTalkMotionInfo = &lpTalkModelParent->TalkMotionInfo[ TalkCnt ];
	TalkFrame = lpTalkMotionInfo->StartFrame * 160;

	return 1;
}

int smCHAR::FindMotionCountFromCode( DWORD MotionCode )
{
    if (!smMotionInfo || smMotionInfo->MotionCount > MOTION_INFO_MAX) return 0;
	int cnt;
	int FindCnt =0;

	for(cnt=0;cnt<(int)smMotionInfo->MotionCount;cnt++) {
		if ( smMotionInfo->MotionInfo[ cnt ].State == MotionCode ) {
			FindCnt++;
		}
	}

	return FindCnt;
}

int smCHAR::SetMotionFromCode( DWORD MotionCode )
{
	// A failed model load has no animation table to select from.
	if (!smMotionInfo || smMotionInfo->MotionCount > MOTION_INFO_MAX)
		return FALSE;
	int cnt, cnt2, itcnt;
	int FoundNum[64];
	int FindCnt;

	int FoundNum2[64];
	int FindCnt2;
	int StageVillage;
	DWORD	dwActItemCode;
	int	atSkill = 0;
	int	skillCode;

	DWORD	dwJobCodeMask;

	DWORD dwFindCode;

	smMODELINFO	*lpMotionInfo;

	if (smCharInfo.JOB_CODE && smCharInfo.JOB_CODE<16)
		dwJobCodeMask = BitMaskJobNames[smCharInfo.JOB_CODE - 1].dwBitMask;
	else
		dwJobCodeMask = 0;


	FindCnt = 0;
	FindCnt2 = 0;
	MotionSelectFrame = 0;

	dwActItemCode = Priston::Game::AnimationWeaponCode(dwActionItemCode);

	if (OnStageField >= 0) {
		if (StageField[OnStageField]->State == FIELD_STATE_VILLAGE) {
			StageVillage = 1;
			dwActItemCode = 0;
		}
		else
			StageVillage = 2;
	}
	else {
#ifdef _W_SERVER
		StageVillage = 3;
#else
		if (GameMode == 1) StageVillage = 1;
		else StageVillage = 3;
#endif
	}


	lpMotionInfo = smMotionInfo;

	if (MotionCode == CHRMOTION_STATE_SKILL && AttackSkil) {
		atSkill = AttackSkil;
	}

	for (cnt = 0; cnt<(int)smMotionInfo->MotionCount; cnt++) {
		//각종 조건에 맞는 모션을 찾는다 ( 동작/맵위치/직업 등을 고려 )
		if (smMotionInfo->MotionInfo[cnt].State == MotionCode &&
			(!smMotionInfo->MotionInfo[cnt].MapPosition || (smMotionInfo->MotionInfo[cnt].MapPosition&StageVillage)) &&
			(!smMotionInfo->MotionInfo[cnt].dwJobCodeBit || !dwJobCodeMask ||
			(smMotionInfo->MotionInfo[cnt].dwJobCodeBit&dwJobCodeMask))) {

			if (atSkill) {
				//스킬 모션일 경우
				skillCode = atSkill & 0xFF;
				if (Priston::Game::MotionSupportsSkill(smMotionInfo->MotionInfo[cnt], skillCode)) {
					//스킬 검색 성공
					FoundNum[FindCnt++] = cnt;
					if (FindCnt >= 32) break;
				}
			}
			else {
				FoundNum[FindCnt++] = cnt;
				if (FindCnt >= 32) break;
			}
		}
	}


	if (FindCnt == 0 && AnimDispMode && lpDinaPattern2 && smMotionInfo2 &&
		smMotionInfo2->MotionCount <= MOTION_INFO_MAX) {
		//2차 모델에서 정보를 찾음
		for (cnt = 0; cnt<(int)smMotionInfo2->MotionCount; cnt++) {
			if (smMotionInfo2->MotionInfo[cnt].State == MotionCode &&
				(!smMotionInfo2->MotionInfo[cnt].MapPosition || (smMotionInfo2->MotionInfo[cnt].MapPosition&StageVillage)) &&
                (!smMotionInfo2->MotionInfo[cnt].dwJobCodeBit || !dwJobCodeMask ||
                    (smMotionInfo2->MotionInfo[cnt].dwJobCodeBit & dwJobCodeMask)) &&
                (!atSkill || Priston::Game::MotionSupportsSkill(smMotionInfo2->MotionInfo[cnt], atSkill & 0xFF))) {
				FoundNum[FindCnt++] = cnt;
				if (FindCnt >= 32) break;
			}
		}

		if (FindCnt) {
			MotionSelectFrame = 1;
			lpMotionInfo = smMotionInfo2;
		}
	}

	for (cnt = 0; cnt<FindCnt; cnt++) {
		itcnt = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeCount;
		if (itcnt == 0) {
			FoundNum2[FindCnt2++] = FoundNum[cnt];
		}
		else if (itcnt > 0 && itcnt <= MOTION_TOOL_MAX) {
			if (dwActItemCode) {
				for (cnt2 = 0; cnt2<itcnt; cnt2++) {
					dwFindCode = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeList[cnt2];
					if (dwFindCode < MAX_ITEM && dwActItemCode == sItem[dwFindCode].CODE) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
			else {
				for (cnt2 = 0; cnt2<itcnt; cnt2++) {
					dwFindCode = lpMotionInfo->MotionInfo[FoundNum[cnt]].ItemCodeList[cnt2];
					if (dwFindCode == Priston::Game::UnarmedMotionItem) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
		}
	}

	// An item added after this INX was authored can use an animation from
	// the same weapon family and handedness.
	if (FindCnt2 == 0 && dwActItemCode) {
		const int activeItem = GetSinItemNumFromCode(dwActItemCode);
		if (activeItem >= 0) {
			for (cnt = 0; cnt < FindCnt; cnt++) {
				const smMOTIONINFO &motion = lpMotionInfo->MotionInfo[FoundNum[cnt]];
				if (motion.ItemCodeCount <= 0 || motion.ItemCodeCount > MOTION_TOOL_MAX)
					continue;
				for (cnt2 = 0; cnt2 < motion.ItemCodeCount; cnt2++) {
					dwFindCode = motion.ItemCodeList[cnt2];
					if (dwFindCode < MAX_ITEM && sItem[dwFindCode].CODE &&
						(sItem[dwFindCode].CODE & sinITEM_MASK2) == (dwActItemCode & sinITEM_MASK2) &&
						sItem[dwFindCode].Class == sItem[activeItem].Class &&
						sItem[dwFindCode].WeaponClass == sItem[activeItem].WeaponClass) {
						FoundNum2[FindCnt2++] = FoundNum[cnt];
						break;
					}
				}
			}
		}
	}

	// Equipped normal attacks must match a weapon filter; do not turn an
	// unresolved weapon into a punch or an arbitrary first attack.
	const bool equippedAttack = MotionCode == CHRMOTION_STATE_ATTACK && dwActItemCode != 0;
	if (FindCnt2 == 0 && !equippedAttack) {
		for (cnt = 0; cnt < FindCnt; cnt++) {
			const smMOTIONINFO &motion = lpMotionInfo->MotionInfo[FoundNum[cnt]];
			if (motion.ItemCodeCount <= 0 || motion.ItemCodeCount > MOTION_TOOL_MAX)
				continue;
			for (cnt2 = 0; cnt2 < motion.ItemCodeCount; cnt2++) {
				if (motion.ItemCodeList[cnt2] == Priston::Game::UnarmedMotionItem) {
					FoundNum2[FindCnt2++] = FoundNum[cnt];
					break;
				}
			}
		}
	}
	if (FindCnt2 == 0 && FindCnt > 0 && !equippedAttack)
		FoundNum2[FindCnt2++] = FoundNum[0];
	if (FindCnt2 == 0)
		return FALSE;

	//FoundNum2[0] = 115;FindCnt2=1;

	if (FindCnt2 == 1) {
		ChangeMotion(FoundNum2[0], AnimDispMode);
	}
	else {
		if (FindCnt2) {
			ChangeMotion(FoundNum2[(rand() % FindCnt2)], AnimDispMode);
		}
	}

	if (atSkill) {
		AttackSkil = atSkill;
	}

	return FindCnt;
}

int smCHAR::FindActionFromFrame( int sframe )
{
	DWORD cnt;
	DWORD compFrame;

	compFrame = sframe / 160;

	for( cnt=0;cnt<smMotionInfo->MotionCount;cnt++) {
		if ( smMotionInfo->MotionInfo[ cnt ].StartFrame<compFrame &&
			smMotionInfo->MotionInfo[ cnt ].EndFrame>compFrame ) 
			return cnt;
	}

	return -1;
}

