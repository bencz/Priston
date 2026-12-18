#include "core/text/BoundedText.h"
#include <cstdio>
/*----------------------------------------------------------------------------*
*	파일명 :  AssaUtil.cpp
*	하는일 :  이것저것 잡다한거
*	작성일 :  최종업데이트 2002년 12월
*	적성자 :  박상열
*-----------------------------------------------------------------------------*/

#include "core/text/ScriptTokens.h"
#include "app/sinLinkHeader.h"
#include "presentation/effects/EffectResourceFiles.h"
#include "presentation/effects/controllers/HoEffectResMgr.h"

#include <string>
#include <vector>

char *AssaErrorFile   = "AssaErrorFile.txt";
char *AssaLoadingFile = "AssaLoadingFile.txt";

#define MAX_RES_BUFFER    1000			//리소스 버퍼의 크기..

#define TYPE_MAT        100
#define TYPE_ASE        200
#define TYPE_BONE       300
#define TYPE_BONE_ANI   400				//본에니가 들어있는 Res

struct cASSARES
{
	int material{};
	std::string resName;
	std::string resFullName;
	int  type{};
	BOOL LoadFlag{};
};


std::vector<cASSARES> AssaRes;


//파일을 읽었는지 안읽었는지 검사하는 함수.
static bool GetLoadedFile(const std::string &searchFileName) //true이면 읽은 파일 false이면 읽지 않은 파일..
{
	for(const cASSARES &resource : AssaRes)
	{
		if(resource.type == TYPE_ASE || resource.type == TYPE_BONE || resource.type == TYPE_BONE_ANI)
		{
			if(_stricmp(searchFileName.c_str(), resource.resName.c_str()) == 0)
				return true;
		}
	}

	return false;
}

static void LogAssaResFile(const std::string &fileName)
{
	if(FILE *loadFp = fopen(AssaLoadingFile, "at"))
	{
		fprintf(loadFp, "%s\n", fileName.c_str());
		fclose(loadFp);
	}
	if(FILE *errorFp = fopen(AssaErrorFile, "wt"))
	{
		fprintf(errorFp, "%s\n", fileName.c_str());
		fclose(errorFp);
	}
}

static void AddAssaRes(std::string name, std::string fullName, int type)
{
	cASSARES resource;
	resource.resName = std::move(name);
	resource.resFullName = std::move(fullName);
	resource.type = type;
	AssaRes.push_back(std::move(resource));
}

//Ase 파일이 있는지 검사한다.

void LoadResFile(const std::string &path, bool aseExistFlag)
{
	WIN32_FIND_DATA wfd;
	BOOL bResult = TRUE;
	HANDLE hSrch = FindFirstFile(path.c_str(), &wfd);
	if (hSrch == INVALID_HANDLE_VALUE)
		return;

	const std::string directory = path.substr(0, path.find_last_of("\\/:") + 1);
	while (bResult)
	{
		const std::string fileName = wfd.cFileName;
		if (wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (fileName[0] != '.')
			{
				const std::string newpath = directory + fileName + "\\*.*";
				LoadResFile(newpath, ExistAseFile(newpath.c_str()));
			}
		}
		else
		{
			if(fileName.size() > 4)
			{
				if(AssaRes.size() >= MAX_RES_BUFFER)
				{
					FindClose(hSrch);
					return;
				}

				const std::string fileDirectoryName = directory + fileName;
				const std::size_t dot = fileName.find_last_of('.');
				const bool hasExtension = dot != std::string::npos && dot > 0;
				const std::string extension = hasExtension ? fileName.substr(dot + 1) : std::string();

				if(aseExistFlag == false)
				{
					//Bmp인 경우.
					if( _stricmp(extension.c_str(), "bmp") == 0 || _stricmp(extension.c_str(), "tga") == 0)
					{
						if(smConfig.DebugMode)
							LogAssaResFile(fileDirectoryName);
						AddAssaRes(fileName, fileDirectoryName, TYPE_MAT);


#ifdef _EFFECT_RES_LOADING_
						if(HoEffectResLoadingFlag)
						{
							cASSARES &resource = AssaRes.back();
							resource.material = CreateTextureMaterial( resource.resFullName.data(), 0, 0, 0,0, SMMAT_BLEND_LAMP);
							resource.LoadFlag = TRUE;
							smMaterialGroup->ReadMaterialTextures(resource.material);
						}
#endif
					}
				}

				//Ase인경우.
				if( _stricmp(extension.c_str(), "ase") == 0 || _stricmp(extension.c_str(), "smd") == 0)
				{
					const std::string aseName = fileName.substr(0, dot) + ".ase";
					const std::string aseDirectoryName = directory + aseName;

					if(GetLoadedFile(aseName) == true) //파일을 읽었는지 검사한다.
					{
						bResult = FindNextFile(hSrch, &wfd);
						continue;
					}

					if(smConfig.DebugMode)
						LogAssaResFile(aseDirectoryName);

					//본인지 구별을 위해서..
					if(_strnicmp(fileName.c_str(), "b_", 2) == 0)
					{
						if (AssaRes.size() + 2 > MAX_RES_BUFFER)
						{
							FindClose(hSrch);
							return;
						}
						AddAssaRes(aseName, aseDirectoryName, TYPE_BONE_ANI);
						AddAssaRes(aseName.substr(aseName.find('_') + 1), aseDirectoryName, TYPE_BONE);
#ifdef _EFFECT_RES_LOADING_
						if (HoEffectResLoadingFlag)
							AssaSearchModel(AssaRes.back().resName.c_str());
#endif
					}
					else
					{
						AddAssaRes(aseName, aseDirectoryName, TYPE_ASE);
#ifdef _EFFECT_RES_LOADING_
						if (HoEffectResLoadingFlag)
							AssaSearchModel(AssaRes.back().resName.c_str());
#endif
					}
				}
			}
		}
		bResult = FindNextFile(hSrch, &wfd);
	}
	FindClose(hSrch);
}

