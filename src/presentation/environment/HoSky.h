#ifndef _HO_SKY_H_
#define _HO_SKY_H_

#include <vector>
#include <list>
#include <string>
#include <optional>
#include <filesystem>
#include <smLib3d/Library.h>
#include "presentation/environment/SkyLighting.h"

// What a sky layer shows: the dome's colour, the sun or moon, clouds, distant
// hills, horizon haze, or anything else (special skies). The sky file may
// name it ("Role: space"); otherwise its file name tells.
enum class SkyLayerRole { Other, Space, Sun, Moon, Clouds, Hill, Haze };
SkyLayerRole SkyLayerRoleFromName(const std::string &fileName);
SkyLayerRole SkyLayerRoleFromKeyword(const char *keyword);

#define		USER_SKY_ADD_CODE		10000						//코드값이 겹쳐서 더해주는 코드값 (하늘 코드값과 던젼 코드값이 겹쳐서)


//읽어 들인 리소스 정보
struct skyResInfo
{
	std::string		resName;			//읽어들일 리소스의 이름
	int				fadeSlowFlag;		//Fade를 늦게 하는 Sky 요소(Fade를 같이 할경우 메시의 라인이 보인다)
	std::shared_ptr<const smLib3d::Model> stageSky;			//실제로 읽어 들인 리소스
	std::optional<smLib3d::Pose> pose;
	std::filesystem::path directory;

	int colorR, colorG, colorB, colorA;
	SkyLayerRole role = SkyLayerRole::Other;

	skyResInfo()
	{
		fadeSlowFlag = 0;
		colorR = 255;
		colorG = 255;
		colorB = 255;
		colorA = 255;
	}
};


//하늘 하나에 대한 Res들
class HoSkyDrawInfo
{
public:
	int LightColorR; 
	int LightColorG; 
	int LightColorB;
	int	LightDark;
	int	LightDelay;
	
	bool	FogFlag;
	int		FogColorR;
	int		FogColorG;
	int		FogColorB;
	int		FogColorA;

	int		FogStartPos;
	int		FogEndPos;

	int		ChangeSkyNum;
	int		ChangeSkyTime;
	BOOL	ChangeNextSkyEnd;
	
	BOOL	ClippingFlag;
	std::vector<skyResInfo> SkyResInfoList;
	// "Atmosphere: hybrid|painted" in the sky file; -1 when absent.
	int		AtmosphereMode = -1;
	// "Clouds: share" of a physical fair-weather sky; negative when absent.
	float	CloudCover = -1.0f;

	// An open-field sky: the physical atmosphere replaces its dome, sun, moon
	// and clouds while its hills (seen through the air) and haze stay painted. Unless the sky file
	// says otherwise, a sky with a dome and hills and no special layer.
	bool	PhysicalSky() const;

	HoSkyDrawInfo()
	{
		LightColorR = 0;
		LightColorG = 0;
		LightColorB = 0;
		LightDark   = 0;
		LightDelay  = 300;

		FogFlag = false;
		FogColorR = 0;
		FogColorG = 0;
		FogColorB = 0;
		FogColorA = 0;

		FogStartPos = 50;
		FogEndPos   = 5000;

		ClippingFlag = TRUE;
	}
	
	void	LoadRes(bool doubleSided = false);
	void	DestroyRes();

};

#define FIELD_BACKIMAGE_AURORA	0x200

class HoSky
{
private:
	Priston::Presentation::SkyLightingBlend outdoorLighting_;
	std::vector <HoSkyDrawInfo>		    SkyDrawInfoList;

	int							CodeID;
	int							DrawIndex;
	int							DrawOldIndex;

	
	int							DrawAlphaCount;
	int							DrawOldAlphaCount;

	int							DrawNextAlphaCount;			//제일 나중에 서서히 없어져야할 오브젝트
	int							DrawNextOldAlphaCount;
	
	
	BOOL						DrawNextFlag;
	int							TimeCount;
	
	int							FogStartColorR;
	int							FogStartColorG;
	int							FogStartColorB;
	int							FogStartColorA;

	int							FogEndColorR;
	int							FogEndColorG;
	int							FogEndColorB;
	int							FogEndColorA;

	int							FogStartPos1;
	int							FogStartPos2;

	int							FogEndPos1;
	int							FogEndPos2;
	int							FieldStartColorDelay;
	

	int							BlinkTime;
	int							BlinkColor;
	BOOL						BlinkFlag;
	BOOL						BlinkDrawFlag;
	int							BlinkCount;
	int							ParticleCount;
	int							SnowParticleNum;
	BOOL						StartSnowFlag;
public:
	int							FieldColorR, FieldColorG, FieldColorB;
	BOOL						FirstSkyLoadFlag;
	BOOL						TestModeFlag;

private:
	void		ParticleEffectSpawn();

public:
	bool ApplyOutdoorLighting(float gameMinutes);
	HoSky();
	~HoSky();

	int			Main();
	int			Draw(int x, int y, int z, int ax, int ay, int az);
	int			Draw(int x, int y, int z, int ax, int ay, int az, unsigned int index, int alphaCount = 100, int alphaNextCount = 100); //alpha 100이면 색깔이 완전히 나오고 0이면 완전히 사라짐..
	
	void		Destroy();
	void		Create();
	
	void		LoadRes();
	
	
	void		DestroyRes();

	unsigned int	SetDrawIndex(unsigned int ID, int codeID);     //하늘 설정 파일 순서대로 로드 (0, 1, 2)
	int				GetCodeID() { return CodeID; }
	// The sky block at a draw index shows the physical atmosphere.
	bool			PhysicalSky(unsigned int index) const
	{
		return index < SkyDrawInfoList.size() && SkyDrawInfoList[index].PhysicalSky();
	}
	int				GetDrawIndex() const { return DrawIndex; }
	float			CloudCover(unsigned int index) const
	{
		return index < SkyDrawInfoList.size() ? SkyDrawInfoList[index].CloudCover : -1.0f;
	}
	void			SetCodeID(int code) { CodeID = code; }

	unsigned int	SetNextDrawIndex();
	void			Init();

	void			SetFieldColor(int r, int g, int b, int startDelay = 0)
	{
		FieldColorR = r;
		FieldColorG = g;
		FieldColorB = b;

		FieldStartColorDelay = startDelay;
	}

	int			GetDarkLight()
	{
		if(DrawIndex == -1)
			return 0;
		
		return SkyDrawInfoList[DrawIndex].LightDark;
	}
};


extern int InitSky();
extern int CreateSky();
extern int ReCreateSky();

extern int DrawOpeningSky(int x, int y, int z, int ax, int ay, int az);
extern int DrawSky(int x, int y, int z, int ax, int ay, int az);
extern int MainSky();
extern bool UpdateSkyLighting(float gameMinutes);
// The sky drawn now shows the physical atmosphere and its clouds, and the
// share of it its fair-weather clouds cover.
extern bool PhysicalSkyShown();
extern float PhysicalSkyCloudCover();
extern int ChangeSky(int id);
extern int SetNextSky();
extern int DestroySky();


#endif