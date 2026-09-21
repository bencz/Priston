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

int smCHAR::GetToolBipPoint(smCHARTOOL *ChrTool, int *nX, int *nY, int *nZ)
{

	smMATRIX *mWorld;
	POINT3D angle;
	int tx, ty, tz;
	smOBJ3D	*lpObj;
	int pframe;
	int rx, ry, rz;

	if (!DisplayFlag) return FALSE;

	tx = 0;
	ty = 0;
	tz = 0;

	memcpy(&angle, &Angle, sizeof(POINT3D));
	angle.y = (-angle.y + ANGLE_180)&ANGCLIP;
	lpObj = ChrTool->ObjBip;

	if (lpObj) {
		mWorld = &lpObj->mWorld;
		pframe = frame;

		AnimObjectTree(lpObj, pframe, angle.x, angle.y, angle.z);

		rx = tx * mWorld->_11 +
			ty * mWorld->_21 +
			tz * mWorld->_31;

		ry = tx * mWorld->_12 +
			ty * mWorld->_22 +
			tz * mWorld->_32;

		rz = tx * mWorld->_13 +
			ty * mWorld->_23 +
			tz * mWorld->_33;

		*nX = pX + (rx >> FLOATNS) + mWorld->_41;
		*nZ = pZ + (ry >> FLOATNS) + mWorld->_42;
		*nY = pY + (rz >> FLOATNS) + mWorld->_43;

		return TRUE;
	}

	return FALSE;
}

int smCHAR::GetAttackPoint(int *nX, int *nY, int *nZ)
{

	smMATRIX *mWorld;
	POINT3D angle;
	int tx, ty, tz;
	smCHARTOOL *ChrTool = 0;
	smOBJ3D	*lpObj;
	int pframe;
	int rx, ry, rz;
	/*
	if ( HvLeftHand.PatTool )
	ChrTool = &HvLeftHand;

	if ( HvRightHand.PatTool )
	*/
	ChrTool = &HvRightHand;

	if (!DisplayFlag) return FALSE;

	tx = 0;
	ty = 0;

	if (ChrTool->PatTool)
		tz = ChrTool->SizeMax / 2;
	else
		tz = 0;

	memcpy(&angle, &Angle, sizeof(POINT3D));
	angle.y = (-angle.y + ANGLE_180)&ANGCLIP;

	if (AttackObjBip && !tz && !ShootingMode)
		lpObj = AttackObjBip;
	else
		lpObj = ChrTool->ObjBip;

	if (lpObj) {
		mWorld = &lpObj->mWorld;
		pframe = frame;

		AnimObjectTree(lpObj, pframe, angle.x, angle.y, angle.z);

		rx = tx * mWorld->_11 +
			ty * mWorld->_21 +
			tz * mWorld->_31;

		ry = tx * mWorld->_12 +
			ty * mWorld->_22 +
			tz * mWorld->_32;

		rz = tx * mWorld->_13 +
			ty * mWorld->_23 +
			tz * mWorld->_33;

		*nX = pX + (rx >> FLOATNS) + mWorld->_41;
		*nZ = pZ + (ry >> FLOATNS) + mWorld->_42;
		*nY = pY + (rz >> FLOATNS) + mWorld->_43;

		return TRUE;
	}

	return FALSE;
}

int smCHAR::SetPattern( smPAT3D *pat )
{
	smPAT3D *AnimPat;

	Pattern = pat;

	if ( pat->TmParent )
		AnimPat = pat->TmParent;
	else 
		AnimPat = pat;

	HvRightHand.ObjBip = AnimPat->GetObjectFromName(szBipName_RightHand) ;

	//Left tool
	if ( (HvLeftHand.dwItemCode&sinITEM_MASK2)==sinDS1 )
		HvLeftHand.ObjBip = AnimPat->GetObjectFromName(szBipName_Shield) ;		//Shield
	else 
		HvLeftHand.ObjBip = AnimPat->GetObjectFromName(szBipName_LeftHand) ;	//Other Item

	BackObjBip[0] = AnimPat->GetObjectFromName( szBipName_BackSpine );
	BackObjBip[1] = AnimPat->GetObjectFromName( szBipName_BackSpineBow );
	BackObjBip[2] = AnimPat->GetObjectFromName( szBipName_BackSpineCross );
	ShieldObjBip = AnimPat->GetObjectFromName( szBipName_Shield2 );

//	if ( !BackObjBip[1] ) BackObjBip[1]=BackObjBip[0];
//	if ( !BackObjBip[2] ) BackObjBip[2]=BackObjBip[0];

	AttackObjBip = 0;

	//Basic attacks kicks girl (Archer, Atalanta, Assassine)
	if ( smCharInfo.JOB_CODE==3 || smCharInfo.JOB_CODE==5 )
		AttackObjBip = AnimPat->GetObjectFromName( szBipName_LFoot );

	if ( smCharInfo.JOB_CODE==7 ) //Mechanican Head butt
		AttackObjBip = AnimPat->GetObjectFromName( szBipName_Head );

	AnimPattern = AnimPat;

	PatHeight = pat->SizeHeight;
	PatWidth = (pat->SizeWidth*160)>>FLOATNS;

//	PatSizeLevel

	return TRUE;
}

