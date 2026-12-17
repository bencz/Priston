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
#include "presentation/ui/drawing/drawsub.h"
#include "app/sinLinkHeader.h"

extern int WinSizeX;
extern int WinSizeY;

int	dsDrawOffsetArray = 0;
int	dsDrawOffset_X = 0;
int	dsDrawOffset_Y = 0;

int dsGetDrawOffset( int *sx , int *sy );

int dsTextLineOut( HDC hdc , int x, int y, LPCTSTR lpszString , int nCount )
{
	if ( dsDrawOffset_X || dsDrawOffset_Y )
	{
		if ( dsDrawOffsetArray&dsARRAY_RIGHT )
			x += dsDrawOffset_X;

		if ( dsDrawOffsetArray&dsARRAY_BOTTOM )
			y += dsDrawOffset_Y;
	}

	return TextOut( hdc , x, y, lpszString , nCount );
}

int dsTextLineOut( UiTextLabel &label , int x, int y, LPCTSTR lpszString , int nCount )
{
	dsGetDrawOffset( &x , &y );
	label.Text( x, y, lpszString, nCount );
	return TRUE;
}

int dsGetDrawOffset( int *sx , int *sy )
{
	if ( dsDrawOffset_X==0 && dsDrawOffset_Y==0 ) 
		return TRUE;

	if ( dsDrawOffsetArray&dsARRAY_RIGHT )
		*sx += dsDrawOffset_X;

	if ( dsDrawOffsetArray&dsARRAY_BOTTOM )
		*sy += dsDrawOffset_Y;

	return TRUE;
}

static POINT BackCursorPos;

//Menu cursor Simulation
int dsMenuCursorPos( POINT *lpCursorPos , int Mode )
{
	int x,y;

	if ( Mode ) {
		BackCursorPos.x = lpCursorPos->x;
		BackCursorPos.y = lpCursorPos->y;

		x = WinSizeX-800;
		y = WinSizeY-600;

		if ( x>0 ) {
			if ( lpCursorPos->x>=600 && lpCursorPos->y<=y+420 && ( !sSinWarpGate.ShowFlag || Mode!=1 ) ) {
				//수정---------------------------------------------------------
				if(MouseItem.Flag){
					lpCursorPos->x = 0;
					return TRUE;
				}
				//-------------------------------------------------------------
				//동료퀘스트창 보정( 워프게이트메뉴 제외 )
				lpCursorPos->x -= x;
				lpCursorPos->y -= y;
				if ( lpCursorPos->x<600) lpCursorPos->x = 0;
			}
			else {
				if ( lpCursorPos->y>400) {
					lpCursorPos->y -= y;
					if ( lpCursorPos->y<420 )lpCursorPos->y = 0;
				}
			}

		}
	}
	else {
		lpCursorPos->x = BackCursorPos.x;
		lpCursorPos->y = BackCursorPos.y;
	}

	return TRUE;
}

//Draw a colored box
int dsDrawColorBoxFloat( DWORD Color ,float x, float y, float sizeX, float sizeY )
{
	Priston::Render::ScreenVertex tlVertex[16];
	int cnt;
//	int size;

	for(cnt=0;cnt<4;cnt++) 
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color = Color;
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}

	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 0;
	tlVertex[0].tv = 0;

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+sizeY);
	tlVertex[1].tu = 0;
	tlVertex[1].tv = 1;

	tlVertex[2].sx = (x+sizeX);
	tlVertex[2].sy = y;
	tlVertex[2].tu = 1;
	tlVertex[2].tv = 0;

	tlVertex[3].sx = (x+sizeX);
	tlVertex[3].sy = (y+sizeY);
	tlVertex[3].tu = 1;
	tlVertex[3].tv = 1;

	renderDevice.SetTexture(0, 0);
	
	renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4);

	return TRUE;
}

int dsDrawColorBox( DWORD Color ,int x, int y, int sizeX, int sizeY )
{

	dsGetDrawOffset( &x , &y );

	return dsDrawColorBoxFloat( Color , (float)x, (float)y, (float)sizeX , (float)sizeY );
}

//Pictures output
int dsDrawTexImageTiled( int Mat , int x, int y, int w, int h , int repeatU , int repeatV , DWORD Transp )
{
	dsGetDrawOffset( &x , &y );
	return dsDrawTexImageFloatTiled( Mat, (float)x, (float)y, (float)w, (float)h, Transp, 0, (float)repeatU, (float)repeatV );
}

