#pragma once

//#include "CMemoryPool.h"

#include <vector>
#include <unordered_map>
#include <mutex>

#include "CBaseNet.h"
#include "../CPlayer.h"

class CNetServer : public CBaseNet
{
public:
	CNetServer() {};
	~CNetServer() {};

private:
	std::mutex m_authMutex;
	std::unordered_map<__int64, int> m_mapAuth;
	std::vector<CPlayer*> g_PlayerManager;
	std::vector<int> g_PlayerHandleManager;
	CRITICAL_SECTION g_csPlayerManager;

	std::atomic<int> m_iPlayerConnectCount;

	ULONGLONG m_iLogDelayTime;
	ULONGLONG m_iLogTime;
protected:
	bool OnClientJoin(CSession* pSession) override;
	void OnDisconnect(CSession* pSession) override;
	void OnRecv(CSession* pSession, int type, CPacket& packet) override;

private:
	static HANDLE h_LogThread;
public:
	int Initializer(int Port, int RunWorkerThreadCount);
	int Start();
	int Wait();
	int ShutDown();
public:
	CPlayer* GetPlayer(int handle);
	CPlayer* GetPlayer(int handle, const SESSION_HANDLE& sessionHandle);
	int GetPlayerCount() { return m_iPlayerConnectCount.load(); }

	CPlayer* AllocPlayer(int& outPlayerHandle);
	void TryDisConnect(const SESSION_HANDLE& key);
	void FreePlayer(CPlayer* pPlayer);
	void AddPlayerHandle(int handle);
	void PlayerDisConnect(const SESSION_HANDLE& key);
	bool AddAuthCodePlayer(__int64 Auth, CPlayer* pPlayer);
	void ReleaseAuthCodePlayer(__int64 Auth);
public:
	std::string GetServerName() { return "GameServer001"; }
	std::string GetServerIP() { return "127.0.0.1"; }

	void NetLog();
};


bool TryChangeZone(const SESSION_HANDLE& key, int ProcID);
bool TrySend(const SESSION_HANDLE& key, CPacket* pPacket);


extern CNetServer g_Net;
