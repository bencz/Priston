#include "core/text/BoundedText.h"
#include <cstdio>
#include "assets/models/PatternCache.h"
#include "presentation/effects/EffectRandom.h"
#include "platform/FileSystem.h"
#include "core/diagnostics/Log.h"
#include "platform/Types.h"
#include "app/HoLinkHeader.h"
#include "app/sinMain.h"
#include "game/world/field.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"
#include "render/settings/GraphicsSettings.h"

#include "render/shared/Clouds.h"

#include <cctype>
#include <utility>


HoSky	SkyBackGround;

SkyLayerRole SkyLayerRoleFromKeyword(const char *keyword)
{
	static const std::pair<const char *, SkyLayerRole> kRoles[] = {{"space", SkyLayerRole::Space},
		{"sun", SkyLayerRole::Sun}, {"moon", SkyLayerRole::Moon}, {"clouds", SkyLayerRole::Clouds},
		{"hill", SkyLayerRole::Hill}, {"haze", SkyLayerRole::Haze}, {"other", SkyLayerRole::Other}};
	for(const auto &[name, role] : kRoles)
		if(_stricmp(keyword, name) == 0)
			return role;
	return SkyLayerRole::Other;
}

SkyLayerRole SkyLayerRoleFromName(const std::string &fileName)
{
	const auto separator = fileName.find_last_of("\\/");
	std::string name = fileName.substr(separator == std::string::npos ? 0 : separator + 1);
	for(char &c : name)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	const auto has = [&name](const char *part) { return name.find(part) != std::string::npos; };
	if(has("space"))
		return SkyLayerRole::Space;
	if(has("hill"))
		return SkyLayerRole::Hill;
	if(has("fog"))
		return SkyLayerRole::Haze;
	if(has("sun"))
		return has("night") ? SkyLayerRole::Moon : SkyLayerRole::Sun;
	if(has("sky"))
		return SkyLayerRole::Clouds;
	if(has("moon"))
		return SkyLayerRole::Moon;
	// A layer named after its period only ("evening.ase") is the cloud layer.
	for(const char *period : {"day.", "evening.", "night."})
		if(name.rfind(period, 0) == 0)
			return SkyLayerRole::Clouds;
	return SkyLayerRole::Other;
}

bool HoSkyDrawInfo::PhysicalSky() const
{
	if(AtmosphereMode >= 0)
		return AtmosphereMode == 1;
	bool space = false, hill = false;
	for(const auto &resource : SkyResInfoList)
	{
		if(resource.role == SkyLayerRole::Other)
			return false;
		space |= resource.role == SkyLayerRole::Space;
		hill |= resource.role == SkyLayerRole::Hill;
	}
	return space && hill;
}

void HoSkyDrawInfo::LoadRes(bool doubleSided)
{
    for (auto &resource : SkyResInfoList)
    {
        if (resource.stageSky) continue;
        try
        {
            const auto model = Priston::Assets::LoadModel(
                Priston::Platform::NormalizeAssetPath(resource.resName.c_str()), resource.directory);
            auto data = model->Data();
            // A sky's zero-normal source path supplies constant 208/255 RGB.
            // Keep this presentation variant separate from the shared asset.
            const double light = (DEFAULT_BRIGHT + 48) / 255.0;
            for (auto &mesh : data.meshes)
            {
                mesh.vertexLighting = smLib3d::VertexLighting::Color;
                mesh.lightingVectors.clear();
                mesh.normals.clear();
                mesh.tangents.clear();
                mesh.colors.assign(mesh.positions.size(), {light, light, light, 1});
                mesh.colorEffect = 0;
            }
            // Opening cloud domes contain faces wound in both directions.
            if (doubleSided)
                for (auto &material : data.materials) material.doubleSided = true;
            auto prepared = std::make_shared<const smLib3d::Model>(std::move(data));
            smLib3d::Pose pose(prepared);
            if (!prepared->Data().animations.empty()) pose.Evaluate(0, 0, false);
            resource.pose = std::move(pose);
            resource.stageSky = std::move(prepared);
        }
        catch (const std::exception &error)
        {
            Log::getInstance()->output(LOG_ERROR, "Sky model load failed: %s: %s",
                resource.resName.c_str(), error.what());
        }
    }
}

void HoSkyDrawInfo::DestroyRes()
{
    for (auto &resource : SkyResInfoList)
    {
        resource.pose.reset();
        resource.stageSky.reset();
        resource.directory.clear();
    }
}

HoSky::HoSky()
{
	FirstSkyLoadFlag = FALSE;
	//TestModeFlag = TRUE;
	Init();
}

HoSky::~HoSky()
{
	Destroy();
}


int HoSky::Draw(int x, int y, int z, int ax, int ay, int az)
{ 	
	if(DrawIndex != -1)
	 	Draw(x, y, z, ax, ay, az, DrawIndex, DrawAlphaCount, DrawNextAlphaCount);
	
	if(DrawOldIndex != -1)
		Draw(x, y, z, ax, ay, az, DrawOldIndex, DrawOldAlphaCount, DrawNextOldAlphaCount);
	

 	if(smConfig.DebugMode)
	{
		static BOOL ColorInfoFlag = FALSE;

 		if(VRKeyBuff[VK_NUMPAD7])
		{
		 	if(ColorInfoFlag == FALSE)
				ColorInfoFlag = TRUE;
			VRKeyBuff[VK_NUMPAD0] = FALSE;
		}
		if(ColorInfoFlag)
		{
			HDC opHdc;
			renderDevice.GetUiTextDC(&opHdc);
			SetBkMode( opHdc, TRANSPARENT );
		 	
			char buffer[256];
			memset(buffer, 0, sizeof(buffer));

			std::snprintf(buffer, Priston::Text::Capacity(buffer), "ColorR:%d ColorG:%d ColorB:%d Dark:%d", BackColor_R, BackColor_G, BackColor_B, DarkLevel);
			HFONT oldFont;
			if(hFont != NULL)
				oldFont = (HFONT)SelectObject( opHdc , hFont );
		  	
 			SetTextColor( opHdc, RGB(0, 0, 0) );
 			dsTextLineOut(opHdc, 11, 101, buffer, lstrlen(buffer)); 

			SetTextColor( opHdc, RGB(255, 255, 255) );
			dsTextLineOut(opHdc, 10, 100, buffer, lstrlen(buffer)); 
			
			if(Priston::Render::projectedGeometry.m_FogMode)
				std::snprintf(buffer, Priston::Text::Capacity(buffer), "포그사용: FogColorR:%d FogColorG:%d FogColorB:%d", FogEndColorR, FogEndColorG, FogEndColorB);
			else
				std::snprintf(buffer, Priston::Text::Capacity(buffer), "포그사용안함");

			SetTextColor( opHdc, RGB(255, 255, 255) );

			SetTextColor( opHdc, RGB(0, 0, 0) );
 			dsTextLineOut(opHdc, 11, 116, buffer, lstrlen(buffer)); 
			
			SetTextColor( opHdc, RGB(255, 255, 255) );
			dsTextLineOut(opHdc, 10, 115, buffer, lstrlen(buffer)); 

			std::snprintf(buffer, Priston::Text::Capacity(buffer), "포그시작위치:%d 포그끝위치:%d", FogStartPos2, FogEndPos2);

			if(oldFont)
				SelectObject(opHdc, oldFont);

			renderDevice.ReleaseUiTextDC(opHdc);
		}
	}
	
	return TRUE;
}


