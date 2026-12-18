#include "core/text/BoundedText.h"
#include <cstdio>
#define CE_UPDATECLDATA_CPP

#include <windows.h>
#include <stdio.h>
#include <tchar.h>
#include <math.h>

#include "game/social/clan/tjclanDEF.h"

#ifdef USE_PROSTONTALE		//=========== 프리스턴소스인경우

#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "Language/language.h"
#include "presentation/ui/text/HoTextFile.h"
#endif

#include <stdio.h>
#include "game/social/clan/tjclan.h"
#include "game/social/clan/cE_CViewClanInfo.h"
#include "game/social/clan/services/auth.h"
#include "game/social/clan/services/isaocheck.h"
#include "game/social/clan/cE_Updatecldata.h"
#include "presentation/audio/voice/YgyHeader.h"


//클랜권유받은사람이 클랜에 가입시 클랜데이타를 업데이트 하라고 명령한다.

CUpdateCldata::CUpdateCldata()
{
}

CUpdateCldata::~CUpdateCldata()
{
}


void CUpdateCldata::Updatecldata()
{
	static int cnt=0;
	extern char updateis[256];
	std::snprintf(updateis, Priston::Text::Capacity(updateis), "Updatecldata : %d ", cnt++);

	WebDB.Resume() ;		//웹db를 재개한다.
	WebDB.Updatcldata(cldata.szID, cldata.gserver, cldata.ChaName);
}


//auth.cpp에서 사용함.
void g_UpdateCldata_Close() //쓰레드 죽임
{
	g_UpdateCldata.Close();



	
#ifdef VOICE_CHAT
	if(bCheckClan)
	{
		if(cldata.intClanMark) {

			g_CtrlProcess.SetSelectCha(cldata.szID,cldata.ChaName,
				cldata.name,(DWORD)cldata.intClanMark, cldata.myPosition);
		}
		else {

			g_CtrlProcess.SetSelectCha(cldata.szID,cldata.ChaName,
				NULL,0, cldata.myPosition);
		}
	   //bCheckClan = FALSE;
	}
#endif


}

extern int downClanSu;		//클랜인포와 관련bmp받는 부분도 첵크서 서스팬디드함
void CUpdateCldata::Close()
{
	if(OpenFlag==0 && downClanSu==0) {	//클랜인포와 관련bmp받는 부분도 첵크서 서스팬디드함
		WebDB.Suspend();			//웹디비를 죽인다.
	}
}