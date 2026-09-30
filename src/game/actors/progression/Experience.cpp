#include "platform/Types.h"
#include <climits>
#include "game/actors/progression/Experience.h"

#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"

#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "app/playmain.h"
#include "Sound/Dxwav.h"
#include "app/config/fileread.h"

#include "presentation/effects/particle.h"
#include "network/dispatch/netplay.h"

#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"

#include "game/world/field.h"
#include "presentation/audio/effectsnd.h"

#include "persistence/characters/record.h"
#include "game/world/playsub.h"
#include "presentation/ui/resource.h"
#include "presentation/ui/drawing/drawsub.h"
#include "Language/language.h"

#include "game/social/clan/tjclanDEF.h"
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"

#include "Server/onserver.h"

#include "presentation/ui/events/BellatraFontEffect.h"
#include "presentation/ui/text/TextMessage.h"

//######################################################################################
//작 성 자 : 오 영 석
#include "WinInt/WinIntThread.h"
#include "presentation/ui/maps/FullZoomMap.h"
#include "presentation/ui/text/FontImage.h"
//######################################################################################


int GetDeathPenalty() 
{
	sITEMINFO	*lpItemInfo;

	int	Penalty = 0;

	if(sInven[4].ItemIndex){
		lpItemInfo = &cInvenTory.InvenItem[sInven[4].ItemIndex-1].sItemInfo;
		if( lpItemInfo->CODE==(sinOR2|sin01) && lpItemInfo->ItemKindCode==ITEM_KIND_AGING ) {
			if ( lpItemInfo->ItemAgingNum[0]>=Penalty ) Penalty=lpItemInfo->ItemAgingNum[0];
		}
	}

	if(sInven[5].ItemIndex){
		lpItemInfo = &cInvenTory.InvenItem[sInven[5].ItemIndex-1].sItemInfo;
		if( lpItemInfo->CODE==(sinOR2|sin01) && lpItemInfo->ItemKindCode==ITEM_KIND_AGING ) {
			if ( lpItemInfo->ItemAgingNum[0]>=Penalty ) Penalty=lpItemInfo->ItemAgingNum[0];
		}
	}

	//공성필드 경험치 하락 없음
	if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_CASTLE &&
		StageField[lpCurPlayer->OnStageField]->FieldCode==rsCASTLE_FIELD )
	{
		return 0;
	}

	//부활 주문서
	lpItemInfo = FindItemFromCode(sinBI1|sin04);
	if ( lpItemInfo ) {
		SendUseItemCodeToServer( lpItemInfo );
		cInvenTory.DeleteInvenItemToServer(lpItemInfo->CODE  , lpItemInfo->ItemHeader.Head , lpItemInfo->ItemHeader.dwChkSum );
		PlayUsed_Resurrection ++;
		return 0;								
	}

#ifndef _DEATH_PANALTY
	if ( sBiInfo && (sBiInfo->EventPlay[0]&BIMASK_VIP_USER)!=0 ) return 100;			//활인 VIP PC방 IP
#endif

	//태국수정
#ifdef _LANGUAGE_THAI_RING
	if ( Penalty>=8 ) return 1000;														//지존반지
	if ( Penalty>=7 ) return 700;
	if ( Penalty>=6 ) return 600;
	if ( Penalty>=5 ) return 500;														//지존반지
	if ( Penalty>=4 ) return 400;
	if ( Penalty>=3 ) return 300;														//지존반지
	if ( Penalty>=2 ) return 200;
	if ( Penalty>=1 ) return 100;
#endif
	if ( Penalty>=8 ) return 100;														//지존반지
	if ( Penalty>=6 ) return 50;

	if ( (sinQuest_levelLog&QUESTBIT_LEVEL_85)!=0 && lpCurPlayer->smCharInfo.Level>=85 ) {
		//90레벨 퀘스트 완료
#ifdef _DEATH_PANALTY //데쓰페널티 이벤트시 0.5%
	return 200;
#endif
		return 50;
	}
#ifdef _DEATH_PANALTY //데쓰페널티 이벤트시 1.0%
	return 110;
#endif


	return 33;
}


constexpr std::uint64_t ExpLevelTable[] = {
#include "game/actors/progression/LevelTable.h"
    Priston::Experience::Maximum
};
static_assert(sizeof(ExpLevelTable) / sizeof(ExpLevelTable[0]) == CHAR_LEVEL_MAX + 1,
              "XP table needs one threshold per level and an upper bound");
constexpr bool ValidExperienceTable()
{
    if (ExpLevelTable[0] != 0) return false;
    for (int level = 1; level <= CHAR_LEVEL_MAX; ++level)
        if (ExpLevelTable[level] <= ExpLevelTable[level - 1]) return false;
    return true;
}
static_assert(ValidExperienceTable(), "XP thresholds must be strictly increasing");

