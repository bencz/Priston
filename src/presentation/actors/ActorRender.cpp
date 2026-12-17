#include "render/scene/RenderMath.h"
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
#include <vector>
#include "render/profiling/CpuDurationScope.h"
#include "render/profiling/FrameMetrics.h"
#include "core/jobs/JobSystem.h"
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
#include "presentation/effects/MonsterParticles.h"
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

#define VIEW_HIGH_DIST	36864			//(64*3)		
#define VIEW_MID_DIST	102400			//(64*5)		

// smLib3d swaps source Y and Z and transposes, so the source turn about Y is about Z here and the
// move along source Z is along Y.
int ActorAnimationInterval(int distance, bool onScreen)
{
    constexpr int nearRange = 512 * 512, farRange = 1024 * 1024;
    if (distance >= farRange || (!onScreen && distance >= nearRange)) return 320;
    return distance >= nearRange || !onScreen ? 160 : 0;
}

bool smCHAR::ToolsInHands() const
{
    return dwItemSetting == 0 || (OnStageField >= 0 && StageField[OnStageField]->State != FIELD_STATE_VILLAGE &&
        MotionInfo && MotionInfo->State != CHRMOTION_STATE_YAHOO);
}

void smCHAR::EmitTickEffects()
{
    // Shield Strike's glow at the shield it strikes with, while a shown user holds it in the skill's motion.
    if (!DisplayFlag || !FlagShow || !MotionInfo || MotionInfo->State != CHRMOTION_STATE_SKILL ||
        (AttackSkil & 0xFF) != SKILL_PLAY_SHIELD_STRIKE || ShieldSocket == smLib3d::NoIndex || !HvLeftHand.Model ||
        (HvLeftHand.ColorBlink && HvLeftHand.sColors[SMC_A]) ||
        !(smCharInfo.State == smCHAR_STATE_USER || PkMode_CharState == smCHAR_STATE_USER) || !ToolsInHands())
        return;
    smLib3d::Matrix world;
    if (!GetNodeTransform(ShieldSocket, frame, ShownAngle(), world))
        return;
    POINT3D position{int(world(0, 3) * fONE), int(world(1, 3) * fONE), int(world(2, 3) * fONE)};
    sinEffect_Shield_Strike(&position);
}

POINT3D smCHAR::ShownAngle() const
{
    POINT3D angle = Angle;
    angle.y = (-angle.y + ANGLE_180) & ANGCLIP;
    if (ActionGameMode)
        angle.y = angle.y > ANGLE_180 ? ANGLE_270 : ANGLE_90;
    return angle;
}

int smCHAR::ShownAnimationInterval(int distance) const
{
    // The hit rectangle grown to four times its size each way bounds what the model draws beyond it (weapons,
    // wings, attachments); a centre behind the camera hides a body farther than twice its height.
    int extentHeight = PatHeight;
    if (smCharInfo.wPlayClass[1]) extentHeight = (extentHeight * smCharInfo.wPlayClass[1]) >> FLOATNS;
    if (extentHeight < 44 * fONE) extentHeight = 44 * fONE;
    RECT extent;
    POINT center;
    Priston::Render::projectedGeometry.SetCameraPosi(smCHAR_CameraX, smCHAR_CameraY, smCHAR_CameraZ,
        smCHAR_CameraAngX, smCHAR_CameraAngY, smCHAR_CameraAngZ);
    const int reach = extentHeight >> (FLOATNS - 1);
    const bool onScreen = Priston::Render::projectedGeometry.GetRect2D(pX, pY + (extentHeight >> 1), pZ,
        extentHeight * 4, extentHeight * 4, &extent, &center) > 0 ?
        extent.right >= 0 && extent.left <= WinSizeX && extent.bottom >= 0 && extent.top <= WinSizeY :
        distance < reach * reach;
    return ActorAnimationInterval(distance, onScreen);
}

void EvaluateShownActors()
{
    const Priston::Render::Profiling::CpuDurationScope scope(Priston::Render::Profiling::ProjectedCpuSample(
        Priston::Render::Profiling::ProjectedCpuSection::ActorEvaluateModels));
    struct Shown
    {
        smCHAR *actor;
        POINT3D angle;
        int interval;
    };
    static std::vector<Shown> shown;
    shown.clear();
    const auto add = [](smCHAR &actor) {
        if (!actor.Flag || !actor.DisplayFlag || !actor.MotionInfo || !actor.BodyModel || !actor.BodyPose) return;
        const int dx = (smCHAR_CameraX - actor.pX) >> FLOATNS, dy = (smCHAR_CameraY - actor.pY) >> FLOATNS,
            dz = (smCHAR_CameraZ - actor.pZ) >> FLOATNS;
        shown.push_back({&actor, actor.ShownAngle(), actor.ShownAnimationInterval(dx * dx + dy * dy + dz * dz)});
    };
    if (lpCurPlayer) add(*lpCurPlayer);
    for (int slot = Priston::Actors::ActorSlots::Next(0); slot < OTHER_PLAYER_MAX;
        slot = Priston::Actors::ActorSlots::Next(slot + 1))
        if (&chrOtherPlayer[slot] != lpCurPlayer) add(chrOtherPlayer[slot]);
    // A pose that fails here fails again in its Draw, which reports it.
    Priston::Jobs::JobSystem::Instance().ParallelFor(shown.size(), [](std::size_t index) {
        try { shown[index].actor->EvaluateModels(shown[index].angle, shown[index].interval); }
        catch (const std::exception &) {}
    });
}

smLib3d::Matrix ShamanPhantomOffset()
{
    const double angle = smLib3d::AngleRadians(2250);
    smLib3d::Matrix offset;
    offset(0, 0) = std::cos(angle);
    offset(0, 1) = std::sin(angle);
    offset(1, 0) = -std::sin(angle);
    offset(1, 1) = std::cos(angle);
    offset(1, 3) = 10;
    return offset;
}

