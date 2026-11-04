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
#include "Server/svr_Damage.h"
#include "Server/onserver.h"
#include "presentation/ui/maps/FullZoomMap.h"		// pluto Try to not open the map when he died

#include "game/actors/ActorLoadingState.h"
#include "presentation/actors/ActorRenderSupport.h"
#include "game/actors/ActorGameplayState.h"

int smCHAR::SavePlayBuff()
{

	PlayBuffCnt = (PlayBuffCnt+1)&PLAYBUFF_MASK;

	PlayBuff[ PlayBuffCnt ].angle[0] = Angle.x;
	PlayBuff[ PlayBuffCnt ].angle[1] = Angle.y;
	PlayBuff[ PlayBuffCnt ].angle[2] = Angle.z;
	PlayBuff[ PlayBuffCnt ].angle[3] = action;

	PlayBuff[ PlayBuffCnt ].x = pX;
	PlayBuff[ PlayBuffCnt ].y = pY;
	PlayBuff[ PlayBuffCnt ].z = pZ;

	PlayBuff[ PlayBuffCnt ].frame = (MotionSelectFrame<<CHAR_FRAME_SELSHIFT)|frame;

	if ( chrAttackTarget )
		PlayBuff[ PlayBuffCnt ].dwTargetSerial = chrAttackTarget->dwObjectSerial;
	else
		PlayBuff[ PlayBuffCnt ].dwTargetSerial = NULL;

	memcpy( PlayBuff[ PlayBuffCnt ].wStickItems , wStickItems , sizeof( short ) *4 );

	return PlayBuffCnt;
}

int smCHAR::SavePlayBuff2()
{

	PlayBuffCnt = (PlayBuffCnt+1)&PLAYBUFF_MASK;

	PlayBuff[ PlayBuffCnt ].angle[0] = Angle.x;
	PlayBuff[ PlayBuffCnt ].angle[1] = Angle.y;
	PlayBuff[ PlayBuffCnt ].angle[2] = Angle.z;
	PlayBuff[ PlayBuffCnt ].angle[3] = action;

	PlayBuff[ PlayBuffCnt ].x = pX;
	PlayBuff[ PlayBuffCnt ].y = pY;
	PlayBuff[ PlayBuffCnt ].z = pZ;

	PlayBuff[ PlayBuffCnt ].frame = (MotionSelectFrame<<CHAR_FRAME_SELSHIFT)|frame;

	PlayBuff[ PlayBuffCnt ].dwTargetSerial = NULL;

	if ( lpTargetChar )
		PlayBuff[ PlayBuffCnt ].dwTargetSerial = lpTargetChar->dwObjectSerial;

	if ( lpTargetPlayInfo )
		PlayBuff[ PlayBuffCnt ].dwTargetSerial = lpTargetPlayInfo->dwObjectSerial;

	memcpy( PlayBuff[ PlayBuffCnt ].wStickItems , wStickItems , sizeof( short ) *4 );

	return PlayBuffCnt;
}

