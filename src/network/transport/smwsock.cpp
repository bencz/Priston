#include "core/text/BoundedText.h"
#include <cstdio>
// #define _WIN32_WINNT    0x0403  /* Get new material from the headers */
#define _WIN32_WINDOWS  0x0403

#include <chrono>
#include <memory>
#include <unordered_map>
#include <condition_variable>
#include <vector>
#include <mutex>
#include <deque>
#include "app/config/NetType.h"

#include <windows.h>
#include <io.h>
#include <stdio.h>         /* for sprintf                           */
#include <string.h>        /* for strlen                            */
#include <memory.h>
#include <process.h>       /* for _beginthread                      */
#include <cerrno>
#include <atomic>
#include <cstdint>

//#include <winsock2.h>
//#include <mswsock.h>

#include "core/diagnostics/GameLog.h"
#include "platform/Network.h"

#include "network/transport/smwsock.h"

#include "platform/ServerConsole.h"

#pragma comment( lib, "wsock32.lib" )

extern HWND hwnd;

//메세지 윈도핸들
static HWND	hMsgWnd;

#define TRANSMODE_RECV	0x0001
#define TRANSMODE_SEND	0x0002
#define TRANSMODE_DUAL	0x0003

CRITICAL_SECTION	cTransSection;
CRITICAL_SECTION	cSocketSection;
CRITICAL_SECTION	cSendingSection;

static thread_local char szIP[16];

//#define TRANS_THREAD_MAX		6

//암호화된 패킷
#define smTRANSCODE_ENCODE_PACKET	0x80010000

// The transport's threads sleep on a signal of their own, named by what they serve (a route of the pool, or a socket's
// send or receive state): a wake that comes before the sleep is kept. ResumeThread on a thread that had marked itself
// asleep but not yet suspended was lost, leaving a socket's data waiting for the 800 ms check (smCheckWaitMessage).
namespace
{
struct WorkerSignal
{
	std::mutex mutex;
	std::condition_variable wake;
	bool set = false;
};
// Never destroyed: the pool's threads wait on their signals until the process ends.
struct WorkerSignalTable
{
	std::mutex mutex;
	std::unordered_map<const void *, std::unique_ptr<WorkerSignal>> signals;
};
WorkerSignalTable &WorkerSignals = *new WorkerSignalTable;

WorkerSignal &SignalOf( const void *worker )
{
	std::lock_guard<std::mutex> lock( WorkerSignals.mutex );
	auto &signal = WorkerSignals.signals[worker];
	if ( !signal ) signal = std::make_unique<WorkerSignal>();
	return *signal;
}

// Returns on a wake, or once limit passes when it is not zero.
void SleepWorker( const void *worker , std::chrono::milliseconds limit = std::chrono::milliseconds( 0 ) )
{
	WorkerSignal &signal = SignalOf( worker );
	std::unique_lock<std::mutex> lock( signal.mutex );
	if ( limit.count()>0 )
		signal.wake.wait_for( lock , limit , [&signal] { return signal.set; } );
	else
		signal.wake.wait( lock , [&signal] { return signal.set; } );
	signal.set = false;
}

// A receive thread also wakes on its own this often: a socket's data is read even when no FD_READ comes for it (after
// one is posted none follows until the next recv, and a buffer left full got none).
constexpr std::chrono::milliseconds kReceiveRecheck( 50 );

DWORD WakeWorker( const void *worker )
{
	WorkerSignal &signal = SignalOf( worker );
	{
		std::lock_guard<std::mutex> lock( signal.mutex );
		signal.set = true;
	}
	signal.wake.notify_one();
	return 0;
}
}

namespace
{
constexpr int WireFrameHeaderSize = sizeof(std::int32_t) + sizeof(std::uint32_t);

bool ReadWireFrameHeader(const char* buffer, int available, int& frameSize, int& frameCode)
{
	static_assert(sizeof(int) == sizeof(std::int32_t),
		"The packet dispatcher requires a 32-bit int");
	if (!buffer || available < WireFrameHeaderSize)
		return false;

	std::int32_t wireSize = 0;
	std::uint32_t wireCode = 0;
	memcpy(&wireSize, buffer, sizeof(wireSize));
	memcpy(&wireCode, buffer + sizeof(wireSize), sizeof(wireCode));
	if (wireSize < WireFrameHeaderSize || wireSize > smSOCKBUFF_SIZE)
	{
		frameSize = -1;
		frameCode = 0;
		return false;
	}

	frameSize = static_cast<int>(wireSize);
	memcpy(&frameCode, &wireCode, sizeof(frameCode));
	return true;
}

bool SocketWouldBlock(int error)
{
#ifdef _WIN32
	return error == WSAEWOULDBLOCK;
#else
	return error == EAGAIN || error == EWOULDBLOCK;
#endif
}

bool SocketInterrupted(int error)
{
#ifdef _WIN32
	return error == WSAEINTR;
#else
	return error == EINTR;
#endif
}

// recv() returned 0 (orderly close) or a fatal error rather than no data.
bool ReceiveEnded(int len)
{
	if (len == 0)
		return true;
	const int error = WSAGetLastError();
	return !SocketWouldBlock(error) && !SocketInterrupted(error);
}
}


#ifdef _W_SERVER

#define TRANS_THREAD_SEND_MAX		400
#define TRANS_THREAD_RECV_MAX		200
#define TRANS_WAIT_QUE_MAX			1024
#define TRANS_WAIT_QUE_MASK			1023

#else

#define TRANS_THREAD_SEND_MAX		30
#define TRANS_THREAD_RECV_MAX		10
#define TRANS_WAIT_QUE_MAX			512
#define TRANS_WAIT_QUE_MASK			511

#endif

//10초
#define TRANS_LOST_TIME		15000

smTHREAD_ROUTE smTransRecvThreads[ TRANS_THREAD_RECV_MAX ];
smTHREAD_ROUTE smTransSendThreads[ TRANS_THREAD_SEND_MAX ];

smWINSOCK *smWaitSendSocketQue[ TRANS_WAIT_QUE_MAX ];
smWINSOCK *smWaitRecvSocketQue[ TRANS_WAIT_QUE_MAX ];
int	smWaitSendQuePop;
int	smWaitSendQuePush;
int	smWaitRecvQuePop;
int	smWaitRecvQuePush;

int		smTransThreadMode = 0;
int		smTransTurbRcvMode = 0;

//통신 오류 체크
int		smTransRecvErrorCnt = 0;
int		smTransSendErrorCnt = 0;
int		smTransRecvErrorDisCnt = 0;
int		smTransSendErrorDisCnt = 0;

int		smTransClearErrorCnt = 0;
int		smRcvBuffOverCount = 0;

//소켓 선언
smWINSOCK	smWSock[CONNECTMAX];

std::atomic<DWORD> smConnectionSerial{0};

// Workers never close a socket themselves: the owner thread runs the regular
// FD_CLOSE path, which also releases the player session. The serial rejects a
// message that arrives after the slot was reused by a later connection.
// Small packets (attacks, commands) go out at once instead of waiting for Nagle's coalescing.
static void SetNoDelay( SOCKET sock )
{
	int enabled = 1;
	setsockopt( sock , IPPROTO_TCP , TCP_NODELAY , (char *)&enabled , sizeof(enabled) );
}

static void PostSocketClosed( smWINSOCK *lpsmSock )
{
	PostMessage( hMsgWnd , SWM_SOCKETCLOSED , reinterpret_cast<WPARAM>(lpsmSock) ,
		static_cast<LPARAM>(lpsmSock->ConnectionSerial) );
}


#define _DEBUG_SOCKET

#ifdef _DEBUG_SOCKET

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
extern smCONFIG smConfig;
extern int AddChatBuff( char *szMsg );

#endif


smTHREAD_ROUTE *SendThreadRoute( smWINSOCK *lpsmsock );

// A socket's packets waiting for its send buffer, whole and in order; at most kPendingSendBytes of them.
struct smPendingSends
{
	std::deque<std::vector<char>> packets;
	std::size_t bytes = 0;
};
static constexpr std::size_t kPendingSendBytes = 256*1024;

smWINSOCK::~smWINSOCK()
{
	delete PendingSends;
}

// Queues a packet behind the ones the socket is sending (cSendingSection held); false when the socket's queue is full.
static int QueuePendingSend( smWINSOCK *lpsmSock , const char *lpData , int len )
{
	if ( !lpsmSock->PendingSends ) lpsmSock->PendingSends = new smPendingSends;
	smPendingSends &pending = *lpsmSock->PendingSends;
	if ( pending.bytes+len>kPendingSendBytes ) {
		lpsmSock->SendPacketErrorCount++;
		return FALSE;
	}
	pending.packets.emplace_back( lpData , lpData+len );
	pending.bytes += len;
	lpsmSock->PacketSendQueCnt++;
	return TRUE;
}

// When the send buffer is free, or its last bytes just went out (justSent), moves the queued packets into it, whole and
// in order, as many as fit, and starts sending them: one send for several packets. A buffer just sent with nothing
// queued becomes free. The decision and Send's are taken under the same lock, so packets leave in the order they were
// asked for.
static int StartPendingSends( smWINSOCK *lpsmSock , bool justSent )
{
	int taken = 0;
	EnterCriticalSection( &cSendingSection );
	smTHREADSOCK &state = lpsmSock->smSendState;
	smPendingSends *pending = lpsmSock->PendingSends;
	if ( ( justSent || state.Sucess==TRUE ) && pending ) {
		while ( !pending->packets.empty() &&
			taken+static_cast<int>( pending->packets.front().size() )<=smSOCKBUFF_SIZE ) {
			const std::vector<char> &packet = pending->packets.front();
			memcpy( state.Buff+taken , packet.data() , packet.size() );
			taken += static_cast<int>( packet.size() );
			pending->bytes -= packet.size();
			pending->packets.pop_front();
			lpsmSock->PacketSendQueCnt--;
		}
	}
	if ( taken ) {
		state.BuffCnt = taken;
		state.Sucess = FALSE;
		state.NewData = TRUE;
	}
	else if ( justSent )
		state.Sucess = TRUE;
	LeaveCriticalSection( &cSendingSection );

	if ( taken ) {
		if ( smTransThreadMode )
			SendThreadRoute( lpsmSock );
		else if ( !justSent )
			WakeWorker( &lpsmSock->smSendState );
	}
	return taken>0;
}

//큐에 있는 모든 내용 확인 하여 모두 제거 ( 소켓 종료시 사용 )
int ClearPacketSendQue( smWINSOCK *lpsmSock )
{
	EnterCriticalSection( &cSendingSection );
	if ( lpsmSock->PendingSends ) {
		lpsmSock->PendingSends->packets.clear();
		lpsmSock->PendingSends->bytes = 0;
	}
	lpsmSock->PacketSendQueCnt = 0;
	LeaveCriticalSection( &cSendingSection );
	return TRUE;
}

// A send buffer went out whole: the queued packets follow it, or the buffer becomes free.
int SucessPacketSending( smTHREADSOCK *SockInfo )
{
	return StartPendingSends( SockInfo->smMySock , true );
}

// A packet a receive thread completed, waiting for the main thread with the connection it came from.
struct smReceivedPacket
{
	smWINSOCK *lpsmSock;
	DWORD ConnectionSerial;
	int Code;
	std::vector<char> Bytes;
};
static std::mutex smReceivedMutex;
static std::deque<smReceivedPacket> smReceivedPackets;

// Hands a completed packet to the main thread, waking it when the queue was empty.
static void QueueReceived( smTHREADSOCK *SockInfo , const char *packet , int len , int code )
{
	smWINSOCK *lpsmSock = SockInfo->smMySock;
	lpsmSock->dwLastRecvTime = GetCurrentTime();
	bool wake;
	{
		std::lock_guard<std::mutex> lock( smReceivedMutex );
		wake = smReceivedPackets.empty();
		smReceivedPackets.push_back( { lpsmSock , lpsmSock->ConnectionSerial , code , std::vector<char>( packet , packet+len ) } );
	}
	if ( wake )
		PostMessage( hMsgWnd , SWM_RECVSUCCESS , 0 , 0 );
}

