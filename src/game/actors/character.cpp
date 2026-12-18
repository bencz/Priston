#include "core/text/BoundedText.h"
#include <cstdio>
#include "platform/Types.h"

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
#include "game/items/ItemTable.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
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
#include "game/combat/CombatRules.h"
#include "Server/svr_Damage.h"
#include "Server/onserver.h"
#include "Server/ChangeJob5QuestServer.h"
#include "presentation/ui/maps/FullZoomMap.h"		// pluto Try to not open the map when he died

#include "game/actors/ActorLoadingState.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "game/actors/ActorGameplayState.h"
//Additional avoid damage output options

#ifdef	DISP_DAMAGE
int rsDisplayDamgeToClient( rsPLAYINFO *lpPlayInfo , char *szDmgMsg );
#endif


//PK시 40% 흡수력 적용

extern BYTE VRKeyBuff[256];
extern int MouseButton[3];
extern DWORD dwPlayServTime;					//서버모드일때 시간


int	SkillChargingFlag = 0;			//스킬 차징 플랙
int	SkillEventDamageCount;			//스킬 데미지 카운터

TRANS_SKIL_ATTACKDATA	Trans_SplashCharList;		//팅겨서 맞는 공격 데이타 임시저장

//크리티컬 섹션
CRITICAL_SECTION	cLoadSection;


//쉐도우 마스타 연타 타격 점
int	SkillShadowMasterEvent[9][7] = {
	{ 0, 0, 0, 0, 0, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0 },

	{ 1, 3, 5, 0, 0, 0, 0 },		//3 번 때림
	{ 1, 3, 5, 6, 0, 0, 0 },
	{ 1, 2, 3, 4, 6, 0, 0 },
	{ 1, 2, 3, 4, 6, 7, 0 },
	{ 1, 2, 3, 4, 5, 6, 7 },		//7 번 때림

	{ 1, 2, 3, 4, 5, 6, 7 }
};

//공성전 필드 좌표 정보
int CastleBattleZone_LineZ = -24043 * fONE;
int	CastleBattleZone_DoorLineZ = -25545 * fONE;								//성문 입구
int	CastleBattleZone_DoorLineX[2] = { 34407 * fONE, 34695 * fONE };			//성문 입구
int	CastleBattleZone_BridgeZ = -25258 * fONE;									//다리 입구
int CastleSoulFountain_Area[4] = { 37040 * fONE, 37158 * fONE, -30286 * fONE, -30102 * fONE };	//영혼의샘터


int DrawMotionBlur();

/////////////////////// 서버측 함수 불러다 쓴다 //////////////////////
//이벤트 지역인지 첵크
int rsCheckHardCoreEventArea( int x, int y, int z ) ;
extern int	rsHardCoreEventInterLineZ;
extern int	rsHardCoreEventInterLineZ2;
extern int	rsHardCoreEventPosY;
extern int	rsHardCoreEventOutLineZ;
extern rsSERVER_CONFIG		rsServerConfig;

//해당 몬스터 출신 깃발 의 활성화 몬스터 수
int rsGetMonCountFlag( smCHAR *lpChar );

//상대 캐릭터에 기술 공격 가함 
int rsSendTransSkillAttack( smCHAR *lpChar , rsPLAYINFO *lpPlayInfo );
//서버 - 홀리 리플렉션 공격 처리
int rsProcessAttack_SkillHolyReflection( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar );
//주변 몬스터를 찾는다
smCHAR *rsFindAroundMonster( smCHAR *lpChar , int RoundDist);
//주변 몬스터를 찾아 데미지 공격
smCHAR *rsSkillDamage_AroundMonster( smCHAR *lpChar );
//주변 몬스터를 찾아 스킬 ( 라투 주변 몬스터 스턴제거 )
smCHAR *rsSkillMonster_AroundMonster( smCHAR *lpChar , int RoundDist );

//////////////////////////////////////////////////////////////////////

int GetProjPosi( int &x3d , int &y3d, int &z3d , POINT3D *CameraPosi , POINT3D *CameraAngle );
//상대 캐릭터에 기술 공격 가함 
int rsSendTransSkillAttack( smCHAR *lpChar , rsPLAYINFO *lpPlayInfo );

//저항 속성 계산



//######################################################################################
//작 성 자 : 오 영 석
int			Debug_TalkZoomMode;
int			Debug_TalkRepeatMode;
int			Debug_TalkRepeatModeType;


//######################################################################################

//아이템 번호 찾기 코드로
int GetSinItemNumFromCode( DWORD CODE )
{
	return Priston::Items::ItemIndexFromCode( CODE );
}

//2점의 거리를 구한다 ( 반환은 거리의 제곱값 )
int GetDistanceDbl( int x1, int z1 , int x2, int z2 )
{
	int ax,az;

	ax = (x1 - x2 ) >>FLOATNS;
	az = (z1 - z2 ) >>FLOATNS;
	ax *=ax;
	az *=az;
	return ax+az;
}

//위치를 검사하여 일정크기 박스크기로 확인
int CheckLocateBox( int x1, int y1 , int z1, int x2, int y2, int z2 , int size )
{
	if ( abs(x1-x2)<size && abs(y1-y2)<size && abs(z1-z2)<size )
		return TRUE;

	return FALSE;
}

//특정 오브젝트의 트리를 추적하여 애니메이션 시킴



char *szBipName_RightHand = "Bip weapon01";//"Bip01 R Hand";//
char *szBipName_LeftHand = "Bip01 L Hand";
char *szBipName_Shield = "Bip01 L Forearm";
char *szBipName_Shield2 = "Bip-shield";
char *szBipName_BackSpine = "Bip in01";
char *szBipName_BackSpineCross = "Bip in-bow";
char *szBipName_BackSpineBow = "Bip in-cro";
char *szBipName_RFoot = "Bip01 R Foot";
char *szBipName_LFoot = "Bip01 L Foot";
char *szBipName_Head = "Bip01 Head";


//char *szBipName_BackSpine = "Bip01 Neck";

int smCHAR_CameraX;
int smCHAR_CameraY;
int smCHAR_CameraZ;

int smCHAR_CameraAngX;
int smCHAR_CameraAngY;
int smCHAR_CameraAngZ;


// 캐릭터에 사용할 카메라 위치를 설정한다


////////////////////////////////////////////////////////////////////


//고속 첵크용 코드 제작
DWORD GetSpeedSum( char *szName )
{
	DWORD cnt;
	DWORD Sum1,Sum2;
	BYTE ch;
	DWORD  dwSum;

	Sum2 = 0;
	dwSum = 0;

	cnt = 0;

	while(1) {
		ch = (BYTE)szName[cnt];
		if ( ch==0 ) break;
		if ( ch>='a' && ch<='z' ) {//대문자 소문자로
			Sum2 += (ch-0x20)*(cnt+1);
			dwSum += (ch-0x20)*(cnt*cnt);
		}
		else {
			Sum2 += (ch*(cnt+1));
			dwSum += ch*(cnt*cnt);
		}
		cnt++;
	}

	Sum1 = cnt;

	return (dwSum<<24)|(Sum1<<16)|Sum2;
}

//######################################################################################
// 작 성 자 : 오 영 석	
char *szDefaultCharName = "char\\woman.ini";

//모델 로더 초기화
int InitLoader();
//모델 로딩을 위한 쓰레드 생성
int CreateLoaderThread();
DWORD WINAPI smLoaderThreadProc( void *pInfo );

smDATALOADER	smLoader[DATALOADER_MAX];
int	smLoaderCnt;
int smLoaderEnd;
int	ThreadLoaderStats;				//쓰레드 상태


//배경을 새 쓰레드에 통하여 로드 한다


//아이템을 새 쓰레드에 통하여 로드 한다


//캐릭터를 새 쓰레드에 통하여 로드 한다




//모델 로딩을 위한 쓰레드 생성


//모델 로더 초기화


//패턴버퍼를 초기화


//패턴버퍼를 말기화


//제거


//Setting the character patterns in


//Setting the character patterns in





////////////////////////// smCHAR 함수 /////////////////////////////








//도구 위치 포인트 구하기


//공격 포인트 좌표를 구한다


//BodyModel Set


//Head pattern set


//Carrying weapons in town attending Items
DWORD	dwItemCodeFromVillage[] ={
	sinWC1|sin01 , sinWC1|sin02 , sinWC1|sin03 , sinWC1|sin04 , sinWC1|sin05 ,
	sinWC1|sin06 , sinWC1|sin07 , sinWC1|sin08 , sinWC1|sin09 , sinWC1|sin10 ,
	sinWC1|sin11 , sinWC1|sin12 , sinWC1|sin13 , sinWC1|sin14 , sinWC1|sin15 ,
	sinWC1|sin16 , sinWC1|sin17 , sinWC1|sin18 , sinWC1|sin19 , sinWC1|sin20 ,
	sinWC1|sin21 , sinWC1|sin22 , sinWC1|sin23 ,

	sinWM1|sin01 , sinWM1|sin02 , sinWM1|sin03 , sinWM1|sin06 , 
	sinWS2|sin01 , sinWS2|sin02 , sinWS2|sin03 , 

	sinWS1|sin02, sinWS1|sin03,  
	sinWS1|sin09,   
	0
};

//Weapon series and put a bow
DWORD	dwItemCodeFromVillage_Bow[] ={
	sinWS1|sin04,sinWS1|sin08,sinWS1|sin10,sinWS1|sin13,sinWS1|sin17,
	0
};

//And put the crossbow weapon series
DWORD	dwItemCodeFromVillage_Cross[] ={
	sinWS1|sin01,sinWS1|sin05,sinWS1|sin06, sinWS1|sin07,
	sinWS1|sin11, sinWS1|sin12,sinWS1|sin14, sinWS1|sin15,sinWS1|sin16,

	0
};









//다음 목적 좌표 설정




//먼지 생성


//이동 ( 정밀 )


//이동






//움직임 동작 설정


//######################################################################################
//작 성 자 : 오 영 석

//######################################################################################

//해당 모션의 갯수를 구한다


//모션 분류 코드로 모션을 바꾼다


//프레임 번호로 동작을 찾는다




//몬스터 및 자동캐릭터용 프레임 저장 (서버용)


//이동 모드 변경


//공격받은 시간 검사하여 원거리 공격 탐지


//발사형 무기 메인함수


//발사형 무기 메인함수



extern int MatLight[2];

#define SERVER_CHAR_FRAME_STEP			320
#define SERVER_CHAR_SKIP				4



int bb_r, bb_g, bb_b, bb_a;






//스킬 차징


//공격 이벤트


