#include "CNetServer.h"
#include <process.h>
#include <ws2tcpip.h>
#include <iostream>
#include<atomic>

#include "NetWorkDefine.h"
#include "../ProcWorkerThread.h"
#include "../Log/CLog.h"
#include "CGMSession.h"
#include "../ZoneManager/CZoneManager.h"

CNetServer g_Net;

bool CNetServer::OnClientJoin(CSession* pSession)
{
	if (pSession == nullptr)
		return false;

	CPlayer* pPlayer = nullptr;
	int PlayerHandle;

	pPlayer = AllocPlayer(PlayerHandle);
	if(pPlayer == nullptr)
		return false;

	m_iPlayerConnectCount.fetch_add(1);

	pPlayer->Init(pSession->GetConnectKey(), PlayerHandle, 0, 0);
	pSession->SetConnectPlayerHandle(PlayerHandle);

	//g_LogServer.ILog("OnClientJoin SessionHandle : %d, PlayerHandle : %d" , pSession->GetConnectHandle(), PlayerHandle);
	
	if (!g_ZoneManager.ReqEnterLoginZone(pPlayer,0))
	{
		pSession->SetConnectPlayerHandle(-1);
		FreePlayer(pPlayer);
		
		m_iPlayerConnectCount.fetch_sub(1);

		return false;
	}
	
	return true;
}

void CNetServer::OnDisconnect(CSession* pSession)
{
	CPlayer* pPlayer = GetPlayer(pSession->GetConnectPlayerHandle());
	if (pPlayer != nullptr)
	{
		pPlayer->SetRelease();
#ifdef __ZONE_HANDOFF__
		ZONE_CHANGE_JOB z(eZONESTATUS::RELEASE, pPlayer
			, pPlayer->GetChannel(), pPlayer->GetZoneID()
			, pPlayer->GetChannel(), pPlayer->GetZoneID()
			, 0, 0);

		EnqueueChangeJob(pPlayer->GetChannel(), pPlayer->GetZoneID(), z);
#else
		ZONE_ENTER_JOB job(pPlayer, eZONESTATUS::RELEASE, pPlayer->GetChannel(), pPlayer->GetZoneID());
		CZoneBasic* pZone = g_ZoneManager.GetZone(pPlayer->GetChannel(), pPlayer->GetZoneID());
		if (pZone == nullptr)
		{
			g_LogServer.ELog("Error Disconnect Zone Not Found. Channel:%d Zone:%d", pPlayer->GetChannel(), pPlayer->GetZoneID());
			return;
		}
		if(!pZone->EnqueueEnterQueue(job))
		{
			g_LogServer.ELog("Error Disconnect Zone Enqueue. Channel:%d Zone:%d", pPlayer->GetChannel(), pPlayer->GetZoneID());
		}
#endif
	}
}

void CNetServer::OnRecv(CSession* pSession, int type, CPacket& packet)
{
	int pid = pSession->GetProcID();
	if (pid < 0 || pid >= ProcThreadCnt)
	{
		g_LogServer.ELog("Invalid ProcID on recv. Session:%d ProcID:%d", pSession->GetConnectHandle(), pid);
		DisConnect(pSession);
		return;
	}

	g_ProcJobQueue[pid].Enqueue(
		{ pSession->GetConnectKey(), pSession->GetConnectPlayerHandle(), type, packet });
}

int CNetServer::Initializer(int Port, int RunWorkerThreadCount)
{
	int ret = Init(Port, RunWorkerThreadCount);
	if (ret != 0)
		return ret;
	
	InitializeCriticalSection(&g_csPlayerManager);

	g_PlayerManager.resize(MAX_CONNECT_COUNT);
	for (int i = 0; i < MAX_CONNECT_COUNT; i++)
		g_PlayerManager[i] = nullptr;
	g_PlayerHandleManager.reserve(MAX_CONNECT_COUNT);
	for (int i = 0; i < MAX_CONNECT_COUNT; i++)
	{
		g_PlayerHandleManager.push_back(MAX_CONNECT_COUNT - 1 - i);
	}

	m_iLogDelayTime = 1 * 1000;
	m_iLogTime = 0;

	return 0;
}

int CNetServer::Start()
{
	StartServer(this);

	CreateProcWorkerThread();
	CreateLogThread();

	return 0;
}

int CNetServer::Wait()
{
	WaitStopServer();
	WaitProcWorkerThread();
	WaitLogThread();

	return 0;
}

int CNetServer::ShutDown()
{
	ServerShutDown();
	PostMessageProcThreadExit();
	PostMessageLogThreadExit();

	return 0;
}

bool TryChangeZone(const SESSION_HANDLE& key, int ProcID)
{
	CSession* pSession = g_Net.GetSession(key);
	if (pSession == nullptr)
		return false;

	// 연결 및 재사용 횟수 체크
	if (!pSession->GetBoolConnect()) return false;
	if (pSession->GetConnectGen() != key.Gen) return false;

	if (!pSession->AddRef()) return false;

	if (!pSession->GetBoolConnect() || pSession->GetConnectGen() != key.Gen || pSession->GetBoolbCloseing())
	{
		if (pSession->SubRef() == 0)
			g_Net.TryDisConnect(key);
		return false;
	}

	bool bRet = pSession->SetProcID(ProcID);
	if (pSession->SubRef() == 0)
		g_Net.TryDisConnect(key);
	return bRet;
}