namespace
{
constexpr double PhantomRaise = 1000.0 / fONE;

const std::vector<smLib3d::Index> &ActorMeshes(const Priston::Assets::CharacterModel &model, int distance)
{
    const unsigned lod = distance < VIEW_HIGH_DIST && model.metadata.HighModel.ModelNameCnt ? 1 :
        distance > VIEW_MID_DIST && model.metadata.LowModel.ModelNameCnt ? 2 : 0;
    return model.lodMeshes[lod];
}

bool DrawAttachment(const std::shared_ptr<const Priston::Assets::CharacterModel> &model,
    smLib3d::Pose *instance, const smLib3d::Matrix &socket, const POINT3D &anchor,
    const POINT3D &camera, const POINT3D &cameraAngle, double scale = 1,
    const smLib3d::Matrix *firstMeshTransform = nullptr)
{
    if (!model) return false;
    std::optional<smLib3d::Pose> transient;
    if (!instance || &instance->Source() != model->model.get())
    {
        transient.emplace(model->model);
        instance = &*transient;
    }
    smLib3d::Matrix scaling;
    scaling(0, 0) = scaling(1, 1) = scaling(2, 2) = scale;
    const auto root = smLib3d::Multiply(socket, scaling);
    instance->SetRootTransform(root);
    instance->Evaluate(model->model->Data().animations.empty() ? smLib3d::NoIndex : 0, 0, false);
    const auto &asset = model->model->Data();
    // Priston equipment vertices are authored in socket-local coordinates.
    // Each rigid mesh attaches directly; its authored scene placement does not
    // become a second offset on the hand. Native skinned equipment keeps its rig.
    if (std::any_of(asset.materials.begin(), asset.materials.end(), [](const auto &material) {
        return material.model == smLib3d::MaterialModel::Priston;
    }))
        for (const auto node : model->model->Order())
            if (std::any_of(asset.meshes.begin(), asset.meshes.end(), [node](const auto &mesh) {
                return mesh.node == node && mesh.skin.empty();
            })) instance->SetNodeWorldTransform(node, root);
    // Blink/expansion deform the first equipment mesh. Other meshes retain
    // their own pose; the extreme-shield pulse scales the complete attachment.
    if (firstMeshTransform && !asset.meshes.empty())
        instance->SetNodeWorldTransform(asset.meshes.front().node, *firstMeshTransform);
    return renderDevice.DrawModel(model->model, *instance, model->directory, anchor, camera, cameraAngle, false,
        nullptr, {}, 1, !transient);
}

double ToolBlinkScale(const smCHARTOOL &tool, int level)
{
    if (!tool.BlinkScale || !level) return 1;
    return (tool.BlinkScale < 0 ? -tool.BlinkScale : (level * tool.BlinkScale) >> FLOATNS) / double(fONE);
}
}

void DrawTalkZoom(smCHAR *lpChar, float fx, float fy)
{
	if( lpChar == NULL )
		return;

	POINT3D TalkCameraPos;

    smLib3d::Matrix head;
    const POINT3D rotation{0, ANGLE_180, 0};
    if (!lpChar->TalkPose || !lpChar->GetNodeTransform(*lpChar->TalkPose,
        lpChar->TalkPose->Source().FindNode("Head"), lpChar->frame, rotation, head))
        TalkCameraPos = {0, lpChar->PatHeight - 10 * fONE, 0};
    else
        TalkCameraPos = {int(head(0, 3) * fONE) - lpChar->pX,
            int(head(1, 3) * fONE) - lpChar->pY, int(head(2, 3) * fONE) - lpChar->pZ};

	if( lpChar->smCharInfo.State == smCHAR_STATE_ENEMY )
	{
		TalkCameraPos.y += lpChar->smCharInfo.ArrowPosi[0]*fONE;
		TalkCameraPos.z += lpChar->smCharInfo.ArrowPosi[1]*fONE;
	}

	//
	int x,y,z,w,h;
	int mx,my,he;
	POINT3D angle;
	int dist;
	int	ObjSizeBack;

	mx = MidX;
	my = MidY;

	MidX = (int)((float)WinSizeX * fx );
	MidY = (int)((float)WinSizeY * fy );

	int chrHeight;	
	if ( lpChar->smCharInfo.State <= TRUE )  
		chrHeight = lpChar->PatHeight - 8*fONE;
	else
		chrHeight = lpChar->PatHeight;

	w = (int)((float)WinSizeX/4);
	h = (int)((float)WinSizeY/2);

	w += 20;
	h += 20;

	Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH*3;
	Priston::Render::projectedGeometry.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT*2;

	dist = 30*fONE;
	he = -1*fONE;

	dist += TalkCameraPos.y;
	const int cameraZ = FitPortraitCameraZ(lpChar, dist+TalkCameraPos.z, w, WinSizeY);

	extern int	MatEachBox;
	if( MatEachBox >= 0 )
	{
		renderDevice.BeginScene();
		dsDrawColorBox( RGBA_MAKE( 8, 10, 12, 255 ), MidX-(w>>1)+4,
			MidY-(h>>1)+4, w-8, h-8 );
		dsDrawTexImage( MatEachBox , MidX-(w>>1), MidY-(h>>1), w,h, 255, 0 );
		renderDevice.EndScene();
	}

	// The portrait is an immediate 3D pass. Submit its background first.
	renderDevice.FlushUi();
	renderDevice.ClearViewport(Priston::Render::ClearTarget::Depth);
	renderDevice.SetSceneScissor(true, MidX-(w>>1)+PortraitFrameInset(w), MidY-(h>>1)+PortraitFrameInset(h),
		MidX+(w>>1)-PortraitFrameInset(w), MidY+(h>>1)-PortraitFrameInset(h));

	smCHAR_SetCameraPosi( TalkCameraPos.x , TalkCameraPos.y+he, cameraZ, 0, ANGLE_180,0 );

	x = lpChar->pX;
	y = lpChar->pY;
	z = lpChar->pZ;
	memcpy( &angle, &lpChar->Angle, sizeof( POINT3D ) );

	lpChar->pX = 0;
	lpChar->pY = 0;
	lpChar->pZ = 0;
	ZeroMemory( &lpChar->Angle, sizeof( POINT3D ) );

	ObjSizeBack = lpChar->smCharInfo.wPlayClass[1];
	lpChar->smCharInfo.wPlayClass[1] = 0;
	
	lpChar->Draw();
	renderDevice.SetSceneScissor(false);

	lpChar->smCharInfo.wPlayClass[1] = ObjSizeBack;

	lpChar->pX = x;
	lpChar->pY = y;
	lpChar->pZ = z;
	memcpy( &lpChar->Angle, &angle, sizeof( POINT3D ) );
	
	MidX = mx;
	MidY = my;

	Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH;
	Priston::Render::projectedGeometry.SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT;
}