int smCHAR::Main()
{

	int x,z,y;
	int keycode;
	int cnt;
	DWORD compFrame;
	smPLAYBUFF	*playBuff;
	int OldAction;
	int dist;
//	int FallMode;
	POINT3D OldPos;
//	int step1,step2;
	int	frameStep , moveStep;
	smTRANS_COMMAND	smTransCommand;
	smCHAR *lpChar;
	int EvtFrame;
	int dm1,dm2;
	int UserSlowSpeed=128;



	if ( !BodyModel || PatLoading || !MotionInfo ) {
		//PlayBuffCnt++;
		return FALSE;
	}

	//모델데이타 삭제된 오류



	switch( ActionPattern ) {
	case 0:
		if ( MotionInfo->State && MotionInfo->State<0x100 ) {

			//무기바꾸기 예약 실행
			if ( sinChangeSetFlag ) {
				cInvenTory.ChangeABItem( sinChangeSetFlag );
				sinChangeSetFlag = 0;
			}

			if ( sinGetLife()==0 ) {
				//생명력 보정
				sinSetLife( smCharInfo.Life[1]/2 );
				ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화

			}

			if ( PlaySlowCount ) {
				if ( PlaySlowSpeed ) {
					UserSlowSpeed = PlaySlowSpeed;
				}
				else
					UserSlowSpeed = 128;

				if ( PlaySlowSpeed>200 || PlaySlowSpeed<0 ) UserSlowSpeed = 128;
			}

			if ( MoveFlag==TRUE ) {

				cnt = smCharInfo.Move_Speed-1;
				if ( cnt<0 ) cnt=0;
				if ( cnt>8 ) cnt=8;
				// 박재원 - 모코바 부츠 속도 적용
				// 박재원 - 스피드 부츠 속도 적용
				// 박재원 - 앞으로 추가될 속도 향상 빌링 부츠는 여기에 추가한다.
				if( cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo.CODE == (sinDB1|sin30) ||
					cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo.CODE == (sinDB1|sin31) || // 박재원 - 스피드 부츠 추가(7일)
					cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo.CODE == (sinDB1|sin32) ||  // 박재원 - 스피드 부츠 추가(30일)
					cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo.CODE == (sinDB1|sin33) || // 장별 - 스피드 부츠(1일)
					cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo.CODE == (sinDB1|sin34) )	// 장별 - 스피드 부츠(1시간)
				{
					if( DeleteEventItem_TimeOut(&cInvenTory.InvenItem[ sInven[9].ItemIndex-1 ].sItemInfo)==TRUE  ) // 사용기간이 만료될 경우
						cnt = 1;
					else
						cnt = smCharInfo.Move_Speed;
				}
				// Talaria lifts the step limit as the speed boots do.
				if ( this==lpCurPlayer && ContinueSkillValue( SKILL_TALARIA , SkillLevels<SKILL_TALARIA, SkillColumn::Speed>().data() ) && cnt<smCharInfo.Move_Speed )
					cnt = smCharInfo.Move_Speed;
				MoveSpeed = 250+10*cnt;

				if ( PlaySlowCount )		//느려지는 모드
					MoveSpeed=(MoveSpeed*UserSlowSpeed)>>8;			//70%로 느리게


				if ( MoveCnt>0 ) {
					MoveCnt--;
					if ( MoveCnt<=0 ) 
						MoveFlag=FALSE;
				}

				OldPos.x = pX;
				OldPos.y = pY;
				OldPos.z = pZ;

				if ( !ShootingFlag ) chrAttackTarget = 0;

				if ( !smConfig.DebugMode && !HeadModel ) MoveMode = 0;			//머리없는 캐릭은 뛰지 못함
				if ( smCharInfo.Weight[0]>smCharInfo.Weight[1] ) MoveMode = 0;	//무계초과 캐릭터 뛰지 못함

				if ( MoveMode==0 || ShootingFlag || smCharInfo.Stamina[0]==0 ) {
					//걷기
					if ( MotionInfo->State!=CHRMOTION_STATE_FALLDOWN && 
						MotionInfo->State!=CHRMOTION_STATE_WALK ) 
						SetMotionFromCode( CHRMOTION_STATE_WALK );

					if ( OnStageFieldState!=FIELD_STATE_VILLAGE )
						MoveAngle2( (MoveSpeed*180)>>8 );				//필드에서 걷기
					else
						MoveAngle2( MoveSpeed );				//마을에서 걷기

					dwLastCharMoveTime = dwPlayTime;
				}
				else {
					//뛰기
					if ( MotionInfo->State!=CHRMOTION_STATE_FALLDOWN && MotionInfo->State!=CHRMOTION_STATE_RUN )
							SetMotionFromCode( CHRMOTION_STATE_RUN );

#ifdef _WINMODE_DEBUG
					if ( smConfig.DebugMode && VRKeyBuff[ VK_SHIFT ] )
						MoveAngle2( 3000 );
					else
#endif
						MoveAngle2( (MoveSpeed*460)>>8 );

					dwLastCharMoveTime = dwPlayTime;

					//달릴때 생기는 먼지
					if ( (Counter&0x7)==0 && WeatherMode<2) {
						if ( OnStageField>=0 && StageField[OnStageField]->FieldCode!=rsSOD_FIELD &&
							(StageField[OnStageField]->State==FIELD_STATE_RUIN || 
							StageField[OnStageField]->State==FIELD_STATE_DESERT) ) {

							if ( (Counter&8)==0 )
								GetMoveLocation( 4*fONE , 0, 0 , 0, Angle.y , 0 );
							else
								GetMoveLocation( -4*fONE , 0, 0 , 0, Angle.y , 0 );

							cnt = 10+( (dwPlayTime>>2)&0xF );
							StartEffect( pX+GeoResult_X,pY+12*fONE,pZ+GeoResult_Z , cnt,cnt , EFFECT_DUST1 );
						}
					}
				}


				if ( OverLapPosi || pX!=OldPos.x || pZ!=OldPos.z ) {
					lpChar = CheckOtherPlayPosi( pX , pY, pZ );
					if ( lpChar ) {
						if ( !OverLapPosi ) {
							pX = OldPos.x;
							pZ = OldPos.z;
							if ( ActionGameMode ) {
								if ( lpChar->smCharInfo.State==smCHAR_STATE_USER ) {
									if ( chrEachMaster!=lpChar ) {
										if (chrEachMaster) CloseEachPlayer();
										OpenEachPlayer( lpChar );
									}
									if ( chrEachMaster )
										EachTradeButton = TRUE;

								}
							}
						}

						if ( CheckOtherPlayPosi( pX , pY, pZ ) ) {
							OverLapPosi = TRUE;
							OverLapPosi2 = FALSE;
						}
						else {
							OverLapPosi = FALSE;
							OverLapPosi2 = TRUE;
						}

					}
					else {
						OverLapPosi = FALSE;
						OverLapPosi2 = FALSE;
					}
				}

				if ( smCharInfo.wPlayerKilling[0]>0 ) {
					//감옥 좌표 고정
					if ( pX<PrisonRect.left || pX>PrisonRect.right || pZ<PrisonRect.top || pZ>PrisonRect.bottom ) {
						pX = OldPos.x;
						pY = OldPos.y;
						pZ = OldPos.z;
					}
				}
/*
				if ( OnStageField>=0 && StageField[OnStageField]->FieldEvent==FIELD_EVENT_NIGHTMARE ) {
					//페허마을 하드몬스터 이벤트 지역 막음
					if ( rsHardCoreEventPosY<pY && rsHardCoreEventInterLineZ>pZ && rsHardCoreEventOutLineZ<pZ ) {
						pX = OldPos.x;
						pY = OldPos.y;
						pZ = OldPos.z;
					}

				}
*/
				if ( OnStageField>=0 && StageField[OnStageField]->FieldCode==rsCASTLE_FIELD ) {
					//블래스 캐슬 성문 입구
					if ( pZ<CastleBattleZone_DoorLineZ+16*fONE && pZ>CastleBattleZone_DoorLineZ-48*fONE &&
						pX>CastleBattleZone_DoorLineX[0] && pX<CastleBattleZone_DoorLineX[1] ) 
					{
						if ( rsBlessCastle.CastleMode && rsBlessCastle.DefenceLevel==0 ) {
							pX = OldPos.x;
							pY = OldPos.y;
							pZ = OldPos.z;
						}
					}
					else {
						//클랜원 외에 출입 금지
						//if ( !smConfig.DebugMode && pZ<CastleBattleZone_BridgeZ &&  ( !rsBlessCastle.CastleMode || rsBlessCastle.DefenceLevel ) ) {
						if ( !smConfig.DebugMode && pZ<CastleBattleZone_BridgeZ && !rsBlessCastle.CastleMode ) {
							if ( !smCharInfo.ClassClan || GetClanCode(smCharInfo.ClassClan)!=rsBlessCastle.dwMasterClan ) {
								pX = OldPos.x;
								pY = OldPos.y;
								pZ = OldPos.z;
							}
						}
					}
				}

				if ( pX==OldPos.x && pY==OldPos.y && pZ==OldPos.z ) {
					if ( TraceMode_DblClick ) {
						MoveFlag = 0;
						TraceMode_DblClick = 0;
					}
				}
/*
int CastleBattleZone_LineZ = -24043*fONE;
int	CastleBattleZone_DoorLineZ = -25545*fONE;								//성문 입구
int	CastleBattleZone_DoorLineX[2] = { 34407*fONE , 34695*fONE };			//성문 입구
int	CastleBattleZone_BridgeZ = -25258*fONE;									//다리 입구
int CastleSoulFountain_Area[4] = {	37040*fONE , 37158*fONE , -30286*fONE, -30102*fONE };	//영혼의샘터
*/

				// 박재원 - 모코바 부츠 속도 적용 후 FrameStep(스텝스피드) 재조정
				int limit_FrameStep = 0;
				if(MoveSpeed>350)
				{
					limit_FrameStep = 350;
					FrameStep = (80*limit_FrameStep)/300;
				}
				else
					FrameStep = (80*MoveSpeed)/300;

			}
			else {
				if ( MotionInfo->State!=CHRMOTION_STATE_FALLDOWN && MotionInfo->State!=CHRMOTION_STATE_STAND ) SetMotionFromCode( CHRMOTION_STATE_STAND );
				if ( PHeight<pY ) MoveAngle2(0);

				FrameStep = 80;

				if ( FrameCounter==0 ) {
					//캐릭터 끼리 끼여서 못움직이는 거 방지 ( 섰다 다시 가면 지나가도록 배려 )
					if ( CheckOtherPlayPosi( pX , pY, pZ ) ) {
						OverLapPosi = TRUE;
						OverLapPosi2 = FALSE;
					}
				}

			}


			//######################################################################################
			//작 성 자 : 오 영 석
			if( smConfig.DebugMode )
			{
				if( VRKeyBuff[VK_SHIFT] && VRKeyBuff[VK_CONTROL] && TalkPose )
				{
					if( VRKeyBuff[ VK_F1 ] )
						Debug_TalkZoomMode = TRUE;
					else if( VRKeyBuff[ VK_F2 ] )
						Debug_TalkZoomMode = FALSE;
					else if( VRKeyBuff[ VK_F3 ] )
					{
						Debug_TalkRepeatMode = TRUE;
						Debug_TalkRepeatModeType = TALK_MOTION_FILE;
					}
					else if( VRKeyBuff[ VK_F4 ] )
					{
                        Debug_TalkRepeatMode = FALSE;
						Debug_TalkRepeatModeType = -1;
					}
					else if( VRKeyBuff[ VK_F5 ] )
					{
						Debug_TalkRepeatMode = TRUE;
						Debug_TalkRepeatModeType = FACIAL_MOTION_FILE;
					}
					else if( VRKeyBuff[ VK_F6 ] )
					{
						Debug_TalkRepeatMode = FALSE;
						Debug_TalkRepeatModeType = -1;
					}

					if( Debug_TalkRepeatMode == FALSE )
					{
						for( cnt=0; cnt < (int)lpTalkModelParent->TalkMotionCount; cnt++ )
						{
							keycode = lpTalkModelParent->TalkMotionInfo[ cnt ].KeyCode;
							if( keycode )
							{
								if( VRKeyBuff[ keycode ] )
								{
									lpTalkMotionInfo = &lpTalkModelParent->TalkMotionInfo[ cnt ];
									TalkFrame = lpTalkMotionInfo->StartFrame * 160;
									break;
								}
							}
						}
					}
				}
				else
				{
					for( cnt=0;cnt<(int)smMotionInfo->MotionCount;cnt++)
					{
						keycode = smMotionInfo->MotionInfo[cnt].KeyCode;
						if( keycode && keycode>='A' )
						{
							if ( VRKeyBuff[ keycode ] )
							{
								ChangeMotion( cnt );
								break;
							}
						}
					}					
				}
			}
			//######################################################################################			
		}

		if ( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_SKILL ) {
			if ( !MotionLoop ) {
				FrameStep = (80*AttackSpeed)>>FLOATNS;

				//프리스티스 공격속도 보정 ( 양손무기 공격동작 프레임이 적어서 느리게 설정 )
				if ( smCharInfo.JOB_CODE==8 && 
					MotionInfo->ItemCodeCount > 0 && MotionInfo->ItemCodeList[0] < MAX_ITEM && sItem[MotionInfo->ItemCodeList[0]].CODE==(sinWM1|sin04) ) 
					{
						FrameStep -= 16;
					}
			}
			else
				FrameStep = MotionLoopSpeed;

			if ( PlaySlowCount )		//느려지는 모드
				FrameStep=(FrameStep*UserSlowSpeed)>>8;
		}
		else {
			if ( MotionInfo->State==CHRMOTION_STATE_DAMAGE || MotionInfo->State==CHRMOTION_STATE_EAT ) {
				FrameStep = 92;		//15%	

				if ( PlaySlowCount )		//느려지는 모드
					FrameStep=(FrameStep*UserSlowSpeed)>>8;
			}
		}

		if ( PlaySlowCount>0 ) {
			PlaySlowCount--;
			if ( PlaySlowCount==0 && AttackIce!=0 ) {
				AttackIce = -AttackIce;
			}
		}
		if ( PlayDistortion>0 ) PlayDistortion--;
		if ( PlayVanish>0 ) {
			PlayVanish--;			//배니쉬
			if ( PlayVanish<=0 && dwM_BlurTime ) dwM_BlurTime = dwPlayTime;
		}
		if ( PlayStunCount>0 )		//중립 상태 유지 모드로 사용 (로어 공격 해당 )
			PlayStunCount--;

		if ( AttackIce!=0 ) {
			//얼음 공격
			if ( AttackIce>0 && AttackIce<160 ) AttackIce ++;
			if ( AttackIce<0 ) AttackIce++;
			if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) AttackIce = 0;
		}

		if ( PlayInvincible>0 )	PlayInvincible--;		//무적 아이템 사용중

		////////////////// 독 관련 처리 //////////////////////
		if ( PlayPoison[1]>0 ) {
			if ( DispPoison<=0 ) DispPoison = 1;
			PlayPoison[1]--;

			if ( PlayPoison[0] && (PlayPoison[1]&1)==0 && MotionInfo->State!=CHRMOTION_STATE_DEAD )  {
				sinSetLife( sinGetLife()-PlayPoison[0] );
				if ( sinGetLife()<=0 ) {
					sinSetLife( 1 );
				}
			}
		}
		else {
			if ( DispPoison>0 ) DispPoison = -DispPoison;
		}

		if ( DispPoison!=0 ) {
			//독에 감염
			if ( DispPoison>0 && DispPoison<100 ) DispPoison ++;
			if ( DispPoison<0 ) DispPoison++;
			if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) DispPoison = 0;
		}
		//////////////////////////////////////////////////////

		//######################################################################################
		//작 성 자 : 오 영 석
		if( TalkFrame )
		{
			if( TalkFrame >= lpTalkMotionInfo->EndFrame * 160 )
				TalkFrame = 0;
			else
				TalkFrame += 80;
		}
		
		if( smConfig.DebugMode )
		{
			if( Debug_TalkRepeatMode == TRUE && TalkFrame == 0 )
			{
				int TalkCnt = 0;
				if( lpTalkModelParent->TalkMotionRate[ CHRMOTION_EXT ] )
				{
					TalkCnt = rand() % 100;
					TalkCnt = lpTalkModelParent->TalkMotionRateCnt[ Debug_TalkRepeatModeType ][ TalkCnt ];
				}
				else
					TalkCnt = rand() % lpTalkModelParent->TalkMotionCount;

				lpTalkMotionInfo = &lpTalkModelParent->TalkMotionInfo[ TalkCnt ];
				TalkFrame = lpTalkMotionInfo->StartFrame * 160;
			}
		}
		//######################################################################################


		frame += FrameStep;

		EventAttack();			//공격 이벤트

		//임시로 소리 삽입
		if( MoveFlag==TRUE ) {
			//######################################################################################
			//작 성 자 : 오 영 석
			int IsStateIce = 0;
			//######################################################################################

			if ( OnStageField>=0 ) {
				if ( StageField[OnStageField]->FieldCode!=0 && StageField[OnStageField]->FieldCode!=1 &&
					StageField[OnStageField]->FieldCode!=19 && StageField[OnStageField]->FieldCode!=18 &&
					StageField[OnStageField]->FieldCode!=24 && StageField[OnStageField]->FieldCode!=26 &&
					StageField[OnStageField]->FieldCode!=30 && StageField[OnStageField]->FieldCode!=33 &&
					StageField[OnStageField]->FieldCode!=34 )

					WaterHeight=CLIP_OUT;		//물이 없는 지역

				//######################################################################################
				//작 성 자 : 오 영 석
				if( lpCurPlayer == this && StageField[OnStageField]->State == FIELD_STATE_ICE )
                    IsStateIce = 1;
				//######################################################################################

			}


			if ( MotionInfo->EventFrame[0] ) {
				compFrame = frame-(MotionInfo->StartFrame*160);
				if ( MotionInfo->EventFrame[0]>(compFrame-FrameStep) && MotionInfo->EventFrame[0]<=compFrame ) {
					PlayFootStep( this );

					if ( WaterHeight!=CLIP_OUT && WaterHeight>pY && WaterHeight<(pY+32*fONE) && OnStageField>=0 ) {
						GetMoveLocation( 0 , 0, 8*fONE , 0, Angle.y , 0 );
						StartTerrainEffect( pX+GeoResult_X, WaterHeight+128, pZ+GeoResult_Z, EFFECT_TERRAIN_WAVE);
					}

					//######################################################################################
					//작 성 자 : 오 영 석					
					else if( IsStateIce )
					{
						GetMoveLocation( 3*fONE, 0, 5*fONE, 0, Angle.y, 0 );
						SetIceFoot( 0, dwPlayTime, GeoResult_X, GeoResult_Z );
					}
					//######################################################################################
				}

			}

			if ( MotionInfo->EventFrame[1] ) {
				compFrame = frame-(MotionInfo->StartFrame*160);
				if ( MotionInfo->EventFrame[1]>(compFrame-FrameStep) && MotionInfo->EventFrame[1]<=compFrame ) {
					PlayFootStep( this );

					if ( WaterHeight!=CLIP_OUT && WaterHeight>pY && WaterHeight<(pY+32*fONE) && OnStageField>=0 ) { 
						GetMoveLocation( 0 , 0, 8*fONE , 0, Angle.y , 0 );
						StartTerrainEffect( pX+GeoResult_X, WaterHeight+128, pZ+GeoResult_Z, EFFECT_TERRAIN_WAVE);
					}

					//######################################################################################
					//작 성 자 : 오 영 석					
					else if( IsStateIce )
					{
						GetMoveLocation( -3*fONE, 0, 5*fONE, 0, Angle.y, 0 );
						SetIceFoot( 1, dwPlayTime, GeoResult_X, GeoResult_Z );
					}
					//######################################################################################
				}
			}
		}


/*
UseEtherCoreCode
#define START_FIELD_NUM			3
#define START_FIELD_NEBISCO		9
//필드 시작 ( 귀환용 )
int WarpStartField( int FieldNum , int *mx, int *mz )
*/

		if ( MotionInfo->State==CHRMOTION_STATE_EAT ) {
			//물약 먹기 동작
			if ( MotionInfo->EventFrame[0] ) {
				compFrame = frame-(MotionInfo->StartFrame*160);
				if ( MotionInfo->EventFrame[0]>(compFrame-FrameStep) && MotionInfo->EventFrame[0]<=compFrame ) {
					//GetAttackPoint( &x,&y,&z );
					if ( UseEtherCoreCode ) {
						//귀환 아이템
						//StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
						PotionLog = POTION_ETHERCORE;
					}
					else {
						if ( pUsePotion && pUsePotion->sItemInfo.CODE ) {
							//사용한 아이템 코드 서버로 보냄
							SendUseItemCodeToServer( &pUsePotion->sItemInfo );
						}

						switch( sinUsePotion() ) {
						case 1:
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION1 );
							PotionLog = 1;
							ResetEnergyGraph( 0 );
							break;
						case 2:
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION2 );
							PotionLog = 2;
							ResetEnergyGraph( 1 );
							break;
						case 3:
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION3 );
							PotionLog = 3;
							ResetEnergyGraph( 2 );
							break;
						case 4:
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION3 );
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION2 );
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION1 );
							PotionLog = 4;
							ResetEnergyGraph( 3 );

							for( cnt=OtherActorSlots.Next(0);cnt<OTHER_PLAYER_MAX;cnt=OtherActorSlots.Next(cnt+1)) {
								if ( chrOtherPlayer[cnt].Flag && chrOtherPlayer[cnt].dwObjectSerial && chrOtherPlayer[cnt].PartyFlag &&
									chrOtherPlayer[cnt].MotionInfo->State!=CHRMOTION_STATE_DEAD && chrOtherPlayer[cnt].RendSucess ) {

									x = chrOtherPlayer[cnt].pX;
									y = chrOtherPlayer[cnt].pY+48*fONE;
									z = chrOtherPlayer[cnt].pZ;

									StartEffect( x,y,z, EFFECT_POTION1 );
									StartEffect( x,y,z, EFFECT_POTION2 );
									StartEffect( x,y,z, EFFECT_POTION3 );
									
								}
							}
							break;
						case 5:
								//상한 음식 먹었다
								SetMotionFromCode( CHRMOTION_STATE_DAMAGE );		//아픈동작
								CharPlaySound( lpCurPlayer );
								break;
						case 6:	// pluto 선물상자
								//StartEffect( pX,pY+48*fONE,pZ, EFFECT_POTION1 );
								break;
						case 7:
								SetMotionFromCode(CHRMOTION_STATE_YAHOO); // 박재원 - 캡슐아이템 사용하면 야호동작(호랑이 캡슐 사용)
								break;
						}

					}
					SetDynLight( pX,pY+48*fONE,pZ, 50, 100,70,0, 250 , 1 );
				}
			}
		}
