#pragma once

#include "../CGrid/CGrid.h"
#include "../CGrid/CTile.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <memory>
#include <vector>

#include "../MemoryManager/CLockFreeQueue_FromGPT.h"
#include "../NetWork/NetWorkDefine.h"
#include "../Zone/CZoneBasic.h"

#define MAX_MAINWORLD_THREAD_COUNT 4

struct st_ThreadParam
{
	int id;
	void* ptr;
};

class CMainWorld : public CZoneBasic
{
public:
	CMainWorld(int channel, int zoneid, int procid, int maxnum);
	~CMainWorld();

private:
	std::string m_strName = "MainWorld";

	st_ThreadParam params[MAX_MAINWORLD_THREAD_COUNT];
	HANDLE m_vecThreads[MAX_MAINWORLD_THREAD_COUNT];
	
	std::vector<std::vector<CGrid*>> m_vecThreadRunGrids;
	HANDLE m_hExit;

	//CLockFreeQueue_MPSC<PROC_MSG> m_ProcJobQueue[MAX_MAINWORLD_THREAD_COUNT];
private:
	static unsigned __stdcall WorkerThread(void* arg);
public:
	void MessageRouting(std::vector<PROC_MSG>& vec);
	virtual void Process() override {};
	virtual bool SendZoneInfo(CPlayer* pPlayer) override;
	void Run(int id);
	void Start();

};

