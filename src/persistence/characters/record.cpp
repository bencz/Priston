#include "core/text/BoundedText.h"
#include <cstdio>
#include "persistence/FileWriteQueue.h"
#include "core/text/ScriptTokens.h"
#include "game/actors/progression/Experience.h"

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

#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "app/playmain.h"
#include "Sound/Dxwav.h"
#include "app/config/fileread.h"

#include "presentation/effects/particle.h"
#include "network/dispatch/netplay.h"

#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"

#include "persistence/characters/record.h"
#include "core/diagnostics/Log.h"
#include "game/world/playsub.h"
#include "serialization/LegacyRecordData.h"

#include "game/world/field.h"
#include "Language/language.h"

#include "presentation/ui/text/TextMessage.h"
#include "Server/onserver.h"
#include "Server/ChangeJob5QuestServer.h"
#include "Server/EliteQuestServer.h"

#include <algorithm>
#include <cstddef>
#include <climits>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

char	*szRecordHeader = "RC 1.50";			//저장 구조체
DWORD	dwRecordVersion = 170;

char	*szRecordUserDataDir = "userdata";
char	*szRecordUserBackupDataDir = "userdata_backup";
char	*szRecordUserInfoDir = "userinfo";
char	*szRecordWareHouseDir = "warehouse";
char	*szRecordDeleteDir = "deleted";
char	*szPostBoxDir = "PostBox";

sLAST_QUEST_INFO	RecordLastQuestInfo;			//지난 퀘스트 정보

//#define	CHAR_NAME_MAXLEN	(18+6)
#define	CHAR_NAME_MAXLEN	(16+2)

int	Permit_CheckMoney = TOTAL_CHECK_MONEY_MAX;
int	Permit_CheckExp = TOTAL_CHECK_EXP_MAX;

extern rsSERVER_CONFIG		rsServerConfig;				//서버 설정 구조
extern DWORD				dwPlayServTime;				//서버 시간
extern time_t				tServerTime;				//서버의 시간 ( 빌링 처리용 )
extern int					Server_DebugCount;						//디버그 처리 카운터

//캐릭터 고유 코드를 생성
DWORD GetNewObjectSerial();
//해킹 시도 기록 파일로 남김

//물약 거래정보 확인
int	rsGetTradePotionInfo( rsPLAYINFO *lpPlayInfo , DWORD dwCode );
//포인트 티켓 아이템 특정 유저의 인벤토리보냄
int rsPutItem_PointTicket( rsPLAYINFO *lpPlayInfo , int Price );


/*
//아이템 비교
#define ITEM_CODER_MAX		1000000
#define COPY_ITEM_MAX		1000

struct	sITEM_CODE_CMP {
	DWORD	dwCode;
	DWORD	dwKey;
	DWORD	dwSum;

	DWORD	OpenCounter;
};

struct sITEMCODER {
	sITEM_CODE_CMP	sItemCode[ITEM_CODER_MAX];
	int sItemCodeCount;
	int CopyItemCount;
};

struct sCOPYITEM {
	int sItemCodeCount;
	sITEM_CODE_CMP sItemCode[COPY_ITEM_MAX];
};
*/

//extern HINSTANCE hinst; 
#include "presentation/ui/resource.h"

static char LastAcessID[64];

namespace
{
enum class RecordFragmentResult
{
	Invalid,
	Pending,
	Complete
};

bool SendSerializedRecord(smWINSOCK* socket, const TRANS_RECORD_DATA& source)
{
	if(!socket)
		return false;

	std::vector<std::uint8_t> serialized;
	if(!Priston::LegacyRecordData::Encode(source, serialized) || serialized.empty())
		return false;

	const std::size_t partTotal =
		(serialized.size() + TRANS_RECORD_LEN - 1) / TRANS_RECORD_LEN;
	if(partTotal == 0 || partTotal > 64)
		return false;

	for(std::size_t part = 0; part < partTotal; ++part)
	{
		const std::size_t offset = part * TRANS_RECORD_LEN;
		const std::size_t length =
			std::min<std::size_t>(TRANS_RECORD_LEN, serialized.size() - offset);
		TRANS_RECORD_DATAS packet{};
		packet.code = smTRANSCODE_RECORDDATA;
		packet.size = static_cast<int>(offsetof(TRANS_RECORD_DATAS, szData) + length);
		packet.Count = static_cast<int>(part);
		packet.Total = static_cast<int>(partTotal);
		packet.TransSize = static_cast<int>(length);
		std::memcpy(packet.szData, serialized.data() + offset, length);
		socket->Send2(reinterpret_cast<char*>(&packet), packet.size, TRUE);
	}
	return true;
}

RecordFragmentResult ReceiveSerializedRecord(const TRANS_RECORD_DATAS* packet,
	TRANS_RECORD_DATA& storage, BYTE (&received)[64], int& lastPart)
{
	if(!packet || packet->Count < 0 || packet->TransSize < 0 ||
		packet->TransSize > TRANS_RECORD_LEN ||
		packet->size < static_cast<int>(offsetof(TRANS_RECORD_DATAS, szData)) + packet->TransSize)
		return RecordFragmentResult::Invalid;

	const int partTotal = packet->Total <= 0 ? 1 : packet->Total;
	if(partTotal > 64 || packet->Count >= partTotal)
		return RecordFragmentResult::Invalid;

	if(packet->Count == 0)
	{
		std::memset(&storage, 0, sizeof(storage));
		std::memset(received, 0, sizeof(received));
		lastPart = -1;
	}
	if(packet->Count != lastPart + 1)
		return RecordFragmentResult::Invalid;

	const std::size_t offset =
		static_cast<std::size_t>(packet->Count) * TRANS_RECORD_LEN;
	const std::size_t length = static_cast<std::size_t>(packet->TransSize);
	if(offset > Priston::LegacyRecordData::Capacity ||
		length > Priston::LegacyRecordData::Capacity - offset)
		return RecordFragmentResult::Invalid;

	auto* bytes = reinterpret_cast<std::uint8_t*>(&storage);
	std::memcpy(bytes + offset, packet->szData, length);
	received[packet->Count] = 1;
	lastPart = packet->Count;

	if(packet->Count + 1 != partTotal)
		return RecordFragmentResult::Pending;

	for(int part = 0; part < partTotal; ++part)
	{
		if(!received[part])
			return RecordFragmentResult::Pending;
	}

	const std::size_t assembledSize = offset + length;
	auto decoded = std::make_unique<TRANS_RECORD_DATA>();
	if(!Priston::LegacyRecordData::Decode(bytes, assembledSize, *decoded) ||
		decoded->code != smTRANSCODE_RECORDDATA)
		return RecordFragmentResult::Invalid;
	storage = *decoded;
	return RecordFragmentResult::Complete;
}
}


//////////////////////////////////////////////////////////////////////////////////////////////
struct sREC_DATABUFF {
	rsPLAYINFO	*lpPlayInfo;
	DWORD		dwConnectCount;
	char		szName[32];
	char		szFileName[128];
	char		szBackupFileName[128];
	TRANS_RECORD_DATA	TransRecData;
};

#define	REC_DATABUFF_MAX		128
#define	REC_DATABUFF_MASK		127
#define	REC_DATABUFF_LIMIT		64

sREC_DATABUFF	*sRecDataBuff =0;
int				sRecDataBuffCount;
HANDLE			hRecThread =0;
DWORD			dwRecThreadId;
DWORD			dwLastRecDataTime = 0;

//크리티컬 섹션
CRITICAL_SECTION	cRecDataSection;				//저장 동기용 크리티컬섹션
CRITICAL_SECTION	cSaveDataSection;				//저장중인 크리티컬섹션

//서버DB에 데이타 저장요구
int rsSaveRecData( TRANS_RECORD_DATA *lpTransRecordData , rsPLAYINFO *lpPlayInfo , 
				  char *szFileName , char *szBackupFileName );
//저장 대기중인 데이타 있는지 확인
int CheckRecWaitData( char *szName );

//별 포인트 이벤트 티켓 발생 설정
int	OpenStarPointEvent( rsPLAYINFO *lpPlayInfo , smCHAR_INFO *lpCharInfo );
//별 포인트 이벤트 티켓 발생 저장
int	CloseStarPointEvent( rsPLAYINFO *lpPlayInfo , smCHAR_INFO *lpCharInfo );
//별 포인트 이벤트 티켓 발생 설정
int	OpenStarPointTicket( rsPLAYINFO *lpPlayInfo );


////////////////////////////////////////////////////////////////////////////////////////////


int	EncodeFileName( char *szName , char *szDecodeName )
{
	int	len;
	int cnt;
	int cnt2;
	BYTE ch1,ch2;
	DWORD ch;

	len = lstrlen(szName);

	cnt2 = 0;

	for( cnt=0;cnt<len;cnt++ ) {
		ch = (DWORD)szName[cnt];
		ch1 = (BYTE)(ch>>4)&0xF;
		ch2 = (BYTE)ch&0xF;
		ch1 += 'a';
		ch2 += 'a';
		szDecodeName[ cnt2++ ] = (char)ch1;
		szDecodeName[ cnt2++ ] = (char)ch2;
	}
	szDecodeName[cnt2] = 0;

	return TRUE;
}


static int GetUserCode( char *szName )
{
	int cnt,len;
	BYTE ch;
	BYTE *lpData = (BYTE *)szName;

	len = lstrlen( szName );

	ch = 0;
	/*
		if ( ch>='a' && ch<='z' ) {//대문자 소문자로
			Sum2 += (ch-0x20)*(cnt+1);
	*/

	for(cnt=0;cnt<len;cnt++) {
		if ( lpData[cnt]>='a' && lpData[cnt]<='z' ) {
			ch += ( lpData[cnt]-0x20 );				//소문자 대문자로 계산
		}
		else
			ch += lpData[cnt];
	}

	return ch;
}


//우편함 파일 경로 구하기
int GetPostBoxFile( char *szID , char *szFileName , std::size_t size )
{

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		std::snprintf( szFileName , size , "%s\\%d\\＃%s.dat" , szPostBoxDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		std::snprintf( szFileName , size , "%s\\%d\\＃%s.dat" , szPostBoxDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	std::snprintf( szFileName , size , "%s\\%d\\%s.dat" , szPostBoxDir , GetUserCode(szID) , szID );
	
	return TRUE;
}
template<std::size_t Size> int GetPostBoxFile( char *szID , char (&szFileName)[Size] )
{
	return GetPostBoxFile( szID , szFileName , Size );
}


static int GetUserInfoFile( char *szID , char *szFileName , std::size_t size )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserInfoDir , szID );

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		std::snprintf( szFileName , size , "DataServer\\%s\\%d\\＃%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		std::snprintf( szFileName , size , "DataServer\\%s\\%d\\＃%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	std::snprintf( szFileName , size , "DataServer\\%s\\%d\\%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
	
	return TRUE;
}
template<std::size_t Size> static int GetUserInfoFile( char *szID , char (&szFileName)[Size] )
{
	return GetUserInfoFile( szID , szFileName , Size );
}

int GetUserDataFile( char *szName , char *szFileName , std::size_t size )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserDataDir , szName );
	std::snprintf( szFileName , size , "DataServer\\%s\\%d\\%s.dat" , szRecordUserDataDir , GetUserCode(szName) , szName );

	return TRUE;
}

int GetTT_ServerPath( char *szServerID , char *szTTServerPath , std::size_t size )
{
	int cnt;

	szTTServerPath[0] = 0;

	for(cnt=0;cnt<rsServerConfig.TT_DataServer_Count;cnt++) {
		if ( lstrcmpi( szServerID , rsServerConfig.TT_DataServer[cnt].szServerID )==0 ) {
			Priston::Text::CopyBounded( szTTServerPath , size , rsServerConfig.TT_DataServer[cnt].szServerPath );
			return TRUE;
		}
	}

	return FALSE;
}
template<std::size_t Size> int GetTT_ServerPath( char *szServerID , char (&szTTServerPath)[Size] )
{
	return GetTT_ServerPath( szServerID , szTTServerPath , Size );
}


int GetRealID( char *szID , char *szRealID , std::size_t size )
{

	int cnt,len;

	len = lstrlen( szID );
	Priston::Text::CopyBounded( szRealID , size , szID );
	for(cnt=len-1;cnt>=0;cnt--) {
		if ( szRealID[cnt]=='@' ) {
			szRealID[cnt] = 0;
			return TRUE;
		}
	}


	return FALSE;
}
template<std::size_t Size> int GetRealID( char *szID , char (&szRealID)[Size] )
{
	return GetRealID( szID , szRealID , Size );
}

//서버ID 구하기
int SetServerID( char *szID , char *szServerID , std::size_t size )
{
	char szFile[64];
	int cnt,len;

	if ( rsServerConfig.TT_DataServer_Count ) {
		Priston::Text::Copy( szFile , szID );
		len = lstrlen(szFile);
		for(cnt=len-1;cnt>=0;cnt--) {
			if ( szFile[cnt]=='@' ) {
				Priston::Text::CopyBounded( szServerID , size , szFile+cnt+1 );
				szServerID[4] = 0;
				return TRUE;
			}
		}
	}

	return FALSE;
}


static int GetUserInfoFile2( char *szID , char *szFileName , std::size_t size , char *szServerID )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserInfoDir , szID );
	char szTTServerPath[128];
	GetTT_ServerPath( szServerID , szTTServerPath );

	char szRealID[64];

	GetRealID( szID , szRealID );

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		std::snprintf( szFileName , size , "%s\\DataServer\\%s\\%d\\＃%s.dat" , szTTServerPath, szRecordUserInfoDir , GetUserCode(szRealID) , szRealID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		std::snprintf( szFileName , size , "%s\\DataServer\\%s\\%d\\＃%s.dat" , szTTServerPath,szRecordUserInfoDir , GetUserCode(szRealID) , szRealID );
		return TRUE;
	}

	std::snprintf( szFileName , size , "%s\\DataServer\\%s\\%d\\%s.dat" , szTTServerPath , szRecordUserInfoDir , GetUserCode(szRealID) , szRealID );
	
	return TRUE;
}
template<std::size_t Size> static int GetUserInfoFile2( char *szID , char (&szFileName)[Size] , char *szServerID )
{
	return GetUserInfoFile2( szID , szFileName , Size , szServerID );
}

int GetUserDataFile2( char *szName , char *szFileName , std::size_t size , char *szServerID )
{
	char szTTServerPath[128];
	GetTT_ServerPath( szServerID , szTTServerPath );
/*
	char szRealID[64];
	int cnt,len;

	len = lstrlen( szID );
	lstrcpy( szRealID , szID );
	for(cnt=len-1;cnt>=0;cnt--) {
		if ( szRealID[cnt]=='@' ) {
			szRealID[cnt] = 0;
			break;
		}
	}
*/
	std::snprintf( szFileName , size , "%s\\DataServer\\%s\\%d\\%s.dat" , szTTServerPath, szRecordUserDataDir , GetUserCode(szName) , szName );

	return TRUE;
}
template<std::size_t Size> int GetUserDataFile2( char *szName , char (&szFileName)[Size] , char *szServerID )
{
	return GetUserDataFile2( szName , szFileName , Size , szServerID );
}


static int GetDeleteDataFile( char *szName , char *szFileName , std::size_t size )
{
	std::snprintf( szFileName , size , "DataServer\\%s\\%s.dat" , szRecordDeleteDir , szName );

	return TRUE;
}
template<std::size_t Size> static int GetDeleteDataFile( char *szName , char (&szFileName)[Size] )
{
	return GetDeleteDataFile( szName , szFileName , Size );
}


static int GetUserDataBackupFile( char *szName , char *szFileName , std::size_t size )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserBackupDataDir , szName );
	std::snprintf( szFileName , size , "DataServer\\%s\\%d\\%s.dat" , szRecordUserBackupDataDir , GetUserCode(szName) , szName );

	return TRUE;
}
template<std::size_t Size> static int GetUserDataBackupFile( char *szName , char (&szFileName)[Size] )
{
	return GetUserDataBackupFile( szName , szFileName , Size );
}

