#include "core/text/BoundedText.h"
#include <cstdio>
#include <cstdlib>
#include <climits>
#include "render/scene/ProjectedGeometry.h"
#include "render/bridge/GameRenderDevice.h"
#include "core/GameMath.h"
#include "core/AngleTables.h"
#include "render/scene/RenderMath.h"
#include "render/profiling/FrameMetrics.h"
#include "render/shared/PointLightFalloff.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>

using Priston::Render::ProjectedGeometry;

#define SM_DIST_NEARZ				16
#define SMFLOAT_DIST_NEARZ			(SM_DIST_NEARZ<<FLOATNS)
//#define SM_DIST_FARZ				64*26
#define SM_DIST_FARZ				64*25
#define SMFLOAT_DIST_FARZ			(SM_DIST_FARZ<<FLOATNS)

#define SM_DIST_TEXCLIP				64*8
#define SMFLOAT_DIST_TEXCLIP		(SM_DIST_TEXCLIP<<FLOATNS)
/*
#define SMSHIFT_PERSPECTIVE_WIDTH	1
//#define SMMULT_PERSPECTIVE_HEIGHT	(int)( ((float)2.7) * fONE )

#define SMMULT_PERSPECTIVE_HEIGHT	(int)( ((float)3.36) * fONE )
*/

#define smCLIP_DETAIL			(fONE*8)
#define smCLIP_DETAIL_SHIFT		(FLOATNS+3)


#define FLOATS_EM				(FLOATNS+3)


//######################################################################################
//작 성 자 : 오 영 석
//static POINT3D	pLight = { -fONE, 1, fONE/2 };
static POINT3D	pAuthoredLight = { fONE/4 , fONE/2, -fONE };
static POINT3D	pLight = pAuthoredLight;

//######################################################################################


//######################################################################################
//작 성 자 : 오 영 석
//
#define MAX_ITEM2PASS_TEX										10
static  Priston::Render::TextureReference			*s_Item2PassTexHandleBuff[ MAX_ITEM2PASS_TEX ];
static const char					*s_Item2PassTexName[ MAX_ITEM2PASS_TEX ] = 
{
	"mixS_01.bmp", "mixS_02.bmp", "mixS_03.bmp", "mixS_04.bmp", "mixS_05.bmp",
	"mixM_01.bmp", "mixM_02.bmp", "mixM_03.bmp", "mixM_04.bmp", "mixM_05.bmp",
};

//
int CreateItem2PassTexture(void)
{
	char szImagePath[64] = {0,};
	for( int i=0; i < MAX_ITEM2PASS_TEX; i++ )
	{
		std::snprintf( szImagePath, Priston::Text::Capacity(szImagePath), "Image\\sinImage\\Items\\DropItem\\%s", s_Item2PassTexName[i] );
        s_Item2PassTexHandleBuff[i] = smTexture.Add( szImagePath );
		if( s_Item2PassTexHandleBuff[i] == NULL )
            return FALSE;
	}

	return TRUE;
}

//
static  int						 s_Item2PassTexFormState;
static  Priston::Render::TextureReference			*s_lpItem2PassTexHandle;

const Priston::Render::TextureReference* GetItemOverlayTexture(unsigned int* form)
{
	if(form) *form = static_cast<unsigned int>(s_Item2PassTexFormState);
	return s_lpItem2PassTexHandle;
}

void SetItem2PassTexture( int TexHandleNum, int TexFormState )
{
	if( TexHandleNum < 0 || TexHandleNum >= MAX_ITEM2PASS_TEX || s_Item2PassTexHandleBuff[TexHandleNum] == NULL )
	{
		s_lpItem2PassTexHandle = NULL;
		return;
	}

	s_lpItem2PassTexHandle   = s_Item2PassTexHandleBuff[ TexHandleNum ];
	s_Item2PassTexFormState  = TexFormState;
}

// 작 성 자 : 오 영 석	
extern DWORD dwPlayTime;
static void SetBlinkColor( short sColors[4], Priston::Render::MaterialColor BlinkCol, int BlinkStep )
{
	int r = int(BlinkCol.r * 255);
	int g = int(BlinkCol.g * 255);
	int b = int(BlinkCol.b * 255);
 
	int BlinkTime = 1 << BlinkStep;
	int BlinkMsk  = BlinkTime - 1;
	int bTime     = dwPlayTime & BlinkMsk;

	if( (dwPlayTime & BlinkTime) == 0 )
		bTime = BlinkMsk - bTime;

	sColors[SMC_R] = (bTime * r) >> BlinkStep;
	sColors[SMC_G] = (bTime * g) >> BlinkStep;
	sColors[SMC_B] = (bTime * b) >> BlinkStep;
	//if( a < 0 )
    //    sColors[SMC_A] = (bTime * a) >> BlinkStep;
	//else if( a > 0 )
	//	sColors[SMC_A] = -a;
	//else
		sColors[SMC_A] = 0;
}

//
static int SetBlinkColorVertex( const smRENDVERTEX *rv, const short sColors[4], BYTE Color[4], BYTE Specular[4] )
{
	short BlinkColor[4] = {0,};
	::CopyMemory( BlinkColor, sColors, sizeof(BlinkColor) );

	int z = rv->tz >> FLOATNS;
	if( z > ccDistZMin )
	{
		int lev = ( (z - ccDistZMin) << (13 - ShiftMAPCELL_MULT) ) >> 8;
		if( lev >= 256 )
			return FALSE;

		BlinkColor[SMC_R] -= ((sColors[SMC_R] * lev ) >> 8);
		BlinkColor[SMC_G] -= ((sColors[SMC_G] * lev ) >> 8);
		BlinkColor[SMC_B] -= ((sColors[SMC_B] * lev ) >> 8);
		BlinkColor[SMC_A] -= ((sColors[SMC_A] * lev ) >> 8);
	}

	for( int cnt=0; cnt < 4; cnt++ )
	{
		BlinkColor[cnt] += rv->bCol[cnt];
		if( BlinkColor[cnt] > 255 )
		{
			short spe = rv->bSpe[cnt] + (BlinkColor[cnt] - 256);
			Color[cnt] = 255;
			if( spe > 255 )
				Specular[cnt] = 255;
			else
				Specular[cnt] = (BYTE)spe;
		}
		else
		{
			Color[cnt]    = (BYTE)BlinkColor[cnt];
			Specular[cnt] = rv->bSpe[cnt];
		}
	}

	return TRUE;
}


//작 성 자 : 오 영 석
//
static float s_DxProjection_w;
static float s_DxProjection_h;
static float s_DxProjection_q1;
static float s_DxProjection_q2;
static int   s_CenterX;
static int   s_CenterY;
static int s_ProjectionWidthMultiplier = (1 << RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH) * fONE;

static int PerspectiveWidthMultiplier()
{
	// The old power-of-two side plane is exact for the original 4:3 viewport.
	// The real projection scale must drive the plane on wide displays, otherwise
	// geometry disappears in the extra horizontal area. Portraits intentionally
	// increase SMSHIFT_PERSPECTIVE_WIDTH, so preserve their narrow local frustum.
	if(Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH != RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH)
		return (1 << Priston::Render::projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH) * fONE;
	return s_ProjectionWidthMultiplier;
}

static int PerspectiveWidthBoundary(int x)
{
	return static_cast<int>((static_cast<std::int64_t>(x) *
		PerspectiveWidthMultiplier()) >> FLOATNS);
}

// A light term (colour * power >> FLOATNS), clamped to the int range.
static int ScaledLight(int color, int power)
{
	const std::int64_t value = (static_cast<std::int64_t>(color) * power) >> FLOATNS;
	return static_cast<int>(std::clamp<std::int64_t>(value, INT_MIN, INT_MAX));
}

static int PerspectiveHeightBoundary(std::int64_t y, int multiplier)
{
	return static_cast<int>((y * multiplier) >> FLOATNS);
}

//
int			 g_IsDxProjectZoomIn;

float		 g_fZoomInAdd_x;
float		 g_fZoomInAdd_y;
float		 g_fZoomInDiv_x;
float		 g_fZoomInDiv_y;

//
void SetDxProjection( float radians, int SizeX, int SizeY, float near_z, float far_z )
{
	s_DxProjection_h  = float(1.f / tan(radians/2.f));
	s_DxProjection_w  = s_DxProjection_h / (float(SizeX) / float(SizeY));
    s_ProjectionWidthMultiplier = s_DxProjection_w > 0.0f
        ? std::max(1, static_cast<int>(std::lround(s_DxProjection_w * fONE)))
        : (1 << RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH) * fONE;
	s_DxProjection_q1 = far_z / (far_z - near_z);
	s_DxProjection_q2 = -near_z * s_DxProjection_q1;

	s_CenterX = SizeX >> 1;
	s_CenterY = SizeY >> 1;
	// Keep CPU visibility/projection tests on the same focal length as the
	// backend matrix. Using SizeX here only matched the original 4:3 mode.
	viewdistZ = std::max(1, static_cast<int>(std::lround(s_CenterX * s_DxProjection_w)));

	//
	float fWinSizeOffset_X = float(SizeX) / 800.f;
	float fWinSizeOffset_Y = float(SizeY) / 600.f;

	g_fZoomInAdd_x = (30.f  * fWinSizeOffset_X);
	g_fZoomInAdd_y = (337.f * fWinSizeOffset_Y);
	g_fZoomInDiv_x = (float(SizeX) / (320.f * fWinSizeOffset_X));
	g_fZoomInDiv_y = (float(SizeY) / (240.f * fWinSizeOffset_Y));
}

//
void DxProjectionWork( smRENDVERTEX *lpRendVer )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::Projection));
#endif
	float fx, fy, fz;
	fx = float(lpRendVer->tx) / fONE;
	fy = float(lpRendVer->ty) / fONE;
	fz = float(lpRendVer->tz) / fONE;

	float fx_p, fy_p, fz_p,  fw_p;
    fx_p = s_DxProjection_w * fx;
    fy_p = s_DxProjection_h * fy;
    fz_p = (s_DxProjection_q1 * fz) + s_DxProjection_q2;
    fw_p = fz;

	lpRendVer->xy[0]  = ( 1.0f + (fx_p / fw_p) ) * s_CenterX;
	lpRendVer->xy[1]  = ( 1.0f - (fy_p / fw_p) ) * s_CenterY;
	lpRendVer->zb     = fz_p / fw_p;
	lpRendVer->rhw    =  1   / fw_p;

	if( g_IsDxProjectZoomIn )
	{
		//lpRendVer->xy[0] /= 2.5f;
		//lpRendVer->xy[1] /= 2.5f;
		//lpRendVer->xy[0] += 30;
        //lpRendVer->xy[1] += 337;

		if( lpRendVer->xy[0] < 0 )
			lpRendVer->xy[0] = 0;
		else if( lpRendVer->xy[0] > (s_CenterX << 1) )
			lpRendVer->xy[0] = float(s_CenterX << 1);

		if( lpRendVer->xy[1] < 0 )
			lpRendVer->xy[1] = 0;
		else if( lpRendVer->xy[1] > (s_CenterY << 1) )
			lpRendVer->xy[1] = float(s_CenterY << 1);

		lpRendVer->xy[0] /= g_fZoomInDiv_x;
		lpRendVer->xy[1] /= g_fZoomInDiv_y;
		lpRendVer->xy[0] += g_fZoomInAdd_x;
        lpRendVer->xy[1] += g_fZoomInAdd_y;
	}
	else
	{
		lpRendVer->xy[0] -= (s_CenterX - MidX);
		lpRendVer->xy[1] -= (s_CenterY - MidY);
	}
}

//렌더링 클래스 
ProjectedGeometry Priston::Render::projectedGeometry;





ProjectedGeometry::ProjectedGeometry()
{
	//######################################################################################
	//작 성 자 : 오 영 석
	m_dwRenderType = 0;
	//######################################################################################

	//######################################################################################
	//작 성 자 : 오 영 석
	m_FogIsRend  = FALSE;
	m_FogMode    = FALSE;
	m_fFogStNum  = 400.f;
	m_fFogEndNum = 3000.f;
	m_dwFogColor = 0xC0C0C0C0;
	//######################################################################################

	//######################################################################################
	//작 성 자 : 오 영 석
	nRendObjLight = 0;
	//######################################################################################

	CameraPosiMask = FALSE;
	nRendLight = 0;
	lightStateRevision_ = 1;

	SMSHIFT_PERSPECTIVE_WIDTH = RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH;
	SMMULT_PERSPECTIVE_HEIGHT = RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT;

	ObjectVertexScale = 0;
	DistortionMesh = 0;			//메쉬 왜곡 모드

	//######################################################################################
	//작 성 자 : 오 영 석	
	m_GameFieldView     = 0;
	m_GameFieldViewStep = 0;

	//######################################################################################

}

void ProjectedGeometry::CreateRenderBuff(int fieldViewType)
{
    GeometryPages<smRENDVERTEX> vertices;
    GeometryPages<smRENDFACE> faces;
    vertices.Reserve(fieldViewType ? 40000 : RENDER_VERTEX_MAX);
    faces.Reserve(fieldViewType ? 40000 : RENDER_FACE_MAX);
    vertices_ = std::move(vertices);
    faces_ = std::move(faces);
    m_GameFieldView = fieldViewType;
}

smRENDVERTEX& ProjectedGeometry::VertexAt(std::size_t index)
{
    if(index >= static_cast<std::size_t>(nRendVertex))
        throw std::out_of_range("Projected vertex index");
    return vertices_.At(index);
}

bool ProjectedGeometry::ValidFaceCount(int count) const
{
    return count >= 0 && count <= std::numeric_limits<int>::max() / 3 &&
        count <= std::max(nRendFace, m_GameFieldView ? 40000 : RENDER_FACE_MAX);
}

void ProjectedGeometry::SetGameFieldViewStep(void)
{
	if( m_GameFieldView == 0 )
		return;

	ViewPointLen = (38 + m_GameFieldViewStep) * SizeMAPCELL;
	ccDistZMin   = ViewPointLen - (20 + (m_GameFieldViewStep/4)) * SizeMAPCELL;
}

// 좌표를 2D 영역으로 변환하여 돌려준다  
inline POINT3D ProjectedGeometry::TransformToCamera(int x, int y, int z) const noexcept
{
    // Camera-relative Q8 input and Q11 coefficients. Shift each wide product
    // before summation; shifting the dot product changes negative rounding.
    const auto component = [x, y, z](int a, int b, int c) noexcept
    {
        return static_cast<int>(((std::int64_t(x) * a) >> FLOATS_EM) +
            ((std::int64_t(y) * b) >> FLOATS_EM) +
            ((std::int64_t(z) * c) >> FLOATS_EM));
    };
    return {component(mCamera._11, mCamera._21, mCamera._31),
        component(mCamera._12, mCamera._22, mCamera._32),
        component(mCamera._13, mCamera._23, mCamera._33)};
}

int ProjectedGeometry::GetRect2D ( int x, int y, int z, int width, int height, RECT *Rect ,POINT *Pos )
{
	//int rx,ry,rz;
	int cx,cy,cz;
	int w,h;
	int cnt;
	int kz;
	POINT3D p[3];

		x -= CameraPosiX;
		y -= CameraPosiY;
		z -= CameraPosiZ;

		//추가하면서 카메라 변환 메트릭스를 곱하여 카메라 좌표를 변환하여 저장

		//######################################################################################
		//작 성 자 : 오 영 석		
		const auto cameraPoint = TransformToCamera(x, y, z);
		cx = cameraPoint.x;
		cy = cameraPoint.y;
		cz = cameraPoint.z;
		
		/*
		rx = x * mCamera._11 +
			 y * mCamera._21 +
			 z * mCamera._31 ;

		ry = x * mCamera._12 +
			 y * mCamera._22 +
			 z * mCamera._32 ;

		rz = x * mCamera._13 +
			 y * mCamera._23 +
			 z * mCamera._33 ;

		cx = rx>>FLOATS_EM;
		cy = ry>>FLOATS_EM;
		cz = rz>>FLOATS_EM;
		*/
		//######################################################################################

		w = width>>1;
		h = height>>1;

		p[0].x = cx-w;
		p[1].x = cx+w;
		p[0].y = cy-h;
		p[1].y = cy+h;
		p[0].z = cz;
		p[1].z = cz;

		p[2].x = cx;
		p[2].y = cy;
		p[2].z = cz;
		

		kz = cz;//>>FLOATNS;
		if ( kz<=0 ) return 0;

		// Keep world-space labels and hit rectangles on the same perspective as
		// the 3D scene. viewdistZ follows the window width in the legacy host,
		// which increasingly displaces overlays as the aspect ratio gets wider.
		// SetDxProjection uses the vertical field of view, so its focal length in
		// pixels is the vertical projection scale times half the window height.
		const float projectionScale = (s_CenterY > 0 && s_DxProjection_h > 0.0f)
			? static_cast<float>(s_CenterY) * s_DxProjection_h
			: static_cast<float>(viewdistZ);

		const float projectedDepth = static_cast<float>(kz);
		for(cnt=0;cnt<3;cnt++) {

//			p[cnt].x = MidX + ( (p[cnt].x>>FLOATNS) * viewdistZ )/ kz;			// 2D X
//			p[cnt].y = MidY - ( (p[cnt].y>>FLOATNS) * viewdistZ )/ kz;			// 2D Y
			p[cnt].x = MidX + static_cast<int>(
				static_cast<float>(p[cnt].x) * projectionScale / projectedDepth);	// 2D X
			p[cnt].y = MidY - static_cast<int>(
				static_cast<float>(p[cnt].y) * projectionScale / projectedDepth);	// 2D Y

		}

	Rect->top    = p[1].y;
	Rect->bottom = p[0].y;

	Rect->left   = p[0].x;
	Rect->right  = p[1].x;

	if ( Pos ) {
		Pos->x = p[2].x;
		Pos->y = p[2].y;
	}

	return cz;
}