/*
		if ( sinChangeSetFlag ) {
			cInvenTory.ChangeABItem( sinChangeSetFlag );
			sinChangeSetFlag = 0;
		}
*/

		if ( frame>=MotionInfo->EndFrame*160 ) {
			//동작의 끝
/*
			if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
				if ( FrameCounter>400 ) {
*/
			if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
				if( g_IsDxProjectZoomIn )	// pluto 죽었을때 지도 못 열게 하려고
				{
					SetFullZoomMap(0);
				}
				if ( ReStartOptionIndex ) {

					if ( OnStageField>=0 && ReStartOptionIndex==RESTART_FEILD ) {
						//필드에서 재시작
						if ( StageField[OnStageField]->FieldCode==rsSOD_FIELD ) 
							WarpFieldNearPos( rsSOD_VILLAGE , pX, pZ , &x, &z );
						else 
							WarpFieldNearPos( StageField[OnStageField]->FieldCode , pX, pZ , &x, &z );

						if ( !PlayUsed_Resurrection ) {
							ContGameExp( this );		//부활주문서 없으면 경험치 하락
						}
						PlayUsed_Resurrection = 0;
						RestartPlayCount = 700;		//10초 동안 무적
					}

					if ( ReStartOptionIndex==RESTART_TOWN ) {
						//마을에서 재시작

						//공성전
						if ( OnStageField>=0 && StageField[OnStageField]->State==FIELD_STATE_CASTLE && 
							smCharInfo.ClassClan && GetClanCode(smCharInfo.ClassClan)==rsBlessCastle.dwMasterClan ) 
						{
							//워프 블레스 캐슬 필드
							WarpCastleField( 1 , &x, &z );
						}
						else
							WarpStartField( &x,&z );

						RestartPlayCount = 700;		//10초 동안 무적
						PlayUsed_Resurrection = 0;
					}

					if ( ReStartOptionIndex==RESTART_EXIT ) {
						//게임 종료
						CheckCharForm();
						//플레이어 죽음
						sinSetLife( 0 );
						ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화

						quit = TRUE;
						SaveGameData();				//게임 저장하고 나가기
						QuitSave = TRUE;
						PlayUsed_Resurrection = 0;
					}
					else {
						SetPosi( x,0, z ,0,0,0 );
						TraceCameraPosi.x = pX;
						TraceCameraPosi.y = pY;
						TraceCameraPosi.z = pZ;
						TraceTargetPosi.x = pX;
						TraceTargetPosi.y = pY;
						TraceTargetPosi.z = pZ;


						if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
							//몬스터 시작 모션 없음
							SetMotionFromCode( CHRMOTION_STATE_STAND );		//서있기 동작
						}
						else {
							SetMotionFromCode( CHRMOTION_STATE_RESTART );		//시작모션
							StartEffect( pX,pY,pZ, EFFECT_GAME_START1 );
							SetDynLight( pX,pY,pZ, 100, 100,100,0, 200 );
							CharPlaySound( this );
						}
						dwBattleTime = 0;
						dwBattleQuitTime = 0;

						//바닥 확인
						OnStageField = -1;
						if ( smGameStage[0] ) {
							cnt = smGameStage[0]->GetFloorHeight( pX,pY,pZ ,BodyModel->heightFixed );
							lpCurPlayer->OnStageField = 0;
							if ( cnt==CLIP_OUT && smGameStage[1] ) {
								lpCurPlayer->OnStageField = 1;
							}
						}
					}

					CheckCharForm();
					//플레이어 죽음
					sinSetLife( smCharInfo.Life[1]/2 );
					ResetEnergyGraph( 0 );						//에너지 그래프 첵크 초기화
					ReformCharForm();					//캐릭터 정보 인증
					MoveFlag = FALSE;

					ReStartOptionIndex = 0;
					ReStartFlag = 0;
					//cInterFace.ReleaseReStartImage();

				}
				else {
					frame = MotionInfo->EndFrame*160-80;
				}

				//죽었을때 상점 거래 안됨 취소 시킴
				if ( cTrade.OpenFlag && !dwTradeMaskTime ) {
					SendRequestTrade( cTrade.TradeCharCode , 3 );			//거래 취소 요구
					cTrade.CancelTradeItem();								//거래창 닫기
				}

				// pluto 부활주문서 있어도 마을로 가는 버그 FrameCounter== 이렇게 있던거 >= 요걸로 땜빵 ㅋㅋㅋ
				if ( FrameCounter>=70*10 && lpCurPlayer->OnStageField>=0 ) {
					//인벤토리의 지정한 아이템을 찾아 검색하여 찾는다
					sITEMINFO *lpItemInfo = 0;

					if ( StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_CASTLE ) 
						lpItemInfo = FindItemFromCode(sinBC1|sin05);

//					if ( !lpItemInfo ) 
//						lpItemInfo = FindItemFromCode(sinBI1|sin04);		//부활 주문서

					if ( lpItemInfo || PlayUsed_Resurrection ) {
						if ( lpItemInfo ) {
							SendUseItemCodeToServer( lpItemInfo );
							cInvenTory.DeleteInvenItemToServer(lpItemInfo->CODE  , lpItemInfo->ItemHeader.Head , lpItemInfo->ItemHeader.dwChkSum );
						}

						lpCurPlayer->SetMotionFromCode( CHRMOTION_STATE_RESTART );		//시작모션
						StartEffect( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ, EFFECT_GAME_START1 );
						SetDynLight( lpCurPlayer->pX,lpCurPlayer->pY,lpCurPlayer->pZ, 100, 100,100,0, 200 );
						CharPlaySound( lpCurPlayer );

						sinSetLife( lpCurPlayer->smCharInfo.Life[1]/2 );
						ResetEnergyGraph( 4 );								//에너지 그래프 첵크 초기화
						lpCurPlayer->MoveFlag = FALSE;
						RestartPlayCount = 350;								//5초 동안 무적
						ReStartFlag = 0;
						PlayUsed_Resurrection = 0;

					}
				}

			}
			else {

				if ( MotionLoop ) MotionLoop--;

				if ( MotionInfo->State==CHRMOTION_STATE_YAHOO )				//야호 동작
					SendClanYahooMotion();

				if ( MotionInfo->State==CHRMOTION_STATE_EAT ) 
				{
					if ( UseEtherCoreCode )
					{
						if ( OnStageField<0 || 
							( StageField[OnStageField]->FieldCode!=rsSOD_FIELD && StageField[OnStageField]->FieldCode!=QUEST_ARENA_FIELD ) ) {

							//필드 시작 ( 귀환용 )
							switch( UseEtherCoreCode ) 
							{
							case (sinEC1|sin01):
								SaveGameData();
								WarpStartField( START_FIELD_NUM , &pX, &pZ );			//초보마을
								SetPosi( pX,0, pZ ,0,0,0 );
								break;
							case (sinEC1|sin02):
								SaveGameData();
								WarpStartField( START_FIELD_NEBISCO , &pX, &pZ );		//페허마을
								SetPosi( pX,0, pZ ,0,0,0 );
								break;
							case (sinEC1|sin04):
								SaveGameData();
								WarpStartField( START_FIELD_MORYON , &pX, &pZ );		//필리아마을
								SetPosi( pX,0, pZ ,0,0,0 );
								break;
							}

							TraceCameraPosi.x = pX;
							TraceCameraPosi.y = pY;
							TraceCameraPosi.z = pZ;
							TraceTargetPosi.x = pX;
							TraceTargetPosi.y = pY;
							TraceTargetPosi.z = pZ;

							StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
							SkillPlaySound( SKILL_SOUND_LEARN , pX,pY,pZ );			//스킬 효과음
							RestartPlayCount = 700;		//10초 동안 무적
						}
						MoveFlag = 0;
						MouseButton[0]=0;
						dwNextMotionCode = 0;
						UseEtherCoreCode = 0;
					}
					else {
						//물약갯수 비교
						ComparePotion();
					}

				}

				if ( lpTransVirtualPotion ) {
					//가상 포션 실행
					x = (smCharInfo.Life[1]*40)/100; //총 HP의 40% 까지만 적용
					if ( lpTransVirtualPotion->WParam<x ) x=lpTransVirtualPotion->WParam;
					sinSetLife( sinGetLife()+x );

					sinSetMana( sinGetMana()+lpTransVirtualPotion->LParam );
					sinSetStamina( sinGetStamina()+lpTransVirtualPotion->SParam );
					ResetEnergyGraph( 3 );	//에너지 그래프 첵크 초기화

					//메모리 제거 ( 흔적을 없애자 )
					ZeroMemory(lpTransVirtualPotion,sizeof(smTRANS_COMMAND) );
					delete lpTransVirtualPotion;
					lpTransVirtualPotion = 0;
				}

				//무기바꾸기 예약 실행
				if ( sinChangeSetFlag && !MotionLoop ) {
					cInvenTory.ChangeABItem( sinChangeSetFlag );
					sinChangeSetFlag = 0;
				}

				if ( dwNextMotionCode && !MotionLoop ) {

					//다음 동작 예약 실행
					if ( SetMotionFromCode( dwNextMotionCode )==FALSE ) {
						SetMotionFromCode( CHRMOTION_STATE_STAND );
					}
					else {
						if ( UseEtherCoreCode && dwNextMotionCode==CHRMOTION_STATE_EAT ) {
							//귀환 아이템
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
							SkillPlaySound( SKILL_SOUND_LEARN , pX,pY,pZ );			//스킬 효과음
						}
					}
					dwNextMotionCode = 0;
				}
				else {
					if ( MotionInfo->State == CHRMOTION_STATE_ATTACK || MotionInfo->State == CHRMOTION_STATE_SKILL ) {

						if ( MotionInfo->State==CHRMOTION_STATE_SKILL && AttackSkil )				//스킬동작 종료
							EndSkill();

						if ( AttackSkil && MotionLoop ) {
							frame = MotionInfo->StartFrame*160;
							//스킬 공격을 시도
							PlaySkillLoop( AttackSkil , this );
						}
						else {
							if ( !AttAutoCont && MouseButton[0]==0 && MouseButton[1]==0 && lpCharMsTrace && lpCharMsTrace==chrAttackTarget ) {
								//공격 취소
								if ( CancelAttack()==TRUE )
									MoveFlag = FALSE;
							}
							if ( MoveFlag && !MsTraceMode ) {
								Angle.y = GetPlayMouseAngle();
							}
						}
					}
					else
						if ( MotionInfo->State == CHRMOTION_STATE_EAT ) {
							if ( !AttAutoCont && MouseButton[0]==0 && MouseButton[1]==0 && lpCharMsTrace && lpCharMsTrace==chrAttackTarget ) {
								//공격 취소
								if ( CancelAttack()==TRUE )
									MoveFlag = FALSE;
							}
						}

					if ( MotionInfo->Repeat == TRUE ) {
						frame = (MotionInfo->StartFrame*160)+(frame - MotionInfo->EndFrame*160);
					}
					else {
						if ( !MotionLoop )	{//반복 모션
							if ( dwNextMotionCode ) {
								//다음 동작 예약 실행
								if ( SetMotionFromCode( dwNextMotionCode )==FALSE ) {
									SetMotionFromCode( CHRMOTION_STATE_STAND );
								}
								dwNextMotionCode = 0;
							}
							else {
								SetMotionFromCode( CHRMOTION_STATE_STAND );
							}
						}
					}
				}
			}

			////////////// 공격 속도 설정 ///////////////////////////////////
			AttackSpeed = GetAttackSpeedMainFrame( smCharInfo.Attack_Speed );

			if ( dwActionItemTwoHand )	
				AttackSpeed+=16;

			for(cnt=0;cnt<10;cnt++) {
				if ( ContinueSkill[cnt].Flag ) {
					if ( ContinueSkill[cnt].CODE==SKILL_SWIFT_AXE ) {
						if ( (dwActionItemCode&sinITEM_MASK2)==sinWA1 ) {
							//스위프트액스 공격속도 가중
							x = ContinueSkill[cnt].Point-1;
							if ( x>=0 && x<10 ) {
								AttackSpeed += (AttackSpeed*SkillLevels<SKILL_SWIFT_AXE, SkillColumn::Speed>()[x])/100;
					//		if ( AttackSpeed>336 ) AttackSpeed=336;		//약 8.5	// pluto 공속 제한 해제 // 장별 - 스위프트액스 공속 제한 진짜 해제
							}
							break;
						}
					}
				}
			}
			// Inpes (with a dagger), Rage (with a vambrace) and Hyper Sonic (with its weapons) quicken the attack motion like
			// Swift Axe; Advent Midranda adds to it.
			AttackSpeed += (AttackSpeed*( AssassinMotionSpeedPercent( dwActionItemCode )+MartialArtistMotionSpeedPercent( dwActionItemCode )+
				TierFiveMotionSpeedPercent( dwActionItemCode ) ))/100 +
				ShamanMotionSpeedBonus();
			//////////////////////////////////////////////////////////////////


			if ( !MotionLoop ) {
				//공격 이펙트 초기화
				AttackEffect = 0;
			}

			MotionEvent = 0;
		}

		if ( AttackAnger>0 )
			AttackAnger--;

		//무기 속성 이펙트
		if ( dwWeaponEffectTime ) {
			if ( dwWeaponEffectTime<dwPlayTime ) {
				dwWeaponEffectTime = 0;
				WeaponEffect = 0;
			}
		}

		wStickItems[ smPLAYBUFF_ITEM_SKIL ] = AttackSkil;


		if ( WaterHeight!=CLIP_OUT && WaterHeight>pY && WaterHeight<(pY+32*fONE) && OnStageField>=0 ) {

			dist = 0;
			cnt = 0x3F;
			switch( MotionInfo->State ) {
			case CHRMOTION_STATE_WALK:
				cnt = 0x1F;
				dist = 8;
				break;
			case CHRMOTION_STATE_RUN:
				dist = 14;
			case CHRMOTION_STATE_ATTACK:
			case CHRMOTION_STATE_SKILL:
				cnt = 0xF;
				break;				
			}

			if ( (Counter&cnt)==0 ) {
				GetMoveLocation( 0 , 0, dist<<FLOATNS , 0, Angle.y , 0 );
				StartTerrainEffect( pX+GeoResult_X, WaterHeight+128, pZ+GeoResult_Z, EFFECT_TERRAIN_WAVE);
/*
				GetMoveLocation( ((rand()%40)-20)<<FLOATNS , 0, (dist+((rand()%40)-20))<<FLOATNS , 0, Angle.y , 0 );
				StartTerrainEffect( pX+GeoResult_X, WaterHeight, pZ+GeoResult_Z, EFFECT_TERRAIN_WAVE);

				GetMoveLocation( ((rand()%40)-20)<<FLOATNS , 0, (dist+((rand()%40)-20))<<FLOATNS , 0, Angle.y , 0 );
				StartTerrainEffect( pX+GeoResult_X, WaterHeight, pZ+GeoResult_Z, EFFECT_TERRAIN_WAVE);
*/
			}
		}

		//PlayBuff에 동작 저장
		SavePlayBuff();
		break;

	case 1:	//펭귄
		break;

	case 5:	//몬스터

		if ( PlaySlowCount ) {
			if ( PlaySlowSpeed ) {
				moveStep = (SERVER_CHAR_SKIP*PlaySlowSpeed)>>8;
				frameStep = (SERVER_CHAR_FRAME_STEP*PlaySlowSpeed)>>8;
			}
			else {
				moveStep = SERVER_CHAR_SKIP>>1;
				frameStep = SERVER_CHAR_FRAME_STEP>>1;
			}
		}
		else {
			moveStep = SERVER_CHAR_SKIP;
			frameStep = SERVER_CHAR_FRAME_STEP;
		}

		if ( MotionInfo->State == CHRMOTION_STATE_WARP ) {
			//워프 동작
			frame += frameStep;

			if ( frame>MotionInfo->EndFrame*160 ) {
				Close();
				return TRUE;
			}
			SavePlayBuff2();
			FrameCounter+=3;
			break;
		}

		//뱀피릭 머신 움직이지 않도록
		//if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_VAMPRICMACHINE || smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_DOOR )
		if ( DontMoveFlag )	moveStep = 0;


		//바벨 출현 유지중
		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL ) {
			if ( smCharInfo.Life[0]>0 )	dwBabelPlayTime = dwPlayServTime+5000;
		}
