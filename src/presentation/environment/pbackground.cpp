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
#include "presentation/environment/pbackground.h"
#include "game/world/field.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderMath.h"

extern int ViewPointLen ;
extern DWORD smBackColor;

#define DISP_BG_COUNT_MIN	-500

static int BGFace[2][3] = {
	{ 0 ,  1 , 2 },
	{ 1 ,  3 , 2 }
};

smBACKGROUND::smBACKGROUND()
{
	lpMaterialGroup = 0;
}


int smBACKGROUND::Init( int BgNum )
{
	int TexCount;

	lpMaterialGroup = new Priston::Render::EffectMaterialGroup(8);

	BackGroundNum = BgNum;



	switch( BgNum ) {
	case FIELD_BACKIMAGE_RAIN:
		//ºñ¿À´Â ÇÏ´Ã
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\RainSky.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_NIGHT:
		//¹ãÇÏ´Ã
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\nsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		/*
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\nsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		*/
		TexCount = 0;
		break;

	case FIELD_BACKIMAGE_DAY:
		//¸¹ÀºÇÏ´Ã
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\fsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		/*
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		*/
		TexCount = 0;
		break;

	case FIELD_BACKIMAGE_GLOWDAY:
		//¸¹ÀºÇÏ´Ã ( Àú³á )
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\fgsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fgsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_DESERT:
		//»ç¸·
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\dsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\dsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_GLOWDESERT:
		//»ç¸· ( Àú³á )
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\dgsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\dgsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;
	case FIELD_BACKIMAGE_NIGHTDESERT:
		//»ç¸· ( ¹ã )
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\dnsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		/*
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\dnsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		*/
		TexCount = 0;
		break;

	case FIELD_BACKIMAGE_RUIN1:
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\RuinSky2.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_RUIN2:
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\RuinSky.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_NIGHTRUIN1:
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\RuinSky2-n.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_NIGHTRUIN2:
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\RuinNsky.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->smMaterial[ BGMatNum ].SelfIllum = 1.0f;
		TexCount = 0;
		break;

	/////////////////////////// ¸ð¶óÀÌ¾ð Ãß°¡ ///////////////////////////////

	case FIELD_BACKIMAGE_NIGHTFALL:
		//¹ãÇÏ´Ã
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\forever-Nsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		TexCount = 0;
		break;

	case FIELD_BACKIMAGE_DAYFALL:
		//¸¹ÀºÇÏ´Ã
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\forever-Fsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\forever-Fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	case FIELD_BACKIMAGE_GLOWFALL:
		//¸¹ÀºÇÏ´Ã ( Àú³á )
		BGMatNum = lpMaterialGroup->CreateTextureMaterial( "sky\\forever-Gsky00.bmp" , 0 , FALSE , FALSE , FALSE , SMMAT_BLEND_ALPHA );
		lpMaterialGroup->AddTexture( BGMatNum , "sky\\forever-Fsky00.tga" );
		lpMaterialGroup->smMaterial[ BGMatNum ].TextureFormState[1]=smTEXSTATE_FS_SCROLL;
		lpMaterialGroup->smMaterial[ BGMatNum ].MapOpacity = 0;
		TexCount = 1;
		break;

	}


	using namespace Priston::Render;
	WorldVertex grid[16 * 5] = {};
	int y = -1000 * fONE;
	int v = -1;
	int viewDist = 0;
	const int stepH = static_cast<int>(static_cast<float>(ViewPointLen) / 6) * fONE;
	for (int ring = 0; ring < 5; ++ring)
	{
		for (int sector = 0; sector < 16; ++sector)
		{
			auto &vertex = grid[ring * 16 + sector];
			const int dx = GetSin[sector * (ANGLE_360 / 16)] >> FLOATDS;
			const int dz = GetCos[sector * (ANGLE_360 / 16)] >> FLOATDS;
			vertex.x = static_cast<float>(dx * viewDist) / fONE;
			vertex.y = static_cast<float>(y) / fONE;
			vertex.z = static_cast<float>(dz * viewDist) / fONE;
			vertex.light[0] = vertex.light[1] = vertex.light[2] = 208;
			vertex.light[3] = 255;
			vertex.uv[0][0] = static_cast<float>(sector * (256 / 4)) / 256;
			vertex.uv[0][1] = static_cast<float>(v) / 256;
		}
		y += stepH;
		if (ring == 0)
		{
			v = -1;
			y = -400 * fONE;
			viewDist = ViewPointLen;
		}
		else
		{
			if (ring >= 3)
				viewDist = ViewPointLen - 4 * fONE;
			v -= 256 / 3;
		}
	}

	// UVs belong to face corners: the wrap seam and repeated tile borders use
	// different coordinates for the same position. Keep both texture stages.
	std::vector<WorldVertex> vertices;
	std::vector<unsigned> indices;
	vertices.reserve(4 * 16 * 6);
	indices.reserve(4 * 16 * 6);
	for (int ring = 0; ring < 4; ++ring)
		for (int sector = 0; sector < 16; ++sector)
			for (const auto &face : BGFace)
				for (int corner : face)
				{
					const int right = corner & 1;
					const int upper = (corner >> 1) & 1;
					const int column = (sector + right) & 15;
					auto vertex = grid[(ring + upper) * 16 + column];
					int u = column * (256 / 4);
					if (sector == 15 && u == 0)
						u = 256 * 4;
					if ((u & 0xff) == 0)
						u += right ? -1 : 1;
					vertex.uv[0][0] = static_cast<float>(u) / 256;
					if (TexCount)
					{
						vertex.uv[1][0] = vertex.uv[0][0];
						vertex.uv[1][1] = vertex.uv[0][1];
					}
					indices.push_back(static_cast<unsigned>(vertices.size()));
					vertices.push_back(vertex);
				}
	std::vector<MeshBatch> batches(1);
	FillMeshBatchMaterial(&batches[0], lpMaterialGroup, BGMatNum);
	batches[0].hasSecondaryUv = TexCount != 0;
	batches[0].indexCount = static_cast<unsigned>(indices.size());
	auto mesh = std::make_shared<ActorFrameMesh>();
	mesh->SetData(vertices, indices, batches);
	Mesh = std::move(mesh);

	//smInitColorZClip( (int)(37.0f*0.90f),(int)(41.0f*0.90f),(int)(52.0f*0.90f) );
	smInitColorZClip( 0,0,0 );

	Color_A = 0;
	Color_R = 0;
	Color_G = 0;
	Color_B = 0;

	FadeShowCount = DISP_BG_COUNT_MIN-10;

	return TRUE;

}