// 카메라 Z좌표를 구해줌  
int ProjectedGeometry::GetDepthZ ( int x, int y, int z )
{
	int rz;

	x -= CameraPosiX;
	y -= CameraPosiY;
	z -= CameraPosiZ;

	rz = static_cast<int>((static_cast<std::int64_t>(x) * mCamera._13 +
		static_cast<std::int64_t>(y) * mCamera._23 +
		static_cast<std::int64_t>(z) * mCamera._33) >> FLOATS_EM);

	return rz;
}

bool ProjectedGeometry::SphereInView( int x, int y, int z, int radius ) const
{
	const POINT3D centre = TransformToCamera( x - CameraPosiX, y - CameraPosiY, z - CameraPosiZ );
	const double r = radius;
	if ( centre.z + r < SMFLOAT_DIST_NEARZ || centre.z - r > SMFLOAT_DIST_FARZ ) return false;
	// A side plane holds the points with z = k |x|; the sphere is past it when its centre lies farther than r outside.
	const double kx = static_cast<double>( PerspectiveWidthMultiplier() ) / ( 1 << FLOATNS );
	const double ky = static_cast<double>( SMMULT_PERSPECTIVE_HEIGHT ) / ( 1 << FLOATNS );
	if ( centre.z - kx * std::abs( static_cast<double>( centre.x ) ) < -r * std::sqrt( 1.0 + kx * kx ) ) return false;
	return centre.z - ky * std::abs( static_cast<double>( centre.y ) ) >= -r * std::sqrt( 1.0 + ky * ky );
}

// 렌더링할 카메라 위치를 입력 
int ProjectedGeometry::SetCameraPosi ( int x, int y, int z, int angX, int angY, int angZ )
{
	smEMATRIX	rX,rY,rZ,tm1;

	//카메라 위치값 저장
	CameraPosiX = x;
	CameraPosiY = y;
	CameraPosiZ = z;

	CameraAngX = angX;
	CameraAngY = angY;
	CameraAngZ = angZ;

	if ( CameraPosiMask ) return FALSE;

	if ( cameraAnglesValid_ && cameraAngles_[0]==angX && cameraAngles_[1]==angY && cameraAngles_[2]==angZ &&
		memcmp( &cameraMatrix_ , &mCamera , sizeof( mCamera ) )==0 )
		return TRUE;

	//행렬 초기화
	smEIdentityMatrix( rX );
	smEIdentityMatrix( rY );
	smEIdentityMatrix( rZ );

	//회전 이동 메트릭스 설정
	smERotateXMatrix( rX , GetRadian(-angX) );
	smERotateYMatrix( rY , GetRadian(-angY) );
	smERotateZMatrix( rZ , GetRadian(-angZ) );

	//메트릭스 연산
	smEMatrixMult( tm1 , rY , rX );
	smEMatrixMult( (smEMATRIX &)mCamera , tm1 , rZ );
//	smMatrixShift( mCamera , wSHIFT_FLOAT );
	smMatrixShift( mCamera , 4 );
	cameraAngles_[0] = angX;
	cameraAngles_[1] = angY;
	cameraAngles_[2] = angZ;
	cameraMatrix_ = mCamera;
	cameraAnglesValid_ = true;

	//smMatrixMult( tm1 , tm1 , rZ );
	//smMatrixMult( mCamera, mTrans , tm1 );

	return TRUE;
}

// 렌더링할 카메라 위치를 입력 
int ProjectedGeometry::SetCameraPosi ( int x, int y, int z, smEMATRIX *lpeMatrix )
{
	//카메라 위치값 저장
	CameraPosiX = x;
	CameraPosiY = y;
	CameraPosiZ = z;

	if ( CameraPosiMask ) return FALSE;

	memcpy( (smEMATRIX *)&mCamera , lpeMatrix , sizeof( smEMATRIX ) );
	smMatrixShift( mCamera , 4 );

	return TRUE;
}

//작 성 자 : 오 영 석
int	ProjectedGeometry::AddDynamicLight( int type, int x, int y, int z, int r, int g, int b, int a, int Range, int sourceRadius )
{
	//######################################################################################
	//작 성 자 : 오 영 석		
	//######################################################################################

	//int rx,ry,rz;
	int dRange;

	if( type & SMLIGHT_TYPE_OBJ )
	{  
		if( nRendObjLight < REND_LIGHT_MAX )
		{
			smRendObjLight[ nRendObjLight ].type = type;
			smRendObjLight[ nRendObjLight ].x = x;
			smRendObjLight[ nRendObjLight ].y = y;
			smRendObjLight[ nRendObjLight ].z = z;

			smRendObjLight[ nRendObjLight ].r = r;
			smRendObjLight[ nRendObjLight ].g = g;
			smRendObjLight[ nRendObjLight ].b = b;
			smRendObjLight[ nRendObjLight ].a = a;
			smRendObjLight[ nRendObjLight ].sourceRadius = sourceRadius;

			smRendObjLight[ nRendObjLight ].Range = Range;
			dRange = Range>>FLOATNS;
			smRendObjLight[ nRendObjLight ].dRange = dRange*dRange;
			smRendObjLight[ nRendObjLight ].falloffDivisor = (smRendObjLight[ nRendObjLight ].dRange >> FLOATNS);
			if(smRendObjLight[ nRendObjLight ].falloffDivisor == 0) smRendObjLight[ nRendObjLight ].falloffDivisor = 1;

			x -= CameraPosiX;
			y -= CameraPosiY;
			z -= CameraPosiZ;

			//######################################################################################
			//작 성 자 : 오 영 석		
			const auto cameraPoint = TransformToCamera(x, y, z);
			x = cameraPoint.x;
			y = cameraPoint.y;
			z = cameraPoint.z;

			/*
			rx = x * mCamera._11 +
				 y * mCamera._21 +
				 z * mCamera._31 ;

			ry = x * mCamera._12 +
				 y * mCamera._22 +
				 z * mCamera._32 ;

			rz = x * mCamera._13 +
				 y * mCamera._23 +
				 z * mCamera._33 ;

			x = rx>>FLOATS_EM;
			y = ry>>FLOATS_EM;
			z = rz>>FLOATS_EM;
			*/
			//######################################################################################

			smRendObjLight[ nRendObjLight ].rx = x ;
			smRendObjLight[ nRendObjLight ].ry = y ;
			smRendObjLight[ nRendObjLight ].rz = z ;

			nRendObjLight++;
			MarkLightStateDirty();

			return TRUE;
		}
	}
	else
	{
		if( nRendLight < REND_LIGHT_MAX )
		{
			smRendLight[ nRendLight ].type = type;
			smRendLight[ nRendLight ].x = x;
			smRendLight[ nRendLight ].y = y;
			smRendLight[ nRendLight ].z = z;

			smRendLight[ nRendLight ].r = r;
			smRendLight[ nRendLight ].g = g;
			smRendLight[ nRendLight ].b = b;
			smRendLight[ nRendLight ].a = a;
			smRendLight[ nRendLight ].sourceRadius = sourceRadius;

			smRendLight[ nRendLight ].Range = Range;
			dRange = Range>>FLOATNS;
			smRendLight[ nRendLight ].dRange = dRange*dRange;
			smRendLight[ nRendLight ].falloffDivisor = (smRendLight[ nRendLight ].dRange >> FLOATNS);
			if(smRendLight[ nRendLight ].falloffDivisor == 0) smRendLight[ nRendLight ].falloffDivisor = 1;

			x -= CameraPosiX;
			y -= CameraPosiY;
			z -= CameraPosiZ;

			//######################################################################################
			//작 성 자 : 오 영 석
			const auto cameraPoint = TransformToCamera(x, y, z);
			x = cameraPoint.x;
			y = cameraPoint.y;
			z = cameraPoint.z;

			/*
			rx = x * mCamera._11 +
				y * mCamera._21 +
				z * mCamera._31 ;

			ry = x * mCamera._12 +
				y * mCamera._22 +
				z * mCamera._32 ;

			rz = x * mCamera._13 +
				y * mCamera._23 +
				z * mCamera._33 ;

			x = rx>>FLOATS_EM;
			y = ry>>FLOATS_EM;
			z = rz>>FLOATS_EM;
			*/
			//######################################################################################

			smRendLight[ nRendLight ].rx = x ;
			smRendLight[ nRendLight ].ry = y ;
			smRendLight[ nRendLight ].rz = z ;

			nRendLight++;
			MarkLightStateDirty();

			return TRUE;
		}
	}

	return FALSE;
}

// 빛을 모두 제거 한다
int ProjectedGeometry::ClearObjLight()
{
	bApplyRendObjLight = 0;
	nRendObjLight = 0;
	MarkLightStateDirty();
	return TRUE;
}

// 렌더링할 빛을 추가 한다
int	ProjectedGeometry::AddDynamicLight( int x, int y, int z, int r, int g, int b, int a, int Range )
{
	//int rx,ry,rz;
	int dRange;

	if ( nRendLight<REND_LIGHT_MAX ) {
		smRendLight[ nRendLight ].type = 0;
		smRendLight[ nRendLight ].x = x;
		smRendLight[ nRendLight ].y = y;
		smRendLight[ nRendLight ].z = z;

		smRendLight[ nRendLight ].r = r;
		smRendLight[ nRendLight ].g = g;
		smRendLight[ nRendLight ].b = b;
		smRendLight[ nRendLight ].a = a;
		smRendLight[ nRendLight ].sourceRadius = 0;

		smRendLight[ nRendLight ].Range = Range;
		dRange = Range>>FLOATNS;
		smRendLight[ nRendLight ].dRange = dRange*dRange;
		smRendLight[ nRendLight ].falloffDivisor = (smRendLight[ nRendLight ].dRange >> FLOATNS);
		if(smRendLight[ nRendLight ].falloffDivisor == 0) smRendLight[ nRendLight ].falloffDivisor = 1;

		x -= CameraPosiX;
		y -= CameraPosiY;
		z -= CameraPosiZ;

		//######################################################################################
		//작 성 자 : 오 영 석		
		const auto cameraPoint = TransformToCamera(x, y, z);
		x = cameraPoint.x;
		y = cameraPoint.y;
		z = cameraPoint.z;

		/*
		rx = x * mCamera._11 +
			 y * mCamera._21 +
			 z * mCamera._31 ;

		ry = x * mCamera._12 +
			 y * mCamera._22 +
			 z * mCamera._32 ;

		rz = x * mCamera._13 +
			 y * mCamera._23 +
			 z * mCamera._33 ;

		x = rx>>FLOATS_EM;
		y = ry>>FLOATS_EM;
		z = rz>>FLOATS_EM;
		*/
		//######################################################################################

		smRendLight[ nRendLight ].rx = x ;
		smRendLight[ nRendLight ].ry = y ;
		smRendLight[ nRendLight ].rz = z ;

		nRendLight++;
		MarkLightStateDirty();

		return TRUE;
	}

	return FALSE;
}

// 빛을 모두 제거 한다
int ProjectedGeometry::ClearLight()
{
	nRendLight = 0;
	MarkLightStateDirty();

	return TRUE;
}

void ProjectedGeometry::MarkLightStateDirty()
{
	++lightStateRevision_;
	if(lightStateRevision_ == 0)
		++lightStateRevision_;
}

std::uint64_t ProjectedGeometry::LightStateRevision() const
{
	return lightStateRevision_;
}

// 렌더링할 카메라 위치를 입력 
int ProjectedGeometry::OpenCameraPosi ( int x, int y, int z, smEMATRIX *lpeMatrix )
{

	memcpy( (smEMATRIX *)&mCamera , lpeMatrix , sizeof( smEMATRIX ) );
	smMatrixShift( mCamera , 4 );

	//카메라 위치값 저장
	CameraPosiX = x;
	CameraPosiY = y;
	CameraPosiZ = z;

	CameraPosiMask = TRUE;

	return TRUE;
}

// 카메라 위치 닫음
int ProjectedGeometry::CloseCameraPosi()
{
	CameraPosiMask = FALSE;
	return TRUE;
}

// 텍스쳐 중심 좌표 설정
int ProjectedGeometry::SetTexPosi( int x, int y, int z , int sx, int sy, int sz )
{
	TexPosiX = x;
	TexPosiY = y;
	TexPosiZ = z;

	TexSizeX = sx;
	TexSizeY = sy;
	TexSizeZ = sz;

	return TRUE;
}

// 임시 메시를 지우고 초기화 함
int ProjectedGeometry::InitStageMesh ( smSTAGE_VERTEX *StageVertex , DWORD sum )
{
	nTempTexLink	= 0;

	nRendVertex		= 0;							//렌더링 할 버텍스 수
	nRendFace		= 0;							//렌더링 할 페이스 수

	RMatListCnt		= 0;							//메트리얼 관련 카운터 초기화
	RMatListRearCnt = nMaterial-1;					//메트리얼 관련 카운터 초기화
//	RMatListRearCnt = MATRIAL_MAX-1;				//메트리얼 관련 카운터 초기화

	Vertex = StageVertex;							//StageVertex 포인터
	
//	nMaterial		=	MATRIAL_MAX;				//렌더링 할 전체 메트리얼 갯수
//	smRendMaterial	=	smMaterial;

	ClipStates = ( SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM );

	SumCount = sum;

	//메트리얼 별 페이스 카운터를 0으로 초기화
	for ( const int material : registeredMaterials_ )
		RendMatrial[ material ] = {};
	registeredMaterials_.clear();

	RendStatTime = GetCurrentTime();

	return TRUE;
}

// 임시 메시를 지우고 초기화 함
int ProjectedGeometry::Init()
{
	return InitStageMesh( 0 , 0 );
}

// 클리핑값 설정
int ProjectedGeometry::SetClipStates( DWORD States )
{
	ClipStates = States;
	return TRUE;
}

// 메트리얼 그룹 변경
int ProjectedGeometry::SetMaterialGroup( Priston::Render::EffectMaterialGroup *MatGroup )
{
	smRendMaterial	= MatGroup->smMaterial;		//메트리얼 포인터
//	nMaterial		= MatGroup->MaterialCount;	//렌더링 할 전체 메트리얼 갯수
	nMaterial		= MatGroup->MaxMaterial;	//렌더링 할 전체 메트리얼 갯수
	RMatListRearCnt = nMaterial-1;				//메트리얼 관련 카운터 초기화

	return TRUE;
}

//텍스쳐 좌표연결을 추가한다 
int ProjectedGeometry::AddRendTempTexLink( smRENDFACE *lpRendFace, Priston::Render::TextureReference **hTex,  float u0, float v0, float u1, float v1, float u2, float v2 )
{
    auto& link = textureLinks_.Next(nTempTexLink);

	smTEXLINK	*tl;

	//좌표설정
	link.u[0] = u0;
	link.v[0] = v0;
	link.u[1] = u1;
	link.v[1] = v1;
	link.u[2] = u2;
	link.v[2] = v2;
	link.hTexture = hTex;
	link.NextTex = 0;

	//지정된 페이스와 연결시킨다
	if ( !lpRendFace->lpTexLink ) 
	{
		//최초의 텍스쳐좌표일 경우
		lpRendFace->lpTexLink = &link;
	}
	else 
	{
		//이미 연결되있는 좌표가 있는경우
		tl = lpRendFace->lpTexLink;

		for(int cnt=0;cnt<8;cnt++ ) 
		{
			if ( !tl->NextTex ) 
			{
				//마지막으로 연결된 좌표를 찾아 연결
				tl->NextTex = &link;
				break;
			}
			else 
			{
				//다음 좌표로 넘김
				tl = tl->NextTex;
			}

		}
	}

	

	return nTempTexLink-1;
}