/*
		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) {
			if ( smCharInfo.Life[0]>0 )	dwKelvezuPlayTime = dwPlayServTime+5000;
		}
*/
		if ( MotionInfo->State && MotionInfo->State<0x100 && moveStep ) {
			if ( MotionInfo->State==CHRMOTION_STATE_WALK || MotionInfo->State==CHRMOTION_STATE_RUN ) {
				OldPos.x = pX;
				OldPos.y = pY;
				OldPos.z = pZ;

				if ( sMoveStepCount[0] ) {
					//이동 스텝 수동 설정
					if ( sMoveStepCount[1] ) moveStep *= sMoveStepCount[1];

					for(cnt=0;cnt<sMoveStepCount[0];cnt++) {
						MoveAngle( moveStep );
						if ( MotionInfo->State==CHRMOTION_STATE_RUN ) 
							MoveAngle( moveStep );
					}
				}
				else {

					if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS && smCharInfo.dwCharSoundCode==snCHAR_SOUND_DARKKNIGHT ) {
						//둠로드
						MoveAngle( moveStep*2 );
					}
					else
						MoveAngle( moveStep );

					if ( MotionInfo->State==CHRMOTION_STATE_RUN ) {
						if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_GREVEN ) {
							//공룡 달리기 무지 빨리
							if ( lpTargetPlayInfo && TragetTraceMode ) {
								SetTargetPosi2( lpTargetPlayInfo->Position.x>>FLOATNS , 
									lpTargetPlayInfo->Position.z>>FLOATNS);
							}
							MoveAngle( moveStep*2 );
							MoveAngle( moveStep*2 );
						}
						else {
							if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_WOLVERLIN ) {
								//울버린 달리기
								if ( lpTargetPlayInfo && TragetTraceMode ) {
									SetTargetPosi2( lpTargetPlayInfo->Position.x>>FLOATNS , 
										lpTargetPlayInfo->Position.z>>FLOATNS);
								}
								MoveAngle( moveStep*2 );
							}
							else 
								MoveAngle( moveStep );
						}
					}
				}

				if ( MotionInfo->State!=CHRMOTION_STATE_WALK && MotionInfo->State!=CHRMOTION_STATE_RUN ) 
					SetMotionFromCode( CHRMOTION_STATE_WALK );


				
				if ( OverLapPosi || pX!=OldPos.x || pZ!=OldPos.z ) {
						lpCharOverLap = CheckOtherPlayPosi( pX , pY, pZ );
						if ( lpCharOverLap ) {
							if ( !OverLapPosi ) {
								pX = OldPos.x;
								pZ = OldPos.z;
								lpCharOverLap = CheckOtherPlayPosi( pX , pY, pZ );
							}

							if ( lpCharOverLap ) {
								OverLapPosi = TRUE;
								OverLapPosi2 = FALSE;
							}
							else {
								OverLapPosi = FALSE;
								OverLapPosi2 = TRUE;
							}

						}
						else {
							OverLapPosi = FALSE;
							OverLapPosi2 = FALSE;
						}
				}
				if ( !OverLapPosi ) lpCharOverLap=0;
			}
			else {
				if ( MotionInfo->State!=CHRMOTION_STATE_STAND ) SetMotionFromCode( CHRMOTION_STATE_STAND );
			}
		}

		frame += frameStep;

		if ( frame>MotionInfo->EndFrame*160 ) {

			if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
				frame = MotionInfo->EndFrame*160;
			}
			else {

				if ( MotionInfo->State==CHRMOTION_STATE_EAT && PotionLog==1 ) {
					//물약 사용 성공
					smCharInfo.Life[0] += (smCharInfo.Life[1]>>1);
					if ( smCharInfo.Life[0]>smCharInfo.Life[1] )
						smCharInfo.Life[0] = smCharInfo.Life[1];
				}

				if ( smMonsterInfo.SkillCurse && smCharInfo.Brood!=smCHAR_MONSTER_USER ) {
					if ( MotionInfo->State==CHRMOTION_STATE_ATTACK ) {
						lpTargetPlayInfo = 0;
					}

					if ( lpTargetChar && MotionInfo->State==CHRMOTION_STATE_SKILL)  {
						lpTargetChar->PlayHolyPower[0] = GetRandomPos( 10,20 );
						lpTargetChar->PlayHolyPower[1] = 16*20;
						lpTargetChar = 0;
					}
				}

				if ( (lpTargetPlayInfo || TargetMoveCount ) && MotionInfo->State<0x100 )
					PosBeginCount ++;

				if ( MotionInfo->Repeat == TRUE ) {
					frame = (MotionInfo->StartFrame*160)+(frame - MotionInfo->EndFrame*160);
				}
				else {
					if ( MotionInfo->State == CHRMOTION_STATE_DAMAGE && !PlayStunCount && !PlayStopCount && 
						SetMotionFromCode( CHRMOTION_STATE_WALK ) ) 
					{
						TargetMoveCount = 2;
					}
					else
						SetMotionFromCode( CHRMOTION_STATE_STAND );
					AutoMoveStep = 1;
				}

				if ( PosBeginCount>4 ) {
					x = (pX-PosBeginMove.x)>>FLOATNS;
					z = (pZ-PosBeginMove.z)>>FLOATNS;
					dist = x*x+z*z;

					PosBeginMove.x = pX;
					PosBeginMove.z = pZ;
					PosBeginCount = 0;

					if ( dist<(32*32) ) {
						SetTargetPosi( PosiAround.x>>FLOATNS , PosiAround.z>>FLOATNS );
						TragetTraceMode = 0;

						y = (rand()%ANGLE_90)-ANGLE_45;
						Angle.y = (Angle.y+y)&ANGCLIP;

						TargetMoveCount = 10;
						OverLapPosi2 = FALSE;

						ptNextTarget.x = 0;
						ptNextTarget.y = 0;
						ptNextTarget.z = 0;

						if ( !SetMotionFromCode( CHRMOTION_STATE_RUN ) ) {
							SetMotionFromCode( CHRMOTION_STATE_WALK );
						}

						//lpTargetPlayInfo = 0;
						goto Skip_5;
					}
				}

				if ( TargetMoveCount>0 ) {
					TargetMoveCount--;
					if ( TargetMoveCount<=0 ) SetMotionFromCode( CHRMOTION_STATE_STAND );
				}

				if ( DistAroundDbl && ( MotionInfo->State==CHRMOTION_STATE_WALK ||
					MotionInfo->State==CHRMOTION_STATE_RUN ) ) {
					//거리를 벗어난경우 처리
					x = (pX-PosiAround.x)>>FLOATNS;
					z = (pZ-PosiAround.z)>>FLOATNS;
					dist = x*x+z*z;
					if ( dist>DistAroundDbl ) {
						SetTargetPosi( PosiAround.x>>FLOATNS , PosiAround.z>>FLOATNS );
						ptNextTarget.x = ptNextTarget.z = 0;
						TargetMoveCount = 6;
						TragetTraceMode = 0;
					}
				}

				if ( !TargetMoveCount && ptNextTarget.x && ptNextTarget.z ) {

					SetTargetPosi( ptNextTarget.x>>FLOATNS , ptNextTarget.z>>FLOATNS);
					TragetTraceMode = TRUE;

					if ( OverLapPosi && lpCharOverLap ) {
						//캐릭터가 겹쳐 있음 ( 떨어지도록 노력 함 )
						Angle.y = GetRadian2D( lpCharOverLap->pX>>FLOATNS , lpCharOverLap->pZ>>FLOATNS ,
							pX>>FLOATNS , pZ>>FLOATNS );

						SetMotionFromCode( CHRMOTION_STATE_WALK );
						OverLapPosi2 = FALSE;
						AutoMoveStep = 0;
					}
					else {
						if ( AutoMoveStep<=0 ) {
							if ( MotionInfo->State==CHRMOTION_STATE_STAND ) {
								//지능에 비례한 이동
								AutoMoveStep = smMonsterInfo.IQ - 5;
								if ( AutoMoveStep<0 ) AutoMoveStep=0;

								x = (pX-ptNextTarget.x)>>FLOATNS;
								z = (pZ-ptNextTarget.z)>>FLOATNS;
								dist = x*x+z*z;

								if ( smMonsterInfo.IQ>=6 && dist<(64*8*64*8) ) {
									if ( SetMotionFromCode( CHRMOTION_STATE_RUN ) ) {
										AutoMoveStep<<=2;			//달리기는 좀더 오래
									}
									else
										SetMotionFromCode( CHRMOTION_STATE_WALK );
								}
								else
									SetMotionFromCode( CHRMOTION_STATE_WALK );
							}
							else
								SetMotionFromCode( CHRMOTION_STATE_STAND );
						}
						else {
							SetTargetPosi2( ptNextTarget.x>>FLOATNS , ptNextTarget.z>>FLOATNS);
							AutoMoveStep--;
						}
					}

					ptNextTarget.x = 0;
					ptNextTarget.y = 0;
					ptNextTarget.z = 0;
				}

				//몬스터 물약 사용
				if ( smMonsterInfo.PotionCount ) {
					cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
					if ( cnt<30 ) {
						if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_MAGICMASTER ) {
							//매직마스터는 물약대신 힐링
							smTransCommand.code = smTRANSCODE_PROCESS_SKILL2;
							smTransCommand.size = sizeof(smTRANS_COMMAND);
							smTransCommand.WParam = SKILL_PLAY_HEALING;
							smTransCommand.LParam = dwObjectSerial;
							smTransCommand.SParam = 0;
							smTransCommand.EParam = 0;
							if ( lpLinkPlayInfo && lpLinkPlayInfo->lpsmSock ) 
								lpLinkPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );

							smCharInfo.Life[0] += (smCharInfo.Life[1]>>2);
							if ( smCharInfo.Life[0]>smCharInfo.Life[1] )
								smCharInfo.Life[0] = smCharInfo.Life[1];

						}
						else {	//일반 몬스터는 물약 사용
							SetMotionFromCode( CHRMOTION_STATE_EAT );
							PotionLog = 1;
						}

						smMonsterInfo.PotionCount--;
					}
				}

				if ( dwNextMotionCode ) {
					//다음 동작 예약 실행
					if ( SetMotionFromCode( dwNextMotionCode )==FALSE ) {
						SetMotionFromCode( CHRMOTION_STATE_STAND );
					}
					dwNextMotionCode = 0;
				}
				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_HUNGKY ) {
					//변신
					cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
					if ( cnt<30 || AttackAnger>80 ) {
						SetMotionFromCode( CHRMOTION_STATE_WARP );
						lpTargetPlayInfo = 0;
					}
				}

				// 박재원 - 복날 이벤트
				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BEBECHICK ) // 아기 꼬꼬 -> 아빠 꼬꼬 로 변신
				{
					//변신
					cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
					if ( cnt<30 || AttackAnger>80 ) {
						SetMotionFromCode( CHRMOTION_STATE_WARP );
						lpTargetPlayInfo = 0;
					}
				}

				if( smCharInfo.dwCharSoundCode == snCHAR_SOUND_DEADHOPT )	// pluto 언데드 킹호피 변신
				{
					cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
                    if( cnt < 20 || AttackAnger > 80 )
					{
						SetMotionFromCode( CHRMOTION_STATE_WARP );
						lpTargetPlayInfo = 0;
					}
				}

			}
		}