static int GetWareHouseFile( char *szName , char *szFileName , std::size_t size )
{
	//wsprintf( szFileName , "%s\\%s.war" , szRecordWareHouseDir , szName );

	char *szID = szName;

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		std::snprintf( szFileName , size , "DataServer\\%s\\%d\\＃%s.dat" , szRecordWareHouseDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		std::snprintf( szFileName , size , "DataServer\\%s\\%d\\＃%s.dat" , szRecordWareHouseDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	std::snprintf( szFileName , size , "DataServer\\%s\\%d\\%s.war" , szRecordWareHouseDir , GetUserCode(szName) , szName );

	return TRUE;
}
template<std::size_t Size> static int GetWareHouseFile( char *szName , char (&szFileName)[Size] )
{
	return GetWareHouseFile( szName , szFileName , Size );
}

static int GetUserDataFile_BackupDay( char *szName , char *szFileName , std::size_t size , int Day )
{
	std::snprintf( szFileName , size , "%s\\%d\\%s\\%d\\%s.dat" , 
		rsServerConfig.szBackupPath , Day ,
		szRecordUserDataDir , GetUserCode(szName) , szName );

	return TRUE;
}
template<std::size_t Size> static int GetUserDataFile_BackupDay( char *szName , char (&szFileName)[Size] , int Day )
{
	return GetUserDataFile_BackupDay( szName , szFileName , Size , Day );
}

static int GetWareHouseFile_Backup( char *szName , char *szFileName , std::size_t size , int Day )
{

	char *szID = szName;
	char szBuff[256];

	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "%s\\%d" , rsServerConfig.szBackupPath , Day ); 

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		std::snprintf( szFileName , size , "%s\\%s\\%d\\＃%s.dat" , szBuff, szRecordWareHouseDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		std::snprintf( szFileName , size , "%s\\%s\\%d\\＃%s.dat" , szBuff, szRecordWareHouseDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	std::snprintf( szFileName , size , "%s\\%s\\%d\\%s.war" , szBuff, szRecordWareHouseDir , GetUserCode(szName) , szName );

	return TRUE;
}
template<std::size_t Size> static int GetWareHouseFile_Backup( char *szName , char (&szFileName)[Size] , int Day )
{
	return GetWareHouseFile_Backup( szName , szFileName , Size , Day );
}



//데이타 저장서버 디렉토리 생성
int CreateDataServerDirectory()
{
	int cnt;
	char szBuff[256];

	CreateDirectory( "DataServer" , NULL );				//디렉토리 생성
	
	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s" , szRecordUserInfoDir );
	CreateDirectory( szBuff , NULL );				//디렉토리 생성
	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s" , szRecordUserDataDir );
	CreateDirectory( szBuff , NULL );				//디렉토리 생성
	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s" , szRecordWareHouseDir );
	CreateDirectory( szBuff , NULL );				//디렉토리 생성
	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s" , szRecordUserBackupDataDir );
	CreateDirectory( szBuff , NULL );				//디렉토리 생성
	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s" , szRecordDeleteDir );
	CreateDirectory( szBuff , NULL );				//디렉토리 생성


	for( cnt=0;cnt<256;cnt++ ) {
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s\\%d" , szRecordUserInfoDir , cnt );
		CreateDirectory( szBuff , NULL );			//디렉토리 생성
	}
	for( cnt=0;cnt<256;cnt++ ) {
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s\\%d" , szRecordUserDataDir , cnt );
		CreateDirectory( szBuff , NULL );			//디렉토리 생성
	}
	for( cnt=0;cnt<256;cnt++ ) {
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s\\%d" , szRecordWareHouseDir , cnt );
		CreateDirectory( szBuff , NULL );			//디렉토리 생성
	}
	for( cnt=0;cnt<256;cnt++ ) {
		std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "DataServer\\%s\\%d" , szRecordUserBackupDataDir , cnt );
		CreateDirectory( szBuff , NULL );			//디렉토리 생성
	}

	//우편함 디렉토리 만들기
	if ( CreateDirectory( szPostBoxDir , NULL ) ) {			//디렉토리 생성
		for( cnt=0;cnt<256;cnt++ ) {
			std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "%s\\%d" , szPostBoxDir , cnt );
			CreateDirectory( szBuff , NULL );				//디렉토리 생성
		}
	}

	return TRUE;
}



//캐릭터 정보 저장 코드 구하기
DWORD	GetCharInfoCode( smCHAR_INFO *lpCharInfo )
{
	int cnt;
	int size;
	BYTE *lpCharBuff;
	DWORD	dwKey;
	DWORD	dwCode;

	size = sizeof(smCHAR_INFO);
	lpCharBuff = (BYTE *)lpCharInfo;

	dwKey = 0;

	for( cnt=0;cnt<size;cnt++ ) {
		dwKey += lpCharBuff[cnt];
	}

	dwCode = 0;

	for( cnt=0;cnt<size;cnt++ ) {
		dwCode += (dwKey+cnt)*lpCharBuff[cnt];
	}

	return dwCode;
}

//sUSESKILL sinSkill;
/*
/////////////스킬 테이블 구조체 
struct sSKILL{  
	char	sSkillName[32];			//스킬 이름 
	DWORD	CODE;					//스킬 코드 
	char    FileName[32];			//스킬 파일 이름 
	int     Flag;					//사용가능 플랙 
	int     Use;					//포인트 할당가능 플랙 
	int     Point;					//스킬에 할당된 포인트 
	int     ShortKey;				//펑션 키 
	int     MousePosi;				//스킬 마우스 포지션 
	int     Position;				
	int     UseTime;				//사용 시간 
	int     CheckTime;				//사용시간을 체크한다 
	int     GageLength;				//마스터리 게이지 길이 
	float     GageLength2;			//마스터리 게이지 길이 
	float   Mastery;				//마스터리 증가 수치 
	int     UseSkillCount;			//스킬사용 수치 
	float	UseSkillMastery;		//사용시 올라가는 수치 
	int     UseSkillMasteryGage;	//사용시 올라가는 게이지 
	int     UseSkillFlag;			//1은 사용 0의 사용불가 
	int     PlusState[5];			//플러스 
	sSKILL_INFO Skill_Info;
};

/////////////현재 사용되고있는 스킬 구조체 
struct sUSESKILL{
	sSKILL UseSkill[SIN_MAX_USE_SKILL]; //사용할수있는 스킬 
	sSKILLBOX SkillBox[SIN_MAX_USE_SKILL];
	sSKILL *pLeftSkill;		//마우스 왼쪽 버튼에 할당된 스킬				
	sSKILL *pRightSkill;	//마우스 오른쪽에 할당된 스킬 
	int   SkillPoint;

};
//저장될 스킬 구조
struct	RECORD_SKILL {
	BYTE	bSkillPoint[SIN_MAX_USE_SKILL];			//스킬 포인트
	WORD	wSkillMastery[SIN_MAX_USE_SKILL];		//스킬 숙련도
	BYTE	bShortKey[SIN_MAX_USE_SKILL];			//펑션 키
	WORD	wSelectSkill[2];						//선택된 스킬
	//int		RemainPoint;
};

*/

//스킬 저장
int	RecordSkill( RECORD_SKILL *lpRecordSkill )
{
	for( int slot=1;slot<SIN_MAX_USE_SKILL;slot++ ) {
		const sSKILL &skill = sinSkill.UseSkill[slot];
		const int index = slot-1;
		lpRecordSkill->bSkillPoint[index] = skill.Point>255 ? 255 : skill.Point;
		lpRecordSkill->wSkillMastery[index] = skill.UseSkillCount<10000 ? skill.UseSkillCount : 10000;
		lpRecordSkill->bShortKey[index] = skill.ShortKey|(skill.MousePosi<<4);
	}

	lpRecordSkill->wSelectSkill[0] = 0;
	lpRecordSkill->wSelectSkill[1] = 0;

	if ( sinSkill.pLeftSkill && sinSkill.pLeftSkill->CODE!=SKILL_NORMAL_ATTACK ) {
		lpRecordSkill->wSelectSkill[0] = sinSkill.pLeftSkill->Skill_Info.SkillNum+1;
	}
	if ( sinSkill.pRightSkill && sinSkill.pRightSkill->CODE!=SKILL_NORMAL_ATTACK ) {
		lpRecordSkill->wSelectSkill[1] = sinSkill.pRightSkill->Skill_Info.SkillNum+1;
	}

	return TRUE;
}



//퀘스트로 획득한 스킬 포인트
int GetSkillPoint_LevelQuest( int Level , DWORD dwLevelQuestLog )
{
	int Point = 0;

	if ( dwLevelQuestLog&QUESTBIT_LEVEL_30 && Level>=30 ) {

	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_55 && Level>=55 ) {
		Point++;
	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_70 && Level>=70 ) {
		Point++;
	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_80 && Level>=80 ) {
		Point+=2;
	}

	return Point;
}

//퀘스트로 획득한 스텟 포인트
int GetStatePoint_LevelQuest( int Level , DWORD dwLevelQuestLog )
{
	int Point = 0;

	if ( dwLevelQuestLog&QUESTBIT_LEVEL_30 && Level>=30 ) {
		Point += 5;
	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_55 && Level>=55 ) {

	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_70 && Level>=70 ) {
		Point += 5;
	}
	if ( dwLevelQuestLog&QUESTBIT_LEVEL_80 && Level>=80 ) {
		Point += 5;
	}

	if ( dwLevelQuestLog&QUESTBIT_LEVEL_80_2 && Level>=80 ) {		//80렙 이상 스텟7씩 준다 (+2)
		Point += (Level-79)*2;
	}

	if ( (dwLevelQuestLog&Priston::EliteQuest::STATE_POINT_QUEST_BIT) && Level>=Priston::EliteQuest::STATE_POINT_QUEST_LEVEL )
		Point += Priston::EliteQuest::STATE_POINT_QUEST_POINTS;

	if ( dwLevelQuestLog&QUESTBIT_LEVEL_90_2 && Level>=90 ) {		//90렙 이상 스텟10씩 준다 (+2+3)
		Point += (Level-89)*3;
	}

	return Point;
}

static int GetEliteSkillPoint_Quest( int Level , DWORD dwElementaryQuestLog )
{
	return Priston::EliteQuest::ElitePoints( Level , dwElementaryQuestLog );
}

// Skill points of each pool a character of this level has in total: one per even level from 10 (normal)
// and from 60 (elite), plus quest points.
int NormalSkillPointTotal( int Level , DWORD dwLevelQuestLog )
{
	return Level>=10 ? (Level-8)/2 + GetSkillPoint_LevelQuest( Level , dwLevelQuestLog ) : 0;
}

int EliteSkillPointTotal( int Level , DWORD dwElementaryQuestLog )
{
	return Level>=60 ? (Level-58)/2 + GetEliteSkillPoint_Quest( Level , dwElementaryQuestLog ) : 0;
}


//스킬 복구
int	RestoreSkill( RECORD_SKILL *lpRecordSkill , DWORD dwLevelQuestLog , DWORD dwElementaryQuestLog )
{
	int	Point = 0;
	int	EPoint = 0;

	for( int slot=1;slot<SIN_MAX_USE_SKILL;slot++ ) {
		sSKILL &skill = sinSkill.UseSkill[slot];
		const int index = slot-1;
		skill.Point = lpRecordSkill->bSkillPoint[index];
		skill.UseSkillCount = lpRecordSkill->wSkillMastery[index];
		skill.ShortKey = lpRecordSkill->bShortKey[index]&0xF;
		skill.MousePosi = lpRecordSkill->bShortKey[index]>>4;
		skill.Position = slot+1;
		( IsEliteSkillSlot( slot ) ? EPoint : Point ) += skill.Point;
	}

	sinSkill.UseSkill[0].Point = 1;
	sinSkill.UseSkill[0].UseSkillFlag = 1;
	sinSkill.UseSkill[0].Position = 1;

	const WORD leftSkill = lpRecordSkill->wSelectSkill[0] < SIN_MAX_USE_SKILL
		? lpRecordSkill->wSelectSkill[0] : 0;
	const WORD rightSkill = lpRecordSkill->wSelectSkill[1] < SIN_MAX_USE_SKILL
		? lpRecordSkill->wSelectSkill[1] : 0;
	sinSkill.pLeftSkill = &sinSkill.UseSkill[leftSkill];
	sinSkill.pRightSkill = &sinSkill.UseSkill[rightSkill];

	const int Level = lpCurPlayer->smCharInfo.Level;
	// A record spending more than its pool loses that pool's skills (slot 0 included, as the original).
	if ( Level>=10 ) {
		sinSkill.SkillPoint = NormalSkillPointTotal( Level , dwLevelQuestLog )-Point;
		if ( sinSkill.SkillPoint<0 ) {
			for( int slot=0;slot<ELITE_SKILL_FIRST_SLOT;slot++ ) {
				sinSkill.UseSkill[slot].Point = 0;
				sinSkill.UseSkill[slot].UseSkillCount = 0;
			}
			sinSkill.SkillPoint = 0;
		}
	}
	else {
		sinSkill.SkillPoint = 0;
	}

	if ( Level>=60 ) {
		sinSkill.SkillPoint4 = EliteSkillPointTotal( Level , dwElementaryQuestLog )-EPoint;
		if ( sinSkill.SkillPoint4<0 ) {
			for( int slot=ELITE_SKILL_FIRST_SLOT;slot<SIN_MAX_USE_SKILL;slot++ ) {
				sinSkill.UseSkill[slot].Point = 0;
				sinSkill.UseSkill[slot].UseSkillCount = 0;
			}
			sinSkill.SkillPoint4 = 0;
		}
	}
	else {
		sinSkill.SkillPoint4 = 0;
	}

	cInvenTory.SetItemToChar();
	cSkill.InitReformSkillPointForm();

	return TRUE;
}


//스킬 첵크
bool IsSavedChangeJobAllowed( DWORD changeJob , int grantedChangeJob )
{
	return changeJob<CHANGE_JOB_MAX || ( changeJob==CHANGE_JOB_MAX && grantedChangeJob>=CHANGE_JOB_MAX );
}

int	CheckSkillPoint( const smCHAR_INFO *lpCharInfo , const RECORD_SKILL *lpRecordSkill , int *spTotal ,
	DWORD dwLevelQuestLog , DWORD dwElementaryQuestLog )
{
	const int Level = lpCharInfo->Level;
	int	Point = 0;
	int	EPoint = 0;

	for( int slot=1;slot<=SKILL_SLOT_COUNT;slot++ ) {
		const int points = lpRecordSkill->bSkillPoint[slot-1];
		if ( points>SKILL_POINT_MAX ) return FALSE;
		if ( points && slot>=TIER5_SKILL_FIRST_SLOT ) {
			// Tier 5 needs the fifth job tier and its per-level gate, which the original server left
			// to the client.
			const sSKILL *skill = FindClassSlotSkill( lpCharInfo->JOB_CODE , slot );
			const sSKILL_INFO *info = skill ? FindSkillInfo( skill->CODE ) : nullptr;
			if ( lpCharInfo->ChangeJob<CHANGE_JOB_MAX || !info ||
				SkillPointRequiredLevel( info->RequireLevel , points-1 )>Level ) return FALSE;
		}
		( IsEliteSkillSlot( slot ) ? EPoint : Point ) += points;
	}

	if ( spTotal ) *spTotal = (Point+(EPoint<<16));

	if ( Level>=10 ) {
		if ( NormalSkillPointTotal( Level , dwLevelQuestLog )<Point ) return FALSE;
	}
	else if ( Point>0 ) return FALSE;

	if ( Level>=60 ) {
		if ( EliteSkillPointTotal( Level , dwElementaryQuestLog )<EPoint ) return FALSE;
	}
	else if ( EPoint>0 ) return FALSE;

	return TRUE;
}


//99
//캐릭터 스테이트 값을 새롭게 보정한다
int ReformCharStatePoint( smCHAR_INFO *lpCharInfo , DWORD dwLevelQuestLog )
{
	int Total;
	int NewState;

	Total = abs(lpCharInfo->Strength) + 
			abs(lpCharInfo->Spirit) + 
			abs(lpCharInfo->Dexterity) +
			abs(lpCharInfo->Health) +
			abs(lpCharInfo->Talent) +
			abs(lpCharInfo->StatePoint);

	//99가 기본치
	NewState = 99+((lpCharInfo->Level-1)*5);
	NewState += GetStatePoint_LevelQuest( lpCharInfo->Level , dwLevelQuestLog );		//퀘스트로 획득한 스텟 포인트

	lpCharInfo->StatePoint += (NewState-Total);

	if ( lpCharInfo->StatePoint<=-10 ) {
		//캐릭터 능력치 문제 발생
		lpCharInfo->Strength = 1; 
		lpCharInfo->Spirit = 8;
		lpCharInfo->Dexterity = 1;
		lpCharInfo->Health = 8;
		lpCharInfo->Talent = 1;
		if ( lpCharInfo->StatePoint<0 ) lpCharInfo->StatePoint = 0;

		return FALSE;
	}
	if ( lpCharInfo->StatePoint<0 ) lpCharInfo->StatePoint = 0;

	return TRUE;
}


//게임 진행 데이타 기록
int RecordGameData( sGAME_SAVE_INFO *lpGameSaveInfo )
{
	lpGameSaveInfo->Head = dwRecordVersion;

	lpGameSaveInfo->CameraMode = cInterFace.sInterFlags.CameraAutoFlag;

	if ( lpCurPlayer->OnStageField>=0 ) 
		lpGameSaveInfo->PlayStageNum = StageField[lpCurPlayer->OnStageField]->FieldCode;
	else
		lpGameSaveInfo->PlayStageNum = -1;

	//로그 아웃 좌표
	lpGameSaveInfo->PosX = lpCurPlayer->pX;
	lpGameSaveInfo->PosZ = lpCurPlayer->pZ;

	//저장할 당시의 계정ID 저장
	if ( lstrlen(UserAccount)<32 ) {
		Priston::Text::Copy( lpGameSaveInfo->szMasterID , UserAccount );
	}

	//클라이언트에서 집계한 획득한 경험치와 돈 기록
	SetSaveTotalExp( *lpGameSaveInfo , GetTotalExp() , GetTotalSubExp() );
	lpGameSaveInfo->TotalMoney = GetTotalMoney()^lpGameSaveInfo->PosZ;

	//스킬 저장
	RecordSkill( &lpGameSaveInfo->SkillInfo );
	//기본공격 단축키정보
	lpGameSaveInfo->ShortKey_NormalAttack = sinSkill.UseSkill[0].ShortKey|( sinSkill.UseSkill[0].MousePosi<<4 );


	sQUEST_INFO	QuestInfo;
	DWORD	QuestCode;

	ZeroMemory( &QuestInfo, sizeof(sQUEST_INFO) );
	QuestCode = sinSaveQuest( &QuestInfo.Data );
	QuestInfo.wQuestCode[0] = (WORD)QuestCode;
    memcpy( &lpGameSaveInfo->QuestInfo , &QuestInfo , sizeof(sQUEST_INFO) );

	memcpy( &lpGameSaveInfo->LastQuestInfo , &RecordLastQuestInfo , sizeof(sLAST_QUEST_INFO) );		//지난 퀘스트 기록

	lpGameSaveInfo->sPetInfo[0] = (short)cHelpPet.PetKind;
	lpGameSaveInfo->sPetInfo[1] = (short)cHelpPet.PetShow;

	lpGameSaveInfo->dwLevelQuestLog = sinQuest_levelLog;	
	lpGameSaveInfo->dwElementaryQuestLog = haElementaryQuestLog;	
	ChangeJob5QuestStore( &lpGameSaveInfo->ChangeJob5Quest );
	EliteQuestStore( &lpGameSaveInfo->EliteQuest );

	

	return TRUE;
}

//게임 진행 데이타 기록
int RestoreGameData( sGAME_SAVE_INFO *lpGameSaveInfo )
{
	cInterFace.sInterFlags.CameraAutoFlag = lpGameSaveInfo->CameraMode;
	if ( lpGameSaveInfo->QuestInfo.wQuestCode[0] ) {
		sinLoadQuest( lpGameSaveInfo->QuestInfo.wQuestCode[0] , &lpGameSaveInfo->QuestInfo.Data );
	}

	ChangeJob5QuestRestore( lpGameSaveInfo->ChangeJob5Quest );
	EliteQuestRestore( lpGameSaveInfo->EliteQuest , lpGameSaveInfo->dwElementaryQuestLog );
	memcpy( &RecordLastQuestInfo , &lpGameSaveInfo->LastQuestInfo , sizeof(sLAST_QUEST_INFO) );		//지난 퀘스트 기록
	//퀘스트상태 보드에 설정
	SetQuestBoard();
	
	if ( sBiInfo ) {
		sBiInfo->PCRNo = lpGameSaveInfo->PCRNo;
		sBiInfo->EventPlay[0] = lpGameSaveInfo->EventPlay[0];
		sBiInfo->EventPlay[1] = lpGameSaveInfo->EventPlay[1];
	}

	cHelpPet.PetKind = (int)lpGameSaveInfo->sPetInfo[0];
	cHelpPet.PetShow = (int)lpGameSaveInfo->sPetInfo[1];
	sinQuest_levelLog = lpGameSaveInfo->dwLevelQuestLog;
	haElementaryQuestLog = lpGameSaveInfo->dwElementaryQuestLog;
/*
	if ( sBiInfo->PCRNo>0 ) {
		//피시방 펫오픈
		cPCBANGPet.PetKind = TRUE;
		cPCBANGPet.ShowPet();
	}
*/
	//블레스 캐슬 세율
	cSinSiege.SetTaxRate( lpGameSaveInfo->BlessCastleTax );	//세율 설정
	//블레스 캐슬 마스터 클랜 설정
	SetBlessCastleMaster( lpGameSaveInfo->dwBlessCastleMaster , 0 );

	return TRUE;
}

//종료된 퀘스트 기록 추가
int Record_LastQuest( WORD	wQuestCode )
{
	int cnt;

	cnt = RecordLastQuestInfo.LastQuestCount&LAST_QUEST_MASK;
	RecordLastQuestInfo.wLastQuest[cnt] = wQuestCode;
	RecordLastQuestInfo.LastQuestCount++;

	return TRUE;
}

//지난 퀘스트 검사
int FindLastQuestCode( WORD wQuestCode )
{
	int cnt,mcnt,start;

	if ( RecordLastQuestInfo.LastQuestCount>LAST_QUEST_MASK )
		start = RecordLastQuestInfo.LastQuestCount-LAST_QUEST_MASK;
	else
		start = 0;

	for(cnt=start;cnt<RecordLastQuestInfo.LastQuestCount;cnt++) {
		mcnt = cnt&LAST_QUEST_MASK;
		if ( RecordLastQuestInfo.wLastQuest[mcnt]==wQuestCode ) {
			return TRUE;		//퀘스트 찾았다
		}
	}
	return FALSE;
}

/*
#define	LAST_QUEST_MAX		32
#define	LAST_QUEST_MASK		31

struct	sLAST_QUEST_INFO {
	WORD wLastQuest[LAST_QUEST_MAX];
	int	LastQuestCount;
}
*/
//기록 데이타 아이템 이상 유무 확인
int CheckRecordDataItem( TRANS_RECORD_DATA *lpRecordData )
{
	if(!lpRecordData || lpRecordData->ThrowItemCount < 0 ||
		lpRecordData->ThrowItemCount > THROW_ITEM_INFO_MAX ||
		lpRecordData->ItemCount < 0 || lpRecordData->ItemCount > RECORD_ITEM_MAX ||
		lpRecordData->ItemSubStart < 0 ||
		lpRecordData->ItemSubStart > lpRecordData->ItemCount ||
		lpRecordData->DataSize < 0 ||
		lpRecordData->DataSize > static_cast<int>(sizeof(lpRecordData->Data)))
		return FALSE;

	std::size_t consumed = 0;
	for(int item = 0; item < lpRecordData->ItemCount; ++item)
	{
		if(consumed > static_cast<std::size_t>(lpRecordData->DataSize) ||
			static_cast<std::size_t>(lpRecordData->DataSize) - consumed < sizeof(std::int32_t))
			return FALSE;

		std::int32_t compressedSize = 0;
		std::memcpy(&compressedSize, lpRecordData->Data + consumed, sizeof(compressedSize));
		if(compressedSize < 4 ||
			static_cast<std::size_t>(compressedSize) >
				static_cast<std::size_t>(lpRecordData->DataSize) - consumed)
			return FALSE;
		consumed += static_cast<std::size_t>(compressedSize);
	}
	return consumed == static_cast<std::size_t>(lpRecordData->DataSize) ? TRUE : FALSE;
}
/*
//저장된 아이템 데이타를 150 포맷으로 인증변환
int	ConvertItem_Server150(TRANS_RECORD_DATA *lpTransRecordData )
{
	BYTE	*lpRecItem;
	sRECORD_ITEM	sRecordItem[INVENTORY_MAXITEM*2];

	int cnt;
	int CompSize;

	lpRecItem = (BYTE *)lpTransRecordData->Data;

	for( cnt=0;cnt<lpTransRecordData->ItemCount;cnt++ ) {
		//압축 데이타 해독 ( Z/NZ 방식 )
		DecodeCompress( (BYTE *)lpRecItem , (BYTE *)&sRecordItem[cnt] , sizeof(sRecordItem[cnt]) );
		rsReformItem_Server( &sRecordItem[cnt].sItemInfo );					//아이템 신규 인증
		lpRecItem += ((int *)lpRecItem)[0];
	}

	lpTransRecordData->DataSize = 0;
	lpRecItem = (BYTE *)lpTransRecordData->Data;

	for( cnt=0;cnt<lpTransRecordData->ItemCount;cnt++ ) {
		//데이타 압축 ( Z/NZ 방식 )
		CompSize = EecodeCompress( (BYTE *)&sRecordItem[cnt] , (BYTE *)lpRecItem , sizeof(sRECORD_ITEM) );
		lpRecItem += CompSize;
		lpTransRecordData->DataSize += CompSize;
	}

	const std::size_t recordBytes = reinterpret_cast<std::uintptr_t>(lpRecItem) -
		reinterpret_cast<std::uintptr_t>(lpTransRecordData);
	if(recordBytes > sizeof(*lpTransRecordData))
		return FALSE;
	lpTransRecordData->size = static_cast<int>(recordBytes);

	return TRUE;
}
*/



//저장할 데이타를 정리하여 제작
int rsRECORD_DBASE::MakeRecordData( smCHAR_INFO *lpCharInfo , sITEM *lpItems , sITEM *lpItems2 , sITEM *lpMouseItem )
{
	int cnt;

	BYTE	*lpRecItem;
	sRECORD_ITEM	sRecordItem;
	int		CompSize;

	Priston::Text::Copy( TransRecordData.szHeader , szRecordHeader );
	memcpy( &TransRecordData.smCharInfo , lpCharInfo , sizeof( smCHAR_INFO ) );

	TransRecordData.smCharInfo.wVersion[0] = Version_CharInfo;
	//TransRecordData.smCharInfo.wVersion[1] = 0;

	ZeroMemory( &TransRecordData.GameSaveInfo , sizeof(sGAME_SAVE_INFO) );

	TransRecordData.ThrowItemCount = 0;

	RecordGameData( &TransRecordData.GameSaveInfo );
	//캐릭터 정보 코드 저장
	TransRecordData.GameSaveInfo.dwChkSum_CharInfo = GetCharInfoCode( &TransRecordData.smCharInfo );

	TransRecordData.ItemCount = 0; 
	lpRecItem = TransRecordData.Data;
	TransRecordData.DataSize = 0;

	for( cnt=0;cnt<INVENTORY_MAXITEM;cnt++ ) {
		if ( lpItems[cnt].Flag ) {
/*
			if ( !lpItems[cnt].sItemInfo.ItemName[0] || 
				(lpItems[cnt].CODE&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1) ||
				lpItems[cnt].sItemInfo.ItemHeader.dwChkSum==(lpItems[cnt].sItemInfo.Temp0-lpItems[cnt].sItemInfo.CODE) ) {
*/
				sRecordItem.ItemCount=cnt;
				sRecordItem.x = lpItems[cnt].x;
				sRecordItem.y = lpItems[cnt].y;
				sRecordItem.ItemPosition = lpItems[cnt].ItemPosition;
				memcpy( &sRecordItem.sItemInfo , &lpItems[cnt].sItemInfo , sizeof( sITEMINFO ) );

				//데이타 압축 ( Z/NZ 방식 )
				CompSize = EecodeCompress( (BYTE *)&sRecordItem , (BYTE *)lpRecItem , sizeof(sRECORD_ITEM) );

				lpRecItem += CompSize;
				TransRecordData.DataSize += CompSize;

				TransRecordData.ItemCount++;
/*
			}
			else {
				cnt = cnt;
			}
*/
		}
	}

	TransRecordData.ItemSubStart = TransRecordData.ItemCount;

	for( cnt=0;cnt<INVENTORY_MAXITEM;cnt++ ) {
		if ( lpItems2[cnt].Flag ) {
			sRecordItem.ItemCount=cnt;
			sRecordItem.x = lpItems2[cnt].x;
			sRecordItem.y = lpItems2[cnt].y;
			sRecordItem.ItemPosition = lpItems2[cnt].ItemPosition;
			memcpy( &sRecordItem.sItemInfo , &lpItems2[cnt].sItemInfo , sizeof( sITEMINFO ) );

			//데이타 압축 ( Z/NZ 방식 )
			CompSize = EecodeCompress( (BYTE *)&sRecordItem , (BYTE *)lpRecItem , sizeof(sRECORD_ITEM) );

			lpRecItem += CompSize;
			TransRecordData.DataSize += CompSize;

			TransRecordData.ItemCount++;
		}
	}

	if ( lpMouseItem && lpMouseItem->Flag ) {
		//마우스에 아이템일 잡고 있는 경우
		sRecordItem.ItemCount=0;
		sRecordItem.x = 0;
		sRecordItem.y = 0;
		sRecordItem.ItemPosition = -1;
		memcpy( &sRecordItem.sItemInfo , &lpMouseItem->sItemInfo , sizeof( sITEMINFO ) );

		//데이타 압축 ( Z/NZ 방식 )
		CompSize = EecodeCompress( (BYTE *)&sRecordItem , (BYTE *)lpRecItem , sizeof(sRECORD_ITEM) );

		lpRecItem += CompSize;
		TransRecordData.DataSize += CompSize;

		TransRecordData.ItemCount++;
	}


	TransRecordData.code = smTRANSCODE_RECORDDATA;
	const std::size_t recordBytes = reinterpret_cast<std::uintptr_t>(lpRecItem) -
		reinterpret_cast<std::uintptr_t>(&TransRecordData);
	if(recordBytes > sizeof(TransRecordData))
		return FALSE;
	TransRecordData.size = static_cast<int>(recordBytes);

	return TRUE;
}


int ClientRecordPotion[3][4];
int ClientRecordPotionFlag = 0;

int ResetClientRecordPotion( sGAME_SAVE_INFO *lpGameSaveInfo )
{
	int cnt,cnt2;

	if ( !lpGameSaveInfo->sPotionUpdate[0] || lpGameSaveInfo->sPotionUpdate[0]!=lpGameSaveInfo->sPotionUpdate[1] ) 
		return FALSE;

	ClientRecordPotionFlag = TRUE;

	for(cnt=0;cnt<3;cnt++)
		for(cnt2=0;cnt2<4;cnt2++)
			ClientRecordPotion[cnt][cnt2] = lpGameSaveInfo->sPotionCount[cnt][cnt2];


	return TRUE;
}

//물약 검사용
int AddRecordPotion( DWORD dwPotionCode , int PotionCount )
{
	int Count=PotionCount;
	int x=-1;
	int y=-1;

	if ( ClientRecordPotionFlag==0 ) return 0;

	switch( dwPotionCode ) {
		case (sinPL1|sin01):		//생명(소)
			x=0;y=0;
			break;
		case (sinPL1|sin02):		//생명(중)
			x=0;y=1;
			break;
		case (sinPL1|sin03):		//생명(대)
			x=0;y=2;
			break;
		case (sinPL1|sin04):		//생명(신)
			x=0;y=3;
			break;

		case (sinPM1|sin01):		//기력(소)
			x=1;y=0;
			break;
		case (sinPM1|sin02):		//기력(중)
			x=1;y=1;
			break;
		case (sinPM1|sin03):		//기력(대)
			x=1;y=2;
			break;
		case (sinPM1|sin04):		//기력(신)
			x=1;y=3;
			break;

		case (sinPS1|sin01):		//근력(소)
			x=2;y=0;
			break;
		case (sinPS1|sin02):		//근력(중)
			x=2;y=1;
			break;
		case (sinPS1|sin03):		//근력(대)
			x=2;y=2;
			break;
		case (sinPS1|sin04):		//근력(신)
			x=2;y=3;
			break;
	}

	if ( x>=0 && y>=0 ) {
		ClientRecordPotion[x][y] += Count;
		return ClientRecordPotion[x][y];
	}

	return 0;
}



//불러온 데이타 정보를 해당 위치에 설정
int rsRECORD_DBASE::ResotrRecordData( smCHAR_INFO *lpCharInfo , sITEM *lpItems , sITEM *lpItems2 , sITEM *lpMouseItem )
{
	int cnt;
	int cnt2,cnt3;
	sITEM *lpChkItem[512];
	int		ChkCnt;
	int		CopyItemCount;
	int		BadItemCount;
	int		SetFlag;
	DWORD	dwItemCode;
	int		WeightError = 0;
	int		PostionError = 0;
	int		SvrPotionError = 0;
	int		ReformItemCount = 0;
	DWORD	dwCode;
	sITEMINFO	*lpsItemInfo;

	BYTE	*lpRecItem;
	sITEM	*lpSaveItem;
	sRECORD_ITEM	sRecordItem;
	sITEM	sItem_Buff;
	char	szMsgBuff[128];
	int		PotionCnt;

	//char	szTestBuff[4096];


	if(CheckRecordDataItem(&TransRecordData)==FALSE)
		return FALSE;

	//HANDLE	hResource;
	//HANDLE	hLoadRes;
	//sCOPYITEM	*lpCopyItems=0;

	//캐릭터 정보 인증 확인
	CheckCharForm();

	memcpy( lpCharInfo , &TransRecordData.smCharInfo , sizeof( smCHAR_INFO ) );
	lpCharInfo->bUpdateInfo[0] = 0;

	//게임 포션 기록
	ResetClientRecordPotion( &TransRecordData.GameSaveInfo );

	//캐릭터 정보 인증 확인
	CheckCharForm();
	//크랙 첵크
/*
	hResource = FindResource( hinst , MAKEINTRESOURCE(IDR_GOODITEM1), "GOODITEM" );
	hLoadRes = LoadResource( hinst , (HRSRC)hResource );
	lpCopyItems = (sCOPYITEM *)LockResource( hLoadRes );
*/
	if ( smConfig.DebugMode && smConfig.szFile_Player[0] ) {
		//운영자는 스킨 바꾸기 가능
		Priston::Text::Copy( lpCharInfo->szModelName ,  smConfig.szFile_Player );
		lpCharInfo->szModelName[0] = 0;
	}

	ZeroMemory( lpItems , sizeof( sITEM ) * INVENTORY_MAXITEM );
	ZeroMemory( lpItems2 , sizeof( sITEM ) * INVENTORY_MAXITEM );

	lpRecItem = (BYTE *)&TransRecordData.Data;

	ChkCnt = 0;
	CopyItemCount = 0;
	BadItemCount = 0;

/*
	if ( lpCharInfo->Weight[0]<0 || lpCharInfo->Weight[0]>lpCharInfo->Weight[1] ) {
		WeightError = TRUE;
		//해킹 시도한 유저 자동 신고
		SendSetHackUser2( 1900 , lpCharInfo->Weight[0] );
	}
*/
	// pluto 마이트 오브 아웰  캐쉬템 소지량 증가
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell )
	{
		if( lpCharInfo->Weight[0]<0 || lpCharInfo->Weight[0]>lpCharInfo->Weight[1] + 300 ) {
			WeightError = TRUE;
			//해킹 시도한 유저 자동 신고
			SendSetHackUser2( 1900 , lpCharInfo->Weight[0] );
		}
	}
	else if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell2 )
	{
		if( lpCharInfo->Weight[0]<0 || lpCharInfo->Weight[0]>lpCharInfo->Weight[1] + 500 ) {
			WeightError = TRUE;
			//해킹 시도한 유저 자동 신고
			SendSetHackUser2( 1900 , lpCharInfo->Weight[0] );
		}
	}
    else
	{
		if( lpCharInfo->Weight[0]<0 || lpCharInfo->Weight[0]>lpCharInfo->Weight[1] ) {
		WeightError = TRUE;
		//해킹 시도한 유저 자동 신고
		SendSetHackUser2( 1900 , lpCharInfo->Weight[0] );
		}
	}

	for( cnt=0;cnt<TransRecordData.ItemCount;cnt++ ) {

		lpsItemInfo = 0;
		//압축 데이타 해독 ( Z/NZ 방식 )
		ZeroMemory(&sRecordItem, sizeof(sRecordItem));
		if(DecodeCompress((BYTE *)lpRecItem, (BYTE *)&sRecordItem, sizeof(sRecordItem))<=0)
			return FALSE;
/*
		//데이타 압축 ( Z/NZ 방식 )
		EecodeCompress( (BYTE *)&sRecordItem , (BYTE *)szTestBuff , sizeof(sRECORD_ITEM) );

		if ( ((int *)szTestBuff)[0]!=((int *)lpRecItem)[0] ) {
			SetFlag = SetFlag;
		}
*/

		SetFlag = TRUE;
		dwItemCode = sRecordItem.sItemInfo.CODE&sinITEM_MASK2;

		//버려진 아이템 제거
		for( cnt2=0;cnt2<TransRecordData.ThrowItemCount;cnt2++) {
			if ( TransRecordData.ThrowItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
				TransRecordData.ThrowItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
				TransRecordData.ThrowItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {
				SetFlag = FALSE;
				break;
			}
		}

/*
#define sinWA1			0x01010000	//Axes
#define sinWC1			0x01020000	//Claws
#define sinWH1			0x01030000	//Hammer & So On
#define sinWM1			0x01040000	//Magicial Stuffs
#define sinWP1			0x01050000	//Poles & Spears
#define sinWS1			0x01060000	//Shooters
#define sinWS2			0x01070000	//Swords
#define sinWT1			0x01080000	//Throwing Arms

#define sinDA1			0x02010000	//Armor
#define sinDB1			0x02020000	//Boots
#define sinDG1			0x02030000	//Gloves
#define sinDS1			0x02040000	//Shields
*/
		//PostionError
		if ( sRecordItem.ItemPosition>3 ) {
			dwCode = sRecordItem.sItemInfo.CODE>>24;
			if ( dwCode==1 ) {
				PostionError++;				//무기 있음
			}
			dwCode = sRecordItem.sItemInfo.CODE>>16;
			if ( dwCode==0x0201 || dwCode==0x0204 ) {
				PostionError++;				//갑옷 , 방패
			}
		}


/*
		///////////////// 소마의 링아머 제거 ////////////////////////
		if ( sRecordItem.sItemInfo.CODE==33622016 && 
			sRecordItem.sItemInfo.ItemHeader.Head==2242593061 && 
			sRecordItem.sItemInfo.ItemHeader.dwChkSum==4294914487 ) {

			//복사 아이템 제거
			SetFlag = FALSE;
			//해킹 시도한 유저 자동 신고
			SendSetHackUser2( 1960 , sRecordItem.sItemInfo.CODE );
		}
*/

		if ( sRecordItem.ItemPosition!=2 && CheckItemForm( &sRecordItem.sItemInfo )==FALSE ) {
			//잘못된 아이템 제거
			SetFlag = FALSE;
			//해킹 시도한 유저 자동 신고
			SendSetHackUser2( 1950 , 0 );
		}

		//아이템 인증번호가 0 인경우 제거 ( 껍데기 아이템 제외 )
		if ( !sRecordItem.sItemInfo.ItemHeader.Head || !sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {
			if ( sRecordItem.sItemInfo.ItemName[0] ) {
				SetFlag = FALSE;
				//해킹 시도한 유저 자동 신고
				SendSetHackUser2( 1950 , 0 );
			}
		}

		// 장별 - SP1 아이템 인벤에서 사라지는 문제
		/* 유통기한 없앤다
		//송편 확인 ( 초코렛도 )
		if ( (sRecordItem.sItemInfo.CODE&sinITEM_MASK2) == sinSP1 || (sRecordItem.sItemInfo.CODE&sinITEM_MASK2) == sinCH1 ){
			//송편 ( 포션카운터가 있으면 문제있는 송편 )
			if ( sRecordItem.sItemInfo.PotionCount>1 )	SetFlag = FALSE;

			//생성기간 확인
			if ( sRecordItem.sItemInfo.dwCreateTime<(sinItemTime-(60*60*24*12)) || 
				sRecordItem.sItemInfo.dwCreateTime>(sinItemTime+(60*60*24*7)) ) {
				SetFlag = FALSE;
			}
		}
		*/

		//토너먼트 모드로 서버 로그인 한 경우 특정 아이템 제거
		if ( TransRecordData.GameSaveInfo.TT_ServerID ) {
			if ( (sRecordItem.sItemInfo.CODE&sinITEM_MASK2) == sinBC1 ) {		//공성 아이템
				SetFlag = FALSE;
			}
		}


		//포션 0 짜리 제거
		if ( (sRecordItem.sItemInfo.CODE&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1) ) {
			if ( sRecordItem.sItemInfo.PotionCount<=0 ) {
				SetFlag = FALSE;
			}
			else {
				//물약 검사용
				PotionCnt = AddRecordPotion( sRecordItem.sItemInfo.CODE , -sRecordItem.sItemInfo.PotionCount );
				if ( PotionCnt<0 ) {
					sRecordItem.sItemInfo.PotionCount+=PotionCnt;
					SvrPotionError -= PotionCnt;		//오류난 갯수 기록

					if ( sRecordItem.sItemInfo.PotionCount<=0 ) {
						SetFlag = FALSE;
					}
				}
			}
		}

#ifdef _DELETE_FUCKIN_ITEM
		if ( sRecordItem.sItemInfo.CODE==(sinOR1|sin21) ||
				sRecordItem.sItemInfo.CODE==(sinOA1|sin21)

			/*sRecordItem.sItemInfo.CODE==(sinOR1|sin22) ||
				sRecordItem.sItemInfo.CODE==(sinOR1|sin23) ||
				sRecordItem.sItemInfo.CODE==(sinOR1|sin24)*/
			)
			{
				memcpy( &sItem_Buff.sItemInfo , &sRecordItem.sItemInfo , sizeof( sITEMINFO ) );
				OverDay_Item_Delete( &sItem_Buff );
			}
#endif

		if ( DeleteEventItem_TimeOut( &sRecordItem.sItemInfo )==TRUE ) {
			//이벤트 아이템 날짜맞춰 제거
			SetFlag = FALSE;

			std::snprintf( szMsgBuff , Priston::Text::Capacity(szMsgBuff), mgItemTimeOut , sRecordItem.sItemInfo.ItemName );
			AddChatBuff( szMsgBuff , 0 );
		
		//	if ( sRecordItem.sItemInfo.CODE==(sinOR2|sin01) ) 
			if ( sRecordItem.sItemInfo.CODE==(sinOR2|sin01) ||  // 지존반지
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin06) || sRecordItem.sItemInfo.CODE==(sinOR2|sin07) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin08) || sRecordItem.sItemInfo.CODE==(sinOR2|sin09) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin10) || sRecordItem.sItemInfo.CODE==(sinOR2|sin11) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin12) || sRecordItem.sItemInfo.CODE==(sinOR2|sin13) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin14) || sRecordItem.sItemInfo.CODE==(sinOR2|sin15) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin16) || sRecordItem.sItemInfo.CODE==(sinOR2|sin17) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin18) || sRecordItem.sItemInfo.CODE==(sinOR2|sin19) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin20) || sRecordItem.sItemInfo.CODE==(sinOR2|sin21) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin22) || sRecordItem.sItemInfo.CODE==(sinOR2|sin23) || //클랜치프링 
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin24) || sRecordItem.sItemInfo.CODE==(sinOR2|sin25) || //클랜치프링
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin31) || sRecordItem.sItemInfo.CODE==(sinOR2|sin32) || // 박재원 - 보스 몬스터 링 추가(바벨, 퓨리)
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin27) || sRecordItem.sItemInfo.CODE==(sinOA1|sin32) || //박재원 - 산타링, 산타아뮬렛 추가
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin28) || sRecordItem.sItemInfo.CODE==(sinOA1|sin33) || //박재원 - 이벤트 링, 이벤트 아뮬렛 추가(7일)
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin29) || sRecordItem.sItemInfo.CODE==(sinOA1|sin34) || //박재원 - 이벤트 링, 이벤트 아뮬렛 추가(1시간)
				 sRecordItem.sItemInfo.CODE==(sinOR2|sin30) || sRecordItem.sItemInfo.CODE==(sinOA1|sin35) || //박재원 - 이벤트 링, 이벤트 아뮬렛 추가(1일)
				 sRecordItem.sItemInfo.CODE==(sinOA1|sin36) || sRecordItem.sItemInfo.CODE==(sinOA1|sin37) || // 장별 - 눈꽃 목걸이, 하트 아뮬렛
				  sRecordItem.sItemInfo.CODE==(sinOR2|sin33) ||																		// 장별 - 하트링

				 sRecordItem.sItemInfo.CODE==(sinDA1|sin31) || sRecordItem.sItemInfo.CODE==(sinDA2|sin31) || // 박재원 - 코스튬 추가
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin32) || sRecordItem.sItemInfo.CODE==(sinDA2|sin32) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin33) || sRecordItem.sItemInfo.CODE==(sinDA2|sin33) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin34) || sRecordItem.sItemInfo.CODE==(sinDA2|sin34) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin35) || sRecordItem.sItemInfo.CODE==(sinDA2|sin35) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin36) || sRecordItem.sItemInfo.CODE==(sinDA2|sin36) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin37) || sRecordItem.sItemInfo.CODE==(sinDA2|sin37) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin38) || sRecordItem.sItemInfo.CODE==(sinDA2|sin38) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin39) || sRecordItem.sItemInfo.CODE==(sinDA2|sin39) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin40) || sRecordItem.sItemInfo.CODE==(sinDA2|sin40) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin41) || sRecordItem.sItemInfo.CODE==(sinDA2|sin41) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin42) || sRecordItem.sItemInfo.CODE==(sinDA2|sin42) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin43) || sRecordItem.sItemInfo.CODE==(sinDA2|sin46) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin44) || sRecordItem.sItemInfo.CODE==(sinDA2|sin44) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin45) || sRecordItem.sItemInfo.CODE==(sinDA2|sin45) ||
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin46) || sRecordItem.sItemInfo.CODE==(sinDA2|sin46) ||
				 sRecordItem.sItemInfo.CODE==(sinSP1|sin34) || // 박재원 - 호랑이 캡슐 추가
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin54) || sRecordItem.sItemInfo.CODE==(sinDA1|sin55) || // 박재원 - 수영복 복장 추가
				 sRecordItem.sItemInfo.CODE==(sinDA2|sin54) || sRecordItem.sItemInfo.CODE==(sinDA2|sin55) ||  // 박재원 - 수영복 복장 추가
				 sRecordItem.sItemInfo.CODE==(sinDA1|sin60) || sRecordItem.sItemInfo.CODE==(sinDA1|sin61) || // 장별 - 기모노
				 sRecordItem.sItemInfo.CODE==(sinDA2|sin60) || sRecordItem.sItemInfo.CODE==(sinDA2|sin61) ||  // 장별 - 기모노

				 // 장별 - 소울스톤 드랍 아이템들
				sRecordItem.sItemInfo.CODE == (sinOR2|sin36)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin37)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin38)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin39)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin40)	||
				sRecordItem.sItemInfo.CODE == (sinOA1|sin39)	||
				sRecordItem.sItemInfo.CODE == (sinOA1|sin40)	||
				sRecordItem.sItemInfo.CODE == (sinOA1|sin41)	||
				sRecordItem.sItemInfo.CODE == (sinOA1|sin42)	||

				// 장별 - 복날 이벤트 아뮬렛, 링
				sRecordItem.sItemInfo.CODE == (sinOA1|sin38)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin34)	||
				sRecordItem.sItemInfo.CODE == (sinOR2|sin35)  || 

				// 장별 - 엔젤 쉴드
				sRecordItem.sItemInfo.CODE == (sinDS1|sin31)	||
				sRecordItem.sItemInfo.CODE == (sinDS1|sin32)	||
				sRecordItem.sItemInfo.CODE == (sinDS1|sin33)	

			//	 sRecordItem.sItemInfo.CODE==(sinBI1|sin99) )  // 장별 - 창고
			)


			{
				memcpy( &sItem_Buff.sItemInfo , &sRecordItem.sItemInfo , sizeof( sITEMINFO ) );
			//	OverDay_Item_Delete( &sItem_Buff ); // 날짜가 지난아이템이 사라진것을 메시지창으로 보여준다
			}
		}