//스테이지 버텍스로 렌더링 버텍스 추가 ( 월드 좌표 소스 사용 )
smRENDVERTEX *ProjectedGeometry::AddStageVertex ( smSTAGE_VERTEX *sv , Priston::Render::EffectMaterial *lpMaterial )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::AddStageVertex));
#endif
	int rx,rz; //,ry 
	int x,y,z;
	int ad;
	DWORD ClipStatus;
	int ShiftMesh;


	int ttCnt , ttFlag;

	/*
	{ "wind_z1:" , sMATS_SCRIPT_WINDZ1 },
	{ "wind_z2:" , sMATS_SCRIPT_WINDZ2 },
	{ "wind_x1:" , sMATS_SCRIPT_WINDX1 },
	{ "wind_x2:" , sMATS_SCRIPT_WINDX2 },

	{ "water:" , sMATS_SCRIPT_WATER }
	*/

	// 작 성 자 : 오 영 석
	if( lpMaterial->WindMeshBottom && (lpMaterial->UseState & sMATS_SCRIPT_BLINK_COLOR) == 0 )
	{
		//특수 효과를 위한 좌표 변형
		switch( lpMaterial->WindMeshBottom & 0x7FF ) 
		{
		case sMATS_SCRIPT_WINDX1:
			ttCnt = (RendStatTime>>2)&0xFF;
			ttFlag = (RendStatTime>>10)&1;

			if ( !ttFlag ) ttCnt = 255-ttCnt;
			ShiftMesh = (GetCos[ttCnt+256] )>>5;

			z =  sv->z;
			y =  sv->y;
			x =  ( sv->x - ShiftMesh );
			break;

		case sMATS_SCRIPT_WINDZ1:
			ttCnt = (RendStatTime>>2)&0xFF;
			ttFlag = (RendStatTime>>10)&1;

			if ( !ttFlag ) ttCnt = 255-ttCnt;
			ShiftMesh = (GetCos[ttCnt+256] )>>5;

			x =  sv->x;
			y =  sv->y;
			z =  ( sv->z - ShiftMesh );
			break;

		case sMATS_SCRIPT_WINDX2:
			ttCnt = (RendStatTime>>2)&0xFF;
			ttFlag = (RendStatTime>>10)&1;

			if ( !ttFlag ) ttCnt = 255-ttCnt;
			ShiftMesh = (GetCos[ttCnt+256] )>>3;

			z =  sv->z;
			y =  sv->y;
			x =  ( sv->x - ShiftMesh );
			break;

		case sMATS_SCRIPT_WINDZ2:
			ttCnt = (RendStatTime>>2)&0xFF;
			ttFlag = (RendStatTime>>10)&1;

			if ( !ttFlag ) ttCnt = 255-ttCnt;
			ShiftMesh = (GetCos[ttCnt+256] )>>3;

			x =  sv->x;
			y =  sv->y;
			z =  ( sv->z - ShiftMesh );
			break;

		case sMATS_SCRIPT_WATER:
			x = sv->x;
			z = sv->z;
			y = sv->y;

			rx = (((x*8)+RendStatTime)>>1);
			rz = (((z*8)+RendStatTime)>>1);

			rx = GetSin[ rx&ANGCLIP ];
			rz = GetSin[ rz&ANGCLIP ];

			x += rx>>4;
			z += rz>>4;
			break;
		}
	}
	else
	{
		x = sv->x;
		y = sv->y;
		z = sv->z;
	}
/*
			x = sv->x;
			z = sv->z;
			y = sv->y;

			rx = (((x<<3)+RendStatTime)>>1);
			rz = (((z<<3)+RendStatTime)>>1);

			rx = GetSin[ rx&ANGCLIP ];
			rz = GetSin[ rz&ANGCLIP ];

			x += rx>>4;
			z += rz>>4;
*/
		x -= CameraPosiX;
		y -= CameraPosiY;
		z -= CameraPosiZ;
/*
		double dx,dy,dz;
		double drx,dry,drz;

		dx = (double)x/(float)fONE;
		dy = (double)y/(float)fONE;
		dz = (double)z/(float)fONE;
		//추가하면서 카메라 변환 메트릭스를 곱하여 카메라 좌표를 변환하여 저장
		drx = dx * mDCamera._11 +
			 dy * mDCamera._21 +
			 dz * mDCamera._31 ;

		dry = dx * mDCamera._12 +
			 dy * mDCamera._22 +
			 dz * mDCamera._32 ;

		drz = dx * mDCamera._13 +
			 dy * mDCamera._23 +
			 dz * mDCamera._33 ;

		vertex.dx = drx;
		vertex.dy = dry;
		vertex.dz = drz;

		x = drx*fONE;
		y = dry*fONE;
		z = drz*fONE;

*/

		//추가하면서 카메라 변환 메트릭스를 곱하여 카메라 좌표를 변환하여 저장

		//######################################################################################
		//작 성 자 : 오 영 석		
		const auto cameraPoint = TransformToCamera(x, y, z);
		x = cameraPoint.x;
		y = cameraPoint.y;
		z = cameraPoint.z;
		
		/*rx = x * mCamera._11 +
			 y * mCamera._21 +
			 z * mCamera._31 ;

		ry = x * mCamera._12 +
			 y * mCamera._22 +
			 z * mCamera._32 ;

		rz = x * mCamera._13 +
			 y * mCamera._23 +
			 z * mCamera._33 ;

		x = rx>>FLOATS_EM;
		y = ry>>FLOATS_EM;
		z = rz>>FLOATS_EM;*/
		//######################################################################################

        auto& vertex = vertices_.Next(nRendVertex);
		vertex.tx = x ;
		vertex.ty = y ;
		vertex.tz = z ;
		vertex.lpSourceVertex = sv;
		ClipStatus = 0;

		// 클립핑 Z
		if ( z<=SMFLOAT_DIST_NEARZ ) 
			ClipStatus |= SMCLIP_NEARZ;
		if ( z>SMFLOAT_DIST_FARZ ) 
			ClipStatus |= SMCLIP_FARZ;
		//if ( z<=SMFLOAT_DIST_TEXCLIP ) ClipStatus |= SMCLIP_TEXTURE;
//		else {
			// 45도 클립핑 , 좌우
			ad = PerspectiveWidthBoundary(abs(x));

			if ( x<0 ) {
				if ( z<=ad ) ClipStatus |=SMCLIP_LEFT;
			}
			else {
				if ( z<=ad ) ClipStatus |=SMCLIP_RIGHT;
			}
			// 45도 클립핑 , 상하
			ad = PerspectiveHeightBoundary( std::abs( static_cast<std::int64_t>(y) ), SMMULT_PERSPECTIVE_HEIGHT );

			if ( y<0 ) {
				if ( z<=ad ) ClipStatus |=SMCLIP_BOTTOM;
			}
			else {
				if ( z<=ad ) ClipStatus |=SMCLIP_TOP;
			}
//		}

		vertex.ClipStatus = ClipStatus;


		//색상 복사

		std::memcpy(vertex.sLight, sv->sDef_Color, sizeof(vertex.sLight));

		

	return &vertex;

}

//스테이지 페이스로 렌더링 페이스 추가
smRENDFACE *ProjectedGeometry::AddStageFace ( smSTAGE_FACE *face )
{
	int cnt;
	smSTAGE_VERTEX *sv;
	DWORD ClipStatus;
	Priston::Render::EffectMaterial *lpMaterial;

	if ( SumCount!=face->sum ) 
	{
		ClipStatus = 0;
		if ( face->Vertex[3]>=MATRIAL_MAX )
			return 0;
		lpMaterial = &smRendMaterial[ face->Vertex[3] ];
		face->sum = SumCount;

		if ( lpMaterial->UseState & dwMatDispMask ) 
			return 0;


    auto& outputFace = faces_.Next(nRendFace);
		for( cnt=0; cnt<3 ; cnt ++ ) 
		{
			sv = &Vertex[ face->Vertex[cnt] ];
			if ( sv->sum!=SumCount ) {
				//연산및 렌더링리스트에 추가되지 않은 버텍스
				sv->sum = SumCount;
				sv->lpRendVertex = AddStageVertex( sv , lpMaterial );
			}
			outputFace.lpRendVertex[cnt] = sv->lpRendVertex;
			ClipStatus |= sv->lpRendVertex->ClipStatus;			//클리핑 정보 얻음
		}

		outputFace.Matrial   = face->Vertex[3];		//메트리얼 복사
		outputFace.lpTexLink = face->lpTexLink;	//텍스쳐좌표연결 포인터 복사
		outputFace.ClipStatus = ClipStatus;



/*
	POINT3D p1,p2,p3,p;

	p.x = 25*64*fONE;
	p.z = 25*64*fONE;
	p.y = 500*fONE;
	
		sv = &Vertex[ face->Vertex[0] ];
		p1.x = sv->x;
		p1.y = sv->y;
		p1.z = sv->z;

		sv = &Vertex[ face->Vertex[1] ];
		p2.x = sv->x;
		p2.y = sv->y;
		p2.z = sv->z;

		sv = &Vertex[ face->Vertex[2] ];
		p3.x = sv->x;
		p3.y = sv->y;
		p3.z = sv->z;

		if ( GetPlaneProduct( &p1 ,&p2 , &p3 , &p )>0 )
			outputFace.ClipStatus = SMCLIP_DISPLAYOUT;

*/

		
		return &outputFace;
	}

	return 0;
}

//오브젝트 버텍스로 렌더링 버텍스 추가 ( 월드 좌표 소스 사용 )
//작 성 자 : 오 영 석
smRENDVERTEX *ProjectedGeometry::AddObjectVertex ( smVERTEX *sv, DWORD dwObjHead )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::AddObjectVertex));
#endif
	int rx,ry,rz;
	int x,y,z;
	int ad;
	DWORD ClipStatus;

		x = sv->x;
		y = sv->y;
		z = sv->z;

		if ( ObjectVertexScale ) {
			x = (x*ObjectVertexScale)/fONE;
			y = (y*ObjectVertexScale)/fONE;
			z = (z*ObjectVertexScale)/fONE;
		}

		x -= CameraPosiX;
		y -= CameraPosiY;
		z -= CameraPosiZ;

		//추가하면서 카메라 변환 메트릭스를 곱하여 카메라 좌표를 변환하여 저장

		//######################################################################################
		//작 성 자 : 오 영 석
		const auto cameraPoint = TransformToCamera(x, y, z);
		x = cameraPoint.x;
		y = cameraPoint.y;
		z = cameraPoint.z;
		
		/*
		rx = x * mCamera._11 +
			 y * mCamera._21 +
			 z * mCamera._31 ;

		ry = x * mCamera._12 +
			 y * mCamera._22 +
			 z * mCamera._32 ;

		rz = x * mCamera._13 +
			 y * mCamera._23 +
			 z * mCamera._33 ;

		x = rx>>FLOATS_EM;
		y = ry>>FLOATS_EM;
		z = rz>>FLOATS_EM;

		///////////////////////////////

		rx = x * (mCamera._11>>1) +
			 y * (mCamera._21>>1) +
			 z * (mCamera._31>>1) ;

		ry = x * (mCamera._12>>1) +
			 y * (mCamera._22>>1) +
			 z * (mCamera._32>>1) ;

		rz = x * (mCamera._13>>1) +
			 y * (mCamera._23>>1) +
			 z * (mCamera._33>>1) ;

		x = rx>>(FLOATS_EM-1);
		y = ry>>(FLOATS_EM-1);
		z = rz>>(FLOATS_EM-1);
		*/
		//######################################################################################

		if ( DistortionMesh ) {

			rx = (((x>>1)+RendStatTime));
			ry = (((y>>1)+RendStatTime));
			rz = (((z>>1)+RendStatTime));

			rx = GetSin[ rx&ANGCLIP ];
			ry = GetSin[ ry&ANGCLIP ];
			rz = GetCos[ rz&ANGCLIP ];

			x += rx>>7;
			y += ry>>7;
			z += rz>>7;

		}

        auto& vertex = vertices_.Next(nRendVertex);
		vertex.tx = x ;
		vertex.ty = y ;
		vertex.tz = z ;

		ClipStatus = 0;

		// 클립핑 Z
		if ( z<=SMFLOAT_DIST_NEARZ ) ClipStatus |= SMCLIP_NEARZ;
		if ( z>SMFLOAT_DIST_FARZ ) ClipStatus |= SMCLIP_FARZ;
		//if ( z<=SMFLOAT_DIST_TEXCLIP ) ClipStatus |= SMCLIP_TEXTURE;
		//if ( z>0 ) {

			// 45도 클립핑 , 좌우
			ad = PerspectiveWidthBoundary(abs(x));

			if ( x<0 ) {
				if ( z<=ad ) ClipStatus |=SMCLIP_LEFT;
			}
			else {
				if ( z<=ad ) ClipStatus |=SMCLIP_RIGHT;
			}

			// 45도 클립핑 , 상하
			ad = PerspectiveHeightBoundary( std::abs( static_cast<std::int64_t>(y) ), SMMULT_PERSPECTIVE_HEIGHT );
			if ( y<0 ) {
				if ( z<=ad ) ClipStatus |=SMCLIP_BOTTOM;
			}
			else {
				if ( z<=ad ) ClipStatus |=SMCLIP_TOP;
			}

		//}
		vertex.ClipStatus = ClipStatus;


//		POINT3D	pLight;
/*
		// 라이트 벡터
		pLight.x = -fONE;
		pLight.y = -fONE;
		pLight.z = fONE/2;
*/

		//######################################################################################
		//작 성 자 : 오 영 석
		if( dwObjHead & OBJ_HEAD_TYPE_NEW_NORMAL )
		{
			x = sv->nx;
			y = sv->ny;
			z = sv->nz;

			if( ObjectVertexScale )
			{
				x = (x*ObjectVertexScale) / fONE;
				y = (y*ObjectVertexScale) / fONE;
				z = (z*ObjectVertexScale) / fONE;
			}
			
			x -= CameraPosiX;
			y -= CameraPosiY;
			z -= CameraPosiZ;

			//
			const auto cameraPoint = TransformToCamera(x, y, z);
			x = cameraPoint.x;
			y = cameraPoint.y;
			z = cameraPoint.z;

			/*
			rx = x * mCamera._11 +
				 y * mCamera._21 +
				 z * mCamera._31 ;

			ry = x * mCamera._12 +
				 y * mCamera._22 +
				 z * mCamera._32 ;

			rz = x * mCamera._13 +
				 y * mCamera._23 +
				 z * mCamera._33 ;

			x = rx>>FLOATS_EM;
			y = ry>>FLOATS_EM;
			z = rz>>FLOATS_EM;
			*/

			vertex.nx = x;
			vertex.ny = y;
			vertex.nz = z;
		}
		else
		{
			vertex.nx = 0;
			vertex.ny = 0;
			vertex.nz = 0;
		}
		//######################################################################################


		//######################################################################################
		//작 성 자 : 오 영 석
		short light[4];
		const bool endpoint = (dwObjHead & OBJ_HEAD_TYPE_NEW_NORMAL) != 0;
		Priston::Render::EvaluatePristonVertexLight(
			std::int64_t(sv->nx) - (endpoint ? sv->x : 0),
			std::int64_t(sv->ny) - (endpoint ? sv->y : 0),
			std::int64_t(sv->nz) - (endpoint ? sv->z : 0),
			endpoint, pLight, light);
		vertex.sLight[SMC_R] = light[0];
		vertex.sLight[SMC_G] = light[1];
		vertex.sLight[SMC_B] = light[2];
		vertex.sLight[SMC_A] = light[3];

		

	return &vertex;
}

//오브젝트 페이스로 렌더링 페이스 추가
smRENDFACE *ProjectedGeometry::AddObjectFace ( smFACE *face )
{
    auto& outputFace = faces_.Next(nRendFace);

	int cnt;
	smRENDVERTEX *sv;
	DWORD ClipStatus;

		ClipStatus = 0;

		for( cnt=0; cnt<3 ; cnt ++ ) {
			sv = &vertices_.At(face->v[cnt]);
			outputFace.lpRendVertex[cnt] = sv;
			ClipStatus |= sv->ClipStatus;					//클리핑 정보 얻음
		}

		outputFace.Matrial   = face->v[3];		//메트리얼 복사
		outputFace.lpTexLink = face->lpTexLink;	//텍스쳐좌표연결 포인터 복사
		outputFace.ClipStatus = ClipStatus;

		
		return &outputFace;

	return 0;
}