void TexBoxQuads( const int ( &materials )[ 9 ] , int x, int y, int tilesX, int tilesY , std::vector<TexBoxQuad> &quads )
{
	constexpr int tile = 16;
	quads.clear();
	if ( tilesX < 2 || tilesY < 2 )
	{
		for ( int i = 0; i < tilesX; i++ )
			for ( int j = 0; j < tilesY; j++ )
			{
				const int px = x + i * tile, py = y + j * tile;
				const bool left = i == 0, right = i + 1 == tilesX, top = j == 0, bottom = j + 1 == tilesY;
				const bool parts[ 9 ] = { left && top, top && !left && !right, top && right, left && !top && !bottom,
					!left && !top && !right && !bottom, right && !top && !bottom, left && bottom, bottom && !left && !right,
					bottom && right };
				for ( int part = 0; part < 9; part++ )
					if ( parts[ part ] )
						quads.push_back( { materials[ part ], px, py, tile, tile, 1, 1 } );
			}
		return;
	}
	const int innerX = tilesX - 2, innerY = tilesY - 2;
	const int right = x + ( tilesX - 1 ) * tile, bottom = y + ( tilesY - 1 ) * tile;
	quads.push_back( { materials[ 0 ], x, y, tile, tile, 1, 1 } );
	if ( innerX ) quads.push_back( { materials[ 1 ], x + tile, y, innerX * tile, tile, innerX, 1 } );
	quads.push_back( { materials[ 2 ], right, y, tile, tile, 1, 1 } );
	if ( innerY )
	{
		quads.push_back( { materials[ 3 ], x, y + tile, tile, innerY * tile, 1, innerY } );
		if ( innerX ) quads.push_back( { materials[ 4 ], x + tile, y + tile, innerX * tile, innerY * tile, innerX, innerY } );
		quads.push_back( { materials[ 5 ], right, y + tile, tile, innerY * tile, 1, innerY } );
	}
	quads.push_back( { materials[ 6 ], x, bottom, tile, tile, 1, 1 } );
	if ( innerX ) quads.push_back( { materials[ 7 ], x + tile, bottom, innerX * tile, tile, innerX, 1 } );
	quads.push_back( { materials[ 8 ], right, bottom, tile, tile, 1, 1 } );
}

void dsDrawTexBox( const int ( &materials )[ 9 ] , int x, int y, int tilesX, int tilesY , DWORD Transp )
{
	static std::vector<TexBoxQuad> quads;
	TexBoxQuads( materials, x, y, tilesX, tilesY, quads );
	for ( const TexBoxQuad &quad : quads )
		dsDrawTexImageTiled( quad.material, quad.x, quad.y, quad.w, quad.h, quad.repeatU, quad.repeatV, Transp );
}

int dsDrawTexImage( int Mat , int x, int y, int w, int h , DWORD Transp , int specular)
{
	dsGetDrawOffset( &x , &y );

	return dsDrawTexImageFloat (Mat , (float)x,(float)y,(float)w,(float)h, Transp , specular );
}

//Pictures output
int dsDrawTexImage( int Mat, int x, int y, int w, int h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp)
{
	return dsDrawTexImageFloat( Mat, (float)x, (float)y, (float)w, (float)h, surW, surH, tLeft, tTop, tRight, tBottom, Transp);
}

int dsDrawTexImageFloat( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp)
{
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= RGBA_MAKE( 255,255,255,Transp );
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}
	
	
	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 1*(tLeft/surW);
	tlVertex[0].tv = 1*(tTop/surH);

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+h);
	tlVertex[1].tu = 1*(tLeft/surW);
	

	// Source right/bottom coordinates are exclusive pixel edges. Adding one
	// samples the next texel (or wraps past a complete tile), exposing seams.
	tlVertex[1].tv = tBottom / surH;

	tlVertex[2].sx = (x+w);
	tlVertex[2].sy = y;

	tlVertex[2].tu = tRight / surW;
	tlVertex[2].tv = 1*(tTop/surH);

	tlVertex[3].sx = (x+w);
	tlVertex[3].sy = (y+h);
	tlVertex[3].tu = tRight / surW;
	tlVertex[3].tv = tBottom / surH;
	
	//뒤집힌면 그리기
	//renderDevice.SetCullMode(Priston::Render::CullMode::None);
	if (renderDevice.IsDevice() != NULL)
	{
		
		// Turn on Z-buffering

		renderDevice.SetDepthTestEnabled(TRUE);
		renderDevice.SetDepthWriteEnabled(TRUE);
		


		// null out the texture handle

		// turn on dithering

		renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Clamp);

		// Priston::Render::UiSamplingMode::Linear
 
		renderDevice.SetSpecularEnabled(TRUE);


		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		
		Priston::Render::projectedGeometry.AlphaTestDepth = 60;
		

		renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
		renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);

		//renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		//renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
		

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0] != NULL)
			{
				if (FAILED(renderDevice.SetTexture(0, smMaterial[Mat].smTexture[0])))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}
				
				if (FAILED(renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4)))
				{
					OutputDebugString("SubmitVertices Error");
					return FALSE;
				}
			}
		}
		
		renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
		renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);
	}	
	

	return TRUE;
}

//Pictures output
int dsDrawTexImageFloat( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular )
{
	return dsDrawTexImageFloatTiled( Mat, x, y, w, h, dwColor, specular, 1.0f, 1.0f );
}