Skip_5:
		if ( DontMoveFlag==2 ) {
			//각도 고정
			Angle.x = 0;
			Angle.y = 0;
			Angle.z = 0;
		}
		SavePlayBuff2();

		if ( lpMasterPlayInfo && HoSkillCode && lpMasterPlayInfo->lpsmSock && smCharInfo.Life[0]>0 ) {

			if ( lpMasterPlayInfo->lpLinkChar!=this ) {
				smCharInfo.Life[0]=0;
				SetMotionFromCode( CHRMOTION_STATE_DEAD );
			}
			else {
				//소환 몹 거리 조절
				x = (lpMasterPlayInfo->Position.x - pX)>>FLOATNS;
				z = (lpMasterPlayInfo->Position.z - pZ)>>FLOATNS;
				dist = x*x+z*z;
				if ( dist>=(500*500) ) {
					if ( lpStage ) {
						y = lpStage->GetHeight( lpMasterPlayInfo->Position.x,lpMasterPlayInfo->Position.z );
						if ( y<0 ) {
							smCharInfo.Life[0]=0;
							SetMotionFromCode( CHRMOTION_STATE_DEAD );
						}
					}
					if ( smCharInfo.Life[0]>0 ) {
						pX = lpMasterPlayInfo->Position.x;
						pY = lpMasterPlayInfo->Position.y;
						pZ = lpMasterPlayInfo->Position.z;

						ptNextTarget.x = ptNextTarget.z = 0;
						TargetMoveCount = 0;
						TragetTraceMode = 0;

						lpTargetChar = 0;

					}
				}
				else if ( dist>=(300*300) || (!lpTargetChar && dist>=(150*150)) ) {
					SetTargetPosi( lpMasterPlayInfo->Position.x>>FLOATNS , lpMasterPlayInfo->Position.z>>FLOATNS );
					TargetMoveCount = 2;
					TragetTraceMode = 0;
					lpTargetChar = 0;
					if ( MotionInfo->State!=CHRMOTION_STATE_DEAD && ( MotionInfo->State>=0x100 || MotionInfo->State==CHRMOTION_STATE_STAND ) ) {
						if ( !SetMotionFromCode( CHRMOTION_STATE_RUN ) )
							SetMotionFromCode( CHRMOTION_STATE_WALK );
					}
				}
			}
		}

		if ( dwLinkObjectCode ) {
			switch( smCharInfo.dwCharSoundCode ) {
				case snCHAR_SOUND_NPC_SKILLMASTER:
				case snCHAR_SOUND_NPC_MAGICMASTER:

					if ( smCharInfo.Life[0]<=(smCharInfo.Life[1]>>4) ) {
						//스킬마스터를 이겼다!
						smCharInfo.Life[0] = (smCharInfo.Life[1]>>4);
						lpTargetPlayInfo = 0;
						lpTargetChar = 0;
						SetMotionFromCode( CHRMOTION_STATE_STAND );
						//smCharInfo.State=smCHAR_STATE_NPC;
						ActionPattern = 12;	
						PosiAround.x = pX;
						PosiAround.y = pY;
						PosiAround.z = pZ;
						DistAroundDbl =  256*256;
						if ( lpLinkPlayInfo && lpLinkPlayInfo->dwObjectSerial==dwLinkObjectCode && lpLinkPlayInfo->lpsmSock ) {
							rsProcessQuest( lpLinkPlayInfo , this , SIN_QUEST_CODE_CHANGEJOB4  , dwObjectSerial );
						}
						lpChar = rsGetLinkChar( this );		//연결캐릭 삭제
						if ( lpChar ) {
							lpChar->SetMotionFromCode(CHRMOTION_STATE_DEAD);
							lpChar->smCharInfo.Life[0]=0;
						}
						/*
						else {
							chrAutoPlayer[cnt].Close();
							((STG_AREA *)chrAutoPlayer[cnt].lpExt1)->MonsterCount--;
							((STG_AREA *)chrAutoPlayer[cnt].lpExt1)->DeleteMonTable( &chrAutoPlayer[cnt] );
						}
						*/
					}
					else {
						if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_MAGICMASTER ) {
							//레이몬 순간이동 회피
							if ( (rand()%100)<3 && MotionInfo->State!=CHRMOTION_STATE_SKILL && MotionInfo->State!=CHRMOTION_STATE_EAT ) {
								if ( lpLinkPlayInfo ) {
									x = (pX-lpLinkPlayInfo->Position.x)>>FLOATNS;
									z = (pZ-lpLinkPlayInfo->Position.z)>>FLOATNS;
									dist = x*x+z*z;
									if ( dist<(300*300) ) {
										pX = QUEST_ARENA_NPC_POS_X + ((rand()%600)-300)*fONE;
										pZ = QUEST_ARENA_NPC_POS_Z + ((rand()%600)-300)*fONE;
									}
								}
							}
						}
					}
					break;

				case snCHAR_SOUND_HESTIAN:
					if ( smCharInfo.Life[0]<=0 ) rsChangeJob5QuestHestianDefeated( this );
					break;

				case snCHAR_SOUND_FURY:

					if ( smCharInfo.Life[0]<=0 && !smMonsterInfo.PotionCount && smCharInfo.Life[1]>1 ) {
						//스킬마스터를 이겼다!
						if ( lpLinkPlayInfo && lpLinkPlayInfo->dwObjectSerial==dwLinkObjectCode && lpLinkPlayInfo->lpsmSock ) {
							rsProcessQuest( lpLinkPlayInfo , this , HAQUEST_CODE_FURYOFPHANTOM  , dwObjectSerial );
							smCharInfo.Life[1] = 1;
						}
					}
					break;
			}
		}

		if ( lpTargetChar ) {
			if ( smMonsterInfo.SkillCurse && smCharInfo.Brood!=smCHAR_MONSTER_USER && lpTargetChar->smCharInfo.Brood!=smCHAR_MONSTER_USER ) {
				//몬스터 공격력 강화용
				if ( MotionInfo->State<0x100 ) {
					TargetMoveCount = 1;
					AutoMoveStep = 1;
					lpTargetChar = 0;
				}
			}
			else if ( lpTargetChar->Flag && !PlayStunCount && !PlayStopCount ) {

				dist = smCharInfo.Shooting_Range+32;			//슈팅 거리가 몬스터의 공격 거리
				if ( dist<80 ) dist = 80;						//거리 보정

				if ( MotionInfo->State!=CHRMOTION_STATE_DAMAGE && 
					MotionInfo->State!=CHRMOTION_STATE_DEAD &&
					MotionInfo->State!=CHRMOTION_STATE_EAT ) {

					if ( MotionInfo->State!=CHRMOTION_STATE_ATTACK &&
						MotionInfo->State!=CHRMOTION_STATE_SKILL && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {

							cnt = GetDistanceDbl( pX , pZ , lpTargetChar->pX, lpTargetChar->pZ );

							dist = dist>>FLOATNS;
							dist *= dist;

							if ( cnt<dist && abs(pY-lpTargetChar->pY)<64*fONE ) {

								PosBeginMove.x = 0;
								PosBeginMove.z = 0;	
								PosBeginCount = 0;

								dwLastTransTime = dwPlayServTime;		//최근 활성화된 시간

								SetMotionFromCode( CHRMOTION_STATE_ATTACK );

								if ( smMonsterInfo.SkillRating>0 && MotionInfo->State==CHRMOTION_STATE_ATTACK ) {
									//몬스터 스킬 공격
									if ( (rand()%100)<smMonsterInfo.SkillRating )
										SetMotionFromCode( CHRMOTION_STATE_SKILL );
								}
	
								Angle.y = GetRadian2D( pX,pZ , lpTargetChar->pX, lpTargetChar->pZ );
								AttackX = lpTargetChar->pX;
								AttackY = lpTargetChar->pY;
								AttackZ = lpTargetChar->pZ;

							}
							else {
								if ( cnt>DIST_TRANSLEVEL_LOW ) {
									lpTargetChar=0;
								}
							}
						}
				}

				if ( smCharInfo.Brood!=smCHAR_MONSTER_USER ) {
					if ( FrameCounter==80 && smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {		//보스 바벨
						AttackSkillRange = 	smMonsterInfo.SkillRange*smMonsterInfo.SkillRange;

						//몬스터 생명력 재생치 구하는 함수
						smCharInfo.Life[0] += rsGetMonsterLifeRegen( this );

						if ( smCharInfo.Life[0]>smCharInfo.Life[1] || smCharInfo.Life[0]<0 )
							smCharInfo.Life[0]=smCharInfo.Life[1];
					}
				}


				if ( FrameCounter==40 && lpTargetChar ) {

					if ( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_SKILL ) {
						//SendTransAttack( 0 , lpTargetPlayInfo->lpsmSock , 0);
						AttackUserFlag = TRUE;
						AttackAnger++;				//공격 횟수 카운터
						cnt = sinGetPVPAccuracy( smCharInfo.Level , smCharInfo.Attack_Rating , lpTargetChar->smCharInfo.Level , lpTargetChar->smCharInfo.Defence );
						if ( (rand()%100)<cnt && lpTargetChar->smCharInfo.Life[0]>0 && lpTargetChar->MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
							//명중
							if ( !lpTargetChar->lpTargetPlayInfo ) {
								lpTargetChar->lpTargetChar = this;
							}
							else {
								dist = GetDistanceDbl( pX , pZ , lpTargetChar->pX, lpTargetChar->pZ );
								if ( GetDistanceDbl( pX , pZ , lpTargetChar->lpTargetPlayInfo->Position.x, lpTargetChar->lpTargetPlayInfo->Position.z )>dist ) {
									lpTargetChar->lpTargetChar = this;
									lpTargetChar->lpTargetPlayInfo = 0;
								}
							}

							// smCharInfo.Attack_Damage[0]  미스틱 처리

							if ( MotionInfo->State==CHRMOTION_STATE_SKILL && smCharInfo.Attack_Damage[0] ) {
								cnt = GetRandomPos( smMonsterInfo.SkillDamage[0] , smMonsterInfo.SkillDamage[1] );

								switch( smCharInfo.dwCharSoundCode ) {
									case snCHAR_SOUND_GUARDIAN_SAINT:
										//가디언 세인트 ( 범위 공격 )
										rsSkillDamage_AroundMonster( this );
										cnt = 0;
										break;
								}
							}
							else {
								cnt = GetRandomPos( smCharInfo.Attack_Damage[0] , smCharInfo.Attack_Damage[1] );
							}

							//소환몬스터 공격시 x8 데미지
							if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL || 
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_CHAOSCARA || 
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_HESTIAN ||
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_DEATHKNIGHT ||
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_MOKOVA ||
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ||
								smCharInfo.dwCharSoundCode==snCHAR_SOUND_MOKOVA ) 
							{		//보스
								cnt *= 8;
								if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) {
									lpTargetChar->smCharInfo.Life[0] = 0;
									cnt = 1;
								}
							}


							if ( lpTargetChar )
								cnt = Priston::Combat::AbsorbPercent( cnt , lpTargetChar->smCharInfo.Absorption );
							else
								cnt = 0;

							if ( cnt>0 ) {
								lpTargetChar->smCharInfo.Life[0] -= cnt;

								if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_WEB )	{	//소환 웹의 공격 받으면 느려진다
									if (lpTargetChar->smCharInfo.dwCharSoundCode!=snCHAR_SOUND_KELVEZU )	//켈베쥬제외
										lpTargetChar->PlaySlowCount = -36;
								}


								if ( lpTargetChar->smCharInfo.Life[0]<=0 ) {
									lpTargetChar->smCharInfo.Life[0]=0;
									lpTargetChar->SetMotionFromCode(CHRMOTION_STATE_DEAD);
									if ( lpMasterPlayInfo && lpMasterPlayInfo->lpsmSock && lpMasterPlayInfo->dwObjectSerial && lpMasterPlayInfo->dwObjectSerial==smCharInfo.Next_Exp ) {
										lpTargetChar->lpExt2 = lpMasterPlayInfo;
										//lpTargetChar->smMonsterInfo.GetExp>>=1;				//경험치 절반
										lpTargetChar->lpExt3 = this;
									}
									else {
										if ( lpMasterPlayInfo ) {
											//플레이어 연결 종료 또는 위치가 바뀜
											smCharInfo.Life[0] = 0;
											SetMotionFromCode(CHRMOTION_STATE_DEAD);
										}
										else {
											lpTargetChar = 0;
										}
									}
								}
								else {
									if ( lpTargetChar->MotionInfo->State<0x100 ) {
										lpTargetChar->SetMotionFromCode(CHRMOTION_STATE_DAMAGE);
									}
								}
							}
						}
					}
				}
			}
			else {
				SetNextTarget( 0,0,0 );
			}

			if ( lpTargetChar && (!lpTargetChar->Flag || lpTargetChar->smCharInfo.Life[0]<=0) ) {
				lpTargetChar=0;
				if ( MotionInfo->State<0x100 ) {
					TargetMoveCount = 1;
					AutoMoveStep = 1;
				}
			}

			//if ( (smCharInfo.dwCharSoundCode==snCHAR_SOUND_DEATHKNIGHT || smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) && lpTargetChar ) 
			if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_DEATHKNIGHT && lpTargetChar ) 
			{		//발렌토 얍삽이 상대 검사
				if ( GetDistanceDbl( pX, pZ , lpTargetChar->pX , lpTargetChar->pZ )>120*120 ) {
					lpTargetChar = 0;			//압삽이 상대 안함
					SetNextTarget( 0,0,0 );
				}
			}

		}


		cnt = TRUE;

		switch( smCharInfo.dwCharSoundCode ) {		//뱀피릭 머신 공격 제한 (깃발내 몬스터수 확인)
			case snCHAR_SOUND_VAMPRICMACHINE:
				//해당 몬스터 출신 깃발 의 활성화 몬스터 수
				if ( rsGetMonCountFlag( this )>3 ) cnt = FALSE;
				break;

			case snCHAR_SOUND_MYSTIC:				//죽을때 미스틱 자폭
				if ( MotionInfo->State==CHRMOTION_STATE_DEAD && FrameCounter<16 ) {
					AttackSkillRange = 	smMonsterInfo.SkillRange*smMonsterInfo.SkillRange;
					AttackUserFlag = TRUE;
					FrameCounter = 16;
				}
				if ( MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
					if ( Counter>16*60*2 ) {
						smCharInfo.Life[0]  = 0;
						SetMotionFromCode(CHRMOTION_STATE_DEAD);
						AttackSkillRange = 	smMonsterInfo.SkillRange*smMonsterInfo.SkillRange;
						AttackUserFlag = TRUE;
						FrameCounter = 16;
					}
				}
				if ( lpTargetChar && MotionInfo->State==CHRMOTION_STATE_DEAD ) {
					if ( FrameCounter==16 && lpTargetChar->MotionInfo->State!=CHRMOTION_STATE_DEAD && lpTargetChar->smCharInfo.Life[0]>0 ) {
						lpTargetChar->smCharInfo.Life[0] -= GetRandomPos( smMonsterInfo.SkillDamage[0] , smMonsterInfo.SkillDamage[1] ) * 2;
						if ( lpTargetChar->smCharInfo.Life[0]<=0 ) {
							lpTargetChar->smCharInfo.Life[0]  = 0;
							lpTargetChar->SetMotionFromCode(CHRMOTION_STATE_DEAD);
						}
					}
					lpTargetChar = 0;
				}
				break;

			case snCHAR_SOUND_CHAOSCARA:
			case snCHAR_SOUND_HESTIAN:
				if ( MotionInfo->State==CHRMOTION_STATE_SKILL && MotionInfo->KeyCode!='J' ) {
					smMonsterInfo.SkillRangeRect.left = 0;
					smMonsterInfo.SkillRangeRect.right = 0;
					smMonsterInfo.SkillRangeRect.top = 0;
					smMonsterInfo.SkillRangeRect.bottom = 0;
				}
				break;
		}

		


		//서버용 처리 ( 목표 캐릭을 추적하여 공격 하도록 설정 )
		if ( !lpTargetChar && lpTargetPlayInfo && cnt ) {
			if ( lpTargetPlayInfo->lpsmSock && !PlayStunCount && !PlayStopCount ) {

				dist = smCharInfo.Shooting_Range;			//슈팅 거리가 몬스터의 공격 거리

				if ( MotionInfo->State!=CHRMOTION_STATE_DAMAGE && 
					MotionInfo->State!=CHRMOTION_STATE_DEAD &&
					MotionInfo->State!=CHRMOTION_STATE_EAT && dist>=0 ) {
					if ( PlayAttackFromPosi( 
							lpTargetPlayInfo->Position.x ,
							lpTargetPlayInfo->Position.y ,
							lpTargetPlayInfo->Position.z ,
							dist )==TRUE ) {
						
						PosBeginMove.x = 0;
						PosBeginMove.z = 0;	
						PosBeginCount = 0;

						dwLastTransTime = dwPlayServTime;		//최근 활성화된 시간

						if ( smMonsterInfo.SkillRating>0 && MotionInfo->State==CHRMOTION_STATE_ATTACK ) {
							//몬스터 스킬 공격
							if ( (rand()%100)<smMonsterInfo.SkillRating ) { 
								if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_MAGICMASTER && (rand()%100)<20 ) {
									//매직 마스터 기력 물약먹기
									SetMotionFromCode( CHRMOTION_STATE_EAT );
									PotionLog = 2;
								}
								else if ( SetMotionFromCode( CHRMOTION_STATE_SKILL )>0 ) {
									if ( smMonsterInfo.SkillCurse ) {
										//저주 걸기 기술
										switch( smMonsterInfo.SkillCurse ) {
											case 102:	//다른 몬스터 공격력 강화 기술
												lpChar = rsFindAroundMonster( this , 200 );
												if ( lpChar ) {
													lpTargetChar = lpChar;
													lpTargetPlayInfo = 0;
													Angle.y = GetRadian2D( pX,pZ , lpTargetChar->pX, lpTargetChar->pZ );
												}
												else {
													//저주 기술 실패
													if ( SetMotionFromCode( CHRMOTION_STATE_ATTACK )==FALSE ) 
														SetMotionFromCode( CHRMOTION_STATE_STAND );
												}
												break;

											case 103:	//유저에게 저주걸기 ( 공격력 약화 )
												lpTargetPlayInfo->dwCurse_Attack_Time = dwPlayServTime+SUCCUBUS_CURSE_TIME*1000;
												lpTargetPlayInfo->dwCurse_Attack_Param = GetRandomPos( 10,15 );
												break;

											case 101:	//유저에게 저주걸기 ( 흡수력 약화 )
												lpTargetPlayInfo->dwCurse_Defence_Time = dwPlayServTime+SUCCUBUS_CURSE_TIME*1000;
												lpTargetPlayInfo->dwCurse_Defence_Param = GetRandomPos( 2,6 );

												if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_MYSTIC )
													lpTargetPlayInfo->dwCurse_Defence_Param = GetRandomPos( 10,16 );

												break;

										}
									}


									if ( smMonsterInfo.SkillRange>0 ) {
										//범위형
										//AttackSkillRange = smMonsterInfo.SkillRange*smMonsterInfo.SkillRange;
										AttackSkillRange = 0;

										if ( smMonsterInfo.SkillDistance ) {

											GetMoveLocation( 0,0, smMonsterInfo.SkillDistance*fONE , 0, Angle.y , 0 );
											x = pX+GeoResult_X;
											z = pZ+GeoResult_Z;

											dist = smMonsterInfo.SkillRange<<FLOATNS;

                                            smMonsterInfo.SkillRangeRect.left = x-dist;
                                            smMonsterInfo.SkillRangeRect.right = x+dist;
                                            smMonsterInfo.SkillRangeRect.top = z-dist;
                                            smMonsterInfo.SkillRangeRect.bottom = z+dist;
										}
									}

									switch ( smCharInfo.dwCharSoundCode ) {
										case snCHAR_SOUND_RATOO:
											//주변 몬스터를 찾아 스킬 ( 라투 주변 몬스터 스턴제거 )
											rsSkillMonster_AroundMonster( this , 200 );
											break;
										case snCHAR_SOUND_NPC_SKILLMASTER:
											cnt = rand()%100;
											if ( cnt<3 && !rsGetLinkChar(this) && lpLinkPlayInfo ) {
												if ( (cnt&1)==0 ) {
													lpChar = OpenMonsterFromSkill( SKILL_PLAY_METAL_GOLEM , pX,pY,pZ, lpLinkPlayInfo , this );
													if ( lpChar ) {
														lpChar->smCharInfo.wPlayClass[1] = fONE+5*15;		//크기 확대
														lpChar->sMoveStepCount[0] = 1;		//이동 속도 2x2
														lpChar->sMoveStepCount[1] = 2;
														//lpChar->smCharInfo.Attack_Damage[0]/=2;
														//lpChar->smCharInfo.Attack_Damage[1]/=2;
														//lpChar->smMonsterInfo.SkillDamage[0]/=2;
														//lpChar->smMonsterInfo.SkillDamage[1]/=2;
													}
												}
												else {
													lpChar = OpenMonsterFromSkill( SKILL_PLAY_RECALL_WOLVERIN , pX,pY,pZ, lpLinkPlayInfo , this );
													if ( lpChar ) {
														lpChar->smCharInfo.wPlayClass[1] = (fONE/2)+5*12;		//크기 확대
														lpChar->sMoveStepCount[0] = 1;		//이동 속도 2x2
														lpChar->sMoveStepCount[1] = 2;
														//lpChar->smCharInfo.Attack_Damage[0]/=2;
														//lpChar->smCharInfo.Attack_Damage[1]/=2;
														//lpChar->smMonsterInfo.SkillDamage[0]/=2;
														//lpChar->smMonsterInfo.SkillDamage[1]/=2;
													}
												}
											}
											break;
										case snCHAR_SOUND_NPC_MAGICMASTER:
											cnt = rand()%100;
											if ( cnt<3 && !rsGetLinkChar(this) && lpLinkPlayInfo ) {
												lpChar = OpenMonsterFromSkill( SKILL_PLAY_FIRE_ELEMENTAL , pX,pY,pZ, lpLinkPlayInfo , this );
												if ( lpChar ) {
													lpChar->sMoveStepCount[0] = 1;		//이동 속도 2x2
													lpChar->sMoveStepCount[1] = 2;
													//lpChar->smCharInfo.Attack_Damage[0]/=2;
													//lpChar->smCharInfo.Attack_Damage[1]/=2;
													//lpChar->smMonsterInfo.SkillDamage[0]/=2;
													//lpChar->smMonsterInfo.SkillDamage[1]/=2;
												}
											}
											break;
									}
								}
							}
						}
					}
				}

				EvtFrame = 0;
				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL ) {		//보스 바벨
					if ( FrameCounter==40 || FrameCounter==80 ) 
						EvtFrame = 1;
				}


				if ( (!EvtFrame && FrameCounter==40) || EvtFrame ) {
					if ( MotionInfo->State==CHRMOTION_STATE_ATTACK && 
						rsProcessAttack_SkillHolyReflection( lpTargetPlayInfo , this )==TRUE ) {

						if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_VAMPRICMACHINE ) {		//뱀피릭 머신 벌발사
							cnt = 0;
							//특정위치에 보조몬스터 강제 출현 시킴
							rsOpenSubMonster( this , snCHAR_SOUND_VAMPRICBEE , pX, pY, pZ , 4 );
						}
						else {
							if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL && (rand()%100)<60 ) {	//60%확률
								//바벨 일반공격시 스킬도 같이 적용 (범위지정)
								rsSendRangeDamage( this , lpTargetPlayInfo , 100 , fONE/2 );

								x = (lpTargetPlayInfo->Position.x - pX)>>FLOATNS;
								z = (lpTargetPlayInfo->Position.z - pZ)>>FLOATNS;
								dist = x*x+z*z;
								if ( dist>(200*200) ) {
									//원거리 70%데미지
									dm1 = smCharInfo.Attack_Damage[0];
									dm2 = smCharInfo.Attack_Damage[1];

									smCharInfo.Attack_Damage[0] = (smCharInfo.Attack_Damage[0]*70)/100;
									smCharInfo.Attack_Damage[1] = (smCharInfo.Attack_Damage[1]*70)/100;
									cnt = SendTransAttack( 0 , lpTargetPlayInfo->lpsmSock , 0);

									smCharInfo.Attack_Damage[0] = dm1;
									smCharInfo.Attack_Damage[1] = dm2;
								}
								else {
									//근거리 100% 데미지
									cnt = SendTransAttack( 0 , lpTargetPlayInfo->lpsmSock , 0);
								}

							}
							else {
								cnt = SendTransAttack( 0 , lpTargetPlayInfo->lpsmSock , 0);
							}
						}

						if ( cnt ) {
							//공격 데이타 기록
							lpTargetPlayInfo->Send_AttackCount++;
							lpTargetPlayInfo->Send_AttackDamage+=cnt;

//해외//////////////////////////////////////////////////////////////////////////////////////////////////
/*							if ( rsServerConfig.Event_Child==1 && PartyFlag!=rsHARDCORE_EVENT_FLAG )
							{
								//어린이 이벤트
								if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BUMA || 
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_SEN ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_BEEDOG ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_MINIG ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_DECOY ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_MUMMY ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_HULK ||
									smCharInfo.dwCharSoundCode==snCHAR_SOUND_SANDLEM ) {

									if ( (rand()%70)==1 ) {
										smTransCommand.size = sizeof(smTRANS_COMMAND);
										smTransCommand.code = smTRANSCODE_COMIC_SKIN;
										smTransCommand.WParam = (rand()%2)+1;
										smTransCommand.LParam = 60*10;
										smTransCommand.SParam = 0;
										smTransCommand.EParam = 0;
										lpTargetPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
									}
								}
							}
*/   /////////////////////////////////////////////////////////////////////////////////////////////////////
							//뽕망치 이벤트
							if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_HAMMER &&
								lpTargetPlayInfo->smCharInfo.SizeLevel<=0x1000 || lpTargetPlayInfo->smCharInfo.SizeLevel>0x1002 ) {

								if ( dwEventAttackParam!=lpTargetPlayInfo->dwObjectSerial ) {

									EventAttackCount = 0;
									dwEventAttackParam = lpTargetPlayInfo->dwObjectSerial;
								}

								EventAttackCount++;

								if ( EventAttackCount>=10 ) {

									smTransCommand.size = sizeof(smTRANS_COMMAND);
									smTransCommand.code = smTRANSCODE_COMIC_SKIN;
									smTransCommand.WParam = (rand()%2)+1;
									smTransCommand.LParam = 60*10;
									smTransCommand.SParam = 0;
									smTransCommand.EParam = 0;
									lpTargetPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );

									if ( smMonsterInfo.UseEventModel && smCharInfo.szModelName2[1] ) {
										//이벤트 모델 사용중

										Close();

										Priston::Text::Copy( smCharInfo.szModelName , smCharInfo.szModelName2+1 );
										SetLoadPattern( smCharInfo.szModelName );
										smCharInfo.bUpdateInfo[0]++;
										SetMotionFromCode(CHRMOTION_STATE_STAND);

									}

									smCharInfo.wPlayClass[0]=MONSTER_CLASS_NORMAL;
									smMonsterInfo.UseEventModel = 0;
								}

								TRANS_CHATMESSAGE	TransChatMessage;
								std::snprintf( TransChatMessage.szMessage , Priston::Text::Capacity(TransChatMessage.szMessage), "%s: %d " , smCharInfo.szName , EventAttackCount );
								TransChatMessage.code = smTRANSCODE_WHISPERMESSAGE;
								TransChatMessage.size = 32+lstrlen(TransChatMessage.szMessage);
								TransChatMessage.dwIP = 0;
								TransChatMessage.dwObjectSerial = dwObjectSerial;

								rsSendCommandUser2( lpTargetPlayInfo , (smTRANS_COMMAND *)&TransChatMessage );
							}
						}

						AttackUserFlag = TRUE;
						AttackAnger++;				//공격 횟수 카운터

						if ( lpTargetPlayInfo->BadPlayer==4 && lpTargetPlayInfo->lpsmSock ) {
							if ( (smCharInfo.Level+6)>lpTargetPlayInfo->smCharInfo.Level && (rand()%100)>92 ) {
								//배드 플레이어 확인 강제로 죽이기
								smTransCommand.code = smTRANSCODE_DEAD_PLAYER;
								smTransCommand.size = sizeof(smTRANS_COMMAND);
								smTransCommand.WParam = 0;
								smTransCommand.LParam = 0;
								smTransCommand.SParam = 0;
								smTransCommand.EParam = 0;
								lpTargetPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
								lpTargetPlayInfo->BadPlayer=2;		//죽인후 해제
							}
						}
					}
				}

				EvtFrame = 32;

				if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL || smCharInfo.dwCharSoundCode==snCHAR_SOUND_DEATHKNIGHT ) {		//보스 바벨
					EvtFrame = 120;
					if ( FrameCounter==EvtFrame && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {							//피 채워준다
						//몬스터 생명력 재생치 구하는 함수
						smCharInfo.Life[0] += rsGetMonsterLifeRegen( this );

						if ( smCharInfo.Life[0]>smCharInfo.Life[1] || smCharInfo.Life[0]<0 )
							smCharInfo.Life[0]=smCharInfo.Life[1];

					}
				}

				if ( FrameCounter==EvtFrame ) {
					if ( MotionInfo->State==CHRMOTION_STATE_SKILL ) {
						if ( smCharInfo.dwCharSoundCode!=snCHAR_SOUND_MYSTIC ) {				//미스틱 저주 데미지 없음
							AttackSkillRange = 	smMonsterInfo.SkillRange*smMonsterInfo.SkillRange;
							if ( !AttackSkillRange && lpTargetPlayInfo ) {
								//상대 캐릭터에 기술 공격 가함 
								rsSendTransSkillAttack( this , lpTargetPlayInfo );
							}
							AttackUserFlag = TRUE;
						}
					}
				}

			}
			else {
				SetNextTarget( 0,0,0 );
			}
		}


		if ( PlaySlowCount>0 ) 		//몬스터는 저속 상태 유지 모드로 사용 
			PlaySlowCount--;
		if ( PlayCurseLazy>0 ) PlayCurseLazy--;

		if ( PlaySlowCount<0 ) 		//몬스터는 저속 상태 유지 모드로 사용 
			PlaySlowCount++;

		if ( PlayStunCount>0 )		//몬스터는 중립 상태 유지 모드로 사용 (로어 공격 해당 )
			PlayStunCount--;

		if ( PlayStopCount>0 )		//몬스터는 움직임이 멈춰 있다
			PlayStopCount--;

		if ( PlayHolyMind[1]>0 )	//데미지 약화
			PlayHolyMind[1]--;

		if ( PlayHolyPower[1]>0 )	//데미지 강화
			PlayHolyPower[1]--;

		if ( PlayPoison[1]>0 ) {
			PlayPoison[1]--;			//독 감염
			if ( (Counter&0xF)==0 ) {
				if ( smCharInfo.Life[0]>0 && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
					smCharInfo.Life[0]-= PlayPoison[0];			//데미지 감소
					if ( smCharInfo.Life[0]<1 ) {				//죽음
						smCharInfo.Life[0]=1;
						//SetMotionFromCode( CHRMOTION_STATE_DEAD );
						PlayPoison[1] = 0;
					}
				}
			}
		}

		if ( PlayHolyIncantation[1]>0 ) {
			PlayHolyIncantation[1]--;
			if ( PlayHolyIncantation[1]==0 && smCharInfo.Brood==smCHAR_MONSTER_USER ) {
				smCharInfo.Brood=PlayHolyIncantation[0];	//smCHAR_MONSTER_USER
				smCharInfo.bUpdateInfo[0]++;
				lpMasterPlayInfo = 0;
			}
		}

		if ( UseObject_VirtualLife ) {
			//가상의 생명력
			if ( sObject_VirtualLife[0]>0 ) {
				cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
				if ( cnt<=10 ) { //10%이하 재생
					sObject_VirtualLife[0] --;
					smCharInfo.Life[0] = smCharInfo.Life[1];

					if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU && (sObject_VirtualLife[0]&0x1)==0 ) {
						//켈베쥬 (카오스 호출)
						rsOpenSubMonster( this , snCHAR_SOUND_CHAOSCARA , pX+((rand()%(200*fONE))-100*fONE), 0, pZ+((rand()%(200*fONE))-100*fONE) , 8 );
						rsOpenSubMonster( this , snCHAR_SOUND_CHAOSCARA , pX+((rand()%(200*fONE))-100*fONE), 0, pZ+((rand()%(200*fONE))-100*fONE) , 8 );
					}
					else if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_HESTIAN && (sObject_VirtualLife[0]&0x1)==0 ) {
						// Two level-117 Xetans per even life left; linked to the fighter, who sees only linked characters in the arena.
						for ( int summon=0;summon<2;summon++ ) {
							smCHAR *lpXetan = rsOpenSubMonster( this , snCHAR_SOUND_XETAN , pX+((rand()%(200*fONE))-100*fONE), 0, pZ+((rand()%(200*fONE))-100*fONE) , 8 , Priston::ChangeJob5Quest::HESTIAN_XETAN_LEVEL );
							if ( lpXetan ) {
								lpXetan->lpLinkPlayInfo = lpLinkPlayInfo;
								lpXetan->dwLinkObjectCode = dwLinkObjectCode;
							}
						}
					}
					else if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_MOKOVA && (sObject_VirtualLife[0]&0x1)==0 ) {
						//모코바 (다크가드 호출)
						rsOpenSubMonster( this , snCHAR_SOUND_DARKGUARD , pX+((rand()%(200*fONE))-100*fONE), 0, pZ+((rand()%(200*fONE))-100*fONE) , 8 );
						rsOpenSubMonster( this , snCHAR_SOUND_DARKGUARD , pX+((rand()%(200*fONE))-100*fONE), 0, pZ+((rand()%(200*fONE))-100*fONE) , 8 );
					}

				}
			}

			//출력용 생명력
			cnt = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 100 );
			sObject_DisplayLife[0] = sObject_VirtualLife[0]*100;
			sObject_DisplayLife[0] += cnt;
			sObject_DisplayLife[1] = (sObject_VirtualLife[1]+1)*100;

			if ( sObject_DisplayLife[0]<=0 && smCharInfo.Life[0]>0 ) {
				sObject_DisplayLife[0] = 1;
			}

			if ( sObject_DisplayLife[0]>sObject_DisplayLife[1] )
				sObject_DisplayLife[0] = sObject_DisplayLife[1];

		}

		FrameCounter+=3;
		break;


	case 10:	//동물
	case 11:	//NPC
		if ( MotionInfo->State && MotionInfo->State<0x100 ) {
			if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
				MoveAngle( SERVER_CHAR_SKIP );
				if ( MotionInfo->State!=CHRMOTION_STATE_WALK ) SetMotionFromCode( CHRMOTION_STATE_WALK );
			}
			else {
				if ( MotionInfo->State!=CHRMOTION_STATE_STAND ) SetMotionFromCode( CHRMOTION_STATE_STAND );
			}

		}

		frame += SERVER_CHAR_FRAME_STEP;

		if ( frame>MotionInfo->EndFrame*160 ) {

			if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
				frame = MotionInfo->EndFrame*160;
			}
			else {

				if ( MotionInfo->Repeat == TRUE ) {
					frame = (MotionInfo->StartFrame*160)+(frame - MotionInfo->EndFrame*160);
				}
				else SetMotionFromCode( CHRMOTION_STATE_STAND );



				if ( MotionInfo->State==CHRMOTION_STATE_STAND ) {
					cnt = rand()%ANGCLIP;
					if ( ((cnt>>2)&3)==0 ) {
						//때때로 하는 동작
						if ( ActionPattern==10 ) {
							if ( !SetMotionFromCode( CHRMOTION_STATE_SOMETIME ) ) {
								Angle.y = cnt&ANGCLIP;
								SetMotionFromCode( CHRMOTION_STATE_WALK );						
							}						
						}
						else {
							if ( !SetMotionFromCode( TRUE ) ) {
								Angle.y = cnt&ANGCLIP;
								SetMotionFromCode( CHRMOTION_STATE_WALK );
							}						
						}
					}
					else {
						Angle.y = cnt&ANGCLIP;
						SetMotionFromCode( CHRMOTION_STATE_WALK );
					}

					if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
						//거리를 벗어난경우 처리
						x = (pX-PosiAround.x)>>FLOATNS;
						z = (pZ-PosiAround.z)>>FLOATNS;
						dist = x*x+z*z;
						if ( dist>DistAroundDbl ) {
							SetTargetPosi( PosiAround.x>>FLOATNS , PosiAround.z>>FLOATNS );
						}
					}
				}
				else SetMotionFromCode( CHRMOTION_STATE_STAND );

				if ( OverLapPosi && lpCharOverLap ) {
					//캐릭터가 겹쳐 있음 ( 떨어지도록 노력 함 )
					Angle.y = GetRadian2D( lpCharOverLap->pX>>FLOATNS , lpCharOverLap->pZ>>FLOATNS ,
						pX>>FLOATNS , pZ>>FLOATNS );

					SetMotionFromCode( CHRMOTION_STATE_WALK );
					OverLapPosi2 = FALSE;
				}
			}
		}
		SavePlayBuff();
		FrameCounter+=3;
		break;

	case 12:	//NPC
		//######################################################################################
		// 작 성 자 : 오 영 석	 ( 서버 코드에 추가 )
		// NPC 는 smMotionInfo2 사용치 않음. NPC 는 고정이다.		
		if( smMotionInfo->NpcMotionRate[ CHRMOTION_EXT ] )
		{
			///////////////////////////////////////////////////////////////////
			if( MotionInfo->State == CHRMOTION_STATE_WARP )
			{
				//워프 동작
				frame += SERVER_CHAR_FRAME_STEP;
				if( frame > MotionInfo->EndFrame * 160 )
				{
					Close();
					return TRUE;
				}
				SavePlayBuff();
				FrameCounter+=3;
				break;
			}
			///////////////////////////////////////////////////////////////////

			int TalkCnt = 0;
			if( MotionInfo->State == CHRMOTION_STATE_WALK )
			{
				x=pX; z=pZ;
				MoveAngle( SERVER_CHAR_SKIP );

				if( x == pX && z == pZ )
				{
					TalkCnt = rand() % 100;
					TalkCnt = smMotionInfo->NpcMotionRateCnt[ TalkCnt ];

					if( TalkCnt == action && smMotionInfo->MotionInfo[ TalkCnt ].State == CHRMOTION_STATE_WALK )
					{
						//거리를 벗어난경우 처리
						x = (pX-PosiAround.x)>>FLOATNS;
						z = (pZ-PosiAround.z)>>FLOATNS;
						dist = x*x+z*z;
						if( dist > DistAroundDbl )
							SetTargetPosi( PosiAround.x>>FLOATNS, PosiAround.z>>FLOATNS );
					}
					else
					{
						frame = MotionInfo->EndFrame * 160;
                        MotionInfo->State = CHRMOTION_STATE_STAND;
					}
				}
			}

			frame += SERVER_CHAR_FRAME_STEP;
			if( frame > MotionInfo->EndFrame * 160 )
			{
				if( MotionInfo->State == CHRMOTION_STATE_WALK )
                    frame = (MotionInfo->StartFrame * 160) + (frame - MotionInfo->EndFrame * 160);
				else if( smCharInfo.dwCharSoundCode != snCHAR_SOUND_FURY )	// 퓨리는 걷지 않게
				{
					if( TalkCnt == 0 )
                        TalkCnt = rand() % 100;

					ChangeMotion( smMotionInfo->NpcMotionRateCnt[ TalkCnt ] );
					if( MotionInfo->State == CHRMOTION_STATE_WALK )
					{
						//거리를 벗어난경우 처리
						x = (pX-PosiAround.x)>>FLOATNS;
						z = (pZ-PosiAround.z)>>FLOATNS;
						dist = x*x+z*z;
						if( dist > DistAroundDbl )
							SetTargetPosi( PosiAround.x>>FLOATNS, PosiAround.z>>FLOATNS );
					}
					else
						Angle.y = rand() % ANGCLIP;
				}
				else // 퓨리 전용.
					SetMotionFromCode( CHRMOTION_STATE_STAND );
			}
		}
		//######################################################################################
		else // NpcMotionRate 값이 없다. (기존 NPC )
		{
			if ( MotionInfo->State == CHRMOTION_STATE_WARP ) {
				//워프 동작
				frame += SERVER_CHAR_FRAME_STEP;

				if ( frame>MotionInfo->EndFrame*160 ) {
					Close();
					return TRUE;
				}
				SavePlayBuff();
				FrameCounter+=3;
				break;
			}


			if ( MotionInfo->State && MotionInfo->State<0x100 ) {
				if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
					x=pX; z=pZ;

					MoveAngle( SERVER_CHAR_SKIP );

					if ( x==pX && z==pZ ) {
						Angle.y = rand()%ANGCLIP;
					}

					if ( MotionInfo->State!=CHRMOTION_STATE_WALK ) SetMotionFromCode( CHRMOTION_STATE_WALK );
				}
				else {
					if ( MotionInfo->State!=CHRMOTION_STATE_STAND ) SetMotionFromCode( CHRMOTION_STATE_STAND );
				}
			}

			frame += SERVER_CHAR_FRAME_STEP;

			if ( frame>MotionInfo->EndFrame*160 ) {

				if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
					frame = MotionInfo->EndFrame*160;
				}
				else {

					if ( MotionInfo->Repeat == TRUE ) {
						frame = (MotionInfo->StartFrame*160)+(frame - MotionInfo->EndFrame*160);
					}
					else SetMotionFromCode( CHRMOTION_STATE_STAND );



					if ( MotionInfo->State==CHRMOTION_STATE_STAND && smCharInfo.dwCharSoundCode!=snCHAR_SOUND_FURY ) {	//퓨리는 걷지 않게
						cnt = rand()%ANGCLIP;
						if ( ((cnt>>2)&3)==0 ) {
							//때때로 하는 동작
								if ( !SetMotionFromCode( TRUE ) ) {
									if ( MoveSpeed ) Angle.y = cnt&ANGCLIP;

									if ( DistAroundDbl )
										SetMotionFromCode( CHRMOTION_STATE_WALK );
									else
										SetMotionFromCode( CHRMOTION_STATE_STAND );
								}
						}
						else {
							SetMotionFromCode( CHRMOTION_STATE_STAND );
						}

						if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
							//거리를 벗어난경우 처리
							x = (pX-PosiAround.x)>>FLOATNS;
							z = (pZ-PosiAround.z)>>FLOATNS;
							dist = x*x+z*z;
							if ( dist>DistAroundDbl ) {
								SetTargetPosi( PosiAround.x>>FLOATNS , PosiAround.z>>FLOATNS );
							}
						}
					}
					else SetMotionFromCode( CHRMOTION_STATE_STAND );
	/*
					if ( OverLapPosi && lpCharOverLap ) {
						//캐릭터가 겹쳐 있음 ( 떨어지도록 노력 함 )
						Angle.y = GetRadian2D( lpCharOverLap->pX>>FLOATNS , lpCharOverLap->pZ>>FLOATNS ,
							pX>>FLOATNS , pZ>>FLOATNS );

						SetMotionFromCode( CHRMOTION_STATE_WALK );
						OverLapPosi2 = FALSE;
					}
	*/
				}
			}
		}

		SavePlayBuff();
		FrameCounter+=3;
		break;

		/*
	case 12:	//NPC
		if ( MotionInfo->State == CHRMOTION_STATE_WARP ) {
			//워프 동작
			frame += SERVER_CHAR_FRAME_STEP;

			if ( frame>MotionInfo->EndFrame*160 ) {
				Close();
				return TRUE;
			}
			SavePlayBuff();
			FrameCounter+=3;
			break;
		}


		if ( MotionInfo->State && MotionInfo->State<0x100 ) {
			if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
				x=pX; z=pZ;

				MoveAngle( SERVER_CHAR_SKIP );

				if ( x==pX && z==pZ ) {
					Angle.y = rand()%ANGCLIP;
				}

				if ( MotionInfo->State!=CHRMOTION_STATE_WALK ) SetMotionFromCode( CHRMOTION_STATE_WALK );
			}
			else {
				if ( MotionInfo->State!=CHRMOTION_STATE_STAND ) SetMotionFromCode( CHRMOTION_STATE_STAND );
			}
		}

		frame += SERVER_CHAR_FRAME_STEP;

		if ( frame>MotionInfo->EndFrame*160 ) {

			if ( MotionInfo->State == CHRMOTION_STATE_DEAD ) {
				frame = MotionInfo->EndFrame*160;
			}
			else {

				if ( MotionInfo->Repeat == TRUE ) {
					frame = (MotionInfo->StartFrame*160)+(frame - MotionInfo->EndFrame*160);
				}
				else SetMotionFromCode( CHRMOTION_STATE_STAND );



				if ( MotionInfo->State==CHRMOTION_STATE_STAND && smCharInfo.dwCharSoundCode!=snCHAR_SOUND_FURY ) {	//퓨리는 걷지 않게
					cnt = rand()%ANGCLIP;
					if ( ((cnt>>2)&3)==0 ) {
						//때때로 하는 동작
							if ( !SetMotionFromCode( TRUE ) ) {
								if ( MoveSpeed ) Angle.y = cnt&ANGCLIP;

								if ( DistAroundDbl )
									SetMotionFromCode( CHRMOTION_STATE_WALK );
								else
									SetMotionFromCode( CHRMOTION_STATE_STAND );
							}
					}
					else {
						SetMotionFromCode( CHRMOTION_STATE_STAND );
					}

					if ( MotionInfo->State==CHRMOTION_STATE_WALK ) {
						//거리를 벗어난경우 처리
						x = (pX-PosiAround.x)>>FLOATNS;
						z = (pZ-PosiAround.z)>>FLOATNS;
						dist = x*x+z*z;
						if ( dist>DistAroundDbl ) {
							SetTargetPosi( PosiAround.x>>FLOATNS , PosiAround.z>>FLOATNS );
						}
					}
				}
				else SetMotionFromCode( CHRMOTION_STATE_STAND );
			}
		}
		SavePlayBuff();
		FrameCounter+=3;
		break;
		*/



	case 99:

		if ( PlayBuffCnt==PlayBuffPosi_End ) {

			if ( MotionInfo->State!=CHRMOTION_STATE_STAND && MotionInfo->State!=CHRMOTION_STATE_DEAD && MotionInfo->State!=CHRMOTION_STATE_WARP &&
				MotionInfo->State!=CHRMOTION_STATE_ATTACK && MotionInfo->State!=CHRMOTION_STATE_SKILL )
				SetMotionFromCode( CHRMOTION_STATE_STAND );

			frame += 80;
			compFrame = frame / 160;

			if ( compFrame>=MotionInfo->EndFrame ) {
				if ( MotionInfo->Repeat ) {
					ChangeMotion( action , AnimDispMode );
				}
				else 
					frame = (MotionInfo->EndFrame)*160;

				if ( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_SKILL )
					SetMotionFromCode( CHRMOTION_STATE_STAND );

			}
			TransDelayCheck();
			PlaybackPace.Starve();
			if ( PlaybackPace.starved>Priston::Game::RemotePlaybackPace::kLateMost ) ReleaseHeldPlayKey();

		}
		else for ( int entries=PlaybackPace.Entries( PlayBuffPosi_End-PlayBuffCnt ),played=0;played<entries;played++ ) {
			playBuff = &PlayBuff[ PlayBuffCnt & PLAYBUFF_MASK ];
			OldAction = action;

			Angle.x = playBuff->angle[0];
			Angle.y = playBuff->angle[1];
			Angle.z = playBuff->angle[2];
			action  = playBuff->angle[3];

			if ( !action ) {
				action = OldAction;

				x = abs(pX - playBuff->x);
				y = abs(pY - playBuff->y);
				z = abs(pZ - playBuff->z);

				cnt = x+y+z;

				if ( cnt>32 ) {
					if ( MotionInfo->State!=CHRMOTION_STATE_WALK && MotionInfo->State!=CHRMOTION_STATE_RUN ) {

						if (cnt<512 ) {
							//걷기
							SetMotionFromCode( CHRMOTION_STATE_WALK );
						}
						else {
							//뛰기
							if ( !SetMotionFromCode( CHRMOTION_STATE_RUN ) )
								SetMotionFromCode( CHRMOTION_STATE_WALK );
						}
					}
				}
				else {
					if ( MotionInfo->State!=CHRMOTION_STATE_STAND ) {
						SetMotionFromCode( CHRMOTION_STATE_STAND );
					}
				}
			}

			pX = playBuff->x;
			pY = playBuff->y;
			pZ = playBuff->z;

			PHeight = pY;


			if ( !playBuff->dwTargetSerial ) chrAttackTarget=0;
			else {
				if ( chrAttackTarget && chrAttackTarget->dwObjectSerial==playBuff->dwTargetSerial ) {

				}
				else 
					chrAttackTarget = FindChrPlayer( playBuff->dwTargetSerial );
			}

			if ( playBuff->frame<smPLAYBUFF_FRAME_NONE ) {
//				if ( OldAction!=action ) {// || !MotionInfo->State || MotionInfo->State>=0x100 ) {

				//프레임 설정
				frame = playBuff->frame & CHAR_FRAME_MASK;

				//해당 프레임의 모델선택
				MotionSelectFrame = playBuff->frame>>CHAR_FRAME_SELSHIFT;
				if ( AnimDispMode ) {
					if ( MotionSelectFrame )
						PatDispMode = DISP_MODE_PATSUB;			//보조 모델
					else {
						PatDispMode = DISP_MODE_PATMAIN;		//주 모델
					}
				}

				if ( action ) {

					if ( PatDispMode == DISP_MODE_PATSUB )
						MotionInfo = &smMotionInfo2->MotionInfo[action];
					else
						MotionInfo = &smMotionInfo->MotionInfo[action];

					//######################################################################################
					//작 성 자 : 오 영 석
					FrameInfo.StartFrame = MotionInfo->StartFrame*160;
					FrameInfo.EndFrame   = MotionInfo->EndFrame*160;
					//######################################################################################
				}

				if ( OldMotionState!=MotionInfo->State ) {

					if ( MotionInfo->State>=0x100 && MotionInfo->State!=CHRMOTION_STATE_ATTACK && MotionInfo->State!=CHRMOTION_STATE_SKILL ) {
						//if ( MotionInfo->State!=CHRMOTION_STATE_DEAD || (OnStageField>=0 && StageField[OnStageField]->State!=FIELD_STATE_VILLAGE) ) {
							//캐릭터 사운드
							CharPlaySound( this );
						//}
					}
					else {
						//가끔 내는 몬스터 소리
						if ( smCharInfo.State==smCHAR_STATE_ENEMY && MotionInfo->State==CHRMOTION_STATE_STAND && (rand()%4)==0 )
							CharPlaySound( this );
					}

/*
					//다시 시작 이펙트
					if ( MotionInfo->State==CHRMOTION_STATE_DAMAGE )
						//피튀기는 파티클
						StartEffect( pX, pY+18*fONE, pZ, 50,50 , EFFECT_DAMAGE1 );
*/
					//if ( AttackSkil && !MotionEvent && (OldMotionState==CHRMOTION_STATE_ATTACK || OldMotionState==CHRMOTION_STATE_SKILL) ) {
					if ( !MotionEvent && (OldMotionState==CHRMOTION_STATE_ATTACK || OldMotionState==CHRMOTION_STATE_SKILL) ) {
						if ( MotionInfo->EventFrame[0] ) {
							EventAttack();				//스킵된 이벤트 실행
							//PlayAttack(TRUE);									//공격 적용
							dwAttackPlayTime = 0;		//원거리 캐릭의 공격은 제외
							ResetAttackTrans();		//AttackTrans.code = 0;
						}
						PlayAttack();									//공격 적용
					}
					MotionEvent = 0;

					if ( playBuff->wStickItems[smPLAYBUFF_ITEM_SKIL]>=0 ) {
						//스킬시작
						BeginSkill( playBuff->wStickItems[smPLAYBUFF_ITEM_SKIL] , 0 , chrAttackTarget , 0,0,0 );
						//AttackSkil = playBuff->wStickItems[smPLAYBUFF_ITEM_SKIL];
					}

					if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
						if ( MotionInfo->State==CHRMOTION_STATE_SKILL )
							BeginSkill( 0 , 0 , chrAttackTarget , 0,0,0 );

						if ( MotionInfo->State==CHRMOTION_STATE_ATTACK )
							BeginAttack_Monster();

						if ( OldMotionState==CHRMOTION_STATE_SKILL ) {
							PlayAttack();									//공격 적용
						}

					}

					switch(MotionInfo->State) {
						case CHRMOTION_STATE_RESTART:
							StartEffect( pX,pY,pZ,EFFECT_GAME_START1 );
							SetDynLight( pX,pY,pZ, 100, 100,100,0, 200 );
							CharPlaySound( this );
							break;
						case CHRMOTION_STATE_WARP:
							if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_WOLVERLIN ) {
								//순간 이동 이펙트
								StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
								SkillPlaySound( SKILL_SOUND_LEARN , pX,pY,pZ );			//스킬 효과음
								SetDynLight( pX,pY,pZ, 50, 100,70,0, 300 , 1 );
								CharPlaySound( this );
							}
							break;

						case CHRMOTION_STATE_DEAD:			//캐릭 죽음동작 시작
							FrameCounter = 0;
							switch( smCharInfo.dwCharSoundCode ) 
							{
							case snCHAR_SOUND_DEADZONE:
								AssaParticle_MonsterDeadZoneDead(this);
								break;
							case snCHAR_SOUND_HYPERMACHINE:
								AssaParticle_MonsterHyperDead(this);
								break;
							case snCHAR_SOUND_MYSTIC:
								ParkAssaParticle_MisticSpinel(this);
								break;
							case snCHAR_SOUND_DARKMAGE:
								ParkAssaParticle_DarkMageDead(this);
								break;
							}
							break;
					}
				}
			}
			else {
				frame += playBuff->frame&0xFFFF;
				//frame += 80;
			}