// The dispatcher the window procedure last drained with, which a closing connection drains with first.
static int (*smLastDispatch)( smTHREADSOCK *SockInfo ) = nullptr;

int smDispatchReceived( int (*dispatch)( smTHREADSOCK *SockInfo ) )
{
	smLastDispatch = dispatch;
	// A handler that pumps messages finds the outer call still draining, which keeps the arrival order.
	static bool dispatching = false;
	if ( dispatching )
		return 0;
	dispatching = true;
	int count = 0;
	for ( ;; ) {
		std::deque<smReceivedPacket> packets;
		{
			std::lock_guard<std::mutex> lock( smReceivedMutex );
			packets.swap( smReceivedPackets );
		}
		if ( packets.empty() )
			break;
		for ( const auto &packet : packets ) {
			smWINSOCK *lpsmSock = packet.lpsmSock;
			if ( !lpsmSock->sock || lpsmSock->ConnectionSerial!=packet.ConnectionSerial )
				continue;
			smTHREADSOCK &state = lpsmSock->smRecvState;
			const int len = static_cast<int>( packet.Bytes.size() );
			memcpy( state.Buff , packet.Bytes.data() , len );
			state.Buff[len] = 0;
			state.RecvLen = len;
			state.RecvCode = packet.Code;
			// The handlers bound an encrypted packet's decoded size by BuffCnt (RecvMessage copies the state).
			state.BuffCnt = len;
			state.Sucess = TRUE;
			dispatch( &state );
			++count;
		}
	}
	dispatching = false;
	return count;
}

//TCP 통신 받는쓰레드
DWORD WINAPI smTransRecvThreadProc( void *pInfo )
{
	smTHREAD_ROUTE *ThreadRoute;
	smTHREADSOCK *SockInfo;
	smWINSOCK	*lpsmsock;
	int len;
	char szBuff[smSOCKBUFF_SIZE];
	char *Buff;
	int RecvLen;
	int BuffCnt;
	int BuffSize;
	int RecvCode;

	ThreadRoute = (smTHREAD_ROUTE *)pInfo;
	SockInfo = ThreadRoute->smThreadSock;
	RecvLen = 0;
	BuffCnt = 0;
	BuffSize = smSOCKBUFF_SIZE;
	ThreadRoute->TimeOut = FALSE;
	int result;

	while(1) 
	{
StartPos:
			if ( (SockInfo && SockInfo->NewData==0) || !SockInfo ) 
			{
				ThreadRoute->dwSleepTime = GetCurrentTime();	//슬립 시간 기록
				ThreadRoute->Sleep = TRUE;
				if ( SockInfo ) SockInfo->Sleep = TRUE;

				SleepWorker( ThreadRoute );

				SockInfo = ThreadRoute->smThreadSock;
				ThreadRoute->Sleep = FALSE;

				// A wake kept from before the sleep can come with no socket to serve.
				if ( !SockInfo )
					continue;

				if ( !ThreadRoute->TimeOut ) {
					SockInfo->Sucess = FALSE;
					SockInfo->Sleep = TRUE;
					//억세스 시간 구함
					SockInfo->dwAcessTime = GetCurrentTime();
				}
			}

			if ( ThreadRoute->TimeOut || !SockInfo->smMySock->sock || SockInfo->smMySock->lpsmRecvRoute!=ThreadRoute->MyPoint ) 
			{
				//타임 아웃~~
				RecvLen = 0;
				RecvCode = 0;
				BuffCnt = 0;
				//BuffSize = smSOCKBUFF_SIZE;

				EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

				if ( SockInfo->smMySock->lpsmRecvRoute==ThreadRoute->MyPoint ) {
					SockInfo->smMySock->lpsmRecvRoute = 0;
					SockInfo->dwAcessTime = 0;
				}
				ThreadRoute->smThreadSock = 0;
				SockInfo = 0;
				ThreadRoute->TimeOut = FALSE;

				smTransRecvErrorCnt ++;					//에레 체크

				LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제

				goto StartPos;
			}

			Buff = szBuff + BuffCnt;
			BuffSize = smSOCKBUFF_SIZE - BuffCnt;

			len = recv( SockInfo->Sock , Buff , BuffSize , 0 );

			if ( BuffCnt<WireFrameHeaderSize ) RecvLen = smSOCKBUFF_SIZE-32;

			if ( BuffCnt<WireFrameHeaderSize && (BuffCnt+len)>=WireFrameHeaderSize ) {
				ReadWireFrameHeader(szBuff, BuffCnt + len, RecvLen, RecvCode);
			}

			if ( len>0 )
			{
				BuffCnt += len;
				/*
				BuffSize = smSOCKBUFF_SIZE - BuffCnt;

				if ( BuffSize <= 0 )  {
					BuffSize = 0;
				}
				*/
				SockInfo->NewData --;
				SockInfo->smMySock->RecvPacketCount++;		//받은 패킷 카운터
			}
			else 
			{

				SockInfo->NewData = 0;

				if ( SockInfo->smMySock->WaitReadMessage>0 )
					SockInfo->smMySock->RecvPopErrorCount++;	//강제 받기 시도 오류 기록
				else
					SockInfo->smMySock->RecvPacketErrorCount++;		//받기 시도 오류 기록


				if ( ReceiveEnded( len ) ) {
					SockInfo->smMySock->WaitReadMessage = -1;
					PostSocketClosed( SockInfo->smMySock );
				}
				else
					SockInfo->smMySock->WaitReadMessage = 0;


				if ( BuffCnt==0 )
				{
					RecvLen = 0;
					BuffCnt = 0;

					EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

					if ( SockInfo->smMySock->lpsmRecvRoute==ThreadRoute->MyPoint )
					{
						SockInfo->smMySock->lpsmRecvRoute = 0;
						SockInfo->dwAcessTime = 0;
					}
					ThreadRoute->smThreadSock = 0;
					SockInfo = 0;

					ThreadRoute->TimeOut = FALSE;

					lpsmsock = PopTransRecvSocket();
					if ( lpsmsock ) 
					{
						lpsmsock->lpsmRecvRoute = ThreadRoute->MyPoint;
						ThreadRoute->smThreadSock = &lpsmsock->smRecvState;
						SockInfo = &lpsmsock->smRecvState;
					}
					
					LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제

					goto StartPos;
				}
			}

			//예상치 않은 오류 ~~ 연결을 끈어버림
			if ( BuffCnt>smSOCKBUFF_SIZE || RecvLen<0 || RecvLen>smSOCKBUFF_SIZE ) 
			{
				//오류 ~~
				RecvLen = 0;
				BuffCnt = 0;
				//소켓용 크리티칼 섹션 선언
				smEnterCSectionSocket();
				//연결을 끈는다
				result = SockInfo->smMySock->CloseSocket();
				//소켓용 크리티칼 섹션 해제
				smLeaveCSectionSocket();
/*
				if ( result ) {
					DisconnectPlayer( SockInfo->smMySock );
				}
*/	
				smTransRecvErrorDisCnt++;					//에레 체크 ( 연결 강제 종료 )

				SockInfo = 0;
				goto StartPos;
			}

			while(1)
			{
				if ( RecvLen<=0 ) 
					break;

				if ( BuffCnt>=RecvLen )
				{
					//패킷 수신 완료 
					QueueReceived( SockInfo , szBuff , RecvLen , RecvCode );

					if ( RecvLen<BuffCnt ) 
					{
						//받은 길이가 패킷 수신 길이보다 클경우 
						//..(붙어서 다음 패킷까지 온 경우 )
						BuffCnt -= RecvLen;
						memmove( szBuff , szBuff+RecvLen , BuffCnt );

						if ( BuffCnt>=WireFrameHeaderSize )
						{
							ReadWireFrameHeader(szBuff, BuffCnt, RecvLen, RecvCode);
							BuffSize = smSOCKBUFF_SIZE - BuffCnt;
						}
						else
						{
							//패킷 길이가 짧음 ( 다음 패킷 수신을 기다림 )
							RecvLen = 0;
							RecvCode = 0;
							/*
							//BuffCnt = 0;
							//BuffSize = smSOCKBUFF_SIZE - BuffCnt;

							EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

							if ( SockInfo->smMySock->lpsmRecvRoute==ThreadRoute->MyPoint ) {
								SockInfo->smMySock->lpsmRecvRoute = 0;
								SockInfo->dwAcessTime = 0;
							}
							ThreadRoute->smThreadSock = 0;
							SockInfo = 0;

							ThreadRoute->TimeOut = FALSE;

							lpsmsock = PopTransRecvSocket();
							if ( lpsmsock ) {
								lpsmsock->lpsmRecvRoute = ThreadRoute->MyPoint;
								ThreadRoute->smThreadSock = &lpsmsock->smRecvState;
								SockInfo = &lpsmsock->smRecvState;
							}
							LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제
							*/
							break;
						}
					}
					else 
					{
						RecvLen = 0;
						BuffCnt = 0;
						//BuffSize = smSOCKBUFF_SIZE;

						if ( SockInfo->smMySock->WaitReadMessage>0 ) 
						{
							SockInfo->NewData = TRUE;
							SockInfo->smMySock->WaitReadMessage --;
							break;
						}

						EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

						if ( SockInfo->smMySock->lpsmRecvRoute==ThreadRoute->MyPoint )
						{
							SockInfo->smMySock->lpsmRecvRoute = 0;
							SockInfo->dwAcessTime = 0;
						}
						ThreadRoute->smThreadSock = 0;
						SockInfo = 0;


						ThreadRoute->TimeOut = FALSE;

						lpsmsock = PopTransRecvSocket();
						if ( lpsmsock )
						{
							lpsmsock->lpsmRecvRoute = ThreadRoute->MyPoint;
							ThreadRoute->smThreadSock = &lpsmsock->smRecvState;
							SockInfo = &lpsmsock->smRecvState;
						}
						LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제
						break;
					}
				}
				else
					break;
			}

			//소켓이 닫히거나 해서 에러가 난 경우
			if ( SockInfo && !SockInfo->smMySock->sock )
			{
					RecvLen = 0;
					BuffCnt = 0;
					//BuffSize = smSOCKBUFF_SIZE;

					EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

					if ( SockInfo->smMySock->lpsmRecvRoute==ThreadRoute->MyPoint ) 
					{
						SockInfo->smMySock->lpsmRecvRoute = 0;
						SockInfo->dwAcessTime = 0;
					}
					ThreadRoute->smThreadSock = 0;
					SockInfo = 0;
					ThreadRoute->TimeOut = FALSE;

					smTransRecvErrorCnt ++;					//에레 체크

					LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제
			}
	}

	ExitThread( TRUE );
	return TRUE;
}