int HoSky::Draw(int x, int y, int z, int ax, int ay, int az, unsigned int drawIndex, int alphaCount, int alphaNextCount)
{	
	int drawR = 0;
	int drawG = 0;
	int drawB = 0;
	int drawA = 0;
	
	int oldR = 0;
	int oldG = 0;
	int oldB = 0;
	int oldA = 0;

	POINT3D camera;
	POINT3D	angle;

	memset(&camera, 0, sizeof(camera));
	memset(&angle, 0, sizeof(angle));

	if(Priston::Render::projectedGeometry.Color_R > 255)
	{
		int test = 0;
	}
	if(SkyDrawInfoList.size() && drawIndex < (int)SkyDrawInfoList.size())
	{
		if(SkyDrawInfoList[drawIndex].SkyResInfoList.size())
		{
			const bool physical = PhysicalSky(drawIndex) &&
				Priston::Render::CurrentGraphicsSettings().physicalSky;
			for(unsigned int index = 0; index < SkyDrawInfoList[drawIndex].SkyResInfoList.size(); index++)
			{
				const SkyLayerRole role = SkyDrawInfoList[drawIndex].SkyResInfoList[index].role;
				if(physical && (role == SkyLayerRole::Sun || role == SkyLayerRole::Moon || role == SkyLayerRole::Clouds))
					continue;

				int alphaTestDepth = Priston::Render::projectedGeometry.AlphaTestDepth;
                Priston::Render::projectedGeometry.AlphaTestDepth = 0;

                oldR = Priston::Render::projectedGeometry.Color_R;
				oldG = Priston::Render::projectedGeometry.Color_G;
				oldB = Priston::Render::projectedGeometry.Color_B;
                oldA = Priston::Render::projectedGeometry.Color_A;
				
				
				if(BlinkFlag && BlinkDrawFlag)
				{
 					if(index == 0)
					{
     		 			drawR = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorR + BlinkColor;
  						drawG = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorG + BlinkColor;
						drawB = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorB + BlinkColor;
						drawA = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorA + BlinkColor;
					}
					else
					{
				 		drawR = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorR;
 						drawG = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorG;
						drawB = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorB;
						drawA = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorA;
					}
				}
				else
				{
				
					drawR = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorR;
 					drawG = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorG;
					drawB = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorB;
					drawA = SkyDrawInfoList[drawIndex].SkyResInfoList[index].colorA;
				}
				
				if(SkyDrawInfoList[drawIndex].SkyResInfoList[index].fadeSlowFlag ==	0)
				{
					if(alphaCount == 100)
					{
                        Priston::Render::projectedGeometry.Color_R = drawR-255;
						Priston::Render::projectedGeometry.Color_G = drawG-255;
                        Priston::Render::projectedGeometry.Color_B = drawB-255;
                        Priston::Render::projectedGeometry.Color_A = drawA-255;
					}
					else
					{
                        Priston::Render::projectedGeometry.Color_R = drawR-255;
						Priston::Render::projectedGeometry.Color_G = drawG-255;
                        Priston::Render::projectedGeometry.Color_B = drawB-255;
                        Priston::Render::projectedGeometry.Color_A = int((float)drawA*((float)alphaCount/100.f))-255;
					}
				}
				else 
				{
					//산이 찍힐 최종적이 컬러 값이다...
					if(alphaNextCount == 100)
					{
                        Priston::Render::projectedGeometry.Color_R = drawR-255;
						Priston::Render::projectedGeometry.Color_G = drawG-255;
                        Priston::Render::projectedGeometry.Color_B = drawB-255;
                        Priston::Render::projectedGeometry.Color_A = drawA-255;
					}
					else
					{
						Priston::Render::projectedGeometry.Color_R = drawR-255;
						Priston::Render::projectedGeometry.Color_G = drawG-255;
                        Priston::Render::projectedGeometry.Color_B = drawB-255;
                        Priston::Render::projectedGeometry.Color_A = int((float)drawA*((float)alphaNextCount/100.f))-255;
					}
				}

			 	if ( y>150000 ) 
					y=150000;

 				camera.x = 0;
				camera.y = 0;
				camera.z = 0;

				angle.x = 0;
				angle.y = 0;
   				angle.z = 0;
				
				if(SkyDrawInfoList[drawIndex].SkyResInfoList[index].stageSky != NULL)
				{
					renderDevice.SetDepthWriteEnabled(FALSE);
                    auto &resource = SkyDrawInfoList[drawIndex].SkyResInfoList[index];

 					camera.x = 0;
					camera.y = y/8;
					camera.z = 0;

   					angle.x = ax;
					angle.y = ay;
					angle.z = az;
					
					//smRender.Init();
                    Priston::Render::projectedGeometry.SetCameraPosi(x, y, z, ax, ay, az);
                    renderDevice.SetSkyBackdrop(!physical ? SkyBackdropMode::Painted :
                        role == SkyLayerRole::Space ? SkyBackdropMode::Atmosphere :
                        role == SkyLayerRole::Hill ? SkyBackdropMode::Scenery : SkyBackdropMode::Painted);
                    renderDevice.DrawModel(resource.stageSky, *resource.pose,
                        resource.directory, POINT3D{}, camera, angle, true);
                    renderDevice.SetSkyBackdrop(SkyBackdropMode::Painted);
 					
					renderDevice.SetDepthWriteEnabled(TRUE);
				}
				
				Priston::Render::projectedGeometry.Color_R = oldR;
				Priston::Render::projectedGeometry.Color_G = oldG;
				Priston::Render::projectedGeometry.Color_B = oldB;
				Priston::Render::projectedGeometry.Color_A = oldA;
				
				Priston::Render::projectedGeometry.AlphaTestDepth = alphaTestDepth;
			}
		}
	}
	
	return TRUE;
}