//2D 이미지 오브젝트 추가
smRENDFACE *ProjectedGeometry::AddFace2D ( smFACE2D *face, BillboardDepth depth )
{
	int x,y,z;
	//int rx , ry, rz;
	int width , height;

	smRENDVERTEX *v[4];
	smRENDFACE	 *rf;
	short		sColor[4];

	sColor[ SMC_A ] = face->Transparency;
	sColor[ SMC_R ] = face->r;
	sColor[ SMC_G ] = face->g;
	sColor[ SMC_B ] = face->b;

	x = face->x;
	y = face->y;
	z = face->z;

	//중심 좌표를 카메라 좌표를 변환
	x -= CameraPosiX;
	y -= CameraPosiY;
	z -= CameraPosiZ;

	//######################################################################################
	//작 성 자 : 오 영 석		
	const auto cameraPoint = TransformToCamera(x, y, z);
	x = cameraPoint.x;
	y = cameraPoint.y;
	z = cameraPoint.z;

	/*
	rx = x * mCamera._11 +
		 y * mCamera._21 +
		 z * mCamera._31 ;

	ry = x * mCamera._12 +
		 y * mCamera._22 +
		 z * mCamera._32 ;

	rz = x * mCamera._13 +
		 y * mCamera._23 +
		 z * mCamera._33 ;

	x = rx>>FLOATS_EM;
	y = ry>>FLOATS_EM;
	z = rz>>FLOATS_EM;
	*/
	//######################################################################################

	if(depth == BillboardDepth::EffectOffset)
		z -= 24*fONE;


	if ( z<SMFLOAT_DIST_NEARZ ) return 0;

	width  = face->width >> 1;
	height = face->height >> 1;

	//렌더링 버텍스 추가 ( 좌표 직접 입력 )

	v[0] = AddRendVertex ( x-width , y-height , z, sColor );
	v[1] = AddRendVertex ( x+width , y-height , z, sColor );
	v[2] = AddRendVertex ( x-width , y+height , z, sColor );
	v[3] = AddRendVertex ( x+width , y+height , z, sColor );

	//첫번째 폴리곤 ( 1 - 2 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[0];
	rf->lpRendVertex[1] = v[1];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = v[0]->ClipStatus|v[1]->ClipStatus|v[2]->ClipStatus;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.left , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.bottom,
								face->TexRect.left , face->TexRect.top );


	//두번째 폴리곤 ( 2 - 4 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[1];
	rf->lpRendVertex[1] = v[3];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = v[1]->ClipStatus|v[2]->ClipStatus|v[3]->ClipStatus;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.right , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.top,
								face->TexRect.left , face->TexRect.top );


	return &faces_.At( nRendFace-1 );
}

//2D 이미지 오브젝트 추가 ( 회전 적용 )
smRENDFACE *ProjectedGeometry::AddFace2D ( smFACE2D *face , int angle )
{
	int x,y,z;
	//int rx , ry, rz;
	int width , height;

	smRENDVERTEX *v[4];
	smRENDFACE	 *rf;
	short		sColor[4];

	sColor[ SMC_A ] = face->Transparency;
	sColor[ SMC_R ] = face->r;
	sColor[ SMC_G ] = face->g;
	sColor[ SMC_B ] = face->b;

	x = face->x;
	y = face->y;
	z = face->z;

	//중심 좌표를 카메라 좌표를 변환
	x -= CameraPosiX;
	y -= CameraPosiY;
	z -= CameraPosiZ;

	//######################################################################################
	//작 성 자 : 오 영 석		
	const auto cameraPoint = TransformToCamera(x, y, z);
	x = cameraPoint.x;
	y = cameraPoint.y;
	z = cameraPoint.z;

	/*
	rx = x * mCamera._11 +
		 y * mCamera._21 +
		 z * mCamera._31 ;

	ry = x * mCamera._12 +
		 y * mCamera._22 +
		 z * mCamera._32 ;

	rz = x * mCamera._13 +
		 y * mCamera._23 +
		 z * mCamera._33 ;

	x = rx>>FLOATS_EM;
	y = ry>>FLOATS_EM;
	z = rz>>FLOATS_EM;
	*/
	//######################################################################################

//	z -= 12*fONE;
	z -= 24*fONE;


	if ( z<SMFLOAT_DIST_NEARZ ) return 0;

	width  = face->width >> 1;
	height = face->height >> 1;


	//회전 적용
	int		ex[4],ey[4];
	int		mx,my;
	int		sin,cos;

	sin = GetSin[angle&ANGCLIP]>>FLOATNS;
	cos = GetCos[angle&ANGCLIP]>>FLOATNS;

	mx = -width;	my = -height;
	ex[0] = (mx * cos - my * sin) >> FLOATNS;
    ey[0] = (mx * sin + my * cos) >> FLOATNS;

	mx = width;	my = -height;
	ex[1] = (mx * cos - my * sin) >> FLOATNS;
    ey[1] = (mx * sin + my * cos) >> FLOATNS;

	mx = -width;	my = +height;
	ex[2] = (mx * cos - my * sin) >> FLOATNS;
    ey[2] = (mx * sin + my * cos) >> FLOATNS;

	mx = width;	my = height;
	ex[3] = (mx * cos - my * sin) >> FLOATNS;
    ey[3] = (mx * sin + my * cos) >> FLOATNS;


	//렌더링 버텍스 추가 ( 좌표 직접 입력 )
	v[0] = AddRendVertex ( x+ex[0] , y+ey[0] , z, sColor );
	v[1] = AddRendVertex ( x+ex[1] , y+ey[1] , z, sColor );
	v[2] = AddRendVertex ( x+ex[2] , y+ey[2] , z, sColor );
	v[3] = AddRendVertex ( x+ex[3] , y+ey[3] , z, sColor );

	//첫번째 폴리곤 ( 1 - 2 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[0];
	rf->lpRendVertex[1] = v[1];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = v[0]->ClipStatus|v[1]->ClipStatus|v[2]->ClipStatus;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.left , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.bottom,
								face->TexRect.left , face->TexRect.top );


	//두번째 폴리곤 ( 2 - 4 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[1];
	rf->lpRendVertex[1] = v[3];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = v[1]->ClipStatus|v[2]->ClipStatus|v[3]->ClipStatus;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.right , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.top,
								face->TexRect.left , face->TexRect.top );


	return &faces_.At( nRendFace-1 );
}

//2D 이미지 오브젝트 추가 ( 화면좌표에 직접 그린다 )
smRENDFACE *ProjectedGeometry::AddFace2D_Direct ( smFACE2D *face )
{
	int cnt;
	int x1,x2,y1,y2;

	smRENDVERTEX *v[4];
	smRENDFACE	 *rf;
	DWORD		dwColor;

	dwColor	= 0xFFFFFFFF;
	((BYTE *)&dwColor)[ SMC_A ] = face->Transparency;

	for( cnt =0; cnt<4; cnt++ ) {
		v[cnt] = &vertices_.Next(nRendVertex);
		v[cnt]->zb = smConvZ3D( float(face->z) );
		v[cnt]->rhw = 1;
		v[cnt]->ClipStatus = 0;
		std::memcpy(v[cnt]->bCol, &dwColor, sizeof(v[cnt]->bCol));
		std::fill_n(v[cnt]->bSpe, 4, BYTE{});
	}

	x1 = face->x; x2 = x1+face->width ;
	y1 = face->y; y2 = y1+face->height;

	v[0]->xy[0] = (float)x1;
	v[0]->xy[1] = (float)y1;
	v[1]->xy[0] = (float)x2;
	v[1]->xy[1] = (float)y1;
	v[2]->xy[0] = (float)x1;
	v[2]->xy[1] = (float)y2;
	v[3]->xy[0] = (float)x2;
	v[3]->xy[1] = (float)y2;

	//첫번째 폴리곤 ( 1 - 2 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[0];
	rf->lpRendVertex[1] = v[1];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = 0;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.left , face->TexRect.top,
								face->TexRect.right , face->TexRect.top,
								face->TexRect.left , face->TexRect.bottom );


	//두번째 폴리곤 ( 2 - 4 - 3 );
	rf = &faces_.Next(nRendFace);
	rf->lpRendVertex[0] = v[1];
	rf->lpRendVertex[1] = v[3];
	rf->lpRendVertex[2] = v[2];
	rf->Matrial    = face->MatNum ;		//메트리얼 복사
	rf->ClipStatus = 0;
	rf->lpTexLink  = 0;

	//텍스쳐 연결
	AddRendTempTexLink( rf , 0,	face->TexRect.right , face->TexRect.top,
								face->TexRect.right , face->TexRect.bottom,
								face->TexRect.left , face->TexRect.bottom );


	return &faces_.At( nRendFace-1 );
}


//작 성 자 : 오 영 석
//렌더링 버텍스 추가 ( 좌표 직접 입력 )
smRENDVERTEX *ProjectedGeometry::AddRendVertex ( int x, int y, int z, short *pLight, int nx, int ny, int nz )
{
	DWORD ClipStatus;
	int	ad;

        auto& vertex = vertices_.Next(nRendVertex);
	vertex.tx = x ;
	vertex.ty = y ;
	vertex.tz = z ;

	//######################################################################################
	//작 성 자 : 오 영 석
	vertex.nx = nx;
	vertex.ny = ny;
	vertex.nz = nz;
	//######################################################################################

	ClipStatus = 0;

	// 클립핑 Z
	if ( z<SMFLOAT_DIST_NEARZ ) ClipStatus |= SMCLIP_NEARZ;
	if ( z>SMFLOAT_DIST_FARZ ) ClipStatus |= SMCLIP_FARZ;
	//if ( z<SMFLOAT_DIST_TEXCLIP ) ClipStatus |= SMCLIP_TEXTURE;
//	else {
		// 45도 클립핑 , 좌우
		ad = PerspectiveWidthBoundary(abs(x));
		if ( x<0 ) {
			if ( z<ad ) ClipStatus |=SMCLIP_LEFT;
		}
		else {
			if ( z<ad ) ClipStatus |=SMCLIP_RIGHT;
		}

		// 45도 클립핑 , 상하
		ad = PerspectiveHeightBoundary( std::abs( static_cast<std::int64_t>(y) ), SMMULT_PERSPECTIVE_HEIGHT );
		if ( y<0 ) {
			if ( z<ad ) ClipStatus |=SMCLIP_BOTTOM;
		}
		else {
			if ( z<ad ) ClipStatus |=SMCLIP_TOP;
		}
//	}

	vertex.ClipStatus = ClipStatus;

	//색상과 스펙큘러 복사
	std::memcpy(vertex.sLight, pLight, sizeof(vertex.sLight));

	

	return &vertex;
}

//렌더링 페이스 추가 ( 버텍스 포인터 직접 입력 )
smRENDFACE *ProjectedGeometry::AddRendFace ( smRENDVERTEX *v0, smRENDVERTEX *v1, smRENDVERTEX *v2, DWORD matrial, smTEXLINK *lpTexLink )
{
    auto& outputFace = faces_.Next(nRendFace);

	outputFace.lpRendVertex[0] = v0;
	outputFace.lpRendVertex[1] = v1;
	outputFace.lpRendVertex[2] = v2;

	outputFace.Matrial   = matrial;			//메트리얼 복사
	outputFace.lpTexLink = lpTexLink;		//텍스쳐좌표연결 포인터 복사

	outputFace.ClipStatus = v0->ClipStatus|v1->ClipStatus|v2->ClipStatus;

	
	return &outputFace;
}

//페이스 사이드값 구함 ( DotProduct )
int ProjectedGeometry::GetFaceSide( smRENDFACE *rendface )
{
	smRENDVERTEX	*v0;
	smRENDVERTEX	*v1;
	smRENDVERTEX	*v2;

	v0 = rendface->lpRendVertex[0];
	v1 = rendface->lpRendVertex[1];
	v2 = rendface->lpRendVertex[2];

	int temp1 , temp2, temp3;
	int tempX , tempY, tempZ;
	int tempA , tempB, tempC;

	tempX = v1->tx - v0->tx;
	tempY = v1->ty - v0->ty;
	tempZ = v1->tz - v0->tz;

	tempA = v2->tx - v0->tx;
	tempB = v2->ty - v0->ty;
	tempC = v2->tz - v0->tz;

	temp1 = ( ( tempY * tempC ) - ( tempZ * tempB ) )>>FLOATNS;   
	temp2 = ( ( tempX * tempC ) - ( tempZ * tempA ) )>>FLOATNS;   
	temp3 = ( ( tempX * tempB ) - ( tempY * tempA ) )>>FLOATNS;   

//	return ( temp1 * v1->tx ) + ( temp2 * v1->ty ) + ( temp3 * v1->tz );
	return temp3;
}

