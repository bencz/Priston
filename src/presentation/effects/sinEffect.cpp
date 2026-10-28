/*----------------------------------------------------------------------------*
*	파일명 :  sinEffect.cpp	
*	하는일 :  이펙트 관련 작업 
*	작성일 :  최종업데이트 2002년 6월
*	적성자 :  박상열 
*-----------------------------------------------------------------------------*/	
#include "app/sinLinkHeader.h"
#include "presentation/effects/EffectRandom.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderMath.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

/*----------------------------------------------------------------------------*
*						    이펙트 전역변수 
*-----------------------------------------------------------------------------*/	
sinEFFECT				sinEffect[SIN_MAX_EFFECT];
sinEFFECT_ZDEPTH		sinEffect_ZDepth[SIN_MAX_EFFECT];
sinEFFECT_PROCESS		sinEffect_Process[SIN_MAX_PROCESS];
smTEXRECT sinTexRect =	{0.0f,1.0f,0.0f,1.0f};

/////////테스트 버텍스 
Priston::Render::ScreenVertex tlVertex[20];
/*----------------------------------------------------------------------------*
*						      페이스 셋팅 
*-----------------------------------------------------------------------------*/	
smFACE2D sinSetFace(int Mat,int x , int y, int z, int w, int h ,
					int R , int G , int B , int A )
{
	smFACE2D tFace;

	tFace.MatNum = Mat;
	tFace.x = x;
	tFace.y = y;
	tFace.z = z;

	tFace.width  = w;
	tFace.height = h;

	tFace.TexRect.left   = sinTexRect.left;
	tFace.TexRect.top    = sinTexRect.top;
	tFace.TexRect.right  = sinTexRect.right;
	tFace.TexRect.bottom = sinTexRect.bottom;


	tFace.r = R;
	tFace.g = G;
	tFace.b = B;
	tFace.Transparency = A;

	return tFace;
}

/*----------------------------------------------------------------------------*
*						      이펙트 실행 
*-----------------------------------------------------------------------------*/	
int sinStartEffect(int Name , int x , int y, int z)
{

	switch(Name){  
		case SIN_EFFECT_RAGE_OF_SINBARAM:	//레이지 오브 신바람 
//			sinSetEffectProcess(SIN_EFFECT_RAGE_OF_SINBARAM,x,y,z);
//			sinSetEffect(SIN_EFFECT_WIDE_LINE,x,y,z,1000,0);
//			sinSetEffect(SIN_PARTICLE_SPOUT,x,y,z,1000,0);		 	 
//			sinSetEffect(SIN_EFFECT_RISE_LINE,x,y,z,2,0);		  	 
			sinSetEffect(SIN_PARTICLE_ROTATE_RISE,x,y-10000,z,1000,0,1000);	          	  	 
 
		break;

	}
	
	return TRUE;
}
/*----------------------------------------------------------------------------*
*						      이펙트를 셋팅한다 
*-----------------------------------------------------------------------------*/	