void HoSky::ParticleEffectSpawn()
{
	float charPosX;
	float charPosZ;

	float cameraPosX;
	float cameraPosZ;

  	charPosX = (float)lpCurPlayer->pX/256.f;
	charPosZ = (float)lpCurPlayer->pZ/256.f;
	
	cameraPosX = (float)Priston::Render::projectedGeometry.CameraPosiX/256.f;
	cameraPosZ = (float)Priston::Render::projectedGeometry.CameraPosiZ/256.f;
	
	float termX = (charPosX - cameraPosX);
	float termZ = (charPosZ - cameraPosZ);

 	float length = (float)sqrt(termX*termX + termZ*termZ);
	
	termX = termX / length;
	termZ = termZ / length;

	POINT3D curPos;
	POINT3D desPos;

    GetMoveLocation(200*fONE, 0, 0, 0, Priston::Render::projectedGeometry.CameraAngY, 0);
	curPos.x = lpCurPlayer->pX + int(termX * 256.f * float(EffectRandom()%700 + 100))+GeoResult_X;
	curPos.y = lpCurPlayer->pY + 130000;
	curPos.z = lpCurPlayer->pZ + int(termZ * 256.f * float(EffectRandom()%700 + 100))+GeoResult_Z;

    GetMoveLocation(-200*fONE, 0, 0, 0, Priston::Render::projectedGeometry.CameraAngY, 0);
	desPos.x = curPos.x+GeoResult_X;
	desPos.y = lpCurPlayer->pY;
	desPos.z = curPos.z+GeoResult_Z;
	
 	AssaParticle_TerrainFire(&curPos, &desPos);
	
	
	/*
	POINT3D curPos;
	POINT3D desPos;

  	GetMoveLocation(0, 0, -200*fONE, 0, smRender.CameraAngY, 0);
	curPos.x = smRender.CameraPosiX + GeoResult_X;
	curPos.y = smRender.CameraPosiY + 50000;
	curPos.z = smRender.CameraPosiZ + GeoResult_Z;

 	GetMoveLocation(-200*fONE, 0, 0, 0, smRender.CameraAngY, 0);
	desPos.x = curPos.x+GeoResult_X;
	desPos.y = -200000;
	desPos.z = curPos.z+GeoResult_Z;
	
 	AssaParticle_TerrainFire(&curPos, &desPos);
	*/

}