// The material group whose slots the registry's material indices name.
static std::uint64_t AssaResMaterialSerial = 0;

//첨에 꼭 한번은 호출 해야 함..
void InitAssaRes()
{
	AssaRes.clear();
	AssaRes.reserve(MAX_RES_BUFFER);
	AssaResMaterialSerial = 0;
}

bool AssaResCurrent()
{
	return !AssaRes.empty() && smMaterialGroup && AssaResMaterialSerial == smMaterialGroup->Serial;
}

//리소스를 지울때..
void CloseAssaRes()
{
    // The registry owns aliases and material indices. Shared models belong to
    // HoEffectResManager; clearing aliases cannot invalidate live effects.
    InitAssaRes();
}

/*----------------------------------------------------------------------------*
* 리소스들을 직접 읽는 함수이다..
*-----------------------------------------------------------------------------*/
void LoadAssaRes()
{
	CloseAssaRes();

	if(smConfig.DebugMode)
		DeleteFile(AssaLoadingFile);
	LoadResFile("image\\Sinimage\\AssaEffect\\*.*", false); //Sin 리소스 읽기..
	LoadResFile("Effect\\AssaEffect\\*.*", false); //Ho 리소스 읽기..
	AssaResMaterialSerial = smMaterialGroup ? smMaterialGroup->Serial : 0;

	if(smConfig.DebugMode)
		DeleteFile(AssaErrorFile);


	//ReadTextures();
}



std::shared_ptr<const HoEffectResMesh> AssaSearchModel(const char *name)
{
    std::string model, skeleton;
    if (!AssaModelFiles(name, model, skeleton)) return {};
    return HoEffectResManager::GetInstance()->GetResMesh(model, skeleton);
}

bool AssaModelFiles(const char *name, std::string &model, std::string &skeleton)
{
    model.clear();
    skeleton.clear();
    if (!name) return false;
    for (std::size_t index = 0; index < AssaRes.size(); ++index)
    {
        const auto &resource = AssaRes[index];
        if (_stricmp(resource.resName.c_str(), name) != 0) continue;
        if (resource.type != TYPE_ASE && resource.type != TYPE_BONE) return false;
        if (resource.type == TYPE_BONE)
        {
            if (index == 0 || AssaRes[index - 1].type != TYPE_BONE_ANI) return false;
            skeleton = AssaRes[index - 1].resFullName;
        }
        model = resource.resFullName;
        return true;
    }
    return false;
}

int *AssaSearchTexture(const char *resName, int blendType)
{
    if (!resName) return nullptr;
    for (auto &resource : AssaRes)
    {
        if (_stricmp(resource.resName.c_str(), resName) != 0) continue;
        if (resource.type != TYPE_MAT) return nullptr;
        if (!resource.LoadFlag)
        {
            resource.material = CreateTextureMaterial(resource.resFullName.data(), 0, 0, 0, 0, SMMAT_BLEND_LAMP);
            resource.LoadFlag = TRUE;
            smMaterialGroup->ReadMaterialTextures(resource.material);
        }
        auto &material = smMaterialGroup->smMaterial[resource.material];
        material.TwoSide = TRUE;
        material.BlendType = blendType;
        return &resource.material;
    }
    return nullptr;
}