int Count2 = 0;
int sinSetEffect(int CODE , int x, int y, int z , int Size , int Color ,int AngleY )
{
	int i,ResultSize;
	for(i = 0 ; i < SIN_MAX_EFFECT ; i++){
		if(sinEffect[i].State == SIN_EFFECT_DEAD){
			sinEffect[i].State = SIN_EFFECT_ALIVE;
			sinEffect[i].CODE = CODE;
			sinEffect[i].Color = Color; 
			switch(sinEffect[i].CODE){
				case SIN_PARTICLE_SPOUT:		//분출 
					ResultSize = Size+EffectRandom()%Size;                     
					sinEffect[i].sinFace = sinSetFace(cSin3D.MatParticleGold[0] ,x+SIN_RAND_1000-1000,y+SIN_RAND_1000,z+SIN_RAND_1000-1000,ResultSize,ResultSize,255,255,255,255);
					sinEffect[i].MoveGravity = SIN_RAND_100;
					sinEffect[i].LifeTime_MAX = SIN_RAND_100+50;
					sinEffect[i].RotateRadian = EffectRandom()%4096;    
					sinEffect[i].RotateDistance = sinEffect[i].MoveGravity+10; 


				break;
				case SIN_PARTICLE_GATHER:		//모임

				break;
				case SIN_PARTICLE_ROTATE_RISE:	//회전 상승
					Count2++;    
					if(Count2 < 2)break; 
					Count2 = 0;

					ResultSize = Size+EffectRandom()%Size;           
	
					sinEffect[i].MoveGravity = SIN_RAND_100; 
					sinEffect[i].LifeTime_MAX = SIN_RAND_100+80; 
					sinEffect[i].RotateRadian = EffectRandom()%4096;    
					sinEffect[i].RotateDistance = sinEffect[i].MoveGravity+10;      

					sinEffect[i].MoveAngle.x = GetCos[ i*256&ANGCLIP ] + (AngleY+8*256)*GetSin[ i*256&ANGCLIP ];     
					sinEffect[i].MoveAngle.z = -GetSin[ i*256&ANGCLIP ] +(AngleY+8*256)*GetCos[ i*256&ANGCLIP ];

					sinEffect[i].MoveAngle.x >>=16;    
					sinEffect[i].MoveAngle.z >>=16; 

					
					sinEffect[i].sinFace = sinSetFace(cSin3D.MatParticleBlue[0] ,x+SIN_RAND_1000-1000+sinEffect[i].MoveAngle.x,
						y+SIN_RAND_1000,z+SIN_RAND_1000-1000+sinEffect[i].MoveAngle.z,ResultSize,ResultSize,255,255,255,255);

					sinEffect[i].sinFace.r = EffectRandom()%256;
					sinEffect[i].sinFace.g = EffectRandom()%256;
					//sinEffect[i].sinFace.b = EffectRandom()%256;

					//sinEffect[i].sinFace.r = EffectRandom()%256;




				break;
				case SIN_PARTICLE_WIDE:			//퍼지는 형 

				break;
				case SIN_EFFECT_WIDE_LINE:		//넓게 퍼지는 라인 
					sinEffect[i].ObjectMat = cSin3D.MatEffectLine;  
					sinEffect[i].ObjectSize.x = 2*256; 
					sinEffect[i].ObjectSize.z = 16*256;

					sinCreateEffectObject(&sinEffect[i]); //오브젝트를 생성한다 
					sinEffect[i].LifeTime_MAX = 1000;

					sinEffect[i].ObjectPosi.x = x;
					sinEffect[i].ObjectPosi.y = y;
					sinEffect[i].ObjectPosi.z = z;

					sinEffect[i].MoveAngle.x = ((EffectRandom()%(4096/2))-ANGLE_90)&ANGCLIP; 
					sinEffect[i].MoveAngle.z = 0;
					sinEffect[i].MoveAngle.y = EffectRandom()%4096;
//					sinEffect[i].MoveAngle.y = (-sinEffect[i].MoveAngle.y+ANGLE_180)&ANGCLIP; 

					sinEffect[i].MoveSpeed.x = 0; 
					sinEffect[i].MoveSpeed.z = 256; 
					sinEffect[i].MoveSpeed.y = 0;

				break;

				case SIN_EFFECT_RISE_LINE:

					sinEffect[i].ObjectMat = cSin3D.MatEffectLine;  
					sinEffect[i].ObjectSize.x = 2*256; 
					sinEffect[i].ObjectSize.z = (Size*16)*256;

					sinCreateEffectObject(&sinEffect[i]); //오브젝트를 생성한다 
					sinEffect[i].LifeTime_MAX = 1000;

					sinEffect[i].ObjectPosi.x = x;
					sinEffect[i].ObjectPosi.y = y;
					sinEffect[i].ObjectPosi.z = z;

					sinEffect[i].MoveAngle.x = ANGLE_270;  
					sinEffect[i].MoveAngle.z = 0;
					sinEffect[i].MoveAngle.y = AngleY; 


//					sinEffect[i].MoveAngle.y = (-sinEffect[i].MoveAngle.y+ANGLE_180)&ANGCLIP; 

					sinEffect[i].MoveSpeed.x = 0; 
					sinEffect[i].MoveSpeed.z = 256; 
					sinEffect[i].MoveSpeed.y = 0;

				break;

			}
			return i+1;

		}

	}

	return TRUE;
}