//		if(pUsePotion->sItemInfo.PotionCount >=2){ //포션의 수를 줄인다 

/*
		if ( sRecordItem.sItemInfo.CODE==(sinWS2|sin10) ) {
			//잘못된 칼 수정 ( 속도 6->7 )
			if ( sRecordItem.sItemInfo.Attack_Speed==6 ) {
				sRecordItem.sItemInfo.Attack_Speed = 7;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
			//크리티컬 10->12
			if ( sRecordItem.sItemInfo.Critical_Hit<10 ) {
				sRecordItem.sItemInfo.Critical_Hit = 12;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
			//특화공격속도 2->1
			if ( sRecordItem.sItemInfo.JobItem.Add_Attack_Speed==2 ) {
				sRecordItem.sItemInfo.JobItem.Add_Attack_Speed = 1;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
			//특화공격력 4 -> 5
			if ( sRecordItem.sItemInfo.JobItem.Lev_Damage[1]==4 ) {
				sRecordItem.sItemInfo.JobItem.Lev_Damage[1] = 5;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}

		}


		if ( sRecordItem.sItemInfo.CODE==(sinWA1|sin08) ) {
			//도끼
			//특화공격력 6 -> 5
			if ( sRecordItem.sItemInfo.JobItem.Lev_Damage[1]==6 ) {
				sRecordItem.sItemInfo.JobItem.Lev_Damage[1] = 5;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
		}

		if ( sRecordItem.sItemInfo.CODE==(sinWA1|sin10) ) {
			//도끼
			//특화공격속도 2->1 , 0->1
			if ( sRecordItem.sItemInfo.JobItem.Add_Attack_Speed==0 || sRecordItem.sItemInfo.JobItem.Add_Attack_Speed==2 ) {
				if ( sRecordItem.sItemInfo.JobCodeMask ) {
					sRecordItem.sItemInfo.JobItem.Add_Attack_Speed = 1;
					//아이템 인증 받기
					ReformItem( &sRecordItem.sItemInfo );
				}
			}
			if ( !sRecordItem.sItemInfo.JobCodeMask && sRecordItem.sItemInfo.JobItem.Add_Attack_Speed==1 ) {
				sRecordItem.sItemInfo.JobItem.Add_Attack_Speed = 0;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
		}

		/////////////////////////////// 6월5일 ///////////////////////////////

		if ( sRecordItem.sItemInfo.CODE==(sinDS1|sin08) ) {
			//블레이즈 쉴드
			if ( sRecordItem.sItemInfo.JobCodeMask && 
				sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating==4 ) {

				sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating = 3;
				//아이템 인증 받기
				ReformItem( &sRecordItem.sItemInfo );
			}
		}
		if ( sRecordItem.sItemInfo.CODE==(sinDS1|sin09) ) {
			//클러 쉴드
			if ( sRecordItem.sItemInfo.JobCodeMask ) {
				if ( sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating==4 ) {
					sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating = 3;
					ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
				}
				if ( sRecordItem.sItemInfo.JobItem.Add_Defence>19 ) {
					sRecordItem.sItemInfo.JobItem.Add_Defence = 19;
					ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
				}
			}
		}
		if ( sRecordItem.sItemInfo.CODE==(sinDS1|sin10) ) {
			//클러 쉴드
			if ( sRecordItem.sItemInfo.JobCodeMask ) {
				if ( sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating==5 ) {
					sRecordItem.sItemInfo.JobItem.Add_fBlock_Rating = 2;
					ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
				}
				if ( sRecordItem.sItemInfo.JobItem.Add_Defence>20 ) {
					sRecordItem.sItemInfo.JobItem.Add_Defence = 20;
					ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
				}
			}
			if ( sRecordItem.sItemInfo.fBlock_Rating>19 ) {
				sRecordItem.sItemInfo.fBlock_Rating = 19;
				ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
			}
		}

		if ( sRecordItem.sItemInfo.CODE==(sinWA1|sin06) ) {
			//배트엑스
			if ( !sRecordItem.sItemInfo.ItemKindCode ) {
				if ( sRecordItem.sItemInfo.Damage[0]>8 ) {
					sRecordItem.sItemInfo.Damage[0]=8;
					ReformItem( &sRecordItem.sItemInfo );	//아이템 인증 받기
				}
			}
		}
*/

		//CheckCopyItem( &sRecordItem.sItemInfo );				//복사 또는 불량아이템 검사
/*
		dwCode = (sRecordItem.sItemInfo.ItemHeader.Head>>2)^(sRecordItem.sItemInfo.ItemHeader.dwChkSum<<2);

		if ( !sRecordItem.sItemInfo.ItemHeader.dwTime ) {
			//코드 위장
			sRecordItem.sItemInfo.ItemHeader.dwTime = dwCode;
			lpsItemInfo = &sRecordItem.sItemInfo;
			ReformItemCount ++;
		}
		if ( sRecordItem.sItemInfo.ItemHeader.dwTime==dwCode ) {
			//재인증 시도
			lpsItemInfo = &sRecordItem.sItemInfo;
			ReformItemCount ++;
		}
*/
		if ( SetFlag ) {

			//물약이 아닌 아이템 만 검사
			if ( dwItemCode!=sinPM1 && dwItemCode!=sinPL1 && dwItemCode!=sinPS1 ) {
				for( cnt3=0;cnt3<ChkCnt;cnt3++ ) {
					/*
					if ( sRecordItem.sItemInfo.CODE==lpChkItem[cnt3]->sItemInfo.CODE &&
						sRecordItem.sItemInfo.ItemHeader.Head==lpChkItem[cnt3]->sItemInfo.ItemHeader.Head &&
						sRecordItem.sItemInfo.ItemHeader.dwChkSum==lpChkItem[cnt3]->sItemInfo.ItemHeader.dwChkSum ) {
					*/

					//아이템 2개를 비교한다
					if ( sRecordItem.sItemInfo.ItemName[0] && CompareItems( &sRecordItem.sItemInfo , &lpChkItem[cnt3]->sItemInfo )==TRUE ) {
						CopyItemCount++;
						break;
					}
				}
			}
			else {
				cnt3 = ChkCnt;
			}

			//2차 보안 값
			if ( !sRecordItem.sItemInfo.Temp0 )
				sRecordItem.sItemInfo.Temp0 = sRecordItem.sItemInfo.ItemHeader.dwChkSum+sRecordItem.sItemInfo.CODE;

			if ( cnt3>=ChkCnt ) {

				if ( cnt<TransRecordData.ItemSubStart ) 
					lpSaveItem = &lpItems[sRecordItem.ItemCount];
				else
					lpSaveItem = &lpItems2[sRecordItem.ItemCount];


				if( sRecordItem.ItemPosition==-1 ) {
					//마우스에 들고 있는 아이템
					if ( lpMouseItem ) 
						lpSaveItem = lpMouseItem;
					else
						lpSaveItem = &lpItems2[INVENTORY_MAXITEM-1];

					sRecordItem.ItemPosition = 0;
				}

				lpSaveItem->x = sRecordItem.x;
				lpSaveItem->y = sRecordItem.y;
				lpSaveItem->ItemPosition = sRecordItem.ItemPosition;
				lpSaveItem->Flag = TRUE;
				memcpy( &lpSaveItem->sItemInfo, &sRecordItem.sItemInfo , sizeof( sITEMINFO ) );

				if ( dwItemCode!=sinPM1 && dwItemCode!=sinPL1 && dwItemCode!=sinPS1 ) 
					lpChkItem[ChkCnt++] = lpSaveItem;

			}
/*
			if ( ReformItemCount<5 && lpsItemInfo ) {
			//if ( ReformItemCount<100 && lpsItemInfo ) {
				//아이템을 서버에 보내서 확인
				if ( lpsItemInfo->ItemName[0] ) {
					dwLastCheckItemTime = 0;
					SendCheckItemToServer( lpsItemInfo );
				}
			}
*/
		}
		lpRecItem += ((int *)lpRecItem)[0];
	}

	//게임 진행 데이타 기록
	RestoreGameData( &TransRecordData.GameSaveInfo );

	//저장 안된 돈 복구
	if ( TransRecordData.GameSaveInfo.LastMoeny>0 ) {
		CheckCharForm();	//캐릭터 정보 인증 확인
		lpCharInfo->Money = TransRecordData.GameSaveInfo.LastMoeny-1;
		ReformCharForm();	//캐릭터 정보 인증 받기
	}
/*
	//보유할수 있는돈
	cnt = lpCharInfo->Level*5-40;
	if ( cnt<10 ) cnt=10;
	cnt *= 10000;
	if ( lpCharInfo->Money>cnt ) {
		SendSetHackUser2( 1960, lpCharInfo->Money );			//돈 한도 초과
		CheckCharForm();	//캐릭터 정보 인증 확인
		lpCharInfo->Money = cnt;
		ReformCharForm();	//캐릭터 정보 인증 받기
		SendSaveMoney();
	}
*/

	if ( CopyItemCount ) {
		//복사 아이템을 소지한 사람 신고 
		SendCopyItemUser( CopyItemCount );
	}
	if ( BadItemCount ) {
		//금지된 아이템을 소지한 사람 신고
		SendCopyItemUser( BadItemCount+10000 );
	}
	if ( PostionError ) {
		PostionError += 10000;
		SendSetHackUser2( 1900,PostionError );		//무계오류에 값을 삽입
		SendSetHackUser2( 99,0 );					//무계오류에 값을 삽입
	}

	if ( SvrPotionError ) {
		SvrPotionError += 20000;
		SendSetHackUser2( 1900,SvrPotionError );	//무계오류에 값을 삽입
		SendSetHackUser2( 99,0 );					//무계오류에 값을 삽입
	}



	//UnlockResource( hResource );
	CheckCharForm();
	cInvenTory.LoadItemInfo();
	CheckCharForm();

	//스킬 복구
	RestoreSkill( &TransRecordData.GameSaveInfo.SkillInfo , TransRecordData.GameSaveInfo.dwLevelQuestLog ,
		TransRecordData.GameSaveInfo.dwElementaryQuestLog );
	//기본공격 단축기 복구
	sinSkill.UseSkill[0].ShortKey = TransRecordData.GameSaveInfo.ShortKey_NormalAttack&0xF;
	sinSkill.UseSkill[0].MousePosi = TransRecordData.GameSaveInfo.ShortKey_NormalAttack>>4;
	
	// 박재원 - 부스터 아이템(생명력) 복구
	if ( TransRecordData.GameSaveInfo.wLifeBoosterUsing[0] && TransRecordData.GameSaveInfo.wLifeBoosterUsing[1] ) {
		cSkill.SetBoosterItem( sinBC1+TransRecordData.GameSaveInfo.wLifeBoosterUsing[0] , TransRecordData.GameSaveInfo.wLifeBoosterUsing[1]*60 );

		lpCurPlayer->dwLifeBoosterCode = sinBC1+TransRecordData.GameSaveInfo.wLifeBoosterUsing[0];	// 부스터 적용 코드
		lpCurPlayer->dwLifeBoosterTime = dwPlayTime + (DWORD)TransRecordData.GameSaveInfo.wLifeBoosterUsing[1]*1000; // 부스터 사용 후 남은 시간 복구
	}
	// 박재원 - 부스터 아이템(기력) 복구
	if ( TransRecordData.GameSaveInfo.wManaBoosterUsing[0] && TransRecordData.GameSaveInfo.wManaBoosterUsing[1] ) {
		cSkill.SetBoosterItem( sinBC1+TransRecordData.GameSaveInfo.wManaBoosterUsing[0] , TransRecordData.GameSaveInfo.wManaBoosterUsing[1]*60 );

		lpCurPlayer->dwManaBoosterCode = sinBC1+TransRecordData.GameSaveInfo.wManaBoosterUsing[0];	// 부스터 적용 코드
		lpCurPlayer->dwManaBoosterTime = dwPlayTime + (DWORD)TransRecordData.GameSaveInfo.wManaBoosterUsing[1]*1000; // 부스터 사용 후 남은 시간 복구
	}
	// 박재원 - 부스터 아이템(근력) 복구
	if ( TransRecordData.GameSaveInfo.wStaminaBoosterUsing[0] && TransRecordData.GameSaveInfo.wStaminaBoosterUsing[1] ) {
		cSkill.SetBoosterItem( sinBC1+TransRecordData.GameSaveInfo.wStaminaBoosterUsing[0] , TransRecordData.GameSaveInfo.wStaminaBoosterUsing[1]*60 );

		lpCurPlayer->dwStaminaBoosterCode = sinBC1+TransRecordData.GameSaveInfo.wStaminaBoosterUsing[0];	// 부스터 적용 코드
		lpCurPlayer->dwStaminaBoosterTime = dwPlayTime + (DWORD)TransRecordData.GameSaveInfo.wStaminaBoosterUsing[1]*1000; // 부스터 사용 후 남은 시간 복구
	}

	// 장별 - 스킬 딜레이
	if ( TransRecordData.GameSaveInfo.wSkillDelayUsing[0] && TransRecordData.GameSaveInfo.wSkillDelayUsing[1] ) {
		cSkill.SetSkillDelayItem( sinBC1+TransRecordData.GameSaveInfo.wSkillDelayUsing[0] , TransRecordData.GameSaveInfo.wSkillDelayUsing[1]*60 );

		lpCurPlayer->dwSkillDelayCode = sinBC1+TransRecordData.GameSaveInfo.wSkillDelayUsing[0];	
		lpCurPlayer->dwSkillDelayTime = dwPlayTime + (DWORD)TransRecordData.GameSaveInfo.wSkillDelayUsing[1]*1000;
	}

	//포스 오브 복구
	if ( TransRecordData.GameSaveInfo.wForceOrbUsing[0] && TransRecordData.GameSaveInfo.wForceOrbUsing[1] ) {
		// 박재원 - 빌링 매직 포스 추가 
		if( TransRecordData.GameSaveInfo.wForceOrbUsing[0]>=sin01 && TransRecordData.GameSaveInfo.wForceOrbUsing[0]<=sin12 ) // 일반 포스
		{
			cInvenTory.SetForceOrb( sinFO1+TransRecordData.GameSaveInfo.wForceOrbUsing[0] , TransRecordData.GameSaveInfo.wForceOrbUsing[1] );
		}
		else if( TransRecordData.GameSaveInfo.wForceOrbUsing[0]>=sin21 && TransRecordData.GameSaveInfo.wForceOrbUsing[0]<=sin32 ) // 매직 포스
		{
			cInvenTory.SetMagicForceOrb( sinFO1+TransRecordData.GameSaveInfo.wForceOrbUsing[0] , TransRecordData.GameSaveInfo.wForceOrbUsing[1] );
		}
		else if( TransRecordData.GameSaveInfo.wForceOrbUsing[0]>=sin35 && TransRecordData.GameSaveInfo.wForceOrbUsing[0]<=sin37 ) // 빌링 매직 포스
		{
			cInvenTory.SetBillingMagicForceOrb( sinFO1+TransRecordData.GameSaveInfo.wForceOrbUsing[0] , TransRecordData.GameSaveInfo.wForceOrbUsing[1] );
		}

		lpCurPlayer->dwForceOrbCode = sinFO1+TransRecordData.GameSaveInfo.wForceOrbUsing[0];		//포스오브 적용 코드
		lpCurPlayer->dwForceOrbTime = dwPlayTime + (DWORD)TransRecordData.GameSaveInfo.wForceOrbUsing[1]*1000;
		AssaParticle_ShelltomWeapon( lpCurPlayer ,  (DWORD)TransRecordData.GameSaveInfo.wForceOrbUsing[1]*70, ((TransRecordData.GameSaveInfo.wForceOrbUsing[0])>>8)-1 );
	}

	//프리미엄 아이템 사용시간 표시
	int	PrimeItem_Time;
	if ( TransRecordData.GameSaveInfo.dwTime_PrimeItem_X2 ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_X2-GetPlayTime_T();
		if ( PrimeItem_Time>0 ){
			chaPremiumitem.SetThirdEyesTime( PrimeItem_Time );
			switch( TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode){
				case PRIME_ITEM_PACKAGE_NONE:
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],50);
				break;
				case PRIME_ITEM_PACKAGE_BRONZE:
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],20);
				break;
				case PRIME_ITEM_PACKAGE_SILVER:	
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],30);
				break;
				case PRIME_ITEM_PACKAGE_GOLD:
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],40);
				break;
				case PRIME_ITEM_PACKAGE_ULTRA:	// pluto 슈페리어 패키지
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],50);
				break;
				default:	// 박재원 - 경험치증가 포션(50%)아이템과 중복 사용할 경우(PRIME_ITEM_PACKAGE_NONE_50_EXPUP , PRIME_ITEM_PACKAGE_NONE_100_EXPUP)
					chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0],50);
				break;
			}
		}
	}
	if ( TransRecordData.GameSaveInfo.dwTime_PrimeItem_ExpUp ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_ExpUp-GetPlayTime_T();
		if ( PrimeItem_Time>0 ){
			chaPremiumitem.SetExpUpPotionTime( PrimeItem_Time );
			switch( TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode){
			case PRIME_ITEM_PACKAGE_NONE:
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],30);
				break;
			case PRIME_ITEM_PACKAGE_BRONZE:
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],10);
				break;
			case PRIME_ITEM_PACKAGE_SILVER:	
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],20);
				break;
			case PRIME_ITEM_PACKAGE_GOLD:
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],30);
				break;
			case PRIME_ITEM_PACKAGE_ULTRA:
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION, chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],40);
				break;

			case PRIME_ITEM_PACKAGE_BRONZE2:	// pluto 브론즈 패키지2
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],10);
				break;
			case PRIME_ITEM_PACKAGE_SILVER2:	// pluto 실버 패키지2
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],20);
				break;
			case PRIME_ITEM_PACKAGE_GOLD2:	// pluto 골드 패키지2
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],30);
				break;
			case PRIME_ITEM_PACKAGE_ULTRA2: // pluto 슈페리어 패키지2
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION, chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],40);
				break;
			case PRIME_ITEM_PACKAGE_NONE_50_EXPUP: // 박재원 - 경험치증가 포션(50%) 아이템 전용 
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION, chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],50);
				break;
			case PRIME_ITEM_PACKAGE_NONE_100_EXPUP: // 박재원 - 경험치증가 포션(100%) 아이템 전용 
				chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION, chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1],100);
				break;
			}
		}
	}

	if ( TransRecordData.GameSaveInfo.dwTime_PrimeItem_VampCuspid ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_VampCuspid-GetPlayTime_T();
		if ( PrimeItem_Time>0 ){
			chaPremiumitem.SetVampiricCuspidTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem(nsPremiumItem::VAMPIRIC_CUS,chaPremiumitem.m_VampiricCuspidTime,true,UpKeepItemName[2]);
		}
	}
	if ( TransRecordData.GameSaveInfo.dwTime_PrimeItem_ManaRecharg ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_ManaRecharg-GetPlayTime_T();
		if ( PrimeItem_Time>0 ){
			chaPremiumitem.SetManaRechargingPTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem(nsPremiumItem::MANA_RECHAR_P,chaPremiumitem.m_ManaRechargingPTime,true,UpKeepItemName[3]);
		}
	}

	// 장별 - 뱀피릭 커스핏 EX
	if ( TransRecordData.GameSaveInfo.dwTime_PrimeItem_VampCuspid_EX ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_VampCuspid_EX-GetPlayTime_T();
		if ( PrimeItem_Time>0 ){
			chaPremiumitem.SetVampiricCuspidEXTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem(nsPremiumItem::VAMPIRIC_CUS_EX,chaPremiumitem.m_VampiricCuspidEXTime,true,UpKeepItemName[11]);
		}
	}

	/*
	if (TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode ) {
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode - GetPlayTime_T();
		if( PrimeItem_Time < 0 ){
			
			chaPremiumitem.SetThirdEyesTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem(nsPremiumItem::THIRD_EYES,chaPremiumitem.m_ThirdEyesTime,true,UpKeepItemName[0]);
			
			chaPremiumitem.SetExpUpPotionTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem(nsPremiumItem::EXPUP_POTION,chaPremiumitem.m_ExpUpPotionTime,true,UpKeepItemName[1]);
		}
	}
	*/

	// pluto 마나 리듀스 포션
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_ManaReduce )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_ManaReduce-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetManaReducePotionTime( PrimeItem_Time );
			switch( TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode )
			{
				case PRIME_ITEM_PACKAGE_NONE:
					chaPremiumitem.SetManaReducePotionValue( 30 );	// pluto 마나 리듀스 포션 30% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 30);
					break;
				case PRIME_ITEM_PACKAGE_BRONZE2:
					chaPremiumitem.SetManaReducePotionValue( 10 );	// pluto 마나 리듀스 포션 10% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 10);
					break;
				case PRIME_ITEM_PACKAGE_SILVER2:
					chaPremiumitem.SetManaReducePotionValue( 20 );	// pluto 마나 리듀스 포션 20% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 20);
					break;
				case PRIME_ITEM_PACKAGE_GOLD2:
					chaPremiumitem.SetManaReducePotionValue( 30 );	// pluto 마나 리듀스 포션 30% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 30);
					break;
				case PRIME_ITEM_PACKAGE_ULTRA2:
					chaPremiumitem.SetManaReducePotionValue( 40 );	// pluto 마나 리듀스 포션 40% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 40);
					break;
				default:	// 땜빵
					chaPremiumitem.SetManaReducePotionValue( 30 );	// pluto 마나 리듀스 포션 30% 감소
					chaPremiumitem.SetUpKeepItem( nsPremiumItem::MANA_REDUCE_P, chaPremiumitem.m_ManaReducePotiontime, true, UpKeepItemName[5], 30);
					break;
			}
		}
	}
	// pluto 마이트 오브 아웰
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetMightOfAwellTime( PrimeItem_Time );
			chaPremiumitem.SetMightOfAwellWeight( 300 );
			chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 300);
			//switch( TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode )
			//{
			//	case PRIME_ITEM_PACKAGE_NONE:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 20);
			//		break;
			//	case PRIME_ITEM_PACKAGE_BRONZE2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 10);
			//		break;
			//	case PRIME_ITEM_PACKAGE_SILVER2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 20);
			//		break;
			//	case PRIME_ITEM_PACKAGE_GOLD2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 30);
			//		break;
			//	case PRIME_ITEM_PACKAGE_ULTRA2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 40);
			//		break;
			//}
		}
	}
	// pluto 마이트 오브 아웰2
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell2 )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_MightofAwell2-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetMightOfAwellTime( PrimeItem_Time );
			chaPremiumitem.SetMightOfAwellWeight( 500 );
			chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 500);
			//switch( TransRecordData.GameSaveInfo.dwPrimeItem_PackageCode )
			//{
			//	case PRIME_ITEM_PACKAGE_NONE:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 20);
			//		break;
			//	case PRIME_ITEM_PACKAGE_BRONZE2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 10);
			//		break;
			//	case PRIME_ITEM_PACKAGE_SILVER2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 20);
			//		break;
			//	case PRIME_ITEM_PACKAGE_GOLD2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 30);
			//		break;
			//	case PRIME_ITEM_PACKAGE_ULTRA2:
			//		chaPremiumitem.SetUpKeepItem( nsPremiumItem::MIGHT_OF_AWELL, chaPremiumitem.m_MightofAwellTime, true, UpKeepItemName[4], 40);
			//		break;
			//}
		}
	}

	// pluto 펫(해외)
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_PhenixPet )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_PhenixPet-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetPhenixPetTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem( nsPremiumItem::PHENIX_PET, chaPremiumitem.m_PhenixPetTime, true, UpKeepItemName[6], 500);
			cPCBANGPet.PetKind = TRUE;
			cPCBANGPet.ShowPet();
		}
		else if( PrimeItem_Time < 0 ) 
		{
			lpCharInfo->GravityScroolCheck[1] = 0;
			cPCBANGPet.ClosePet();	
		}
	}

	// 박재원 - 빌링 도우미 펫 추가
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_HelpPet )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_HelpPet-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetHelpPetTimeTime( PrimeItem_Time );
			chaPremiumitem.SetUpKeepItem( cHelpPet.PetKind+7, chaPremiumitem.m_HelpPetTime, true, UpKeepItemName[cHelpPet.PetKind+6], 500);
			//	chaPremiumitem.SetUpKeepItem( nsPremiumItem::HELP_PET, chaPremiumitem.m_HelpPetTime, true, UpKeepItemName[6], 500);

			 for( int m = 0 ; m < SINUPKEEPITEM_MAX ; m++ )
			{
				if(chaPremiumitem.UpKeepItem[m].TGAImageNumber == nsPremiumItem::HELP_PET_TERRY)
				{
					lpCharInfo->GravityScroolCheck[1] = 1;
				}
			}

			cHelpPet.ShowPet(); 
		}
		else if( PrimeItem_Time < 0 ) 
		{
			lpCharInfo->GravityScroolCheck[1] = 0;
			cHelpPet.ClosePet();	
		}
	}

	else 
	{
		lpCharInfo->GravityScroolCheck[1] = 0;
		cHelpPet.ClosePet(); // 박재원 - 도우미 펫 재사용 오류 수정
	}

	// 박재원 - 근력 리듀스 포션
	if( TransRecordData.GameSaveInfo.dwTime_PrimeItem_StaminaReduce )
	{
		PrimeItem_Time = TransRecordData.GameSaveInfo.dwTime_PrimeItem_StaminaReduce-GetPlayTime_T();
		if( PrimeItem_Time > 0 )
		{
			chaPremiumitem.SetStaminaReducePotionTime( PrimeItem_Time );
			chaPremiumitem.SetStaminaReducePotionValue( 30 );	// 박재원 - 근력 리듀스 포션 30% 감소
			chaPremiumitem.SetUpKeepItem( nsPremiumItem::STAMINA_REDUCE_P, chaPremiumitem.m_StaminaReducePotiontime, true, UpKeepItemName[12], 30);

		}
	}

	return TRUE;
}