std::uint64_t CodeXorCharInfo_Exp()
{
    lpCurPlayer->smCharInfo.Exp ^= CodeXorExp;
    lpCurPlayer->smCharInfo.Exp_High ^= CodeXorExp_High;
    return GetExp64(&lpCurPlayer->smCharInfo);
}


//경험치 테이블 첵크
int	CheckLevelExp( int Level , std::uint64_t Exp )
{
	std::uint64_t xp;
	std::uint64_t np;

	if ( Level>0 && Level<=CHAR_LEVEL_MAX ) {
		xp = ExpLevelTable[Level-1];
		np = ExpLevelTable[Level];

		if ( Exp>=xp && Exp<np ) {
			return TRUE;
		}

	}
	return FALSE;
}

//경험치로 레벨 추산
int	GetLevelFromExp( std::uint64_t Exp )
{
	int	cnt;

	for(cnt=0;cnt<CHAR_LEVEL_MAX;cnt++) {
		if ( Exp>=ExpLevelTable[cnt] && Exp<ExpLevelTable[cnt+1] ) {
			return cnt+1;
		}
	}

	return 0;
}

//64비트 경험치 반환
std::uint64_t GetExp64( smCHAR_INFO *smCharInfo )
{
#ifdef _MODE_EXP64
    return Priston::Experience::FromWords(smCharInfo->Exp, smCharInfo->Exp_High);
#else
    return static_cast<std::uint32_t>(smCharInfo->Exp);
#endif
}

//64비트 경험치 반환
std::uint64_t GetXorExp64( smCHAR_INFO *smCharInfo )
{
    return Priston::Experience::FromWords(smCharInfo->Exp ^ CodeXorExp,
                                         smCharInfo->Exp_High ^ CodeXorExp_High);
}


//64비트 경험치 설정
int	SetExp64( smCHAR_INFO *smCharInfo , std::uint64_t Exp64 )
{
#ifdef _MODE_EXP64
	smCharInfo->Exp_High = Priston::Experience::ToWord(Exp64 >> 32);
#endif
	smCharInfo->Exp = Priston::Experience::ToWord(Exp64);

	return smCharInfo->Exp;
}


//경험치 추가
int AddExp( std::int64_t Exp )
{
	if ( !lpCurPlayer || lpCurPlayer->smCharInfo.Level<1 ||
		lpCurPlayer->smCharInfo.Level>CHAR_LEVEL_MAX ) return FALSE;

	const int oldLevel = lpCurPlayer->smCharInfo.Level;
	std::uint64_t exp64 = CodeXorCharInfo_Exp();
	const std::uint64_t maxExp = ExpLevelTable[CHAR_LEVEL_MAX] - 1;

	if ( exp64<maxExp ) {
        if (Exp >= 0)
            exp64 = Priston::Experience::Add(exp64, static_cast<std::uint64_t>(Exp), maxExp);
        else
            exp64 = Priston::Experience::Subtract(exp64,
                std::uint64_t{0}-static_cast<std::uint64_t>(Exp), ExpLevelTable[oldLevel - 1]);
	}

	// Keep the third-job progression requirement at the level-100 threshold.
	if ( exp64>ExpLevelTable[99] && lpCurPlayer->smCharInfo.ChangeJob<3 ) {
		CodeXorCharInfo_Exp();
		return TRUE;
	}

	SetExp64( &lpCurPlayer->smCharInfo , exp64 );
	CodeXorCharInfo_Exp();
	ReformCharForm();

	if ( oldLevel<CHAR_LEVEL_MAX && exp64>=ExpLevelTable[oldLevel] ) {

		while ( lpCurPlayer->smCharInfo.Level<CHAR_LEVEL_MAX &&
			exp64>=ExpLevelTable[lpCurPlayer->smCharInfo.Level] )
			lpCurPlayer->smCharInfo.Level++;

		lpCurPlayer->smCharInfo.Next_Exp =
			GetNextExpField( lpCurPlayer->smCharInfo.Level );
		StartEffect( lpCurPlayer->pX, lpCurPlayer->pY+32*fONE,
			lpCurPlayer->pZ, EFFECT_LEVELUP1 );
		esPlaySound( 7, 400 );
		ReformCharForm();
		SendPlayUpdateInfo();
		SaveGameData();
	}

	return TRUE;
}