// 렌더링 페이스를 클리핑 ( dwClipMode는 SMCLIP_[방향] ) 
int ProjectedGeometry::AddRendFaceClip( smRENDFACE *rendface , DWORD dwClipMode )
{

	smRENDVERTEX *v[3];
	smRENDVERTEX *cv[2];			//교점 버텍스
	float		 fMultPoint[2];
	float		 u0,v0 , u1,v1;

	int cnt;
	int StatsClips[3];
	int midcnt , nexcnt , lascnt;

	smTEXLINK	*texLink;
	smRENDFACE	*rFace[2];


	//원래 페이스는 출력하지 않는다
	rendface->ClipStatus |= SMCLIP_DISPLAYOUT;

	// 페이스의 면이 뒤집혀 있을 경우 표시 하지 않음 ( NULL 값으로 돌려주고 연산 종료 )
	//if ( GetFaceSide( rendface )<0 ) return 0;
	
	StatsClips[0] = rendface->lpRendVertex[0]->ClipStatus & dwClipMode ;
	StatsClips[1] = rendface->lpRendVertex[1]->ClipStatus & dwClipMode ;
	StatsClips[2] = rendface->lpRendVertex[2]->ClipStatus & dwClipMode ;

	//모든 버텍스가 화면 밖에 위치 하면 표시하지 않음 ( NULL 값을 돌려주고 연산 종료 )
	if ( StatsClips[0] && StatsClips[1] && StatsClips[2] ) return 0;

	v[0] = rendface->lpRendVertex[0];
	v[1] = rendface->lpRendVertex[1];
	v[2] = rendface->lpRendVertex[2];

	for( midcnt=0;midcnt<3;midcnt++) {
		nexcnt = midcnt+1;
		if ( nexcnt==3 ) nexcnt = 0;
		if ( StatsClips[midcnt]==0 && StatsClips[nexcnt]!=0 ) break;
	}

	lascnt = midcnt-1;
	if ( lascnt<0 ) lascnt = 2;

	if ( !StatsClips[lascnt] ) {
		//폴리곤 나누기 2개 짜리
		switch( dwClipMode ) {
		case SMCLIP_LEFT:
			cv[0] = AddRendVertex_ClipLeft( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipLeft( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		case SMCLIP_RIGHT:
			cv[0] = AddRendVertex_ClipRight( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipRight( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		case SMCLIP_TOP:
			cv[0] = AddRendVertex_ClipTop( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipTop( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		case SMCLIP_BOTTOM:
			cv[0] = AddRendVertex_ClipBottom( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipBottom( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		case SMCLIP_NEARZ:
			cv[0] = AddRendVertex_ClipNearZ( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipNearZ( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		case SMCLIP_FARZ:
			cv[0] = AddRendVertex_ClipFarZ( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipFarZ( rendface , lascnt, nexcnt ,  &fMultPoint[1] );
			break;
		}

		// 페이스 추가 
		// ( v[midcnt] ) -> cv[0] -> v[lascnt]
		rFace[0] = AddRendFace( v[midcnt] , cv[0] , v[lascnt] , rendface->Matrial , NULL );
		// ( cv[0] ) ->  cv[1] -> v[lascnt]
		rFace[1] = AddRendFace( cv[0] , cv[1] , v[lascnt] , rendface->Matrial , NULL );


		// 텍스쳐 좌표를 순차적으로 구함
		texLink = rendface->lpTexLink;
		for( cnt=0;cnt<8;cnt++) {
			if ( !texLink ) break;
			u0 = texLink->u[midcnt] + ( texLink->u[nexcnt] - texLink->u[midcnt] ) * fMultPoint[0];
			v0 = texLink->v[midcnt] + ( texLink->v[nexcnt] - texLink->v[midcnt] ) * fMultPoint[0];
			u1 = texLink->u[lascnt] + ( texLink->u[nexcnt] - texLink->u[lascnt] ) * fMultPoint[1];
			v1 = texLink->v[lascnt] + ( texLink->v[nexcnt] - texLink->v[lascnt] ) * fMultPoint[1];

			// ( v[midcnt] ) -> tv[0] -> v[lascnt]
			AddRendTempTexLink( rFace[0] , texLink->hTexture , 
				texLink->u[midcnt] , texLink->v[midcnt] , u0 , v0 , texLink->u[lascnt] , texLink->v[lascnt] );

			// ( tv[0] ) ->  tv[1] -> v[lascnt]
			AddRendTempTexLink( rFace[1] , texLink->hTexture , 
				u0 , v0 , u1 , v1 , texLink->u[lascnt] , texLink->v[lascnt] );

			texLink = texLink->NextTex;
		}
		/*
		GetCrossLeft( tv[0] , face , cnt, nexcnt );
		GetCrossLeft( tv[1] , face , lascnt , nexcnt );
		*/

	}
	else {
		//폴리곤 나누기 1개 짜리
		switch( dwClipMode ) {
		case SMCLIP_LEFT:
			cv[0] = AddRendVertex_ClipLeft( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipLeft( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		case SMCLIP_RIGHT:
			cv[0] = AddRendVertex_ClipRight( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipRight( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		case SMCLIP_TOP:
			cv[0] = AddRendVertex_ClipTop( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipTop( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		case SMCLIP_BOTTOM:
			cv[0] = AddRendVertex_ClipBottom( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipBottom( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		case SMCLIP_NEARZ:
			cv[0] = AddRendVertex_ClipNearZ( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipNearZ( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		case SMCLIP_FARZ:
			cv[0] = AddRendVertex_ClipFarZ( rendface , midcnt, nexcnt , &fMultPoint[0] );
			cv[1] = AddRendVertex_ClipFarZ( rendface , midcnt, lascnt , &fMultPoint[1] );
			break;
		}

		// 페이스 추가 
		// ( v[midcnt] ) -> cv[0] -> cv[1]
		rFace[0] = AddRendFace( v[midcnt] , cv[0] , cv[1] , rendface->Matrial , NULL );

		// 텍스쳐 좌표를 순차적으로 구함
		texLink = rendface->lpTexLink;
		for( cnt=0;cnt<8;cnt++) {
			if ( !texLink ) break;
			u0 = texLink->u[midcnt] + ( texLink->u[nexcnt] - texLink->u[midcnt] ) * fMultPoint[0];
			v0 = texLink->v[midcnt] + ( texLink->v[nexcnt] - texLink->v[midcnt] ) * fMultPoint[0];
			u1 = texLink->u[midcnt] + ( texLink->u[lascnt] - texLink->u[midcnt] ) * fMultPoint[1];
			v1 = texLink->v[midcnt] + ( texLink->v[lascnt] - texLink->v[midcnt] ) * fMultPoint[1];

			// ( v[cnt] ) -> cv[0] -> cv[1]
			AddRendTempTexLink( rFace[0] , texLink->hTexture , 
				texLink->u[midcnt] , texLink->v[midcnt] , u0 , v0 , u1, v1 );

			texLink = texLink->NextTex;
		}

		/*

		GetCrossLeft( tv[0] , face , cnt, nexcnt );
		GetCrossLeft( tv[1] , face , cnt, lascnt );
		*/

	}

	return TRUE;
}

// 렌더링 페이스를 텍스쳐 클리핑 
int ProjectedGeometry::AddRendFaceTextureClip( smRENDFACE *rendface )
{
	smRENDVERTEX *v[3];
	smRENDVERTEX *cv[2];			//교점 버텍스
	float		 fMultPoint[2];
	float		 u0,v0 , u1,v1;
	int cnt;
	int StatsClips[3];
	int midcnt , nexcnt , lascnt;

	smTEXLINK	*texLink;
	smRENDFACE	*rFace[3];

	StatsClips[0] = rendface->lpRendVertex[0]->ClipStatus & SMCLIP_TEXTURE ;
	StatsClips[1] = rendface->lpRendVertex[1]->ClipStatus & SMCLIP_TEXTURE ;
	StatsClips[2] = rendface->lpRendVertex[2]->ClipStatus & SMCLIP_TEXTURE ;

	//모든 버텍스가 화면 밖에 위치 하면 표시하지 않음 ( NULL 값을 돌려주고 연산 종료 )
	if ( StatsClips[0] && StatsClips[1] && StatsClips[2] ) return 0;

	//원래 페이스는 출력하지 않는다
	rendface->ClipStatus |= SMCLIP_DISPLAYOUT;

	v[0] = rendface->lpRendVertex[0];
	v[1] = rendface->lpRendVertex[1];
	v[2] = rendface->lpRendVertex[2];

	for( midcnt=0;midcnt<3;midcnt++) {
		nexcnt = midcnt+1;
		if ( nexcnt==3 ) nexcnt = 0;
		if ( StatsClips[midcnt]==0 && StatsClips[nexcnt]!=0 ) break;
	}

	lascnt = midcnt-1;
	if ( lascnt<0 ) lascnt = 2;

	if ( !StatsClips[lascnt] ) {
		//폴리곤 나누기 2개 짜리
		cv[0] = AddRendVertex_ClipTexture( rendface , midcnt, nexcnt ,  &fMultPoint[0] );
		cv[1] = AddRendVertex_ClipTexture( rendface , lascnt, nexcnt ,  &fMultPoint[1] );

		// 페이스 추가 
		// ( v[midcnt] ) -> cv[0] -> v[lascnt]
		rFace[0] = AddRendFace( v[midcnt] , cv[0] , v[lascnt] , rendface->Matrial , NULL );
		// ( cv[0] ) ->  cv[1] -> v[lascnt]
		rFace[1] = AddRendFace( cv[0] , cv[1] , v[lascnt] , rendface->Matrial , NULL );
		// ( cv[0] ) -> v[nexcnt] -> cv[1]
		rFace[2] = AddRendFace( cv[0] , v[nexcnt] , cv[1] , rendface->Matrial , NULL );

		// 텍스쳐 좌표를 순차적으로 구함
		texLink = rendface->lpTexLink;
		for( cnt=0;cnt<8;cnt++) {
			if ( !texLink ) break;
			u0 = texLink->u[midcnt] + ( texLink->u[nexcnt] - texLink->u[midcnt] ) * fMultPoint[0];
			v0 = texLink->v[midcnt] + ( texLink->v[nexcnt] - texLink->v[midcnt] ) * fMultPoint[0];
			u1 = texLink->u[lascnt] + ( texLink->u[nexcnt] - texLink->u[lascnt] ) * fMultPoint[1];
			v1 = texLink->v[lascnt] + ( texLink->v[nexcnt] - texLink->v[lascnt] ) * fMultPoint[1];

			// ( v[midcnt] ) -> tv[0] -> v[lascnt]
			AddRendTempTexLink( rFace[0] , texLink->hTexture , 
				texLink->u[midcnt] , texLink->v[midcnt] , u0 , v0 , texLink->u[lascnt] , texLink->v[lascnt] );

			// ( tv[0] ) ->  tv[1] -> v[lascnt]
			AddRendTempTexLink( rFace[1] , texLink->hTexture , 
				u0 , v0 , u1 , v1 , texLink->u[lascnt] , texLink->v[lascnt] );

			// ( cv[0] ) -> v[nexcnt] ->  cv[1] 
			AddRendTempTexLink( rFace[2] , texLink->hTexture , 
				u0 , v0 , texLink->u[nexcnt] , texLink->v[nexcnt] , u1 , v1  );

			texLink = texLink->NextTex;
		}

	}
	else {
		//폴리곤 나누기 1개 짜리
		cv[0] = AddRendVertex_ClipTexture( rendface , midcnt, nexcnt , &fMultPoint[0] );
		cv[1] = AddRendVertex_ClipTexture( rendface , midcnt, lascnt , &fMultPoint[1] );

		// 페이스 추가 
		// ( v[midcnt] ) -> cv[0] -> cv[1]
		rFace[0] = AddRendFace( v[midcnt] , cv[0] , cv[1] , rendface->Matrial , NULL );
		// cv[0] -> v[nexcnt] -> v[lascnt]
		rFace[1] = AddRendFace( cv[0] , v[nexcnt] , v[lascnt] , rendface->Matrial , NULL );
		// cv[0] -> v[lascnt] -> cv[1]
		rFace[2] = AddRendFace( cv[0] , v[lascnt] , cv[1] , rendface->Matrial , NULL );


		// 텍스쳐 좌표를 순차적으로 구함
		texLink = rendface->lpTexLink;
		for( cnt=0;cnt<8;cnt++) {
			if ( !texLink ) break;
			u0 = texLink->u[midcnt] + ( texLink->u[nexcnt] - texLink->u[midcnt] ) * fMultPoint[0];
			v0 = texLink->v[midcnt] + ( texLink->v[nexcnt] - texLink->v[midcnt] ) * fMultPoint[0];
			u1 = texLink->u[midcnt] + ( texLink->u[lascnt] - texLink->u[midcnt] ) * fMultPoint[1];
			v1 = texLink->v[midcnt] + ( texLink->v[lascnt] - texLink->v[midcnt] ) * fMultPoint[1];

			// ( v[midcnt] ) -> cv[0] -> cv[1]
			AddRendTempTexLink( rFace[0] , texLink->hTexture , 
				texLink->u[midcnt] , texLink->v[midcnt] , u0 , v0 , u1, v1 );

			// cv[0] -> v[nexcnt] -> v[lascnt]
			AddRendTempTexLink( rFace[1] , texLink->hTexture , 
				u0, v0, texLink->u[nexcnt] , texLink->v[nexcnt] , texLink->u[lascnt] , texLink->v[lascnt] );

			// cv[0] -> v[lascnt] -> cv[1]
			AddRendTempTexLink( rFace[2] , texLink->hTexture , 
				u0, v0, texLink->u[lascnt] , texLink->v[lascnt] , u1, v1 );

			texLink = texLink->NextTex;
		}

	}

	return TRUE;
}

//작 성 자 : 오 영 석
// Q8 power of a light at squared distance dist (world units): the classic
// (drange - dist) / divisor, or the photometric inverse square in the same
// scale (PointLightAttenuation).
static int LegacyLightPower( const smRENDLIGHT &light, int dist, int drange, int divisor )
{
	if( !(light.type & smLIGHT_TYPE_PHOTOMETRIC) )
		return (drange-dist)/divisor;
	const float radius = static_cast<float>(light.sourceRadius) / static_cast<float>(fONE);
	return static_cast<int>(Priston::Render::PointLightAttenuation(static_cast<float>(dist), static_cast<float>(drange),
		true, radius) * static_cast<float>(fONE));
}

int ProjectedGeometry::SetDynamicObjLight( smRENDVERTEX *sv, int z )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::ObjectLight));
#endif
	int cnt;

	int sx,sy,sz;
	int dist;
	int range,drange;
	int power;
	int r,g,b,a;
	int drg;

	if( z < ccDistZMin + (6*64) )
	{
		for( cnt=0; cnt < nRendObjLight; cnt++ )
		{
			sx = abs(sv->tx - smRendObjLight[cnt].rx);
			sy = abs(sv->ty - smRendObjLight[cnt].ry);
			sz = abs(sv->tz - smRendObjLight[cnt].rz);
			range = smRendObjLight[cnt].Range;
			drange = smRendObjLight[cnt].dRange;

			if( sx<range && sy<range && sz<range )
			{
				sx>>=FLOATNS;
				sy>>=FLOATNS;
				sz>>=FLOATNS;

				dist = sx*sx+sz*sz+sy*sy;
				if( dist < drange )
				{
					drg = smRendObjLight[cnt].falloffDivisor;

					power = LegacyLightPower(smRendObjLight[cnt], dist, drange, drg);
					r = ScaledLight(smRendObjLight[cnt].r, power);
					g = ScaledLight(smRendObjLight[cnt].g, power);
					b = ScaledLight(smRendObjLight[cnt].b, power);
					a = ScaledLight(smRendObjLight[cnt].a, power);
					AddLight( sv , r, g, b, a );

					if ( sv->sLight[SMC_R]>540 ) sv->sLight[SMC_R] = 540;
					if ( sv->sLight[SMC_G]>540 ) sv->sLight[SMC_G] = 540;
					if ( sv->sLight[SMC_B]>540 ) sv->sLight[SMC_B] = 540;
				}
			}
		}
	}

	return TRUE;
}

// 다이나믹 라이트 설정
int ProjectedGeometry::SetDynamicLight( smRENDVERTEX *sv , int z )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::DynamicLight));
#endif
	int cnt;

	int sx,sy,sz;
	int dist;
	int range,drange;
	int power;
	int r,g,b,a;
	int drg;


	if ( z < ccDistZMin+(6*64) ) {
		for( cnt=0;cnt<nRendLight;cnt++) {
			sx = abs(sv->tx - smRendLight[cnt].rx);
			sy = abs(sv->ty - smRendLight[cnt].ry);
			sz = abs(sv->tz - smRendLight[cnt].rz);
			range = smRendLight[cnt].Range;
			drange = smRendLight[cnt].dRange;

			if ( sx<range && sy<range && sz<range ) {
				sx>>=FLOATNS;
				sy>>=FLOATNS;
				sz>>=FLOATNS;

				dist = sx*sx+sz*sz+sy*sy;
				if ( dist<drange ) {
					drg = smRendLight[cnt].falloffDivisor;
					power = LegacyLightPower(smRendLight[cnt], dist, drange, drg);
					r = ScaledLight(smRendLight[cnt].r, power);
					g = ScaledLight(smRendLight[cnt].g, power);
					b = ScaledLight(smRendLight[cnt].b, power);
					a = ScaledLight(smRendLight[cnt].a, power);
					AddLight( sv , r, g, b, a );

					if ( sv->sLight[SMC_R]>540 ) sv->sLight[SMC_R] = 540;
					if ( sv->sLight[SMC_G]>540 ) sv->sLight[SMC_G] = 540;
					if ( sv->sLight[SMC_B]>540 ) sv->sLight[SMC_B] = 540;

				}
			}
		}
	}

	return TRUE;
}

// Z 값에 따른 색상치를 BackColor값에 가깝도록 조절한다 
int ProjectedGeometry::SetColorZclip( smRENDVERTEX *sv , int z )
{ 
	if ( z > ccDistZMin ) {
		int result;
		int lev;

		lev = (z-ccDistZMin) << ( 13 - ShiftMAPCELL_MULT );
		result = ShiftLight( sv, lev>>8, ccBackColor.r>>8 , ccBackColor.g>>8, ccBackColor.b>>8 ,0 );
		return result;
	}

	return FALSE;
}

// 버텍스의 색상을 주어진 값에 가깝도록 단계적으로 조절
int ProjectedGeometry::ShiftLight( smRENDVERTEX *sv , int lev , int r,int g,int b, int a )
{
	int cFlag;
	int dlev;

	int col,spe;

	if ( lev>=256 ) {
		lev=255;
		cFlag = 1;
	}
	else
		cFlag = 0;

	dlev = lev;

	// RED
	col = sv->bCol[0];
	spe = sv->bSpe[0];
	col -= ( col * dlev )>>8;
	spe += ( ( r-spe ) * dlev )>>8;
	sv->bCol[0]=col;
	sv->bSpe[0]=spe;

	// GREEN
	col = sv->bCol[1];
	spe = sv->bSpe[1];
	col -= ( col * dlev )>>8;
	spe += ( ( g-spe ) * dlev )>>8;
	sv->bCol[1]=col;
	sv->bSpe[1]=spe;

	// BLUE
	col = sv->bCol[2];
	spe = sv->bSpe[2];
	col -= ( col * dlev )>>8;
	spe += ( ( b-spe ) * dlev )>>8;
	sv->bCol[2]=col;
	sv->bSpe[2]=spe;

	// ALPHA
	col = sv->bCol[3];
	spe = sv->bSpe[3];
	col -= ( col * dlev )>>8;
	spe += ( ( a-spe ) * dlev )>>8;
	sv->bCol[3]=col;
	sv->bSpe[3]=spe;

	if ( cFlag ) return TRUE;

	return FALSE;
}

//sLight 색상에 더한다
int ProjectedGeometry::AddLight( smRENDVERTEX *sv, int r,int g,int b , int a )
{

	// Bright photometric lamps near a vertex exceed the 16-bit accumulator.
	const auto add = [](short &light, int value) {
		light = static_cast<short>(std::clamp(light + value, -32768, 32767));
	};
	add( sv->sLight[ SMC_R ] , r );
	add( sv->sLight[ SMC_G ] , g );
	add( sv->sLight[ SMC_B ] , b );
	add( sv->sLight[ SMC_A ] , a );

	return TRUE;
}

//렌더버텍스의 sLight를 Color 와 Specular 로 설정 한다
int ProjectedGeometry::SetRendColor( smRENDVERTEX *sv )
{
	int col , spe;
	int cnt;

	for( cnt=0;cnt<4;cnt++ ) {
		col = sv->sLight[ cnt ];
		spe = 0;
		if ( col<0 )	{ col=0; spe=0; }
		if ( col>255 )	{ spe=col-256; col=255; }
		if ( spe>255 )  spe = 255;
		sv->bCol[ cnt ] = col;
		sv->bSpe[ cnt ] = spe;
	}

	return TRUE;
}

//메트리얼 리스트에 목록 추가
int ProjectedGeometry::AddRendMaterialList( int MatNum )
{

	if ( !RendMatrial[ MatNum ].RegistRendList ) {
		if ( smRendMaterial[MatNum].MapOpacity==TRUE || smRendMaterial[MatNum].Transparency!=0 ) {
			RendMatrialList[ RMatListRearCnt-- ] = MatNum;
		}
		else {
			RendMatrialList[ RMatListCnt++ ] = MatNum;
		}

		RendMatrial[ MatNum ].RegistRendList = TRUE;
		registeredMaterials_.push_back( MatNum );
	}

	return TRUE;

}

// 전체 렌더링 페이스를 클리핑  
int ProjectedGeometry::ClipRendFace()
{
	// A face whose material could not be created (-1) names no table entry.
	for( int face=0; face<nRendFace; ++face ) {
		if ( faces_.At( face ).Matrial>=static_cast<DWORD>(MATRIAL_MAX) )
			faces_.At( face ).ClipStatus |= SMCLIP_DISPLAYOUT;
	}
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::ClipFaces));
#endif
	int cnt;
	DWORD ClipStatus;
	smRENDMATRIAL	*rmat;
	int nrface;

	int ClipCnt;
	DWORD ClipValue;
	Priston::Render::TextureReference	*smTex;



	ClipValue = 1;

	for( ClipCnt=0;ClipCnt<6;ClipCnt++) {
		if ( ClipStates&ClipValue ) {
			for( cnt=0; cnt<nRendFace; cnt++ ) {
				ClipStatus = faces_.At( cnt ).ClipStatus;
				if ( !(ClipStatus&SMCLIP_DISPLAYOUT) && (ClipStatus&ClipValue) ) {
					AddRendFaceClip( &faces_.At(cnt), ClipValue );
				}
			}
		}
		ClipValue<<=1;



		// FARZ 클립 ( Alpha값 메트리얼을 사용 하는 경우만 해당 되게 했음 )
		if ( ClipValue==SMCLIP_FARZ )
		{
			//######################################################################################
			//작 성 자 : 오 영 석
			if( m_GameFieldView == 0 || m_GameFieldViewStep == 1 )
			{
				for( cnt=0; cnt<nRendFace; cnt++ )
				{
					ClipStatus = faces_.At( cnt ).ClipStatus;
					if ( (ClipStatus&SMCLIP_DISPLAYOUT) || !(ClipStatus&ClipValue) )
						continue;
					smTex = smRendMaterial[ faces_.At(cnt).Matrial ].smTexture[0];
					if ( smTex && smTex->NameA[0] )
						AddRendFaceClip( &faces_.At(cnt), ClipValue );
				}
			}
			//######################################################################################
			ClipValue<<=1;
			ClipCnt++;
		}
	}


	// TEXTURE 클리핑 
	nrface = nRendFace;

	for( cnt=0; cnt<nrface; cnt++ ) {
		ClipStatus = faces_.At( cnt ).ClipStatus;
		if ( !(ClipStatus&SMCLIP_DISPLAYOUT) && (ClipStatus&ClipValue) ) {
			if ( smRendMaterial[ faces_.At(cnt).Matrial ].MatFrame!=MaterialFrame ) 
				ReSwapMaterial( &smRendMaterial[ faces_.At(cnt).Matrial ] );
			//######################################################################################
			//작 성 자 : 오 영 석
			//if ( smRendMaterial[ faces_.At(cnt).Matrial ].TextureClip )
			//	AddRendFaceTextureClip( &faces_.At(cnt) );
			//######################################################################################
		}
	}

	int MatNum;

	for( cnt=0; cnt<nRendFace; cnt++ ) {
		ClipStatus = faces_.At( cnt ).ClipStatus;
		if ( !(ClipStatus&SMCLIP_DISPLAYOUT) ) {
						//메트리얼 별 렌더링 페이스 연결
						MatNum = faces_.At(cnt).Matrial; 
						rmat = &RendMatrial[ MatNum  ];

						//######################################################################################
						//작 성 자 : 오 영 석
						/*if ( faces_.At(cnt).ClipStatus&SMCLIP_TEXTURE && smRendMaterial[ MatNum ].TextureClip ) {

							//해당 메트리얼의 페이스카운터 증가
							rmat->TexClip_MatrialCounter ++;
							if ( !rmat->TexClip_LastLinkFace ) {
								//연결된 메트리얼이 없음
								rmat->TexClip_StartFace = &faces_.At(cnt);
								rmat->TexClip_LastLinkFace = &faces_.At(cnt);
								AddRendMaterialList( MatNum );
							}
							else {
								//기존 메트리얼 페이스와 연결
								rmat->TexClip_LastLinkFace->NexRendFace = &faces_.At(cnt);
								rmat->TexClip_LastLinkFace = &faces_.At(cnt);
							}

						}
						else*/
						//######################################################################################
						{

							//해당 메트리얼의 페이스카운터 증가
							rmat->MatrialCounter ++;
							if ( !rmat->LastLinkFace ) {
								//연결된 메트리얼이 없음
								rmat->StartFace = &faces_.At(cnt);
								rmat->LastLinkFace = &faces_.At(cnt);
								AddRendMaterialList( MatNum );
							}
							else {
								//기존 메트리얼 페이스와 연결
								rmat->LastLinkFace->NexRendFace = &faces_.At(cnt);
								rmat->LastLinkFace = &faces_.At(cnt);
							}
						}


						faces_.At( cnt ).lpRendVertex[0]->ClipStatus |= SMCLIP_DISPLAYIN;
						faces_.At( cnt ).lpRendVertex[1]->ClipStatus |= SMCLIP_DISPLAYIN;
						faces_.At( cnt ).lpRendVertex[2]->ClipStatus |= SMCLIP_DISPLAYIN;
		}
	}


	return TRUE;
}

// 버텍스를 2D좌표로 변환  
int ProjectedGeometry::GeomVertex2D( int ColorEffect )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::GeomVertex2D));
#endif

	//######################################################################################
	//작 성 자 : 오 영 석
	int				 cnt, z;
	smRENDVERTEX	*rv;

	if( ColorEffect == TRUE )
	{
		//색상 값 표현 여부
		for( cnt=0; cnt < nRendVertex; cnt++ )
		{
			rv = &vertices_.At( cnt );
			//클리핑에 해당하지 않는 버텍스는 2D좌표로 투시변환한다
			if ( rv->ClipStatus & SMCLIP_DISPLAYIN )
			{
				z = int( float(rv->tz) / fONE );
				DxProjectionWork( rv );

				//######################################################################################
				//작 성 자 : 오 영 석
				if( bApplyRendObjLight && nRendObjLight )
					SetDynamicObjLight( rv, z );
				//######################################################################################

				if ( nRendLight ) SetDynamicLight( rv , z );		// 다이나믹 라이트 설정
				AddLight( rv, Color_R , Color_G , Color_B, Color_A );
				SetRendColor( rv );

				SetColorZclip( rv , z);							// 원거리 색상값 변경
			}
		}
	}
	else
	{
		for( cnt=0; cnt < nRendVertex; cnt++ )
		{
			rv = &vertices_.At( cnt );
			//클리핑에 해당하지 않는 버텍스는 2D좌표로 투시변환한다
			if ( rv->ClipStatus & SMCLIP_DISPLAYIN )
			{
				z = int( float(rv->tz) / fONE );
				DxProjectionWork( rv );

				//######################################################################################
				//작 성 자 : 오 영 석
				if( bApplyRendObjLight && nRendObjLight )
					SetDynamicObjLight( rv, z );
				//######################################################################################

				if ( nRendLight ) SetDynamicLight( rv , z );		// 다이나믹 라이트 설정
				AddLight( rv, Color_R , Color_G , Color_B, Color_A );
				SetRendColor( rv );
			}
		}
	}	
	//######################################################################################


	/*	
	//////////////////////////////////////////////////////////////////////////////////////////////	
	int				cnt;
	int				x,y,z;
	float			fz;
	smRENDVERTEX	*rv;

	if ( ColorEffect==TRUE ) {
		//색상 값 표현 여부
		for( cnt=0;cnt<nRendVertex;cnt++ ) {
			rv = &vertices_.At( cnt );
			//클리핑에 해당하지 않는 버텍스는 2D좌표로 투시변환한다
			if ( rv->ClipStatus & SMCLIP_DISPLAYIN ) {
				x = rv->tx ;
				y = rv->ty ;
				z = rv->tz ;
				fz = (float)z/fONE;

				rv->xy[0] = MidX + ( (float)( x * viewdistZ ))/ (float)z ;			// 2D X
				rv->xy[1] = MidY - ( (float)( y * viewdistZ ))/ (float)z ;			// 2D Y

				z >>= FLOATNS;
				rv->zb = smConvZ3D( fz );						// Z Buffer Depth
				rv->rhw = 1/fz;									// RHW

				//######################################################################################
				//작 성 자 : 오 영 석
				if( bApplyRendObjLight && nRendObjLight )
					SetDynamicObjLight( rv, z );
				//######################################################################################

				if ( nRendLight ) SetDynamicLight( rv , z );		// 다이나믹 라이트 설정
				AddLight( rv, Color_R , Color_G , Color_B, Color_A );
				SetRendColor( rv );

				SetColorZclip( rv , z);							// 원거리 색상값 변경

			}
		}
	}
	else {
		for( cnt=0;cnt<nRendVertex;cnt++ ) {
			rv = &vertices_.At( cnt );
			//클리핑에 해당하지 않는 버텍스는 2D좌표로 투시변환한다
			if ( rv->ClipStatus & SMCLIP_DISPLAYIN ) {
				x = rv->tx ;
				y = rv->ty ;
				z = rv->tz ;
				fz = (float)z/fONE;

				rv->xy[0] = MidX + ( (float)( x * viewdistZ ))/ (float)z ;			// 2D X
				rv->xy[1] = MidY - ( (float)( y * viewdistZ ))/ (float)z ;			// 2D Y

				z >>= FLOATNS;
				rv->zb = smConvZ3D( fz );								// Z Buffer Depth
				rv->rhw = 1/fz;											// RHW

				//######################################################################################
				//작 성 자 : 오 영 석
				if( bApplyRendObjLight && nRendObjLight )
					SetDynamicObjLight( rv, z );
				//######################################################################################

				if ( nRendLight ) SetDynamicLight( rv , z );		// 다이나믹 라이트 설정
				AddLight( rv, Color_R , Color_G , Color_B, Color_A );
				SetRendColor( rv );

			}
		}
	}
	//////////////////////////////////////////////////////////////////////////////////////////////
	*/
	

	return TRUE;
}

// 윈쪽을 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipLeft( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		x1 , x2;
	int		z1 , z2;
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;


	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	x1 = t1->tx   ;
	z1 = -PerspectiveWidthBoundary(x1);
	x2 = t2->tx   ;
	z2 = -PerspectiveWidthBoundary(x2);

	s1 = abs( t1->tz - z1 );
	s2 = abs( t2->tz - z2 );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = -PerspectiveWidthBoundary(x);

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

/*
	x = t1->tx + (int)( ( (double)( t2->tx - t1->tx ) * fMult ));
	y = t1->ty + (int)( ( (double)( t2->ty - t1->ty ) * fMult ));
	z = -PerspectiveWidthBoundary(x);
*/

	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################

}

// 윈쪽을 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipRight( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		x1 , x2;
	int		z1 , z2;
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;


	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	x1 = t1->tx   ;
	z1 = PerspectiveWidthBoundary(x1);
	x2 = t2->tx   ;
	z2 = PerspectiveWidthBoundary(x2);

	s1 = abs( t1->tz - z1 );
	s2 = abs( t2->tz - z2 );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = PerspectiveWidthBoundary(x);

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT) );
	}

/*
	x = t1->tx + ( ( (double)( t2->tx - t1->tx ) * fMult ) );
	y = t1->ty + ( ( (double)( t2->ty - t1->ty ) * fMult ) );
	z = PerspectiveWidthBoundary(x);
*/

	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################
}
	
// 아래쪽 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipBottom( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		y1 , y2;
	int		z1 , z2;
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;



	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	y1 = t1->ty   ;
	z1 = -PerspectiveHeightBoundary( y1, SMMULT_PERSPECTIVE_HEIGHT );
	y2 = t2->ty   ;
	z2 = -PerspectiveHeightBoundary( y2, SMMULT_PERSPECTIVE_HEIGHT );

	s1 = abs( t1->tz - z1 );
	s2 = abs( t2->tz - z2 );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
//	Mult  = (int)( fMult * fONE );
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = PerspectiveHeightBoundary( -static_cast<std::int64_t>(y), SMMULT_PERSPECTIVE_HEIGHT );

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

/*
	x = t1->tx + (int)( ( (double)( t2->tx - t1->tx ) * fMult )  );
	y = t1->ty + (int)( ( (double)( t2->ty - t1->ty ) * fMult )  );
	z = ((-y) * SMMULT_PERSPECTIVE_HEIGHT ) >> FLOATNS;
*/


	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################
}

// 위쪽 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipTop( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		y1 , y2;
	int		z1 , z2;
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;



	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	y1 = t1->ty   ;
	z1 = PerspectiveHeightBoundary( y1, SMMULT_PERSPECTIVE_HEIGHT );
	y2 = t2->ty   ;
	z2 = PerspectiveHeightBoundary( y2, SMMULT_PERSPECTIVE_HEIGHT );

	s1 = abs( t1->tz - z1 );
	s2 = abs( t2->tz - z2 );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
//	Mult  = (int)( fMult * fONE );
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = PerspectiveHeightBoundary( y, SMMULT_PERSPECTIVE_HEIGHT );

/*
	x = t1->tx + (int)( ( (double)( t2->tx - t1->tx ) * fMult ) );
	y = t1->ty + (int)( ( (double)( t2->ty - t1->ty ) * fMult ) );
	z = y<<SMSHIFT_PERSPECTIVE_WIDTH;
	z = ( y * SMMULT_PERSPECTIVE_HEIGHT ) >> FLOATNS;
*/

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################
}

// Z NEAR 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipNearZ( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;



	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	s1 = abs( t1->tz - SMFLOAT_DIST_NEARZ );
	s2 = abs( t2->tz - SMFLOAT_DIST_NEARZ );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
//	Mult  = (int)( fMult * fONE );
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = SMFLOAT_DIST_NEARZ;

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################
}

// Z FAR 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipFarZ( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;


	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	s1 = abs( t1->tz - SMFLOAT_DIST_FARZ );
	s2 = abs( t2->tz - SMFLOAT_DIST_FARZ );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = SMFLOAT_DIST_FARZ;

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

	*fMultPoint = fMult;

	//######################################################################################
	//작 성 자 : 오 영 석
	// 교점의 버텍스를 렌더링 버텍스에 추가
	//return AddRendVertex ( x, y, z, sCol );
	int nx = t2->nx - t2->tx;
	int ny = t2->ny - t2->ty;
	int nz = t2->nz - t2->tz;
	return AddRendVertex ( x, y, z, sCol, x+nx, y+ny, z+nz );
	//######################################################################################
}

// TEXTURE 클리핑점을 구하여 렌더링 버텍스에 추가한다 ( fMultPoint 교점 좌표를 구하기 위한 방정식의 값  ) 
smRENDVERTEX * ProjectedGeometry::AddRendVertex_ClipTexture( smRENDFACE *rendface , int a, int b , float *fMultPoint )
{
	int		s1 , s2;
	float	fMult;
	int		Mult;
	int		cnt;

	int		x,y,z;
	short	sCol[4];

	smRENDVERTEX *t1;
	smRENDVERTEX *t2;



	// 45도 각의 선분과 만나는 점을 방정식을 통하여 구함 
	t1 = rendface->lpRendVertex[a];
	t2 = rendface->lpRendVertex[b];

	s1 = abs( t1->tz - SMFLOAT_DIST_TEXCLIP );
	s2 = abs( t2->tz - SMFLOAT_DIST_TEXCLIP );

	// 방정식을 통해 구한 교점의 값
	fMult = (float)((1/((double)(s2 + s1)))*(double)s1);
	Mult  = (int)( fMult * smCLIP_DETAIL );

	// 교점의 좌표 
	x = t1->tx + static_cast<int>( ( static_cast<std::int64_t>( t2->tx - t1->tx ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	y = t1->ty + static_cast<int>( ( static_cast<std::int64_t>( t2->ty - t1->ty ) * Mult ) >> smCLIP_DETAIL_SHIFT );
	z = SMFLOAT_DIST_TEXCLIP;

	// 교점의 색상값 
	for( cnt=0;cnt<4;cnt++ ) {
		sCol[cnt] = (short)((int)t1->sLight[cnt] + (( ( (int)t2->sLight[cnt] - (int)t1->sLight[cnt] ) * Mult )>>smCLIP_DETAIL_SHIFT ) );
	}

	*fMultPoint = fMult;

	// 교점의 버텍스를 렌더링 버텍스에 추가
	return AddRendVertex ( x, y, z, sCol );

}

// D3D 렌더링을 위한 버퍼값 설정
int ProjectedGeometry::BuildProjectedVertices(std::vector<ProjectedMeshVertex>& output,
    int material, bool textureClip, ColorMode colorMode, const short* blink)
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::BuildVertices));
#endif
    output.clear();
    if(material < 0 || material >= MATRIAL_MAX || (colorMode == ColorMode::Blink && !blink))
        return 0;
    const auto& list = RendMatrial[material];
    const auto* face = textureClip ? list.TexClip_StartFace : list.StartFace;
    const int count = textureClip ? list.TexClip_MatrialCounter : list.MatrialCounter;
    if(!ValidFaceCount(count)) return 0;
    output.reserve(static_cast<std::size_t>(count) * 3);

    // The slow-scroll stage updates the phase used by all subsequent stages,
    // corners and faces of this material. This is an authored effect contract.
    float phase = static_cast<float>((RendStatTime >> 6) & 0xff) / 256;
    for(int index = 0; index < count; ++index)
    {
        if(!face)
        {
            output.clear();
            return 0;
        }
        if(!(face->ClipStatus & SMCLIP_DISPLAYOUT))
        {
            for(int corner = 0; corner < 3; ++corner)
            {
                const auto* source = face->lpRendVertex[corner];
                if(!source)
                {
                    output.clear();
                    return 0;
                }
                auto& vertex = output.emplace_back();
                vertex.sx = source->xy[0];
                vertex.sy = source->xy[1];
                vertex.sz = source->zb;
                vertex.rhw = source->rhw;
                std::memcpy(&vertex.color, source->bCol, sizeof(vertex.color));
                std::memcpy(&vertex.specular, source->bSpe, sizeof(vertex.specular));
                if(colorMode == ColorMode::Unlit)
                {
                    vertex.color |= 0x00ffffffu;
                    vertex.specular = 0;
                }
                else if(RendAlphaFlag && source->tz > static_cast<std::int64_t>(ccDistZMin) * fONE)
                {
                    const auto alpha = source->bCol[3] / 2 + source->bCol[3] / 3;
                    const auto specularAlpha = source->bSpe[3] / 2 + source->bSpe[3] / 3;
                    vertex.color = (vertex.color & 0x00ffffffu) | (std::uint32_t(alpha) << 24);
                    vertex.specular = (vertex.specular & 0x00ffffffu) | (std::uint32_t(specularAlpha) << 24);
                }
                else if(colorMode == ColorMode::Blink)
                {
                    BYTE color[4], specular[4];
                    if(SetBlinkColorVertex(source, blink, color, specular))
                    {
                        std::memcpy(&vertex.color, color, sizeof(vertex.color));
                        std::memcpy(&vertex.specular, specular, sizeof(vertex.specular));
                    }
                }

                const auto* link = face->lpTexLink;
                for(int stage = 0; stage < 8; ++stage)
                {
                    if(!link && stage == 1 && colorMode != ColorMode::Blink && s_lpItem2PassTexHandle)
                        link = face->lpTexLink;
                    if(!link) break;
                    const int form = TextureFormState[stage];
                    auto& uv = vertex.uv[stage];
                    switch(form)
                    {
                    case smTEXSTATE_FS_NONE:
                    case smTEXSTATE_FS_FORMX:
                    case smTEXSTATE_FS_FORMY:
                    case smTEXSTATE_FS_FORMZ:
                        uv[0] = link->u[corner];
                        uv[1] = link->v[corner];
                        break;
                    case smTEXSTATE_FS_SCROLL:
                        uv[0] = link->u[corner] + phase;
                        uv[1] = link->v[corner];
                        break;
                    case smTEXSTATE_FS_REFLEX:
                        if(colorMode == ColorMode::Blink)
                        {
                            uv[0] = link->u[corner] + float(source->tx >> 1) / 65536;
                            uv[1] = link->v[corner] + float(source->ty >> 2) / 65536;
                        }
                        else
                        {
                            float ex = float(source->tx) / fONE;
                            float ey = float(source->ty) / fONE;
                            float ez = float(source->tz) / fONE;
                            const float length = float(sqrt(ex * ex + ey * ey + ez * ez));
                            ex /= length;
                            ey /= length;
                            ez /= length;
                            const float nx = float(source->nx - source->tx) / 32767.f;
                            const float ny = float(source->ny - source->ty) / 32767.f;
                            const float nz = float(source->nz - source->tz) / 32767.f;
                            const float dot = ex * nx + ey * ny + ez * nz;
                            uv[0] = (ex - dot * nx * 2) * .5f + .5f;
                            uv[1] = -(ey - dot * ny * 2) * .5f + .5f;
                        }
                        break;
                    default:
                        if(form >= smTEXSTATE_FS_SCROLL2 && form <= smTEXSTATE_FS_SCROLL10)
                        {
                            uv[0] = link->u[corner] + phase * (form - (smTEXSTATE_FS_SCROLL2 - 2));
                            uv[1] = link->v[corner];
                        }
                        else if(form >= smTEXSTATE_FS_SCROLLSLOW1 && form <= smTEXSTATE_FS_SCROLLSLOW4)
                        {
                            const int mask = 0xffff >> (smTEXSTATE_FS_SCROLLSLOW4 - form + 4);
                            phase = float((RendStatTime >> 6) & mask) / float(mask);
                            uv[0] = link->u[corner] + phase;
                            uv[1] = link->v[corner];
                        }
                        break;
                    }
                    link = link->NextTex;
                }
            }
        }
        face = face->NexRendFace;
    }
    return static_cast<int>(output.size());
}

int ProjectedGeometry::ConfigureItemOverlayMaterial( Priston::Render::EffectMaterial *lpMaterial )
{
	renderDevice.SetProjectedOutline(false);
	DWORD cnt;
	int	MapOpacity;
	int MapDualRend;

	MapOpacity = 0;
	MapDualRend = 0;
	
	if( lpMaterial->TextureType == SMTEX_TYPE_MULTIMIX )
	{
		//
		for( cnt=0; cnt < 2; cnt++ )
		{
			//
			if( cnt == 0 )
                TextureFormState[cnt] = lpMaterial->TextureFormState[cnt];
			else // if( cnt == 1 )
				TextureFormState[cnt] = s_Item2PassTexFormState;

			//
			renderDevice.SetTextureCoordinate(cnt, cnt);

			if( cnt == 0 )
				renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate);
			else // if( cnt == 1 )				
				renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Add);



			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);

			//
			if( cnt == 0 )
				renderDevice.SetTexture(cnt, lpMaterial->smTexture[cnt]);
			else // if( cnt == 1 )
				renderDevice.SetTexture(cnt, s_lpItem2PassTexHandle);

			//
			if( cnt == 0 )
			{
				if( lpMaterial->smTexture[cnt]->MapOpacity )
					MapOpacity += lpMaterial->smTexture[cnt]->MapOpacity;
			}
		}

		//
		for( cnt=2; cnt < 8; cnt++ )
		{
			renderDevice.SetTextureCoordinate(cnt, 0);

			renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);


			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Point);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Point);

			renderDevice.SetTexture(cnt, 0);
		}		
	}
	else
	{
		for( cnt=0; cnt < 8; cnt++ )
		{
			renderDevice.SetTextureCoordinate(cnt, 0);

			renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);


			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Point);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Point);

			renderDevice.SetTexture(cnt, 0);
		}
	}


	switch( lpMaterial->BlendType )
	{
	case SMMAT_BLEND_NONE:
		renderDevice.SetBlendEnabled(FALSE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
		break;
	case SMMAT_BLEND_ALPHA:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		break;
	case SMMAT_BLEND_COLOR:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
		break;

	case SMMAT_BLEND_ADDCOLOR:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
		break;

	case SMMAT_BLEND_SHADOW:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::SourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
		break;

	case SMMAT_BLEND_LAMP:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		break;

	case SMMAT_BLEND_INVSHADOW:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
		break;

	}

	if ( lpMaterial->TwoSide ) 
		renderDevice.SetCullMode(Priston::Render::CullMode::None);
	else 
		renderDevice.SetCullMode(Priston::Render::CullMode::Back);

	if ( MapOpacity ) {
		renderDevice.SetAlphaTestEnabled(TRUE);
		renderDevice.SetAlphaReference(AlphaTestDepth);
	}
	else {
		renderDevice.SetAlphaTestEnabled(FALSE);
	}

	if ( ZWriteAuto ) {
		if ( lpMaterial->Transparency>0.2f )
			renderDevice.SetDepthWriteEnabled(FALSE);
		else
			renderDevice.SetDepthWriteEnabled(TRUE);
	}


	return MapDualRend;
}