#define FLOATS_EM				(FLOATNS+3)
#define SM_DIST_NEARZ			16
#define SMFLOAT_DIST_NEARZ		(SM_DIST_NEARZ<<FLOATNS)

bool AssaGetCameraCoord(POINT3D &world)
{
	int rx, ry, rz;

    //중심 좌표를 카메라 좌표로 변환
	world.x -= Priston::Render::projectedGeometry.CameraPosiX;
	world.y -= Priston::Render::projectedGeometry.CameraPosiY;
	world.z -= Priston::Render::projectedGeometry.CameraPosiZ;

	rx = world.x * Priston::Render::projectedGeometry.mCamera._11 +
		 world.y * Priston::Render::projectedGeometry.mCamera._21 +
		 world.z * Priston::Render::projectedGeometry.mCamera._31 ;

	ry = world.x * Priston::Render::projectedGeometry.mCamera._12 +
		 world.y * Priston::Render::projectedGeometry.mCamera._22 +
		 world.z * Priston::Render::projectedGeometry.mCamera._32 ;

	rz = world.x * Priston::Render::projectedGeometry.mCamera._13 +
		 world.y * Priston::Render::projectedGeometry.mCamera._23 +
		 world.z * Priston::Render::projectedGeometry.mCamera._33 ;

	world.x = rx>>FLOATS_EM;
	world.y = ry>>FLOATS_EM;
	world.z = rz>>FLOATS_EM;

    if ( world.z<SMFLOAT_DIST_NEARZ )
		return FALSE;
	return TRUE;
}

/*----------------------------------------------------------------------------*
* 2d Billboard를 찍는 함수
* ZPosiFlag: TRUE이면 빌보드를 앞쪽으로 빼서 찍는다. FALSE이면 원래 좌표대로 찍
* 는다.
*-----------------------------------------------------------------------------*/
bool AssaAddFace2D ( smFACE2D *face , int ZPosiFlag, int angle)
{
	int x,y,z;
	int rx , ry, rz;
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
	x -= Priston::Render::projectedGeometry.CameraPosiX;
	y -= Priston::Render::projectedGeometry.CameraPosiY;
	z -= Priston::Render::projectedGeometry.CameraPosiZ;

	rx = x * Priston::Render::projectedGeometry.mCamera._11 +
		 y * Priston::Render::projectedGeometry.mCamera._21 +
		 z * Priston::Render::projectedGeometry.mCamera._31 ;

	ry = x * Priston::Render::projectedGeometry.mCamera._12 +
		 y * Priston::Render::projectedGeometry.mCamera._22 +
		 z * Priston::Render::projectedGeometry.mCamera._32 ;

	rz = x * Priston::Render::projectedGeometry.mCamera._13 +
		 y * Priston::Render::projectedGeometry.mCamera._23 +
		 z * Priston::Render::projectedGeometry.
		 mCamera._33 ;

	x = rx>>FLOATS_EM;
	y = ry>>FLOATS_EM;
	z = rz>>FLOATS_EM;

//	z -= 12*fONE;
	if(ZPosiFlag)
		z -= 24*fONE;


	if ( z<SMFLOAT_DIST_NEARZ ) return false;

	width  = face->width >> 1;
	height = face->height >> 1;

	if(angle != 0)
	{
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
		v[0] = Priston::Render::projectedGeometry.AddRendVertex ( x+ex[0] , y+ey[0] , z, sColor );
		v[1] = Priston::Render::projectedGeometry.AddRendVertex ( x+ex[1] , y+ey[1] , z, sColor );
		v[2] = Priston::Render::projectedGeometry.AddRendVertex ( x+ex[2] , y+ey[2] , z, sColor );
		v[3] = Priston::Render::projectedGeometry.AddRendVertex ( x+ex[3] , y+ey[3] , z, sColor );
	}
	else
	{
		//렌더링 버텍스 추가 ( 좌표 직접 입력 )
		v[0] = Priston::Render::projectedGeometry.AddRendVertex ( x-width , y-height , z, sColor );
		v[1] = Priston::Render::projectedGeometry.AddRendVertex ( x+width , y-height , z, sColor );
		v[2] = Priston::Render::projectedGeometry.AddRendVertex ( x-width , y+height , z, sColor );
		v[3] = Priston::Render::projectedGeometry.AddRendVertex ( x+width , y+height , z, sColor );
	}

	//첫번째 폴리곤 ( 1 - 2 - 3 );
	rf = Priston::Render::projectedGeometry.AddRendFace(v[0], v[1], v[2], face->MatNum, nullptr);

	//텍스쳐 연결
	Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	face->TexRect.left , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.bottom,
								face->TexRect.left , face->TexRect.top );


	//두번째 폴리곤 ( 2 - 4 - 3 );
	rf = Priston::Render::projectedGeometry.AddRendFace(v[1], v[3], v[2], face->MatNum, nullptr);

	//텍스쳐 연결
	Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	face->TexRect.right , face->TexRect.bottom,
								face->TexRect.right , face->TexRect.top,
								face->TexRect.left , face->TexRect.top );


	return true;
}