int smCHAR::MakePlayBuffFromPosi( int px, int py, int pz , int anX,int anY, int anZ , int act )
{
	int len;
	int sx,sy,sz;
	int x,y,z;
	int mx,my,mz;
	int PlayBuffPosi;
	int cnt;
	int aY;
	int dist;
	//smMOTIONINFO	*lpMotionInfo;
	//int SelFrame;

	if ( !smMotionInfo ) return FALSE;

	len=0x40;


	if (PlayBuffPosi_End<=0) {
		sx = px;
		sy = py;
		sz = pz;
	}
	else {
		PlayBuffPosi = (PlayBuffPosi_End-1) & PLAYBUFF_MASK;
		sx = PlayBuff[ PlayBuffPosi ].x;
		sy = PlayBuff[ PlayBuffPosi ].y;
		sz = PlayBuff[ PlayBuffPosi ].z;
	}

	if ( sx==px && sy==py && sz==pz )
		aY = anY;
	else
		aY = GetRadian2D( sx,sz, px, pz );

	x = (px-sx)>>FLOATNS;
	z = (py-sy)>>FLOATNS;

	dist = x*x+z*z;
	if ( dist>(110*110) ) {
		//예측 데이타 간격이 너무 긴 경우

		PlayBuffPosi = PlayBuffPosi_End & PLAYBUFF_MASK;

		PlayBuff[ PlayBuffPosi ].x = px;
		PlayBuff[ PlayBuffPosi ].y = py;
		PlayBuff[ PlayBuffPosi ].z = pz;

		PlayBuff[ PlayBuffPosi ].angle[0] = 0;
		PlayBuff[ PlayBuffPosi ].angle[1] = aY;
		PlayBuff[ PlayBuffPosi ].angle[2] = 0;
		PlayBuff[ PlayBuffPosi ].angle[3] = 0;

		PlayBuff[ PlayBuffPosi ].frame = smPLAYBUFF_FRAME_NONE|80;
		PlayBuff[ PlayBuffPosi ].dwTargetSerial = 0;

		memcpy( PlayBuff[ PlayBuffPosi ].wStickItems , wStickItems , sizeof( short )*4 );

		PlayBuffPosi_End++;
		return TRUE;
	}

	mx = (( px - sx )<<8) / len;
	my = (( py - sy )<<8) / len;
	mz = (( pz - sz )<<8) / len;

	x=0;	y=0;	z=0;

	for(cnt=0;cnt<len;cnt++) {
		PlayBuffPosi = (PlayBuffPosi_End+cnt) & PLAYBUFF_MASK;

		PlayBuff[ PlayBuffPosi ].x = sx+(x>>8);
		PlayBuff[ PlayBuffPosi ].y = sy+(y>>8);
		PlayBuff[ PlayBuffPosi ].z = sz+(z>>8);

		PlayBuff[ PlayBuffPosi ].angle[0] = 0;
		PlayBuff[ PlayBuffPosi ].angle[1] = aY;
		PlayBuff[ PlayBuffPosi ].angle[2] = 0;
		PlayBuff[ PlayBuffPosi ].angle[3] = 0;

		PlayBuff[ PlayBuffPosi ].frame = smPLAYBUFF_FRAME_NONE|80;
		PlayBuff[ PlayBuffPosi ].dwTargetSerial = 0;

		memcpy( PlayBuff[ PlayBuffPosi ].wStickItems , wStickItems , sizeof( short )*4 );

		x += mx;
		y += my;
		z += mz;
	}
	PlayBuffPosi_End = PlayBuffPosi_End + len;

	return TRUE;
}