int smCHAR::SetPattern2( smPAT3D *pat )
{
//	smPAT3D *AnimPat;

	Pattern2 = pat;

	return TRUE;
}

int smCHAR::SetTool( DWORD dwItemCode , int hvPosi  )
{
	Utils_Log(LOG_DEBUG, "smCHAR::SetTool: dwItemCode: %d   hvPosi: %d ", dwItemCode, hvPosi);
	char szToolMeshName[64] = {};
	int cnt,szX,szN;

	szX = szN = 0;

	if ( smCharInfo.State!=smCHAR_STATE_USER && PkMode_CharState!=smCHAR_STATE_USER ) 
		return FALSE;

	// Unknown item codes must not reuse an uninitialized model path or leave
	// an older weapon active after an equipment update.
	if ( dwItemCode && !sinGetItemInfo( dwItemCode , szToolMeshName ) )
		dwItemCode = 0;

	switch( hvPosi ) 
	{
	case hvPOSI_RHAND:
		if ( HvRightHand.ObjBip )
		{
			if ( lpDinaRightPattern )
			{
				AddRemoveDynPattern(lpDinaRightPattern);
				//smDPAT_Delete( lpDinaRightPattern );
				lpDinaRightPattern = 0;
			}
			if ( dwItemCode ) 
			{
				lpDinaRightPattern = smPattern.LoadCharactor( szToolMeshName );
				if ( lpDinaRightPattern ) 
				{
					HvRightHand.PatTool = lpDinaRightPattern->Pat;
					for( cnt=0;cnt<lpDinaRightPattern->Pat->nObj3d;cnt++) 
					{
						if ( szX<lpDinaRightPattern->Pat->obj3d[cnt]->maxY ) 
							szX=lpDinaRightPattern->Pat->obj3d[cnt]->maxY;
						if ( szN<lpDinaRightPattern->Pat->obj3d[cnt]->minY ) 
							szN=lpDinaRightPattern->Pat->obj3d[cnt]->minY;
					}
					HvRightHand.SizeMax = szX;
					HvRightHand.SizeMin = szN;
					HvRightHand.dwItemCode = dwItemCode;
					//오른쪽 도구는 손에 붙임
					HvRightHand.ObjBip = AnimPattern->GetObjectFromName(szBipName_RightHand) ;
					dwActionItemCode = dwItemCode;

					//wStickItems[smPLAYBUFF_ITEM_ACTION] = GetSinItemNumFromCode( dwActionItemCode );
					wStickItems[smPLAYBUFF_ITEM_RIGHT] = GetSinItemNumFromCode( dwItemCode );
				}
				else 
				{
					HvRightHand.PatTool = 0;
					HvRightHand.dwItemCode =0;
					wStickItems[smPLAYBUFF_ITEM_RIGHT] = -1;
				}
			}
			else 
			{
				HvRightHand.PatTool = 0;
				HvRightHand.dwItemCode =0;
				wStickItems[smPLAYBUFF_ITEM_RIGHT] = -1;
			}
		}
		else 
			return FALSE;
		break;

	case hvPOSI_LHAND:
		if ( HvLeftHand.ObjBip ) 
		{
			if ( lpDinaLeftPattern )
			{
				AddRemoveDynPattern(lpDinaLeftPattern);
				//smDPAT_Delete( lpDinaLeftPattern );
				lpDinaLeftPattern = 0;
			}
			if ( dwItemCode ) 
			{
//				lpDinaLeftPattern = smPattern.LoadCharactor( "Shield\\Ds101.ASE" );
				lpDinaLeftPattern = smPattern.LoadCharactor( szToolMeshName );
				if ( lpDinaLeftPattern ) 
				{
					HvLeftHand.PatTool = lpDinaLeftPattern->Pat;
					for( cnt=0;cnt<lpDinaLeftPattern->Pat->nObj3d;cnt++)
					{
						if ( szX<lpDinaLeftPattern->Pat->obj3d[cnt]->maxY ) 
							szX=lpDinaLeftPattern->Pat->obj3d[cnt]->maxY;
						if ( szN<lpDinaLeftPattern->Pat->obj3d[cnt]->minY ) 
							szN=lpDinaLeftPattern->Pat->obj3d[cnt]->minY;
					}
					HvLeftHand.SizeMax = szX;
					HvLeftHand.SizeMin = szN;
					HvLeftHand.dwItemCode = dwItemCode;
					wStickItems[smPLAYBUFF_ITEM_LEFT] = GetSinItemNumFromCode( dwItemCode );

					//Left tool
					if ( (dwItemCode&sinITEM_MASK2)==sinDS1 || (dwItemCode&sinITEM_MASK2)==sinOM1 )
					{
						if ( (dwItemCode&sinITEM_MASK2)==sinDS1 ) {
							//Shield
							HvLeftHand.ObjBip = AnimPattern->GetObjectFromName(szBipName_Shield) ;
						}
						else 
						{
							//메지컬 스터프
							HvLeftHand.PatTool = 0;
							HvLeftHand.dwItemCode = 0;
							wStickItems[smPLAYBUFF_ITEM_LEFT] = -1;
						}
					}
					else
					{
						HvLeftHand.ObjBip = AnimPattern->GetObjectFromName(szBipName_LeftHand) ;	//기타 활등
						dwActionItemCode = dwItemCode;
						//wStickItems[smPLAYBUFF_ITEM_ACTION] = GetSinItemNumFromCode( dwActionItemCode );
					}
				}
				else 
				{
					HvLeftHand.PatTool = 0;
					HvLeftHand.dwItemCode = 0;
					wStickItems[smPLAYBUFF_ITEM_LEFT] = -1;
				}
			}
			else 
			{
				HvLeftHand.PatTool = 0;
				HvLeftHand.dwItemCode = 0;
				wStickItems[smPLAYBUFF_ITEM_LEFT] = -1;
			}

		}
		else 
			return FALSE;
		break;
	}

	if ( dwActionItemCode ) 
	{
		if ( dwActionItemCode!=HvLeftHand.dwItemCode && dwActionItemCode!=HvRightHand.dwItemCode ) 
		{
			dwActionItemCode = 0;
			//wStickItems[smPLAYBUFF_ITEM_ACTION] = -1;
		}

		//Setting range attack
		if ( dwActionItemCode==HvLeftHand.dwItemCode ) 
			AttackToolRange = (HvLeftHand.SizeMax * 200)>>8;

		if ( dwActionItemCode==HvRightHand.dwItemCode )
			AttackToolRange = (HvRightHand.SizeMax * 200)>>8;

		cnt = 0;
		dwItemSetting = 1;
		// Claws stay on the hand in town, including newly registered tiers.
		const DWORD family = dwActionItemCode & sinITEM_MASK2;
		if ( family==sinWC1 )
			dwItemSetting = 0;
		else if ( family==sinWS1 )
		{
			// The existing model attachment distinguishes bows (left hand) from
			// crossbows (right hand). Back slots 2/3 are in-cro/in-bow respectively.
			const int item = GetSinItemNumFromCode( dwActionItemCode );
			if ( item>=0 )
				dwItemSetting = sItem[item].SetModelPosi==INVENTORY_POS_LHAND ? 3 : 2;
		}
		// Preserve the authored per-item exceptions below.
		
		while(1) 
		{
			if ( dwItemCodeFromVillage[cnt]==0 ) break;
			if ( dwItemCodeFromVillage[cnt]==dwActionItemCode )
			{
				dwItemSetting = 0;
				break;
			}
			cnt++;
		}

		cnt = 0;
		while(1) 
		{
			if ( dwItemCodeFromVillage_Bow[cnt]==0 ) break;
			if ( dwItemCodeFromVillage_Bow[cnt]==dwActionItemCode ) 
			{
				dwItemSetting = 2;
				break;
			}
			cnt++;
		}

		cnt = 0;
		while(1) 
		{
			if ( dwItemCodeFromVillage_Cross[cnt]==0 ) break;
			if ( dwItemCodeFromVillage_Cross[cnt]==dwActionItemCode )
			{
				dwItemSetting = 3;
				break;
			}
			cnt++;
		}
		
	}
	else
		AttackToolRange = 0;


	if ( (dwActionItemCode&sinITEM_MASK2)==sinWS1 || (dwActionItemCode&sinITEM_MASK2)==sinWT1 ||
		( (dwActionItemCode&sinITEM_MASK2)==sinWM1 && ( smCharInfo.JOB_CODE==7 || smCharInfo.JOB_CODE==8 ) ) )
	{
		//활 , 마법 지팡이
		ShootingMode = TRUE;
	}
	else
		ShootingMode = FALSE;

	if ( (smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER ) && dwItemCode==dwActionItemCode ) 
	{
		if ( MotionInfo->State!=CHRMOTION_STATE_DEAD && MotionInfo->State!=CHRMOTION_STATE_DAMAGE &&
			MotionInfo->State!=CHRMOTION_STATE_RESTART ) 
		{
			SetMotionFromCode( MotionInfo->State );
			AttackCritcal = -1;
		}

		if ( dwItemCode ) 
		{
			//양손 무기 첵크
			for( cnt=0;cnt<MAX_ITEM;cnt++)
			{
				if ( sItem[cnt].CODE==dwItemCode )
				{
					if ( sItem[cnt].Class==ITEM_CLASS_WEAPON_TWO && !ShootingMode )
						dwActionItemTwoHand = TRUE;
					else
						dwActionItemTwoHand = FALSE;
					break;
				}
			}
		}
	}

/*
	if ( renderDevice.IsDevice() ) {
		ReadTextures();
		if ( HvRightHand.PatTool ) HvRightHand.PatTool->smMaterialGroup->CheckMatreialTextureSwap();
		if ( HvLeftHand.PatTool ) HvLeftHand.PatTool->smMaterialGroup->CheckMatreialTextureSwap();
	}
*/
	DisplayTools = TRUE;
	return TRUE;
}