/*----------------------------------------------------------------------------*
*								 이펙트를 움직인다
*-----------------------------------------------------------------------------*/	
int Count5 = 0;
int sinMoveEffect(sinEFFECT *pEffect)
{
	switch(pEffect->CODE){ 
		case SIN_PARTICLE_SPOUT: 
			pEffect->MoveGravity -=2;

			pEffect->MoveAngle.x = GetCos[ pEffect->RotateRadian&ANGCLIP ] + pEffect->RotateDistance*GetSin[ pEffect->RotateRadian&ANGCLIP ];  
			pEffect->MoveAngle.z = -GetSin[ pEffect->RotateRadian&ANGCLIP ] + pEffect->RotateDistance*GetCos[ pEffect->RotateRadian&ANGCLIP ];

			pEffect->MoveAngle.x >>=16;  
			pEffect->MoveAngle.z >>=16; 

			pEffect->sinFace.x += pEffect->MoveAngle.x;//+pEffect->MoveSpeed.x;
			pEffect->sinFace.z += pEffect->MoveAngle.z;//+pEffect->MoveSpeed.z;
			pEffect->sinFace.y += pEffect->MoveGravity;
			

		break;
		case SIN_PARTICLE_GATHER:

		break;
		case SIN_PARTICLE_ROTATE_RISE:
			Count5++;
			if(Count5 > 100 )Count5 = 0; 

			pEffect->MoveGravity +=2;   

			pEffect->MoveAngle.x = GetCos[ pEffect->RotateRadian*256*Count5&ANGCLIP ] + (pEffect->RotateDistance/2)*GetSin[ pEffect->RotateRadian*256*Count5&ANGCLIP ];  
			pEffect->MoveAngle.z = -GetSin[ pEffect->RotateRadian*256*Count5&ANGCLIP ] + (pEffect->RotateDistance/2)*GetCos[ pEffect->RotateRadian*256*Count5&ANGCLIP ]; 

			pEffect->MoveAngle.x >>=16;  
			pEffect->MoveAngle.z >>=16; 

			pEffect->sinFace.x += pEffect->MoveAngle.x;//+pEffect->MoveSpeed.x;
			pEffect->sinFace.z += pEffect->MoveAngle.z;//+pEffect->MoveSpeed.z;
			pEffect->sinFace.y += pEffect->MoveGravity;


		break;
		case SIN_PARTICLE_WIDE:
			//pEffect->sinAngle += 100;

		break;

		case SIN_EFFECT_WIDE_LINE: 

			sinGetMoveLocation(pEffect); 
/*

  			GetMoveLocation( 0 , 0, 256, pEffect->MoveAngle.x, pEffect->MoveAngle.y, 0 );
			pEffect->ObjectPosi.x += GeoResult_X;
			pEffect->ObjectPosi.y += GeoResult_Y;
			pEffect->ObjectPosi.z += GeoResult_Z;
*/
/*
			pEffect->MoveRotate.x = GetSin[pEffect->MoveSpeed&ANGCLIP];
			pEffect->MoveRotate.y = GetCos[pEffect->MoveAngle&ANGCLIP];

			pEffect->MoveRotate.x >>= 16;
			pEffect->MoveRotate.y >>= 16;

			pEffect->sinFace.x += pEffect->MoveRotate.x;
			pEffect->sinFace.y += pEffect->MoveRotate.y;

/*
			pEffect->MoveRotate.x = pEffect->sinFace.x+GetSin[pEffect->MoveAngle&ANGCLIP];
			pEffect->MoveRotate.y = pEffect->sinFace.y+GetCos[pEffect->MoveAngle&ANGCLIP];

			pEffect->MoveRotate.x >>= 16;
			pEffect->MoveRotate.y >>= 16;

			pEffect->sinFace.x += pEffect->MoveRotate.x;
			pEffect->sinFace.y += pEffect->MoveRotate.y;
*/
		break;

	}
	return TRUE;
}