bool TrySend(const SESSION_HANDLE& key, CPacket* pPacket)
{
	CSession* pSession = g_Net.GetSession(key);
	if (pSession == nullptr)
		return false;

	// 연결 및 재사용 횟수 체크
	if (!pSession->GetBoolConnect()) return false;
	if (pSession->GetConnectGen() != key.Gen) return false;

	if (!pSession->AddRef()) return false;
	
	if (!pSession->GetBoolConnect() || pSession->GetConnectGen() != key.Gen || pSession->GetBoolbCloseing())
	{
		if (pSession->SubRef() == 0)
			g_Net.TryDisConnect(key);
		return false;
	}

	pSession->SendPacket(pPacket);
	if (pSession->SubRef() == 0)
		g_Net.TryDisConnect(key);

	return true;
}


CPlayer* CNetServer::GetPlayer(int handle)
{
	if (handle < 0 || handle >= MAX_CONNECT_COUNT)
		return nullptr;

	return g_PlayerManager[handle];
}

CPlayer* CNetServer::GetPlayer(int handle, const SESSION_HANDLE& sessionHandle)
{
	CPlayer* pPlayer = GetPlayer(handle);
	if (pPlayer == nullptr || pPlayer->GetRelease())
		return nullptr;
	if (pPlayer->GetSessionHandle() != sessionHandle)
		return nullptr;

	return pPlayer;
}

CPlayer* CNetServer::AllocPlayer(int& outPlayerHandle)
{
	int key = -1;
	EnterCriticalSection(&g_csPlayerManager);
	{
		if (!g_PlayerHandleManager.empty())
		{
			key = g_PlayerHandleManager.back();
			g_PlayerHandleManager.pop_back();
		}
	}
	LeaveCriticalSection(&g_csPlayerManager);

	if (key < 0)
		return nullptr;

	if (g_PlayerManager[key] == nullptr)
	{
		CPlayer* pPlayer = new CPlayer;
		g_PlayerManager[key] = pPlayer;
		outPlayerHandle = key;
		return pPlayer;
	}
	else
	{
		outPlayerHandle = key;
		return g_PlayerManager[key];
	}

	return nullptr;
}

void CNetServer::TryDisConnect(const SESSION_HANDLE& key)
{
	TryDisConnectSession(key);
}

void CNetServer::FreePlayer(CPlayer* pPlayer)
{
	pPlayer->ReleaseVarRef();
}

void CNetServer::AddPlayerHandle(int handle)
{
	EnterCriticalSection(&g_csPlayerManager);
	{
		g_PlayerHandleManager.push_back(handle);
	}
	LeaveCriticalSection(&g_csPlayerManager);
	m_iPlayerConnectCount.fetch_sub(1);
}

void CNetServer::NetLog()
{
	ULONGLONG nNow = GetTickCount64();
	if (nNow - m_iLogTime >= m_iLogDelayTime)
	{
		g_LogServer.ILog("================\n \
			IO Count  Recv : %d[%d], Send : %d[%d]\n \
			SessionCount : %d, PlayerCount : %d, DelayReleaseSessionCount : %d\n \
			================"
			, GetRecvOverlappedCount(), GetRecvOverlappedSize(), GetSendOverlappedCount(), GetSendOverlappedSize()
			, GetConnectionSessionCount(), GetPlayerCount(), GetDelayReleaseSessionCount());
		ResetRecvOverlappedLog();
		ResetSendOverlappedLog();

		m_iLogTime = nNow;
	}
}

void CNetServer::PlayerDisConnect(const SESSION_HANDLE& key)
{
	CSession* pSession = g_Net.GetSession(key);
	if (pSession == nullptr)
		return ;

	// 연결 및 재사용 횟수 체크
	if (!pSession->GetBoolConnect()) return ;
	if (pSession->GetConnectGen() != key.Gen) return ;

	if (!pSession->AddRef()) return;
	
	DisConnect(pSession);

	if (pSession->SubRef() == 0)
		TryDisConnect(key);

	return ;
}

bool CNetServer::AddAuthCodePlayer(__int64 Auth, CPlayer* pPlayer)
{
	// 로그인 워커의 등록과 다른 워커의 접속 해제를 같은 잠금으로 보호한다.
	std::lock_guard<std::mutex> lock(m_authMutex);
	if (Auth == 0)
		return false;
	if (pPlayer->GetAuth() != 0)
		return pPlayer->GetAuth() == Auth; // 월드 예약 실패 후 같은 코드로 재시도한다.
	if (!m_mapAuth.emplace(Auth, pPlayer->GetID()).second)
		return false;
	pPlayer->SetAuth(Auth);
	return true;
}

void CNetServer::ReleaseAuthCodePlayer(__int64 Auth)
{
	if (Auth == 0)
		return;
	std::lock_guard<std::mutex> lock(m_authMutex);
	m_mapAuth.erase(Auth);
}