/*----------------------------------------------------------------------------*
* 2d Billboard를 destPos위치 가지 늘려서 그리는 함수이다.
* face의 width: Billboad의 넓이이고 height: 쓰지 않는 값이다..
* localDestPos: Local좌표에서 늘어나는 값이다. 현재 위치에서 늘어나는 크기이다..
* centerFlag: 페이스가 늘어나는 위치가 센타에서 부터인지..
*-----------------------------------------------------------------------------*/
bool AssaAddFace2DLine(smFACE2D *face, POINT3D *localDestPos, BOOL centerFlag)
{
    int x,y,z;
    int width;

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

    POINT3D currentPos;
	POINT3D destPos;
    width = face->width/2;

	currentPos.x   = x;
    currentPos.y   = y;
    currentPos.z   = z;

	destPos.x = localDestPos->x;
	destPos.y = localDestPos->y;
	destPos.z = localDestPos->z;

	if(centerFlag == FALSE)
	{
		destPos.x = currentPos.x+destPos.x;
		destPos.y = currentPos.y+destPos.y;
		destPos.z = currentPos.z+destPos.z;
	}
	else
	{
		POINT3D centerDestPos;
		memcpy(&centerDestPos, &destPos, sizeof(centerDestPos));
		centerDestPos.x = centerDestPos.x / 2;
		centerDestPos.y = centerDestPos.y / 2;
		centerDestPos.z = centerDestPos.z / 2;

		destPos.x = currentPos.x+centerDestPos.x;
		destPos.y = currentPos.y+centerDestPos.y;
		destPos.z = currentPos.z+centerDestPos.z;

		currentPos.x = currentPos.x - (centerDestPos.x);
		currentPos.y = currentPos.y - (centerDestPos.y);
		currentPos.z = currentPos.z - (centerDestPos.z);
	}



  	if(AssaGetCameraCoord(currentPos) == FALSE)
			return FALSE;

    if(AssaGetCameraCoord(destPos) == FALSE)
			return FALSE;

	//AssaGetCameraCoord(currentPos);
	//AssaGetCameraCoord(destPos);

	sColor[ SMC_A ] = face->Transparency;
	sColor[ SMC_R ] = face->r;
	sColor[ SMC_G ] = face->g;
	sColor[ SMC_B ] = face->b;

    smTEXRECT texRect;
    texRect.left = 0;
    texRect.top  = 0;
    texRect.right = 1;
    texRect.bottom = 1;

    float dx     = float(destPos.x - currentPos.x); //대상 까지의 x축의 기울기를 구한다.
    float dy     = float(destPos.y - currentPos.y); //대상 까지의 y축의 기울기를 구한다.
    float length = (float)sqrt(dx*dx+dy*dy);        //대상 까지의 거리를 구한다.

    dx = dx/length*width; //날아가는 파티클의 넓이..
    dy = dy/length*width;

    Priston::Render::Float3 persp;
    persp.x = -dy;
    persp.y = +dx;
    persp.z = 0;

    if (abs((int)dx) > 1.0f) currentPos.x -= (int)dx;
    if (abs((int)dy) > 1.0f) currentPos.y -= (int)dy;

    v[0] = Priston::Render::projectedGeometry.AddRendVertex ( int(destPos.x-persp.x),    int(destPos.y-persp.y), int(destPos.z), sColor );
    v[1] = Priston::Render::projectedGeometry.AddRendVertex ( int(destPos.x+persp.x),    int(destPos.y+persp.y), int(destPos.z), sColor );
    v[2] = Priston::Render::projectedGeometry.AddRendVertex ( int(currentPos.x-persp.x), int(currentPos.y-persp.y), int(currentPos.z), sColor );
    v[3] = Priston::Render::projectedGeometry.AddRendVertex ( int(currentPos.x+persp.x), int(currentPos.y+persp.y), int(currentPos.z), sColor );

    //첫번째 폴리곤 ( 1 - 2 - 3 );
    rf = Priston::Render::projectedGeometry.AddRendFace(v[0], v[1], v[2], face->MatNum, nullptr);

    //텍스쳐 연결
    Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	texRect.left , texRect.bottom,
                                texRect.right , texRect.bottom,
                                texRect.left , texRect.top );


    //두번째 폴리곤 ( 2 - 4 - 3 );
    rf = Priston::Render::projectedGeometry.AddRendFace(v[1], v[3], v[2], face->MatNum, nullptr);

    //텍스쳐 연결
    Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	texRect.right , texRect.bottom,
                                            texRect.right , texRect.top,
                                            texRect.left  , texRect.top );
	return true;
}