int dsDrawTexImageFloatTiled( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular ,
	float repeatU , float repeatV )
{
	int clipLeft;
	int clipTop;
	int clipRight;
	int clipBottom;
	DWORD dwClr;
	
	clipLeft = 0;
	clipTop = 0;
	clipRight = WinSizeX;
	clipBottom = WinSizeY;
	
	//Clipping 영역을 완전히 벗어나면...
	if ((x >= clipRight) || (y >= clipBottom) || ((x + w) <= clipLeft) || ((y+h) <= clipTop))
		return FALSE;
	
	//원래 사각 영역의 크기는 0, 0, 127, 127 이지만 이렇게 찍을 경우. 한 픽셀이 빠져서 0, 0, 128, 128로 보정한다.
	float x1 = x;
	float y1 = y;
	float x2 = (x+w);
	float y2 = (y+h);
	
	//x1, y1, x2, y2 는 클립된 사각영역이다..
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	if ( dwColor<256 )
		dwClr = RGBA_MAKE( 255,255,255,dwColor );
	else
		dwClr = dwColor;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1.f;
		tlVertex[cnt].color	= dwClr;
		tlVertex[cnt].specular  =  RGBA_MAKE( specular,specular,specular,0 );
		tlVertex[cnt].sz = 0;
	}
	
	tlVertex[0].sx = x1;
	tlVertex[0].sy = y1;
	tlVertex[0].tu = 0.0f;
	tlVertex[0].tv = 0.0f;
	
	tlVertex[1].sx = x1;
	tlVertex[1].sy = y2;
	tlVertex[1].tu = 0.0f;
	tlVertex[1].tv = repeatV;
	
	tlVertex[2].sx = x2;
	tlVertex[2].sy = y1;
	tlVertex[2].tu = repeatU;
	tlVertex[2].tv = 0.0f;
	
	tlVertex[3].sx = x2;
	tlVertex[3].sy = y2;
	tlVertex[3].tu = repeatU;
	tlVertex[3].tv = repeatV;
	
	//뒤집힌면 그리기
	//renderDevice.SetCullMode(Priston::Render::CullMode::None);
	if (renderDevice.IsDevice() != NULL)
	{
		// Turn on Z-buffering
		renderDevice.SetCullMode(Priston::Render::CullMode::None);
		renderDevice.SetDepthTestEnabled(TRUE);
		renderDevice.SetDepthWriteEnabled(TRUE);
		//renderDevice.SetDepthTestEnabled(true);//TRUE );


		// null out the texture handle

		// turn on dithering

		renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Wrap);

		// Priston::Render::UiSamplingMode::Linear
 
		renderDevice.SetSpecularEnabled(TRUE);


		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);

		Priston::Render::projectedGeometry.AlphaTestDepth = 60;

		renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
		renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);


		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0] != NULL)
			{
				if (FAILED(renderDevice.SetTexture(0, smMaterial[Mat].smTexture[0])))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}
				
				if (FAILED(renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4)))
				{
					OutputDebugString("SubmitVertices Error");
					return FALSE;
				}
			}
		}

		renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
		renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);
		//renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Wrap);
	}	
	//renderDevice.SetCullMode(Priston::Render::CullMode::Back);

	return TRUE;
}

int dsDrawTexImageFloatColor( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, DWORD dwColor )
{
	Priston::Render::ScreenVertex tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= dwColor;
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}
	
	
	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 1*(tLeft/surW);
	tlVertex[0].tv = 1*(tTop/surH);

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+h);
	tlVertex[1].tu = 1*(tLeft/surW);
	

	tlVertex[1].tv = 1*((tBottom+1)/surH);

	tlVertex[2].sx = (x+w);
	tlVertex[2].sy = y;

	tlVertex[2].tu = 1*((tRight+1)/surW);
	tlVertex[2].tv = 1*(tTop/surH);

	tlVertex[3].sx = (x+w);
	tlVertex[3].sy = (y+h);
	tlVertex[3].tu = 1*((tRight+1)/surW);
	tlVertex[3].tv = 1*((tBottom+1)/surH);
	
	//뒤집힌면 그리기
	//renderDevice.SetCullMode(Priston::Render::CullMode::None);
	if (renderDevice.IsDevice() != NULL)
	{
		
		// Turn on Z-buffering

		renderDevice.SetDepthTestEnabled(TRUE);
		renderDevice.SetDepthWriteEnabled(TRUE);
		


		// null out the texture handle

		// turn on dithering

		renderDevice.SetDefaultTextureAddress(Priston::Render::UiAddressMode::Wrap);

		// Priston::Render::UiSamplingMode::Linear
 
		renderDevice.SetSpecularEnabled(TRUE);


		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		
		Priston::Render::projectedGeometry.AlphaTestDepth = 60;
		

		renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
		renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);

		//renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		//renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
		

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0] != NULL)
			{
				if (FAILED(renderDevice.SetTexture(0, smMaterial[Mat].smTexture[0])))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}

				if (FAILED(renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, tlVertex, 4)))
				{
					OutputDebugString("SubmitVertices Error");
					return FALSE;
				}
			}
		}
		
		renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
		renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);
	}	
	
	return TRUE;
}