/*
			if ( PatDispMode==DISP_MODE_PATSUB && MotionInfo->State<0x100  ) {

				compFrame = frame / 160;

			}
*/

			AttackSkil = playBuff->wStickItems[smPLAYBUFF_ITEM_SKIL];
			EventAttack();			//공격 이벤트

			if( smCharInfo.State!=smCHAR_STATE_USER && 
				( MotionInfo->State==CHRMOTION_STATE_WALK ||  MotionInfo->State==CHRMOTION_STATE_RUN ) ) {
				//발자국 소리 ( 바곤 및 거대 몬스터 )
				if ( MotionInfo->EventFrame[0] ) {
					compFrame = frame-(MotionInfo->StartFrame*160);
					if ( MotionInfo->EventFrame[0]>(compFrame-80) && MotionInfo->EventFrame[0]<=compFrame ) {
						CharPlaySound( this );
					}
				}

				if ( MotionInfo->EventFrame[1] ) {
					compFrame = frame-(MotionInfo->StartFrame*160);
					if ( MotionInfo->EventFrame[1]>(compFrame-80) && MotionInfo->EventFrame[1]<=compFrame ) {
						CharPlaySound( this );
					}
				}
			}

			FrameStep = 80;

			if ( MotionInfo->State==CHRMOTION_STATE_EAT ) {
				//물약 먹기 동작
				if ( MotionInfo->EventFrame[0] ) {
					compFrame = frame-(MotionInfo->StartFrame*160);
					if ( MotionInfo->EventFrame[0]>(compFrame-FrameStep) && MotionInfo->EventFrame[0]<=compFrame ) {
						if ( smCharInfo.State==smCHAR_STATE_USER ) 
							cnt=pY+48*fONE;
						else
							cnt=pY+PatHeight;

						switch( PotionLog ) {
						case 1:
							StartEffect( pX,cnt,pZ, EFFECT_POTION1 );
							sinPlaySound(SIN_SOUND_EAT_POTION,GetDistVolume(pX,cnt,pZ) );			//물약먹는 소리
							break;
						case 2:
							StartEffect( pX,cnt,pZ, EFFECT_POTION2 );
							sinPlaySound(SIN_SOUND_EAT_POTION,GetDistVolume(pX,cnt,pZ) );			//물약먹는 소리
							break;
						case 3:
							StartEffect( pX,cnt,pZ, EFFECT_POTION3 );
							sinPlaySound(SIN_SOUND_EAT_POTION,GetDistVolume(pX,cnt,pZ) );			//물약먹는 소리
							break;
						case 4:
							StartEffect( pX,cnt,pZ, EFFECT_POTION3 );
							StartEffect( pX,cnt,pZ, EFFECT_POTION2 );
							StartEffect( pX,cnt,pZ, EFFECT_POTION1 );
							sinPlaySound(SIN_SOUND_EAT_POTION,GetDistVolume(pX,cnt,pZ) );			//물약먹는 소리
							break;

						case POTION_ETHERCORE:
							StartEffect( pX,pY+48*fONE,pZ, EFFECT_RETURN1 );
							SkillPlaySound( SKILL_SOUND_LEARN , pX,cnt,pZ );			//스킬 효과음
						}
						SetDynLight( pX,cnt,pZ, 50, 100,70,0, 250 , 1 );
					}
				}
			}

			compFrame = frame / 160;

			if ( compFrame<MotionInfo->StartFrame )
				frame = MotionInfo->StartFrame*160;


			if ( compFrame>=MotionInfo->EndFrame ) {
				if ( MotionInfo->Repeat ) {
					ChangeMotion( action , AnimDispMode );
				}
				else 
					frame = (MotionInfo->EndFrame)*160;

				AttackEffect = 0;
			}