int smBACKGROUND::Close()
{
	Mesh.reset();
	if ( lpMaterialGroup ) { delete lpMaterialGroup; lpMaterialGroup=0; }
	return TRUE;
}

int smBACKGROUND::Main()
{
	if ( FadeShowCount<0 ) {
		FadeShowCount++;
		Color_A = (FadeShowCount>>1);
	}

	return TRUE;
}

int smBACKGROUND::Draw( int x, int y, int z, int ax, int ay, int az )
{

	POINT3D camera;
	POINT3D	angle;
	int	r,g,b,a,d;

	if ( !Mesh || FadeShowCount<DISP_BG_COUNT_MIN ) return FALSE;

	if ( y>911*fONE ) y=911*fONE;

	const POINT3D position{0, 50 * fONE, 0};

	camera.x = 0;
	camera.y = y/8;
	camera.z = 0;

	angle.x = ax;
	angle.y = ay;
	angle.z = az;


	a = Priston::Render::projectedGeometry.Color_A;
	r = Priston::Render::projectedGeometry.Color_R;
	g = Priston::Render::projectedGeometry.Color_G;
	b = Priston::Render::projectedGeometry.Color_B;

	Priston::Render::projectedGeometry.Color_A = Color_A;
	Priston::Render::projectedGeometry.Color_R = Color_R;
	Priston::Render::projectedGeometry.Color_G = Color_G;
	Priston::Render::projectedGeometry.Color_B = Color_B;

	d = Priston::Render::projectedGeometry.AlphaTestDepth;
	Priston::Render::projectedGeometry.AlphaTestDepth = 0;

	renderDevice.DrawMesh(*Mesh, Priston::Render::BuildModelTransform(position, POINT3D{}),
		position, camera, angle, true);

	Priston::Render::projectedGeometry.AlphaTestDepth = d;

	Priston::Render::projectedGeometry.Color_A = a;
	Priston::Render::projectedGeometry.Color_R = r;
	Priston::Render::projectedGeometry.Color_G = g;
	Priston::Render::projectedGeometry.Color_B = b;

	return TRUE;

}