/*----------------------------------------------------------------------------*
*						      이펙트 애니메이션 
*-----------------------------------------------------------------------------*/	
int sinEffectAni(sinEFFECT *pEffect)
{
	//파티클일경우 애니메이션
	if((pEffect->CODE & sinEFFECT_MASK2 ) == SIN_EFFECT_PARTICLE) {
		if((pEffect->LifeTime % 7 ) == 0 ){
			pEffect->AniCount++;
			if(pEffect->AniCount > 3)pEffect->AniCount = 0;
			switch(pEffect->Color){
				case SIN_PARTICLE_COLOR_GOLD:
					pEffect->sinFace.MatNum = cSin3D.MatParticleGold[pEffect->AniCount];

				break;
				case SIN_PARTICLE_COLOR_BLUE:
					pEffect->sinFace.MatNum = cSin3D.MatParticleBlue[pEffect->AniCount];

				break;
				case SIN_PARTICLE_COLOR_RED:
					pEffect->sinFace.MatNum = cSin3D.MatParticleRed[pEffect->AniCount];

				break;
				case SIN_PARTICLE_COLOR_GREEN:
					pEffect->sinFace.MatNum = cSin3D.MatParticleGreen[pEffect->AniCount];

				break;

			}
		}
	}

	return TRUE;
}
/*----------------------------------------------------------------------------*
*						      이펙트 실행 
*-----------------------------------------------------------------------------*/	
int sinActiveEffect()
{
	int i ;
	for(i = 0 ; i < SIN_MAX_EFFECT ; i++){ 
		if(sinEffect[i].State == SIN_EFFECT_ALIVE){
			sinEffect[i].LifeTime++;   
			if((sinEffect[i].LifeTime_MAX - sinEffect[i].LifeTime) < 120)
				sinEffect[i].TypeFade = SIN_EFFECT_TYPE_FADEOUT;
			 
			if(sinEffect[i].LifeTime >= sinEffect[i].LifeTime_MAX){
				sinEffect[i] = {}; //이펙트를 초기화한다
				continue;
			}

			switch(sinEffect[i].TypeSize){
				case SIN_EFFECT_TYPE_EXPAND:		
					sinEffect[i].sinFace.width  += sinEffect[i].ChangeSize;
					sinEffect[i].sinFace.height += sinEffect[i].ChangeSize;
				break;
				case SIN_EFFECT_TYPE_DECREASE:	
					sinEffect[i].sinFace.width  -= sinEffect[i].ChangeSize;
					sinEffect[i].sinFace.height -= sinEffect[i].ChangeSize;
				break;
			}

			switch(sinEffect[i].TypeFade){
				case SIN_EFFECT_TYPE_FADEON:
					sinEffect[i].sinFace.Transparency +=2;

				break;
				case SIN_EFFECT_TYPE_FADEOUT:	
					sinEffect[i].sinFace.Transparency -=2;

				break;

			}
			//이펙트 애니메이션 
			sinEffectAni(&sinEffect[i]);
			//이펙트 Move
			sinMoveEffect(&sinEffect[i]);

		}

	}
	sinEffectProcess();
	return TRUE;
}