int CheckFieldContExp()
{
	int Level;
	std::uint64_t LowExp;
	std::uint64_t HighExp;
	std::uint64_t exp;
	std::uint64_t exp64;

	Level = lpCurPlayer->smCharInfo.Level;
	if ( Level>=11 && Level<=CHAR_LEVEL_MAX ) {
		LowExp = ExpLevelTable[Level-1];
		HighExp = ExpLevelTable[Level];
		exp = (HighExp - LowExp)/100;			//약 1%

		exp64 = GetXorExp64( &lpCurPlayer->smCharInfo );

        if (exp64 < LowExp || exp > exp64 - LowExp) {
			return FALSE;
		}
	}
	else {
		if ( lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State!=FIELD_STATE_FOREST ) {
			//저랩은 숲에서만 재시작 가능
			return FALSE;
		}
	}

	return TRUE;
}


//다음 경험치 구하기
std::uint64_t GetNextExp( int Level )
{
	if ( Level<0 || Level>CHAR_LEVEL_MAX ) return 0;
	return ExpLevelTable[Level];
}

int GetNextExpField( int Level )
{
	const std::uint64_t nextExp = GetNextExp( Level );
	return nextExp>INT_MAX ? INT_MAX : static_cast<int>(nextExp);
}

//죽어서 경험치 깍임
int DeadPlayerExp( smCHAR *lpChar )
{
	int Level;
	std::uint64_t LowExp;
	std::uint64_t HighExp;
	std::uint64_t exp;
	std::uint64_t ep;
	std::uint64_t exp64;
	int Money;
	int ExpLower = 0;
	int	Penalty = GetDeathPenalty();

	Level = lpChar->smCharInfo.Level;
	if ( Level>=11 && Level<=CHAR_LEVEL_MAX ) {
		LowExp = ExpLevelTable[Level-1];
		HighExp = ExpLevelTable[Level];
		if ( Penalty )
			exp = (HighExp - LowExp)/Penalty;			//약 3%
		else
			exp = 0;

		exp64 = CodeXorCharInfo_Exp();
		if ( exp64>=LowExp ) {
			ep = exp64;
            ExpLower = exp > exp64 - LowExp;
            exp64 = Priston::Experience::Subtract(exp64, exp, LowExp);
			SetExp64( &lpCurPlayer->smCharInfo , exp64 );
			ep = ep-exp64;
			SetTotalSubExp( static_cast<std::int64_t>(ep) );		//경험치 증감 기록
		}
		CodeXorCharInfo_Exp();				//경험치 코드반전

		//Money = lpChar->smCharInfo.Money/25;	//돈 4% 없어짐
		if ( Penalty )
			Money = lpChar->smCharInfo.Money/Penalty;	//돈 3% 없어짐
		else
			Money = 0;

		lpChar->smCharInfo.Money -= Money;
		if ( lpChar->smCharInfo.Money<0 ) {
			Money = -Money;
			lpChar->smCharInfo.Money = 0;
		}
		SetTotalSubMoney( Money );	//돈 감소 기록

		//캐릭터 정보 인증 받기
		ReformCharForm();
		ResetInvenMoney();		//이벤토리 돈 검사 초기화
	}

	return ExpLower;
}

//필드에서 재시작 캐릭터 경험치 추가 깍임
int ContGameExp( smCHAR *lpChar )
{
	int Level;
	std::uint64_t LowExp;
	std::uint64_t HighExp;
	std::uint64_t exp;
	std::uint64_t ep;
	std::uint64_t exp64;
	int Money;

	Level = lpChar->smCharInfo.Level;
	if ( Level>=11 && Level<=CHAR_LEVEL_MAX ) {
		LowExp = ExpLevelTable[Level-1];
		HighExp = ExpLevelTable[Level];
		exp = (HighExp - LowExp)/100;			//약 1%

		//lpChar->smCharInfo.Exp ^= CodeXorExp;		//경험치 코드반전
		exp64 = CodeXorCharInfo_Exp();

		if ( exp64>LowExp ) {
			ep = exp64;
            exp64 = Priston::Experience::Subtract(exp64, exp, LowExp);

			SetExp64( &lpCurPlayer->smCharInfo , exp64 );

			ep = ep - exp64;
			SetTotalSubExp( static_cast<std::int64_t>(ep) );		//경험치 증감 기록
		}

		CodeXorCharInfo_Exp();
		//lpChar->smCharInfo.Exp ^= CodeXorExp;		//경험치 코드반전

		Money = lpChar->smCharInfo.Money/100;	//돈 1% 없어짐
		lpChar->smCharInfo.Money -= Money;
		if ( lpChar->smCharInfo.Money<0 ) {
			Money = -Money;
			lpChar->smCharInfo.Money = 0;
		}

		SetTotalSubMoney( Money );	//돈 감소 기록

		//캐릭터 정보 인증 받기
		ReformCharForm();
		ResetInvenMoney();		//이벤토리 돈 검사 초기화
	}

	return TRUE;
}



//방어율 계산
