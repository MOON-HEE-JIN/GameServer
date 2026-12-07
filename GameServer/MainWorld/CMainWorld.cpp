#include "CMainWorld.h"

#include "../NetWork/CNetServer.h"
#include "../Log/CLog.h"
#include "../CUtill/CUtill.h"
#include "../Stub/GameClient.StructDef.g.h"
#include "../Stub/GameClient.EnumDef.g.h"

using namespace Rpc::GameClient;

// MainWorld(1024, 1024)를 X/Y 방향 4 * 4 Grid로 나눈다.
// 각 Grid(256, 256)는 4 * 4 Tile(64, 64)을 관리한다.

CMainWorld::CMainWorld(int channel, int zoneid, int procid, int maxnum)
	:CGridZone(channel, zoneid, procid, maxnum)
{
	m_bMainWorld = true;
	m_hExit = CreateEvent(NULL, TRUE, FALSE, NULL);
	for (int i = 0; i < MAX_MAINWORLD_THREAD_COUNT; i++)
		m_vecThreads[i] = NULL;

	ZeroMemory(params, sizeof(st_ThreadParam) * MAX_MAINWORLD_THREAD_COUNT);

	InitGrids(1024, 1024, 4, 4);

	m_vecThreadRunGrids.resize(MAX_MAINWORLD_THREAD_COUNT);

	// 임시 Spawn 위치
	m_stSpawnPos = { 32, 0, 32 };
}

CMainWorld::~CMainWorld()
{
	m_bActive = false;

	SetEvent(m_hExit);
	for (int i = 0; i < MAX_MAINWORLD_THREAD_COUNT; i++)
	{
		if (m_vecThreads[i] != NULL)
		{
			WaitForSingleObject(m_vecThreads[i], INFINITE);
			CloseHandle(m_vecThreads[i]);
			m_vecThreads[i] = NULL;
		}
	}

	if (m_hExit != NULL)
	{
		CloseHandle(m_hExit);
		m_hExit = NULL;
	}
}

unsigned __stdcall CMainWorld::WorkerThread(void* arg)
{
	st_ThreadParam* param = (st_ThreadParam*)arg;
	CMainWorld* p = (CMainWorld*)param->ptr;
	
	p->Run(param->id);

	return 0;
}

void CMainWorld::MessageRouting(std::vector<PROC_MSG>& vec)
{	
	int Loop = static_cast<int>(vec.size());
	for (int i = 0; i < Loop; i++)
	{
		CPlayer* pPlayer = g_Net.GetPlayer(vec[i].PlayerHandle, vec[i].SessionHandle);
		if (pPlayer == nullptr)
			continue;

#ifdef __GRID_HANDOFF__
		int GridID = pPlayer->GetRoutingGridID();
#else
		int GridID = pPlayer->GetGridID();
#endif
		CGrid* pGrid = GetGrid(GridID);
		if (pGrid == nullptr)
		{
			g_LogGame.ELog("ERROR MessageRouting Player:%d RouteGrid:%d OwnerGrid:%d",
				pPlayer->GetID(), GridID, pPlayer->GetGridID());

			st_STC_ChangeingZone res;
			res.ret = ERROR_CODE::GRID_NOT_FOUND;
			res.type = vec[i].type;

			pPlayer->SendPacket(res);
			
			continue;
		}
		pGrid->EnqueueProcJob(vec[i]);
	}
	
}

bool CMainWorld::SendZoneInfo(CPlayer* pPlayer)
{
	// tile 기반 주변 정보 보내기
	return false;
}

void CMainWorld::Run(int id)
{
	std::vector<CGrid*> vec = m_vecThreadRunGrids[id];
	int Loop = static_cast<int>(vec.size());
	int ret = 0;
	
	double accumulatedtime = 0.0f;
	double lasttime = CUtil::GetQPCNowTime();

	while (m_bActive)
	{
		ret = WaitForSingleObject(m_hExit, 1);

		if (ret == WAIT_OBJECT_0)
			break;
	
		for (int i = 0; i < Loop; i++)
			vec[i]->ProcessPacket();

		// 지연 시간 누적
		double nowtime = CUtil::GetQPCNowTime();
		double frame = nowtime - lasttime;
		lasttime = nowtime;

		accumulatedtime += frame;

		int nLoop = 0;
		while (accumulatedtime >= FIXED_DELTA && nLoop < MAX_FRAME_LOOP_COUNT)
		{
			for (int i = 0; i < Loop; i++)
				vec[i]->Update();

			accumulatedtime -= FIXED_DELTA;
			nLoop++;
		}

		// 너무 많은 frame 이 쌓인다면 쌓인 frame 처리하느라 더 지연 최대 frame 만큼만 돌리기
		if (nLoop == MAX_FRAME_LOOP_COUNT)
		{
			accumulatedtime = 0.0f;
		}
	}
}

void CMainWorld::Start()
{
	m_bActive = true;

	int runid = 0;
	for (int i = 0; i < static_cast<int>(m_vecGrids.size()); i++)
	{
		m_vecGrids[i]->SetRunID(runid);
		m_vecThreadRunGrids[runid++].push_back(m_vecGrids[i].get());
		if (runid >= MAX_MAINWORLD_THREAD_COUNT)
			runid = 0;
	}

	for (int i = 0; i < MAX_MAINWORLD_THREAD_COUNT; i++)
	{
		params[i].id = i;
		params[i].ptr = this;
		m_vecThreads[i] = ((HANDLE)_beginthreadex(NULL, 0, WorkerThread, &params[i], 0, NULL));
	}
}

