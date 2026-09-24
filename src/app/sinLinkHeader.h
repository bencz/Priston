/*----------------------------------------------------------------------------*
*	파일명 :  sinLinkHeader.h	
*	하는일 :  Header를 관리한다 
*	작성일 :  최종업데이트 12월 
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	

#ifndef _SINLINK_HEADER_ //_SINLINK_HEADER_ 가 정의되어있지않으면
#define _SINLINK_HEADER_ //_SINLINK_HEADER_ 를 정의하며 파일 인쿠루드 

//#ifdef !_SINLINK_HEADER_ //_SINLINK_HEADER_ 가 정의되어있지않으면
//#define _SINLINK_HEADER_ //_SINLINK_HEADER_ 를 정의하며 파일 인쿠루드 
//#pragma once //한번만오픈 



#include <windows.h>
#include <math.h>
#include <stdio.h>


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
#include "presentation/ui/drawing/drawsub.h"
#include "network/transport/smwsock.h"
#include "network/protocol/smPacket.h"
#include "app/HoLinkHeader.h" //호바람 
#include "presentation/audio/effectsnd.h"
#include "game/world/playsub.h"
#include "Language/language.h"

#include "app/sinUtil.h"
#include "game/actors/sinMonster.h"
#include "app/sinMain.h"
#include "game/social/trade/sinTrade.h"
#include "app/sinSubMain.h"
#include "game/items/sinItem.h"
#include "game/items/sinInvenTory.h"
#include "game/actors/sinCharStatus.h"
#include "presentation/ui/sinInterFace.h"
#include "game/items/sinShop.h"
#include "game/skills/sinSkill.h"
#include "presentation/ui/sinMessageBox.h"
#include "presentation/effects/sin3D.h"
#include "presentation/effects/sinEffect.h"
#include "presentation/effects/sinEffect2.h"

#include "presentation/effects/sinParticle.h"	
#include "presentation/ui/sinMsg.h"
#include "presentation/ui/help/sinHelp.h"
#include "game/quests/sinQuest.h"
#include "presentation/effects/sinSkillEffect.h"
#include "game/world/events/sinEvent.h"
#include "presentation/effects/sinPublicEffect.h"
#include "presentation/effects/AssaUtil.h"
#include "presentation/effects/AssaEffect.h"
#include "presentation/effects/sinAssaParticle.h"
#include "presentation/effects/AssaTestParticle.h"
#include "presentation/effects/sinAssaSkillEffect.h"

#include "presentation/effects/YameEffect.h"
#include "game/world/sinWarpGate.h"
#include "presentation/ui/help/sinHelpPet.h"
#include "game/world/events/sinSOD2.h"
//#include "sinMedia.h"
#include "game/quests/HaQuest.h"
#include "game/items/HaPremiumItem.h"
#include "presentation/ui/help/sinParkPcBangPet.h"   //피시방

////////// 스킬 함수 파일 
#include "game/skills/tempskron/TempskronSkills.h"
#include "game/skills/morion/MorionSkills.h"


#endif