int HoSky::Main()
{
  	if( ((DrawIndex == 21) && (CodeID == FIELD_BACKIMAGE_IRONBOSS)) ||
		(CodeID == 0x80) )
	{
        BlinkTime--;
		if(BlinkTime <= 0)
			BlinkTime = 400;
        
  		if((BlinkTime%300) == 0 && !BlinkFlag)
		{
  			BlinkFlag = TRUE;
			BlinkCount = 0;
			BlinkColor = 90;
		}
		
   		if(BlinkFlag)
		{
			if((BlinkTime%5) == 0)
			{
				BlinkDrawFlag = !BlinkDrawFlag;
				BlinkCount++;
				BlinkColor -= 5;
				if(BlinkCount >= 7)
				{
					BlinkFlag = FALSE;
					BlinkDrawFlag = FALSE;
					BlinkCount = 0;

				}
			}
		}
		if(CodeID != 0x23)
		{
			if( (ParticleCount <= 70 * 8) && (BlinkTime%60) == 0)
				ParticleEffectSpawn();
			if( (ParticleCount > 70 * 8) && (BlinkTime%350) == 0)
				ParticleEffectSpawn();
			ParticleCount++;
		}
	}
	else
	{
		BlinkFlag = FALSE;
		BlinkDrawFlag = FALSE;
		BlinkCount = 0;
		ParticleCount = 0;
	}
	
	

 	if((CodeID == FIELD_BACKIMAGE_DAYSNOW ||
	    CodeID == FIELD_BACKIMAGE_GLOWSNOW ||
  	    CodeID == FIELD_BACKIMAGE_NIGHTSNOW) && StartSnowFlag == FALSE)
	{
		if(lpCurPlayer != NULL)
		{
			POINT3D charPos;
			charPos.x = lpCurPlayer->pX;
			charPos.y = lpCurPlayer->pY+100000;
			charPos.z = lpCurPlayer->pZ;

			SnowParticleNum = g_NewParticleMgr.Start("Snow", charPos);
			StartSnowFlag = TRUE;
		}
	}
	
	if((CodeID != FIELD_BACKIMAGE_DAYSNOW) &&
	   (CodeID != FIELD_BACKIMAGE_GLOWSNOW) &&
 	   (CodeID != FIELD_BACKIMAGE_NIGHTSNOW) )
	{
		StartSnowFlag = FALSE;
		if(SnowParticleNum != -1)
			g_NewParticleMgr.SetStop(SnowParticleNum);
	}

	if((CodeID == FIELD_BACKIMAGE_DAYSNOW ||
	    CodeID == FIELD_BACKIMAGE_GLOWSNOW ||
	    CodeID == FIELD_BACKIMAGE_NIGHTSNOW) && StartSnowFlag == TRUE)
	{
		if(lpCurPlayer != NULL)
		{
			GetMoveLocation( 0, 0, 40*fONE, 0, lpCurPlayer->Angle.y, 0);
		
			Priston::Render::Float3 charPos;
  			charPos.x = (float)lpCurPlayer->pX+GeoResult_X;
			charPos.y = (float)lpCurPlayer->pY+30000;
			charPos.z = (float)lpCurPlayer->pZ+GeoResult_Z;
			g_NewParticleMgr.SetPos(SnowParticleNum, charPos);
		}
	}


	if(DrawAlphaCount < 100 && (TimeCount%6) == 0 )
		DrawAlphaCount++;

	if(DrawOldAlphaCount > 0 && (TimeCount%4) == 0)
		DrawOldAlphaCount--;
	
	if(DrawNextAlphaCount < 100)
		DrawNextAlphaCount++;
	
  	if(DrawNextAlphaCount >= 100 && DrawNextFlag == FALSE)
		DrawNextFlag = TRUE;
	
    if(DrawNextFlag)
  	{
		if(DrawOldAlphaCount < 20 && DrawNextOldAlphaCount > 0 && (TimeCount%2) == 0)
 			DrawNextOldAlphaCount--;
	}
	
	//하늘의 알파값들이 완전이 변해서 하늘의 변화가 완전히 끝났을 경우..
	if(DrawOldAlphaCount == 0 && DrawNextOldAlphaCount == 0)
	{
		DrawOldAlphaCount = -1;
		DrawNextOldAlphaCount = -1;
		DrawOldIndex = -1;
	}
	
	if(FieldStartColorDelay != -1)
	{
		if(FieldStartColorDelay <= TimeCount)
		{ 
			BackColor_mR = FieldColorR;
			BackColor_mG = FieldColorG;
			BackColor_mB = FieldColorB;
			FieldStartColorDelay = -1;
		}
	}
	
	if( (FogStartColorR != FogEndColorR) ||
		(FogStartColorG != FogEndColorG) ||
		(FogStartColorB != FogEndColorB) ||
 		(FogStartColorA != FogEndColorA) ||
		(FogStartPos1 != FogStartPos2) ||
		(FogEndPos1 != FogEndPos2))
	{
		if(FogStartColorR < FogEndColorR)
			FogStartColorR++;
		if(FogStartColorR > FogEndColorR)
			FogStartColorR--;
		
		if(FogStartColorG < FogEndColorG)
			FogStartColorG++;
		if(FogStartColorG > FogEndColorG)
			FogStartColorG--;

		if(FogStartColorB < FogEndColorB)
			FogStartColorB++;
		if(FogStartColorB > FogEndColorB)
			FogStartColorB--;

		if(FogStartColorA < FogEndColorA)
			FogStartColorA++;
		if(FogStartColorA > FogEndColorA)
			FogStartColorA--;
		


		if(FogStartPos1 < FogStartPos2)
			FogStartPos1++;
		if(FogStartPos1 > FogStartPos2)
			FogStartPos1--;
		
		if(FogEndPos1 < FogEndPos2)
			FogEndPos1++;
		if(FogEndPos1 > FogEndPos2)
			FogEndPos1--;
		

        Priston::Render::projectedGeometry.m_dwFogColor = RGBA_MAKE(FogStartColorR, FogStartColorG, FogStartColorB, FogStartColorA);
		if( (Priston::Render::projectedGeometry.m_dwFogColor%10) == 0)
			renderDevice.SetFogColor(Priston::Render::projectedGeometry.m_dwFogColor);
		
		Priston::Render::projectedGeometry.m_fFogStNum  = (float)FogStartPos1*4.f;
		if( (FogStartPos1 % 10) == 0)
			renderDevice.SetFogStart(Priston::Render::projectedGeometry.m_fFogStNum);
		
		if( (FogEndPos1 % 10) == 0)
		Priston::Render::projectedGeometry.m_fFogEndNum = (float)FogEndPos1*4.f;
		renderDevice.SetFogEnd(Priston::Render::projectedGeometry.m_fFogEndNum);

		if( (FogStartColorR == FogEndColorR) &&
			(FogStartColorG == FogEndColorG) &&
			(FogStartColorB == FogEndColorB) &&
			(FogStartColorA == FogEndColorA) &&
			(FogStartPos1 == FogStartPos2) &&
		    (FogEndPos1 == FogEndPos2) )

		{
            Priston::Render::projectedGeometry.m_dwFogColor = RGBA_MAKE(FogStartColorR, FogStartColorG, FogStartColorB, FogStartColorA);
			renderDevice.SetFogColor(Priston::Render::projectedGeometry.m_dwFogColor);
		
			Priston::Render::projectedGeometry.m_fFogStNum  = (float)FogStartPos1*4.f;
			renderDevice.SetFogStart(Priston::Render::projectedGeometry.m_fFogStNum);
		
			Priston::Render::projectedGeometry.m_fFogEndNum = (float)FogEndPos1*4.f;
			renderDevice.SetFogEnd(Priston::Render::projectedGeometry.m_fFogEndNum);
			
			if(!SkyDrawInfoList[DrawIndex].FogFlag)
				if(Priston::Render::projectedGeometry.m_FogMode)
					Priston::Render::projectedGeometry.m_FogMode = 0;
		}
	}

	TimeCount++;
	return true;
}

void HoSky::LoadRes()
{
	for(unsigned int index = 0; index < SkyDrawInfoList.size(); index++)
	{
		SkyDrawInfoList[index].LoadRes(index == 22);
	}

}


void HoSky::DestroyRes()
{
	for(unsigned int index = 0; index < SkyDrawInfoList.size(); index++)
	{
		SkyDrawInfoList[index].DestroyRes();
	}
}