//저장할 데이타를 분할하여 서버로 전송
int rsRECORD_DBASE::SendRecordDataToServer( smWINSOCK *lpsmSock  )
{
	return SendSerializedRecord(lpsmSock, TransRecordData) ? TRUE : FALSE;
}

//돈 기록 파일로 남김
extern int RecordHackLogMoney( smCHAR_INFO *lpCharInfo );
void rsPlaceLoadedCharacter( sGAME_SAVE_INFO &save , const smCHAR_INFO &character , bool admin )
{
	if ( save.PlayStageNum==rsSOD_FIELD ) save.PlayStageNum = rsSOD_VILLAGE;
	if ( save.PlayStageNum==QUEST_ARENA_FIELD ) save.PlayStageNum = StartTownPosition( character.JOB_CODE ).Field;
	if ( !admin && FieldEntryRefused( save.PlayStageNum , character.Level ) ) {
		const sFIELD_POSITION town = StartTownPosition( character.JOB_CODE );
		const std::int64_t totalExp = GetSaveTotalExp( save );
		save.PlayStageNum = town.Field;
		save.PosX = town.x;
		save.PosZ = town.z;
		SetSaveTotalExp( save , totalExp , GetSaveTotalSubExp( save ) );
	}
}

//저장할 데이타를 분할하여 클라이언트로 전송
int rsRECORD_DBASE::SendRecordDataToClient( rsPLAYINFO *lpPlayInfo , char *szName , smWINSOCK *lpsmSock , int Mode )
{
	char *lpData;
	char szFile[256];
	std::uint64_t exp64;
	smTRANS_COMMAND	smTransCommand;

	TRANS_RECORD_DATA *lpTransRecord;

	lpData = (char *)&TransRecordData;
	lpTransRecord = &TransRecordData;

	switch( Mode ) {
		case 0:
		//파일불러오기
			GetUserDataFile( szName , szFile );
			break;

		case 1:
			//지운파일 불러오기
			GetDeleteDataFile( szName , szFile );
			break;

		case 2:
			//백업파일 불러오기
			GetUserDataBackupFile( szName , szFile );
			break;
	}

	if ( Mode>1000 ) {
		//20020912
		GetUserDataFile_BackupDay( szName , szFile , Mode );

		WIN32_FIND_DATA		ffd;
		HANDLE				hFind;
 		hFind = FindFirstFile( szFile , &ffd );
		if ( hFind==INVALID_HANDLE_VALUE ) return FALSE;
		FindClose( hFind );
	}

/*
	if ( Mode==TRUE ) {
		//지운파일 불러오기
		GetDeleteDataFile( szName , szFile );
	}
	else {
		//파일불러오기
		GetUserDataFile( szName , szFile );
	}
*/
	if ( sRecDataBuff ) EnterCriticalSection( &cSaveDataSection );

	if ( CheckRecWaitData( szName )==TRUE ) {
		if ( sRecDataBuff ) LeaveCriticalSection( &cSaveDataSection );
		return FALSE;
	}

	lpTransRecord->code = 0;
	lpTransRecord->size = 0;
	const bool recordLoaded = Priston::LegacyRecordData::Load(szFile, *lpTransRecord);
	if ( sRecDataBuff ) LeaveCriticalSection( &cSaveDataSection );
	if(!recordLoaded)
		return FALSE;


	if ( lpTransRecord->code==0 && lpTransRecord->size==0 ) 
		return FALSE;			//임시 저장 데이타 이므로 실패 ( 신규 캐릭을 만든경우임 )

	if ( lpTransRecord->size<0 || lpTransRecord->size>sizeof(TRANS_RECORD_DATA) )
		return FALSE;

	if ( lpTransRecord->GameSaveInfo.Head!=dwRecordVersion ) {
		Log::getInstance()->output( LOG_ERROR , "Character record %s has version %u, expected %u" ,
			szName , (unsigned)lpTransRecord->GameSaveInfo.Head , (unsigned)dwRecordVersion );
		return RECORD_SEND_REFUSED;
	}

	// ChangeJob is the job tier index 0..CHANGE_JOB_MAX. A short-lived native 64-bit record
	// layout shifted this and later fields by four bytes; keep such a
	// migrated record from indexing the per-tier tables out of bounds.
	if ( lpTransRecord->smCharInfo.ChangeJob>CHANGE_JOB_MAX )
		lpTransRecord->smCharInfo.ChangeJob = 0;			//오류 데이타

/*
	//상위 32비트 경험치 초기화
	if ( lpTransRecord->smCharInfo.Level<80 && lpTransRecord->smCharInfo.Exp_High ) {
		lpTransRecord->smCharInfo.Exp_High = 0;
	}
*/

	exp64 = GetExp64( &lpTransRecord->smCharInfo );
    if (exp64 >= ExpLevelTable[CHAR_LEVEL_MAX]) {
        exp64 = ExpLevelTable[CHAR_LEVEL_MAX] - 1;
        SetExp64(&lpTransRecord->smCharInfo, exp64);
    }

	//레벨과 경험치가 맞는지 확인
	if ( CheckLevelExp( lpTransRecord->smCharInfo.Level , exp64 )==FALSE ) {
		//경험치로 레벨 추산
		lpTransRecord->smCharInfo.Level = GetLevelFromExp( exp64 );
	}

#ifndef _MODE_EXP64
	if ( lpTransRecord->smCharInfo.Level>=80 || GetExp64( &lpTransRecord->smCharInfo )>ExpLevelTable[99] ) {
		smTransCommand.WParam = 8560;
		smTransCommand.LParam = lpTransRecord->smCharInfo.Level;
		smTransCommand.SParam = lpTransRecord->smCharInfo.Exp;
		smTransCommand.EParam = 0;
		RecordHackLogFile( lpPlayInfo , &smTransCommand );

		//레벨 1 로 다운
		lpTransRecord->smCharInfo.Level = 1;
		lpTransRecord->smCharInfo.Exp = 0;
		lpTransRecord->smCharInfo.Exp_High = 0;
		Priston::LegacyRecordData::Save(szFile, TransRecordData, srRECORD_DEFAULT_SIZE);
		return FALSE;
	}
#endif

	//다음 경험치 출력 내용 보정
	lpTransRecord->smCharInfo.Next_Exp = GetNextExpField( lpTransRecord->smCharInfo.Level );

	//캐릭터 스테이트 값을 새롭게 보정한다
	ReformCharStatePoint( &lpTransRecord->smCharInfo , lpTransRecord->GameSaveInfo.dwLevelQuestLog );

	lpTransRecord->smCharInfo.ClassClan = 0;			//클랜 정보 초기화

	//레벨 20 이하가 전업 했으면 전업 취소
	if ( lpTransRecord->smCharInfo.Level<20 && lpTransRecord->smCharInfo.ChangeJob!=0 ) {
		lpTransRecord->smCharInfo.ChangeJob = 0;
	}

	lpTransRecord->GameSaveInfo.PCRNo			= lpPlayInfo->Bl_RNo;				//PC방 정보
	lpTransRecord->GameSaveInfo.EventPlay[0]	= lpPlayInfo->Bl_Meter;				//요금 이벤트

	lpTransRecord->GameSaveInfo.sPotionUpdate[1] = rsServerConfig.PotionMonitor;

	lpTransRecord->GameSaveInfo.BlessCastleTax = rsBlessCastle.Tax;					//블레스 캐슬 세율
	lpTransRecord->GameSaveInfo.dwBlessCastleMaster = rsBlessCastle.dwMasterClan;	//블레스 캐슬 마스터

	//필연적인 선물 아이템
	lpPlayInfo->sLowLevel_PresentItem[0] = lpTransRecord->smCharInfo.sPresentItem[0];
	lpPlayInfo->sLowLevel_PresentItem[1] = lpTransRecord->smCharInfo.sPresentItem[1];
	//게임서버에 업데이트 정보 보냄
	rsUpdateServerParam( lpPlayInfo , smUPDATE_PARAM_LOWUSER_PRESENT , lpPlayInfo->sLowLevel_PresentItem[0] , lpPlayInfo->sLowLevel_PresentItem[1] , FALSE );


	if ( lpPlayInfo->AdminMode && lpPlayInfo->sLowLevel_PresentItem[0]==0 )
		lpPlayInfo->sLowLevel_PresentItem[0] = 1;

	//토너먼트 서버 ID
	if ( lpPlayInfo->szServerID[0] )
		lpTransRecord->GameSaveInfo.TT_ServerID = ((DWORD *)lpPlayInfo->szServerID)[0];
	else
		lpTransRecord->GameSaveInfo.TT_ServerID = 0;


	//SoD장 시작 보정
	rsPlaceLoadedCharacter( lpTransRecord->GameSaveInfo , lpTransRecord->smCharInfo , lpPlayInfo->AdminMode!=0 );

	////////////////// 돈복사 의심되는 사람 /////////////////////
/*
	if ( lpTransRecord->smCharInfo.Money>=8000000 ) {
		//800만원 이상 소지자
		RecordHackLogMoney( &lpTransRecord->smCharInfo );
	}
*/
	////////////////////////////////////////////////////////////
	//if ( !lpTransRecord->smCharInfo.dwObjectSerial )
	if ( !lpPlayInfo->dwObjectSerial )
		lpTransRecord->smCharInfo.dwObjectSerial = GetNewObjectSerial();			//서버 고유번호 받음
	else
		lpTransRecord->smCharInfo.dwObjectSerial = lpPlayInfo->dwObjectSerial;

	//얼큰이 생일 이벤트
	if ( rsServerConfig.Event_ComicBirthDay==1 && (lpPlayInfo->Bl_Meter&BIMASK_BIRTHDAY_USER)!=0 ) {
		lpTransRecord->smCharInfo.SizeLevel = (rand()%1)+0x1001;
		lpTransRecord->smCharInfo.dwEventTime_T = ( DWORD )tServerTime + ( 60 * 24 * 6 );
	}

	if ( (lpPlayInfo->Bl_Meter&BIMASK_VIP_USER)!=0 && rsServerConfig.FreeLevel && lpTransRecord->smCharInfo.Level<rsServerConfig.FreeLevel ) {
		lpTransRecord->GameSaveInfo.EventPlay[0] -=BIMASK_VIP_USER;		//죽었을때 경치 활인 이벤트 제외 (무료레벨 사용자)
	}

	if ( rsServerConfig.EventPlay_BitMask )
		lpTransRecord->GameSaveInfo.EventPlay[0] |= (short)rsServerConfig.EventPlay_BitMask;		//이벤트 플레이 수동 비트설정


	//캐릭터 속성 정보 확인
	if ( !lpPlayInfo->AdminMode ) {
		if ( lpTransRecord->smCharInfo.dwCharSoundCode!=0 || lpTransRecord->smCharInfo.State!=smCHAR_STATE_USER ) {

			//캐릭터 기본 속성 오류
			smTransCommand.WParam = 8730;
			smTransCommand.LParam = lpTransRecord->smCharInfo.State;
			smTransCommand.SParam = lpTransRecord->smCharInfo.dwCharSoundCode;
			smTransCommand.EParam = 0;
			RecordHackLogFile( lpPlayInfo , &smTransCommand );

			//갱신 / 복구
			lpTransRecord->smCharInfo.dwCharSoundCode = 0;
			lpTransRecord->smCharInfo.State = smCHAR_STATE_USER;
		}
	}

	//캐릭터 정보 인증
	ReformCharForm( &lpTransRecord->smCharInfo );

	if ( rsServerConfig.Event_StarPointTicket ) 
		OpenStarPointEvent( lpPlayInfo , &lpTransRecord->smCharInfo );		//별 포인트 이벤트 티켓 발생 레벨



	//if (  rsServerConfig.TestSeverMode || lpTransRecord->GameSaveInfo.SaveTime<(tServerTime-(60*60*24*10)) ) {		//접속한지 10일 이상된 데이타 플랙초기화
		//테스트 서버는 능력치 초기화 플랙을 0으로 설정 ( 능력치 초기화 횟수 무한 )
		lpTransRecord->smCharInfo.wVersion[1] = 0;
	//}


	if ( rsServerConfig.FixedStartField )
		lpTransRecord->GameSaveInfo.PlayStageNum = rsServerConfig.FixedStartField;				//시작필드 강제 지정

	//로그인 서버 보안키 설정
	rsSet_LoginServerSafeKey( &lpTransRecord->smCharInfo );


/*
	//구버전 140->150 컨버터
	if ( lpTransRecord->GameSaveInfo.Head<dwRecordVersion ) {
		//저장된 아이템 데이타를 150 포맷으로 인증변환
		ConvertItem_Server150(lpTransRecord);
	}
*/


	if(!SendSerializedRecord(lpsmSock, *lpTransRecord))
		return FALSE;
/*
	if ( TransRecordData.smCharInfo.Life[0]==0 ) {
		//죽으면서 드롭한 사람 시작 좌표 마을로 보정 후 저장
		TransRecordData.smCharInfo.Life[0] = 1;
		TransRecordData.GameSaveInfo.PlayStageNum = 3;
		TransRecordData.GameSaveInfo.PosX = 746752;
		TransRecordData.GameSaveInfo.PosZ = -4464384;

		fp = fopen( szFile , "wb" );
		if ( fp ) {
			fwrite( &TransRecordData , sizeof(TRANS_RECORD_DATA) , 1, fp );
			fclose( fp );
		}
	}
*/
	return TRUE;
}

#define	RECORD_ITEM_INFO_HEAD_SIZE		44