DWORD WINAPI smTransSendThreadProc( void *pInfo )
{
	smTHREAD_ROUTE *ThreadRoute;

	smTHREADSOCK *SockInfo;
	smWINSOCK	*lpsmsock;
	char *szBuff;//[smSOCKBUFF_SIZE];
	int BuffCnt;
	int stats;
	int BuffLen = 0;


	ThreadRoute = (smTHREAD_ROUTE *)pInfo;
	SockInfo = ThreadRoute->smThreadSock;
	ThreadRoute->TimeOut = FALSE;

	while(1) 
	{
StartPos:
		// A buffer partly sent keeps the thread sending: it sleeps only with nothing left to send.
		if ( (SockInfo && SockInfo->NewData==0 && BuffLen<=0) || !SockInfo ) 
		{
			ThreadRoute->dwSleepTime = GetCurrentTime();	//슬립 시간 기록
			ThreadRoute->Sleep = TRUE;
			if ( SockInfo ) 
				SockInfo->Sleep = TRUE;

			SleepWorker( ThreadRoute );

			SockInfo = ThreadRoute->smThreadSock;
			ThreadRoute->Sleep = FALSE;

			if ( !SockInfo || ( SockInfo->NewData==0 && BuffLen<=0 ) )
				continue;

			if ( !ThreadRoute->TimeOut ) 
			{
				SockInfo->Sleep = TRUE;
				SockInfo->Sucess = FALSE;
				//억세스 시간 구함
				SockInfo->dwAcessTime = GetCurrentTime();
			}
		}

		if ( ThreadRoute->TimeOut || !SockInfo->smMySock->sock || SockInfo->smMySock->lpsmSendRoute!=ThreadRoute->MyPoint ) 
		{
			EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

			if ( SockInfo->smMySock->lpsmSendRoute==ThreadRoute->MyPoint ) 
			{
				SockInfo->smMySock->lpsmSendRoute = 0;
				SockInfo->dwAcessTime = 0;
			}
			ThreadRoute->smThreadSock = 0;
			SockInfo = 0;
			BuffLen = 0;
			ThreadRoute->TimeOut = FALSE;

			smTransSendErrorCnt ++;					//에레 체크

			LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제

			goto StartPos;
		}

		if ( SockInfo->NewData ) 
		{
			BuffLen = SockInfo->BuffCnt;
			BuffCnt = 0;
			SockInfo->NewData = FALSE;
		}

		szBuff = SockInfo->Buff + BuffCnt;
		
		stats = send( SockInfo->Sock , szBuff , BuffLen , 0 );

		if ( stats != SOCKET_ERROR ) 
		{
			SockInfo->smMySock->SendPacketCount++;		//보낸 패킷 카운터

			if ( stats!=BuffLen ) 
			{
				stats = stats;
			}

			BuffCnt +=stats;
			BuffLen -=stats;
			if ( BuffLen <= 0 ) 
			{
				//SendMessage( hMsgWnd , SWM_SENDSUCCESS , (WPARAM)SockInfo , 0 );
				//쓰레드에서 보내기 성공
				SucessPacketSending( SockInfo );

				EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

				if ( SockInfo->smMySock->lpsmSendRoute==ThreadRoute->MyPoint ) 
				{
					SockInfo->smMySock->lpsmSendRoute = 0;
					SockInfo->dwAcessTime = 0;
				}
				ThreadRoute->smThreadSock = 0;
				SockInfo = 0;
			BuffLen = 0;
				ThreadRoute->TimeOut = FALSE;

				lpsmsock = PopTransSendSocket();
				if ( lpsmsock ) 
				{
					lpsmsock->lpsmSendRoute = ThreadRoute->MyPoint;
					ThreadRoute->smThreadSock = &lpsmsock->smSendState;
					SockInfo = &lpsmsock->smSendState;
				}
				LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제
			}
		}
		else
		{
			SockInfo->smMySock->SendPacketErrorCount++;
			// A full socket buffer, or an error the receive side will close the socket for: try again shortly.
				Sleep( 1 );		//보내기 시도 오류 기록
		}

		//소켓이 닫히거나 해서 에러가 난 경우
		if ( SockInfo && !SockInfo->smMySock->sock )
		{
			EnterCriticalSection( &cTransSection );	//크리티칼 섹션 선언

			if ( SockInfo->smMySock->lpsmSendRoute==ThreadRoute->MyPoint )
			{
				SockInfo->smMySock->lpsmSendRoute = 0;
				SockInfo->dwAcessTime = 0;
			}
			ThreadRoute->smThreadSock = 0;
			SockInfo = 0;
			BuffLen = 0;
			ThreadRoute->TimeOut = FALSE;

			smTransSendErrorCnt ++;					//에레 체크

			LeaveCriticalSection( &cTransSection );	//크리티칼 섹션 해제
		}
	}

	ExitThread( TRUE );
	return TRUE;
}

//통신 쓰레드 초기화
void InitTransThread()
{
	DWORD dwRecvMsgId;
	DWORD dwSendMsgId;

	//크리티칼 섹션 초기화
	InitializeCriticalSection( &cTransSection );

	smWaitSendQuePop = 0;
	smWaitSendQuePush = 0;
	smWaitRecvQuePop = 0;
	smWaitRecvQuePush = 0;


	for (int cnt = 0; cnt<TRANS_THREAD_SEND_MAX; cnt++)
	{
		smTransSendThreads[cnt].smThreadSock = 0;
		smTransSendThreads[cnt].MyPoint = &smTransSendThreads[cnt];

		smTransSendThreads[cnt].hThread = CreateThread( NULL , 0, smTransSendThreadProc , &smTransSendThreads[cnt] , 0, &dwRecvMsgId );
		//SetThreadPriority( smTransSendThreads[cnt].hThread , THREAD_PRIORITY_ABOVE_NORMAL );
	}

	for (int cnt = 0; cnt<TRANS_THREAD_RECV_MAX; cnt++)
	{
		smTransRecvThreads[cnt].smThreadSock = 0;
		smTransRecvThreads[cnt].MyPoint = &smTransRecvThreads[cnt];

		smTransRecvThreads[cnt].hThread = CreateThread( NULL , 0, smTransRecvThreadProc , &smTransRecvThreads[cnt] , 0, &dwSendMsgId );
		//SetThreadPriority( smTransRecvThreads[cnt].hThread , THREAD_PRIORITY_ABOVE_NORMAL );
	}
}

//보내는 통신 대기큐에 소켓을 대기 시킨다 
int PushTransSendSocket( smWINSOCK *lpsmsock )
{
	//크리티칼 섹션 선언
	//EnterCriticalSection( &cTransSection );

	smWaitSendSocketQue[ smWaitSendQuePush&TRANS_WAIT_QUE_MASK ] = lpsmsock;
	smWaitSendQuePush++;

	//크리티칼 섹션 해제
	//LeaveCriticalSection( &cTransSection );

	return smWaitSendQuePush;
}

//보내는 통신 대기큐에서 대기 소켓을 꺼내온다 
smWINSOCK *PopTransSendSocket()
{
	smWINSOCK *lpsmsock;

	//크리티칼 섹션 선언
//	EnterCriticalSection( &cTransSection );

	lpsmsock = NULL;

	while(1) 
	{
		if ( smWaitSendQuePop>=smWaitSendQuePush ) 
			break;

		lpsmsock = smWaitSendSocketQue[ smWaitSendQuePop&TRANS_WAIT_QUE_MASK ];
		smWaitSendQuePop++;

		if ( lpsmsock ) 
			break;
	}

	//크리티칼 섹션 해제
//	LeaveCriticalSection( &cTransSection );

	return lpsmsock;
}

//받는 통신 대기큐에 소켓을 대기 시킨다 
int PushTransRecvSocket( smWINSOCK *lpsmsock )
{
	//크리티칼 섹션 선언
	//EnterCriticalSection( &cTransSection );

	smWaitRecvSocketQue[ smWaitRecvQuePush&TRANS_WAIT_QUE_MASK ] = lpsmsock;
	smWaitRecvQuePush++;

	//크리티칼 섹션 해제
	//LeaveCriticalSection( &cTransSection );

	return smWaitRecvQuePush;
}

//받는 통신 대기큐에서 대기 소켓을 꺼내온다 
smWINSOCK *PopTransRecvSocket()
{
	smWINSOCK *lpsmsock;

	//크리티칼 섹션 선언
//	EnterCriticalSection( &cTransSection );

	lpsmsock = NULL;

	while(1) 
	{
		if ( smWaitRecvQuePop>=smWaitRecvQuePush ) 
			break;

		lpsmsock = smWaitRecvSocketQue[ smWaitRecvQuePop&TRANS_WAIT_QUE_MASK ];
		smWaitRecvQuePop++;

		if ( lpsmsock ) 
			break;
	}

	//크리티칼 섹션 해제
//	LeaveCriticalSection( &cTransSection );

	return lpsmsock;
}

//보내기 쓰레드의 사용 상태 구함
int GetUseingSendThreadCount()
{
	int Count = 0;

	for(int cnt = 0; cnt<TRANS_THREAD_SEND_MAX; cnt++)
	{
		if ( smTransSendThreads[cnt].smThreadSock ) 
		{
			Count++;
		}
	}

	return Count;
}

//받기 쓰레드의 사용 상태 구함
int GetUseingRecvThreadCount()
{
	int Count = 0;

	for (int cnt = 0; cnt<TRANS_THREAD_RECV_MAX; cnt++)
	{
		if ( smTransRecvThreads[cnt].smThreadSock ) 
		{
			Count++;
		}
	}

	return Count;
}

//큐에 대기중인 소켓을 찾아 제거한다
int ClearTransQueSocket( smWINSOCK *lpsmsock )
{
	int cnt;
	int mCnt;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cTransSection );

	for(cnt=smWaitRecvQuePop;cnt<smWaitRecvQuePush;cnt++) {
		mCnt = cnt & TRANS_WAIT_QUE_MASK;

		if ( smWaitRecvSocketQue[mCnt]==lpsmsock ) {
			smWaitRecvSocketQue[mCnt]=0;
		}
	}

	for(cnt=smWaitSendQuePop;cnt<smWaitSendQuePush;cnt++) {
		mCnt = cnt & TRANS_WAIT_QUE_MASK;

		if ( smWaitSendSocketQue[mCnt]==lpsmsock ) {
			smWaitSendSocketQue[mCnt]=0;
		}
	}

	//사용중인 라우트 있으면 닫음 ( 받기 )
	if ( lpsmsock->lpsmRecvRoute ) {

		//유저의 것과 일치 하는지 확인
		if ( lpsmsock->lpsmRecvRoute->smThreadSock && 
			lpsmsock->lpsmRecvRoute->smThreadSock->smMySock==lpsmsock ) {

			lpsmsock->lpsmRecvRoute->TimeOut = TRUE;
			WakeWorker( lpsmsock->lpsmRecvRoute );
		}
		else {
			lpsmsock->lpsmRecvRoute = 0;
			smTransClearErrorCnt++;					//통신라우트의 불일치 확인
		}
	}

	//사용중인 라우트 있으면 닫음 ( 보내기 )
	if ( lpsmsock->lpsmSendRoute ) {

		//유저의 것과 일치 하는지 확인
		if ( lpsmsock->lpsmSendRoute->smThreadSock && 
			lpsmsock->lpsmSendRoute->smThreadSock->smMySock==lpsmsock ) {

			lpsmsock->lpsmSendRoute->TimeOut = TRUE;
			WakeWorker( lpsmsock->lpsmSendRoute );
		}
		else {
			lpsmsock->lpsmSendRoute = 0;
			smTransClearErrorCnt++;					//통신라우트의 불일치 확인
		}
	}

/*
	if ( lpsmsock->lpsmRecvRoute ) {
		lpsmsock->lpsmRecvRoute->TimeOut = TRUE;
		WakeWorker( lpsmsock->lpsmRecvRoute );
	}

	if ( lpsmsock->lpsmSendRoute ) {
		lpsmsock->lpsmSendRoute->TimeOut = TRUE;
		WakeWorker( lpsmsock->lpsmSendRoute );
	}
*/
	//크리티칼 섹션 해제
	LeaveCriticalSection( &cTransSection );

	return TRUE;
}