/*----------------------------------------------------------------------------*
* World에 판하나를 그리는 함수이다.(판의 방향은 위로 향한다).
*-----------------------------------------------------------------------------*/
bool AssaAddFaceWorld(smFACE2D *face, POINT3D *inAngle)
{
	int x,y,z;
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

    POINT3D inVertex[4];
    POINT3D outVertex[4];

    width = face->width/2;
    height = face->height/2;

	inVertex[0].x   = x-width;
    inVertex[0].y   = y;
    inVertex[0].z   = z+height;

    inVertex[1].x   = x+width;
    inVertex[1].y   = y;
    inVertex[1].z   = z+height;

    inVertex[2].x   = x-width;
    inVertex[2].y   = y;
    inVertex[2].z   = z-height;

    inVertex[3].x   = x+width;
    inVertex[3].y   = y;
	inVertex[3].z   = z-height;

	int index = 0;
	if(inAngle != NULL)
	{
		inVertex[0].x   = -width;
		inVertex[0].y   = 0;
		inVertex[0].z   = height;

		inVertex[1].x   = width;
		inVertex[1].y   = 0;
		inVertex[1].z   = height;

		inVertex[2].x   = -width;
		inVertex[2].y   = 9;
		inVertex[2].z   = -height;

		inVertex[3].x   = width;
		inVertex[3].y   = 0;
		inVertex[3].z   = -height;

		POINT3D angle;
		angle.x = (int)inAngle->x;
		angle.y = (int)inAngle->y;
		angle.z = (int)inAngle->z;

		angle.x = angle.x & ANGCLIP;
		angle.y = angle.y & ANGCLIP;
		angle.z = angle.z & ANGCLIP;

		smMATRIX inRotXMatrix;
		smMATRIX inRotYMatrix;
		smMATRIX inRotZMatrix;

		smMATRIX outMatrix;
		smIdentityMatrix(outMatrix);
		smIdentityMatrix(inRotXMatrix);
		smIdentityMatrix(inRotYMatrix);
		smIdentityMatrix(inRotZMatrix);

		smRotateXMatrix(inRotXMatrix, angle.x);
		smRotateYMatrix(inRotYMatrix, angle.y);
		smRotateZMatrix(inRotZMatrix, angle.z);

		smMatrixMult(outMatrix, inRotXMatrix, inRotYMatrix);
		smMatrixMult(outMatrix, outMatrix, inRotZMatrix);

		for(index = 0; index < 4; index++)
		{
			outVertex[index].x = inVertex[index].x * outMatrix._11 +
								 inVertex[index].y * outMatrix._21 +
								 inVertex[index].z * outMatrix._31 ;


			outVertex[index].y = inVertex[index].x * outMatrix._12 +
								 inVertex[index].y * outMatrix._22 +
								 inVertex[index].z * outMatrix._32 ;


			outVertex[index].z = inVertex[index].x * outMatrix._13 +
								 inVertex[index].y * outMatrix._23 +
								 inVertex[index].z * outMatrix._33 ;

			outVertex[index].x = outVertex[index].x/fONE+x;
			outVertex[index].y = outVertex[index].y/fONE+y;
			outVertex[index].z = outVertex[index].z/fONE+z;

		}

		memcpy(inVertex, outVertex, sizeof(inVertex));
	}

	//int index;
	for(index = 0; index < 4; index++)
    {
        inVertex[index].x -= Priston::Render::projectedGeometry.CameraPosiX;
        inVertex[index].y -= Priston::Render::projectedGeometry.CameraPosiY;
        inVertex[index].z -= Priston::Render::projectedGeometry.CameraPosiZ;
    }

	for(index = 0; index < 4; index++)
    {
        outVertex[index].x = inVertex[index].x*Priston::Render::projectedGeometry.mCamera._11 +
                             inVertex[index].y*Priston::Render::projectedGeometry.mCamera._21 +
                             inVertex[index].z*Priston::Render::projectedGeometry.mCamera._31;

        outVertex[index].y = inVertex[index].x*Priston::Render::projectedGeometry.mCamera._12 +
                             inVertex[index].y*Priston::Render::projectedGeometry.mCamera._22 +
                             inVertex[index].z*Priston::Render::projectedGeometry.mCamera._32;

        outVertex[index].z = inVertex[index].x*Priston::Render::projectedGeometry.mCamera._13 +
                             inVertex[index].y*Priston::Render::projectedGeometry.mCamera._23 +
                             inVertex[index].z*Priston::Render::projectedGeometry.mCamera._33;

        outVertex[index].x = outVertex[index].x >> FLOATS_EM;
        outVertex[index].y = outVertex[index].y >> FLOATS_EM;
        outVertex[index].z = outVertex[index].z >> FLOATS_EM;

		if(outVertex[index].z < SMFLOAT_DIST_NEARZ)
            return false;
    }


	//렌더링 버텍스 추가 ( 좌표 직접 입력 )
    v[0] = Priston::Render::projectedGeometry.AddRendVertex ( outVertex[0].x , outVertex[0].y , outVertex[0].z, sColor);
    v[1] = Priston::Render::projectedGeometry.AddRendVertex ( outVertex[1].x,  outVertex[1].y , outVertex[1].z, sColor);
    v[2] = Priston::Render::projectedGeometry.AddRendVertex ( outVertex[2].x , outVertex[2].y , outVertex[2].z, sColor);
    v[3] = Priston::Render::projectedGeometry.AddRendVertex ( outVertex[3].x , outVertex[3].y , outVertex[3].z, sColor);

		//첫번째 폴리곤 ( 1 - 2 - 3 );
		rf = Priston::Render::projectedGeometry.AddRendFace(v[0], v[1], v[2], face->MatNum, nullptr);

		//텍스쳐 연결
		Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	face->TexRect.left , face->TexRect.bottom,
									face->TexRect.right , face->TexRect.bottom,
									face->TexRect.left , face->TexRect.top );


		//두번째 폴리곤 ( 2 - 4 - 3 );
		rf = Priston::Render::projectedGeometry.AddRendFace(v[1], v[3], v[2], face->MatNum, nullptr);

		//텍스쳐 연결
		Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	face->TexRect.right , face->TexRect.bottom,
									face->TexRect.right , face->TexRect.top,
									face->TexRect.left , face->TexRect.top );
    return true;
}