// D3D렌더링 속성 설정 
int ProjectedGeometry::ConfigureProjectedMaterial( Priston::Render::EffectMaterial *lpMaterial , int TexClip )
{
	renderDevice.SetProjectedOutline(false);
	DWORD cnt;
	int	MapOpacity;
	int MapDualRend;

	MapOpacity = 0;
	MapDualRend = 0;

	switch( lpMaterial->TextureType ) {
	case SMTEX_TYPE_MULTIMIX:
		for( cnt=0;cnt<lpMaterial->TextureCounter;cnt++ ) {

			TextureFormState[cnt] = lpMaterial->TextureFormState[cnt];

			renderDevice.SetTextureCoordinate(cnt, cnt);

			if ( lpMaterial->TextureStageState[cnt] )
				renderDevice.SetMaterialLayer(cnt, Priston::Render::DecodeAssetTextureOperation(lpMaterial->TextureStageState[cnt]), lpMaterial->TextureStageState[cnt] != 1);
			else
				renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate);



			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);

			if ( TexClip==TRUE && lpMaterial->smTexture[cnt] ) 
				renderDevice.SetTexture(cnt, lpMaterial->smTexture[cnt]);
			else
				renderDevice.SetTexture(cnt, lpMaterial->smTexture[cnt]);

			if ( lpMaterial->smTexture[cnt]->MapOpacity ) {
				MapOpacity += lpMaterial->smTexture[cnt]->MapOpacity;
				if ( cnt>0 ) {
					renderDevice.SetTexture(cnt, 0);
					MapDualRend = TRUE;
				}
			}
		}

		for( cnt=lpMaterial->TextureCounter; cnt<8; cnt++ ) {
			
			renderDevice.SetTextureCoordinate(cnt, 0);

			
			renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);


			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Point);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Point);

			renderDevice.SetTexture(cnt, 0);
		}

		break;

	case SMTEX_TYPE_ANIMATION:

		cnt = 0;

		renderDevice.SetTextureCoordinate(cnt, cnt);

		renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate);


		renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Linear);
		renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Linear);

		if ( lpMaterial->AnimationFrame==SMTEX_AUTOANIMATION )
			cnt = (RendStatTime>>lpMaterial->Shift_FrameSpeed)&lpMaterial->FrameMask;
		else
			cnt = lpMaterial->AnimationFrame;
		// A frame the effect script names beyond its loaded images shows the first.
		if ( cnt<0 || cnt>=static_cast<int>(std::min<DWORD>(lpMaterial->AnimTexCounter, 32)) || !lpMaterial->smAnimTexture[cnt] )
			cnt = 0;

		renderDevice.SetTexture(0, lpMaterial->smAnimTexture[cnt]);
		MapOpacity += lpMaterial->smAnimTexture[cnt]->MapOpacity;

		for( cnt=1; cnt<8; cnt++ )
		{
			renderDevice.SetTextureCoordinate(cnt, 0);


			renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);


			renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Point);
			renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Point);

			renderDevice.SetTexture(cnt, 0);
		}


		break;
	}


	switch( lpMaterial->BlendType )
	{
	case SMMAT_BLEND_NONE:
		renderDevice.SetBlendEnabled(FALSE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
		break;
	case SMMAT_BLEND_ALPHA:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		break;
	case SMMAT_BLEND_COLOR:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
		break;

	case SMMAT_BLEND_ADDCOLOR:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
		break;

	case SMMAT_BLEND_SHADOW:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::SourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
		break;

	case SMMAT_BLEND_LAMP:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
		break;

	case SMMAT_BLEND_INVSHADOW:
		renderDevice.SetBlendEnabled(TRUE);
		renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
		renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
		break;

	}




	if ( lpMaterial->TwoSide ) 
		renderDevice.SetCullMode(Priston::Render::CullMode::None);
	else 
		renderDevice.SetCullMode(Priston::Render::CullMode::Back);

	if ( MapOpacity ) {
		renderDevice.SetAlphaTestEnabled(TRUE);
		renderDevice.SetAlphaReference(AlphaTestDepth);
	}
	else {
		renderDevice.SetAlphaTestEnabled(FALSE);
	}

	if ( ZWriteAuto ) {
		if ( lpMaterial->Transparency>0.2f )
			renderDevice.SetDepthWriteEnabled(FALSE);
		else
			renderDevice.SetDepthWriteEnabled(TRUE);
	}


	return MapDualRend;
}


