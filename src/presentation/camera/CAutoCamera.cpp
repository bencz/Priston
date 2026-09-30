//######################################################################################
//작 성 일 : 2004-05-27 오후 5:12:47
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
#include "core/text/ScriptTokens.h"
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
#include "presentation/camera/CAutoCamera.h"

#include <memory>
#include <vector>

//
#define AUTO_CAMERA_EXT		("cam")

namespace
{
// Returns the first key of the section [key, next) holding the frame. Outside
// every section the nearest end key holds, as a zero-length section.
template<class Key>
int AutoCameraSection( const Key *keys, int count, int frame, int &next )
{
	for( int cnt = 0; cnt + 1 < count; cnt++ )
	{
		if( keys[ cnt ].frame <= frame && keys[ cnt+1 ].frame > frame )
		{
			next = cnt + 1;
			return cnt;
		}
	}
	next = ( count > 1 && frame >= keys[ count-1 ].frame ) ? count - 1 : 0;
	return next;
}
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:12:53
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
CAutoCamera::CAutoCamera(void)
{
	Init();
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:12:55
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
CAutoCamera::~CAutoCamera(void)
{
	Close();
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:12:58
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
void CAutoCamera::Init(void)
{	
	m_Frame     = 0;
	m_LastFrame = 0;

	m_fCameraPos_x = m_fCameraPos_y = m_fCameraPos_z = 0.f;
	m_iCameraRot_x = m_iCameraRot_y = m_iCameraRot_z = 0;

	m_TmPosCnt = 0;
	m_lpTmPos  = NULL;

	m_RotCnt    = 0;
	m_lpRotAng  = NULL;
	m_lpRotQuat = NULL;
	m_lpRotMat  = NULL;

	m_WarpFrameCnt = 0;
	::ZeroMemory( m_WarpFrameStBuff, sizeof(m_WarpFrameStBuff) );
	::ZeroMemory( m_WarpFrameEndBuff, sizeof(m_WarpFrameEndBuff) );
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:13:00
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
void CAutoCamera::Close(void)
{
	if( m_lpTmPos )
	{
		delete [] m_lpTmPos;
		m_lpTmPos = NULL;
	}

	if( m_lpRotAng )
	{
		delete [] m_lpRotAng;
		m_lpRotAng = NULL;
	}

	if( m_lpRotQuat )
	{
		delete [] m_lpRotQuat;
		m_lpRotQuat = NULL;
	}

	if( m_lpRotMat )
	{
		delete [] m_lpRotMat;
		m_lpRotMat = NULL;
	}
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:13:05
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::ReadASE_AutoCamera( char *lpFileName )
{
	//
	char *lpLoadName = smFindFile( lpFileName, AUTO_CAMERA_EXT, NULL );
	if( lpLoadName )
	{
		if( m_LastFrame )
		{
			Close();
			Init();
		}

		if( Load_AutoCamera(lpLoadName) )
			return TRUE;
	}

	//
    FILE *fp = fopen( lpFileName, "rt");
	if( fp == NULL )
		return FALSE;

	char *p, line[256], decode[256], strBuff[256];
	int   LastFrame = 0, IsReadCamera = 0;

	//
	while( !feof( fp ) )//  feof: file end까지 읽어라 
	{
		if( fgets( line, 255, fp ) == NULL)
		{
			fclose(fp);
			return FALSE;
		}

		p = GetWord( decode, line);

		//
		if( lstrcmp( decode, "*SCENE_LASTFRAME") == 0 )
		{
			p = GetWord( strBuff, p );
			LastFrame = atoi( strBuff ) * 160; //SCENE_TICKSPERFRAME;
		}

		//
		if( lstrcmp( decode, "*CAMERAOBJECT") == 0 )
		{
			IsReadCamera = 1;
			break;
		}
	}

	//
	if( IsReadCamera == 0 || LastFrame <= 0 )
	{
		fclose(fp);
		return FALSE;
	}

	if( m_LastFrame )
	{
		Close();
		Init();
	}

	//
	int			TmRotCnt = 0;
	std::vector<CameraRotationKey>	TmDRot;
	
	int			TmPosCnt = 0;
	std::vector<CameraPositionKey>	TmPos;

	smFMATRIX		   fTm;
	smFIdentityMatrix( fTm );

	smFMATRIX		   fTmInvert;
	smFIdentityMatrix( fTmInvert );

	int strLevel=0;

	while( !feof( fp ) )//  feof: file end까지 읽어라 
	{
		if( fgets( line, 255, fp ) == NULL)
		{
			fclose(fp);
			return FALSE;
		}

		p = GetWord( decode, line);

		//
		if( lstrcmp(decode, "*TM_ROW0") == 0 )
		{
			p = GetWord( strBuff, p );
			fTm._11 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._12 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._13 = (float)atof( strBuff );
		}

		if( lstrcmp(decode, "*TM_ROW1") == 0 )
		{
			p = GetWord( strBuff, p );
			fTm._21 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._22 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._23 = (float)atof( strBuff );
		}

		if( lstrcmp(decode, "*TM_ROW2") == 0 )
		{
			p = GetWord( strBuff, p );
			fTm._31 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._32 = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			fTm._33 = (float)atof( strBuff );
		}

		//
		if( lstrcmp(decode, "*CONTROL_ROT_SAMPLE") == 0 )
		{
			TmDRot.emplace_back();
			p = GetWord( strBuff, p );
			TmDRot[TmRotCnt].frame = atoi( strBuff );
			p = GetWord( strBuff, p );
			TmDRot[TmRotCnt].x = atof( strBuff );
			p = GetWord( strBuff, p );
			TmDRot[TmRotCnt].y = atof( strBuff );
			p = GetWord( strBuff, p );
			TmDRot[TmRotCnt].z = atof( strBuff );
			p = GetWord( strBuff, p );
			TmDRot[TmRotCnt].w = atof( strBuff );
	
			TmRotCnt++;
		}

		//
		if( lstrcmp(decode, "*CONTROL_POS_SAMPLE") == 0 )
		{
			TmPos.emplace_back();
			p = GetWord( strBuff, p );
			TmPos[TmPosCnt].frame = atoi( strBuff );
			p = GetWord( strBuff, p );
			TmPos[TmPosCnt].x = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			TmPos[TmPosCnt].z = (float)atof( strBuff );
			p = GetWord( strBuff, p );
			TmPos[TmPosCnt].y = (float)atof( strBuff );

			TmPosCnt++;
		}

		//
		p = GetWord( strBuff , p );

		if( lstrcmp( decode, "{") == 0 || lstrcmp( strBuff, "{") == 0 )
		{
			 strLevel++;
		}

		if( lstrcmp( decode, "}") == 0 || lstrcmp( strBuff, "}") == 0 )
		{
			strLevel--;
			if( strLevel < 0 )
				break;
		}		
	}

	m_LastFrame = LastFrame;
	fclose(fp);

	//최종 프레임 값 보정
	if( TmPosCnt > 0 && TmPos[ TmPosCnt-1 ].frame < LastFrame )
	{
		const CameraPositionKey last = TmPos[ TmPosCnt-1 ];
		TmPos.push_back( last );
		TmPos[ TmPosCnt ].frame = LastFrame;

		TmPosCnt++;
	}

	//최종 프레임 값 보정
	if( TmRotCnt > 0 && TmDRot[ TmRotCnt-1 ].frame < LastFrame )
	{
		const CameraRotationKey last = TmDRot[ TmRotCnt-1 ];
		TmDRot.push_back( last );
		TmDRot[ TmRotCnt ].frame = LastFrame;

		TmRotCnt++;
	}

	//
	if( TmPosCnt > 0 )
	{
		m_TmPosCnt = TmPosCnt;
		m_lpTmPos  = new CameraPositionKey[ m_TmPosCnt ];

		memcpy( m_lpTmPos, TmPos.data(), sizeof(CameraPositionKey) * m_TmPosCnt );
	}

	//
	if( TmRotCnt > 0 )
	{
		//
		m_RotCnt = TmRotCnt;

		//
		m_lpRotAng = new SRotAngle[ m_RotCnt ];
		::ZeroMemory( m_lpRotAng, sizeof(SRotAngle) * m_RotCnt );

		//
		m_lpRotQuat = new CameraRotationKey[ m_RotCnt ];
		::CopyMemory( m_lpRotQuat, TmDRot.data(), sizeof(CameraRotationKey) * m_RotCnt );

		//
		m_lpRotMat = new smEMATRIX[ m_RotCnt ];
		::ZeroMemory( m_lpRotMat, sizeof(smEMATRIX) * m_RotCnt );

		//
		smFMatrixInvert( fTmInvert, fTm );

		smDMATRIX dPrevMat;
		smDIdentityMatrix( dPrevMat );

		for( int cnt=0; cnt < m_RotCnt; cnt++ ) 
		{
			m_lpRotAng[ cnt ].frame = TmDRot[cnt].frame;

			//
			smDMATRIX dtmat;
			smDQuaternionFromAxis( m_lpRotQuat[cnt].x, m_lpRotQuat[cnt].y, m_lpRotQuat[cnt].z, m_lpRotQuat[cnt].w );
			smDMatrixFromQuaternion( dtmat, m_lpRotQuat[cnt].x, m_lpRotQuat[cnt].y, m_lpRotQuat[cnt].z, m_lpRotQuat[cnt].w );

			smDMatrixMult( dPrevMat, dPrevMat, dtmat );
		
			//
			smFMATRIX fPrevMat;
			smFMatrixFromDMatrix( fPrevMat, dPrevMat );
			smFMatrixMult( fPrevMat, fTmInvert, fPrevMat );

			DXtoEMatrixFromFMatrix( m_lpRotMat[cnt], fPrevMat );
		}

		//
		for(int cnt=0; cnt < m_RotCnt; cnt++ )
		{
			int   stNum_x, stNum_y, stNum_z;
			int   end_x, end_y, end_z;

			stNum_x = stNum_y = stNum_z = 0;
			end_x = end_y = end_z = ANGLE_360;

			int UnitStep = 128, StepNum = 8;
			while( TRUE )
			{
				CameraMatrixCheckUnit( cnt, m_lpRotMat[ cnt ], stNum_x, stNum_y, stNum_z, UnitStep, end_x, end_y, end_z );
				
				UnitStep -= StepNum;
				if( UnitStep <= 10 )
					StepNum = 1;
				
				if( UnitStep <= 0 )
					break;

				if( end_x-UnitStep < 0 )	stNum_x = 0;
				else						stNum_x = end_x-UnitStep;
				if( end_y-UnitStep < 0 )	stNum_y = 0;
				else						stNum_y = end_y-UnitStep;
				if( end_z-UnitStep < 0 )	stNum_z = 0;
				else						stNum_z = end_z-UnitStep;
			
				if( end_x+UnitStep > ANGLE_360 )	end_x = ANGLE_360;
				else								end_x = end_x+UnitStep;
				if( end_y+UnitStep > ANGLE_360 )	end_y = ANGLE_360;
				else								end_y = end_y+UnitStep;
				if( end_z+UnitStep > ANGLE_360 )	end_z = ANGLE_360;
				else								end_z = end_z+UnitStep;
			}

			m_lpRotAng[cnt].Angle_x &= ANGLE_MASK;
			m_lpRotAng[cnt].Angle_y &= ANGLE_MASK;
			m_lpRotAng[cnt].Angle_z &= ANGLE_MASK;
		}
	}

	char *lpSaveName = ChangeFileExt( lpFileName, AUTO_CAMERA_EXT );
	Save_AutoCamera( lpSaveName );
	return TRUE;
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:13:12
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
void CAutoCamera::CameraMatrixCheckUnit( int RotCnt, smEMATRIX &eSrcMatrix, int stNum_x, int stNum_y, int stNum_z, int UnitStep, int &end_x, int &end_y, int &end_z )
{
	smEMATRIX eMat_x, eMat_y, eMat_z, eMatchMat;
	int		  Loop_x, Loop_y, Loop_z;

	Loop_x = end_x;
	Loop_y = end_y;
	Loop_z = end_z;

	//
	int UnitNum = 0, LastUnitNum = 0;

	for( int rot_x=stNum_x; rot_x <= Loop_x; rot_x+=UnitStep )
	{
		if( rot_x > ANGLE_90 && rot_x < ANGLE_270 )
			continue;

		smEIdentityMatrix( eMat_x );
		smERotateXMatrix( eMat_x, rot_x );

		for( int rot_y=stNum_y; rot_y <= Loop_y; rot_y+=UnitStep )
		{
			smEIdentityMatrix( eMat_y );
			smERotateYMatrix( eMat_y, rot_y );

			for( int rot_z=stNum_z; rot_z <= Loop_z; rot_z+=UnitStep )
			{
				smEIdentityMatrix( eMat_z );
				smERotateZMatrix( eMat_z, rot_z );

				smEIdentityMatrix( eMatchMat );
				smEMatrixMult( eMatchMat, eMat_y, eMat_x );
				smEMatrixMult( eMatchMat, eMatchMat, eMat_z );

				//
				UnitNum = CameraMatrixCheck( eSrcMatrix, eMatchMat );

				if( UnitNum < LastUnitNum || LastUnitNum == 0 )
				{
					LastUnitNum = UnitNum;

					end_x = rot_x;
					end_y = rot_y;
					end_z = rot_z;

					m_lpRotAng[ RotCnt ].Angle_x = rot_x;
					m_lpRotAng[ RotCnt ].Angle_y = rot_y;
					m_lpRotAng[ RotCnt ].Angle_z = rot_z;
				}
			}
		}
	}
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:13:16
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::CameraMatrixCheck( smEMATRIX &eSrcMatrix, smEMATRIX &eMatchMatrix )
{
	int TotalNum;

	TotalNum  =  abs(eSrcMatrix._11 - eMatchMatrix._11);
	TotalNum += (abs(eSrcMatrix._21 - eMatchMatrix._21) * 100 );
	TotalNum += (abs(eSrcMatrix._31 - eMatchMatrix._31) * 200 );

	TotalNum += (abs(eSrcMatrix._12 - eMatchMatrix._12) * 300 );
	TotalNum += (abs(eSrcMatrix._22 - eMatchMatrix._22) * 400 );
	TotalNum += (abs(eSrcMatrix._32 - eMatchMatrix._32) * 500 );

	TotalNum += (abs(eSrcMatrix._13 - eMatchMatrix._13) * 600 );
	TotalNum += (abs(eSrcMatrix._23 - eMatchMatrix._23) * 700 );
	TotalNum += (abs(eSrcMatrix._33 - eMatchMatrix._33) * 800 );

	return TotalNum;
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:32:26
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::Load_AutoCamera( char *lpLoadName )
{
	FILE *fp = fopen( lpLoadName, "rb" );
	if( fp == NULL )
		return 0;

	// A cache whose size disagrees with its counts is a miss: the ASE is read instead.
	int header[4];
	bool valid = fread( header, sizeof(header), 1, fp ) == 1 && header[2] >= 0 && header[3] >= 0;
	if( valid )
	{
		const long start = ftell( fp );
		const long size = start >= 0 && fseek( fp, 0, SEEK_END ) == 0 ? ftell( fp ) : -1;
		const unsigned long long expected =
			(unsigned long long)header[2] * sizeof(CameraPositionKey) +
			(unsigned long long)header[3] * (sizeof(SRotAngle) + sizeof(CameraRotationKey) + sizeof(smEMATRIX));
		valid = size >= start && (unsigned long long)(size - start) == expected && fseek( fp, start, SEEK_SET ) == 0;
	}

	std::unique_ptr<CameraPositionKey[]> positions;
	std::unique_ptr<SRotAngle[]> angles;
	std::unique_ptr<CameraRotationKey[]> quaternions;
	std::unique_ptr<smEMATRIX[]> matrices;
	if( valid && header[2] > 0 )
	{
		positions.reset( new CameraPositionKey[ header[2] ] );
		valid = fread( positions.get(), sizeof(CameraPositionKey), header[2], fp ) == size_t(header[2]);
	}
	if( valid && header[3] > 0 )
	{
		angles.reset( new SRotAngle[ header[3] ] );
		quaternions.reset( new CameraRotationKey[ header[3] ] );
		matrices.reset( new smEMATRIX[ header[3] ] );
		valid = fread( angles.get(), sizeof(SRotAngle), header[3], fp ) == size_t(header[3]) &&
			fread( quaternions.get(), sizeof(CameraRotationKey), header[3], fp ) == size_t(header[3]) &&
			fread( matrices.get(), sizeof(smEMATRIX), header[3], fp ) == size_t(header[3]);
	}
	fclose(fp);
	if( !valid )
		return 0;

	Close();
	m_Frame     = header[0];
	m_LastFrame = header[1];
	m_TmPosCnt  = header[2];
	m_RotCnt    = header[3];
	m_lpTmPos   = positions.release();
	m_lpRotAng  = angles.release();
	m_lpRotQuat = quaternions.release();
	m_lpRotMat  = matrices.release();
	return 1;
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:32:32
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::Save_AutoCamera( char *lpSaveName )
{
	FILE *fp = fopen( lpSaveName, "wb" );
	if( fp == NULL )
		return 0;

	fwrite( &m_Frame, sizeof(int), 1, fp );
	fwrite( &m_LastFrame, sizeof(int), 1, fp );
	fwrite( &m_TmPosCnt, sizeof(int), 1, fp );
	fwrite( &m_RotCnt, sizeof(int), 1, fp );

	if( m_TmPosCnt > 0 )
		fwrite( m_lpTmPos, sizeof(CameraPositionKey) * m_TmPosCnt, 1, fp );

	if( m_RotCnt > 0 )
	{
		fwrite( m_lpRotAng, sizeof(SRotAngle) * m_RotCnt, 1, fp );
		fwrite( m_lpRotQuat, sizeof(CameraRotationKey) * m_RotCnt, 1, fp );
		fwrite( m_lpRotMat, sizeof(smEMATRIX) * m_RotCnt, 1, fp );
	}

	fclose(fp);
	return 1;
}


//######################################################################################
//작 성 일 : 2004-06-08 오후 4:12:18
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
void CAutoCamera::DXtoEMatrixFromFMatrix( smEMATRIX &smEmat, smFMATRIX &smFmat )
{
	smEmat._11 = int(smFmat._11 * wfONE);
	smEmat._12 = int(smFmat._13 * wfONE);
	smEmat._13 = int(smFmat._12 * wfONE);
	smEmat._14 = 0;

	smEmat._21 = int(smFmat._31 * wfONE);
	smEmat._22 = int(smFmat._33 * wfONE);
	smEmat._23 = int(smFmat._32 * wfONE);
	smEmat._24 = 0;

	smEmat._31 = int(smFmat._21 * wfONE);
	smEmat._32 = int(smFmat._23 * wfONE);
	smEmat._33 = int(smFmat._22 * wfONE);
	smEmat._34 = 0;

	smEmat._41 = 0;
	smEmat._42 = 0;
	smEmat._43 = 0;
	smEmat._44 = wfONE;
}


//######################################################################################
//작 성 일 : 2004-07-10 오후 6:12:34
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::SetWarpFrame( int StFrame, int EndFrame )
{
	if( m_WarpFrameCnt >= MAX_WARP_FRAME )
		return FALSE;

	m_WarpFrameStBuff[ m_WarpFrameCnt ]  = StFrame  * 160;
	m_WarpFrameEndBuff[ m_WarpFrameCnt ] = EndFrame * 160;

	m_WarpFrameCnt++;
	return TRUE;
}


//######################################################################################
//작 성 일 : 2004-05-27 오후 5:32:56
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
int CAutoCamera::FrameMain( int FrameStep )
{
	//
	m_Frame += FrameStep;
	if( m_Frame >= m_LastFrame )
	{
        m_Frame = m_LastFrame-1;
        return 0;
	}

	//
	int retNum = 1;
	if( m_Frame >= 166000 )
		retNum = 2;

	//
	int   cnt, next, st, end, i;
	int   Section, SectionPos;
	float fUnit;

	//
	if( m_TmPosCnt > 0 )
	{
		cnt = AutoCameraSection( m_lpTmPos, m_TmPosCnt, m_Frame, next );
		st  = m_lpTmPos[ cnt  ].frame;
		end = m_lpTmPos[ next ].frame;

		//		
		for( i=0; i < m_WarpFrameCnt; i++ )
		{
			if( st >= m_WarpFrameStBuff[ i ] && end <= m_WarpFrameEndBuff[ i ] )
			{
				m_fCameraPos_x = m_lpTmPos[next].x * 256.f;
				m_fCameraPos_y = m_lpTmPos[next].y * 256.f;
				m_fCameraPos_z = m_lpTmPos[next].z * 256.f;

				//
				i = -1;
				break;
			}
		}

		//
		if( i != -1 )
		{
			Section    = end - st;
			SectionPos = m_Frame - st;

			fUnit = Section > 0 ? float(SectionPos) / float(Section) : 0.f;
		
			m_fCameraPos_x = m_lpTmPos[cnt].x + ( (m_lpTmPos[next].x - m_lpTmPos[cnt].x) * fUnit );
			m_fCameraPos_y = m_lpTmPos[cnt].y + ( (m_lpTmPos[next].y - m_lpTmPos[cnt].y) * fUnit );
			m_fCameraPos_z = m_lpTmPos[cnt].z + ( (m_lpTmPos[next].z - m_lpTmPos[cnt].z) * fUnit );

			m_fCameraPos_x *= 256.f;
			m_fCameraPos_y *= 256.f;
			m_fCameraPos_z *= 256.f;
		}
	}
	else
	{
		m_fCameraPos_x = 0;
		m_fCameraPos_y = 0;
		m_fCameraPos_z = 0;
	}

	//
	if( m_RotCnt > 0 )
	{
		cnt = AutoCameraSection( m_lpRotAng, m_RotCnt, m_Frame, next );
		st  = m_lpRotAng[ cnt  ].frame;
		end = m_lpRotAng[ next ].frame;

		//		
		for( i=0; i < m_WarpFrameCnt; i++ )
		{
			if( st >= m_WarpFrameStBuff[ i ] && end <= m_WarpFrameEndBuff[ i ] )
			{
				//
				m_iCameraRot_z = m_lpRotAng[next].Angle_z & ANGLE_MASK;
				m_iCameraRot_y = m_lpRotAng[next].Angle_y & ANGLE_MASK;
				m_iCameraRot_x = m_lpRotAng[next].Angle_x & ANGLE_MASK;

				//
				smEMatrixInvert( m_eCameraRotMat, m_lpRotMat[ next ] );

				//
				i = -1;
				break;
			}
		}
		
		//
		if( i != -1 )
		{
			Section    = end - st;
			SectionPos = m_Frame - st;

			fUnit = Section > 0 ? float(SectionPos) / float(Section) : 0.f;

			//
			float f_x;
			if( m_lpRotAng[cnt].Angle_x == 0 && m_lpRotAng[next].Angle_x == 0 )
				f_x = 0;
			else if( (m_lpRotAng[cnt].Angle_x == 0 || m_lpRotAng[next].Angle_x == 0) && 
					abs(m_lpRotAng[cnt].Angle_x - m_lpRotAng[next].Angle_x) > ANGLE_90 )
			{
				if( m_lpRotAng[cnt].Angle_x == 0 )
					f_x = float(m_lpRotAng[next].Angle_x - ANGLE_360) * fUnit;
				else // if( m_lpRotAng[next].Angle_x == 0 )
					f_x = float(ANGLE_360 - m_lpRotAng[cnt].Angle_x) * fUnit;				
			}
			else
				f_x = float(m_lpRotAng[next].Angle_x - m_lpRotAng[cnt].Angle_x) * fUnit;			

			//
			float f_y;
			if( m_lpRotAng[cnt].Angle_y == 0 && m_lpRotAng[next].Angle_y == 0 )
				f_y = 0;
			else if( (m_lpRotAng[cnt].Angle_y == 0 || m_lpRotAng[next].Angle_y == 0) && 
					abs(m_lpRotAng[cnt].Angle_y - m_lpRotAng[next].Angle_y) > ANGLE_90 )
			{
				if( m_lpRotAng[cnt].Angle_y == 0 )
					f_y = float(m_lpRotAng[next].Angle_y - ANGLE_360) * fUnit;
				else // if( m_lpRotAng[next].Angle_y == 0 )
					f_y = float(ANGLE_360 - m_lpRotAng[cnt].Angle_y) * fUnit;
			}
			else
				f_y = float(m_lpRotAng[next].Angle_y - m_lpRotAng[cnt].Angle_y) * fUnit;

			//
			float f_z;
			if( m_lpRotAng[cnt].Angle_z == 0 && m_lpRotAng[next].Angle_z == 0 )
				f_z = 0;
			else if( (m_lpRotAng[cnt].Angle_z == 0 || m_lpRotAng[next].Angle_z == 0) && 
					abs(m_lpRotAng[cnt].Angle_z - m_lpRotAng[next].Angle_z) > ANGLE_90 )
			{
				if( m_lpRotAng[cnt].Angle_z == 0 )
					f_z = float(m_lpRotAng[next].Angle_z - ANGLE_360) * fUnit;
				else // if( m_lpRotAng[next].Angle_z == 0 )
					f_z = float(ANGLE_360 - m_lpRotAng[cnt].Angle_z) * fUnit;
			}
			else
				f_z = float(m_lpRotAng[next].Angle_z - m_lpRotAng[cnt].Angle_z) * fUnit;
			
			//
			m_iCameraRot_z = (m_lpRotAng[cnt].Angle_z + int(f_z)) & ANGLE_MASK;
			m_iCameraRot_y = (m_lpRotAng[cnt].Angle_y + int(f_y)) & ANGLE_MASK;
			m_iCameraRot_x = (m_lpRotAng[cnt].Angle_x + int(f_x)) & ANGLE_MASK;

			//
			float ax = float( m_lpRotQuat[ next ].x );
			float ay = float( m_lpRotQuat[ next ].y );
			float az = float( m_lpRotQuat[ next ].z );
			float aw = float( m_lpRotQuat[ next ].w );

			float qx, qy, qz, qw;
			D3DMath_QuaternionSlerp( qx,qy,qz,qw, 0,0,0,0, ax,ay,az,aw, fUnit );

			smFMATRIX fMat;
			smFMatrixFromQuaternion( fMat, qx, qy, qz, qw );

			smEMATRIX eMat;
			DXtoEMatrixFromFMatrix( eMat, fMat );
			smEMatrixMult( eMat, m_lpRotMat[ cnt ], eMat );
			smEMatrixInvert( m_eCameraRotMat, eMat );
		}
	}
	else
	{
		smEIdentityMatrix( m_eCameraRotMat );
	}

	return retNum;
}