//이상 있는 쓰레드를 찾아 처리 한다
int CheckLostTransThread()
{
	int cnt;
	DWORD dwTime;
	DWORD dwAcessTime;
	smWINSOCK *lpLostSock[TRANS_THREAD_SEND_MAX+TRANS_THREAD_RECV_MAX];
	int LostCount = 0;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cTransSection );

	dwTime = GetCurrentTime();

	for( cnt=0;cnt<TRANS_THREAD_RECV_MAX;cnt++) {
		if ( smTransRecvThreads[cnt].smThreadSock ) {

			if ( smTransRecvThreads[cnt].TimeOut && smTransRecvThreads[cnt].Sleep ) {
				WakeWorker( &smTransRecvThreads[cnt] );
			}

			dwAcessTime = smTransRecvThreads[cnt].smThreadSock->dwAcessTime;
			if ( dwAcessTime && (dwAcessTime+TRANS_LOST_TIME)<dwTime ) {
				//억세스 타임 아웃
				//smTransRecvThreads[cnt].TimeOut = TRUE;
				//WakeWorker( &smTransRecvThreads[cnt] );

				if ( smTransRecvThreads[cnt].smThreadSock->smMySock ) {
					//smTransRecvThreads[cnt].smThreadSock->smMySock->CloseSocket();
					lpLostSock[LostCount++] = smTransRecvThreads[cnt].smThreadSock->smMySock;
					//break;
				}
			}
			else {
				//슬립 시간이 30 초 이상이면서 라우트가 일치 하지 않는 쓰레드 초기화 시킴
				if ( smTransRecvThreads[cnt].Sleep && 
					smTransRecvThreads[cnt].smThreadSock->smMySock &&
					(&smTransRecvThreads[cnt])!=smTransRecvThreads[cnt].smThreadSock->smMySock->lpsmRecvRoute ) {
					if ( dwTime>(smTransRecvThreads[cnt].dwSleepTime+(TRANS_LOST_TIME*2) ) ) {

						smTransRecvThreads[cnt].TimeOut = TRUE;
						WakeWorker( &smTransRecvThreads[cnt] );
						//smTransRecvThreads[cnt].smThreadSock = 0;
					}
				}
			}
		}
	}

	for( cnt=0;cnt<TRANS_THREAD_SEND_MAX;cnt++) {
		if ( smTransSendThreads[cnt].smThreadSock ) {

			if ( smTransSendThreads[cnt].TimeOut && smTransSendThreads[cnt].Sleep ) {
				WakeWorker( &smTransSendThreads[cnt] );
			}

			dwAcessTime = smTransSendThreads[cnt].smThreadSock->dwAcessTime;
			if ( dwAcessTime && (dwAcessTime+TRANS_LOST_TIME)<dwTime ) {
				//억세스 타임 아웃
				//smTransSendThreads[cnt].TimeOut = TRUE;
				//WakeWorker( &smTransSendThreads[cnt] );

				if ( smTransSendThreads[cnt].smThreadSock->smMySock ) {
					lpLostSock[LostCount++] = smTransSendThreads[cnt].smThreadSock->smMySock;
					//break;
				}

			}
			else {
				//슬립 시간이 30 초 이상이면서 라우트가 일치 하지 않는 쓰레드 초기화 시킴
				if ( smTransSendThreads[cnt].Sleep && 
					smTransSendThreads[cnt].smThreadSock->smMySock &&
					(&smTransSendThreads[cnt])!=smTransSendThreads[cnt].smThreadSock->smMySock->lpsmSendRoute ) {
					if ( dwTime>(smTransSendThreads[cnt].dwSleepTime+(TRANS_LOST_TIME*2) ) ) {

						smTransSendThreads[cnt].TimeOut = TRUE;
						WakeWorker( &smTransSendThreads[cnt] );
						//smTransSendThreads[cnt].smThreadSock = 0;
					}
				}
			}
		}
	}
	//크리티칼 섹션 해제
	LeaveCriticalSection( &cTransSection );

	for( cnt=0;cnt<LostCount;cnt++ ) {
		if ( lpLostSock[cnt]->sock )
			lpLostSock[cnt]->CloseSocket();
	}
/*
	//문제 있는 소켓 닫기
	if ( lpLostSock ) {
		cnt = lpLostSock->CloseSocket();
		//if ( cnt ) DisconnectPlayer( lpLostSock );
	}
*/
	return LostCount;
}

//사용하지 않는 통신 쓰레드를 찾는다
smTHREAD_ROUTE *FindTransThread( int SRMode )	// TRUE->Send FALSE->Recv
{
	int cnt;

	if ( SRMode ) {
		for( cnt=0;cnt<TRANS_THREAD_SEND_MAX;cnt++) {
			if ( !smTransSendThreads[cnt].smThreadSock && smTransSendThreads[cnt].Sleep ) {
				return &smTransSendThreads[cnt];
			}
		}
	}
	else {
		for( cnt=0;cnt<TRANS_THREAD_RECV_MAX;cnt++) {
			if( !smTransRecvThreads[cnt].smThreadSock && smTransRecvThreads[cnt].Sleep ) {
				return &smTransRecvThreads[cnt];
			}
		}
	}

	return FALSE;
}

smTHREAD_ROUTE *RecvThreadRoute( smWINSOCK *lpsmsock )
{
	smTHREAD_ROUTE *lpRoute=0;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cTransSection );

	if ( lpsmsock->lpsmRecvRoute ) {
		if ( lpsmsock->lpsmRecvRoute->Sleep )
			WakeWorker( lpsmsock->lpsmRecvRoute );
		else {
			lpsmsock->WaitReadMessage = 1;
			WakeWorker( lpsmsock->lpsmRecvRoute );
		}
			//lpsmsock->WaitReadMessage++;
	}
	else {

		lpRoute = FindTransThread( FALSE );

		if ( lpRoute ) {
			lpRoute->smThreadSock = &lpsmsock->smRecvState;
			lpRoute->TimeOut = FALSE;
			lpsmsock->lpsmRecvRoute = lpRoute;

			WakeWorker( lpRoute );
		}
		else {
			PushTransRecvSocket( lpsmsock );
		}
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cTransSection );

	return lpRoute;
}

smTHREAD_ROUTE *SendThreadRoute( smWINSOCK *lpsmsock )
{
	smTHREAD_ROUTE *lpRoute=0;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cTransSection );

	lpRoute = FindTransThread( TRUE );
	if ( lpRoute ) {
		lpRoute->smThreadSock = &lpsmsock->smSendState;
		lpRoute->TimeOut = FALSE;
		lpsmsock->lpsmSendRoute = lpRoute;

		WakeWorker( lpRoute );
	}
	else {
		PushTransSendSocket( lpsmsock );
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cTransSection );

	return lpRoute;
}

