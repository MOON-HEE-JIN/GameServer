#pragma once
#include "MemoryManager/MemoryManager.h"
#include "CPlayer.h"
#include "PacketProc.h"
#include <map>
#include <vector>

class CGridZone;
#include "Zone/CZoneBasic.h"

void CreateProcWorkerThread();
void WaitProcWorkerThread();
void PostMessageProcThreadExit();
void DeleteProcWorker();

static unsigned __stdcall ProcLoginThread(void* arg);
static unsigned __stdcall ProcWorkerThread(void* arg);
static unsigned __stdcall ProcMainWorldWorkerThread(void* arg);

class CProcWorker
{
public:
	CProcWorker() {};
	~CProcWorker() {};

	void Init(int procID, PacketProc* pProc, CLockFreeQueue_MPSC<PROC_MSG>* pJobQ)
	{
		m_ProcID = procID;
		m_pPacketProc = pProc;
		m_ProcJobQueue = pJobQ;
	}
	
	void Proc();
	void LoginProc();
	void ProxyProc();
	void ZoneProc();
	void ZoneUpdateByFrame();			// 서버 프레임에 영향을 받는 Zone Update 

	void ReleasePlayer(CPlayer* pPlayer)
	{
		m_PlayerDeleteQueue.Enqueue(pPlayer);
	}
	void DeletePlayerProcess();

	void InitZoneVector();
private:
	int m_ProcID;
	bool m_bMain = false;
	CLockFreeQueue_MPSC<PROC_MSG>* m_ProcJobQueue;
	CLockFreeQueue_MPSC<CPlayer*> m_PlayerDeleteQueue;
	PacketProc* m_pPacketProc;
	std::vector<CZoneBasic*> m_vecZone;
	std::map<std::pair<int, int>, CGridZone*> m_gridZones;
	int m_ZoneCnt;
public:
	void SetMain() { m_bMain = true; }
	bool GetMain() { return m_bMain; }
	CZoneBasic* GetMainWorld();
};

extern std::vector<CProcWorker*> s_ProcWorker;
extern CProcWorker g_MainProcWorker;