int smCHAR::MakePlayBuffFromRecvData( smPLAYBUFF *StartBuff , smPLAYBUFF *EndBuff , int len )
{
	int cnt;
	int x,y,z;
	int px,py,pz;
	int mx,my,mz;
	int PlayBuffPosi;
	int aX,aY,aZ;
	int saX,saY,saZ;
	int taX,taY,taZ;
	int frameState;
	int frameStep;

	if ( !smMotionInfo || len<=0 || ( !EndBuff && len<=1 ) ) return FALSE;

	if ( !EndBuff || len==1 ) {
		PlayBuffPosi = PlayBuffPosi_End & PLAYBUFF_MASK;

		PlayBuff[ PlayBuffPosi ].x = StartBuff->x;
		PlayBuff[ PlayBuffPosi ].y = StartBuff->y;
		PlayBuff[ PlayBuffPosi ].z = StartBuff->z;

		PlayBuff[ PlayBuffPosi ].angle[0] = StartBuff->angle[0] & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[1] = StartBuff->angle[1] & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[2] = StartBuff->angle[2] & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[3] = StartBuff->angle[3];

		PlayBuff[ PlayBuffPosi ].frame = StartBuff->frame;
		PlayBuff[ PlayBuffPosi ].dwTargetSerial = StartBuff->dwTargetSerial;

		memcpy( PlayBuff[ PlayBuffPosi ].wStickItems , StartBuff->wStickItems , sizeof( short )*4 );
		PlayBuffPosi_End ++;
		return TRUE;
	}

	px = StartBuff->x;
	py = StartBuff->y;
	pz = StartBuff->z;

	mx = (( EndBuff->x - px )<<8) / len;
	my = (( EndBuff->y - py )<<8) / len;
	mz = (( EndBuff->z - pz )<<8) / len;

	aX = StartBuff->angle[0];
	aY = StartBuff->angle[1];
	aZ = StartBuff->angle[2];

	taX = ANGLE_180 - EndBuff->angle[0];
	taY = ANGLE_180 - EndBuff->angle[1];
	taZ = ANGLE_180 - EndBuff->angle[2];

	saX = (aX + taX) & ANGCLIP;
	saY = (aY + taY) & ANGCLIP;
	saZ = (aZ + taZ) & ANGCLIP;

	saX = ((saX-ANGLE_180)<<8) / len;
	saY = ((saY-ANGLE_180)<<8) / len;
	saZ = ((saZ-ANGLE_180)<<8) / len;

	if ( StartBuff->frame<CHAR_FRAME_MASK ) {
		frameState = smMotionInfo->MotionInfo[ StartBuff->angle[3] ].State;
		if ( frameState==CHRMOTION_STATE_WALK || frameState==CHRMOTION_STATE_RUN ) {
			aY = GetRadian2D( px,pz, EndBuff->x, EndBuff->z );
			saY = 0;
		}
	}


	x=0;
	y=0;
	z=0;

	taX = 0;
	taY = 0;
	taZ = 0;

	// A segment into another motion, or into its own restart, steps its old motion and leaves the next key's frame to it.
	const BOOL continues = StartBuff->angle[3]==EndBuff->angle[3] && EndBuff->frame>=StartBuff->frame;

	cnt = len-1;
	if ( cnt<=0 || !continues ) {
		frameStep = 80;
	}
	else {
		frameStep = ( EndBuff->frame-StartBuff->frame )/cnt;
	}

	if ( frameStep>=4096 || frameStep<20 ) {
		frameStep = 80;
	}

	for(cnt=0;cnt<len;cnt++) {
		PlayBuffPosi = (PlayBuffPosi_End+cnt) & PLAYBUFF_MASK;

		PlayBuff[ PlayBuffPosi ].x = px+(x>>8);
		PlayBuff[ PlayBuffPosi ].y = py+(y>>8);
		PlayBuff[ PlayBuffPosi ].z = pz+(z>>8);
/*
		PlayBuff[ PlayBuffPosi ].angle[0] = (aX+(taX>>8)) & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[1] = (aY+(taY>>8)) & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[2] = (aZ+(taZ>>8)) & ANGCLIP;
*/
		PlayBuff[ PlayBuffPosi ].angle[0] = aX & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[1] = aY & ANGCLIP;
		PlayBuff[ PlayBuffPosi ].angle[2] = aZ & ANGCLIP;

		PlayBuff[ PlayBuffPosi ].angle[3] = StartBuff->angle[3];

		PlayBuff[ PlayBuffPosi ].frame = smPLAYBUFF_FRAME_NONE|frameStep;

		PlayBuff[ PlayBuffPosi ].dwTargetSerial = StartBuff->dwTargetSerial;

		memcpy( PlayBuff[ PlayBuffPosi ].wStickItems , StartBuff->wStickItems , sizeof( short )*4 );

		x += mx;
		y += my;
		z += mz;

		taX += saX;
		taY += saY;
		taZ += saZ;
	}

	PlayBuff[ PlayBuffPosi_End&PLAYBUFF_MASK ].frame = StartBuff->frame;
	if ( continues )
		PlayBuff[ (PlayBuffPosi_End+len-1)&PLAYBUFF_MASK ].frame = EndBuff->frame;

	PlayBuffPosi_End = PlayBuffPosi_End + len;

	return TRUE;
}


// A packet's keys, one entry a tick from each to the next. Its last key waits for the next packet and links on to its
// first over the ticks between them on the sender's timeline, so a stream of packets plays without a seam.
int smCHAR::AppendTransPlayData( smTRANS_PLAYDATA *lpTransPlayData )
{
	smTRANS_PLAYBUFF *keys = (smTRANS_PLAYBUFF *)( (char *)lpTransPlayData+sizeof( smTRANS_PLAYDATA ) );
	const int count = lpTransPlayData->PlayBuffCnt;
	if ( count<1 ) return FALSE;

	if ( PlayHeldValid ) {
		const int gap = ( lpTransPlayData->StartPosi+keys[0].BuffCount-PlayHeldTime )&PLAYBUFF_MASK;
		MakePlayBuffFromRecvData( &PlayHeldKey , &keys[0].PlayBuff , gap>=1 && gap<=kPlayHeldGapMost ? gap : 1 );
	}
	for ( int cnt=0;cnt<count-1;cnt++ )
		MakePlayBuffFromRecvData( &keys[cnt].PlayBuff , &keys[cnt+1].PlayBuff , keys[cnt+1].BuffCount-keys[cnt].BuffCount );

	PlayHeldKey = keys[count-1].PlayBuff;
	PlayHeldTime = ( lpTransPlayData->StartPosi+keys[count-1].BuffCount )&PLAYBUFF_MASK;
	PlayHeldValid = TRUE;
	PlayBuffCnt = Priston::Game::RemotePlaybackPace::Guard( PlayBuffCnt , PlayBuffPosi_End );
	return TRUE;
}

// A stream that stopped: its last key plays now.
void smCHAR::ReleaseHeldPlayKey()
{
	if ( !PlayHeldValid ) return;
	MakePlayBuffFromRecvData( &PlayHeldKey , &PlayHeldKey , 1 );
	PlayHeldValid = FALSE;
}