extern int DarkLight;
void HoSky::Create()
{

	FILE *fp;	if(smConfig.ScreenColorBit == 32)
 		fp = fopen("Effect\\Sky\\test32.txt", "rt");
	else
		fp = fopen("Effect\\Sky\\test16.txt ", "rt");

	if( fp == NULL)
		return;

	HoSkyDrawInfo	tempSkyDrawInfo;
	skyResInfo      tempSkyResInfo;
	char	bufferLine[256];
	char	bufferResName[256];
	char	token[256];
	while( !feof(fp) )
	{
		fgets(bufferLine, 256, fp);
		sscanf(bufferLine, "%s", token);
		if(_stricmp(token, "TestMode:") == 0)
			sscanf(bufferLine, "%s%d", token, &TestModeFlag);
		if(_stricmp(token, "StartSky:") == 0)
			sscanf(bufferLine, "%s%d", token, &DrawIndex);
		sscanf(bufferLine, "%s%s", token, token);		//하늘 이름이 나오고 '{' 이 나온다.

		if(_stricmp(token, "{") == 0)
		{
 			tempSkyDrawInfo.FogFlag = false;
			while(_stricmp(token, "}") != 0)
			{
				if(_stricmp(token, "LightColor:") == 0)
					sscanf(bufferLine, "%s%d%d%d", token, &tempSkyDrawInfo.LightColorR, &tempSkyDrawInfo.LightColorG, &tempSkyDrawInfo.LightColorB);
				if(_stricmp(token, "LightDark:") == 0)
					sscanf(bufferLine, "%s%d", token, &tempSkyDrawInfo.LightDark);
				if(_stricmp(token, "Clouds:") == 0)
					sscanf(bufferLine, "%s%f", token, &tempSkyDrawInfo.CloudCover);
				if(_stricmp(token, "Atmosphere:") == 0)
				{
					char mode[64] = {};
					if(sscanf(bufferLine, "%s%63s", token, mode) == 2)
						tempSkyDrawInfo.AtmosphereMode = _stricmp(mode, "hybrid") == 0 ? 1 : 0;
				}
				if(_stricmp(token, "FileName:") == 0)
				{
					sscanf(bufferLine, "%s%s%s%d%s%d%d%d%d",
					token, bufferResName, token, &tempSkyResInfo.fadeSlowFlag, token, 
					&tempSkyResInfo.colorR,
					&tempSkyResInfo.colorG,
					&tempSkyResInfo.colorB,
 					&tempSkyResInfo.colorA);
					
					tempSkyResInfo.resName = bufferResName;
					tempSkyResInfo.role = SkyLayerRoleFromName(tempSkyResInfo.resName);
					if(const char *role = strstr(bufferLine, "Role:"))
					{
						char keyword[64] = {};
						if(sscanf(role + 5, "%63s", keyword) == 1)
							tempSkyResInfo.role = SkyLayerRoleFromKeyword(keyword);
					}
					tempSkyDrawInfo.SkyResInfoList.push_back(tempSkyResInfo);
					tempSkyResInfo.fadeSlowFlag = 0;
				}

				//포그 관련 값을 읽어 들이기....
				if(_stricmp(token, "Fog:") ==  0) 
				{
					tempSkyDrawInfo.FogFlag = true;
					sscanf(bufferLine, "%s%s%d%s%d%s%d%d%d%d", token, token
						,&tempSkyDrawInfo.FogStartPos, token, &tempSkyDrawInfo.FogEndPos, token, &tempSkyDrawInfo.FogColorR,
						&tempSkyDrawInfo.FogColorG, &tempSkyDrawInfo.FogColorB, &tempSkyDrawInfo.FogColorA);

				}
				
				//Clipping 관련
				if(_stricmp(token, "Clipping:") == 0)
				{
					sscanf(bufferLine, "%s%d", token, &tempSkyDrawInfo.ClippingFlag);
				}
				
				// 한라인 처리하기
				fgets(bufferLine, 256, fp);
				sscanf(bufferLine, "%s", token);
				// 주석 처리
				if(strlen(token) >= 10)
				{
					if(token[0] == '/' && token[1] == '/')
					{
						fgets(bufferLine, 256, fp);
						sscanf(bufferLine, "%s", token);	//한줄을 넘긴다.
					}
				}
			}

 			//if(tempSkyDrawInfo.SkyResInfoList.size())
			//{
 				SkyDrawInfoList.push_back(tempSkyDrawInfo);
				tempSkyDrawInfo.FogFlag = false;
				tempSkyDrawInfo.ClippingFlag = true;
				tempSkyDrawInfo.ChangeSkyNum = 0;
				tempSkyDrawInfo.ChangeSkyTime = 0;
				tempSkyDrawInfo.ChangeNextSkyEnd = false;
				tempSkyDrawInfo.AtmosphereMode = -1;
				tempSkyDrawInfo.CloudCover = -1.0f;
				tempSkyDrawInfo.SkyResInfoList.erase(tempSkyDrawInfo.SkyResInfoList.begin(), tempSkyDrawInfo.SkyResInfoList.end());
			//}

		}
	}

	if(fp)
		fclose(fp);
	
	LoadRes();
	
	if(DrawIndex != -1 && TestModeFlag)
	{
		//이미지를 처음 읽을 때만..
 		if(SkyDrawInfoList[DrawIndex].FogFlag)
		{
            Priston::Render::projectedGeometry.m_FogMode = 1;
			
			FogEndColorR = SkyDrawInfoList[DrawIndex].FogColorR;
			FogEndColorG = SkyDrawInfoList[DrawIndex].FogColorG;
			FogEndColorB = SkyDrawInfoList[DrawIndex].FogColorB;
			FogEndColorA = SkyDrawInfoList[DrawIndex].FogColorA;

			FogStartPos2 = SkyDrawInfoList[DrawIndex].FogStartPos/4;
 			FogEndPos2   = SkyDrawInfoList[DrawIndex].FogEndPos/4;
			
			if(FogStartPos2 > 3000/4)
				FogStartPos2 = 3000/4;

			if(FogEndPos2 > 3000/4)
				FogEndPos2 = 3000/4;

		}
		else
		{
			//포그 모드인 경우 포그는 꺼준다.
			if(Priston::Render::projectedGeometry.m_FogMode)
			{
				FogStartPos2 = FogStartPos1 + 3000/4;
				FogEndPos2 = FogEndPos1 + 3000/4;
			}
		}	
		
		SetFieldColor(SkyDrawInfoList[DrawIndex].LightColorR, SkyDrawInfoList[DrawIndex].LightColorG,
		SkyDrawInfoList[DrawIndex].LightColorB, SkyDrawInfoList[DrawIndex].LightDelay);
		
		DarkLight = SkyDrawInfoList[DrawIndex].LightDark;
		DarkLevel_Fix = 0;
		TimeCount = 0;
	}
	
	FirstSkyLoadFlag = TRUE;
}


