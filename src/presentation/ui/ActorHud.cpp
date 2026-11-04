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

#include "game/actors/ActorInternalState.h"
#include "presentation/actors/ActorRenderSupport.h"

#define STATE_BAR_WIDTH		100
#define STATE_BAR_HEIGHT	16
#define STATE_BAR_SIZE		92

int smCHAR::DrawStateBar( int x, int y )
{
	return DrawStateBar( x, y, STATE_BAR_WIDTH );
}

int smCHAR::DrawStateBar( int x, int y, int width )
{
	int Percent;
	int	Percent2;
	int	Percent3;

	DWORD dwColor;

	//바벨 에너지바 설정
	if ( !EnableStateBar && smCharInfo.State==smCHAR_STATE_ENEMY ) {
		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_BABEL && TryAttackCount>=10 ) {
			EnableStateBar = TRUE;
		}
		else if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_DOOR ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_TOWER_B ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_R ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_G ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_B ||
				smCharInfo.dwCharSoundCode==snCHAR_SOUND_CASTLE_CRYSTAL_N ) 
		{
			EnableStateBar = TRUE;
		}
	}

	if ( smCharInfo.Life[1]==0 || ( !DisplayDebug && !EnableStateBar ) ) return NULL;
	if (width<=0) return NULL;
	if (x<0 || (x + width) >= renderDevice.GetScreenWidth()) return NULL;
	if (y<0 || (y + STATE_BAR_HEIGHT) >= renderDevice.GetScreenHeight()) return NULL;

	psSetDefaultRenderState();
	renderDevice.SetBlendEnabled(FALSE);

	Percent = (smCharInfo.Life[0]*STATE_BAR_SIZE)/smCharInfo.Life[1];
	Percent2 = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 511 );
	Percent2 = (Percent2*Percent2)/512;
	Percent3 = Percent2&0xFF;

	if ( Percent2<256 )
		dwColor = RGBA_MAKE( 255 , Percent3 , 0, 255 );
	else
		dwColor = RGBA_MAKE( 255-Percent3 , 255 , 0, 255 );

	//Percent = (DispLifeBar*STATE_BAR_SIZE)/smCharInfo.Life[1];
/*
	if( Percent==STATE_BAR_SIZE ) {
		dsDrawTexImage(MatEnergyBox[1] , x , y , STATE_BAR_WIDTH , STATE_BAR_HEIGHT,
			128 , 16 , 0 , 0, STATE_BAR_WIDTH , 16, 255);
	}
	else {
		dsDrawTexImage(MatEnergyBox[1] , x , y , Percent+3 , STATE_BAR_HEIGHT,
			128 , 16 , 0 , 0,(float)Percent+3 , 16, 255);

		dsDrawTexImage(MatEnergyBox[0] , x+Percent+3 , y , 100-Percent+3 , STATE_BAR_HEIGHT,
			128 , 16 , (float)Percent+4 , 0, 101 , 16, 255);
	}
*/
	dsDrawTexImageFloat(MatEnergyBox[0] , (float)x , (float)y , (float)width , STATE_BAR_HEIGHT,
		128 , 16 , 0 , 0, STATE_BAR_WIDTH , 15, 255);

	if ( smCharInfo.Life[0]>0 )
		dsDrawTexImageFloatColor(MatEnergyBox[1] , (float)x , (float)y ,
			(float)(Percent+3)*width/STATE_BAR_WIDTH , STATE_BAR_HEIGHT,
			128 , 16 , 0 , 0,(float)Percent+3 , 15, dwColor );

	return TRUE;
}

int smCHAR::DrawStateBar2( int x, int y )
{
	int Percent;
	int	Percent2;
	int	Percent3;

	DWORD dwColor;

	if ( smCharInfo.Life[1]==0 ) return NULL;
	if (x<0 || (x + (STATE_BAR_WIDTH / 2)) >= renderDevice.GetScreenWidth()) return NULL;
	if (y<0 || (y + (STATE_BAR_HEIGHT / 2)) >= renderDevice.GetScreenHeight()) return NULL;

	psSetDefaultRenderState();
	renderDevice.SetBlendEnabled(FALSE);

	Percent = (smCharInfo.Life[0]*STATE_BAR_SIZE)/smCharInfo.Life[1];
	Percent2 = LifeShare( smCharInfo.Life[0] , smCharInfo.Life[1] , 511 );
	Percent2 = (Percent2*Percent2)/512;
	Percent3 = Percent2&0xFF;

	if ( Percent2<256 )
		dwColor = RGBA_MAKE( 255 , Percent3 , 0, 255 );
	else
		dwColor = RGBA_MAKE( 255-Percent3 , 255 , 0, 255 );
/*
	if( Percent==STATE_BAR_SIZE ) {
		dsDrawTexImageFloat(MatEnergyBox[1] , (float)x , (float)y , STATE_BAR_WIDTH*0.6f , STATE_BAR_HEIGHT*0.7f,
			128 , 16 , 0 , 0, STATE_BAR_WIDTH , 15, 255);
	}
	else {
		dsDrawTexImageFloat(MatEnergyBox[1] , (float)x , (float)y , ((float)Percent+3)*0.6f , STATE_BAR_HEIGHT*0.7f,
			128 , 16 , 0 , 0,(float)Percent+3 , 15, 255);

		dsDrawTexImageFloat(MatEnergyBox[0] , (float)x+((float)Percent+3)*0.6f , (float)y , (100-(float)Percent+3)*0.6f , STATE_BAR_HEIGHT*0.7f,
			128 , 16 , (float)Percent+4 , 0, 101 , 15, 255);
	}
*/

	dsDrawTexImageFloat(MatEnergyBox[0] , (float)x , (float)y , STATE_BAR_WIDTH*0.6f , STATE_BAR_HEIGHT*0.7f, 128 , 16 , 0 , 0, STATE_BAR_WIDTH , 15, 255);
	dsDrawTexImageFloatColor(MatEnergyBox[1] , (float)x , (float)y , ((float)Percent+3)*0.6f , STATE_BAR_HEIGHT*0.7f, 128 , 16 , 0 , 0,(float)Percent+3 , 15, dwColor );

	return TRUE;
}

int smCHAR::DrawChargingBar( int x, int y , int Charging , int ChargingMax )
{
	int	Percent;

	DWORD dwColor;

	if ( smCharInfo.Life[1]==0 ) return NULL;
	if (x<0 || (x + (STATE_BAR_WIDTH / 2)) >= renderDevice.GetScreenWidth()) return NULL;
	if (y<0 || (y + (STATE_BAR_HEIGHT / 2)) >= renderDevice.GetScreenHeight()) return NULL;

	psSetDefaultRenderState();
	renderDevice.SetBlendEnabled(FALSE);

	Percent = (Charging*STATE_BAR_SIZE)/ChargingMax;
	dwColor = RGBA_MAKE( 160 , 160 , 255, 255 );

	dsDrawTexImageFloat(MatEnergyBox[0] , (float)x , (float)y , STATE_BAR_WIDTH*0.6f , STATE_BAR_HEIGHT*0.7f, 128 , 16 , 0 , 0, STATE_BAR_WIDTH , 15, 255);
	dsDrawTexImageFloatColor(MatEnergyBox[1] , (float)x , (float)y , ((float)Percent+3)*0.6f , STATE_BAR_HEIGHT*0.7f, 128 , 16 , 0 , 0,(float)Percent+3 , 15, dwColor );

	return TRUE;
}