// Socket events posted as window messages. WSAAsyncSelect is deprecated in favour of WSAEventSelect; the transport
// is built on the messages, so this is its only call.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
int smSelectSocketMessages( SOCKET sock , HWND hWnd , UINT message , long events )
{
	return WSAAsyncSelect( sock , hWnd , message , events );
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

//dwIP를 string 으로 변환
char *ConvStrIP( DWORD dwIP )
{
	Priston::Platform::FormatIPv4( dwIP , szIP );

	return szIP;
}

//자신의 IP주소 구함
char *smGetMyIp()
{
	std::uint32_t address = 0;
	if ( !Priston::Platform::ResolveIPv4( "" , address ) ) return FALSE;
	Priston::Platform::FormatIPv4( address , szIP );
	return szIP;
}

//자신의 IP주소 구함
DWORD smGetMyIp2()
{
	std::uint32_t address = 0;
	if ( !Priston::Platform::ResolveIPv4( "" , address ) ) return FALSE;
	return address;
}




smWINSOCK::smWINSOCK()
{

}

//새 플레이어와 연결
extern int ConnectPlayer( smWINSOCK *lpsmSock );
//플레이어 연결 끈어짐
extern int DisconnectPlayer( smWINSOCK *lpsmSock );

//소켓을 억셉트 하여 소켓에 연결 시킴 ( 윈도 메세지로 처리됨 )
int smWINSOCK::mesAccept( WPARAM wParam , LPARAM lParam )
{
	
	HWND hWnd = hMsgWnd;

	if (WSAGETSELECTERROR( lParam ) == 0) {   /* Success */
	    /*
	    *   Accept the incoming connection.
	    */
	    acc_sin_len = sizeof( acc_sin );
	    sock = accept( (SOCKET)wParam,(struct sockaddr FAR *) &acc_sin, (int FAR *) &acc_sin_len );

	    if (sock == INVALID_SOCKET) {
			//sprintf(szBuff, "%d is the error", WSAGetLastError());
			//WinPrint( hWnd , szBuff );
			sock = 0;
	        return -1;
		}
         
		/*
		*   Send main window a WSA_READ when either data is pending on
		*   the socket (FD_READ) or the connection is closed (FD_CLOSE)
		*/
		if ((status = smSelectSocketMessages( sock, hWnd, WSA_READ, FD_READ | FD_WRITE | FD_CLOSE )) == SOCKET_ERROR) {
			//wsprintf(szBuff, "%d (0x%x)", status, status);
		    //MessageBox( hWnd, "Error on WSAAsyncSelect()", szBuff, MB_OK);
		    closesocket( sock );
			sock = 0;
			return -3;
		}

		Priston::Platform::FormatIPv4( acc_sin.sin_addr.S_un.S_addr , szIPAddr );
		ConnectDirection = FALSE;			//연결 받음
		ConnectionSerial = ++smConnectionSerial;

		ClearPacketSendQue( this );
		WaitReadMessage = 0;
		PostReadMessage = 0;
		RecvPacketCount = 0;		//받은 패킷 카운터
		SendPacketCount = 0;		//보낸 패킷 카운터
		RecvPacketErrorCount = 0;	//받은 패킷 오류
		SendPacketErrorCount = 0;	//보낸 패킷 에러
		RecvPopCount = 0;			//강제로 받기 시도 카운트
		RecvPopErrorCount = 0;		//강제로 받기 시도 실패 카운트
		dwLastRecvTime = GetCurrentTime();				//마지막 수신 시간
		dwDeadLockTime = dwLastRecvTime;

		EncPacketSendCount = 0x0010;		//보낸 암호패킷 카운터
		EncPacketRecvCount = 0;				//받은 암호 패킷 카운터
		EncRecvPacketCnt = 0;				//받은 패킷 기억 카운터

		dwEncPacketCode = smTRANSCODE_ENCODE_PACKET;

#ifdef _PACKET_PASS_XOR
		bEncXor = _PACKET_PASS_XOR;
		bDecXor = _PACKET_PASS_XOR;
#else
		bEncXor = 0;
		bDecXor = 0;
#endif

		CreateTransThread( TRANSMODE_DUAL );

		ConnectPlayer( MyPoint );

		int sockBufferSize;
		//int sockOptSize;

		sockBufferSize = 65536;

		setsockopt( sock , SOL_SOCKET , SO_RCVBUF , (char *)&sockBufferSize , sizeof(sockBufferSize));
		setsockopt( sock , SOL_SOCKET , SO_SNDBUF , (char *)&sockBufferSize , sizeof(sockBufferSize));
		SetNoDelay( sock );

		return TRUE;

	}
	else 
	{
         //MessageBox(hWnd, "accept()", "Error occured!", MB_OK);
         /*
         *   Cancel any further notifications.
         */
         //WSAAsyncSelect( sock, hWnd, 0, 0);
         //SetWindowText( hWnd, "Async Listen call canceled");
		 return -2;
    }
	
	return TRUE;
}

//소켓을 재연결 시킨다
int smWINSOCK::ReconnectSock()
{
	SOCKADDR_IN dest_sin;
	SOCKET	msock;
	int status;

	if ( !sock ) return FALSE;

	closesocket( sock );
	sock = 0;
	Sleep(100);

	msock = socket( AF_INET, SOCK_STREAM, 0);
	if (msock == INVALID_SOCKET) {
        return FALSE;
	}

    dest_sin.sin_family = AF_INET ;
	dest_sin.sin_addr.S_un.S_addr = Priston::Platform::IPv4AddressOrNone( szIPAddr );
	dest_sin.sin_port = htons((u_short) dwPort ) ;

	if (connect( msock, (PSOCKADDR) &dest_sin, sizeof( dest_sin)) ==SOCKET_ERROR) {
		closesocket( msock );
		CloseSocket();
		return FALSE;
	}

	ConnectDirection = TRUE;			//연결함

	status = smSelectSocketMessages( msock, hMsgWnd, WSA_READ, FD_READ | FD_WRITE | FD_CLOSE );
	if ( status==SOCKET_ERROR ) {
		closesocket( msock );
		CloseSocket();
		return FALSE;
	}

	sock = msock;
	ConnectionSerial = ++smConnectionSerial;
	acc_sin.sin_addr.S_un.S_addr = Priston::Platform::IPv4AddressOrNone( szIPAddr );

	ClearPacketSendQue( this );
	WaitReadMessage = 0;
	PostReadMessage = 0;
	RecvPacketCount = 0;		//받은 패킷 카운터
	SendPacketCount = 0;		//보낸 패킷 카운터
	RecvPacketErrorCount = 0;	//받은 패킷 오류
	SendPacketErrorCount = 0;	//보낸 패킷 에러
	RecvPopCount = 0;			//강제로 받기 시도 카운트
	RecvPopErrorCount = 0;		//강제로 받기 시도 실패 카운트
	dwLastRecvTime = GetCurrentTime();			//마지막 수신 시간
	dwDeadLockTime = dwLastRecvTime;

	EncPacketSendCount = 0x0010;		//보낸 암호패킷 카운터
	EncPacketRecvCount = 0;				//받은 암호 패킷 카운터
	EncRecvPacketCnt = 0;				//받은 패킷 기억 카운터
	
	return TRUE;
}

//소켓을 연결 시킨다
SOCKET smConnectTcp( const char *szIP , WORD port )
{
	const SOCKET msock = socket( AF_INET, SOCK_STREAM, 0);
	if ( msock==INVALID_SOCKET )
		return INVALID_SOCKET;

	SOCKADDR_IN dest_sin = {};
	dest_sin.sin_family = AF_INET;
	dest_sin.sin_addr.S_un.S_addr = Priston::Platform::IPv4AddressOrNone( szIP );
	dest_sin.sin_port = htons( (u_short)port );

	if ( connect( msock, (PSOCKADDR) &dest_sin, sizeof( dest_sin ) )==SOCKET_ERROR ) {
		closesocket( msock );
		return INVALID_SOCKET;
	}
	return msock;
}

int smWINSOCK::ConnectSock( char *szIP , WORD port )
{
	const SOCKET msock = smConnectTcp( szIP , port );
	if ( msock==INVALID_SOCKET )
		return FALSE;
	return AttachSock( msock , szIP , port );
}

int smWINSOCK::AttachSock( SOCKET connected , const char *szIP , WORD port )
{
	if ( smSelectSocketMessages( connected, hMsgWnd, WSA_READ, FD_READ | FD_WRITE | FD_CLOSE )==SOCKET_ERROR ) {
		closesocket( connected );
		return FALSE;
	}


	Priston::Text::Copy( szIPAddr , szIP );
	ConnectDirection = TRUE;			//연결함
	dwPort = port;


	sock = connected;
	acc_sin.sin_addr.S_un.S_addr = Priston::Platform::IPv4AddressOrNone( szIP );

	ClearPacketSendQue( this );
	WaitReadMessage = 0;
	PostReadMessage = 0;
	RecvPacketCount = 0;		//받은 패킷 카운터
	SendPacketCount = 0;		//보낸 패킷 카운터
	RecvPacketErrorCount = 0;	//받은 패킷 오류
	SendPacketErrorCount = 0;	//보낸 패킷 에러
	RecvPopCount = 0;			//강제로 받기 시도 카운트
	RecvPopErrorCount = 0;		//강제로 받기 시도 실패 카운트
	dwLastRecvTime = GetCurrentTime();			//마지막 수신 시간
	dwDeadLockTime = dwLastRecvTime;

	EncPacketSendCount = 0x0010;		//보낸 암호패킷 카운터
	EncPacketRecvCount = 0;				//받은 암호 패킷 카운터
	EncRecvPacketCnt = 0;				//받은 패킷 기억 카운터


	dwEncPacketCode = smTRANSCODE_ENCODE_PACKET;

#ifdef _PACKET_PASS_XOR
	bEncXor = _PACKET_PASS_XOR;
	bDecXor = _PACKET_PASS_XOR;
#else
	bEncXor = 0;
	bDecXor = 0;
#endif

	ConnectionSerial = ++smConnectionSerial;
	CreateTransThread( TRANSMODE_DUAL );

	int sockBufferSizeRecv;
	int sockBufferSizeSend;
	//int sockOptSize;
#ifdef _W_SERVER
	sockBufferSizeRecv = 65536;
	sockBufferSizeSend = 65536;
#else
	sockBufferSizeRecv = 16384;
	sockBufferSizeSend = 32768;
#endif
	setsockopt( sock , SOL_SOCKET , SO_RCVBUF , (char *)&sockBufferSizeRecv , sizeof(sockBufferSizeRecv));
	setsockopt( sock , SOL_SOCKET , SO_SNDBUF , (char *)&sockBufferSizeSend , sizeof(sockBufferSizeSend));
	SetNoDelay( sock );

/*
	getsockopt( sock , SOL_SOCKET , SO_RCVBUF , (char *)&sockBufferSize , &sockBuffLen );
	getsockopt( sock , SOL_SOCKET , SO_SNDBUF , (char *)&sockBufferSize , &sockBuffLen );
*/

/*
	sockOptSize = sizeof( sockBufferSize );
	sockOptSize = getsockopt( sock , SOL_SOCKET , SO_SNDBUF , (char *)&sockBufferSize , &sockOptSize );
*/

	return TRUE;
}

int smWINSOCK::CloseSocket()
{
	DWORD	dwExitCode;

	DisconnectPlayer( MyPoint );


//		if ( smSendState.Sleep==TRUE && smSendState.Sucess==FALSE )

	if ( !smTransThreadMode ) {
		smSendState.dwExitThread = TRUE;
		WakeWorker( &smSendState );

		smRecvState.dwExitThread = TRUE;
		WakeWorker( &smRecvState );

		//hSendThread 종료 대기
		WaitForSingleObject( hSendThread , 500 );
		GetExitCodeThread( hSendThread , &dwExitCode );

		if ( dwExitCode==STILL_ACTIVE ) {
			smSendState.dwExitThread = TRUE;
			WakeWorker( &smSendState );

			WaitForSingleObject( hSendThread , 500 );
			GetExitCodeThread( hSendThread , &dwExitCode );

			if ( dwExitCode==STILL_ACTIVE ) {
				TerminateThread( hSendThread , 1 );
			}
		}

		//hRecvThread 종료 대기
		WaitForSingleObject( hRecvThread , 500 );
		GetExitCodeThread( hRecvThread , &dwExitCode );

		if ( dwExitCode==STILL_ACTIVE ) {
			smRecvState.dwExitThread = TRUE;
			WakeWorker( &smRecvState );

			WaitForSingleObject( hRecvThread , 500 );
			GetExitCodeThread( hRecvThread , &dwExitCode );

			if ( dwExitCode==STILL_ACTIVE ) {
				TerminateThread( hRecvThread , 1 );
			}
		}
	}
	else {
		ClearTransQueSocket( MyPoint );
	}
 
	ClearPacketSendQue( this );

	if ( sock ) closesocket( sock );
	sock = 0;
	ExtData1 = 0;
	smRecvState.Sock = 0;
	smSendState.Sock = 0;


	//TerminateThread( hSendThread , 1 );
	//TerminateThread( hRecvThread , 1 );

	return TRUE;
}

int smWINSOCK::mesReceve( LPARAM lParam )
{
	HWND	hWnd = hMsgWnd;

	switch ( WSAGETSELECTEVENT(lParam) )
	{

	case FD_READ:
		smRecvState.NewData ++;

		if ( !smTransThreadMode ) { 
/*
			if ( !smRecvState.Sleep ) {
				WaitReadMessage++;
				PostReadMessage++;
			}
			else {
				dwRecvSusCount = WakeWorker( &smRecvState );
			}
*/
			if ( !smTransTurbRcvMode ) WaitReadMessage++;
			PostReadMessage++;
			dwRecvSusCount = WakeWorker( &smRecvState );

		}
		else {
			RecvThreadRoute( MyPoint );
/*
			if ( lpsmSendRoute ) 
				WakeWorker( lpsmSendRoute );
			else {
				if ( !RecvThreadRoute( MyPoint ) ) {
					//쓰레드 로스 처리 추후 필요 예상
				}
			}
*/
		}

		break;

	case FD_WRITE:
		if ( smTransThreadMode && lpsmSendRoute && smSendState.Sucess==FALSE ) {
			WakeWorker( lpsmSendRoute );
		}

		if ( !smTransThreadMode && smSendState.Sucess==FALSE ) {
#ifdef _WIN32
			if ( smSendState.Sleep==TRUE && hSendThread ) WakeWorker( &smSendState );
#else
			// The portable thread API retains this wake if FD_WRITE arrives just
			// before the sender publishes its sleeping state.
			if ( hSendThread ) WakeWorker( &smSendState );
#endif
		}

		smSendState.SendReady = TRUE;
		break;

	case FD_CLOSE:
		// The packets that arrived before the close are handled while the connection is still open.
		if ( smLastDispatch ) smDispatchReceived( smLastDispatch );
		if ( sock ) CloseSocket();
		break;
	}

	return TRUE;
}

extern char *szNetLogFile;
extern FILE *fpNetLog;

int smWINSOCK::Send( char *SendData , int len , int ImpMode )
{
	if ( !SendData || len<=0 || len>smSOCKBUFF_SIZE || !sock )
		return FALSE;

//	if ( smSendState.SendReady==TRUE && smSendState.Sucess==TRUE ) {

/*
	if ( fpNetLog ) {
		char szLogMsg[128];
		wsprintf( szLogMsg , "Send %x %d\r\n" , ((DWORD *)SendData)[1] , len );
		fwrite( szLogMsg , lstrlen( szLogMsg ) , 1, fpNetLog);
	}
*/

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSendingSection );

	if ( smSendState.Sucess==TRUE && !PacketSendQueCnt ) {

		memcpy( smSendState.Buff , SendData , len );
		smSendState.BuffCnt = len;
		smSendState.Sucess = FALSE;
		smSendState.NewData = TRUE;
		//크리티칼 섹션 해제
		LeaveCriticalSection( &cSendingSection );


		if ( smTransThreadMode ) {
			SendThreadRoute( MyPoint );
			/*
			if ( !SendThreadRoute( MyPoint ) ) {
				return FALSE;
			}
			*/
		}
		else {
			WakeWorker( &smSendState );
		}

		return TRUE;
	}
	else {
		if ( smTransThreadMode ) {
			if ( lpsmSendRoute && lpsmSendRoute->Sleep ) {
				WakeWorker( lpsmSendRoute );
			}
		}
		else {
			if ( smSendState.Sleep ) {
				WakeWorker( &smSendState );
			}
		}
	}


	// The buffer is busy: an important packet waits behind the ones queued, the rest is dropped as before.
	const int queued = ImpMode ? QueuePendingSend( this , SendData , len ) : FALSE;
	LeaveCriticalSection( &cSendingSection );
	return queued;
}

//패킷을 암호화 하여 보냄
int smWINSOCK::Send2( char *SendData , int len , int ImpMode )
{

#ifdef	__W_SERVER
	return Send( SendData , len , ImpMode );
#else

	char EncData[smSOCKBUFF_SIZE];
	DWORD dwKey;

	if ( len<(smSOCKBUFF_SIZE-16) ) {

		dwKey = ((acc_sin.sin_addr.S_un.S_addr)<<8)&0xFFFF;
		dwKey |= rand()%255;

		dwKey |= dwEncPacketCode;
		//패킷을 암호화 한다
		EncodePacket2( dwKey , EncPacketSendCount , (BYTE *)SendData , (BYTE *)EncData , bEncXor );

		//Send( EncData , len+8 , ImpMode );			//테스트 하기위함
		const int result = Send( EncData , len+8 , ImpMode );
		if ( result ) EncPacketSendCount++;
		return result;
	}
	else {
		return Send( SendData , len , ImpMode );
	}
	return FALSE;
#endif

}