void HoSky::Init()
{
	outdoorLighting_.Reset();
    DrawIndex = -1;
	DrawOldIndex = -1;
	DrawAlphaCount = 100;
	TimeCount = 0;
	CodeID = -1;
	FieldStartColorDelay = -1;

	FieldColorR = 0;
	FieldColorG = 0;
	FieldColorB = 0;

	//FogStartColor = 0;
	//FogEndColor = 0;
	FogStartColorR = 0;
	FogStartColorG = 0;
	FogStartColorB = 0;
	FogStartColorA = 0;

	FogEndColorR = 0;
	FogEndColorG = 0;
	FogEndColorB = 0;
	FogEndColorA = 0;

	FogStartPos1 = 1000;
	FogStartPos2 = 1000;

	FogEndPos1 = 3000;
	FogEndPos2 = 3000;
	
	BlinkTime = 200;
	BlinkColor = 65;
	BlinkFlag = FALSE;
	BlinkDrawFlag = FALSE;
	BlinkCount = 0;
	ParticleCount = 0;
	SnowParticleNum = -1;
	StartSnowFlag = FALSE;
}


//버퍼 내용 초기화..
void HoSky::Destroy()
{
	DestroyRes();
	SkyDrawInfoList.erase(SkyDrawInfoList.begin(), SkyDrawInfoList.end());
	DrawIndex = -1;
}


unsigned int HoSky::SetDrawIndex(unsigned drawIndex, int codeID)
{

	CodeID = codeID;
 	if(drawIndex >= SkyDrawInfoList.size() && drawIndex < -1)
		return -1;

	//이미지를 처음 읽을 때만..
 	if(DrawIndex == -1)
	{
		DrawOldIndex = -1;
		DrawIndex = drawIndex;

		DrawAlphaCount = 100;
	}
	else
	{
		DrawOldIndex = DrawIndex;
		DrawIndex = drawIndex;
		
		
		DrawAlphaCount = 50;
		DrawOldAlphaCount = 100;
		
		DrawNextAlphaCount = 0;
		DrawNextOldAlphaCount = 100;
		DrawNextFlag = FALSE;
	}
	
	if(DrawIndex != -1)
 	{
		if(SkyDrawInfoList[DrawIndex].FogFlag)
		{
            Priston::Render::projectedGeometry.m_FogMode = 1;
			
			FogEndColorR = SkyDrawInfoList[DrawIndex].FogColorR;
			FogEndColorG = SkyDrawInfoList[DrawIndex].FogColorG;
			FogEndColorB = SkyDrawInfoList[DrawIndex].FogColorB;
			FogEndColorA = SkyDrawInfoList[DrawIndex].FogColorA;

			FogStartPos2 = SkyDrawInfoList[DrawIndex].FogStartPos/4;
 			FogEndPos2   = SkyDrawInfoList[DrawIndex].FogEndPos/4;
			
			if(FogStartPos2 > 3000/4)
				FogStartPos2 = 3000/4;

			if(FogEndPos2 > 3000/4)
				FogEndPos2 = 3000/4;

		}
		else
		{
			//포그 모드인 경우 포그는 꺼준다.
			if(Priston::Render::projectedGeometry.m_FogMode)
			{
				FogStartPos2 = FogStartPos1 + 3000/4;
				FogEndPos2 = FogEndPos1 + 3000/4;
			}
		}	
	}
	
	SetFieldColor(SkyDrawInfoList[DrawIndex].LightColorR, SkyDrawInfoList[DrawIndex].LightColorG,
		SkyDrawInfoList[DrawIndex].LightColorB, SkyDrawInfoList[DrawIndex].LightDelay);
	
	DarkLight = SkyDrawInfoList[DrawIndex].LightDark;
	DarkLevel_Fix = 0;
	TimeCount = 0;
	
	return DrawIndex;
}


unsigned int HoSky::SetNextDrawIndex()
{
    DrawOldIndex = DrawIndex;
	DrawIndex++;
	if(DrawIndex >= (int)SkyDrawInfoList.size())
		DrawIndex = 0;
	if(DrawIndex != -1)
 	{
		/*
		int testNum = SkyDrawInfoList[DrawIndex].ChangeSkyNum;

		if(SkyDrawInfoList[DrawIndex].ChangeSkyNum != -1)
		{
			SkyChangeFlag = TRUE;
			SkyChangeState = 0;
			SkyChangeTimeCount = 0;

			//SkyChangeTimeCount = SkyDrawInfoList[DrawIndex].ChangeSkyTime;
		}
		*/

 		if(SkyDrawInfoList[DrawIndex].FogFlag)
		{
            Priston::Render::projectedGeometry.m_FogMode = 1;
			
			FogEndColorR = SkyDrawInfoList[DrawIndex].FogColorR;
			FogEndColorG = SkyDrawInfoList[DrawIndex].FogColorG;
			FogEndColorB = SkyDrawInfoList[DrawIndex].FogColorB;
			FogEndColorA = SkyDrawInfoList[DrawIndex].FogColorA;

			FogStartPos2 = SkyDrawInfoList[DrawIndex].FogStartPos/4;
 			FogEndPos2   = SkyDrawInfoList[DrawIndex].FogEndPos/4;
			
			if(FogStartPos2 > 3000/4)
				FogStartPos2 = 3000/4;

			if(FogEndPos2 > 3000/4)
				FogEndPos2 = 3000/4;

		}
		else
		{
			//포그 모드인 경우 포그는 꺼준다.
			if(Priston::Render::projectedGeometry.m_FogMode)
			{
				FogStartPos2 = FogStartPos1 + 3000/4;
				FogEndPos2 = FogEndPos1 + 3000/4;
			}
		}	
	}


	DrawAlphaCount = 50;
	DrawOldAlphaCount = 100;

	DrawNextAlphaCount = 0;
	DrawNextOldAlphaCount = 100;
	DrawNextFlag = FALSE;
	
	/*
	if(DrawTimeAlphaCountState == 4)
	{
		DrawTimeAlphaCount = 0;
		DrawTimeAlphaCountState = 0;
	}
	*/

	TimeCount = 0;
	
	int r = SkyDrawInfoList[DrawIndex].LightColorR;
	int g = SkyDrawInfoList[DrawIndex].LightColorG;
	int b = SkyDrawInfoList[DrawIndex].LightColorB;
	
 	SetFieldColor(SkyDrawInfoList[DrawIndex].LightColorR, SkyDrawInfoList[DrawIndex].LightColorG,
		SkyDrawInfoList[DrawIndex].LightColorB, SkyDrawInfoList[DrawIndex].LightDelay);
	
	DarkLight = SkyDrawInfoList[DrawIndex].LightDark;
	
	return DrawIndex;
}