/*----------------------------------------------------------------------------*
*						      소 팅 
*-----------------------------------------------------------------------------*/	
int sinSortEffectDepth(sinEFFECT_ZDEPTH *list, int num)
{
    // Historical API: num is the last occupied index, not the entry count.
    if (num <= 0) return TRUE;
    const auto count = static_cast<std::size_t>(num) + 1;
    if (count <= 64)
    {
        for (std::size_t i = 1; i < count; ++i)
        {
            const auto value = list[i];
            auto j = i;
            while (j > 0 && list[j - 1].ZDepth < value.ZDepth)
            {
                list[j] = list[j - 1];
                --j;
            }
            list[j] = value;
        }
        return TRUE;
    }

    // Retain capacity across effect families and frames; no allocation after
    // reaching the largest queue. Scratch is independent for each caller thread.
    thread_local std::vector<sinEFFECT_ZDEPTH> scratch;
    if (scratch.size() < count) scratch.resize(count);
    auto *source = list;
    auto *destination = scratch.data();
    for (unsigned shift = 0; shift < 32; shift += 8)
    {
        const auto bucket = [shift](const sinEFFECT_ZDEPTH &entry) {
            // Signed descending depth mapped to unsigned ascending radix keys.
            return ((static_cast<std::uint32_t>(entry.ZDepth) ^ 0x7fffffffu) >> shift) & 255u;
        };
        std::array<std::size_t, 256> offsets{};
        for (std::size_t i = 0; i < count; ++i) ++offsets[bucket(source[i])];
        if (offsets[bucket(source[0])] == count) continue;
        std::size_t offset = 0;
        for (auto &frequency : offsets)
        {
            const auto size = frequency;
            frequency = offset;
            offset += size;
        }
        // Forward scatter is stable, including equal depths and repeated IDs.
        for (std::size_t i = 0; i < count; ++i)
            destination[offsets[bucket(source[i])]++] = source[i];
        std::swap(source, destination);
    }
    if (source != list) std::copy_n(source, count, list);
    return TRUE;
}

/*----------------------------------------------------------------------------*
*						      이펙트 Draw
*-----------------------------------------------------------------------------*/	
int Count;
int sinDrawEffect(int x, int y,int z,int ax, int ay, int az)
{


	sinPosi2.x = x;
	sinPosi2.y = y;
	sinPosi2.z = z;

	sinAngle2.x = ax;
	sinAngle2.y = ay;
	sinAngle2.z = az;

	
	int i;
	Count=0;
	POINT3D tPosi , tAngle; 

	tPosi.x = x;
	tPosi.y = y;
	tPosi.z = z;
	tAngle.x = ax;
	tAngle.y = ay;
	tAngle.z = az;
	
	for(i = 0 ; i < SIN_MAX_EFFECT ; i++){ 
		if(sinEffect[i].State == SIN_EFFECT_ALIVE){
			Priston::Render::projectedGeometry.SetCameraPosi(x,y,z,ax,ay,az);
			auto &entry = sinEffect_ZDepth[Count++];
			if(sinEffect[i].MeshFlag)
				entry.ZDepth = Priston::Render::projectedGeometry.GetDepthZ(sinEffect[i].ObjectPosi.x, sinEffect[i].ObjectPosi.y, sinEffect[i].ObjectPosi.z);
			else
				entry.ZDepth = Priston::Render::projectedGeometry.GetDepthZ(sinEffect[i].sinFace.x, sinEffect[i].sinFace.y, sinEffect[i].sinFace.z);
			entry.Index = i+1;
		}
	}
	//소팅을한다 
	sinSortEffectDepth(sinEffect_ZDepth,Count-1);
	for(i = 0 ; i < Count ; i++)
	{    
		if(sinEffect_ZDepth[i].Index && sinEffect[sinEffect_ZDepth[i].Index-1].State == SIN_EFFECT_ALIVE)
		{
			if(sinEffect[sinEffect_ZDepth[i].Index-1].MeshFlag)
			{
				renderDevice.BeginScene();

				POINT3D angle;
				memcpy( &angle , &sinEffect[sinEffect_ZDepth[i].Index-1].MoveAngle , sizeof( POINT3D ) );

				angle.y = (-angle.y+ANGLE_180)&ANGCLIP; 

                const auto &position = sinEffect[sinEffect_ZDepth[i].Index-1].ObjectPosi;
                auto transform = Priston::Render::BuildModelTransform(position, angle);
                // Source Y is native Z. Preserve the existing fourfold local-axis stretch.
                for (unsigned row = 0; row < 3; ++row) transform(row, 2) *= 4;
                if (sinEffect[sinEffect_ZDepth[i].Index-1].Mesh)
                    renderDevice.DrawMesh(*sinEffect[sinEffect_ZDepth[i].Index-1].Mesh, transform, position, tPosi, tAngle);
				renderDevice.EndScene();
			}
			else
				cSin3D.sinDrawTexture(x,y,z,ax,ay,az,&sinEffect[sinEffect_ZDepth[i].Index-1].sinFace,sinEffect[sinEffect_ZDepth[i].Index-1].FaceAngle);
			sinEffect_ZDepth[i].Index = 0;

		}

	}

	return TRUE;
}