//패킷을 암호화 하여 보냄
int smWINSOCK::Send3( char *SendData , int len , int ImpMode )
{
#ifdef	__W_SERVER
	return Send( SendData , len , ImpMode );
#else

	char EncData[smSOCKBUFF_SIZE];
	DWORD dwKey;

	if ( len<(smSOCKBUFF_SIZE-16) ) {

		dwKey = ((acc_sin.sin_addr.S_un.S_addr)<<8)&0xFFFF;
		dwKey |= rand()%255;
		dwKey |= smTRANSCODE_ENCODE_PACKET;
		//패킷을 암호화 한다

		EncodePacket( dwKey , EncPacketSendCount , (BYTE *)SendData , (BYTE *)EncData );
		//Send( EncData , len+8 , ImpMode );			//테스트 하기위함
		const int result = Send( EncData , len+8 , ImpMode );
		if ( result ) EncPacketSendCount++;
		return result;
	}
	else {
		return Send( SendData , len , ImpMode );
	}
	return FALSE;
#endif

}

//최근 패킷과 겹쳐지는지 확인
int	smWINSOCK::CheckEncRecvPacket( int RecvCount )
{
	int cnt;
	int mCnt;

	for( cnt=EncRecvPacketCnt-ENC_PACKET_REC_MAX;cnt<EncRecvPacketCnt;cnt++ ) {
		if ( cnt>=0 ) {
			mCnt = cnt&ENC_PACKET_REC_MASK;
			if ( EncRecvPackets[mCnt]==RecvCount ) {
				return TRUE;
			}
		}
	}

	return FALSE;
}

//최근 패킷번호 기록
int	smWINSOCK::PushEncRecvPacket( int RecvCount )
{
	int mCnt;

	mCnt = EncRecvPacketCnt&ENC_PACKET_REC_MASK;
	EncRecvPackets[mCnt]=RecvCount;
	EncRecvPacketCnt++;

	if ( EncPacketRecvCount<RecvCount ) 
		EncPacketRecvCount = RecvCount;

	return EncRecvPacketCnt;
}


struct smPLAYDATA {
	int	size;
	int code;

	int x,y,z;
	int ax,ay,az;

	int	frame;
};

//Main Msg Recv
DWORD WINAPI smWinsockRecvThreadProc( void *pInfo )
{
	smTHREADSOCK *SockInfo;
	int len;
	char szBuff[smSOCKBUFF_SIZE];
	char *Buff;
	int RecvLen;
	int BuffCnt;
	int BuffSize;
	int RecvCode;
	int	BuffOver;
	DWORD dwRcvSize;

	SockInfo = (smTHREADSOCK *) pInfo;
	RecvLen = 0;
	BuffCnt = 0;
	BuffOver = 0;
	BuffSize = smSOCKBUFF_SIZE;

	SockInfo->Sucess = FALSE;
	SockInfo->dwExitThread = FALSE;

	while(1)
	{
			if ( SockInfo->dwExitThread )
			{
				//쓰레드 종료
				ExitThread( TRUE );
				return TRUE;
			}

			if ( SockInfo->NewData==0 && !BuffOver )
			{
				SockInfo->Sleep = TRUE;

				if ( smTransTurbRcvMode )
				{
					Sleep(smTransTurbRcvMode);
				}
				else
					SleepWorker( SockInfo , kReceiveRecheck );

				SockInfo->Sleep = FALSE;
			}

			if ( SockInfo->dwExitThread )
			{
				//쓰레드 종료
				ExitThread( TRUE );
				return TRUE;
			}

			dwRcvSize = 0;
			ioctlsocket( SockInfo->Sock , FIONREAD , &dwRcvSize );
			if ( dwRcvSize<=0 )
			{
				SockInfo->NewData = 0;
				BuffOver = 0;
				SockInfo->smMySock->WaitReadMessage = 0;
				continue;
			}


			BuffOver = 0;

			if ( SockInfo->smMySock && SockInfo->smMySock->PostReadMessage>0 ) 
			{
				SockInfo->smMySock->PostReadMessage--;
				BuffOver ++;
			}

			Buff = szBuff + BuffCnt;
			BuffSize = smSOCKBUFF_SIZE - BuffCnt;

			len = recv( SockInfo->Sock , Buff , BuffSize , 0 );

			if ( len>0 ) {
				if ( BuffSize<=len ) smRcvBuffOverCount ++;
				BuffOver ++;
			}

/*
			if ( (BuffSize<=len ) {
				smRcvBuffOverCount ++;
				BuffOver ++;
			}
*/

			if ( BuffCnt<WireFrameHeaderSize ) RecvLen = smSOCKBUFF_SIZE-32;

			if ( BuffCnt<WireFrameHeaderSize && (BuffCnt+len)>=WireFrameHeaderSize ) {
				ReadWireFrameHeader(szBuff, BuffCnt + len, RecvLen, RecvCode);
			}

			if ( len>0 ) {
				SockInfo->smMySock->RecvPacketCount++;		//받은 패킷 카운터

				BuffCnt += len;
				SockInfo->NewData--;

/*
				BuffSize = smSOCKBUFF_SIZE - BuffCnt;

				if ( BuffSize <= 0 )  {
					BuffSize = 0;
				}
*/
			}
			else 
			{
				if ( SockInfo->smMySock->WaitReadMessage>0 )
					SockInfo->smMySock->RecvPopErrorCount++;		//강제 받기 시도 오류 기록
				else
					SockInfo->smMySock->RecvPacketErrorCount++;		//받기 시도 오류 기록

				if ( ReceiveEnded( len ) ) {
					SockInfo->smMySock->WaitReadMessage = -1;
					PostSocketClosed( SockInfo->smMySock );
				}
				else
					SockInfo->smMySock->WaitReadMessage = 0;

				SockInfo->NewData = 0;

#ifdef _DEBUG_SOCKET
				if (smConfig.DebugMode)
				{
					char TempBuff[128];
					std::snprintf(TempBuff, Priston::Text::Capacity(TempBuff), "Recv %d is the error", WSAGetLastError());
					Utils_Log(LOG_DEBUG, TempBuff, "Recv %d is the error", WSAGetLastError());
					//AddChatBuff(TempBuff);
				}
#endif

				continue;
			}

			if (BuffCnt > smSOCKBUFF_SIZE || RecvLen < 0 || RecvLen > smSOCKBUFF_SIZE)
			{
				SockInfo->smMySock->RecvPacketErrorCount++;
				SockInfo->smMySock->WaitReadMessage = -1;
				PostSocketClosed( SockInfo->smMySock );
				ExitThread(FALSE);
				return FALSE;
			}

			while(1) 
			{
				if (RecvLen <= 0)
					break;
				if ( BuffCnt>=RecvLen ) {
					QueueReceived( SockInfo , szBuff , RecvLen , RecvCode );

					if ( RecvLen<BuffCnt ) {
						BuffCnt -= RecvLen;
						memmove( szBuff , szBuff+RecvLen , BuffCnt );
						if ( BuffCnt>=WireFrameHeaderSize ) {
							ReadWireFrameHeader(szBuff, BuffCnt, RecvLen, RecvCode);
							BuffSize = smSOCKBUFF_SIZE - BuffCnt;
						}
						else{
							RecvLen = 0;
							RecvCode = 0;
							break;
						}
					}
					else {
						RecvLen = 0;
						BuffCnt = 0;

						if ( SockInfo->smMySock->WaitReadMessage>0 ) {
							SockInfo->NewData = TRUE;
							SockInfo->smMySock->WaitReadMessage --;
							break;
						}
						break;
					}
				}
				else
					break;
			}

	}

	ExitThread( TRUE );
	return TRUE;
}

DWORD WINAPI smWinsockSendThreadProc( void *pInfo )
{
	smTHREADSOCK *SockInfo;
	char *szBuff;//[smSOCKBUFF_SIZE];
	int BuffCnt;
	int stats;
	int BuffLen = 0;


	SockInfo = (smTHREADSOCK *) pInfo;
	SockInfo->dwExitThread = FALSE;

	while(1)
	{
			if ( SockInfo->dwExitThread )
			{
				//쓰레드 종료
				ExitThread( TRUE );
				return TRUE;
			}

			// A buffer partly sent keeps the thread sending: it sleeps only with nothing left to send.
			if ( SockInfo->NewData==FALSE && BuffLen<=0 )
			{
				SockInfo->Sleep = TRUE;
				SleepWorker( SockInfo );
				SockInfo->Sleep = FALSE;
			}

			if ( SockInfo->dwExitThread )
			{
				//쓰레드 종료
				ExitThread( TRUE );
				return TRUE;
			}

			if ( SockInfo->NewData==FALSE && BuffLen<=0 )
				continue;

			if ( SockInfo->NewData ) {
				BuffLen = SockInfo->BuffCnt;
				BuffCnt = 0;
				SockInfo->NewData = FALSE;
			}

			szBuff = SockInfo->Buff + BuffCnt;

			stats = send( SockInfo->Sock , szBuff , BuffLen , 0 );

			if ( stats != SOCKET_ERROR ) {
				SockInfo->smMySock->SendPacketCount++;		//보낸 패킷 카운터

				if ( stats!=BuffLen ) {
					stats = stats;
				}

				BuffCnt +=stats;
				BuffLen -=stats;
				if ( BuffLen <= 0 ) {
					//쓰레드에서 보내기 성공
					SucessPacketSending( SockInfo );
//					SendMessage( hMsgWnd , SWM_SENDSUCCESS , (WPARAM)SockInfo , 0 );
				}
			}
			else {
				SockInfo->smMySock->SendPacketErrorCount++;		//보낸 패킷 카운터
				// A full socket buffer, or an error the receive side will close the socket for: try again shortly.
					Sleep( 1 );
#ifdef _DEBUG_SOCKET
				if (smConfig.DebugMode) {
					char TempBuff[128];
					std::snprintf(TempBuff, Priston::Text::Capacity(TempBuff), "Send %d is the error", WSAGetLastError());
					AddChatBuff(TempBuff);
				}
#endif
			}
	}

	ExitThread( TRUE );
	return TRUE;
}


//ID 인증및 설정
int smWINSOCK::CreateTransThread( int Mode )
{
	DWORD dwRecvMsgId;
	DWORD dwSendMsgId;

	hRecvThread = 0;
	hSendThread = 0;

	smRecvState.Sock = sock;
	smSendState.Sock = sock;

	smSendState.Sucess = TRUE;
	smSendState.SendReady = TRUE;
	smSendState.Sleep = FALSE;


	if ( !smTransThreadMode ) {

		if ( Mode&TRANSMODE_RECV ) {
			hRecvThread = CreateThread( NULL , 0, smWinsockRecvThreadProc , &smRecvState , 0, &dwRecvMsgId );
			SetThreadPriority( hRecvThread , THREAD_PRIORITY_ABOVE_NORMAL );
		}
		if ( Mode&TRANSMODE_SEND ) {
			hSendThread = CreateThread( NULL , 0, smWinsockSendThreadProc , &smSendState , 0, &dwSendMsgId );
			SetThreadPriority( hSendThread , THREAD_PRIORITY_ABOVE_NORMAL );
		}

	}

	ExtData1 = 0;
	ExtData2 = 0;
	ExtData3 = 0;
	ExtData4 = 0;

	return TRUE;
}







//게임 소켓 초기화
void InitGameSocket( int ThreadMode )
{
	int cnt;
	WSADATA WSAData;
	char szTemp[80];
	int status;

	//메세지 받는 윈도 설정
	hMsgWnd = hwnd;

	if ((status = WSAStartup(MAKEWORD(1,1), &WSAData)) != 0) {
		std::snprintf(szTemp, Priston::Text::Capacity(szTemp), "%d is the err", status);
		MessageBox( hMsgWnd, szTemp, "Error", MB_OK);
	}

	for(cnt=0;cnt<CONNECTMAX;cnt++) {
		smWSock[cnt].sock = 0;
		smWSock[cnt].MyPoint = &smWSock[cnt];
		smWSock[cnt].MyNum = cnt;
		smWSock[cnt].smRecvState.smMySock = &smWSock[cnt];
		smWSock[cnt].smSendState.smMySock = &smWSock[cnt];
		smWSock[cnt].lpsmRecvRoute = 0;
		smWSock[cnt].lpsmSendRoute = 0;
	}

	if ( ThreadMode ) {
		smTransThreadMode = ThreadMode;
		InitTransThread();
	}
	else {
		smTransThreadMode = 0;
	}

	//크리티칼 섹션 초기화
	InitializeCriticalSection( &cSocketSection );
	//크리티칼 섹션 초기화
	InitializeCriticalSection( &cSendingSection );


}