//불러온 아이템 목록을 유저정보에 저장
int rsRECORD_DBASE::MakeRecordItemList( rsPLAYINFO *lpPlayInfo )
{
	int cnt,cnt2;

	BYTE	*lpRecItem;
	sRECORD_ITEM	sRecordItem;
	int		size;
	int		BuffSize;
	smTRANS_COMMAND_EX	smTransCommand;

	sTHROW_ITEM_INFO	ThrowItemInfo[THROW_ITEM_INFO_MAX];			//버려진 아이템 정보
	int					ThrowItemCount;								//버려진 아이템 카운터

	lpRecItem = (BYTE *)&TransRecordData.Data;
	BuffSize = 0;
	ThrowItemCount = 0;

	ZeroMemory( lpPlayInfo->ServerPotion , sizeof(int)*3*4 );

	if ( TransRecordData.ItemCount>RECORD_ITEM_MAX )  TransRecordData.ItemCount = RECORD_ITEM_MAX; 
	if ( TransRecordData.ThrowItemCount>THROW_ITEM_INFO_MAX ) TransRecordData.ThrowItemCount = THROW_ITEM_INFO_MAX;

	for( cnt=0;cnt<TransRecordData.ItemCount;cnt++ ) {
		if ( cnt>=(INVENTORY_MAXITEM*2) ) break;

		if ( rsServerConfig.PotionMonitor ) {
			//압축데이타 서버 아이템 해독용 ( Z/NZ 방식 ) - 물약 계열 아이템을 확인하여 수량 파악
			DecodeCompress_ItemPotion( lpPlayInfo , (BYTE *)lpRecItem , (BYTE *)&sRecordItem , RECORD_ITEM_INFO_HEAD_SIZE , &TransRecordData );
		}
		else {
			//압축 데이타 해독 ( Z/NZ 방식 )
			DecodeCompress( (BYTE *)lpRecItem , (BYTE *)&sRecordItem , RECORD_ITEM_INFO_HEAD_SIZE );
		}

		if ( sRecordItem.sItemInfo.CODE && sRecordItem.sItemInfo.ItemHeader.Head && 
			sRecordItem.sItemInfo.ItemHeader.dwChkSum &&
			(sRecordItem.sItemInfo.CODE&sinITEM_MASK1)!=(sinPM1&sinITEM_MASK1) ) {

			//버려진 아이템 확인
			for( cnt2=0;cnt2<TransRecordData.ThrowItemCount;cnt2++ ) {
				if ( TransRecordData.ThrowItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
					TransRecordData.ThrowItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
					TransRecordData.ThrowItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {

						if ( ThrowItemCount<THROW_ITEM_INFO_MAX ) {
							//실제로 존재하는 아이템 확인 ( 던져진 아이템 목록 정리 )
							memcpy( &ThrowItemInfo[ThrowItemCount++] , &TransRecordData.ThrowItemInfo[cnt2] ,sizeof(sTHROW_ITEM_INFO) );
						}
						break;
					}
			}

			if ( cnt2>=TransRecordData.ThrowItemCount ) {
				for( cnt2=0;cnt2<cnt;cnt2++ ) {
					//복사아이템 검사
					if ( lpPlayInfo->InvenItemInfo[cnt2].dwCode && 
						lpPlayInfo->InvenItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
						lpPlayInfo->InvenItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
						lpPlayInfo->InvenItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {

							//로그에 기록
							smTransCommand.WParam = 8070;
							smTransCommand.WxParam = 1;
							smTransCommand.LxParam = 0;
							smTransCommand.LParam = sRecordItem.sItemInfo.CODE;
							smTransCommand.SParam = sRecordItem.sItemInfo.ItemHeader.Head;
							smTransCommand.EParam = sRecordItem.sItemInfo.ItemHeader.dwChkSum;
							RecordHackLogFile( lpPlayInfo , &smTransCommand );
							break;
						}
				}
				if ( cnt2>=cnt ) {
					lpPlayInfo->InvenItemInfo[cnt].dwCode = sRecordItem.sItemInfo.CODE;
					lpPlayInfo->InvenItemInfo[cnt].dwKey  = sRecordItem.sItemInfo.ItemHeader.Head;
					lpPlayInfo->InvenItemInfo[cnt].dwSum  = sRecordItem.sItemInfo.ItemHeader.dwChkSum;
				}
			}
		}

		size = ((int *)lpRecItem)[0];
		BuffSize += size;
		lpRecItem += size;
		if ( BuffSize>=(sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX) ) break;			//버퍼 크기 초과시
	}


	lpPlayInfo->ThrowItemCount = ThrowItemCount;
	memcpy( lpPlayInfo->ThrowItemInfo , ThrowItemInfo , sizeof(sTHROW_ITEM_INFO)*ThrowItemCount );


	return TRUE;
}


//저장할 데이타를 분할하여 받음
int rsRECORD_DBASE::RecvRecordDataFromServer( TRANS_RECORD_DATAS *lpTransRecord )
{
	const RecordFragmentResult result = ReceiveSerializedRecord(
		lpTransRecord, TransRecordData, TransDataBlock, TransLastPartCount);
	if(result == RecordFragmentResult::Invalid)
	{
		TransRecordData.code = 0;
		return FALSE;
	}
	if(result == RecordFragmentResult::Complete)
	{
		TransRecordData.code = 0;
		return TRUE;
	}
	return FALSE;
}

// The share of its level (percent) a save may add before the server must explain the gain, and the share it may
// add beyond the experience the server sent.
constexpr int kUnexplainedLevelPercent = 5;

//저장할 데이타를 분할하여 받음
bool ExperienceGainExplained( std::uint64_t gain , std::int64_t reported , const std::int64_t (&delivered)[8] )
{
	if ( reported<0 ) return false;
	std::uint64_t explained = static_cast<std::uint64_t>(reported);
	for ( const std::int64_t amount : delivered )
		explained = Priston::Experience::Add( explained , static_cast<std::uint64_t>( std::max<std::int64_t>( amount , 0 ) ) );
	// 2 * (gain - explained) > gain, without overflow.
	return Priston::Experience::Subtract( gain , explained )<=gain/2;
}

int rsRECORD_DBASE::RecvRecordDataFromClient( TRANS_RECORD_DATAS *lpTransRecord , rsPLAYINFO *lpPlayInfo )
{
	//char *lpHexBuff;
	char szFile[256];
	char szBackupFile[256];
	FILE	*fp;
	int		size;
	int		cnt;
	int		CopyVal;
	char	*lpBuff;
	smTRANS_COMMAND	smTransCommand;

	int	Level = lpPlayInfo->smCharInfo.Level;
	int CrackUser = lpPlayInfo->CrackWarning;
	char *lpRecordMemBuff = lpPlayInfo->lpRecordDataBuff;

	const RecordFragmentResult fragmentResult = ReceiveSerializedRecord(
		lpTransRecord, TransRecordData, TransDataBlock, TransLastPartCount);
	if(fragmentResult == RecordFragmentResult::Invalid)
	{
		TransRecordData.code = 0;
		return -4;
	}
	if(fragmentResult == RecordFragmentResult::Pending)
		return FALSE;

	if ( fragmentResult==RecordFragmentResult::Complete && TransRecordData.code==smTRANSCODE_RECORDDATA ) {
		//파일로 저장
		//wsprintf( szFile , "userdata\\%s.dat" , TransRecordData.smCharInfo.szName );

		TransRecordData.GameSaveInfo.SaveTime = (int)tServerTime;

		if ( !IsSavedChangeJobAllowed( TransRecordData.smCharInfo.ChangeJob , lpPlayInfo->spChangeJob_Granted ) ) {
			TransRecordData.code=0;
			return -16;
		}
		rsChangeJob5QuestSave( lpPlayInfo , &TransRecordData.GameSaveInfo.ChangeJob5Quest );
		TransRecordData.GameSaveInfo.QuestRewardLog = lpPlayInfo->spQuestRewardLog;
		rsEliteQuestSave( lpPlayInfo , &TransRecordData.GameSaveInfo.EliteQuest ,
			&TransRecordData.GameSaveInfo.dwElementaryQuestLog , &TransRecordData.GameSaveInfo.dwLevelQuestLog );

		if ( CheckCharForm( &TransRecordData.smCharInfo )==FALSE ) {
			//캐릭터 정보 코드 확인 오류
			TransRecordData.code=0;
			return -1;
		}

		if ( lpPlayInfo->AdminMode<3 && lstrcmp( TransRecordData.smCharInfo.szName , lpPlayInfo->szName )!=0 ) {
			//캐릭터 이름이 틀림 오류
			TransRecordData.code=0;
			return -15;
		}

		if ( TransRecordData.size<=0 ) {
			return -4;						//크기 오류
		}

		if ( TransRecordData.smCharInfo.Level<Level ) {
			//나중에 저장된 레벨이 현재 레벨보다 작다
			TransRecordData.code=0;
			return -2;
		}

		//기록 데이타 아이템 이상 유무 확인
		if ( CheckRecordDataItem( &TransRecordData )==FALSE ) {
			//아이템 데이타 이상 발견

			//최근 오류 파일 기록
			fp = fopen( "DataServer\\LastError.dat" , "wb" );
			if ( fp ) {
				cnt = static_cast<int>(fwrite( &TransRecordData , TransRecordData.size , 1, fp ));
				fclose( fp );
			}

			TransRecordData.code=0;
			return -5;
		}

#ifndef _SERVER_MODE_OLD			//구버전 호환용

		if ( lpPlayInfo->smCharInfo.Level>0 && 
			TransRecordData.smCharInfo.Level>=6 && 
			abs( lpPlayInfo->smCharInfo.Level-TransRecordData.smCharInfo.Level )>=2 &&
			lpPlayInfo->AdminMode<3 ) {
				//레벨 2단계 이상 급상승
				return -12;
			}

		std::uint64_t exp,exp2;
		int		money;

		//돈과 경험치가 서버에서 계산한 수치와 비숫한지 확인
		exp = GetExp64( &TransRecordData.smCharInfo );
		
		exp = Priston::Experience::Subtract(exp, lpPlayInfo->spExp_Start);
		money = TransRecordData.smCharInfo.Money - lpPlayInfo->spMoney_Start;


/*
		if ( TransRecordData.smCharInfo.Level<79 &&	//레벨 79는 경험치가 오르지 않게 막혀 있음
			abs( exp-(TransRecordData.GameSaveInfo.TotalExp^TransRecordData.GameSaveInfo.PosX) )>(Permit_CheckExp*TransRecordData.smCharInfo.Level) ) {

			TransRecordData.code=0;
			return -6;
		}

		if ( abs( money-(TransRecordData.GameSaveInfo.TotalMoney^TransRecordData.GameSaveInfo.PosZ) )>Permit_CheckMoney ) {
			TransRecordData.code=0;
			return -7;
		}
*/

		if ( ReformCharStatePoint( &TransRecordData.smCharInfo , TransRecordData.GameSaveInfo.dwLevelQuestLog )==FALSE ) {
			//캐릭터 정보 문제 발생
			TransRecordData.code=0;
			return -8;
		}

		//Check ExpIncrease Rate
		if (lpPlayInfo->AdminMode < 1) {

			exp2 = Priston::Experience::Percent(GetLevelExperience(TransRecordData.smCharInfo.Level), kUnexplainedLevelPercent);

			if (exp > exp2) {	//경험치 획득량 큰경우만 해당
                if (!ExperienceGainExplained(exp, GetSaveTotalSubExp( TransRecordData.GameSaveInfo ),
                    lpPlayInfo->dwGameServerExp)) {
					TransRecordData.code = 0;
					return -9;
				}
			}
		}

		std::uint64_t tExp,sExp;
		///////////////////////////// 게임서버 경험치 확인 ////////////////////
		tExp = static_cast<std::uint64_t>(lpPlayInfo->dwGameServerExp[0]) + lpPlayInfo->dwGameServerExp[1] + lpPlayInfo->dwGameServerExp[2] + lpPlayInfo->dwGameServerExp[3] +
				lpPlayInfo->dwGameServerExp[4] + lpPlayInfo->dwGameServerExp[5] + lpPlayInfo->dwGameServerExp[6] + lpPlayInfo->dwGameServerExp[7];
		//게임 서버로 부터 받은 경험치
		exp = Priston::Experience::Subtract(GetExp64(&TransRecordData.smCharInfo), lpPlayInfo->spExp_Start);
		
		if ( exp>tExp ) 
		{
			sExp = exp-tExp;			//보조 획득 경험치

			exp2 = Priston::Experience::Percent(GetLevelExperience(TransRecordData.smCharInfo.Level), kUnexplainedLevelPercent);

			exp2 = Priston::Experience::EventExperience(exp2, rsServerConfig.Event_ExpUp);		//경험치업 이벤트일때

			if ( rsServerConfig.ExpFixMode>0 )
			{
				exp2 = Priston::Experience::Percent(exp2, rsServerConfig.ExpFixMode);
			}
			else
			{
				exp2 /= 2;		//50 %
			}


			if ( sExp>exp2 && sExp>(tExp/2) ) 
			{

				//게임서버에서 들어간 경험치와 클라이언트 경험치의 오차 범위 큼
				//경험치 강제 보정
				if ( (lpPlayInfo->dwLastSaveTime+10*1000)<dwPlayServTime )
					lpPlayInfo->RecordWarningCount ++;

				lpPlayInfo->RecordWarningExp = TransRecordData.smCharInfo.Exp; 

				if ( rsServerConfig.ExpFixMode ) 
				{
					SetExp64( &TransRecordData.smCharInfo , Priston::Experience::Add(lpPlayInfo->spExp_Start, Priston::Experience::Add(tExp, tExp/10), ExpLevelTable[CHAR_LEVEL_MAX]-1) );
					//TransRecordData.smCharInfo.Exp = (int)(lpPlayInfo->spExp_Start+tExp+(tExp/10));
				}
				//return -13;
			}
			else 
			{
				lpPlayInfo->RecordWarningCount = 0;
				lpPlayInfo->RecordWarningExp = 0; 
			}
		}
		else 
		{
			lpPlayInfo->RecordWarningCount = 0;
			lpPlayInfo->RecordWarningExp = 0; 
		}
		///////////////////////////////////////////////////////////////////////////

		//스킬 첵크
		if ( CheckSkillPoint( &TransRecordData.smCharInfo , &TransRecordData.GameSaveInfo.SkillInfo , 0 ,
			TransRecordData.GameSaveInfo.dwLevelQuestLog , TransRecordData.GameSaveInfo.dwElementaryQuestLog )==FALSE ) {
			//스킬포인트 조작 오류
			return	-10;
		}
		else {
			if ( rsServerConfig.Disable_DecSkillPoint ) {
				//스킬 포인트 감소 불가 
				//( 중국판 - 스킬포인트 내렸다 올렸다 하는 해킹 - 한번 올리면 영원히 못내리도록 하자 )
				for( cnt=0;cnt<SKILL_SLOT_COUNT;cnt++ ) {
					if ( TransRecordData.GameSaveInfo.SkillInfo.bSkillPoint[cnt]<lpPlayInfo->bSkillPoint[cnt] ) {
						//스킬 포인트가 줄었당 ( 스킬포인트 오류 발생 시킴 )
						return	-10;
					}
				}
			}
		}

		//스킬 포인트 버퍼에 저장
		memcpy( lpPlayInfo->bSkillPoint , TransRecordData.GameSaveInfo.SkillInfo.bSkillPoint , SKILL_SLOT_COUNT );

		if ( TransRecordData.smCharInfo.Weight[0]<0 || 
			TransRecordData.smCharInfo.Weight[0]>(TransRecordData.smCharInfo.Weight[1]+1500) ) {
			
				if ( TransRecordData.smCharInfo.Weight[1]!=0 ) {
					//무게 오류
					TransRecordData.code=0;
					return -11;
				}
		}

		// 직업 코드 오류 ( 직업이 게임중에 바뀐것으로 추정 )
		if ( lpPlayInfo->smCharInfo.JOB_CODE==0 ) 
			lpPlayInfo->smCharInfo.JOB_CODE = TransRecordData.smCharInfo.JOB_CODE;

		if ( lpPlayInfo->AdminMode<2 && lpPlayInfo->smCharInfo.JOB_CODE!=TransRecordData.smCharInfo.JOB_CODE ) {
			TransRecordData.code=0;
			return -14;
		}


#endif

	//필연적인 선물 아이템
	TransRecordData.smCharInfo.sPresentItem[0] = lpPlayInfo->sLowLevel_PresentItem[0];
	TransRecordData.smCharInfo.sPresentItem[1] = lpPlayInfo->sLowLevel_PresentItem[1];


	if ( rsServerConfig.Event_StarPointTicket ) 
		CloseStarPointEvent( lpPlayInfo , &TransRecordData.smCharInfo );		//별 포인트 이벤트 티켓 발생 레벨


		GetUserDataFile( lpPlayInfo->szName , szFile );
		GetUserDataBackupFile( lpPlayInfo->szName , szBackupFile );
/*
		//흡수율 해킹한 유저는 경험치 백만 깍아서 저장
		if ( TransRecordData.smCharInfo.Defence>=500 || TransRecordData.smCharInfo.Absorption>=20 || TransRecordData.smCharInfo.Attack_Damage[1]>=80 || CrackUser ) {
			cnt = 200000;
			if ( TransRecordData.smCharInfo.Exp>cnt ) {
				TransRecordData.smCharInfo.Exp -= cnt;
			}
			else {
				TransRecordData.smCharInfo.Exp = 0;
			}
		}
*/
		if ( FieldEntryRefused( TransRecordData.GameSaveInfo.PlayStageNum , TransRecordData.smCharInfo.Level ) ) {
			if ( !lpPlayInfo->AdminMode ) {
				//필드 레벨 제한 벗어난 경우
				TransRecordData.smCharInfo.Life[0] = 0;
				lpPlayInfo->dwHopeDisconnectTime = dwPlayServTime+5000;		//5초후 연결 종료

				//제한 구역 침범
				smTransCommand.WParam = 1840;
				smTransCommand.SParam = lpPlayInfo->smCharInfo.Level;
				smTransCommand.LParam = TransRecordData.GameSaveInfo.PlayStageNum;
				RecordHackLogFile( lpPlayInfo , &smTransCommand );
			}
		}

		if ( TransRecordData.smCharInfo.Life[0]==0 ) {
			//죽으면서 드롭한 사람 시작 좌표 마을로 보정 후 저장
			TransRecordData.smCharInfo.Life[0] = TransRecordData.smCharInfo.Life[1]/2;
			const sFIELD_POSITION town = StartTownPosition( TransRecordData.smCharInfo.JOB_CODE );
			TransRecordData.GameSaveInfo.PlayStageNum = town.Field;
			TransRecordData.GameSaveInfo.PosX = town.x;
			TransRecordData.GameSaveInfo.PosZ = town.z;
		}
		//저장할 당시의 계정ID 저장
		Priston::Text::Copy( TransRecordData.GameSaveInfo.szMasterID , lpPlayInfo->szID );

		//서버DB에 데이타 저장요구
		//if ( rsSaveRecData( &TransRecordData , 0,  szFile , szBackupFile )==FALSE ) {
			//저장할 길이 보정
			size = TransRecordData.size;
			if ( size<srRECORD_DEFAULT_SIZE ) size=srRECORD_DEFAULT_SIZE;

			if ( lpRecordMemBuff && size<=srRECORD_MEMORY_SIZE ) {
				memcpy( lpRecordMemBuff , &TransRecordData , TransRecordData.size );	//메모리 보관후 저장 방식
			}
			else {
				CopyVal = CopyFile( szFile, szBackupFile , FALSE );		//파일백업

				lpBuff = lpPlayInfo->lpRecordDataBuff;
				lpPlayInfo->lpRecordDataBuff = (char *)&TransRecordData;

				rsSaveThrowData( lpPlayInfo );
				rsRecordMemoryBuff_CheckInvenItem( lpPlayInfo );

				cnt = Priston::LegacyRecordData::Save(
					szFile, TransRecordData, static_cast<std::size_t>(size)) ? 1 : 0;

				lpPlayInfo->lpRecordDataBuff = lpBuff;

				if ( lpRecordMemBuff )
					((TRANS_RECORD_DATA *)lpRecordMemBuff)->size = 0;

			}

		TransRecordData.code=0;
		return TRUE;
	}

	TransLastPartCount = lpTransRecord->Count;

	return FALSE;
}

//메모리 버퍼를 파일로 저장
int rsRecordMemoryBuffToFile( rsPLAYINFO *lpPlayInfo , char *szName ,  char *lpRecordMemBuff )
{
	char szFile[256];
	char szBackupFile[256];
	int		size;

	if ( !szName || !szName[0] ) return FALSE;
	if ( lpPlayInfo->szServerID[0] ) return TRUE;


	if ( lpRecordMemBuff && ((TRANS_RECORD_DATA *)lpRecordMemBuff)->size>0 ) {

		GetUserDataFile( szName , szFile );
		GetUserDataBackupFile( szName , szBackupFile );

		CopyFile( szFile, szBackupFile , FALSE );		//파일백업

		size = ((TRANS_RECORD_DATA *)lpRecordMemBuff)->size;
		if ( size<srRECORD_DEFAULT_SIZE ) size=srRECORD_DEFAULT_SIZE;

		if ( lpPlayInfo ) {
			//서버 포션 저장
			rsSaveServerPotion( lpPlayInfo , &((TRANS_RECORD_DATA *)lpRecordMemBuff)->GameSaveInfo );
			//포스오브 사용 저장
			rsSaveServerForce( lpPlayInfo , &((TRANS_RECORD_DATA *)lpRecordMemBuff)->GameSaveInfo );
		}



		if(Priston::LegacyRecordData::Save(
			szFile,
			*reinterpret_cast<TRANS_RECORD_DATA*>(lpRecordMemBuff),
			static_cast<std::size_t>(size)))
		{
			return TRUE;
		}
	}

	return FALSE;
}


//버려진 아이템 메모리버퍼 데이타에 저장 
int rsSaveThrowData( rsPLAYINFO *lpPlayInfo )
{
	TRANS_RECORD_DATA	*lpTransRecordData;
	sTHROW_ITEM_INFO *lpThrowItemList;
	int cnt;

	if ( !lpPlayInfo->lpRecordDataBuff ) return FALSE;


	lpThrowItemList = lpPlayInfo->ThrowItemInfo;
	lpTransRecordData = (TRANS_RECORD_DATA *)lpPlayInfo->lpRecordDataBuff;
	
	cnt = lpPlayInfo->ThrowItemCount;
	if ( cnt>THROW_ITEM_INFO_MAX )  cnt = THROW_ITEM_INFO_MAX;

	memcpy( &lpTransRecordData->ThrowItemInfo , lpThrowItemList , sizeof(sTHROW_ITEM_INFO)*cnt );
	lpTransRecordData->ThrowItemCount = cnt;
/*
	memcpy( &lpTransRecordData->ThrowItemInfo , lpThrowItemList , sizeof(sTHROW_ITEM_INFO)*lpPlayInfo->ThrowItemCount );
	lpTransRecordData->ThrowItemCount = lpPlayInfo->ThrowItemCount;
*/
	//버려진 돈기록 ( 원래 저장된값보다 작은경우만 저장 - 복사방지 )
	if ( lpPlayInfo->UnsaveMoney>=0 && lpTransRecordData->smCharInfo.Money>lpPlayInfo->UnsaveMoney ) 
		lpTransRecordData->GameSaveInfo.LastMoeny = lpPlayInfo->UnsaveMoney+1;			//돈 기록

	lpPlayInfo->ThrowItemCount = 0;
	lpPlayInfo->UnsaveMoney = -1;

	return TRUE;
}


//저장할 메모리버퍼의 아이템이 올바른지 전부 확인
int rsRecordMemoryBuff_CheckInvenItem( rsPLAYINFO *lpPlayInfo , int Mode )
{

	BYTE	*lpRecItem;
	TRANS_RECORD_DATA	*lpTransRecordData;
	sRECORD_ITEM	sRecordItem;
	int cnt,cnt2,cnt3;
	INT64 money;
	smTRANS_COMMAND_EX	smTransCommand;
	int	size,BuffSize;
	int	flag;

	sTHROW_ITEM_INFO	ThrowItemInfo[THROW_ITEM_INFO_MAX];			//버려진 아이템 정보
	int				ThrowItemCount =0;											//버려진 아이템 카운터


	if ( !lpPlayInfo->lpRecordDataBuff )	return FALSE;

	if ( lpPlayInfo->AdminMode>=3 ) return FALSE;

	lpTransRecordData = (TRANS_RECORD_DATA *)lpPlayInfo->lpRecordDataBuff;

	lpRecItem = (BYTE *)&lpTransRecordData->Data;
	BuffSize = 0;


	for( cnt=0;cnt<lpTransRecordData->ItemCount;cnt++ ) {
		if ( cnt>=(INVENTORY_MAXITEM*2) ) break;

		//압축 데이타 해독 ( Z/NZ 방식 )
		DecodeCompress( (BYTE *)lpRecItem , (BYTE *)&sRecordItem , RECORD_ITEM_INFO_HEAD_SIZE );


		if ( sRecordItem.sItemInfo.CODE && 
			sRecordItem.sItemInfo.ItemHeader.Head && sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {

			flag = 0;

			if ( (sRecordItem.sItemInfo.CODE&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1) ) {
				//아이템 [ 물약 ]
				if ( lpPlayInfo->TradePotionInfoCount>0 ) {
					//거래 물약 제거 (거래직후 게임이 저장되지 않은 경우 , 거래했던 물약과 같은 종류 모두 제거 )
					if ( rsGetTradePotionInfo( lpPlayInfo , sRecordItem.sItemInfo.CODE )==TRUE ) {
						flag = 0;
					}
				}
				else {
					flag=-1;
				}
			}
			else {
				//일반 아이템의 경우

				//인벤토리 검사
				for( cnt2=0;cnt2<INVEN_ITEM_INFO_MAX;cnt2++ ) {
					if ( lpPlayInfo->InvenItemInfo[cnt2].dwCode &&
						lpPlayInfo->InvenItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
						lpPlayInfo->InvenItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
						lpPlayInfo->InvenItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {
							lpPlayInfo->InvenItemInfo[cnt2].dwCode = 0;
							flag++;
						}
				}

				//창고 검사
				if ( lpPlayInfo->OpenWarehouseInfoFlag ) {
					for( cnt2=0;cnt2<100;cnt2++ ) {
						if ( lpPlayInfo->WareHouseItemInfo[cnt2].dwCode &&
							lpPlayInfo->WareHouseItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
							lpPlayInfo->WareHouseItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
							lpPlayInfo->WareHouseItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {

								lpPlayInfo->WareHouseItemInfo[cnt2].dwCode = 0;
								flag++;
							}
					}
				}
			}

			if ( flag==0 ) {
				//아이템이 존재 하지 않음 ( 제거 시킴 )
				for( cnt2=0;cnt2<lpTransRecordData->ThrowItemCount;cnt2++ ) {
					if ( lpTransRecordData->ThrowItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
						lpTransRecordData->ThrowItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
						lpTransRecordData->ThrowItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {
							break;
						}
				}

				if ( ThrowItemCount<THROW_ITEM_INFO_MAX ) {

					for(cnt3=0;cnt3<ThrowItemCount;cnt3++) {
						if ( ThrowItemInfo[cnt3].dwCode==sRecordItem.sItemInfo.CODE &&
							ThrowItemInfo[cnt3].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
							ThrowItemInfo[cnt3].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {
								break;
							}
					}
					if ( cnt3>=ThrowItemCount ) {
						ThrowItemInfo[ThrowItemCount].dwCode	= sRecordItem.sItemInfo.CODE;
						ThrowItemInfo[ThrowItemCount].dwKey		= sRecordItem.sItemInfo.ItemHeader.Head;
						ThrowItemInfo[ThrowItemCount].dwSum		= sRecordItem.sItemInfo.ItemHeader.dwChkSum;
						ThrowItemCount++;
					}

				}

				if ( cnt2>=lpTransRecordData->ThrowItemCount ) {
					//로그에 기록
					smTransCommand.WParam = 8000;
					smTransCommand.WxParam = 1;
					smTransCommand.LxParam = 0;
					smTransCommand.LParam = sRecordItem.sItemInfo.CODE;
					smTransCommand.SParam = sRecordItem.sItemInfo.ItemHeader.Head;
					smTransCommand.EParam = sRecordItem.sItemInfo.ItemHeader.dwChkSum;
					RecordHackLogFile( lpPlayInfo , &smTransCommand );
				}
			}
			else {
				if ( flag>0 ) {
					//아이템이 존재 하지만 버려진 코드에 있는지 재확인( 제거 시킴 )
					for( cnt2=0;cnt2<lpTransRecordData->ThrowItemCount;cnt2++ ) {
						if ( lpTransRecordData->ThrowItemInfo[cnt2].dwCode==sRecordItem.sItemInfo.CODE &&
							lpTransRecordData->ThrowItemInfo[cnt2].dwKey==sRecordItem.sItemInfo.ItemHeader.Head &&
							lpTransRecordData->ThrowItemInfo[cnt2].dwSum==sRecordItem.sItemInfo.ItemHeader.dwChkSum ) {

								if ( ThrowItemCount<THROW_ITEM_INFO_MAX ) {
									ThrowItemInfo[ThrowItemCount].dwCode	= sRecordItem.sItemInfo.CODE;
									ThrowItemInfo[ThrowItemCount].dwKey		= sRecordItem.sItemInfo.ItemHeader.Head;
									ThrowItemInfo[ThrowItemCount].dwSum		= sRecordItem.sItemInfo.ItemHeader.dwChkSum;
									ThrowItemCount++;
								}
								break;
							}
					}
				}
			}

			if ( flag>1 ) {
				//복사아이템 발견 처리

				//로그에 기록
				smTransCommand.WParam = 8000;
				smTransCommand.WxParam = flag;
				smTransCommand.LxParam = 0;
				smTransCommand.LParam = sRecordItem.sItemInfo.CODE;
				smTransCommand.SParam = sRecordItem.sItemInfo.ItemHeader.Head;
				smTransCommand.EParam = sRecordItem.sItemInfo.ItemHeader.dwChkSum;
				RecordHackLogFile( lpPlayInfo , &smTransCommand );
			}
		}

		size = ((int *)lpRecItem)[0];
		BuffSize += size;
		lpRecItem += size;
		if ( BuffSize>=(sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX) ) break;			//버퍼 크기 초과시
	}
	if ( ThrowItemCount>0 ) {
		memcpy( lpTransRecordData->ThrowItemInfo , ThrowItemInfo, sizeof(sTHROW_ITEM_INFO)*ThrowItemCount );
		lpTransRecordData->ThrowItemCount = ThrowItemCount;
	}

	//창고를 연적이 있으면 창고도 검사

	sWAREHOUSE WareHouseCheck;
	TRANS_WAREHOUSE	TransWareHouse;
	int	WareHouseFixFlag = 0;
	char szFileName[128];
	char szItemName[64];
	FILE *fp;


	if ( lpPlayInfo->OpenWarehouseInfoFlag && (lpPlayInfo->dwDataError&rsDATA_ERROR_WAREHOUSE)==0 ) {
		GetWareHouseFile( lpPlayInfo->szID , szFileName );

		fp = fopen( szFileName , "rb" );
		if ( fp ) {
			fread( &TransWareHouse , sizeof(TRANS_WAREHOUSE), 1 , fp );
			fclose(fp);
		}
		else {
			lpPlayInfo->OpenWarehouseInfoFlag = 0;
		}
	}


skip_Warehouse:

	if ( lpPlayInfo->OpenWarehouseInfoFlag ) {

		//창고 압축 풀어서 아이템 검사하여 설정
		DecodeCompress( (BYTE *)TransWareHouse.Data , (BYTE *)&WareHouseCheck , sizeof(sWAREHOUSE) );

			//오류난 창고 확인
			DWORD	dwChkSum = 0;
			char	*szComp = (char *)&WareHouseCheck;

			for( cnt=0;cnt<sizeof(sWAREHOUSE);cnt++ ) {
				dwChkSum += szComp[cnt]*(cnt+1);
			}
			if ( dwChkSum!=TransWareHouse.dwChkSum ) {
				lpPlayInfo->OpenWarehouseInfoFlag = 0;
				goto skip_Warehouse;
			}



		for(cnt=0;cnt<100;cnt++) {
			if ( WareHouseCheck.WareHouseItem[cnt].Flag ) {

				flag = 0;
				for( cnt2=0;cnt2<INVEN_ITEM_INFO_MAX;cnt2++ ) {
					if ( lpPlayInfo->InvenItemInfo[cnt2].dwCode &&
						lpPlayInfo->InvenItemInfo[cnt2].dwCode==WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE &&
						lpPlayInfo->InvenItemInfo[cnt2].dwKey==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head &&
						lpPlayInfo->InvenItemInfo[cnt2].dwSum==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum ) {
							lpPlayInfo->InvenItemInfo[cnt2].dwCode = 0;
							flag++;
						}
				}

				for( cnt2=0;cnt2<100;cnt2++ ) {
					if ( lpPlayInfo->WareHouseItemInfo[cnt2].dwCode &&
						lpPlayInfo->WareHouseItemInfo[cnt2].dwCode==WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE &&
						lpPlayInfo->WareHouseItemInfo[cnt2].dwKey==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head &&
						lpPlayInfo->WareHouseItemInfo[cnt2].dwSum==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum ) {

						lpPlayInfo->WareHouseItemInfo[cnt2].dwCode = 0;
						flag++;
					}
				}

				if ( !flag ) {
					WareHouseCheck.WareHouseItem[cnt].Flag = 0;
					WareHouseFixFlag ++;


					//데이타 오류날 수 있기 때문에 버퍼에 이동후 로그 기록
					memcpy( szItemName , WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemName , 32 );
					szItemName[31] = 0;

					//로그에 기록
					smTransCommand.WParam = 8000;
					smTransCommand.WxParam = 3;
					smTransCommand.LxParam = 0;
					smTransCommand.LParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE;
					smTransCommand.SParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head;
					smTransCommand.EParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum;

					RecordHackLogFile( lpPlayInfo , &smTransCommand );
				}

				if ( flag>1 ) {
					//로그에 기록
					smTransCommand.WParam = 8000;
					smTransCommand.WxParam = flag;
					smTransCommand.LxParam = 0;
					smTransCommand.LParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE;
					smTransCommand.SParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head;
					smTransCommand.EParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum;
					RecordHackLogFile( lpPlayInfo , &smTransCommand );
				}
			}
		}

		if ( WareHouseCheck.Money ) {
			lpPlayInfo->WareHouseMoney = (WareHouseCheck.Money-2023);
			money = lpTransRecordData->smCharInfo.Money;
			money += lpPlayInfo->WareHouseMoney;

			if( lpTransRecordData->smCharInfo.Money<0 ) {
				//캐릭 주머니의 돈이 - 인경우 창고의 돈으로 보정
				lpTransRecordData->smCharInfo.Money = 0;
				money = lpPlayInfo->WareHouseMoney;
			}
		}
		else {
			lpPlayInfo->WareHouseMoney = 0;
			money = lpTransRecordData->smCharInfo.Money;
		}



		if ( money>lpPlayInfo->ServerMoney ) {
			//로그에 기록
			smTransCommand.WParam = 8010;
			smTransCommand.LParam = 2;
			smTransCommand.SParam = lpPlayInfo->ServerMoney;
			smTransCommand.EParam = (int)money;
			RecordHackLogFile( lpPlayInfo , &smTransCommand );

			cnt2 = (int)(money-lpPlayInfo->ServerMoney);
			lpTransRecordData->smCharInfo.Money -= cnt2;
			lpPlayInfo->UnsaveMoney = -1;
			lpTransRecordData->GameSaveInfo.LastMoeny = -1;

			if ( lpTransRecordData->smCharInfo.Money<0 ) {
				WareHouseCheck.Money += lpTransRecordData->smCharInfo.Money;
				if ( WareHouseCheck.Money<2023 ) WareHouseCheck.Money = 2023;
				WareHouseFixFlag ++;

				lpTransRecordData->smCharInfo.Money=0;
			}

		}

		if ( WareHouseFixFlag && !Mode ) {

			//창고 저장
			if ( SaveWareHouse( &WareHouseCheck , &TransWareHouse )==TRUE ) {
				//창고 데이타 저장
				rsSaveWareHouseData( lpPlayInfo->szID , &TransWareHouse );
			}
		}
	}
	else {
	//if ( WareHouseCheck.Money ) 
	//			lpPlayInfo->ServerMoney += WareHouseCheck.Money-2023;

		//돈 수치 검사하여 보정
		if ( lpTransRecordData->smCharInfo.Money>lpPlayInfo->ServerMoney ) {

			//로그에 기록
			smTransCommand.WParam = 8010;
			smTransCommand.LParam = 1;
			smTransCommand.SParam = lpPlayInfo->ServerMoney;
			smTransCommand.EParam = lpTransRecordData->smCharInfo.Money;
			RecordHackLogFile( lpPlayInfo , &smTransCommand );

			lpTransRecordData->smCharInfo.Money = lpPlayInfo->ServerMoney;
			lpPlayInfo->UnsaveMoney = -1;
			if ( lpTransRecordData->smCharInfo.Money<0 ) lpTransRecordData->smCharInfo.Money=0;
		}

		money = lpTransRecordData->GameSaveInfo.LastMoeny;

		if ( money &&  (money-1)>lpPlayInfo->ServerMoney ) {

			//로그에 기록
			smTransCommand.WParam = 8010;
			smTransCommand.LParam = 3;
			smTransCommand.SParam = lpPlayInfo->ServerMoney;
			smTransCommand.EParam = lpTransRecordData->GameSaveInfo.LastMoeny-1;
			RecordHackLogFile( lpPlayInfo , &smTransCommand );

			lpTransRecordData->GameSaveInfo.LastMoeny = lpPlayInfo->ServerMoney+1;
			if ( lpTransRecordData->GameSaveInfo.LastMoeny<0 ) lpTransRecordData->GameSaveInfo.LastMoeny=0;
		}

	}



	return TRUE;
}


//캐릭터 제거 기록 파일로 남김
int RecordDeleteCharacterError( char *szID , char *szName );

//해당 ID에 해당하는 캐릭터 데이타를 클라이언트로 전송함
int rsRECORD_DBASE::SendUserDataToClient( char *szID , smWINSOCK *lpsmSock , char *szServerID )
{
	char	szFile[256];
	char	szFile2[256];
	char	szFileInfo[256];
	WIN32_FIND_DATA		ffd;
	HANDLE				hFind;
	sPLAY_USER_DATA		sPlayUserData;
	TRANS_USERCHAR_INFO	TransUserCharInfo;
	_TRANS_CHAR_INFO	*lpCharInfo;
	FILE	*fp;
	int		cnt;
	int		FindCnt;
	int		DeleteCnt;
	int		LevelMax = 0;
	int		CharNameMax = CHAR_NAME_MAXLEN;

	//파일불러오기
	//wsprintf( szFileInfo , "userInfo\\%s.dat" , szID );

	if ( rsServerConfig.TT_DataServer_Count )
		CharNameMax = CHAR_NAME_MAXLEN+6;

	GetUserInfoFile( szID , szFileInfo );

	Priston::Text::Copy( LastAcessID , szID );

 	hFind = FindFirstFile( szFileInfo , &ffd );
	FindClose( hFind );

	if ( hFind==INVALID_HANDLE_VALUE ) {

		//CreateDirectory( szRecordUserInfoDir , NULL );			//디렉토리 생성

		//파일이 없을때 신규 생성
		ZeroMemory( &sPlayUserData , sizeof( sPLAY_USER_DATA ) );
		Priston::Text::Copy( sPlayUserData.szID , szID );
		Priston::Text::Copy( sPlayUserData.szHeader , "PS_TAILID 1.10" );

		fp = fopen( szFileInfo , "wb" );
		if ( !fp ) return FALSE;
		fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
		fclose(fp);
	}
	else {
		ZeroMemory( &sPlayUserData , sizeof( sPLAY_USER_DATA ) );

		fp = fopen( szFileInfo , "rb" );
		if ( !fp ) return FALSE;
		fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
		fclose(fp);

		if ( lstrcmpi( sPlayUserData.szID , szID )!=0 ) {
			//파일이 없을때 신규 생성
			ZeroMemory( &sPlayUserData , sizeof( sPLAY_USER_DATA ) );
			Priston::Text::Copy( sPlayUserData.szID , szID );
			Priston::Text::Copy( sPlayUserData.szHeader , "PS_TAILID 1.10" );

			fp = fopen( szFileInfo , "wb" );
			if ( !fp ) return FALSE;
			fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
			fclose(fp);
		}
	}

	TransUserCharInfo.code = smTRANSCODE_ID_SETUSERINFO;
	TransUserCharInfo.size = sizeof(TRANS_USERCHAR_INFO);
	Priston::Text::Copy( TransUserCharInfo.szID , szID );

	FindCnt = 0;
	DeleteCnt = 0;

	for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
		if ( sPlayUserData.szCharName[cnt][0] ) {
			//캐릭터 파일에서 데이타 입수 

			//wsprintf( szFile , "userdata\\%s.dat" , sPlayUserData.szCharName[cnt] );
			GetUserDataFile( sPlayUserData.szCharName[cnt] , szFile );

			ZeroMemory( &TransRecordData , sizeof(TRANS_RECORD_DATA) );

			if ( Priston::LegacyRecordData::Load(szFile, TransRecordData) ) {
				if ( lstrcmpi( TransRecordData.smCharInfo.szName , sPlayUserData.szCharName[cnt] )==0 &&
					lstrlen(sPlayUserData.szCharName[cnt])<CharNameMax ) {	//CHAR_NAME_MAXLEN  ) {

					lpCharInfo = (_TRANS_CHAR_INFO *)&TransUserCharInfo.CharInfo[FindCnt];

					Priston::Text::Copy( lpCharInfo->szName , TransRecordData.smCharInfo.szName );
					Priston::Text::Copy( lpCharInfo->szModelName , TransRecordData.smCharInfo.szModelName );
					Priston::Text::Copy( lpCharInfo->szModelName2 , TransRecordData.smCharInfo.szModelName2 );

					lpCharInfo->Brood = TransRecordData.smCharInfo.Brood;
					lpCharInfo->dwArmorCode = 0;
					//lpCharInfo->JOB_CODE = TransRecordData.smCharInfo.JOB_CODE |(TransRecordData.smCharInfo.ChangeJob<<24);
					lpCharInfo->JOB_CODE = TransRecordData.smCharInfo.JOB_CODE;
					lpCharInfo->Level = TransRecordData.smCharInfo.Level;

					if ( rsServerConfig.FixedStartField )
						lpCharInfo->StartField =rsServerConfig.FixedStartField;				//시작필드 강제 지정
					else
						lpCharInfo->StartField =TransRecordData.GameSaveInfo.PlayStageNum;

					if ( lpCharInfo->StartField==rsSOD_FIELD ) lpCharInfo->StartField = rsSOD_VILLAGE;
					if ( lpCharInfo->StartField==QUEST_ARENA_FIELD ) {
						if (!IsMorionJob(lpCharInfo->JOB_CODE))
							lpCharInfo->StartField = START_FIELD_NUM;
						else
							lpCharInfo->StartField = START_FIELD_MORYON;
					}

					if ( TransRecordData.smCharInfo.wPlayerKilling[0]>0 ) {
						//감옥에 갇혀있는 상태
						lpCharInfo->PosX = PrisonX;
						lpCharInfo->PosZ = PrisonZ;
					}
					else {
						lpCharInfo->PosX = TransRecordData.GameSaveInfo.PosX;
						lpCharInfo->PosZ = TransRecordData.GameSaveInfo.PosZ;
					}

					if ( LevelMax<lpCharInfo->Level ) LevelMax=lpCharInfo->Level;

					FindCnt++;
				}
				else {
					if ( TransRecordData.size ) {
						//오류캐릭파일 백업
						GetDeleteDataFile( sPlayUserData.szCharName[cnt] , szFile2 );
						CopyFile( szFile , szFile2 , FALSE );

						RecordDeleteCharacterError( szID , szFile );
					}

					DeleteFile( szFile );

					//오류난 이름 삭제
					sPlayUserData.szCharName[cnt][0] = 0;
					DeleteCnt++;
				}
			}
			else {
				//오류난 이름 삭제
				sPlayUserData.szCharName[cnt][0] = 0;
				DeleteCnt++;
			}
		}
	}

	if ( FindCnt>5 ) FindCnt=5;

	//클라이언트로 전송
	TransUserCharInfo.PlayUserCount = FindCnt;
	lpsmSock->Send2( (char *)&TransUserCharInfo , TransUserCharInfo.size , TRUE );


	//오류난 데이타 복구시 다시 저정
	if ( DeleteCnt ) {
		fp = fopen( szFileInfo , "wb" );
		if ( fp ) {
			fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
			fclose(fp);
		}
	}


	return LevelMax;
}

//캐릭터 데이타 정보 삽입
int rsRECORD_DBASE::InsertCharData( char *szID , char *szName , int Mode )
{
	char	szFile[256];
	sPLAY_USER_DATA		sPlayUserData;
	FILE	*fp;
	int		cnt;

	if ( !Mode && IsData( szName )==TRUE ) return FALSE;

	//파일불러오기
	//wsprintf( szFile , "userInfo\\%s.dat" , szID );
	GetUserInfoFile( szID , szFile );

	fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;

	fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
	fclose(fp);

	for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
		if ( !sPlayUserData.szCharName[cnt][0] ) {
			Priston::Text::Copy( sPlayUserData.szCharName[cnt] , szName );
			fp = fopen( szFile , "wb" );
			if ( fp ) {
				fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
				fclose(fp);
			}

			////////// 여기에 임시 유저 데이타 파일 삽입 ( 모든 메모리 Zero 세팅 ) //////////////
			if ( !Mode ) {
				GetUserDataFile( sPlayUserData.szCharName[cnt] , szFile );
				ZeroMemory( &TransRecordData , sizeof(TRANS_RECORD_DATA) );

				fp = fopen( szFile , "wb" );
				if ( fp ) {
					fwrite( &TransRecordData , srRECORD_MEMORY_SIZE , 1, fp );
					fclose( fp );
				}
			}

			return TRUE;
		}
	}

	return FALSE;
}


//캐릭터 데이타 삭제
int rsRECORD_DBASE::DeleteCharData( char *szID , char *szName )
{
	char szFile[256];
	char szDelFile[256];
	char szDelBackupFile[256];
	FILE	*fp;
	int		cnt;
	sPLAY_USER_DATA		sPlayUserData;

//	wsprintf( szFile , "userdata\\%s.dat" , szName );



	GetUserDataFile( szName , szDelFile );

	const bool loaded = Priston::LegacyRecordData::Load(szDelFile, TransRecordData);
	if ( loaded && TransRecordData.smCharInfo.ClassClan ) return CHARACTER_DELETE_CLAN_MEMBER;

	//파일불러오기
//	wsprintf( szFile , "userInfo\\%s.dat" , szID );
	GetUserInfoFile( szID , szFile );

	fp = fopen( szFile , "rb" );
	if ( !fp ) return CHARACTER_DELETE_FAILED;

	fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
	fclose(fp);

	for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
		if ( sPlayUserData.szCharName[cnt][0] &&
			lstrcmpi( sPlayUserData.szCharName[cnt] , szName )==0 ) {
			
			sPlayUserData.szCharName[cnt][0] = 0;

			fp = fopen( szFile , "wb" );
			if ( fp ) {
				fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
				fclose(fp);
				if ( TransRecordData.smCharInfo.Level>=10 ) {
					//레벨 10이상의 캐릭터는 백업 받음
					GetDeleteDataFile( szName , szDelBackupFile );
					if ( TransRecordData.smCharInfo.Level>=20 )
						CopyFile( szDelFile , szDelBackupFile , TRUE );
					else
						CopyFile( szDelFile , szDelBackupFile , FALSE );
				}

				DeleteFile( szDelFile );
				return CHARACTER_DELETED;
			}
			return CHARACTER_DELETE_FAILED;
		}
	}

	return CHARACTER_DELETE_FAILED;
}

#include	"assets/models/checkname.h"		//지병훈 제작

//캐릭터가 존재 하는지 파일을 검사하여 확인
int rsRECORD_DBASE::IsData( char *szName )
{
	char	szFile[256];
	WIN32_FIND_DATA		ffd;
	HANDLE				hFind;

	//파일불러오기
	//wsprintf( szFile , "userdata\\%s.dat" , szName );

	//CreateDirectory( szRecordUserDataDir , NULL );			//디렉토리 생성
	//CreateDirectory( szRecordUserBackupDataDir , NULL );			//디렉토리 생성

	if ( lstrlen(szName)>=CHAR_NAME_MAXLEN  ) return TRUE;

	if(!c_CheckName(".\\CharacterNameList",szName)) return TRUE;    // <--- 요거 추가 함 됨니다.(지병훈)

	GetUserDataFile( szName , szFile );

 	hFind = FindFirstFile( szFile , &ffd );
	FindClose( hFind );
	if ( hFind!=INVALID_HANDLE_VALUE ) {
		return TRUE;
	}

	return FALSE;
}





//버려진 아이템 데이타 저장 
int rsRECORD_DBASE::SaveThrowData( char *szName , sTHROW_ITEM_INFO *lpThrowItemList , int Count , int SaveMoney )
{
	char szFile[256];

	if ( !szName[0] ) return FALSE;

	//wsprintf( szFile , "userdata\\%s.dat" , szName );
	GetUserDataFile( szName , szFile );

	if(!Priston::LegacyRecordData::Load(szFile, TransRecordData))
		return FALSE;

	memcpy( &TransRecordData.ThrowItemInfo , lpThrowItemList , sizeof(sTHROW_ITEM_INFO)*Count );
	TransRecordData.ThrowItemCount = Count;

	//버려진 돈기록 ( 원래 저장된값보다 작은경우만 저장 - 복사방지 )
	if ( SaveMoney>=0 && TransRecordData.smCharInfo.Money>SaveMoney ) 
		TransRecordData.GameSaveInfo.LastMoeny = SaveMoney+1;			//돈 기록


	return Priston::LegacyRecordData::Save(
		szFile, TransRecordData, srRECORD_DEFAULT_SIZE) ? TRUE : FALSE;
}



/*
	//창고 데이타 저장
	int SaveWareHouseData( TRANS_WAREHOUSE *lpTransWareHouse );
	//창고 데이타 로딩
	int LoadWareHouseData( smWINSOCK *lpsmSock );
*/

//창고 데이타 저장
int rsSaveWareHouseData( char *szID , TRANS_WAREHOUSE *lpTransWareHouse )
{
	char szFileName[128];
	FILE	*fp;

	GetWareHouseFile( szID , szFileName );

	//CreateDirectory( szRecordWareHouseDir , NULL );			//디렉토리 생성

	fp = fopen( szFileName , "wb" );
	if ( !fp ) return FALSE;
	fwrite( lpTransWareHouse , lpTransWareHouse->size , 1 , fp );
	fclose(fp);

	return TRUE;
}

//창고 데이타 송출
//int rsLoadWareHouseData( char *szID , smWINSOCK *lpsmSock )
int rsLoadWareHouseData( rsPLAYINFO *lpPlayInfo )
{
	char szFileName[128];
	TRANS_WAREHOUSE TransWareHouse;
	sWAREHOUSE	WareHouseCheck;
	FILE	*fp;
	smTRANS_COMMAND_EX	smTransCommand;
	int	CopiedItemFlag;

	//int cnt;

	WIN32_FIND_DATA		ffd;
	HANDLE				hFind;
	int	Money;
	int cnt,cnt2;


	GetWareHouseFile( lpPlayInfo->szID , szFileName );

 	hFind = FindFirstFile( szFileName , &ffd );
	FindClose( hFind );
	if ( hFind!=INVALID_HANDLE_VALUE ) {
		fp = fopen( szFileName , "rb" );
		if ( fp ) {
			fread( &TransWareHouse , sizeof(TRANS_WAREHOUSE), 1 , fp );
			fclose(fp);
		}
	}
	else {
		TransWareHouse.code = smTRANSCODE_WAREHOUSE;
		TransWareHouse.size = sizeof(TRANS_WAREHOUSE)-sizeof(sWAREHOUSE);
		TransWareHouse.DataSize = 0;
		TransWareHouse.dwChkSum = 0;
		TransWareHouse.wVersion[0] = Version_WareHouse;
		TransWareHouse.wVersion[1] = 0;
		TransWareHouse.WareHouseMoney = 0;
		TransWareHouse.UserMoney = 0;
		TransWareHouse.dwTemp[0] = 0;
		TransWareHouse.dwTemp[1] = 0;
		TransWareHouse.dwTemp[2] = 0;
		TransWareHouse.dwTemp[3] = 0;
		TransWareHouse.dwTemp[4] = 0;

	}
/*
	//창고 아이템 인증 변환 ( 구버전 창고 )
	if ( TransWareHouse.wVersion[0]<Version_WareHouse ) {
		sWAREHOUSE	sWareHouse;
		//창고 가져오기
		if ( LoadWareHouse( &TransWareHouse , &sWareHouse , 1 )==FALSE )
			return FALSE;

		//아이템 서버 재인증
		for( cnt=0;cnt<100;cnt++) {
			if ( sWareHouse.WareHouseItem[cnt].Flag ) {
				rsReformItem_Server( &sWareHouse.WareHouseItem[cnt].sItemInfo );
			}
		}

		//창고 구조체에 저장
		if ( SaveWareHouse( &sWareHouse , &TransWareHouse )==FALSE ) 
			return FALSE;

		//다시 저장
		fp = fopen( szFileName , "wb" );
		if ( fp ) {
			fwrite( &TransWareHouse , TransWareHouse.size , 1 , fp );
			fclose(fp);
		}
	}
*/
	if ( TransWareHouse.size>=smSOCKBUFF_SIZE ) TransWareHouse.size = smSOCKBUFF_SIZE;

	Money = TransWareHouse.WareHouseMoney;			//기존에 저장된 돈

	TransWareHouse.WareHouseMoney = 0;
	TransWareHouse.UserMoney = 0;
	CopiedItemFlag = 0;


	Server_DebugCount = 500;


	if ( !lpPlayInfo->OpenWarehouseInfoFlag ) {

		Server_DebugCount = 510;

		lpPlayInfo->OpenWarehouseInfoFlag = TRUE;
		ZeroMemory( lpPlayInfo->WareHouseItemInfo , sizeof(sTHROW_ITEM_INFO)*100 );

		if ( TransWareHouse.DataSize ) {
			//창고 압축 풀어서 아이템 검사하여 설정
			DecodeCompress( (BYTE *)TransWareHouse.Data , (BYTE *)&WareHouseCheck , sizeof(sWAREHOUSE) );

			//오류난 창고 확인
			DWORD	dwChkSum = 0;
			char	*szComp = (char *)&WareHouseCheck;

			for( cnt=0;cnt<sizeof(sWAREHOUSE);cnt++ ) {
				dwChkSum += szComp[cnt]*(cnt+1);
			}
			if ( dwChkSum!=TransWareHouse.dwChkSum ) {
				lpPlayInfo->OpenWarehouseInfoFlag = FALSE;
				lpPlayInfo->dwDataError |= rsDATA_ERROR_WAREHOUSE;
				return 0;
			}


			for( cnt=0;cnt<100;cnt++ ) {
				if ( WareHouseCheck.WareHouseItem[cnt].Flag ) {

					for(cnt2=0;cnt2<INVEN_ITEM_INFO_MAX;cnt2++) {
						//복사아이템 검사
						if ( lpPlayInfo->InvenItemInfo[cnt2].dwCode &&
							lpPlayInfo->InvenItemInfo[cnt2].dwCode==WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE &&
							lpPlayInfo->InvenItemInfo[cnt2].dwKey==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head &&
							lpPlayInfo->InvenItemInfo[cnt2].dwSum==WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum ) {

								//로그에 기록
								smTransCommand.WParam = 8070;
								smTransCommand.WxParam = 2;
								smTransCommand.LxParam = 0;
								smTransCommand.LParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE;
								smTransCommand.SParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head;
								smTransCommand.EParam = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum;
								RecordHackLogFile( lpPlayInfo , &smTransCommand );
								CopiedItemFlag++;
								break;

							}
					}

					if ( cnt2>=INVEN_ITEM_INFO_MAX ) {
						lpPlayInfo->WareHouseItemInfo[cnt].dwCode = WareHouseCheck.WareHouseItem[cnt].sItemInfo.CODE;
						lpPlayInfo->WareHouseItemInfo[cnt].dwKey = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.Head;
						lpPlayInfo->WareHouseItemInfo[cnt].dwSum = WareHouseCheck.WareHouseItem[cnt].sItemInfo.ItemHeader.dwChkSum;
					}
				}
			}

			if ( WareHouseCheck.Money ) 
				lpPlayInfo->AddServerMoney( WareHouseCheck.Money-2023 , WHERE_OPEN_WAREHOUES );
				//lpPlayInfo->ServerMoney += WareHouseCheck.Money-2023;
		}
		Server_DebugCount = 520;
	}

	if ( !CopiedItemFlag ) {
		if ( lpPlayInfo->lpsmSock )
			lpPlayInfo->lpsmSock->Send2( (char *)&TransWareHouse , TransWareHouse.size , TRUE );
	}
	else {
		//복사아이템 가지고 있는사람 자동으로 팅기게 한다
		smTransCommand.code = smTRANSCODE_CLOSECLIENT;
		smTransCommand.size = sizeof(smTRANS_COMMAND);
		smTransCommand.WParam = 0;
		smTransCommand.LParam = 0;
		smTransCommand.SParam = 0;
		smTransCommand.EParam = 0;

		if ( lpPlayInfo->lpsmSock )
			lpPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
/*
		/////////////////// 디버그 정보 기록 /////////////////////////////////////////////////
		//////////////////////////////////////////////////////////////////////////////////////
		fp = fopen( "(debug)warhouse-info.dat" , "wb" );
		if ( fp ) {
			fwrite( lpPlayInfo->WareHouseItemInfo , sizeof(sTHROW_ITEM_INFO)*100 , 1, fp );
			fclose(fp);
		}
		fp = fopen( "(debug)inven-info.dat" , "wb" );
		if ( fp ) {
			fwrite( lpPlayInfo->InvenItemInfo , sizeof(sTHROW_ITEM_INFO)*300 , 1, fp );
			fclose(fp);
		}
		fp = fopen( "(debug)Warehouse-data.dat" , "wb" );
		if ( fp ) {
			fwrite( &TransWareHouse , TransWareHouse.size , 1, fp );
			fclose(fp);
		}
		fp = fopen( "(debug)item-Info.dat" , "wb" );
		if ( fp ) {
			fwrite( lpPlayInfo->lpRecordDataBuff , sizeof(TRANS_RECORD_DATA) , 1, fp );
			fclose(fp);
		}
*/
		//////////////////////////////////////////////////////////////////////////////////////
	}

	Server_DebugCount = 0;

	return Money;
}

//창고 열기 (관리용)
int rsLoadWareHouseData_Admin( rsPLAYINFO *lpPlayInfo , char *szID , int Day )
{
	char szFileName[128];
	TRANS_WAREHOUSE TransWareHouse;
	FILE	*fp;

	WIN32_FIND_DATA		ffd;
	HANDLE				hFind;


	if ( Day==0 )
		GetWareHouseFile( szID , szFileName );
	else
		GetWareHouseFile_Backup( szID , szFileName , Day );

 	hFind = FindFirstFile( szFileName , &ffd );
	FindClose( hFind );
	if ( hFind!=INVALID_HANDLE_VALUE ) {
		fp = fopen( szFileName , "rb" );
		if ( fp ) {
			fread( &TransWareHouse , sizeof(TRANS_WAREHOUSE), 1 , fp );
			fclose(fp);
		}
	}
	else {
		return FALSE;
	}

	if ( TransWareHouse.size>=smSOCKBUFF_SIZE ) TransWareHouse.size = smSOCKBUFF_SIZE;

	lpPlayInfo->OpenWarehouseInfoFlag = 0;

	if ( lpPlayInfo->lpsmSock )
		lpPlayInfo->lpsmSock->Send2( (char *)&TransWareHouse , TransWareHouse.size , TRUE );

	return TRUE;
}


//해당 ID에 해당 캐릭터이 존재하는지 확인
int rsCheckAccountChar( char *szID , char *szName )
{
	char	szFileInfo[128];
	sPLAY_USER_DATA		sPlayUserData;
	FILE	*fp;
	int		cnt;

	GetUserInfoFile( szID , szFileInfo );

	ZeroMemory( &sPlayUserData , sizeof( sPLAY_USER_DATA ) );

	fp = fopen( szFileInfo , "rb" );
	if ( !fp ) return FALSE;
	fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
	fclose(fp);

	if ( lstrcmpi( sPlayUserData.szID , szID )!=0 ) return FALSE;

	for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
		if ( sPlayUserData.szCharName[cnt][0] ) {
			if ( lstrcmpi( sPlayUserData.szCharName[cnt] , szName )==0 ) {
				return TRUE;
			}
		}
	}

	return FALSE;
}

//포스오브 사용 설정
int rsLoadServerForce( rsPLAYINFO *lpPlayInfo , sGAME_SAVE_INFO *lpGameSaveInfo )
{
	int cnt;
	int cnt2; // 박재원 - 부스터 아이템(생명력, 기력, 근력)

	if ( lpGameSaveInfo->wForceOrbUsing[0] && lpGameSaveInfo->wForceOrbUsing[1] ) {
		// 박재원 - 빌링 매직 포스 추가
		cnt = lpGameSaveInfo->wForceOrbUsing[0]>>8;
		if(lpGameSaveInfo->wForceOrbUsing[0]>=sin26)
		{
			cnt -= 16;
		}
		cnt --;
		if(cnt>=0 && cnt<12 )  // 박재원 : 빌링 포스 추가로 포스 갯수 12로 연장 // 일반 포스
		{
			if (lpGameSaveInfo->wForceOrbUsing[1]<=ForceOrbUseTime[cnt]) {
				lpPlayInfo->dwForceOrb_SaveCode = sinFO1+lpGameSaveInfo->wForceOrbUsing[0];
				lpPlayInfo->dwForceOrb_SaveTime = dwPlayServTime+lpGameSaveInfo->wForceOrbUsing[1]*1000;
				lpPlayInfo->dwForceOrb_SaveDamage = ForceOrbDamage[cnt];
			}
		}
		else if( cnt>=20 && cnt < 32) // 매직 포스
		{
			if (lpGameSaveInfo->wForceOrbUsing[1]<=MagicForceOrbUseTime[cnt-20]) {
				lpPlayInfo->dwForceOrb_SaveCode = sinFO1+lpGameSaveInfo->wForceOrbUsing[0];
				lpPlayInfo->dwForceOrb_SaveTime = dwPlayServTime+lpGameSaveInfo->wForceOrbUsing[1]*1000;
				lpPlayInfo->dwForceOrb_SaveDamage = MagicForceOrbDamage[cnt-20];
			}
		}
		else if( cnt>=34 && cnt < 37) // 빌링 매직 포스
		{
			if (lpGameSaveInfo->wForceOrbUsing[1]<=BillingMagicForceOrbUseTime[cnt-34]) {
				lpPlayInfo->dwForceOrb_SaveCode = sinFO1+lpGameSaveInfo->wForceOrbUsing[0];
				lpPlayInfo->dwForceOrb_SaveTime = dwPlayServTime+lpGameSaveInfo->wForceOrbUsing[1]*1000;
				lpPlayInfo->dwForceOrb_SaveDamage = BillingMagicForceOrbDamage[cnt-34];
			}
		}	
	}

	// 박재원 - 부스터 아이템(생명력) 사용 설정
	if ( lpGameSaveInfo->wLifeBoosterUsing[0] && lpGameSaveInfo->wLifeBoosterUsing[1] ) 
	{
		cnt2 = lpGameSaveInfo->wLifeBoosterUsing[0]>>8; // sin21 -> 21 / sin22 -> 22 / sin23 -> 23
		cnt2 -= 21;
		if (lpGameSaveInfo->wLifeBoosterUsing[1]<=BoosterItem_UseTime[cnt2]/60) 
		{ 
			lpPlayInfo->dwLifeBooster_SaveCode = sinBC1+lpGameSaveInfo->wLifeBoosterUsing[0]; // 데미지 부스터 코드
			lpPlayInfo->dwLifeBooster_SaveTime = dwPlayServTime+lpGameSaveInfo->wLifeBoosterUsing[1]*60*1000; // 데미지 부스터 사용후 남은 시간 복구
			lpPlayInfo->dwLifeBooster_SaveData = BoosterItem_DataPercent[0]; // 부스터 아이템 가중퍼센트
		}
	}
	// 박재원 - 부스터 아이템(기력) 사용 설정
	if ( lpGameSaveInfo->wManaBoosterUsing[0] && lpGameSaveInfo->wManaBoosterUsing[1] ) 
	{
		cnt2 = lpGameSaveInfo->wManaBoosterUsing[0]>>8; // sin24 -> 24 / sin25 -> 25 / sin26 -> 26
		if(lpGameSaveInfo->wManaBoosterUsing[0]>=sin26) // sin26부터는  -16을 빼줘야 옳바른 정수가 나온다.
		{
			cnt2 -= 16;
		}
		cnt2 -= 24;
		if (lpGameSaveInfo->wManaBoosterUsing[1]<=BoosterItem_UseTime[cnt2]/60) 
		{ 
			lpPlayInfo->dwManaBooster_SaveCode = sinBC1+lpGameSaveInfo->wManaBoosterUsing[0]; // 데미지 부스터 코드
			lpPlayInfo->dwManaBooster_SaveTime = dwPlayServTime+lpGameSaveInfo->wManaBoosterUsing[1]*60*1000; // 데미지 부스터 사용후 남은 시간 복구
			lpPlayInfo->dwManaBooster_SaveData = BoosterItem_DataPercent[1]; // 부스터 아이템 가중퍼센트
		}
	}
	// 박재원 - 부스터 아이템(근력) 사용 설정
	if ( lpGameSaveInfo->wStaminaBoosterUsing[0] && lpGameSaveInfo->wStaminaBoosterUsing[1] ) 
	{
		cnt2 = lpGameSaveInfo->wStaminaBoosterUsing[0]>>8; // sin27 -> 27 / sin28 -> 28 / sin29 -> 29
		if(lpGameSaveInfo->wStaminaBoosterUsing[0]>=sin26) // sin26부터는  -16을 빼줘야 옳바른 정수가 나온다.
		{
			cnt2 -= 16;
		}
		cnt2 -= 27;
		if (lpGameSaveInfo->wStaminaBoosterUsing[1]<=BoosterItem_UseTime[cnt2]/60) 
		{ 
			lpPlayInfo->dwStaminaBooster_SaveCode = sinBC1+lpGameSaveInfo->wStaminaBoosterUsing[0]; // 데미지 부스터 코드
			lpPlayInfo->dwStaminaBooster_SaveTime = dwPlayServTime+lpGameSaveInfo->wStaminaBoosterUsing[1]*60*1000; // 데미지 부스터 사용후 남은 시간 복구
			lpPlayInfo->dwStaminaBooster_SaveData = BoosterItem_DataPercent[2]; // 부스터 아이템 가중퍼센트
		}
	}

	// 장별 - 스킬 딜레이
	if ( lpGameSaveInfo->wSkillDelayUsing[0] && lpGameSaveInfo->wSkillDelayUsing[1] ) 
	{
		cnt2 = lpGameSaveInfo->wSkillDelayUsing[0]>>8; // sin27 -> 27 / sin28 -> 28 / sin29 -> 29
		if(lpGameSaveInfo->wSkillDelayUsing[0]>=sin26) // sin26부터는  -16을 빼줘야 옳바른 정수가 나온다.
		{
			cnt2 -= 16;
		}
		cnt2 -= 27;
		if (lpGameSaveInfo->wSkillDelayUsing[1]<=nSkillDelay_UseTime[cnt2-3]/60) 
		{ 
			lpPlayInfo->dwSkillDelay_SaveCode = sinBC1+lpGameSaveInfo->wSkillDelayUsing[0]; 
			lpPlayInfo->dwSkillDelay_SaveTime = dwPlayServTime+lpGameSaveInfo->wSkillDelayUsing[1]*60*1000; 
		//	lpPlayInfo->dwSkillDelay_SaveData = BoosterItem_DataPercent[2]; 
		}
	}
	
	//빌링용 아이템 유효기간 설정
	if ( lpGameSaveInfo->dwTime_PrimeItem_X2>(DWORD)tServerTime )
		lpPlayInfo->dwTime_PrimeItem_X2 = lpGameSaveInfo->dwTime_PrimeItem_X2;
	else
		lpPlayInfo->dwTime_PrimeItem_X2 = 0;

	if ( lpGameSaveInfo->dwTime_PrimeItem_ExpUp>(DWORD)tServerTime )
		lpPlayInfo->dwTime_PrimeItem_ExpUp = lpGameSaveInfo->dwTime_PrimeItem_ExpUp;
	else
		lpPlayInfo->dwTime_PrimeItem_ExpUp = 0;

	if ( lpPlayInfo->dwTime_PrimeItem_X2 || lpGameSaveInfo->dwTime_PrimeItem_ExpUp ) {
		lpPlayInfo->dwPrimeItem_PackageCode = lpGameSaveInfo->dwPrimeItem_PackageCode;		//패키지 저장 복구
	}

	if ( lpGameSaveInfo->dwTime_PrimeItem_VampCuspid>(DWORD)tServerTime )
		lpPlayInfo->dwTime_PrimeItem_VampCuspid = lpGameSaveInfo->dwTime_PrimeItem_VampCuspid;
	else
		lpPlayInfo->dwTime_PrimeItem_VampCuspid = 0;

	// 장별 - 뱀피릭 커스핏 EX
	if ( lpGameSaveInfo->dwTime_PrimeItem_VampCuspid_EX>(DWORD)tServerTime )
		lpPlayInfo->dwTime_PrimeItem_VampCuspid_EX = lpGameSaveInfo->dwTime_PrimeItem_VampCuspid_EX;
	else
		lpPlayInfo->dwTime_PrimeItem_VampCuspid_EX = 0;

	if ( lpGameSaveInfo->dwTime_PrimeItem_ManaRecharg>(DWORD)tServerTime )
		lpPlayInfo->dwTime_PrimeItem_ManaRecharg = lpGameSaveInfo->dwTime_PrimeItem_ManaRecharg;
	else
		lpPlayInfo->dwTime_PrimeItem_ManaRecharg = 0;

	if( lpGameSaveInfo->dwTime_PrimeItem_ManaReduce > (DWORD)tServerTime )		// pluto 마나 리듀스 포션
	{
		lpPlayInfo->dwTime_PrimeItem_ManaReduce = lpGameSaveInfo->dwTime_PrimeItem_ManaReduce;
	}
	else
	{
		lpPlayInfo->dwTime_PrimeItem_ManaReduce = 0;
	}

	if( lpGameSaveInfo->dwTime_PrimeItem_MightofAwell > (DWORD)tServerTime )		// pluto 마이트 오브 아웰
	{
		lpPlayInfo->dwTime_PrimeItem_MightofAwell = lpGameSaveInfo->dwTime_PrimeItem_MightofAwell;
	}
	else
	{
		lpPlayInfo->dwTime_PrimeItem_MightofAwell = 0;
	}

	if( lpGameSaveInfo->dwTime_PrimeItem_MightofAwell2 > (DWORD)tServerTime )		// pluto 마이트 오브 아웰2
	{
		lpPlayInfo->dwTime_PrimeItem_MightofAwell2 = lpGameSaveInfo->dwTime_PrimeItem_MightofAwell2;
	}
	else
	{
		lpPlayInfo->dwTime_PrimeItem_MightofAwell2 = 0;
	}

	if( lpGameSaveInfo->dwTime_PrimeItem_PhenixPet > (DWORD)tServerTime )		// pluto 펫(해외) 수정
	{
		lpPlayInfo->dwTime_PrimeItem_PhenixPet = lpGameSaveInfo->dwTime_PrimeItem_PhenixPet;
	}
	else
	{
		lpPlayInfo->dwTime_PrimeItem_PhenixPet = 0;
		cPCBANGPet.ClosePet();
	}

	// 박재원 - 빌링 도우미 펫 추가
	if( lpGameSaveInfo->dwTime_PrimeItem_HelpPet > (DWORD)tServerTime )		
	{
		lpPlayInfo->dwTime_PrimeItem_HelpPet = lpGameSaveInfo->dwTime_PrimeItem_HelpPet;

	}
	else
	{
		lpPlayInfo->smCharInfo.GravityScroolCheck[1] = 0;
		lpPlayInfo->dwTime_PrimeItem_HelpPet = 0;
		cHelpPet.ClosePet(); // 박재원 - 도우미 펫 재사용 오류 수정
	}

	// 박재원 - 근력 리듀스 포션
	if( lpGameSaveInfo->dwTime_PrimeItem_StaminaReduce > (DWORD)tServerTime )		
	{
		lpPlayInfo->dwTime_PrimeItem_StaminaReduce = lpGameSaveInfo->dwTime_PrimeItem_StaminaReduce;
	}
	else
	{
		lpPlayInfo->dwTime_PrimeItem_StaminaReduce = 0;
	}

	return TRUE;

}

//포스오브 사용 저장
int rsSaveServerForce( rsPLAYINFO *lpPlayInfo , sGAME_SAVE_INFO *lpGameSaveInfo )
{
	int sec;
	int LifeBooster_sec; // 박재원 - 부스터 아이템(생명력)
	int ManaBooster_sec; // 박재원 - 부스터 아이템(기력)
	int StaminaBooster_sec; // 박재원 - 부스터 아이템(근력)
	int nSkillDelay_sec; // 장별 - 스킬 딜레이

	sec = (lpPlayInfo->dwForceOrb_SaveTime-dwPlayServTime)/1000;

	LifeBooster_sec = (lpPlayInfo->dwLifeBooster_SaveTime - dwPlayServTime)/1000/60; // 박재원 - 부스터 아이템(생명력)사용 후 남은 시간 저장 
	ManaBooster_sec = (lpPlayInfo->dwManaBooster_SaveTime - dwPlayServTime)/1000/60; // 박재원 - 부스터 아이템(기력)사용 후 남은 시간 저장 
	StaminaBooster_sec = (lpPlayInfo->dwStaminaBooster_SaveTime - dwPlayServTime)/1000/60; // 박재원 - 부스터 아이템(근력)사용 후 남은 시간 저장 
	nSkillDelay_sec = (lpPlayInfo->dwSkillDelay_SaveTime - dwPlayServTime)/1000/60; // 장별 - 스킬 딜레이

	//포스 저장
	if ( lpPlayInfo->dwForceOrb_SaveTime && lpPlayInfo->dwForceOrb_SaveTime>dwPlayServTime ) {
		lpGameSaveInfo->wForceOrbUsing[0] = (WORD)(lpPlayInfo->dwForceOrb_SaveCode&sinITEM_MASK3);
		lpGameSaveInfo->wForceOrbUsing[1] = (WORD)sec;
	}
	else {
		lpGameSaveInfo->wForceOrbUsing[0] = 0;
		lpGameSaveInfo->wForceOrbUsing[1] = 0;
	}

	// 박재원 - 부스터 아이템(생명력) 사용 후 남은 시간 저장
	if ( lpPlayInfo->dwLifeBooster_SaveTime && lpPlayInfo->dwLifeBooster_SaveTime>dwPlayServTime ) 
	{
		lpGameSaveInfo->wLifeBoosterUsing[0] = (WORD)(lpPlayInfo->dwLifeBooster_SaveCode&sinITEM_MASK3);
		lpGameSaveInfo->wLifeBoosterUsing[1] = (WORD)LifeBooster_sec;
	}
	else {
		lpGameSaveInfo->wLifeBoosterUsing[0] = 0;
		lpGameSaveInfo->wLifeBoosterUsing[1] = 0;
	}
	// 박재원 - 부스터 아이템(기력) 사용 후 남은 시간 저장
	if ( lpPlayInfo->dwManaBooster_SaveTime && lpPlayInfo->dwManaBooster_SaveTime>dwPlayServTime ) 
	{
		lpGameSaveInfo->wManaBoosterUsing[0] = (WORD)(lpPlayInfo->dwManaBooster_SaveCode&sinITEM_MASK3);
		lpGameSaveInfo->wManaBoosterUsing[1] = (WORD)ManaBooster_sec;
	}
	else {
		lpGameSaveInfo->wManaBoosterUsing[0] = 0;
		lpGameSaveInfo->wManaBoosterUsing[1] = 0;
	}
	// 박재원 - 부스터 아이템(근력) 사용 후 남은 시간 저장
	if ( lpPlayInfo->dwStaminaBooster_SaveTime && lpPlayInfo->dwStaminaBooster_SaveTime>dwPlayServTime ) 
	{
		lpGameSaveInfo->wStaminaBoosterUsing[0] = (WORD)(lpPlayInfo->dwStaminaBooster_SaveCode&sinITEM_MASK3);
		lpGameSaveInfo->wStaminaBoosterUsing[1] = (WORD)StaminaBooster_sec;
	}
	else {
		lpGameSaveInfo->wStaminaBoosterUsing[0] = 0;
		lpGameSaveInfo->wStaminaBoosterUsing[1] = 0;
	}

	// 장별 - 스킬 딜레이
	if ( lpPlayInfo->dwSkillDelay_SaveTime && lpPlayInfo->dwSkillDelay_SaveTime>dwPlayServTime ) 
	{
		lpGameSaveInfo->wSkillDelayUsing[0] = (WORD)(lpPlayInfo->dwSkillDelay_SaveCode&sinITEM_MASK3);
		lpGameSaveInfo->wSkillDelayUsing[1] = (WORD)nSkillDelay_sec;
	}
	else {
		lpGameSaveInfo->wSkillDelayUsing[0] = 0;
		lpGameSaveInfo->wSkillDelayUsing[1] = 0;
	}

	//빌링용 아이템 유효기간 설정
	if ( lpPlayInfo->dwTime_PrimeItem_X2>(DWORD)tServerTime )
		lpGameSaveInfo->dwTime_PrimeItem_X2 = lpPlayInfo->dwTime_PrimeItem_X2;
	else
		lpGameSaveInfo->dwTime_PrimeItem_X2 = 0;

	if ( lpPlayInfo->dwTime_PrimeItem_ExpUp>(DWORD)tServerTime )
		lpGameSaveInfo->dwTime_PrimeItem_ExpUp = lpPlayInfo->dwTime_PrimeItem_ExpUp;
	else
		lpGameSaveInfo->dwTime_PrimeItem_ExpUp = 0;

	if ( lpPlayInfo->dwTime_PrimeItem_X2 || lpGameSaveInfo->dwTime_PrimeItem_ExpUp ) {
		lpGameSaveInfo->dwPrimeItem_PackageCode = lpPlayInfo->dwPrimeItem_PackageCode;		//패키지 저장
	}

	if ( lpPlayInfo->dwTime_PrimeItem_VampCuspid>(DWORD)tServerTime )
		lpGameSaveInfo->dwTime_PrimeItem_VampCuspid = lpPlayInfo->dwTime_PrimeItem_VampCuspid;
	else
		lpGameSaveInfo->dwTime_PrimeItem_VampCuspid = 0;

	// 장별 - 뱀피릭 커스핏 EX
	if ( lpPlayInfo->dwTime_PrimeItem_VampCuspid_EX>(DWORD)tServerTime )
		lpGameSaveInfo->dwTime_PrimeItem_VampCuspid_EX = lpPlayInfo->dwTime_PrimeItem_VampCuspid_EX;
	else
		lpGameSaveInfo->dwTime_PrimeItem_VampCuspid_EX = 0;

	if ( lpPlayInfo->dwTime_PrimeItem_ManaRecharg>(DWORD)tServerTime )
		lpGameSaveInfo->dwTime_PrimeItem_ManaRecharg = lpPlayInfo->dwTime_PrimeItem_ManaRecharg;
	else
		lpGameSaveInfo->dwTime_PrimeItem_ManaRecharg = 0;

	if( lpPlayInfo->dwTime_PrimeItem_ManaReduce > (DWORD)tServerTime )		// pluto 마나 리듀스 포션
	{
		lpGameSaveInfo->dwTime_PrimeItem_ManaReduce = lpPlayInfo->dwTime_PrimeItem_ManaReduce;
	}
	else
	{
		lpGameSaveInfo->dwTime_PrimeItem_ManaReduce = 0;
	}

	if( lpPlayInfo->dwTime_PrimeItem_MightofAwell > (DWORD)tServerTime )		// pluto 마이트 오브 아웰
	{
		lpGameSaveInfo->dwTime_PrimeItem_MightofAwell = lpPlayInfo->dwTime_PrimeItem_MightofAwell;
	}
	else
	{
		lpGameSaveInfo->dwTime_PrimeItem_MightofAwell = 0;
	}

	if( lpPlayInfo->dwTime_PrimeItem_MightofAwell2 > (DWORD)tServerTime )		// pluto 마이트 오브 아웰2
	{
		lpGameSaveInfo->dwTime_PrimeItem_MightofAwell2 = lpPlayInfo->dwTime_PrimeItem_MightofAwell2;
	}
	else
	{
		lpGameSaveInfo->dwTime_PrimeItem_MightofAwell2 = 0;
	}

	if( lpPlayInfo->dwTime_PrimeItem_PhenixPet > (DWORD)tServerTime )		// pluto 펫(해외)
	{
		lpGameSaveInfo->dwTime_PrimeItem_PhenixPet = lpPlayInfo->dwTime_PrimeItem_PhenixPet;
	}
	else
	{
		lpGameSaveInfo->dwTime_PrimeItem_PhenixPet = 0;
		cPCBANGPet.ClosePet();
	}

	// 박재원 - 빌링 도우미 펫 추가 사용 시간, 펫 종류 저장
	if( lpPlayInfo->dwTime_PrimeItem_HelpPet > (DWORD)tServerTime )
	{
		lpGameSaveInfo->dwTime_PrimeItem_HelpPet = lpPlayInfo->dwTime_PrimeItem_HelpPet;
	}
	else
	{
		lpPlayInfo->smCharInfo.GravityScroolCheck[1] = 0;
		lpGameSaveInfo->dwTime_PrimeItem_HelpPet = 0;
		cHelpPet.ClosePet(); // 박재원 - 도우미 펫 재사용 오류 수정
	}

	// 박재원 - 근력 리듀스 포션	
	if( lpPlayInfo->dwTime_PrimeItem_StaminaReduce > (DWORD)tServerTime )		
	{
		lpGameSaveInfo->dwTime_PrimeItem_StaminaReduce = lpPlayInfo->dwTime_PrimeItem_StaminaReduce;
	}
	else
	{
		lpGameSaveInfo->dwTime_PrimeItem_StaminaReduce = 0;
	}

	return TRUE;

}
//서버 포션 저장
int rsSaveServerPotion( rsPLAYINFO *lpPlayInfo , sGAME_SAVE_INFO *lpGameSaveInfo )
{
	int cnt1,cnt2;

	if ( rsServerConfig.PotionMonitor && lpPlayInfo->AdminOperMode==0 ) {
		lpGameSaveInfo->sPotionUpdate[0] = rsServerConfig.PotionMonitor;
		lpGameSaveInfo->sPotionUpdate[1] = 0;

		for(cnt1=0;cnt1<3;cnt1++)
			for(cnt2=0;cnt2<4;cnt2++) {
				lpGameSaveInfo->sPotionCount[cnt1][cnt2] = (short)lpPlayInfo->ServerPotion[cnt1][cnt2];
			}

	}
	else {
		lpGameSaveInfo->sPotionUpdate[0] = 0;
		lpGameSaveInfo->sPotionUpdate[1] = 0;
	}

	return TRUE;
}


//물약 보유량 비교
int rsCompareServerPotion( rsPLAYINFO *lpPlayInfo , sGAME_SAVE_INFO *lpGameSaveInfo )
{
	int cnt1,cnt2,pot;
	int OverPotion[3][4];
	int OverPotion2[3] = { 0,0,0 };
	int ErrFlag;
	smTRANS_COMMAND	smTransCommand;

	if ( rsServerConfig.PotionMonitor && 
		lpGameSaveInfo->sPotionUpdate[0] && lpGameSaveInfo->sPotionUpdate[0]==lpGameSaveInfo->sPotionUpdate[1] ) {

		ErrFlag = 0;

		for(cnt1=0;cnt1<3;cnt1++) {
			for(cnt2=0;cnt2<4;cnt2++) {
				if ( ((int)lpGameSaveInfo->sPotionCount[cnt1][cnt2])<lpPlayInfo->ServerPotion[cnt1][cnt2]) {
					pot = lpPlayInfo->ServerPotion[cnt1][cnt2]-lpGameSaveInfo->sPotionCount[cnt1][cnt2];
					OverPotion[cnt1][cnt2] = pot;
					OverPotion2[cnt1]+=pot;
					ErrFlag++;
				}
				else
					OverPotion[cnt1][cnt2] = 0;
			}
		}

		if ( ErrFlag ) {
			//오류 처리
			smTransCommand.WParam = 8800;
			smTransCommand.LParam = OverPotion2[0];
			smTransCommand.SParam = OverPotion2[1];
			smTransCommand.EParam = OverPotion2[2];
			RecordHackLogFile( lpPlayInfo , &smTransCommand );

			//물약갯수 다시 보정 ( 복사방지 )
			for(cnt1=0;cnt1<3;cnt1++) {
				for(cnt2=0;cnt2<4;cnt2++) {
					lpPlayInfo->ServerPotion[cnt1][cnt2] = lpGameSaveInfo->sPotionCount[cnt1][cnt2];
					if ( lpPlayInfo->ServerPotion[cnt1][cnt2]<0 ) lpPlayInfo->ServerPotion[cnt1][cnt2] = 0;
				}
			}
		}
	}

	return TRUE;
}


//다른 서버에서 파일을 불러와 저장
int ImportTTServerUser( char *szID , char *szServerID )
{
	char szRealID[32];
	char szTTServerPath[128];
	sPLAY_USER_DATA		sPlayUserData;
	char szFile[256];
	char szFile2[256];
	TRANS_RECORD_DATA	TransRecordData;
	char szName[64];
	int	size;
	int cnt;
	FILE	*fp;

	GetTT_ServerPath( szServerID , szTTServerPath );
	GetRealID( szID , szRealID );


	GetUserInfoFile2( szID , szFile , szServerID );

	ZeroMemory( &sPlayUserData , sizeof( sPLAY_USER_DATA ) );
	fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;
	fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp );
	fclose(fp);

	for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
		if ( sPlayUserData.szCharName[cnt][0] ) {
			//캐릭터 파일에서 데이타 입수 

			GetUserDataFile2( sPlayUserData.szCharName[cnt] , szFile2 , szServerID );

			std::snprintf( szName , Priston::Text::Capacity(szName), "%s@%s" , sPlayUserData.szCharName[cnt] , szServerID );
			Priston::Text::Copy( sPlayUserData.szCharName[cnt] , szName );

			ZeroMemory( &TransRecordData , sizeof(TRANS_RECORD_DATA) );
			Priston::LegacyRecordData::Load(szFile2, TransRecordData);
			if ( TransRecordData.size>0 ) {
				GetUserDataFile( sPlayUserData.szCharName[cnt] , szFile2 );
				Priston::Text::Copy( TransRecordData.smCharInfo.szName , szName );
				Priston::Text::Copy( TransRecordData.GameSaveInfo.szMasterID , szID );

				size = TransRecordData.size;
				if ( size<16384 ) size = 16384;

				Priston::LegacyRecordData::Save(
					szFile2, TransRecordData, static_cast<std::size_t>(size));
			}
		}
	}

	GetUserInfoFile( szID , szFile );

	Priston::Text::Copy( sPlayUserData.szID , szID );

	fp = fopen( szFile , "wb" );
	if ( fp ) {
		fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1 , fp );
		fclose(fp);
	}

	return TRUE;
}