/*----------------------------------------------------------------------------*
*						     이펙트 Process
*-----------------------------------------------------------------------------*/	
int sinEffectProcess()
{
	int i,j;
	int px,pz,py=0;
	for(i = 0; i < SIN_MAX_PROCESS ; i++){
		if(sinEffect_Process[i].Kind){
			sinEffect_Process[i].Time++;
			switch(sinEffect_Process[i].Kind){
				case SIN_EFFECT_RAGE_OF_SINBARAM:     
					if(sinEffect_Process[i].Time == 1){
						for(j = 0 ; j < 40 ; j++){    
							px = GetCos[ j*128&ANGCLIP ] + 256*16*GetSin[ j*128&ANGCLIP ];  
							pz = -GetSin[ j*128&ANGCLIP ] + 256*16*GetCos[ j*128&ANGCLIP ];

							px >>=16;     
							pz >>=16;  
					
							sinEffect_Process[i].Index[j] = sinSetEffect(SIN_EFFECT_RISE_LINE,sinEffect_Process[i].Posi.x+px,sinEffect_Process[i].Posi.y,
									sinEffect_Process[i].Posi.z+pz,2,0,j*128&ANGCLIP);		  	 
						}

					}
					if(sinEffect_Process[i].Time > 150){
						for(j = 0 ; j < 40 ; j++){    
							sinEffect[sinEffect_Process[i].Index[j]-1] = {};

							//sinEffect[sinEffect_Process[i].Index[j]-1].
							//sinEffect[sinEffect_Process[i].Index[j]-1].

						}
					}
					
					/*
					sinSetEffect(SIN_PARTICLE_SPOUT,sinEffect_Process[i].Posi.x,sinEffect_Process[i].Posi.y+sinEffect_Process[i].Time*150,
						sinEffect_Process[i].Posi.z,1000,0);
					*/
					if(sinEffect_Process[i].Time >= 300)sinEffect_Process[i].Kind = 0;
 
				break;
	

			}

		}

	}
	return TRUE;
}

int sinSetEffectProcess(int Kind , int x, int y , int z) //셋팅
{
	int i;
	for(i = 0 ; i < SIN_MAX_PROCESS ; i++){
		if(!sinEffect_Process[i].Kind){
			sinEffect_Process[i].Kind = Kind;
			sinEffect_Process[i].Time = 0;
			sinEffect_Process[i].Posi.x = x;
			sinEffect_Process[i].Posi.y = y;
			sinEffect_Process[i].Posi.z = z;
			memset(sinEffect_Process[i].Index,0,sizeof(int)*100);
			break;

		}

	}
	return TRUE;
}
/*----------------------------------------------------------------------------*
*						     이펙트 Object생성
*-----------------------------------------------------------------------------*/	
std::shared_ptr<const Priston::Render::ActorFrameMesh> sinCreateEffectQuad(int widthFixed, int heightFixed, int material)
{
    using namespace Priston::Render;
    smMaterial[material].SelfIllum = 1;
    smMaterial[material].TwoSide = TRUE;
    const float width = static_cast<float>(widthFixed) / fONE;
    const float height = static_cast<float>(heightFixed) / fONE;
    std::vector<WorldVertex> vertices(4);
    for (unsigned corner = 0; corner < 4; ++corner)
    {
        auto &vertex = vertices[corner];
        vertex.x = (corner & 1) ? width : -width;
        vertex.z = (corner & 2) ? height : -height;
        vertex.ny = -1;
        vertex.light[0] = vertex.light[1] = vertex.light[2] = 208;
        vertex.light[3] = 255;
        vertex.uv[0][0] = (corner & 1) ? 1.0f : 0.0f;
        vertex.uv[0][1] = (corner & 2) ? 1.0f : 0.0f;
    }
    std::vector<unsigned> indices{0, 1, 2, 2, 1, 3};
    std::vector<MeshBatch> batches(1);
    FillMeshBatchMaterial(&batches[0], smMaterialGroup, material);
    batches[0].indexCount = 6;
    auto mesh = std::make_shared<ActorFrameMesh>();
    mesh->SetData(vertices, indices, batches);
    return mesh;
}