//소켓을 연결 시킨다
smWINSOCK *smConnectSock( char *szIP , WORD port )
{
	int cnt;
	smWINSOCK *lpsmSock = 0;


	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	if ( smTransThreadMode ) {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock==0 && !smWSock[cnt].lpsmRecvRoute && !smWSock[cnt].lpsmSendRoute) {
				if ( smWSock[cnt].ConnectSock( szIP, port )!=FALSE )
					lpsmSock = &smWSock[cnt];
				break;
			}
		}
	}
	else {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock==0 ) {
				if ( smWSock[cnt].ConnectSock( szIP, port )!=FALSE )
					lpsmSock = &smWSock[cnt];
				break;
			}
		}
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return lpsmSock;
}

//소켓을 연결 시킨다 ( 크리티컬 없음 )
smWINSOCK *smConnectSock3( char *szIP , WORD port )
{
	int cnt;
	smWINSOCK *lpsmSock = 0;


	if ( smTransThreadMode ) {
		for(cnt=CONNECTMAX-1;cnt>=0;cnt--) {
			if ( smWSock[cnt].sock==0 && !smWSock[cnt].lpsmRecvRoute && !smWSock[cnt].lpsmSendRoute) {
				if ( smWSock[cnt].ConnectSock( szIP, port )!=FALSE )
					lpsmSock = &smWSock[cnt];
				break;
			}
		}
	}
	else {
		for(cnt=CONNECTMAX-1;cnt>=0;cnt--) {
			if ( smWSock[cnt].sock==0 ) {
				if ( smWSock[cnt].ConnectSock( szIP, port )!=FALSE )
					lpsmSock = &smWSock[cnt];
				break;
			}
		}
	}

	return lpsmSock;
}

smWINSOCK *smAttachSock( SOCKET connected , const char *szIP , WORD port )
{
	smWINSOCK *lpsmSock = 0;

	EnterCriticalSection( &cSocketSection );

	for( int cnt=0;cnt<CONNECTMAX;cnt++ ) {
		if ( smWSock[cnt].sock==0 &&
			( !smTransThreadMode || (!smWSock[cnt].lpsmRecvRoute && !smWSock[cnt].lpsmSendRoute) ) ) {
			if ( smWSock[cnt].AttachSock( connected , szIP , port )!=FALSE )
				lpsmSock = &smWSock[cnt];
			connected = INVALID_SOCKET;
			break;
		}
	}
	if ( connected!=INVALID_SOCKET )
		closesocket( connected );

	LeaveCriticalSection( &cSocketSection );

	return lpsmSock;
}


static int MsgRetryCount = 0;

int smCheckWaitMessage( smWINSOCK *lpsmSock )
{

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	if ( lpsmSock && lpsmSock->WaitReadMessage>0 && lpsmSock->smRecvState.Sleep ) {
		lpsmSock->WaitReadMessage--;
		lpsmSock->mesReceve( FD_READ );
		lpsmSock->RecvPopCount ++;
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return TRUE;
}

//대지중인 메세지가 있는지 확인하여 처리한다
int smCheckWaitMessage()
{
	int cnt;
	int MsgCnt;


	MsgCnt = 0;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	if ( smTransThreadMode ) {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock ) {
				if ( smWSock[cnt].WaitReadMessage>0 ) {
					//if ( !smWSock[cnt].lpsmRecvRoute ) {
						//PostMessage( hwnd , WSA_READ , smWSock[cnt].sock , 1 );
						smWSock[cnt].WaitReadMessage--;
						smWSock[cnt].mesReceve( 1 );
						smWSock[cnt].RecvPopCount ++;

						MsgRetryCount++;
						MsgCnt++;
					//}
					//else {
					//	if ( smWSock[cnt].lpsmRecvRoute->Sleep )
					//		ResumeThread( smWSock[cnt].lpsmRecvRoute->hThread );
					//}
				}

				//보내기 큐에 걸려있는 데이타 전송
				if ( smWSock[cnt].PacketSendQueCnt && !smWSock[cnt].lpsmSendRoute ) {
					StartPendingSends( &smWSock[cnt] , false );
				}

				//보내기 오류 재시도
				if ( !smWSock[cnt].smSendState.Sucess ) {
					if ( smWSock[cnt].lpsmSendRoute && smWSock[cnt].lpsmSendRoute->Sleep ) {
						WakeWorker( smWSock[cnt].lpsmSendRoute );
					}
				}

			}
		}
	}
	else {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock ) {
				if ( smWSock[cnt].WaitReadMessage>0 && smWSock[cnt].smRecvState.Sleep ) {
					//PostMessage( hwnd , WSA_READ , smWSock[cnt].sock , 1 );
					smWSock[cnt].WaitReadMessage--;
					smWSock[cnt].mesReceve( 1 );
					smWSock[cnt].RecvPopCount ++;

					// A sleeping receive worker is retried here; this is not a
					// confirmed network timeout. Keep retry counters, not chat spam.
					MsgRetryCount++;
					MsgCnt++;
				}

				//보내기 큐에 걸려있는 데이타 전송
				if ( smWSock[cnt].PacketSendQueCnt && smWSock[cnt].smSendState.Sleep ) {
					StartPendingSends( &smWSock[cnt] , false );
				}

				//보내기 오류 재시도
				if ( !smWSock[cnt].smSendState.Sucess ) {
					if ( smWSock[cnt].smSendState.Sleep ) {
						WakeWorker( &smWSock[cnt].smSendState );
					}
				}

			}
		}
	}
	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return MsgCnt;
}


//소켓을 끈고 다시 연결 시킨다
int smReconnectSock( smWINSOCK *lpsmSock )
{
	int res;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	res = lpsmSock->ReconnectSock();

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return res;
}


//소켓을 연결 시킨다 ( IP를 확인하여 기존의 같은 IP가 존재하면 기존 IP 접속 불가 )
smWINSOCK *smConnectSock2( char *szIP , WORD port )
{
	int cnt;
	smWINSOCK *lpsmSock = 0;
	smWINSOCK *lpFindsmSock;
	DWORD	dwIP;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	dwIP = Priston::Platform::IPv4AddressOrNone( szIP );
	lpFindsmSock = smFindSocket2( dwIP );

	if ( !lpsmSock ) {
		if ( smTransThreadMode ) {
			for(cnt=0;cnt<CONNECTMAX;cnt++) {
				if ( smWSock[cnt].sock==0 && !smWSock[cnt].lpsmRecvRoute && !smWSock[cnt].lpsmSendRoute) {
					lpsmSock = &smWSock[cnt];
				}
			}
		}
		else {
			for(cnt=0;cnt<CONNECTMAX;cnt++) {
				if ( smWSock[cnt].sock==0 ) {
					if ( smWSock[cnt].ConnectSock( szIP, port )!=FALSE )
						lpsmSock = &smWSock[cnt];
					break;
				}
			}
		}
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return lpsmSock;
}


//문자열 IP로 소켓을 찾음
smWINSOCK *smFindSocket( char *szIP )
{
	int cnt;

	for(cnt=0;cnt<CONNECTMAX;cnt++) {
		if ( smWSock[cnt].sock && lstrcmpi( smWSock[cnt].szIPAddr , szIP )==0 )
			return &smWSock[cnt];
	}

	return NULL;
}

//32비트 IP로 소켓을 찾음
smWINSOCK *smFindSocket2( DWORD dwIP )
{
	int cnt;

	for(cnt=0;cnt<CONNECTMAX;cnt++) {
		if ( smWSock[cnt].sock && smWSock[cnt].acc_sin.sin_addr.S_un.S_addr==dwIP)
			return &smWSock[cnt];
	}

	return NULL;
}



int WSAMessage_Accept( WPARAM wParam , LPARAM lParam )
{
	int cnt;
	int Result;

	Result = FALSE;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	if ( smTransThreadMode ) {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock==0 && !smWSock[cnt].lpsmRecvRoute && !smWSock[cnt].lpsmSendRoute) {
				Result = smWSock[cnt].mesAccept( wParam, lParam );
				break;
			}
		}
	}
	else {
		for(cnt=0;cnt<CONNECTMAX;cnt++) {
			if ( smWSock[cnt].sock==0 ) {
				Result = smWSock[cnt].mesAccept( wParam, lParam );
				break;
			}
		}
	}

	if ( Result==FALSE ) {
		SOCKADDR_IN acc_sin;    /* Accept socket address - internet style */
		int acc_sin_len;        /* Accept socket address length */
		SOCKET sock;

	    acc_sin_len = sizeof( acc_sin );
	    sock = accept( static_cast<SOCKET>(wParam),(struct sockaddr FAR *) &acc_sin, (int FAR *) &acc_sin_len );

		//if ((status = WSAAsyncSelect( sock, hWnd, WSA_READ, FD_READ | FD_WRITE | FD_CLOSE )) > 0) {
		if ( sock!=INVALID_SOCKET ) closesocket( sock );
	}


	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );
/*
	if ( Result ) {
		ConnectPlayer( &smWSock[cnt] );
	}
*/
	return Result;
}

//소켓용 크리티칼 섹션 선언
void smEnterCSectionSocket()
{
	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );
}

//소켓용 크리티칼 섹션 해제
void smLeaveCSectionSocket()
{
	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );
}

int WSAMessage_Read( WPARAM wParam , LPARAM lParam )
{
	int cnt;
	int Result;
	
	Result = FALSE;

	//크리티칼 섹션 선언
	EnterCriticalSection( &cSocketSection );

	for(cnt=0;cnt<CONNECTMAX;cnt++) {
		if ( smWSock[cnt].sock==static_cast<SOCKET>(wParam) &&
			(WSAGETSELECTEVENT(lParam)==FD_CLOSE || smWSock[cnt].WaitReadMessage>=0) ) {
			Result = smWSock[cnt].mesReceve( lParam );
			break;
		}
	}

	//크리티칼 섹션 해제
	LeaveCriticalSection( &cSocketSection );

	return Result;	
}

int WSAMessage_Closed( WPARAM wParam , LPARAM lParam )
{
	const auto first = reinterpret_cast<std::uintptr_t>( &smWSock[0] );
	const auto address = static_cast<std::uintptr_t>( wParam );
	if ( address<first || address>=first+sizeof(smWSock) || (address-first)%sizeof(smWINSOCK) )
		return FALSE;

	int Result = FALSE;
	smWINSOCK &connection = smWSock[(address-first)/sizeof(smWINSOCK)];

	EnterCriticalSection( &cSocketSection );
	if ( connection.sock && connection.ConnectionSerial==static_cast<DWORD>(lParam) )
		Result = connection.mesReceve( FD_CLOSE );
	LeaveCriticalSection( &cSocketSection );

	return Result;
}



static int status;
static char szBuff[128];
static SOCKADDR_IN local_sin;  
static SOCKADDR_IN acc_sin;    
static int acc_sin_len;

//#define MAX_PENDING_CONNECTS 4  /* The backlog allowed for listen() */
#define MAX_PENDING_CONNECTS 32  /* The backlog allowed for listen() */
#define NO_FLAGS_SET         0  /* Used with recv()/send()          */
#define MY_MSG_LENGTH       80  /* msg buffer sent back and forth   */

SOCKET BindSock = INVALID_SOCKET;

u_short BindPort = 23;            /* Which tcp port are we going to use?   */

BOOL FillAddr( HWND hWnd, PSOCKADDR_IN psin, BOOL bClient );