/*----------------------------------------------------------------------------*
* 좌표의 리스트를 잇는 폴리곤이다.
*-----------------------------------------------------------------------------*/
bool AssaAddFaceTrace(smFACE2D *face, cASSATrace *assaTrace)
{
    if(face == NULL || assaTrace == NULL)
        return false;

	if(assaTrace->TraceList.size() < 2)
		return FALSE;

	POINT3D destPos;
	POINT3D currentPos;

	std::list<POINT3D>::iterator i;
	i = assaTrace->TraceList.begin();
    destPos.x = i->x;
    destPos.y = i->y;
    destPos.z = i->z;

    int texSizeCount = 0;
    float cellSize = 1.f/(assaTrace->TraceList.size()-1);
    ++i;
	POINT3D OldVertex[2];
    memset(OldVertex, 0, sizeof(OldVertex));

	for (; i != assaTrace->TraceList.end();i++)
    {
		currentPos.x = i->x;
        currentPos.y = i->y;
        currentPos.z = i->z;

		if(AssaGetCameraCoord(currentPos) == FALSE)
			    return FALSE;

		if(AssaGetCameraCoord(destPos) == FALSE)
			    return FALSE;

        smRENDVERTEX *v[4];
	    smRENDFACE	 *rf;

	    short		sColor[4];

        sColor[ SMC_R ] = face->r;
	    sColor[ SMC_G ] = face->g;
	    sColor[ SMC_B ] = face->b;
		sColor[ SMC_A ] = face->Transparency;

        smTEXRECT texRect;
        texRect.left   = 0;
        texRect.top    = (float)texSizeCount*cellSize;
        texRect.right  = 1;
        texRect.bottom = (float)(texSizeCount+1)*cellSize;


        int size;
        size = (int)face->width;
        //size = size << FLOATNS;
        size = size >> 1;

        float dx     = float(destPos.x - currentPos.x); //대상 까지의 x축의 기울기를 구한다.
		float dy     = float(destPos.y - currentPos.y); //대상 까지의 y축의 기울기를 구한다.
		float length = (float)sqrt(dx*dx+dy*dy);        //대상 까지의 거리를 구한다.

        if(length == 0)
            length = 1;

        dx = dx/length*size; //날아가는 파티클의 넓이..
		dy = dy/length*size;

        Priston::Render::Float3 persp;
        persp.x = -dy;
		persp.y = +dx;
        persp.z = 0;
		
		if(texSizeCount == 0)
		{
			v[0] = Priston::Render::projectedGeometry.AddRendVertex ( int(destPos.x-persp.x), int(destPos.y-persp.y), int(destPos.z), sColor );
			v[1] = Priston::Render::projectedGeometry.AddRendVertex ( int(destPos.x+persp.x), int(destPos.y+persp.y), int(destPos.z), sColor );
		}
		else
		{
			v[0] = Priston::Render::projectedGeometry.AddRendVertex ( OldVertex[0].x, OldVertex[0].y, OldVertex[0].z, sColor );
            v[1] = Priston::Render::projectedGeometry.AddRendVertex ( OldVertex[1].x, OldVertex[1].y, OldVertex[1].z, sColor );
		}
        
		OldVertex[0].x = int(currentPos.x-persp.x);
        OldVertex[0].y = int(currentPos.y-persp.y);
        OldVertex[0].z = int(currentPos.z);

        OldVertex[1].x = int(currentPos.x+persp.x);
        OldVertex[1].y = int(currentPos.y+persp.y);
        OldVertex[1].z = int(currentPos.z);

        destPos.x = int(i->x);
        destPos.y = int(i->y);
        destPos.z = int(i->z);

        v[2] = Priston::Render::projectedGeometry.AddRendVertex ( int(currentPos.x-persp.x), int(currentPos.y-persp.y), int(currentPos.z), sColor );
        v[3] = Priston::Render::projectedGeometry.AddRendVertex ( int(currentPos.x+persp.x), int(currentPos.y+persp.y), int(currentPos.z), sColor );

        //첫번째 폴리곤 ( 1 - 2 - 3 );
        rf = Priston::Render::projectedGeometry.AddRendFace(v[0], v[1], v[2], face->MatNum, nullptr);

        //텍스쳐 연결
        Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0,	texRect.left , texRect.top,
                            texRect.right , texRect.top,
                            texRect.left , texRect.bottom );


        //두번째 폴리곤 ( 2 - 4 - 3 );
        rf = Priston::Render::projectedGeometry.AddRendFace(v[1], v[3], v[2], face->MatNum, nullptr);

        //텍스쳐 연결
        Priston::Render::projectedGeometry.AddRendTempTexLink( rf , 0, texRect.right , texRect.top,
                                                texRect.right , texRect.bottom,
                                                texRect.left  , texRect.bottom );

        texSizeCount++;
	}
	return true;
}