// D3D렌더링 속성 설정 알파만 설정
int ProjectedGeometry::ConfigureProjectedOpacity( Priston::Render::EffectMaterial *lpMaterial , int TexClip )
{
	renderDevice.SetProjectedOutline(false);
	DWORD cnt;
	DWORD MapCnt;

	MapCnt = 0;

	for( cnt=0;cnt<lpMaterial->TextureCounter;cnt++ )
	{
			if ( lpMaterial->smTexture[cnt]->MapOpacity )
			{
				renderDevice.SetTextureCoordinate(MapCnt, cnt);

				renderDevice.SetMaterialLayer(MapCnt, Priston::Render::TextureOperation::Modulate);

	
				renderDevice.SetTextureMinFilter(MapCnt, Priston::Render::UiSamplingMode::Linear);
				renderDevice.SetTextureMagFilter(MapCnt, Priston::Render::UiSamplingMode::Linear);

				if ( TexClip==TRUE && lpMaterial->smTexture[cnt] )
					renderDevice.SetTexture(MapCnt, lpMaterial->smTexture[cnt]);
				else
					renderDevice.SetTexture(MapCnt, lpMaterial->smTexture[cnt]);

				MapCnt++;

				break;
			}

	}

	for( cnt=MapCnt; cnt<8; cnt++ ) {
			
		renderDevice.SetTextureCoordinate(cnt, 0);

			
		renderDevice.SetMaterialLayer(cnt, Priston::Render::TextureOperation::Modulate, false);


		renderDevice.SetTextureMinFilter(cnt, Priston::Render::UiSamplingMode::Point);
		renderDevice.SetTextureMagFilter(cnt, Priston::Render::UiSamplingMode::Point);

		renderDevice.SetTexture(cnt, 0);
	}


	//알파블렌딩 설정
	renderDevice.SetBlendEnabled(TRUE);
	renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
	renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);

	if ( lpMaterial->TwoSide ) 
		renderDevice.SetCullMode(Priston::Render::CullMode::None);
	else 
		renderDevice.SetCullMode(Priston::Render::CullMode::Back);
/*
	if ( MapOpacity ) {
		renderDevice.SetAlphaTestEnabled(TRUE);
		renderDevice.SetAlphaReference(AlphaTestDepth);
	}
	else {
		renderDevice.SetAlphaTestEnabled(FALSE);
	}
*/
	renderDevice.SetAlphaTestEnabled(FALSE);

	return TRUE;
}

//메트리얼 블록을 D3D로 렌더링
int ProjectedGeometry::RenderD3D( int MatNum )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::RenderMaterial));
#endif
	int rendcnt = 0;

	if ( smRendMaterial[MatNum].TextureCounter==0 && smRendMaterial[MatNum].AnimTexCounter==0 ) 
		return FALSE;

	short sColors[4] = {0,};
	if( smRendMaterial[MatNum].UseState & sMATS_SCRIPT_BLINK_COLOR )
		SetBlinkColor( sColors, smRendMaterial[MatNum].Diffuse, smRendMaterial[MatNum].WindMeshBottom );

	//일반 메트리얼의 페이스 그리기
	if ( RendMatrial[MatNum].MatrialCounter )
	{


		if( s_lpItem2PassTexHandle )
		{
            RendAlphaFlag = ConfigureItemOverlayMaterial( &smRendMaterial[ MatNum ] );	//메트리얼로 렌더링 설정

		}
		else
		{
			RendAlphaFlag = ConfigureProjectedMaterial(&smRendMaterial[MatNum], FALSE);		//메트리얼로 렌더링 설정
		}

		if ( smRendMaterial[MatNum].SelfIllum!=0 )
			rendcnt = BuildProjectedVertices(projectedVertices_, MatNum, FALSE, ColorMode::Unlit);		//드로윙 버퍼 설정
		else if( smRendMaterial[MatNum].UseState & sMATS_SCRIPT_BLINK_COLOR )
			rendcnt = BuildProjectedVertices(projectedVertices_, MatNum, FALSE, ColorMode::Blink, sColors); //드로윙 버퍼 설정
		else
			rendcnt = BuildProjectedVertices( projectedVertices_ , MatNum , FALSE );		//드로윙 버퍼 설정

		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleList, projectedVertices_.data(), rendcnt, projectedVertices_.size());
		//######################################################################################

		if ( RendAlphaFlag ) 
		{
			//알파 합성 메트리얼일 경우 알파만 다시 렌더링
			ConfigureProjectedOpacity( &smRendMaterial[MatNum] , FALSE );
			renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleList, projectedVertices_.data(), rendcnt, projectedVertices_.size());

		}
	}

	//텍스쳐 클리핑된 큰 텍스쳐 페이스 그리기 
	if ( RendMatrial[MatNum].TexClip_MatrialCounter )
	{
		RendAlphaFlag = ConfigureProjectedMaterial( &smRendMaterial[MatNum] , TRUE );				//메트리얼로 렌더링 설정
		//if ( RendAlphaFlag ) ConfigureProjectedOpacity( &smRendMaterial[MatNum] , TRUE );
		if ( smRendMaterial[MatNum].SelfIllum!=0 )
			rendcnt = BuildProjectedVertices(projectedVertices_, MatNum, TRUE, ColorMode::Unlit);		//드로윙 버퍼 설정
		//######################################################################################
		// 작 성 자 : 오 영 석
		else if( smRendMaterial[MatNum].UseState & sMATS_SCRIPT_BLINK_COLOR )
			rendcnt = BuildProjectedVertices(projectedVertices_, MatNum, TRUE, ColorMode::Blink, sColors); //드로윙 버퍼 설정
		else
			rendcnt = BuildProjectedVertices( projectedVertices_ , MatNum , TRUE );		//드로윙 버퍼 설정
		//######################################################################################

		renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleList, projectedVertices_.data(), rendcnt, projectedVertices_.size());

		if ( RendAlphaFlag ) 
		{
			//알파 합성 메트리얼일 경우 알파만 다시 렌더링
			ConfigureProjectedOpacity( &smRendMaterial[MatNum] , TRUE );
			renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleList, projectedVertices_.data(), rendcnt, projectedVertices_.size());
		}
	}

	return rendcnt;
}