////////////////////////// 쓰레드를 통한 저장 ////////////////////////


//게임 데이타를 저장시키는 쓰레드
DWORD WINAPI RecDataThreadProc( void *pInfo )
{
	HANDLE	hThread;
	int cnt;
	int size;
	sREC_DATABUFF	*recDataBuff;
	int	recDataBuffCount;

	recDataBuff	= new sREC_DATABUFF[REC_DATABUFF_MAX];


	hThread = GetCurrentThread();
	dwLastRecDataTime = GetCurrentTime();

	while(1) {
		SuspendThread(hThread);

		if ( sRecDataBuffCount==0 ) {
			dwLastRecDataTime = GetCurrentTime();
			continue;
		}

		//저장할 데이타가 있는 메모리 블럭을 복사해 온다
		//크리티칼 섹션 선언
		EnterCriticalSection( &cRecDataSection );
		recDataBuffCount = sRecDataBuffCount;
		memcpy( recDataBuff , sRecDataBuff , sizeof(sREC_DATABUFF)*sRecDataBuffCount );
		sRecDataBuffCount = 0;
		dwLastRecDataTime = GetCurrentTime();
		//크리티칼 섹션 해제
		LeaveCriticalSection( &cRecDataSection );

		//복사된 데이타를 하드디스크에 저장한다
		//크리티칼 섹션 선언
		EnterCriticalSection( &cSaveDataSection );
		for( cnt=0;cnt<recDataBuffCount;cnt++ ) {
			//저장할 길이 보정
			size = recDataBuff[cnt].TransRecData.size;
			if ( size<16000 ) size=16000;

			CopyFile( recDataBuff[cnt].szFileName , recDataBuff[cnt].szBackupFileName , FALSE );		//파일백업
			Priston::LegacyRecordData::Save(
				recDataBuff[cnt].szFileName, recDataBuff[cnt].TransRecData,
				static_cast<std::size_t>(size));
		}
		//크리티칼 섹션 해제
		LeaveCriticalSection( &cSaveDataSection );
	}

	ExitThread( TRUE );
	return TRUE;
}