int smCHAR_SetCameraPosi( int x,int y,int z, int angX,int angY,int angZ )
{
	smCHAR_CameraX = x;
	smCHAR_CameraY = y;
	smCHAR_CameraZ = z;

	smCHAR_CameraAngX = angX;
	smCHAR_CameraAngY = angY;
	smCHAR_CameraAngZ = angZ;

	return TRUE;
}

int SetRenderBlinkColor(smCHARTOOL *smCharTool)
{
	int BlinkMsk;
	int BlinkTime;
	int bTime;
	int Blink, r, g, b, a;

	bb_r = Priston::Render::projectedGeometry.Color_R;
	bb_g = Priston::Render::projectedGeometry.Color_G;
	bb_b = Priston::Render::projectedGeometry.Color_B;
	bb_a = Priston::Render::projectedGeometry.Color_A;

	if (smCharTool->ColorBlink == 0) return NULL;

	Blink = smCharTool->ColorBlink;
	r = smCharTool->sColors[SMC_R];
	g = smCharTool->sColors[SMC_G];
	b = smCharTool->sColors[SMC_B];
	a = smCharTool->sColors[SMC_A];

	if (Blink<0) {
		Priston::Render::projectedGeometry.Color_R += r;
		Priston::Render::projectedGeometry.Color_G += g;
		Priston::Render::projectedGeometry.Color_B += b;
		Priston::Render::projectedGeometry.Color_A += a;

		return NULL;
	}

	BlinkTime = (1 << Blink);
	BlinkMsk = BlinkTime - 1;

	bTime = dwPlayTime&BlinkMsk;

	if (dwPlayTime&BlinkTime) {
		Priston::Render::projectedGeometry.Color_R += (bTime*r) >> Blink;
		Priston::Render::projectedGeometry.Color_G += (bTime*g) >> Blink;
		Priston::Render::projectedGeometry.Color_B += (bTime*b) >> Blink;
		if (a<0) Priston::Render::projectedGeometry.Color_A += (bTime*a) >> Blink;
	}
	else {
		bTime = BlinkMsk - bTime;
		Priston::Render::projectedGeometry.Color_R += (bTime*r) >> Blink;
		Priston::Render::projectedGeometry.Color_G += (bTime*g) >> Blink;
		Priston::Render::projectedGeometry.Color_B += (bTime*b) >> Blink;
		if (a<0) Priston::Render::projectedGeometry.Color_A += (bTime*a) >> Blink;
	}

	if (a>0)
		Priston::Render::projectedGeometry.Color_A -= a;

	bTime = (bTime*fONE) >> Blink;
	if (!bTime) bTime = 1;

	if (smCharTool->TexMixCode >= 0) {
		SetItem2PassTexture(smCharTool->TexMixCode, smCharTool->TexScroll);
	}

	return  bTime;
}

int RestoreRenderBlinkColor()
{
	Priston::Render::projectedGeometry.Color_R = bb_r;
	Priston::Render::projectedGeometry.Color_G = bb_g;
	Priston::Render::projectedGeometry.Color_B = bb_b;
	Priston::Render::projectedGeometry.Color_A = bb_a;

	SetItem2PassTexture(-1);

	return TRUE;
}