// D3D로 렌더링
int ProjectedGeometry::RenderD3D()
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::Render));
#endif
	int cnt;
	int TotalRendCnt;
	int	MatCnt;

	int	RendLatterCount;
	int	RendLatterBuff[1024];

	RendLatterCount = 0;

	if (DeviceRendMode)
		renderDevice.BeginScene();

	TotalRendCnt = 0;

	if( isRenderOutLine > 0 )
		TotalRendCnt += RenderD3D_OutLine();

	//메트리얼 별로 렌더링 및 드로윙
	for( cnt=0;cnt<RMatListCnt;cnt++ )
	{
		MatCnt = RendMatrialList[cnt];
		if ( (smRendMaterial[MatCnt].MeshState&sMATS_SCRIPT_RENDLATTER)==0 ) 
		{
			TotalRendCnt += RenderD3D( MatCnt );
		}
		else 
		{
			if ( RendLatterCount<1024 )
				RendLatterBuff[RendLatterCount++]=MatCnt;
			else
				TotalRendCnt+= RenderD3D( MatCnt );
		}
	}

	//메트리얼 별로 렌더링 및 드로윙
	for( cnt=RMatListRearCnt+1;cnt<nMaterial;cnt++ )
	{
		MatCnt = RendMatrialList[cnt];
		if ( (smRendMaterial[MatCnt].MeshState & sMATS_SCRIPT_RENDLATTER) == 0 ) 
		{
			TotalRendCnt+= RenderD3D( MatCnt );
		}
		else
		{
			if ( RendLatterCount<1024 )
				RendLatterBuff[RendLatterCount++]=MatCnt;
			else
				TotalRendCnt+= RenderD3D( MatCnt );
		}
	}

	//나중에 렌더링 하도록 설정된 메트리얼만 따로 모아 드로윙
	for( cnt=0;cnt<RendLatterCount;cnt++ )
	{
		TotalRendCnt+= RenderD3D( RendLatterBuff[cnt] );
	}

	if (DeviceRendMode) renderDevice.EndScene();

	if ( ZWriteAuto )
		renderDevice.SetDepthWriteEnabled(TRUE);

	return TotalRendCnt;
}

//렌더링용 라이트 벡터
void smSetRendLightVect( int x, int y, int z )
{
	pAuthoredLight.x = x;
	pAuthoredLight.y = y;
	pAuthoredLight.z = z;
	pLight = pAuthoredLight;
}

void smGetRendLightVect( POINT3D *light )
{
	if(light)
		*light = pLight;
}

void smGetAuthoredRendLightVect( POINT3D *light )
{
	if(light)
		*light = pAuthoredLight;
}

void smSetRuntimeRendLightVect( int x, int y, int z )
{
	pLight.x = x;
	pLight.y = y;
	pLight.z = z;
}

// 작 성 자 : 오 영 석
void ProjectedGeometry::SetD3D_OutLine( int isSet, int Dist, float fsetX, float fsetY, DWORD Color )
{
	isRenderOutLine = isSet;
	if( isRenderOutLine <= 0 )
		return;

	if( Dist < 300 )
        fOutLineRatio = 1.f;
    else if( Dist < 1300 )
		fOutLineRatio = 1.f - float(Dist - 300) / 1000.f;
	else
		fOutLineRatio = 0.f;

	fOutLineX    = fsetX;
	fOutLineY    = fsetY;
	OutLineColor = Color;
}

// 작 성 자 : 오 영 석
int ProjectedGeometry::RenderD3D_OutLine(void)
{
	Priston::Render::EffectMaterial *lpMaterial;
	int MatNum, cnt, TotalRendCnt = 0;

	//
	renderDevice.SetProjectedOutline(true, OutLineColor);
	renderDevice.SetTextureCoordinate(0, 0);
	renderDevice.SetMaterialLayer(0, Priston::Render::TextureOperation::Modulate);

	renderDevice.SetTexture(1, NULL);
	renderDevice.SetTextureCoordinate(1, 0);
	renderDevice.SetMaterialLayer(1, Priston::Render::TextureOperation::Modulate, false);
	renderDevice.SetTextureMinFilter(0, Priston::Render::UiSamplingMode::Point);
	renderDevice.SetTextureMagFilter(0, Priston::Render::UiSamplingMode::Point);
	renderDevice.SetTextureMinFilter(1, Priston::Render::UiSamplingMode::Point);
	renderDevice.SetTextureMagFilter(1, Priston::Render::UiSamplingMode::Point);

	//메트리얼 별로 렌더링 및 드로윙
	for( cnt=0; cnt < RMatListCnt; cnt++ )
	{
		MatNum	   = RendMatrialList[ cnt ];
		lpMaterial = &smRendMaterial[ MatNum ];
		
		if( lpMaterial->TwoSide ) 
			renderDevice.SetCullMode(Priston::Render::CullMode::None);
		else 
			renderDevice.SetCullMode(Priston::Render::CullMode::Back);

		if( lpMaterial->smTexture[0] )
		{
			renderDevice.SetTexture(0, lpMaterial->smTexture[0]);

			if( lpMaterial->smTexture[0]->MapOpacity )
			{
				renderDevice.SetAlphaTestEnabled(TRUE);
				renderDevice.SetAlphaReference(AlphaTestDepth);
			}
			else
			{
				renderDevice.SetAlphaTestEnabled(FALSE);
			}
		}

		switch( lpMaterial->BlendType )
		{
		case SMMAT_BLEND_NONE:
			renderDevice.SetBlendEnabled(FALSE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_ALPHA:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
			break;
		case SMMAT_BLEND_COLOR:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
			break;
		case SMMAT_BLEND_ADDCOLOR:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_SHADOW:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::SourceColor);
			break;
		case SMMAT_BLEND_LAMP:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_INVSHADOW:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
			break;
		}

		TotalRendCnt += RenderD3D_OutLine( MatNum );
	}

	//메트리얼 별로 렌더링 및 드로윙
	for( cnt=RMatListRearCnt+1; cnt < nMaterial; cnt++ )
	{
		MatNum	   = RendMatrialList[ cnt ];
		lpMaterial = &smRendMaterial[ MatNum ];

		if( lpMaterial->TwoSide ) 
			renderDevice.SetCullMode(Priston::Render::CullMode::None);
		else 
			renderDevice.SetCullMode(Priston::Render::CullMode::Back);

		if( lpMaterial->smTexture[0] )
		{
			renderDevice.SetTexture(0, lpMaterial->smTexture[0]);

			if( lpMaterial->smTexture[0]->MapOpacity )
			{
				renderDevice.SetAlphaTestEnabled(TRUE);
				renderDevice.SetAlphaReference(AlphaTestDepth);
			}
			else
			{
				renderDevice.SetAlphaTestEnabled(FALSE);
			}
		}

		switch( lpMaterial->BlendType )
		{
		case SMMAT_BLEND_NONE:
			renderDevice.SetBlendEnabled(FALSE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::One);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_ALPHA:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
			break;
		case SMMAT_BLEND_COLOR:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
			break;
		case SMMAT_BLEND_ADDCOLOR:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceColor);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_SHADOW:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::SourceColor);
			break;
		case SMMAT_BLEND_LAMP:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::One);
			break;
		case SMMAT_BLEND_INVSHADOW:
			renderDevice.SetBlendEnabled(TRUE);
			renderDevice.SetSourceBlend(Priston::Render::BlendFactor::Zero);
			renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceColor);
			break;
		}

		TotalRendCnt += RenderD3D_OutLine( MatNum );
	}

	return TotalRendCnt;
}

// 작 성 자 : 오 영 석
int ProjectedGeometry::RenderD3D_OutLine( int MatNum )
{
    projectedVertices_.clear();
    if(MatNum < 0 || MatNum >= MATRIAL_MAX || MatNum >= nMaterial || !smRendMaterial)
        return 0;
    const auto& material = smRendMaterial[MatNum];
    if(material.TextureCounter == 0 && material.AnimTexCounter == 0)
        return 0;
    const auto& list = RendMatrial[MatNum];
    if(!ValidFaceCount(list.MatrialCounter)) return 0;
    projectedVertices_.reserve(static_cast<std::size_t>(list.MatrialCounter) * 3);
    const auto* face = list.StartFace;
    for(DWORD index = 0; index < list.MatrialCounter; ++index)
    {
        if(!face)
        {
            projectedVertices_.clear();
            return 0;
        }
        if(!(face->ClipStatus & SMCLIP_DISPLAYOUT))
        {
            const auto* link = face->lpTexLink;
            if(!link)
            {
                projectedVertices_.clear();
                return 0;
            }
            for(int corner = 0; corner < 3; ++corner)
            {
                const auto* source = face->lpRendVertex[corner];
                if(!source)
                {
                    projectedVertices_.clear();
                    return 0;
                }
                auto& vertex = projectedVertices_.emplace_back();
                vertex.sx = source->xy[0] + fOutLineX * fOutLineRatio;
                vertex.sy = source->xy[1] + fOutLineY * fOutLineRatio;
                vertex.sz = source->zb + source->rhw / 2.f;
                vertex.rhw = source->rhw;
                std::memcpy(&vertex.color, source->bCol, sizeof(vertex.color));
                if(material.SelfIllum != 0)
                    vertex.color |= 0x00ffffffu;
                else if(RendAlphaFlag && source->tz > static_cast<std::int64_t>(ccDistZMin) * fONE)
                {
                    const auto alpha = source->bCol[3] / 2 + source->bCol[3] / 3;
                    vertex.color = (vertex.color & 0x00ffffffu) | (std::uint32_t(alpha) << 24);
                }
                // Outlines use only the authored base UV, without the surface
                // scroll/reflection transforms or specular contribution.
                vertex.uv[0][0] = link->u[corner];
                vertex.uv[0][1] = link->v[corner];
            }
        }
        face = face->NexRendFace;
    }
    const auto count = projectedVertices_.size();
    if(count != 0)
        renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleList,
            projectedVertices_.data(), count, count);
    return static_cast<int>(count);
}

//페이스에 해당하는 높이를 구한다
int smGetPolyHeight( POINT3D *p1 , POINT3D *p2 , POINT3D *p3 , int x, int z );

//2d 좌표가 포함된 렌더링된 페이스를 찾는다
int ProjectedGeometry::FindRenderFace2D( smRENDFACE **lpRendFace , int x, int y )
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    Priston::Render::Profiling::CpuDurationScope profile(
        Priston::Render::Profiling::ProjectedCpuSample(Priston::Render::Profiling::ProjectedCpuSection::Picking));
#endif
	int cnt,vcnt;
	POINT3D lpVertex2D[3];
	int z;

	smRENDFACE *lpLastRendFace = 0;
	int			LastDepthZ = 65536;
	//int			Mat;

//smMaterial[ face->Vertex[3] ].MeshState & SMMAT_STAT_CHECK_FACE

	for(cnt=0;cnt<nRendFace;cnt++) {
		//Mat = smMaterial[ faces_.At(cnt).Matrial ].MeshState & SMMAT_STAT_CHECK_FACE;
		if ( (faces_.At(cnt).ClipStatus&SMCLIP_DISPLAYOUT)==0 ) {//&& Mat) {
			for( vcnt=0;vcnt<3;vcnt++ ) {
				lpVertex2D[vcnt].x = (int)faces_.At(cnt).lpRendVertex[vcnt]->xy[0];
				lpVertex2D[vcnt].z = (int)faces_.At(cnt).lpRendVertex[vcnt]->xy[1];
				lpVertex2D[vcnt].y = int(faces_.At(cnt).lpRendVertex[vcnt]->zb*65536);
			}

			z = smGetPolyHeight( &lpVertex2D[0],&lpVertex2D[1],&lpVertex2D[2] , x,y );
			if ( z!=CLIP_OUT && z<LastDepthZ ) {
				lpLastRendFace = &faces_.At(cnt);
				LastDepthZ = z;
			}
		}
	}

	if ( lpLastRendFace ) {
		*lpRendFace = lpLastRendFace;
		return LastDepthZ;
	}

	lpRendFace = 0;
	return 0;
}

//페이스에 해당하는 높이를 구한다
int smGetPolyHeight( POINT3D *p1 , POINT3D *p2 , POINT3D *p3 , int x, int z )
{

	POINT3D		*p[3];
	POINT3D		*ptop, *pmid , *pbot;

	int cnt;

	int lx , tx , bx;
	int ly , ty , by;
	int   lz , tz , bz;

	int   x1 , x2;
	int   y1 , y2;
	int	  ye,xe;
	int	  yl;

	p[0] = p1;
	p[1] = p2;
	p[2] = p3;

	ptop = p[0];
	pbot = p[1];
	pmid = p[2];
	
	//최상위 포인트
	for(cnt=0;cnt<3;cnt++) {
		if ( p[cnt]->z<ptop->z ) ptop = p[cnt];
	}

	if ( ptop==pbot ) pbot = pmid;

	//최하위 포인트
	for(cnt=0;cnt<3;cnt++) {
		if ( p[cnt]->z>pbot->z && ptop!=p[cnt] ) pbot = p[cnt];
	}

	//중간 포인트
	for(cnt=0;cnt<3;cnt++) {
		if ( ptop!=p[cnt] && pbot!=p[cnt] ) {
			pmid = p[cnt];
			break;
		}
	}

	if ( z<ptop->z || z>pbot->z ) 
		return CLIP_OUT;

	lz = pbot->z - ptop->z;
	tz = pmid->z - ptop->z;
	bz = pbot->z - pmid->z;

	if ( lz!=0 ) lx = ((pbot->x - ptop->x)<<FLOATNS) / lz ;
	else lx = 0;
	if ( tz!=0 ) tx = ((pmid->x - ptop->x)<<FLOATNS) / tz ;
	else tx = 0;
	if ( bz!=0 ) bx = ((pbot->x - pmid->x)<<FLOATNS) / bz ;
	else bx = 0;

	x1 = (( lx * ( z - ptop->z ) )>>FLOATNS) + ptop->x;

	if( z<pmid->z ) { 
		x2 = (( tx * ( z - ptop->z ) )>>FLOATNS) + ptop->x;
	}
	else {
		x2 = (( bx * ( z - pmid->z ) )>>FLOATNS) + pmid->x;
	}


	if ( lz!=0 ) ly = ((pbot->y - ptop->y)<<FLOATNS) / lz ;
	else ly = 0;
	if ( tz!=0 ) ty = ((pmid->y - ptop->y)<<FLOATNS) / tz ;
	else ty = 0;
	if ( bz!=0 ) by = ((pbot->y - pmid->y)<<FLOATNS) / bz ;
	else by = 0;

	y1 = (( ly * ( z - ptop->z ) ) >>FLOATNS) + ptop->y;

	if( z<pmid->z ) { 
		y2 = (( ty * ( z - ptop->z ) )>>FLOATNS) + ptop->y;
	}
	else {
		y2 = (( by * ( z - pmid->z ) )>>FLOATNS) + pmid->y;
	}

	if ( x1>x2 )  { 
		cnt=x1; x1=x2; x2=cnt;  
		cnt=y1; y1=y2; y2=cnt;  
	}

	if ( x<x1 || x>x2 ) 
		return CLIP_OUT;


	xe = x2-x1;
	ye = y2-y1;

	if ( xe!=0 ) yl = (ye<<FLOATNS) / xe;
	else yl = y1;

	return (( yl * (x - x1 ))>>FLOATNS)+y1;
}