/*----------------------------------------------------------------------------*
* //캐릭터의 오브젝트의 위치를 찾는 함수..
* character: 얻고자 하는 캐릭터 포인터..
* obj: 얻고자 하는 오브젝트 포인트
* outObjPos: 오브젝트의 위치를 받을 POINT3D
*-----------------------------------------------------------------------------*/
bool AssaSearchObjPos(smCHAR *character, smLib3d::Pose *pose, smLib3d::Index node, POINT3D *position)
{
    return AssaSearchObjPos(character, pose, node, position, 0);
}

/*----------------------------------------------------------------------------*
* //캐릭터의 오브젝트의 위치를 찾는 함수..
* character: 얻고자 하는 캐릭터 포인터..
* obj: 얻고자 하는 오브젝트 포인트
* outObjPos: 오브젝트의 위치를 받을 POINT3D
* length: 아래,위 길이 보정..
*-----------------------------------------------------------------------------*/
bool AssaSearchObjPos(smCHAR *character, smLib3d::Pose *pose, smLib3d::Index node, POINT3D *position, int length)
{
    if (!character || !position || !pose) return false;
    POINT3D rotation = character->Angle;
    rotation.y = (ANGLE_180 - rotation.y) & ANGCLIP;
    smLib3d::Matrix world;
    if (!character->GetNodeTransform(*pose, node, character->frame, rotation, world)) return false;
    const auto point = smLib3d::TransformPoint(world, {0, length / double(fONE), 0});
    *position = {int(point.x * fONE), int(point.y * fONE), int(point.z * fONE)};
    return true;
}