int InitSky()
{
	SkyBackGround.Init();
	return TRUE;
}

int CreateSky()
{
	if(SkyBackGround.FirstSkyLoadFlag == FALSE)
	{
		SkyBackGround.Init();
		SkyBackGround.Destroy();
		SkyBackGround.Create();
	}
	
	return TRUE;
}

int ReCreateSky()
{
	SkyBackGround.Init();
	SkyBackGround.Destroy();
	SkyBackGround.Create();
	
	return TRUE;
}

int DrawSky(int x, int y, int z, int ax, int ay, int az) //eCAMERA_TRACE *cameraTrace)
{
	
	int OnStageField;
	if ( !lpCurPlayer ) 
		OnStageField=0;
	else 
		OnStageField = lpCurPlayer->OnStageField;

	if(StageField[OnStageField] != NULL)
	{
		if( StageField[OnStageField]->State != FIELD_STATE_DUNGEON && StageField[OnStageField]->State!=FIELD_STATE_ROOM)
		SkyBackGround.Draw(x, y, z, ax, ay, az);
	}
	return TRUE;
}

int DrawOpeningSky(int x, int y, int z, int ax, int ay, int az)
{
	SkyBackGround.Draw(x, y, z, ax, ay, az);
	//SkyBackGround.DrawZBuffer(x, y, z, ax, ay, az);
	return TRUE;
}


//static BOOL DungeonInFlag = FALSE;
//static int  DungeonDarkLightFieldCode = 0;

namespace
{
int SkyDrawIndexForCode(int code)
{
    switch(code)
    {
    case FIELD_BACKIMAGE_RUIN1: return 0;
    case FIELD_BACKIMAGE_RUIN2: return 1;
    case FIELD_BACKIMAGE_GLOWRUIN1:
    case FIELD_BACKIMAGE_GLOWRUIN2: return 2;
    case FIELD_BACKIMAGE_NIGHTRUIN1:
    case FIELD_BACKIMAGE_NIGHTRUIN2: return 3;
    case FIELD_BACKIMAGE_DAY: return 4;
    case FIELD_BACKIMAGE_GLOWDAY: return 5;
    case FIELD_BACKIMAGE_NIGHT: return 6;
    case FIELD_BACKIMAGE_RAIN: return 7;
    case FIELD_BACKIMAGE_DESERT: return 8;
    case FIELD_BACKIMAGE_GLOWDESERT:
    case FIELD_BACKIMAGE_SODSUN: return 9;
    case FIELD_BACKIMAGE_NIGHTDESERT: return 10;
    case FIELD_BACKIMAGE_DAYFALL: return 11;
    case FIELD_BACKIMAGE_GLOWFALL: return 12;
    case FIELD_BACKIMAGE_NIGHTFALL: return 13;
    case FIELD_BACKIMAGE_DAYIRON: return 14;
    case FIELD_BACKIMAGE_GLOWIRON: return 15;
    case FIELD_BACKIMAGE_NIGHTIRON1:
    case FIELD_BACKIMAGE_NIGHTIRON2: return 16;
    case FIELD_BACKIMAGE_AURORA: return 17;
    case FIELD_BACKIMAGE_SODSKY: return 18;
    case FIELD_BACKIMAGE_SODMOON: return 19;
    case FIELD_BACKIMAGE_SODNONE: return 20;
    case FIELD_BACKIMAGE_IRONBOSS: return 21;
    case 0x80: return 22; // Opening sky.
    case FIELD_BACKIMAGE_DAYSNOW: return 23;
    case FIELD_BACKIMAGE_GLOWSNOW: return 24;
    case FIELD_BACKIMAGE_NIGHTSNOW: return 25;
    case FIELD_BACKIMAGE_DAYGREDDY: return 26;
    case FIELD_BACKIMAGE_GLOWGREDDY: return 27;
    case FIELD_BACKIMAGE_NIGHTGREDDY: return 28;
    case FIELD_BACKIMAGE_DAYLOST: return 29;
    case FIELD_BACKIMAGE_GLOWLOST: return 30;
    case FIELD_BACKIMAGE_NIGHTLOST: return 31;
    case FIELD_BACKIMAGE_DAYTEMPLE: return 32;
    case FIELD_BACKIMAGE_GLOWTEMPLE: return 33;
    case FIELD_BACKIMAGE_NIGHTTEMPLE: return 34;
    default: return -1;
    }
}
}

bool HoSky::ApplyOutdoorLighting(float gameMinutes)
{
	const int fieldIndex = lpCurPlayer ? lpCurPlayer->OnStageField : -1;
	const auto* field = fieldIndex >= 0 && fieldIndex < 2 ? StageField[fieldIndex] : nullptr;
	if(TestModeFlag || DrawIndex < 0 ||
		static_cast<unsigned>(DrawIndex) >= SkyDrawInfoList.size() || !field ||
		field->State == FIELD_STATE_DUNGEON || field->State == FIELD_STATE_ROOM ||
		field->State == FIELD_STATE_ACTION)
	{
		outdoorLighting_.Reset();
		return false; // Authored interiors and debug skies keep their overrides.
	}
	const bool weatherDome = CodeID == FIELD_BACKIMAGE_RAIN && (WeatherMode == 1 || WeatherMode == 2);
	const int lightingCode = Priston::Presentation::OutdoorLightingCode(
		CodeID, weatherDome, field->BackImageCode, gameMinutes);
	const int lightingIndex = weatherDome ? SkyDrawIndexForCode(lightingCode) : DrawIndex;
	if(lightingCode < 0 || lightingIndex < 0 || static_cast<unsigned>(lightingIndex) >= SkyDrawInfoList.size())
	{
		outdoorLighting_.Reset();
		return false;
	}
	const auto& sky = SkyDrawInfoList[lightingIndex];
	const Priston::Presentation::SkyLightSample requested{
		static_cast<float>(sky.LightDark), {static_cast<float>(sky.LightColorR),
		static_cast<float>(sky.LightColorG), static_cast<float>(sky.LightColorB)}};
	const auto sample = outdoorLighting_.Sample(requested, lightingCode, gameMinutes);
	const auto& target = outdoorLighting_.Target();
	DarkLevel = static_cast<int>(std::lround(sample.darkness));
	DarkLight = static_cast<int>(std::lround(target.darkness));
	BackColor_R = static_cast<int>(std::lround(sample.color[0]));
	BackColor_G = static_cast<int>(std::lround(sample.color[1]));
	BackColor_B = static_cast<int>(std::lround(sample.color[2]));
	BackColor_mR = static_cast<int>(std::lround(target.color[0]));
	BackColor_mG = static_cast<int>(std::lround(target.color[1]));
	BackColor_mB = static_cast<int>(std::lround(target.color[2]));
	return true;
}