//서버DB함수 초기화
int rsInitDataBase()
{
	//크리티칼 섹션 초기화
	InitializeCriticalSection( &cRecDataSection );
	//크리티칼 섹션 초기화
	InitializeCriticalSection( &cSaveDataSection );

	if ( !sRecDataBuff ) {
		sRecDataBuff = new sREC_DATABUFF[REC_DATABUFF_MAX];
		if ( !sRecDataBuff ) return FALSE;
	}

	if ( !hRecThread ) {
		hRecThread = CreateThread( NULL , 0, RecDataThreadProc , 0 , 0, &dwRecThreadId );
		if ( !hRecThread ) {
			delete sRecDataBuff;
			sRecDataBuff = 0;
			return FALSE;
		}
	}
	sRecDataBuffCount = 0;

	return TRUE;
}

//서버DB함수 말기화
int rsCloseDataBase()
{
	if ( sRecDataBuff ) {
		delete sRecDataBuff;
		sRecDataBuff = 0;
	}

	return TRUE;
}

//서버DB에 데이타 저장요구
int rsSaveRecData( TRANS_RECORD_DATA *lpTransRecordData , rsPLAYINFO *lpPlayInfo , 
				  char *szFileName , char *szBackupFileName )
{
	if ( sRecDataBuff && hRecThread ) {

		if ( sRecDataBuffCount>=REC_DATABUFF_MAX ) return FALSE;
		if ( sRecDataBuffCount>=REC_DATABUFF_LIMIT ) ResumeThread( hRecThread );

		EnterCriticalSection( &cRecDataSection );				//크리티칼 섹션 선언

		sRecDataBuff[sRecDataBuffCount].lpPlayInfo = lpPlayInfo;
		if ( lpPlayInfo ) {
			sRecDataBuff[sRecDataBuffCount].dwConnectCount  = lpPlayInfo->dwConnectCount;
		}
		else {
			sRecDataBuff[sRecDataBuffCount].dwConnectCount  = 0;
		}

		lpTransRecordData->smCharInfo.szName[sizeof(lpTransRecordData->smCharInfo.szName)-1] = 0;
		Priston::Text::Copy( sRecDataBuff[sRecDataBuffCount].szName , lpTransRecordData->smCharInfo.szName );

		Priston::Text::Copy( sRecDataBuff[sRecDataBuffCount].szFileName , szFileName );
		Priston::Text::Copy( sRecDataBuff[sRecDataBuffCount].szBackupFileName , szBackupFileName );
		memcpy( &sRecDataBuff[sRecDataBuffCount].TransRecData , lpTransRecordData , lpTransRecordData->size );
		sRecDataBuffCount++;

		LeaveCriticalSection( &cRecDataSection );				//크리티칼 섹션 해제
		return TRUE;
	}

	return FALSE;
}

//저장 대기중인 데이타 있는지 확인
int CheckRecWaitData( char *szName )
{


	return FALSE;
}

//시간 확인하여 저장시도
int rsTimeRecData()
{
	DWORD dwTime;

	dwTime = GetCurrentTime();

	if ( hRecThread && (dwTime-dwLastRecDataTime)>5000 ) {			//저장시도한지 5초 지남
		ResumeThread( hRecThread );						//저장 쓰레드 활성화
		return TRUE;
	}

	return FALSE;
}










/////////////////////////////// 우편함 관리 ////////////////////////////////
//아이템 우편 로드
int	rsLoadPostBox( rsPLAYINFO	*lpPlayInfo )
{
	rsPOST_BOX_ITEM		*lpPostBox;
	_POST_BOX_ITEM		*lpPostItem;

	char	szFileName[64];
	FILE	*fp;
	char	*p;
	char	 *pb;
	char	szLine[512];
	char	strBuff[512];
	int		cnt;

	if ( !lpPlayInfo->szID[0] ) return FALSE;
	if ( lpPlayInfo->lpPostBoxItem ) return TRUE;

	GetPostBoxFile( lpPlayInfo->szID , szFileName );

	// The box's earlier saves may still be queued.
	Priston::Persistence::FileWriteQueue::Instance().Flush( szFileName );
	fp = fopen( szFileName , "rb" );
	if ( !fp ) return FALSE;

	lpPlayInfo->lpPostBoxItem = new rsPOST_BOX_ITEM;

	if ( !lpPlayInfo->lpPostBoxItem ) {
		fclose(fp);
		return FALSE;
	}

	ZeroMemory( lpPlayInfo->lpPostBoxItem , sizeof(rsPOST_BOX_ITEM) );

	lpPostBox = lpPlayInfo->lpPostBoxItem;

	while( !feof( fp ) )//  feof: file end까지 읽어라 
	{
		if( fgets( szLine, 500, fp ) == NULL)	break;
		if ( lpPostBox->ItemCounter>=POST_ITEM_MAX ) break;

		szLine[500] = 0;

		lpPostItem = &lpPostBox->PostItem[ lpPostBox->ItemCounter ];

		if ( szLine[0] ) {
			p = szLine;

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//받을 캐릭터 이름
			if ( strBuff[0] ) {
				strBuff[31] = 0;
				Priston::Text::Copy( lpPostItem->szCharName , strBuff );
			}

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//아이템 코드
			if ( strBuff[0] ) {
				strBuff[31] = 0;
				Priston::Text::Copy( lpPostItem->szItemCode , strBuff );

				if ( lstrcmpi( strBuff , "MONEY" )==0 ) {		//돈
					lpPostItem->dwItemCode = sinGG1|sin01;
				}
				if ( lstrcmpi( strBuff , "EXP" )==0 ) {			//경험치
					lpPostItem->dwItemCode = sinGG1|sin02;
				}

				if ( !lpPostItem->dwItemCode ) {
					for(cnt=0;cnt<MAX_ITEM;cnt++) {
						if ( lstrcmpi( sItem[cnt].LastCategory , strBuff )==0 ) {
							lpPostItem->dwItemCode = sItem[cnt].CODE;
							break;
						}
					}
				}
			}

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//특화 코드 ( 직업 코드 )
			if ( strBuff[0] ) {
				strBuff[31] = 0;
				Priston::Text::Copy( lpPostItem->szSpeJob , strBuff );
				lpPostItem->dwJobCode = static_cast<DWORD>( std::clamp( std::strtoll( strBuff , nullptr , 10 ) , 0LL , static_cast<long long>(INT_MAX) ) );
			}

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//설명
			if ( strBuff[0] ) {
				strBuff[127] = 0;
				Priston::Text::Copy( lpPostItem->szDoc , strBuff );
			}

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//인증코드
			if ( strBuff[0] ) {
				strBuff[63] = 0;
				Priston::Text::Copy( lpPostItem->szFormCode , strBuff );
				lpPostItem->dwFormCode = atoi(strBuff);
			}

			pb=p;p=GetWord(strBuff,p);if(strBuff[0]==34)p=GetString(strBuff,pb);	//암호코드
			if ( strBuff[0] ) {
				strBuff[16] = 0;
				Priston::Text::Copy( lpPostItem->szPassCode , strBuff );
				lpPostItem->dwPassCode = GetSpeedSum( strBuff );
				lpPostItem->dwParam[0] = TRUE;
			}


			lpPostItem->Flag ++;
			lpPostBox->ItemCounter++;
		}
	}
	fclose(fp);

	DeleteFile( szFileName );			//파일 제거

	return TRUE;
}

//아이템 우편 저장
int	rsSavePostBox( rsPLAYINFO	*lpPlayInfo )
{
	char	szFileName[64];
	char	strBuff[512];
	int		cnt;
	std::string	items;


	if ( !lpPlayInfo->szID[0] ) return FALSE;
	if ( !lpPlayInfo->lpPostBoxItem ) return FALSE;

	GetPostBoxFile( lpPlayInfo->szID , szFileName );

	for(cnt=0;cnt<lpPlayInfo->lpPostBoxItem->ItemCounter;cnt++) {

		if ( lpPlayInfo->lpPostBoxItem->PostItem[cnt].Flag ) {

			std::snprintf( strBuff , Priston::Text::Capacity(strBuff), "%s		%s		%s		\"%s\"	%s	%s\r\n", 
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szCharName,
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szItemCode, 
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szSpeJob,
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szDoc ,
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szFormCode,
				lpPlayInfo->lpPostBoxItem->PostItem[cnt].szPassCode );

			items += strBuff;
		}
	}

	Priston::Persistence::FileWriteQueue::Instance().Append( "" , szFileName , std::move( items ) );

	return TRUE;
}

//아이템선물 우편 저장
int	rsAddPostBox_Present( rsPLAYINFO *lpPlayInfo )
{
	char	szFileName[64];
	int		len;

	HANDLE	hFile;
	DWORD	dwAcess;

	char	strBuff[16384];

	if ( !lpPlayInfo->szID[0] ) return FALSE;

	hFile = CreateFile( "Present.dat" , GENERIC_READ , FILE_SHARE_READ, NULL ,
		OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL , NULL );

	if ( hFile ==INVALID_HANDLE_VALUE ) return FALSE;

	len = GetFileSize( hFile,NULL );
	if ( len>16384 ) {
		CloseHandle( hFile );
		return FALSE;
	}

	ReadFile( hFile , strBuff, len , &dwAcess , NULL );
	CloseHandle( hFile );

	GetPostBoxFile( lpPlayInfo->szID , szFileName );
	Priston::Persistence::FileWriteQueue::Instance().Append( "" , szFileName , std::string( strBuff , len ) );

	return TRUE;
}