int smCHAR::VirtualDraw()
{

	POINT	sPos;
	POINT3D CameraPosi , CameraAngle;
	int		He;

	//패턴 유무 체크 ( 통신시 파일 모델수신이 안된경우 )
	if ( !DisplayFlag || !MotionInfo ) return FALSE;

	//수신시간 확인하여 3초 초과 캐릭터 화면 비표시
	if 	( ActionPattern==99 ) {
		if ( LastPlayDataType ) {
			//원거리 교신 ( 데이타의 정확도가 떨어짐 )
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER_FAR)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
		else {
			//근거리 교신
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
	}
	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	He = PatHeight;
	if ( He<44*fONE ) He=44*fONE;

	Priston::Render::projectedGeometry.SetCameraPosi( CameraPosi.x,CameraPosi.y,CameraPosi.z,CameraAngle.x,CameraAngle.y,CameraAngle.z );
	RendPoint.z = Priston::Render::projectedGeometry.GetRect2D( pX , pY+(He>>1), pZ , 44*fONE , He , &RendRect2D , &sPos );
	RendPoint.x = sPos.x;
	RendPoint.y = sPos.y;

	if ( RendPoint.z>0 && sPos.x>0 && sPos.x<WinSizeX && sPos.y>0 && sPos.y<WinSizeY ) {
		RendSucess = TRUE;
		return TRUE;
	}

	return FALSE;
}

int smCHAR::Draw()
{

	POINT3D CameraPosi , CameraAngle;
	POINT3D angle;

	POINT	sPos;
	POINT3D	sPos3;
	int		He;

	int dx,dy,dz , dDist;


	int	BlinkFlag = 0;



	RendSucess = 0;
	FlagShow = 0;

	//패턴 유무 체크 ( 통신시 파일 모델수신이 안된경우 )
	if ( !DisplayFlag || !MotionInfo ) return FALSE;

	//모델데이타 삭제된 오류
    if (!BodyModel || !BodyPose) return FALSE;



	//Character display aspect ratio greater than 3 seconds to acknowledge time
	if 	( ActionPattern==99 )
	{
		if ( LastPlayDataType )
		{
			//원거리 교신 ( 데이타의 정확도가 떨어짐 )
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER_FAR)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
		else {
			//근거리 교신
			if ((dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ) {
				dwDispAppSkill = 0;
				return TRUE;
			}
		}
	}

	FlagShow = TRUE;

	dx = (smCHAR_CameraX - pX)>>FLOATNS;
	dy = (smCHAR_CameraY - pY)>>FLOATNS;
	dz = (smCHAR_CameraZ - pZ)>>FLOATNS;

	dDist = dx*dx+dy*dy+dz*dz;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	/*
		if ( GetProjPosi( x,y,z , &CameraPosi , &CameraAngle )==TRUE ) {
			smSayBox.DrawText( 0 , x , y , z );
		}
	*/

	angle = ShownAngle();

	Posi.x = pX;
	Posi.y = pY;
	Posi.z = pZ;


	int	cr,cg,cb,ca,cnt,sR,sG,sB,sA;
	int nl=0;

	cr = Priston::Render::projectedGeometry.Color_R;
	cg = Priston::Render::projectedGeometry.Color_G;
	cb = Priston::Render::projectedGeometry.Color_B;
	ca = Priston::Render::projectedGeometry.Color_A;
/*
		if ( smCharInfo.wPlayClass[0] ) {
			//보스 몬스터
			if ( smCharInfo.State==smCHAR_STATE_ENEMY ) {
				sAddColorEffect[SMC_R] = 100;
				sAddColorEffect[SMC_G] = 50;
				sAddColorEffect[SMC_B] = 70;
			}
		}
*/

	//일반 몬스터
	sR = sAddColorEffect[SMC_R];
	sG = sAddColorEffect[SMC_G];
	sB = sAddColorEffect[SMC_B];
	sA = sAddColorEffect[SMC_A];

	if ( smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS ) 
	{
		//보스 몬스터
		cnt = Counter&0x1F;
		if ( (Counter&0x20)==0 ) {
			cnt = 0x1F-cnt;
		}
		sR = (sR*cnt)>>5;
		sG = (sG*cnt)>>5;
		sB = (sB*cnt)>>5;
	}


	Priston::Render::projectedGeometry.Color_R = cr+AttackAnger+sR;
	Priston::Render::projectedGeometry.Color_G = cg-(AttackAnger>>1)+sG+abs(DispPoison);
	Priston::Render::projectedGeometry.Color_B = cb+abs(AttackIce)+sB;
	Priston::Render::projectedGeometry.Color_A = ca+DisplayAlpha-(abs(AttackIce)>>1)+sA;

	if ( PlayCurseQuest ) {
		//퀘스트 저주
		Priston::Render::projectedGeometry.Color_R += 100;
		Priston::Render::projectedGeometry.Color_B += 100;
	}
	if ( PlayDistortion && MotionInfo->State!=CHRMOTION_STATE_DEAD ) {
		//디스토션 걸리면 색깔 점멸
		//cnt = dwPlayTime>>7;
		Priston::Render::projectedGeometry.DistortionMesh = TRUE;
		Priston::Render::projectedGeometry.Color_R += 80;
		Priston::Render::projectedGeometry.Color_G += 80;
	}


	if ( smCharInfo.wPlayClass[1] ) {
		//크기 키우기
		Priston::Render::projectedGeometry.ObjectVertexScale = smCharInfo.wPlayClass[1];
	}

	if ( DarkLevel>0 && OnStageField>=0 && StageField[OnStageField]->State==FIELD_STATE_VILLAGE ) {
		//마을에서는 동적조명 적용 안되도록 강제 설정
		nl = DarkLevel>>1;
		Priston::Render::projectedGeometry.Color_R += nl;
		Priston::Render::projectedGeometry.Color_G += nl;
		Priston::Render::projectedGeometry.Color_B += nl;

		if ( Priston::Render::projectedGeometry.nRendLight>0 && Priston::Render::projectedGeometry.smRendLight[0].Range==DarkLightRange ) {
			Priston::Render::projectedGeometry.smRendLight[0].Range = 0;
			Priston::Render::projectedGeometry.MarkLightStateDirty();
			nl = 1;
		}
		else
			nl = 0;
	}


	if ( MotionInfo->State==CHRMOTION_STATE_DEAD )
	{
		if ( FrameCounter>400 ) 
		{
			cnt = 100;
			Priston::Render::projectedGeometry.Color_R -= cnt;
			Priston::Render::projectedGeometry.Color_G -= cnt;
			Priston::Render::projectedGeometry.Color_B -= cnt;
		}
		else {
			if ( FrameCounter>200 ) {
				cnt = (FrameCounter-200)>>1;
				Priston::Render::projectedGeometry.Color_R -= cnt;
				Priston::Render::projectedGeometry.Color_G -= cnt;
				Priston::Render::projectedGeometry.Color_B -= cnt;

			}
		}

		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_FIGON || smCharInfo.dwCharSoundCode==snCHAR_SOUND_STYGIANLORD || 
			smCharInfo.dwCharSoundCode==snCHAR_SOUND_GUARDIAN_SAINT || smCharInfo.dwCharSoundCode==snCHAR_SOUND_S_F_ELEMENTAL ||
			smCharInfo.dwCharSoundCode==snCHAR_SOUND_CHAOSCARA || smCharInfo.dwCharSoundCode==snCHAR_SOUND_INFERNO )
		{
			//파이곤 죽을때 서서히 사라짐
			Priston::Render::projectedGeometry.Color_A = ca-(FrameCounter<<1);
			if ( Priston::Render::projectedGeometry.Color_A<-400 ) goto rendSkip;
			DisplayAlpha = 100;
		}
		MonsterParticles::PlayDeath( this );
	}


	//거리별 메쉬 정밀도 변경해 가며 렌더링
    {
        const int interval = ShownAnimationInterval(dDist);
        {
            const Priston::Render::Profiling::CpuDurationScope scope(Priston::Render::Profiling::ProjectedCpuSample(
                Priston::Render::Profiling::ProjectedCpuSection::ActorEvaluateModels));
            EvaluateModels(angle, interval);
        }
        const double presentationScale = Priston::Render::projectedGeometry.ObjectVertexScale ? Priston::Render::projectedGeometry.ObjectVertexScale / 256.0 : 1;
        if (PatDispMode & DISP_MODE_PATMAIN)
            RendSucess += renderDevice.DrawModel(BodyModel->model, *BodyPose, BodyModel->directory,
                Posi, CameraPosi, CameraAngle, false, &ActorMeshes(*BodyModel, dDist), {}, presentationScale);
        if (HeadModel && HeadPose && (PatDispMode & DISP_MODE_PATSUB))
            RendSucess += renderDevice.DrawModel(HeadModel->model, *HeadPose, HeadModel->directory,
                Posi, CameraPosi, CameraAngle, false, &ActorMeshes(*HeadModel, dDist), {}, presentationScale);
    }

	Priston::Render::projectedGeometry.ObjectVertexScale = 0;

	if ( RendSucess )
	{
		int We = 44*fONE;
		He = PatHeight;

		if ( smCharInfo.wPlayClass[1] ) {
			//크기 키우기
			He = (He*smCharInfo.wPlayClass[1])>>FLOATNS;
		}

		if ( smCharInfo.dwCharSoundCode==snCHAR_SOUND_KELVEZU ) 
		{
			We = He*2;
		}

		if ( He<44*fONE ) He=44*fONE;

		Priston::Render::projectedGeometry.SetCameraPosi( CameraPosi.x,CameraPosi.y,CameraPosi.z,CameraAngle.x,CameraAngle.y,CameraAngle.z );
		//RendPoint.z = smRender.GetRect2D( pX , pY+(24*fONE), pZ , 32*fONE , 40*fONE , &RendRect2D , &sPos );
		RendPoint.z = Priston::Render::projectedGeometry.GetRect2D( pX , pY+(He>>1), pZ , We , He , &RendRect2D , &sPos );
		RendPoint.x = sPos.x;
		RendPoint.y = sPos.y;
	}


	if ( !DisplayTools )
	{
		Priston::Render::projectedGeometry.Color_R = cr;
		Priston::Render::projectedGeometry.Color_G = cg;
		Priston::Render::projectedGeometry.Color_B = cb;
		Priston::Render::projectedGeometry.Color_A = ca;
		if ( nl )
		{
			Priston::Render::projectedGeometry.smRendLight[0].Range=DarkLightRange;
			Priston::Render::projectedGeometry.MarkLightStateDirty();
		}
		Priston::Render::projectedGeometry.DistortionMesh = FALSE;
		return TRUE;
	}


	//Weapons and attached goods output
	if ( MotionInfo->State==CHRMOTION_STATE_ATTACK && dwPlayTime & 0x20 ) 
		BlinkFlag = TRUE;

	if ( BlinkFlag && !ShootingMode ) 
	{
		Priston::Render::projectedGeometry.Color_R +=80;
		Priston::Render::projectedGeometry.Color_G +=80;
		Priston::Render::projectedGeometry.Color_B +=80;
	}

    Rend_HvLeftHand = Rend_HvRightHand = TRUE;
    if (smCharInfo.State == smCHAR_STATE_USER || PkMode_CharState == smCHAR_STATE_USER)
    {
        const bool held = ToolsInHands();
        // The first cached attachment sees the displayed body (motion window
        // and speech overlay). An ordinary tool draw then samples the raw clock;
        // deferred/blinking tools leave that displayed pose in place.
        bool sampledToolPose = false;
        const auto cachedSocket = [&](smLib3d::Index node, smLib3d::Matrix &world) {
            if (sampledToolPose) return GetNodeTransform(node, frame, angle, world);
            if (node >= BodyPose->World().size()) return false;
            world = BodyPose->World()[node];
            // ObjectVertexScale was a vertex-only operation: the retained hand
            // matrices and attached equipment do not inherit character scaling.
            const double scale = smCharInfo.wPlayClass[1] ? smCharInfo.wPlayClass[1] / double(fONE) : 1;
            const double origin[] = {pX / double(fONE), pY / double(fONE), pZ / double(fONE)};
            for (unsigned row = 0; row != 3; ++row)
            {
                for (unsigned column = 0; column != 3; ++column) world(row, column) /= scale;
                world(row, 3) = origin[row] + (world(row, 3) - origin[row]) / scale;
            }
            return true;
        };
        const bool phantom = smCharInfo.JOB_CODE == JOBCODE_SHAMAN && HvRightHand.Model &&
            (dwActionItemCode & sinITEM_MASK2) == sinWN1 && HvRightHand.dwItemCode == dwActionItemCode &&
            BackSockets[0] != smLib3d::NoIndex;
        // backSocket NoIndex draws the tool on its hand socket.
        const auto drawTool = [&](smCHARTOOL &tool, bool left, smLib3d::Index backSocket, bool hovering = false) {
            if (!tool.Model) return;
            const bool back = backSocket != smLib3d::NoIndex;
            const auto node = back ? backSocket : tool.Socket;
            auto &world = left ? HvLeftHand_Matrix : HvRightHand_Matrix;
            if (!cachedSocket(node, world)) return;
            if (hovering) world = smLib3d::Multiply(world, ShamanPhantomOffset());
            auto drawWorld = world;
            const bool strike = held && left && MotionInfo->State == CHRMOTION_STATE_SKILL &&
                ((AttackSkil & 0xFF) == SKILL_PLAY_SHIELD_STRIKE || (AttackSkil & 0xFF) == SKILL_PLAY_SOUL_SUCKER) &&
                ShieldSocket != smLib3d::NoIndex;
            int strikeR = 0, strikeG = 0, strikeB = 0;
            if (strike)
            {
                // Keep the cached hand transform for deferred effects. Only the
                // shield draw uses the skill socket. These colors also affect
                // subsequent equipment until the end of Draw restores cr/cg/cb.
                strikeR = Priston::Render::projectedGeometry.Color_R; strikeG = Priston::Render::projectedGeometry.Color_G; strikeB = Priston::Render::projectedGeometry.Color_B;
                Priston::Render::projectedGeometry.Color_R += 100; Priston::Render::projectedGeometry.Color_G += 100; Priston::Render::projectedGeometry.Color_B += 80;
            }
            auto model = tool.Model;
            if (held && left && (tool.dwItemCode & sinITEM_MASK2) == sinDS1)
            {
                const bool beginning = MotionInfo->State == CHRMOTION_STATE_SKILL && MotionEvent == 0;
                if ((dwDispAppSkill & SKILL_APPMASK_SPARK_SHIELD) && smCharInfo.JOB_CODE == JOBCODE_MECHANICIAN && PatSparkShield)
                    model = beginning && (AttackSkil & 0xFF) == SKILL_PLAY_SPARK_SHIELD ? tool.Model : PatSparkShield;
                if ((dwDispAppSkill & SKILL_APPMASK_SPARK_SHIELD) && smCharInfo.JOB_CODE == JOBCODE_KNIGHT && PatDivineShield)
                    model = beginning && (AttackSkil & 0xFF) == SKILL_PLAY_DIVINE_INHALATION ? tool.Model : PatDivineShield;
                if ((dwDispAppSkill & SKILL_APPMASK_GODLY_SHIELD) && smCharInfo.JOB_CODE == JOBCODE_KNIGHT && PatGodlyShield)
                    model = beginning && (AttackSkil & 0xFF) == SKILL_PLAY_GODLY_SHIELD ? tool.Model : PatGodlyShield;
            }
            auto &rendered = left ? Rend_HvLeftHand : Rend_HvRightHand;
            rendered = !tool.ColorBlink || !tool.sColors[SMC_A];
            if (!rendered) return;
            const int blink = SetRenderBlinkColor(&tool);
            std::optional<smLib3d::Matrix> blinkWorld;
            if (tool.BlinkScale && blink)
            {
                // A blinking back weapon uses the hand for its first mesh;
                // the back transform remains the cached deferred attachment.
                auto hand = world;
                if (!back || hovering || cachedSocket(tool.Socket, hand))
                {
                    smLib3d::Matrix scale;
                    scale(0, 0) = scale(1, 1) = scale(2, 2) = ToolBlinkScale(tool, blink);
                    blinkWorld = smLib3d::Multiply(hand, scale);
                }
            }
            if (!blinkWorld && !GetNodeTransform(strike ? ShieldSocket : node, frame, angle, drawWorld))
            {
                RestoreRenderBlinkColor();
                return;
            }
            if (hovering && !blinkWorld)
            {
                drawWorld = smLib3d::Multiply(drawWorld, ShamanPhantomOffset());
                drawWorld(1, 3) += PhantomRaise;
            }
            const bool drawn = DrawAttachment(model, tool.Pose ? &*tool.Pose : nullptr, drawWorld, Posi, CameraPosi, CameraAngle,
                1, blinkWorld ? &*blinkWorld : nullptr);
            if (drawn && !blinkWorld) sampledToolPose = true;
            RestoreRenderBlinkColor();
            if (strike && (AttackSkil & 0xFF) == SKILL_PLAY_SHIELD_STRIKE)
            {
                Priston::Render::projectedGeometry.Color_R = strikeR; Priston::Render::projectedGeometry.Color_G = strikeG; Priston::Render::projectedGeometry.Color_B = strikeB;
            }
        };
        if (held)
        {
            drawTool(HvLeftHand, true, smLib3d::NoIndex);
            if (phantom)
                drawTool(HvRightHand, false, BackSockets[0], true);
            else if (!HideWeapon && !((dwActionItemCode & sinITEM_MASK2) == sinWT1 && ShootingFlag))
                drawTool(HvRightHand, false, smLib3d::NoIndex);
        }
        else
        {
            if (phantom)
                drawTool(HvRightHand, false, BackSockets[0], true);
            else if (dwActionItemCode && dwItemSetting >= 1 && dwItemSetting <= 3)
            {
                const auto backSocket = BackSockets[dwItemSetting - 1];
                // Daggers hang twice, as the right-hand model; another dual weapon goes on the back once.
                if (HvRightHand.dwItemCode == dwActionItemCode && DualBackSockets[0] != smLib3d::NoIndex &&
                    DualBackSockets[1] != smLib3d::NoIndex)
                {
                    drawTool(HvRightHand, false, DualBackSockets[0]);
                    drawTool(HvRightHand, true, DualBackSockets[1]);
                }
                else if (backSocket != smLib3d::NoIndex && HvRightHand.dwItemCode == dwActionItemCode)
                    drawTool(HvRightHand, false, backSocket);
                else if (backSocket != smLib3d::NoIndex && HvLeftHand.dwItemCode == dwActionItemCode)
                    drawTool(HvLeftHand, true, backSocket);
            }
            if (HvLeftHand.dwItemCode != dwActionItemCode) drawTool(HvLeftHand, true, smLib3d::NoIndex);
        }
        if ((MotionInfo->State == CHRMOTION_STATE_ATTACK || MotionInfo->State == CHRMOTION_STATE_SKILL) &&
            (dwActionItemCode & sinITEM_MASK2) == sinWS1 && !HvRightHand.Model && !ShootingFlag && !HideWeapon)
        {
            smLib3d::Matrix hand;
            if (GetNodeTransform(HvRightHand.Socket, frame, angle, hand))
                DrawAttachment(PatArrow, nullptr, hand, Posi, CameraPosi, CameraAngle);
        }
    }
    if (ShootingFlag)
    {
        angle = ShootingAngle;
        angle.y = (ANGLE_180 - angle.y) & ANGCLIP;
        const bool arrow = (dwActionItemCode & sinITEM_MASK2) == sinWS1;
        if (!arrow) angle.x = (angle.x - ANGLE_90) & ANGCLIP;
        const auto model = arrow ? PatArrow : HvRightHand.Model;
        if (model)
        {
            smLib3d::Pose flight(model->model);
            flight.SetRootTransform(Priston::Render::BuildModelTransform(ShootingPosi, angle));
            flight.Evaluate(model->model->Data().animations.empty() ? smLib3d::NoIndex : 0, 0, false);
            renderDevice.DrawModel(model->model, flight, model->directory, ShootingPosi, CameraPosi, CameraAngle,
                false, nullptr, {}, 1, false);
        }
    }

rendSkip:

	Priston::Render::projectedGeometry.Color_R = cr;
	Priston::Render::projectedGeometry.Color_G = cg;
	Priston::Render::projectedGeometry.Color_B = cb;
	Priston::Render::projectedGeometry.Color_A = ca;
	if (nl)
	{
		Priston::Render::projectedGeometry.smRendLight[0].Range=DarkLightRange;
		Priston::Render::projectedGeometry.MarkLightStateDirty();
	}
	Priston::Render::projectedGeometry.DistortionMesh = FALSE;

	return TRUE;
}

int smCHAR::DrawShadow(bool drawProjectedShadow)
{
	int a;
	POINT3D	pos;
	POINT3D angle;
	POINT3D CameraPosi , CameraAngle;

	if ( PatSizeLevel<0 || !MotionInfo ) return FALSE;

	CameraPosi.x = smCHAR_CameraX;
	CameraPosi.y = smCHAR_CameraY;
	CameraPosi.z = smCHAR_CameraZ;

	CameraAngle.x = smCHAR_CameraAngX;
	CameraAngle.y = smCHAR_CameraAngY;
	CameraAngle.z = smCHAR_CameraAngZ;

	// Deferred hand effects use this rotation even when CSM suppresses the blob.
	angle.x = Angle.x;
	angle.y = (-Angle.y+ANGLE_180)&ANGCLIP;
	angle.z = Angle.z;

	if ( drawProjectedShadow && BodyModel && PatShadow[PatSizeLevel] && MotionInfo->State!=CHRMOTION_STATE_RESTART &&
		RendSucess && RendPoint.z<12*64*fONE && PlayVanish<=0 ) {

		pos.x = pX;
		pos.y = PHeight+(1*fONE);	//pY;
		pos.z = pZ;



		a = Priston::Render::projectedGeometry.Color_A;

		if ( MotionInfo->State==CHRMOTION_STATE_DEAD )
			Priston::Render::projectedGeometry.Color_A = a-(FrameCounter<<1);			//죽을때 그림자 서서히 사라짐

		Priston::Render::projectedGeometry.Color_A -=160;

        if ( Priston::Render::projectedGeometry.Color_A>-240 )
		{
			renderDevice.SetDepthWriteEnabled(FALSE);
			renderDevice.DrawMesh(*PatShadow[PatSizeLevel], Priston::Render::BuildModelTransform(pos, angle),
				pos, CameraPosi, CameraAngle);
			renderDevice.SetDepthWriteEnabled(TRUE);
		}

		Priston::Render::projectedGeometry.Color_A = a;

	}

	//테스트

    if (RendSucess && !HideWeapon)
    {
        const auto deferred = [&](smCHARTOOL &tool, bool rendered, const smLib3d::Matrix &world) {
            if (rendered || !tool.Model || !tool.ColorBlink) return;
            const int level = SetRenderBlinkColor(&tool);
            smLib3d::Matrix scale;
            scale(0, 0) = scale(1, 1) = scale(2, 2) = ToolBlinkScale(tool, level);
            const auto blinkWorld = smLib3d::Multiply(world, scale);
            DrawAttachment(tool.Model, tool.Pose ? &*tool.Pose : nullptr, world,
                Posi, CameraPosi, CameraAngle, 1, &blinkWorld);
            RestoreRenderBlinkColor();
        };
        deferred(HvRightHand, Rend_HvRightHand, HvRightHand_Matrix);
        deferred(HvLeftHand, Rend_HvLeftHand, HvLeftHand_Matrix);
    }
    if ((dwDispAppSkill & SKILL_APPMASK_EXTREME_SHIELD) && PatEffectShield &&
        (MotionInfo->State != CHRMOTION_STATE_SKILL || (AttackSkil & 0xFF) != SKILL_PLAY_EXTREME_SHIELD) &&
        RendSucess && HvLeftHand.Model && (HvLeftHand.dwItemCode & sinITEM_MASK2) == sinDS1)
    {
        const int red = Priston::Render::projectedGeometry.Color_R, green = Priston::Render::projectedGeometry.Color_G, blue = Priston::Render::projectedGeometry.Color_B, alpha = Priston::Render::projectedGeometry.Color_A;
        const int cycle = dwPlayTime >> 4;
        int pulse = cycle & 0x3F;
        if (cycle & 0x40) pulse = 0x40 - pulse;
        const double scale = (int(fONE * 0.9f) + 2 * pulse) / double(fONE);
        Priston::Render::projectedGeometry.Color_R = Priston::Render::projectedGeometry.Color_G = Priston::Render::projectedGeometry.Color_B = Priston::Render::projectedGeometry.Color_A = 0;
        DrawAttachment(PatEffectShield, nullptr, HvLeftHand_Matrix, Posi, CameraPosi, CameraAngle, scale);
        Priston::Render::projectedGeometry.Color_R = red; Priston::Render::projectedGeometry.Color_G = green; Priston::Render::projectedGeometry.Color_B = blue; Priston::Render::projectedGeometry.Color_A = alpha;
    }
    if ((AttackSkil & 0xFF) == SKILL_PLAY_EXPANSION && RendSucess && HvRightHand.Model &&
        MotionInfo->State == CHRMOTION_STATE_ATTACK)
    {
        const int rank = (AttackSkil >> 8) - 1;
        if (rank >= 0 && rank < 10)
        {
            const int alpha = Priston::Render::projectedGeometry.Color_A, red = Priston::Render::projectedGeometry.Color_R;
            Priston::Render::projectedGeometry.Color_A = std::max(-192, -96 - (FrameCounter << 1));
            Priston::Render::projectedGeometry.Color_R = 128;
            const int size = std::min(FrameCounter << 3, SkillLevels<SKILL_EXPANSION, SkillColumn::Size>()[rank] * fONE / 100) + fONE / 4;
            smLib3d::Matrix scale;
            scale(0, 0) = scale(1, 1) = scale(2, 2) = 1 + size / double(fONE);
            const auto expanded = smLib3d::Multiply(HvRightHand_Matrix, scale);
            DrawAttachment(HvRightHand.Model, HvRightHand.Pose ? &*HvRightHand.Pose : nullptr,
                HvRightHand_Matrix, Posi, CameraPosi, CameraAngle, 1, &expanded);
            Priston::Render::projectedGeometry.Color_A = alpha; Priston::Render::projectedGeometry.Color_R = red;
        }
    }
    if (Clan_CastleMasterFlag && smCharInfo.ClassClan && PatCrown && RendSucess &&
        RendPoint.z < 12 * 64 * fONE && PlayVanish <= 0)
    {
        const int pulse = (dwPlayTime >> 2) & 0xFF;
        pos = {pX, pY + PatHeight + 10 * fONE + ((pulse & 0x80) ? (pulse & 0x7F) : 0x80 - (pulse & 0x7F)), pZ};
        angle = {0, int((dwPlayTime >> 2) & ANGCLIP), 0};
        smLib3d::Pose crown(PatCrown->model);
        crown.SetRootTransform(Priston::Render::BuildModelTransform(pos, angle));
        crown.Evaluate(PatCrown->model->Data().animations.empty() ? smLib3d::NoIndex : 0, 0, false);
        renderDevice.SetDepthWriteEnabled(FALSE);
        renderDevice.DrawModel(PatCrown->model, crown, PatCrown->directory, pos, CameraPosi, CameraAngle, false,
            nullptr, {}, 1, false);
        renderDevice.SetDepthWriteEnabled(TRUE);
    }
    return TRUE;
}

int GetProjPosi( int &x3d , int &y3d, int &z3d , POINT3D *CameraPosi , POINT3D *CameraAngle )
{

	int x2d,y2d;
	smMATRIX	trans,rX,rY,rZ,rm;
//	smPOINT3D	*pV;
	int sx,sy,sz;
	int cx,cy,cz;

	cx = x3d - CameraPosi->x;
	cy = y3d - CameraPosi->y;
	cz = z3d - CameraPosi->z;

	smIdentityMatrix( rX );
	smIdentityMatrix( rY );
	smIdentityMatrix( rZ );
	smIdentityMatrix( trans );
	smZeroMatrix( rm );

	smRotateXMatrix( rX , (-CameraAngle->x)&ANGCLIP );
	smRotateYMatrix( rY , (-CameraAngle->y)&ANGCLIP );
	smRotateZMatrix( rZ , (-CameraAngle->z)&ANGCLIP );
	smTranslateMatrix( trans , cx,cy,cz  );

	smMatrixMult( rm , trans, rY );
	smMatrixMult( rm , rm, rX );
	smMatrixMult( rm , rm, rZ );


		sx = x3d * rm._11 +
			 y3d * rm._21 +
			 z3d * rm._31;


		sy = x3d * rm._12 +
			 y3d * rm._22 +
			 z3d * rm._32 ;

		sz = x3d * rm._13 +
			 y3d * rm._23 +
			 z3d * rm._33 ;

		x3d = (sx>>FLOATNS)+ rm._41 ;
		y3d = (sy>>FLOATNS)+ rm._42 ;
		z3d = (sz>>FLOATNS)+ rm._43 ;


    if (z3d > 0)
    {
		x3d = MidX + ((x3d * viewdistZ) / z3d);
		y3d = MidY - ((y3d * viewdistZ) / z3d);
		z3d >>=FLOATNS;
		return TRUE;

    }
    else
    {
		x2d = CLIP_OUT;
		y2d = CLIP_OUT;
		return FALSE;
    }

}