bool UpdateSkyLighting(float gameMinutes)
{
	return SkyBackGround.ApplyOutdoorLighting(gameMinutes);
}

int MainSky()
{
  	SkyBackGround.Main();
	

	int OnStageField;
	if ( !lpCurPlayer ) 
		OnStageField=0;
	else 
		OnStageField = lpCurPlayer->OnStageField;

	//던전일 경우 필드 배경 칼라 값을 바로 바꾼다.
	if ( StageField[OnStageField] &&
	   ( StageField[OnStageField]->State==FIELD_STATE_DUNGEON ||
 		 StageField[OnStageField]->State==FIELD_STATE_ROOM))
	{

		int codeID = StageField[OnStageField]->FieldCode+USER_SKY_ADD_CODE;
		if(SkyBackGround.GetCodeID() != codeID)
		{
			Priston::Render::projectedGeometry.m_FogMode = 0;
			SkyBackGround.SetCodeID(codeID);
			
			
			DarkLevel_Fix = 0;
			BackColor_R = 0;
			BackColor_G = 0;
			BackColor_B = 0;

			BackColor_mR = 0;
			BackColor_mG = 0;
			BackColor_mB = 0;
				
			DarkLevel = 110;
			DarkLight = 110;
			
			switch( StageField[OnStageField]->FieldCode ) {
			case 24: //버섯 동굴
  				BackColor_R = 0;
				BackColor_G = 10;
				BackColor_B = 40;

 		 		BackColor_mR = 0;
				BackColor_mG = 10;
				BackColor_mB = 40;
				
				DarkLevel = 60;
				DarkLight = 60;
				break;

			case 25: //벌집 동굴
				
  	  			BackColor_R = 10;
				BackColor_G = 0;
				BackColor_B = -20;

				BackColor_mR = 10;
				BackColor_mG = 0;
				BackColor_mB = -20; 
				
				DarkLevel = 60;
				DarkLight = 60;

				break;

			case 26: //어둠의 성전
				
 				BackColor_R = 0;
				BackColor_G = 10;
				BackColor_B = 40;

				BackColor_mR = 0;
				BackColor_mG = 10;
				BackColor_mB = 40; 

				DarkLevel = 40;
				DarkLight = 40;

				break;

			case 22: //신전1
			case 23: //신전2
				BackColor_R = 0;
				BackColor_G = 0;
				BackColor_B = 0;

				BackColor_mR = 0;
				BackColor_mG = 0;
				BackColor_mB = 0;
				
 				DarkLevel = 40;
				DarkLight = 40;
				break;
			case 40: // pluto 추가 던전
			case 41:
				BackColor_R = 0;
				BackColor_G = 10;
				BackColor_B = 40;

				BackColor_mR = 0;
				BackColor_mG = 10;
				BackColor_mB = 40; 

				DarkLevel = 40;
				DarkLight = 40;

				break;
			}
		}
	}
	return TRUE;
}

bool PhysicalSkyShown()
{
	const int index = SkyBackGround.GetDrawIndex();
	return index >= 0 && SkyBackGround.PhysicalSky(static_cast<unsigned int>(index)) &&
		Priston::Render::CurrentGraphicsSettings().physicalSky;
}

float PhysicalSkyCloudCover()
{
	const int index = SkyBackGround.GetDrawIndex();
	const float cover = index >= 0 ? SkyBackGround.CloudCover(static_cast<unsigned int>(index)) : -1.0f;
	return cover >= 0.0f ? cover : Priston::Render::kFairWeatherCloudCover;
}

int DestroySky()
{
	SkyBackGround.Destroy();
	return TRUE;
}

int ChangeSky(int codeID)
{
    if(SkyBackGround.TestModeFlag) return TRUE;
    if((codeID == FIELD_BACKIMAGE_NIGHTIRON1 || codeID == FIELD_BACKIMAGE_NIGHTIRON2) &&
        dwGameHour >= 1 && dwGameHour < 3)
        codeID = FIELD_BACKIMAGE_AURORA;
    if(SkyBackGround.GetCodeID() == codeID) return TRUE;
    if(codeID == FIELD_BACKIMAGE_RAIN)
    {
        const int fieldIndex = lpCurPlayer ? lpCurPlayer->OnStageField : 0;
        const auto* field = fieldIndex >= 0 && fieldIndex < 2 ? StageField[fieldIndex] : nullptr;
        if(field && (field->State == FIELD_STATE_DUNGEON || field->State == FIELD_STATE_ROOM))
            return TRUE;
        // A physical sky shows the weather with its own clouds.
        if(field && Priston::Render::CurrentGraphicsSettings().physicalSky)
        {
            const int period = Priston::Game::World::SkyPeriod(GetInterpolatedGameTimeOfDayMinutes());
            const int fieldSky = SkyDrawIndexForCode(field->BackImageCode[period]);
            if(fieldSky >= 0 && SkyBackGround.PhysicalSky(static_cast<unsigned int>(fieldSky)))
                return TRUE;
        }
    }
    const int index = SkyDrawIndexForCode(codeID);
    if(index >= 0) SkyBackGround.SetDrawIndex(static_cast<unsigned>(index), codeID);
    return TRUE;
}

int SetNextSky() 
{
    unsigned int drawIndex = SkyBackGround.SetNextDrawIndex();
	return TRUE;
}