/*
			if ( compFrame>=smMotionInfo->MotionInfo[action].EndFrame ) {
				if ( smMotionInfo->MotionInfo[action].Repeat ) {
					ChangeMotion( action );
				}
				else 
					frame = (smMotionInfo->MotionInfo[action].EndFrame)*160;
			}
*/

			////// 장착한 아이템 코드 확인하여 변경 사항 적용 ////////////
			if ( ( smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER ) && DisplayFlag ) {

				// 왼쪽 장착 아이템
				if ( playBuff->wStickItems[smPLAYBUFF_ITEM_LEFT]!=wStickItems[smPLAYBUFF_ITEM_LEFT] ) {
					if ( playBuff->wStickItems[smPLAYBUFF_ITEM_LEFT]>=0 ) {
						SetTool( sItem[playBuff->wStickItems[smPLAYBUFF_ITEM_LEFT]].CODE , hvPOSI_LHAND );
						HvLeftHand.ColorBlink = 0;
						HvLeftHand.DispEffect = 0;
					}
					else
						SetTool(  0 , hvPOSI_LHAND );
				}
				// 오른쪽 장착 아이템
				if ( playBuff->wStickItems[smPLAYBUFF_ITEM_RIGHT]!=wStickItems[smPLAYBUFF_ITEM_RIGHT] ) {
					if ( playBuff->wStickItems[smPLAYBUFF_ITEM_RIGHT]>=0 ) {
						SetTool( sItem[playBuff->wStickItems[smPLAYBUFF_ITEM_RIGHT]].CODE , hvPOSI_RHAND );
						HvRightHand.ColorBlink = 0;
						HvRightHand.DispEffect = 0;
					}
					else
						SetTool(  0 , hvPOSI_RHAND );
				}
				// 몸 장착 아이템( 갑옷 등 )
				if ( playBuff->wStickItems[smPLAYBUFF_ITEM_BODY]!=wStickItems[smPLAYBUFF_ITEM_BODY] ) {
					SetChrArmor( this , playBuff->wStickItems[smPLAYBUFF_ITEM_BODY] );
					wStickItems[smPLAYBUFF_ITEM_BODY] = playBuff->wStickItems[smPLAYBUFF_ITEM_BODY];
				}
			}

			

			PlayBuffCnt++;
			MoveCnt = 0;

			//분노치 변화
			//if ( (( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_DAMAGE )&& 
			//	PatDispMode==DISP_MODE_PATSUB) ) {
			// The actor's timers run once a tick, however many entries it plays.
			if ( played==0 ) {
				if ( (( MotionInfo->State==CHRMOTION_STATE_ATTACK || MotionInfo->State==CHRMOTION_STATE_DAMAGE )&& 
					smCharInfo.dwCharSoundCode==snCHAR_SOUND_MINIG) ) {
					AttackAnger+=2;
					if ( AttackAnger>100 ) AttackAnger=100;
				}
				else {
					AttackAnger-=1;
					if ( AttackAnger<=0 ) AttackAnger=0;
				}

				if ( AttackIce!=0 ) {
					//얼음 공격
					if ( AttackIce>0 && AttackIce<160 ) AttackIce ++;
					if ( AttackIce<0 ) AttackIce++;
					if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) AttackIce = 0;
				}

				if ( DispPoison!=0 ) {
					//독에 감염
					if ( DispPoison>0 && DispPoison<100 ) DispPoison ++;
					if ( DispPoison<0 ) DispPoison++;
					if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) DispPoison = 0;
				}

				if ( PlayDistortion>0 ) {
					//왜곡 기능
					PlayDistortion --;
				}
			}
				
			//바닥 확인용
			if ( (PlayBuffCnt&0x3F)==0 && smCharInfo.State!=TRUE ) {
				OnStageField = -1;
				if ( smGameStage[0] ) {
					cnt = smGameStage[0]->GetFloorHeight( pX,pY,pZ , BodyModel->heightFixed );
					OnStageField = 0;
					if ( cnt==CLIP_OUT && smGameStage[1] ) {
						OnStageField = 1;
					}
				}
			}

			if ( dwAttackPlayTime && dwAttackPlayTime<dwPlayTime ) {
				//공격 시간예약 적용
				PlayAttack( TRUE );
				dwAttackPlayTime = 0;
			}


			OldMotionState = MotionInfo->State;


			//게임 데이타 전송이 처음 되었을때 캐릭터 화면에 표시
			DisplayFlag = TRUE;		
		}

		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_WOLVERLIN && smCharInfo.State==smCHAR_STATE_ENEMY ) {
			if ( (Counter&0x1)==0 && MotionInfo->State!=CHRMOTION_STATE_DEAD && MotionInfo->State==CHRMOTION_STATE_RUN ) {
				GetMoveLocation( 0 , 0, ((rand()%48)-24)*fONE , 0, Angle.y , 0 );
				sinSetEffect( SIN_PARTICLE_SPOUT ,  pX+GeoResult_X,pY+30*fONE,pZ+GeoResult_Z , 1000 , SIN_PARTICLE_COLOR_GOLD );
			}
			if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) {
				if ( sAddColorEffect[SMC_R]>0 ) sAddColorEffect[SMC_R]--;
				if ( sAddColorEffect[SMC_G]>0 ) sAddColorEffect[SMC_G]--;
				if ( sAddColorEffect[SMC_B]>0 ) sAddColorEffect[SMC_B]--;
			}
		}

		if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS ) {
			//보스몬스터 죽음
			if ( MotionInfo->State==CHRMOTION_STATE_DEAD ) {
				if ( sAddColorEffect[SMC_R]>0 ) sAddColorEffect[SMC_R]--;
				if ( sAddColorEffect[SMC_G]>0 ) sAddColorEffect[SMC_G]--;
				if ( sAddColorEffect[SMC_B]>0 ) sAddColorEffect[SMC_B]--;
			}
			/*
			else {
				if ( RendSucess && RendPoint.z>0 && RendPoint.z<64*14*fONE && (Counter&1)==0 ) {
					sinSetEffect( SIN_PARTICLE_ROTATE_RISE ,  pX,pY ,pZ , 1000 , 0 , 1500+(smCharInfo.SizeLevel*500) );
				}
			}
			*/
		}

		if ( dwVisTenusTime && ( dwVisTenusTime<=dwPlayTime || MotionInfo->State==CHRMOTION_STATE_DEAD ) ) {
			smCharInfo.wPlayClass[1] = VisTenusScale;
			dwVisTenusTime = 0;
		}

		if ( smCharInfo.wPlayClass[1] ) {
			if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_HOBGOBLIN && smCharInfo.Level==60 ) {
				//풍선같은 산타 고블린 (맞을수록 커진다)
				cnt = ((smCharInfo.Life[1]-smCharInfo.Life[0])*460)/smCharInfo.Life[1];
				cnt += 120;
				smCharInfo.wPlayClass[1] = cnt;
			}
		}
		
		// 박재원 - 미리 모리프 이벤트(모리프를 사냥하면 모리프가 점점 커지고 미니 모리프가 나온다)
		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_NPC_MORIF && smCharInfo.Level==60 ) {
			//풍선같이 점점 커지는 모리프 (맞을수록 커진다)
			cnt = ((smCharInfo.Life[1]-smCharInfo.Life[0])*700)/smCharInfo.Life[1];
			cnt += 300;
			smCharInfo.wPlayClass[1] = cnt;
		}

		if ( smCharInfo.Life[0]!=DispLifeBar ) {
			if ( DispLifeBar<smCharInfo.Life[0] ) DispLifeBar++;
			else DispLifeBar--;
		}

		if ( MotionInfo->State == CHRMOTION_STATE_WARP ) {
			if ( FrameCounter>10 && smCharInfo.dwCharSoundCode==snCHAR_SOUND_WOLVERLIN ) {
				if ( sAddColorEffect[SMC_A]>-256 ) sAddColorEffect[SMC_A]-=8;
				if ( sAddColorEffect[SMC_R]>0 ) sAddColorEffect[SMC_R]-=8;
				if ( sAddColorEffect[SMC_G]>0 ) sAddColorEffect[SMC_G]-=8;
				if ( sAddColorEffect[SMC_B]>0 ) sAddColorEffect[SMC_B]-=8;
				DisplayAlpha = -16;
			}
		}

		//무기 속성 이펙트
		if ( dwWeaponEffectTime ) {
			if ( dwWeaponEffectTime<dwPlayTime ) {
				dwWeaponEffectTime = 0;
				WeaponEffect = 0;
			}
		}

		if ( PlayVanish>0 ) PlayVanish--;
		if ( PlayInvincible>0 )	PlayInvincible--;		//무적 아이템 사용중

		//클랜 정보 업데이트 확인
		if ( smCharInfo.ClassClan && ClanInfoNum<0 && dwClanInfoTime && (dwClanInfoTime+60*1000)<dwPlayTime ) {
			//클랜원인데 클랜정보가 업데이트 되지 않은경우 1 분 마다 재 시도
			ClanInfoNum = ReadClanInfo( smCharInfo.ClassClan );
			dwClanInfoTime = dwPlayTime;
		}
		break;

	case 101:		//확대 캐릭터

			frame += 80;
			compFrame = frame / 160;

			if ( compFrame>=MotionInfo->EndFrame ) {
				SetMotionFromCode( CHRMOTION_STATE_STAND );

//				ChangeMotion( action , AnimDispMode );
/*
				if ( MotionInfo->Repeat ) {
					ChangeMotion( action , AnimDispMode );
				}
				else 
					frame = (MotionInfo->EndFrame)*160;
*/
			}

			//######################################################################################
			//작 성 자 : 오 영 석
			if( TalkFrame )
			{
				if( TalkFrame >= lpTalkMotionInfo->EndFrame * 160 )
					TalkFrame = 0;
				else
					TalkFrame += 80;
			}
			//######################################################################################
			break;

	}

	if ( ShootingFlag ) {
		//발사형 무기 메인함수
		ShootingMain();
	}

	if ( DisplayAlpha<0 ) {
		DisplayAlpha+=4;
		if (DisplayAlpha>0) DisplayAlpha=0;
	}
	if ( DisplayAlpha>0 ) {
		DisplayAlpha-=4;
		if (DisplayAlpha<0) DisplayAlpha=0;
	}


	Counter++;
	FrameCounter++;

	return TRUE;
}