/*----------------------------------------------------------------------------*
* //캐릭터의 무기의 위치를 찾는 함수
* character: 캐릭터 포인터..
* outWeaponPos: 무기의 위치를 받을 POINT3D
* u: 무기의 상대적 위치 (0-1 사이) 0.5이면 무기의 중앙 위치를 얻는다..
*-----------------------------------------------------------------------------*/
bool AssaSearchWeaponPos(smCHAR *character, POINT3D *outWeaponPos, float u)
{
	if(character == NULL)
		return false;

	smLib3d::Matrix sampledWorld;
    const smLib3d::Matrix *mWorld = &sampledWorld;
    smLib3d::Vec3 attachmentPoint;

	
	POINT3D pBot;
	pBot.x = 0;
	pBot.y = 0;
	
	if(character->ShootingFlag)
	{
		outWeaponPos->x = character->ShootingPosi.x;
		outWeaponPos->y = character->ShootingPosi.y;
		outWeaponPos->z = character->ShootingPosi.z;
		return true;
	}

	if((character->HvRightHand.dwItemCode & sinITEM_MASK2) == sinWT1)
	{
		pBot.z = -character->HvRightHand.SizeMax+int((float)character->HvRightHand.SizeMax*u);
	}
	else
	{
		pBot.z = character->HvRightHand.SizeMax-int((float)character->HvRightHand.SizeMax*u);
	}
		
	POINT3D angle;
	memcpy( &angle, &character->Angle , sizeof( POINT3D ) );
	angle.y = (-angle.y+ANGLE_180)&ANGCLIP;
	
	{ if (!character->GetNodeTransform(character->HvRightHand.Socket, character->frame, POINT3D{angle.x, angle.y, angle.z}, sampledWorld)) return FALSE; }
	attachmentPoint = smLib3d::TransformPoint(*mWorld, {pBot.x / double(fONE), pBot.z / double(fONE), pBot.y / double(fONE)});

	outWeaponPos->x = int(attachmentPoint.x * fONE);
	outWeaponPos->z = int(attachmentPoint.z * fONE);
	outWeaponPos->y = int(attachmentPoint.y * fONE);

	return true;
}


/*----------------------------------------------------------------------------*
*					        이미지 테스트 
*-----------------------------------------------------------------------------*/	
static char sinDecode[512];
static char sinLine[512];
int AssaTestEffectImage()
{

	char *szFilePath = "image\\Sinimage\\AssaEffect\\AssaTest.INI"; 

	FILE	*fp;
	char strBuff[64];

	char *p;
	int Count = 0;
	int NextFlag = 0;
	int Index = 0;
	int sinMeshCount = 0 ; //Mesh의 갯수 

	fp = fopen( szFilePath , "rb" );
	if ( fp==NULL ) return FALSE;


	while( !feof( fp ) )					//  feof: file end까지 읽어라 
	{
		NextFlag = 0;
		if( fgets( sinLine, 255, fp ) == NULL)	
			break;

		p = GetWord( sinDecode , sinLine);
		
		//pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	 " " 묶인 스트링을 같이 찾을때 쓰임

		if ( !NextFlag && lstrcmp( sinDecode , "*파일이름" )==0 ) {
			char boneName2[8];
			char MeshName[32];
			memset(boneName2, 0, sizeof(boneName2));
			memcpy(boneName2, strBuff, 2);
			p=GetWord(strBuff,p);
			if(_stricmp(boneName2, "b_") == 0){ //Bone 인지를 가려낸다 
				cAssaEffect[Index]->Bone = 1;  //Bone 일경우 Bone을 먼저읽고 Mesh를 읽는다 
				Index = SetAssaEffect(0,strBuff,lpCurPlayer,0,0);
				Priston::Text::Copy(MeshName,&strBuff[2]);
				Index = SetAssaEffect(0,MeshName,lpCurPlayer,0,0);

			}
			else{
				Index = SetAssaEffect(0,strBuff,lpCurPlayer,0,0); //Mesh를 읽는다
			}

			/////////// Angle값을 보정해준다 
			cAssaEffect[Index]->Angle.y = (-(lpCurPlayer->Angle.y&ANGCLIP)+ANGLE_180)&ANGCLIP; //자신의 방향으로 오브젝트를찍는다 
			NextFlag = TRUE;

		}

		if ( !NextFlag && lstrcmp( sinDecode , "*프레임" )==0 ) {
			p=GetWord(strBuff,p);
			cAssaEffect[Index]->AniMaxCount = atoi(strBuff);
			NextFlag = TRUE;

		}

		if ( !NextFlag && lstrcmp( sinDecode , "*프레임딜레이" )==0 ) {
			p=GetWord(strBuff,p);
			cAssaEffect[Index]->AniDelayTime = atoi(strBuff);
			NextFlag = TRUE;

		}
		if ( !NextFlag && lstrcmp( sinDecode , "*높이" )==0 ) {
			p=GetWord(strBuff,p);
			cAssaEffect[Index]->Posi.y += atoi(strBuff);
			NextFlag = TRUE;

		}

	}
	if (fp) fclose(fp);
	return TRUE;

}