int sinCreateEffectObject(sinEFFECT *pEffect)
{
    pEffect->Mesh = sinCreateEffectQuad(pEffect->ObjectSize.x, pEffect->ObjectSize.z, pEffect->ObjectMat);
    pEffect->MeshFlag = 1;
    return TRUE;
}

/*----------------------------------------------------------------------------*
*					이동된 지역 좌표값을 구한다
*-----------------------------------------------------------------------------*/	

#define SHHH_ANGF_SFLOAT	(5+FLOATNS) //임시 

int sinGetMoveLocation(sinEFFECT *pEffect)
{

	int i,j,k;
	int dx,dy,dz;

	int sinX, sinY, sinZ;
	int cosX, cosY, cosZ;

	pEffect->MoveAngle.x &=ANGCLIP;
	pEffect->MoveAngle.y &=ANGCLIP;
	pEffect->MoveAngle.z &=ANGCLIP;

	sinX = sdGetSin[pEffect->MoveAngle.x]>>2;
	sinY = sdGetSin[pEffect->MoveAngle.y]>>2;
	sinZ = sdGetSin[pEffect->MoveAngle.z]>>2;
	cosX = sdGetCos[pEffect->MoveAngle.x]>>2;
	cosY = sdGetCos[pEffect->MoveAngle.y]>>2;
	cosZ = sdGetCos[pEffect->MoveAngle.z]>>2;

	// now Z axis rotation
    i = (pEffect->MoveSpeed.x * cosZ - pEffect->MoveSpeed.y * sinZ) >> SHHH_ANGF_SFLOAT;
    j = (pEffect->MoveSpeed.x * sinZ + pEffect->MoveSpeed.y * cosZ) >> SHHH_ANGF_SFLOAT;
	k = pEffect->MoveSpeed.z;

	// now X axis rotation
    dy = (j * cosX - k * sinX) >> SHHH_ANGF_SFLOAT;
    dz = (j * sinX + k * cosX) >> SHHH_ANGF_SFLOAT;
	k = dz;

	// now Y axis
    dx = (k * sinY + i * cosY) >> SHHH_ANGF_SFLOAT;
    dz = (k * cosY - i * sinY) >> SHHH_ANGF_SFLOAT;

	pEffect->ObjectPosi.x +=dx;
	pEffect->ObjectPosi.y +=dy;
	pEffect->ObjectPosi.z +=dz;

	return TRUE;
}


//////////// 테스트용 Text
int EffectTestDrawText()
{
	HDC	hdc;

	char strBuff[128];
	memset(strBuff,0,sizeof(strBuff));
	renderDevice.GetUiTextDC(&hdc);
	SelectObject( hdc, sinFont);
    SetBkMode( hdc, TRANSPARENT );
	SetTextColor( hdc, RGB(255,255,255) );

//	wsprintf(strBuff,"%d",Count);
//	dsTextLineOut(hdc,300,400,strBuff,lstrlen(strBuff));

	renderDevice.ReleaseUiTextDC(hdc);
	return TRUE;

}