//손에 효과 주기 ( 파이곤 용 )


//가상으로 그린다 ( 실제로는 그리지 않고 값만 세팅 )




//그림자 그리기


//작 성 자 : 오 영 석


//



// 체력바 그리기




// 체력바 그리기


// 차징 게이지 그리기


//움직임에 잔상 남기기


//무기 움직임에 잔상 남기기


//캐릭터에 패턴을 설정


//받은 데미지 암화화 코드


//받은데미지 수치 초기화


//받은데미지 수치 암호화 반전


//공격 실행


//위치를 받아 예측데이타를 만들어 넣는다


//전송 받은 데이타로 PLAYBUFF에 예측 데이타를 만들어 넣는다


//통신 오류 체크하여 보정


//거리별 전송 시간차를 조절 한다


//The initial data set of opponents


//수신 받은 상대 플레이어의 데이타 설정


//수신 받은 상대 플레이어의 데이타 설정


//데이타 입수 ( 그룹 처리용 )


//데이타를 받음


//데이타를 보냄


//통신용 플레이 데이타를 지정한 버퍼에 작성 


//수신된 데이타의 장착 아이템에 이펙트 적용 


//수신된 데이타의 장착 무기에 속성 이펙트 적용 


//자신의 데이타를 소켓을 통하여 다른 곳으로 전송 ( 서버에서 클라이언트로 전송용 )


//캐릭터의 포괄적 정보를 소켓으로 상대방에 전송


//스킬시작


//몬스터 일반 공격 시작


//몬스터 스킬 시작


//몬스터 스킬 이벤트


//스킬동작종료


//스킬이벤트


//특정 상대에게 공격을 가한다 ( 상대방의 소켓값 또는 캐릭터 포인터 [둘중 선택] )


//공격 사정거리에 들어왔으면 공격 ( 좌표 와 사정거리 )




//모션부려 초기화














//패턴설정


//위치설정


//수신된 아이템 설정





//////////////////////////////// 무적모드 악용 대비 감시함수 ////////////////////////////

DWORD	Ptect_RestartCounter = 0;
DWORD	Ptect_RestartMask = 0;

//공격 마크 보안 카운터 증가


//공격 마크 보안 카운터 얻기


//캐슬 마스터 업데이트


//플레이어 클랜 마스터 확인