//별 포인트 이벤트 티켓 발생 설정
int	OpenStarPointEvent( rsPLAYINFO *lpPlayInfo , smCHAR_INFO *lpCharInfo )
{
	int cnt;

	if ( !lpCharInfo ) {
		if ( lpPlayInfo->CharLevelMax<rsServerConfig.Event_StarPointTicket ) {

			if ( !lpPlayInfo->CharLevelMax ) {
				lpPlayInfo->Event_StarTicketLevel = 3+(rand()%6);
			}
			else {
				cnt = (lpPlayInfo->CharLevelMax/10)+1;
				cnt = cnt*10;
				lpPlayInfo->Event_StarTicketLevel = cnt+ ( rand()%10 );
			}
		}

		return TRUE;
	}


	//별 상품권 발생시키기
	if ( lpPlayInfo->CharLevelMax<rsServerConfig.Event_StarPointTicket &&
		lpCharInfo->Level>=lpPlayInfo->CharLevelMax ) {		//최대 레벨이 확인하여 적용

		if ( lpCharInfo->sEventParam[0]==CHAR_EVENT_STARPOINT ) {

		}
		else {
			lpCharInfo->sEventParam[0] = CHAR_EVENT_STARPOINT;
			lpCharInfo->sEventParam[1] = 0;
		}

		cnt = (lpCharInfo->Level/10)+1;
		cnt = cnt*10;

		if ( lpCharInfo->Level>lpCharInfo->sEventParam[1] ) {
			//상품권을 발생시킬 레벨
			lpCharInfo->sEventParam[1] = cnt+ ( rand()%10 );
		}

		lpPlayInfo->Event_StarTicketLevel = lpCharInfo->sEventParam[1];
	}

	return TRUE;
}


//별 포인트 이벤트 티켓 발생 저장
int	CloseStarPointEvent( rsPLAYINFO *lpPlayInfo , smCHAR_INFO *lpCharInfo )
{

	if ( lpPlayInfo->Event_StarTicketLevel ) {
		lpCharInfo->sEventParam[0] = CHAR_EVENT_STARPOINT;
		lpCharInfo->sEventParam[1] = lpPlayInfo->Event_StarTicketLevel;
	}

	return TRUE;

}

//별 포인트 이벤트 티켓 발생 설정
int	OpenStarPointTicket( rsPLAYINFO *lpPlayInfo )
{
	int cnt;
	int Price;

	if ( lpPlayInfo->Event_StarTicketLevel && 
		lpPlayInfo->Event_StarTicketLevel<rsServerConfig.Event_StarPointTicket &&
		lpPlayInfo->smCharInfo.Level>=lpPlayInfo->Event_StarTicketLevel ) {

		cnt = (lpPlayInfo->smCharInfo.Level/10)+1;
		cnt = cnt*10;

		lpPlayInfo->Event_StarTicketLevel = cnt+ ( rand()%10 );

		Price = 100000;

		switch( cnt ) {
			case 10:
				Price = 200000;
				break;
			case 20:
				Price = 300000;
				break;
			case 30:
				Price = 500000;
				break;
			case 40:
				Price = 1000000;
				break;
		}

#ifdef	_TEST_SERVER
		//테스트 서버에서는 관리자만 아이템 발생
		if ( !lpPlayInfo->AdminMode )
			return TRUE;
#endif

		//포인트 티켓 아이템 특정 유저의 인벤토리보냄
		rsPutItem_PointTicket( lpPlayInfo , Price );

	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////////////


//#define _CONV_CLOSE_USER
//#define _CHECK_HACK_USER

////////////////////// 유저 기록 통계 / 변환 /////////////////////////////

//기록 저장
int SaveCloseUserRecord( char *szUserName , int Level , int Exp , int Money  )
{
	char	szFileName[128];
	char	szBuff[256];
	int		TotalMoney = 0;


	std::snprintf( szFileName , Priston::Text::Capacity(szFileName), "UserRecord.txt"  );

	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "%s		레벨(%d)	경험치(%d)	돈(%d)\r\n",szUserName , Level , Exp , Money );

	Priston::Persistence::FileWriteQueue::Instance().Append( "" , szFileName , std::string( szBuff , lstrlen(szBuff) ) );

	return TRUE;
}

//창고 돈 기록
int SaveWareHouseRecord( char *szUserName , int Money , int Weight1,int Weight2 )
{
	char	szFileName[128];
	char	szBuff[256];
	int		TotalMoney = 0;


	std::snprintf( szFileName , Priston::Text::Capacity(szFileName), "UserRecord.txt"  );

	std::snprintf( szBuff , Priston::Text::Capacity(szBuff), "ID( %s )	창고돈(%d)	무게( %d/%d )\r\n",szUserName , Money  , Weight1 ,Weight2 );

	Priston::Persistence::FileWriteQueue::Instance().Append( "" , szFileName , std::string( szBuff , lstrlen(szBuff) ) );

	return TRUE;
}

/*
/////////////////////////////////////////// 보정 ///////////////////////////////////////////
int TotalMoney =0;			//돈 금액 * 1000원


//저장할 데이타를 분할하여 클라이언트로 전송
int ConvertInitGameBetaData( char *szName )
{
	int cnt;
	char *lpData;
	char szFile[64];
	FILE *fp;
	int level;
	int	recFlag = 0;

	TRANS_RECORD_DATA TransRecordData;
	TRANS_RECORD_DATA *lpTransRecord;

	lpData = (char *)&TransRecordData;
	lpTransRecord = &TransRecordData;

	//파일불러오기
	wsprintf( szFile , "userdata\\%s.dat" , szName );
	//GetUserDataFile( szName , szFile );

	if(!Priston::LegacyRecordData::Load(szFile, *lpTransRecord))
		return FALSE;

	if ( lpTransRecord->smCharInfo.Level>=60 ||
		lpTransRecord->smCharInfo.Money>=10000000 ) {
		//데이타 기록
		SaveCloseUserRecord( szName , lpTransRecord->smCharInfo.Level , lpTransRecord->smCharInfo.Exp , lpTransRecord->smCharInfo.Money  );
	}

	//레벨 20% 다운
	level =  ( lpTransRecord->smCharInfo.Level * 80 )/100;
	if ( ((lpTransRecord->smCharInfo.Level * 80 )%100)>0 ) level ++;	//나머지 보정
	lpTransRecord->smCharInfo.Level = level;
	TotalMoney += lpTransRecord->smCharInfo.Money;						//돈 누적 합계
	lpTransRecord->smCharInfo.Money = level * 1000;						//돈 레벨 * 1000

	//다음 경험치 보정
	lpTransRecord->smCharInfo.Next_Exp = GetNextExpField( lpTransRecord->smCharInfo.Level );
	SetExp64(&lpTransRecord->smCharInfo, GetNextExp(lpTransRecord->smCharInfo.Level-1));

	switch( lpTransRecord->smCharInfo.JOB_CODE ) {
	case 1:
		lstrcpy( lpTransRecord->smCharInfo.szModelName , "char\\tmABCD\\B001.ini" );
		break;
	case 2:
		lstrcpy( lpTransRecord->smCharInfo.szModelName , "char\\tmABCD\\A001.ini" );
		break;
	case 3:
		lstrcpy( lpTransRecord->smCharInfo.szModelName , "char\\tmABCD\\D001.ini" );
		break;
	case 4:
		lstrcpy( lpTransRecord->smCharInfo.szModelName , "char\\tmABCD\\C001.ini" );
		break;
	}

	//능력치 초기화
	if ( const int *init = FindNewCharacterInit( lpTransRecord->smCharInfo.JOB_CODE ) ) {
		lpTransRecord->smCharInfo.Strength	= init[1];
		lpTransRecord->smCharInfo.Spirit	= init[2];
		lpTransRecord->smCharInfo.Talent	= init[3];
		lpTransRecord->smCharInfo.Dexterity	= init[4];
		lpTransRecord->smCharInfo.Health	= init[5];
	}

	//캐릭터 스테이트 값을 새롭게 보정한다
	ReformCharStatePoint( &lpTransRecord->smCharInfo );

	//캐릭터 정보 인증
	ReformCharForm( &lpTransRecord->smCharInfo );

	if ( lpTransRecord->GameSaveInfo.Head<dwRecordVersion &&
		lstrcmp( lpTransRecord->szHeader , szRecordHeader )!=0 ) {
		//구버전 데이타 발견 캐릭터 정보 코드 생성 기록
		lpTransRecord->GameSaveInfo.dwChkSum_CharInfo = GetCharInfoCode( &lpTransRecord->smCharInfo );
	}
	//스킬 초기화
	ZeroMemory( &lpTransRecord->GameSaveInfo.SkillInfo , sizeof( RECORD_SKILL ) );

	lpTransRecord->ItemCount = 0; 
	lpTransRecord->DataSize = 0;
	lpTransRecord->GameSaveInfo.LastMoeny = 0;
	lpTransRecord->ThrowItemCount = 0;

	GetUserDataFile( szName , szFile );

	lpTransRecord->size = sizeof(TRANS_RECORD_DATA)-(sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX);

	fp = fopen( szFile , "wb" );
	if ( fp ) {
		fwrite( lpTransRecord , lpTransRecord->size , 1, fp );
		fclose( fp );
	}


	return TRUE;
}

int InitBetaUserData()
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;
	char	szFindPath[64];
	char	szUserName[64];
	int		cnt,len;

	lstrcpy( szFindPath , "UserData\\*.dat" );

	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
		while(1) {
			lstrcpy( szUserName , fd.cFileName );
			len = lstrlen( szUserName );

			for( cnt=0;cnt<len;cnt++ ) {
				if ( szUserName[cnt]=='.' ) {
					szUserName[cnt] = 0;
					break;
				}
			}

			//저장할 데이타를 분할하여 클라이언트로 전송
			ConvertInitGameBetaData( szUserName );

			//다음 파일 찾음
			if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
		}
	}

	FindClose( hFindHandle );

	return TRUE;
}

int InitBetaUserInfo()
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;
	char	szFindPath[64];
	char	szUserName[64];
	char	szSrcFile[128];
	char	szConvertFile[128];
	int		cnt,len;

	lstrcpy( szFindPath , "UserInfo\\*.dat" );

	hFindHandle = FindFirstFile( szFindPath , &fd );
	if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
		while(1) {
			lstrcpy( szUserName , fd.cFileName );
			len = lstrlen( szUserName );

			for( cnt=0;cnt<len;cnt++ ) {
				if ( szUserName[cnt]=='.' ) {
					szUserName[cnt] = 0;
					break;
				}
			}

			//저장할 데이타를 분할하여 클라이언트로 전송
			//ConvertInitGameBetaData( szUserName );
			GetUserInfoFile( szUserName , szConvertFile );
			wsprintf( szSrcFile , "UserInfo\\%s" , fd.cFileName );

			CopyFile( szSrcFile , szConvertFile , FALSE );

			//다음 파일 찾음
			if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
		}
	}

	FindClose( hFindHandle );

	return TRUE;
}

//저장할 데이타를 분할하여 클라이언트로 전송
//int ConvertInitGameBetaData( char *szName )

//클로즈 베타 테스터 초기화
int	InitCloseBetaUser()
{
	//데이타 저장서버 디렉토리 생성
	CreateDataServerDirectory();

	InitBetaUserData();
	InitBetaUserInfo();

	return TRUE;
}















*/








#ifdef _W_SERVER
int PeekMonMsg();
int	MonQuit = 0;
HWND hDialog;
HWND hWndMon;
extern HINSTANCE hinst;								// current instance
//메신저 업그레이드 파일 받는창 프로시저
LONG APIENTRY DialogProc( HWND hWnd,UINT messg,WPARAM wParam,LPARAM lParam );
LRESULT CALLBACK MonitorProc( HWND hWnd,UINT messg,WPARAM wParam,LPARAM lParam );

#define RECORD_MONEY_LIMIT		100000


int CheckUserData( char *szName )
{
	char *lpData;
	char szFile[256];
	int	recFlag = 0;

	TRANS_RECORD_DATA TransRecordData;
	TRANS_RECORD_DATA *lpTransRecord;

	lpData = (char *)&TransRecordData;
	lpTransRecord = &TransRecordData;

	GetUserDataFile( szName , szFile );

	if ( !Priston::LegacyRecordData::Load(szFile, *lpTransRecord) )
		return FALSE;

	if ( lpTransRecord->smCharInfo.Level>=70 ||
		lpTransRecord->smCharInfo.Money>=RECORD_MONEY_LIMIT ) {
		//데이타 기록
		SaveCloseUserRecord( szName , lpTransRecord->smCharInfo.Level , lpTransRecord->smCharInfo.Exp , lpTransRecord->smCharInfo.Money  );
	}

/*
	fp = fopen( szFile , "wb" );
	if ( fp ) {
		fwrite( lpTransRecord , lpTransRecord->size , 1, fp );
		fclose( fp );
	}
*/

	return TRUE;
}

int CheckWareHouseData( char *szFile )
{
	TRANS_WAREHOUSE	TransWareHouse;
	sWAREHOUSE	WareHouse;
	FILE *fp;
	int cnt,len;
	char szName[256];

	fp = fopen( szFile , "rb" );
	if ( fp ) {
		fread( &TransWareHouse , sizeof(TRANS_WAREHOUSE) , 1, fp );
		fclose( fp );
	}
	else
		return FALSE;
	
	DecodeCompress( (BYTE *)&TransWareHouse.Data , (BYTE *)&WareHouse , sizeof(WareHouse) );
	ClearItemImages( WareHouse.WareHouseItem );

	if ( WareHouse.Weight[0]>WareHouse.Weight[1] || WareHouse.Money>=RECORD_MONEY_LIMIT ) {

		Priston::Text::Copy( szName , szFile );
		len = lstrlen( szName );

		for( cnt=0;cnt<len;cnt++ ) {
			if ( szName[cnt]=='.' ) {
				szName[cnt] = 0;
				break;
			}
		}
		for( cnt=cnt;cnt>=0;cnt-- ) {
			if ( szName[cnt]=='\\' )  {
				cnt++;
				break;
			}
		}
		SaveWareHouseRecord( szName+cnt , WareHouse.Money , WareHouse.Weight[0],WareHouse.Weight[1]);
	}

	return TRUE;
}

int CheckUserDataFull()
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;
	char	szFindPath[64];
	char	szUserName[64];
	char	szMsgBuff[256];
	int		cnt,len;
	int		UserCnt;
	int		CharCount = 0;

	for( UserCnt=0;UserCnt<256;UserCnt++ ) {

		std::snprintf( szFindPath , Priston::Text::Capacity(szFindPath), "DataServer\\UserData\\%d\\*.dat" ,UserCnt );

		std::snprintf( szMsgBuff , Priston::Text::Capacity(szMsgBuff), "캐릭터 확인중 ( %d/255 ) - %d", UserCnt,CharCount );
		SetWindowText( hDialog, szMsgBuff );


		hFindHandle = FindFirstFile( szFindPath , &fd );
		if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
			while(1) {
				Priston::Text::Copy( szUserName , fd.cFileName );
				len = lstrlen( szUserName );

				for( cnt=0;cnt<len;cnt++ ) {
					if ( szUserName[cnt]=='.' ) {
						szUserName[cnt] = 0;
						break;
					}
				}

				CheckUserData( szUserName );
				CharCount++;

				PeekMonMsg();		//메세지 중간 처리

				//다음 파일 찾음
				if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
				if ( MonQuit ) break;
			}
		}
		FindClose( hFindHandle );
	}

	return TRUE;
}

int CheckWareHouseDataFull()
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;
	char	szFindPath[64];
	char	szUserName[64];
	char	szUserPath[64];
	char	szMsgBuff[256];

	int		cnt,len;
	int		UserCnt;
	int		CharCount = 0;

	for( UserCnt=0;UserCnt<256;UserCnt++ ) {

		std::snprintf( szFindPath , Priston::Text::Capacity(szFindPath), "DataServer\\WareHouse\\%d\\*.war",UserCnt );

		std::snprintf( szMsgBuff , Priston::Text::Capacity(szMsgBuff), "아이템보관소 확인중 ( %d/255 ) - %d", UserCnt , CharCount );
		SetWindowText( hDialog, szMsgBuff );

		hFindHandle = FindFirstFile( szFindPath , &fd );
		if ( hFindHandle!=INVALID_HANDLE_VALUE ) {
			while(1) {
				Priston::Text::Copy( szUserName , fd.cFileName );
				len = lstrlen( szUserName );

				for( cnt=0;cnt<len;cnt++ ) {
					if ( szUserName[cnt]=='.' ) {
						szUserName[cnt] = 0;
						break;
					}
				}

				std::snprintf( szUserPath , Priston::Text::Capacity(szUserPath), "DataServer\\WareHouse\\%d\\%s" ,UserCnt, fd.cFileName );
				CheckWareHouseData( szUserPath );

				CharCount++;
				PeekMonMsg();		//메세지 중간 처리

				//다음 파일 찾음
				if ( FindNextFile( hFindHandle , &fd )==FALSE ) break;
				if ( MonQuit ) break;
			}
		}
		FindClose( hFindHandle );
	}

	return TRUE;
}

// 파일 수신창 창 만듬
HWND CreateDialogWnd();

//서버에 기록된 전체 데이타를 확인하여 의심가는 유저를 찾는다
int	CheckServerRecordData()
{
	DeleteFile( "UserRecord.txt" );
	CreateDialogWnd();
	CheckUserDataFull();
	if ( MonQuit ) return FALSE;
	CheckWareHouseDataFull();
	if ( MonQuit ) return FALSE;

	return TRUE;
}


// 파일 수신창 창 만듬
HWND CreateDialogWnd()
{

	char *szAppName = "프리스톤테일 - 모니터";
	WNDCLASS wndclass;


		wndclass.style			=	CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;
		wndclass.lpfnWndProc	=	MonitorProc;
		wndclass.cbClsExtra		=	0;
		wndclass.cbWndExtra		=	0;
		wndclass.hInstance		=	hinst;
		wndclass.hIcon			=	NULL;
		wndclass.hCursor		=	LoadCursor(NULL,IDC_ARROW);
		wndclass.hbrBackground	=	NULL;
		wndclass.lpszMenuName	=	NULL;
		wndclass.lpszClassName	=	szAppName;
		RegisterClass(&wndclass);

		hWndMon=CreateWindow(szAppName,szAppName,
				  WS_OVERLAPPEDWINDOW| WS_POPUP|WS_EX_TOPMOST,CW_USEDEFAULT,
				  CW_USEDEFAULT,320,240,NULL,NULL,
				  hinst,NULL);


	ShowWindow(hWndMon,SW_HIDE);
	UpdateWindow(hWndMon);


#ifdef _WIN32
	hDialog = CreateDialog( hinst, "IDD_DIALOG", hWndMon, (DLGPROC)DialogProc );
#else
	hDialog = hWndMon;
#endif
/*
	int x,y;
	x = (GetSystemMetrics( SM_CXSCREEN )/2) - 128;
	y = (GetSystemMetrics( SM_CYSCREEN )/2) - 90 ;
	SetWindowPos( hDialog , 0, x, y, 0, 0, SWP_NOSIZE|SWP_NOZORDER );
*/
	ShowWindow( hDialog,SW_SHOW);
	UpdateWindow( hDialog );

	return hDialog;
}

//메신저 업그레이드 파일 받는창 프로시저
LONG APIENTRY DialogProc( HWND hWnd,UINT messg,WPARAM wParam,LPARAM lParam )
{

	//char szTemp[128];

    switch (messg)
    {
        case WM_INITDIALOG:
			break;

		case WM_CLOSE:
			DestroyWindow( hWnd );
			break;

		case WM_PAINT:
			break;

        case WM_COMMAND:
			switch( LOWORD(wParam) ) {
			case IDOK:
				SendMessage( hWnd , WM_CLOSE , 0, 0 );
				MonQuit = TRUE;	
				break;
			}

			break;

		default:
			return FALSE;
			break;
    }
	return FALSE;
}

LRESULT CALLBACK MonitorProc( HWND hWnd,UINT messg,WPARAM wParam,LPARAM lParam )
{

	//char szTemp[128];

    switch (messg)
    {
		case WM_CREATE:
			break;

		default: 
			return DefWindowProc(hWnd,messg,wParam,lParam);
			break;

    }
	return FALSE;
}

int PeekMonMsg()
{
	MSG msg;

	while (1) {
	    if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE))
	    {
	      TranslateMessage(&msg);
	      DispatchMessage(&msg);
	    }
		else
			break;
	}
	return TRUE;
}








///////////////////// 캐릭터 백업 데이타로 복구 //////////////////////


#endif

static char decode[512];
static char line[512];

static char *GetRecordWord(char *q , char *p)
{

		while ( (*p == 32) || (*p == 9) ) // SPACE or TAB or ':'는 제외 시킴
		{
			p++;
		}
	
		while ( (*p != 32) && (*p != 9) ) // SPACE or TAB
		{
			if ( *p == '\n' || *p=='\r' ) break;
			*q++ = *p++;
		}
		*q++ = 0;	// end of one string, put Null character

	return p;
}






/*
static int GetUserInfoFile( char *szID , char *szFileName )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserInfoDir , szID );

	if ( szID[4]==0 && szID[3]>='0' && szID[3]<='9' && (
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='m' || szID[2]=='M')) || 
		((szID[0]=='l' || szID[0]=='L') && (szID[1]=='p' || szID[1]=='P') && (szID[2]=='t' || szID[2]=='T')) ) 
		) {
 		wsprintf( szFileName , "DataServer\\＃%s\\%d\\%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	if ( szID[3]==0 && 
		((szID[0]=='p' || szID[0]=='P') && (szID[1]=='r' || szID[1]=='R') && (szID[2]=='n' || szID[2]=='N')) ||
		((szID[0]=='c' || szID[0]=='C') && (szID[1]=='o' || szID[1]=='O') && (szID[2]=='n' || szID[2]=='N')) 
		) {
 		wsprintf( szFileName , "DataServer\\＃%s\\%d\\%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
		return TRUE;
	}

	wsprintf( szFileName , "DataServer\\%s\\%d\\%s.dat" , szRecordUserInfoDir , GetUserCode(szID) , szID );
	
	return TRUE;
}

static int GetUserDataFile( char *szName , char *szFileName )
{
	//wsprintf( szFileName , "%s\\%s.dat" , szRecordUserDataDir , szName );
	wsprintf( szFileName , "DataServer\\%s\\%d\\%s.dat" , szRecordUserDataDir , GetUserCode(szName) , szName );

	return TRUE;
}
*/


//캐릭터 정보 파일에서 해독하여 설정한다
int RestoreBackupData( char *szListFile , char *BackupPath )
{

	FILE	*fp , *fp2 , *fp3;
	char strBuff[256];
	char *p;
	WIN32_FIND_DATA		ffd;
	HANDLE				hFind;
	sPLAY_USER_DATA		sPlayUserData;
	int cnt;
	int flag;

	char szInfoFile[256];
	char szSrcDataFile[256];
	char szDestDataFile[256];
	char szLogBuff[256];
	char szFile[256];

	fp = fopen( szListFile , "rb" );
	if ( fp==NULL ) return FALSE;

	fp3 = fopen( "BackupData.log" , "wb" );
	if ( fp3==NULL ) {
		fclose(fp);
		return FALSE;
	}

	CreateDirectory( "BackupUser" , 0 );

	while( !feof( fp ) )//  feof: file end까지 읽어라 
	{
		if( fgets( line, 255, fp ) == NULL)	break;

		p = GetRecordWord( decode , line);

		///////////////// 이름 ///////////////////////
		if ( decode[0] ) {
			p=GetRecordWord(strBuff,p);

			if ( strBuff[0] ) {

				///////////////// 경로 설정 ///////////////////
				GetUserInfoFile( decode , szInfoFile );
				GetUserDataFile( strBuff , szDestDataFile );
				Priston::Text::Copy( szSrcDataFile , BackupPath );
				Priston::Text::Append( szSrcDataFile , szDestDataFile );
				///////////////////////////////////////////////

				flag = TRUE;

			 	hFind = FindFirstFile( szSrcDataFile , &ffd );
				FindClose( hFind );
				if ( hFind!=INVALID_HANDLE_VALUE ) {
					//소스 데이타 파일 존재
					fp2 = fopen( szInfoFile , "rb" );
					if ( fp2 ) {
						fread( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp2 );
						fclose(fp2);

						for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
							if ( sPlayUserData.szCharName[cnt][0] ) {
								if ( lstrcmpi( sPlayUserData.szCharName[cnt] , strBuff )==0 ) {
									break;
								}
							}
						}

						if ( cnt>=sPLAY_CHAR_MAX ) {
							//계정안에 캐릭이 없다
						 	hFind = FindFirstFile( szDestDataFile , &ffd );
							FindClose( hFind );
							if ( hFind==INVALID_HANDLE_VALUE ) {
								//만들 캐릭이 존재 하지 않는다 . 계정에 캐릭 삽입
								for( cnt=0;cnt<sPLAY_CHAR_MAX;cnt++) {
									if ( !sPlayUserData.szCharName[cnt][0] ) {
										Priston::Text::Copy( sPlayUserData.szCharName[cnt] , strBuff );
										fp2 = fopen( szInfoFile , "wb" );
										if ( fp2 ) {
											fwrite( &sPlayUserData , sizeof( sPLAY_USER_DATA ) , 1, fp2 );
											fclose(fp2);
										}
										break;
									}
								}
							}
							else {
								flag = FALSE;
								std::snprintf( szLogBuff , Priston::Text::Capacity(szLogBuff), "%s (%s) -> 실패 ( 신규캐릭이존재 )\r\n", decode , strBuff );
								fwrite( szLogBuff , lstrlen( szLogBuff ) , 1, fp3 );
							}
						}

						if ( flag ) {
							//파일 복사

							std::snprintf( szFile , Priston::Text::Capacity(szFile), "BackupUser\\%s.dat" ,strBuff );
							CopyFile( szDestDataFile , szFile , TRUE );

							CopyFile( szSrcDataFile , szDestDataFile , FALSE );

							std::snprintf( szLogBuff , Priston::Text::Capacity(szLogBuff), "%s (%s) -> 성공\r\n", decode , strBuff );
							fwrite( szLogBuff , lstrlen( szLogBuff ) , 1, fp3 );
						}
					}
					else {
						std::snprintf( szLogBuff , Priston::Text::Capacity(szLogBuff), "%s (%s) -> 실패 ( 계정이없음 )\r\n", decode , strBuff );
						fwrite( szLogBuff , lstrlen( szLogBuff ) , 1, fp3 );
					}
				}
				else {
					std::snprintf( szLogBuff , Priston::Text::Capacity(szLogBuff), "%s (%s) -> 실패 ( 소스파일없음 )\r\n", decode , strBuff );
					fwrite( szLogBuff , lstrlen( szLogBuff ) , 1, fp3 );
				}
			}
		}
	}


	fclose(fp3);
	fclose(fp);

	return TRUE;
}


/*
	DWORD	dwLoginServerIP;		//로그인한 서버의 IP
	DWORD	dwLoginServerSafeKey;	//로그인한 서버에서 보낸 보안키
*/
#ifdef _W_SERVER

#define	LOGIN_SERVER_KEY		0x512234a5		//영문
#define	LOGIN_SERVER_SHIFT		6

//중국







//로그인 서버 보안 키 생성
DWORD	rsGetLoginSafeKey( smCHAR_INFO *lpCharInfo , DWORD dwSpdSumCode )
{
	DWORD	dwCode = dwSpdSumCode;
	DWORD	dwCode2 = lpCharInfo->dwObjectSerial ^ LOGIN_SERVER_KEY;

	if ( !dwCode ) 
		dwCode = GetSpeedSum( lpCharInfo->szName );

	dwCode = dwCode * ((dwCode2>>LOGIN_SERVER_SHIFT)|(dwCode2<<LOGIN_SERVER_SHIFT));

	return	dwCode;
}

//로그인 서버 보안키 설정
int rsSet_LoginServerSafeKey( smCHAR_INFO *lpCharInfo )
{

	lpCharInfo->dwLoginServerSafeKey = rsGetLoginSafeKey( lpCharInfo );

	return TRUE;
}

//로그인 서버 보안키 확인
int	rsCheck_LoginServerSafeKey( smCHAR_INFO *lpCharInfo , DWORD dwSpdSumCode )
{
	if ( lpCharInfo->dwLoginServerSafeKey==rsGetLoginSafeKey( lpCharInfo , dwSpdSumCode ) ) 
		return TRUE;

	return FALSE;
}

#else
DWORD	rsGetLoginSafeKey( smCHAR_INFO *lpCharInfo , DWORD dwSpdSumCode )
{
	return TRUE;
}
int rsSet_LoginServerSafeKey( smCHAR_INFO *lpCharInfo )
{
	return TRUE;
}
int	rsCheck_LoginServerSafeKey( smCHAR_INFO *lpCharInfo , DWORD dwSpdSumCode )
{
	return TRUE;
}
#endif