BOOL InitBindSock( int port )
{
	HWND hWnd = hwnd;
	BindPort = static_cast<u_short>(port);
	BindSock = INVALID_SOCKET;

	SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock == INVALID_SOCKET)
	{
		const int error = WSAGetLastError();
#ifdef _WIN32
		MessageBox(hWnd, "socket() failed", "Error", MB_OK);
#else
		Priston::Platform::ReportServerListenFailure("create socket", port, error);
#endif
		return FALSE;
	}

	if(!FillAddr(hWnd, &local_sin, FALSE))
	{
		closesocket(sock);
		return FALSE;
	}

	if(bind(sock, reinterpret_cast<struct sockaddr FAR*>(&local_sin),
			sizeof(local_sin)) == SOCKET_ERROR)
	{
		const int error = WSAGetLastError();
#ifdef _WIN32
		std::snprintf(szBuff, Priston::Text::Capacity(szBuff), "%d is the error", error);
		MessageBox(hWnd, szBuff, "bind(sock) failed", MB_OK);
#else
		Priston::Platform::ReportServerListenFailure("bind", port, error);
#endif
		closesocket(sock);
		return FALSE;
	}

	if(listen(sock, MAX_PENDING_CONNECTS) < 0)
	{
		const int error = WSAGetLastError();
#ifdef _WIN32
		std::snprintf(szBuff, Priston::Text::Capacity(szBuff), "%d is the error", error);
		MessageBox(hWnd, szBuff, "listen(sock) failed", MB_OK);
#else
		Priston::Platform::ReportServerListenFailure("listen", port, error);
#endif
		closesocket(sock);
		return FALSE;
	}

	status = smSelectSocketMessages(sock, hWnd, WSA_ACCEPT, FD_ACCEPT);
	if(status == SOCKET_ERROR)
	{
		const int error = WSAGetLastError();
#ifdef _WIN32
		std::snprintf(szBuff, Priston::Text::Capacity(szBuff), "%d is the error", error);
		MessageBox(hWnd, "Error on WSAAsyncSelect()", szBuff, MB_OK);
		SetWindowText(hWnd, "Async listen cancelled");
#else
		Priston::Platform::ReportServerListenFailure("register accept event", port, error);
#endif
		closesocket(sock);
		return FALSE;
	}

	BindSock = sock;
	return TRUE;
}

void CloseBindSock()
{
	if ( BindSock!=INVALID_SOCKET ) {
		closesocket( BindSock );
		BindSock = INVALID_SOCKET;
	}
}


/****************************************************************************\
*
*    FUNCTION:  FillAddr(HWND, PSOCKADDR_IN, BOOL)
*
*    PURPOSE:  Retrieves the IP address and port number.
*
*    COMMENTS:
*        This function is called in two conditions.
*            1.) When a client is preparing to call connect(), or
*            2.) When a server host is going to call bind(), listen() and
*                accept().
*        In both situations, a SOCKADDR_IN structure is filled.
*        However, different fields are filled depending on the condition.
*
*   ASSUMPTION:
*      szBuff is a global variable that contains the remote host name or NULL
*      if local.
*      bClient determines if this is being called by a client ( will be
*         performing a connect ) or a server ( will be listening )
*
*
*\***************************************************************************/

BOOL FillAddr(
        HWND hWnd,
        PSOCKADDR_IN psin,
        BOOL bClient)
{
   DWORD dwSize;
   char szTemp[200];


   psin->sin_family = AF_INET;
   psin->sin_port = htons(BindPort);        /* Convert to network ordering */

   /*
   *   If we are setting up for a listen() call (bConnect = FALSE),
   *   fill servent with our address.
   */
   if (bClient) {
      std::uint32_t address = 0;
      if (!Priston::Platform::ResolveIPv4(szBuff, address)) {
         std::snprintf(szTemp, Priston::Text::Capacity(szTemp), "%d is the error. Make sure '%s' is listed in the hosts file.", WSAGetLastError(), szBuff);

         MessageBox(hWnd, szTemp, "gethostbyname() failed.", MB_OK);
         return FALSE;
      }
      psin->sin_addr.s_addr = address;

      }
   else { // server

      /*
      *   Retrieve my ip address.  Assuming the hosts file in
      *   in %systemroot%/system/drivers/etc/hosts contains my computer name.
      */

      dwSize = sizeof(szBuff);
      gethostname(szBuff, dwSize);

      psin->sin_addr.s_addr = INADDR_ANY;
      }

   return TRUE;
}
/*
#ifdef	_PACKET_PASS_XOR
//패킷을 암호화 한다
int	EncodePacket( DWORD dwKey , DWORD PacketCnt , BYTE *lpPacket , BYTE *lpEncBuff )
{
	int cnt;
	BYTE ch;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	WORD wTotal;

	sKey = (dwKey<<16)|(PacketCnt&0xFFFF);

	len = ((int *)lpPacket)[0];
	((int *)lpEncBuff)[0] = len+8;
	((int *)lpEncBuff)[2] = sKey;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	for( cnt=4;cnt<len;cnt++ ) {
		wTotal += lpPacket[cnt];
		ch = lpPacket[cnt] ^ ((BYTE)rKey) ^ bNear;
		lpEncBuff[cnt+8] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch^_PACKET_PASS_XOR;
	}

	((int *)lpEncBuff)[1] = (dwKey&0xFFFF0000)|wTotal;



	return TRUE;
}

//암호화패킷 을 복구한다
DWORD DecodePacket( BYTE *lpPacket , BYTE *lpDecBuff )
{
	int cnt;
	BYTE ch;
	BYTE ch2;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	DWORD dwKey;
	DWORD PacketCnt;
	WORD wTotal;


	len = ((int *)lpPacket)[0]-8;
	sKey = ((int *)lpPacket)[2];

	dwKey = sKey>>16;
	PacketCnt = sKey&0xFFFF;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	((int *)lpDecBuff)[0] = len;

	for( cnt=4;cnt<len;cnt++ ) {
		ch = lpPacket[cnt+8];
		ch2= ch;
		ch ^=((BYTE)rKey)^bNear;
		lpDecBuff[cnt] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch2^_PACKET_PASS_XOR;
		wTotal += ch;
	}

	if ( (((int *)lpPacket)[1]&0xFFFF)!=wTotal ) 
		return NULL;

	return sKey;
}
#else
*/

//패킷을 암호화 한다
int	EncodePacket( DWORD dwKey , DWORD PacketCnt , BYTE *lpPacket , BYTE *lpEncBuff )
{
	int cnt;
	BYTE ch;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	WORD wTotal;

	sKey = (dwKey<<16)|(PacketCnt&0xFFFF);

	len = ((int *)lpPacket)[0];
	((int *)lpEncBuff)[0] = len+8;
	((int *)lpEncBuff)[2] = sKey;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	for( cnt=4;cnt<len;cnt++ ) {
		wTotal += lpPacket[cnt];
		ch = lpPacket[cnt] ^ ((BYTE)rKey) ^ bNear;
		lpEncBuff[cnt+8] = ch;
		rKey += cnt*(cnt>>1);
#ifdef	_PACKET_PASS_XOR
		bNear = ch^_PACKET_PASS_XOR;
#else
		bNear = ch;
#endif
	}

	((int *)lpEncBuff)[1] = (dwKey&0xFFFF0000)|wTotal;



	return TRUE;
}

//암호화패킷 을 복구한다
DWORD DecodePacket( BYTE *lpPacket , BYTE *lpDecBuff )
{
	int cnt;
	BYTE ch;
	BYTE ch2;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	DWORD dwKey;
	DWORD PacketCnt;
	WORD wTotal;


	len = ((int *)lpPacket)[0]-8;
	sKey = ((int *)lpPacket)[2];

	dwKey = sKey>>16;
	PacketCnt = sKey&0xFFFF;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	((int *)lpDecBuff)[0] = len;

	for( cnt=4;cnt<len;cnt++ ) {
		ch = lpPacket[cnt+8];
		ch2= ch;
		ch ^=((BYTE)rKey)^bNear;
		lpDecBuff[cnt] = ch;
		rKey += cnt*(cnt>>1);
#ifdef	_PACKET_PASS_XOR
		bNear = ch2^_PACKET_PASS_XOR;
#else
		bNear = ch2;
#endif
		wTotal += ch;
	}

	if ( (((int *)lpPacket)[1]&0xFFFF)!=wTotal ) 
		return NULL;

	return sKey;
}
//#endif



//패킷을 암호화 한다
int	EncodePacket2( DWORD dwKey , DWORD PacketCnt , BYTE *lpPacket , BYTE *lpEncBuff , BYTE bEncXor )
{
	int cnt;
	BYTE ch;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	WORD wTotal;

	dwKey |=smTRANSCODE_ENCODE_PACKET;
	sKey = (dwKey<<16)|(PacketCnt&0xFFFF);

	len = ((int *)lpPacket)[0];
	((int *)lpEncBuff)[0] = len+8;
	((int *)lpEncBuff)[2] = sKey;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	for( cnt=4;cnt<len;cnt++ ) {
		wTotal += lpPacket[cnt];
		ch = lpPacket[cnt] ^ ((BYTE)rKey) ^ bNear;
		lpEncBuff[cnt+8] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch^bEncXor;
	}

	((int *)lpEncBuff)[1] = (dwKey&0xFFFF0000)|wTotal;



	return TRUE;
}

//암호화패킷 을 복구한다
DWORD DecodePacket2( BYTE *lpPacket , BYTE *lpDecBuff , BYTE bDecXor )
{
	int cnt;
	BYTE ch;
	BYTE ch2;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	DWORD dwKey;
	DWORD PacketCnt;
	WORD wTotal;


	len = ((int *)lpPacket)[0]-8;
	sKey = ((int *)lpPacket)[2];

	dwKey = sKey>>16;
	PacketCnt = sKey&0xFFFF;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	((int *)lpDecBuff)[0] = len;

	for( cnt=4;cnt<len;cnt++ ) {
		ch = lpPacket[cnt+8];
		ch2= ch;
		ch ^=((BYTE)rKey)^bNear;
		lpDecBuff[cnt] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch2^bDecXor;
		wTotal += ch;
	}

	if ( (((int *)lpPacket)[1]&0xFFFF)!=wTotal ) 
		return NULL;

	return sKey;
}




/*

#define _PACKET_PASS_XOR	0x33

//패킷을 암호화 한다
int	zEncodePacket( DWORD dwKey , DWORD PacketCnt , BYTE *lpPacket , BYTE *lpEncBuff )
{
	int cnt;
	BYTE ch;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	WORD wTotal;

	dwKey |=smTRANSCODE_ENCODE_PACKET;
	sKey = (dwKey<<16)|(PacketCnt&0xFFFF);

	len = ((int *)lpPacket)[0];
	((int *)lpEncBuff)[0] = len+8;
	((int *)lpEncBuff)[2] = sKey;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	for( cnt=4;cnt<len;cnt++ ) {
		wTotal += lpPacket[cnt];
		ch = lpPacket[cnt] ^ ((BYTE)rKey) ^ bNear;
		lpEncBuff[cnt+8] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch^_PACKET_PASS_XOR;
	}

	((int *)lpEncBuff)[1] = (dwKey&0xFFFF0000)|wTotal;



	return TRUE;
}

//암호화패킷 을 복구한다
DWORD zDecodePacket( BYTE *lpPacket , BYTE *lpDecBuff )
{
	int cnt;
	BYTE ch;
	BYTE ch2;
	BYTE bNear;
	DWORD rKey,sKey;
	int	len;
	DWORD dwKey;
	DWORD PacketCnt;
	WORD wTotal;


	len = ((int *)lpPacket)[0]-8;
	sKey = ((int *)lpPacket)[2];

	dwKey = sKey>>16;
	PacketCnt = sKey&0xFFFF;

	rKey = sKey>>4;
	rKey += len;

	bNear = (BYTE)(PacketCnt+dwKey);
	wTotal = 0;

	((int *)lpDecBuff)[0] = len;

	for( cnt=4;cnt<len;cnt++ ) {
		ch = lpPacket[cnt+8];
		ch2= ch;
		ch ^=((BYTE)rKey)^bNear;
		lpDecBuff[cnt] = ch;
		rKey += cnt*(cnt>>1);
		bNear = ch2^_PACKET_PASS_XOR;
		wTotal += ch;
	}

	if ( (((int *)lpPacket)[1]&0xFFFF)!=wTotal ) 
		return NULL;

	return sKey;
}
*/

