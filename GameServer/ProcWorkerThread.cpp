#pragma comment(lib, "winmm.lib")
#include "ProcWorkerThread.h"
#include "GameServerDef.h"
#include "NetWork/CNetServer.h"
#include "Log/CLog.h"
#include "./ZoneManager/CZoneManager.h"
#include <Windows.h>
#include <process.h>
#include "CUtill/CUtill.h"
#include "Stub/GameClient.EnumDef.g.h"

static std::vector<HANDLE> s_ProcWorkerThreadHandles;
static std::vector<int> s_ProcWorkerThreadIDs;

std::vector<CProcWorker*> s_ProcWorker;

CProcWorker g_MainProcWorker;

static HANDLE s_hExit;
static PacketProc s_PacketProc;

void CreateProcWorkerThread()
{
    s_ProcWorkerThreadHandles.clear();
    s_ProcWorkerThreadHandles.reserve(ProcThreadCnt);

    s_ProcWorkerThreadIDs.resize(ProcThreadCnt);

	// Worker가 처음 대기하기 전에 종료 이벤트가 반드시 유효해야 한다.
	s_hExit = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (s_hExit == NULL)
	{
		g_LogServer.ELog("Create ProcWorker exit event failed");
		return;
	}


    for (int i = 0; i < ProcThreadCnt; i++)
    {
        s_ProcWorkerThreadIDs[i] = i;

		CProcWorker* pWorker = new CProcWorker();
		pWorker->Init(i, &s_PacketProc, &g_ProcJobQueue[i]);

		s_ProcWorker.push_back(pWorker);
        HANDLE h;
        // 기존 일반 워커가 담당하던 로그인 Proc는 로그인 패킷 전용 워커에서 실행한다.
        if (i < ProcLoginThreadCnt)
        {
            h = (HANDLE)_beginthreadex(NULL, 0, ProcLoginThread, &s_ProcWorkerThreadIDs[i], 0, NULL);
        }
        else if (i < ProcLoginThreadCnt + ProcMainThreadCnt)
        {
            h = (HANDLE)_beginthreadex(NULL, 0, ProcMainWorldWorkerThread, &s_ProcWorkerThreadIDs[i], 0, NULL);
        }
        else
        {
            h = (HANDLE)_beginthreadex(NULL, 0, ProcWorkerThread, &s_ProcWorkerThreadIDs[i], 0, NULL);
        }
        s_ProcWorkerThreadHandles.push_back(h);
    }
}

void WaitProcWorkerThread()
{
    if (!s_ProcWorkerThreadHandles.empty())
    {
        WaitForMultipleObjects((DWORD)s_ProcWorkerThreadHandles.size(), &s_ProcWorkerThreadHandles[0], TRUE, INFINITE);
        for (HANDLE h : s_ProcWorkerThreadHandles)
        {
            if (h) CloseHandle(h);
        }
        s_ProcWorkerThreadHandles.clear();
    }

    DeleteProcWorker();

    if (s_hExit)
    {
        CloseHandle(s_hExit);
        s_hExit = NULL;
    }
}

void PostMessageProcThreadExit()
{
	// 종료 이벤트 발생
	if (s_hExit != NULL)
		SetEvent(s_hExit);
}


unsigned __stdcall ProcLoginThread(void* arg)
{
    int procID = *(int*)arg;
    timeBeginPeriod(1);
    int ret = 0;

    s_ProcWorker[procID]->InitZoneVector();

    double accumulatedtime = 0.0f;
    double lasttime = CUtil::GetQPCNowTime();

    while (g_Net.GetRun())
    {
        //1000 Frames 1초당 1000 처리
        ret = WaitForSingleObject(s_hExit, 1);

        // 종료 이벤트
        if (ret == WAIT_OBJECT_0)
            break;

        // 패킷 처리
        // 로그인 워커도 존 작업을 먼저 처리해 LOGIN 입장 및 월드 이동 응답을 완료한다.
        s_ProcWorker[procID]->ZoneProc();
        s_ProcWorker[procID]->LoginProc();

        // 지연 시간 누적
        double nowtime = CUtil::GetQPCNowTime();
        double frame = nowtime - lasttime;
        lasttime = nowtime;

        accumulatedtime += frame;

        int nLoop = 0;
        while (accumulatedtime >= FIXED_DELTA && nLoop < MAX_FRAME_LOOP_COUNT)
        {
            s_ProcWorker[procID]->ZoneUpdateByFrame();
            accumulatedtime -= FIXED_DELTA;
            nLoop++;
        }

        // 너무 많은 frame 이 쌓인다면 쌓인 frame 처리하느라 더 지연 최대 frame 만큼만 돌리기
        if (nLoop == MAX_FRAME_LOOP_COUNT)
        {
            g_LogServer.ELog("=== %d Login ProcThread AccumulateTime Warnning ===", procID);
            accumulatedtime = 0.0f;
        }

    }

    g_LogThread.ILog("=== END THREAD ProcWorkerThread ===");
    return 0;
}

unsigned __stdcall ProcWorkerThread(void* arg)
{
	int procID = *(int*)arg;
    timeBeginPeriod(1);
    int ret = 0;

    s_ProcWorker[procID]->InitZoneVector();
    
    double accumulatedtime = 0.0f;
    double lasttime = CUtil::GetQPCNowTime();

    while (g_Net.GetRun())
    {
        //1000 Frames 1초당 1000 처리
        ret = WaitForSingleObject(s_hExit, 1);

        // 종료 이벤트
        if (ret == WAIT_OBJECT_0)
            break;

		// 패킷 처리
		s_ProcWorker[procID]->Proc();

        // 관리 Zone 이벤트
        s_ProcWorker[procID]->ZoneProc();

        // 지연 시간 누적
        double nowtime = CUtil::GetQPCNowTime();
        double frame = nowtime - lasttime;
        lasttime = nowtime;

        accumulatedtime += frame;

        int nLoop = 0;
        while (accumulatedtime >= FIXED_DELTA && nLoop < MAX_FRAME_LOOP_COUNT)
        {
            s_ProcWorker[procID]->ZoneUpdateByFrame();
            accumulatedtime -= FIXED_DELTA;
            nLoop++;
        }
        
        // 너무 많은 frame 이 쌓인다면 쌓인 frame 처리하느라 더 지연 최대 frame 만큼만 돌리기
        if (nLoop == MAX_FRAME_LOOP_COUNT)
        {
            g_LogServer.ELog("=== %d ProcThread AccumulateTime Warnning ===", procID);
            accumulatedtime = 0.0f;
        }
        
    }

    g_LogThread.ILog("=== END THREAD ProcWorkerThread ===");
    return 0;
}

unsigned __stdcall ProcMainWorldWorkerThread(void* arg)
{
    int procID = *(int*)arg;
    timeBeginPeriod(1);
    int ret = 0;

    s_ProcWorker[procID]->SetMain();
    s_ProcWorker[procID]->InitZoneVector();

    double accumulatedtime = 0.0f;
    double lasttime = CUtil::GetQPCNowTime();

    while (g_Net.GetRun())
    {
        //1000 Frames 1초당 1000 처리
        ret = WaitForSingleObject(s_hExit, 1);

        // 종료 이벤트
        if (ret == WAIT_OBJECT_0)
            break;

        // MainWorld 는 여기서 각각 실행GridThread 로 넣어 줘야한다
        s_ProcWorker[procID]->ProxyProc();
        s_ProcWorker[procID]->ZoneProc();

        const double nowtime = CUtil::GetQPCNowTime();
        accumulatedtime += nowtime - lasttime;
        lasttime = nowtime;
        int nLoop = 0;
        while (accumulatedtime >= FIXED_DELTA && nLoop < MAX_FRAME_LOOP_COUNT)
        {
            s_ProcWorker[procID]->ZoneUpdateByFrame();
            accumulatedtime -= FIXED_DELTA;
            ++nLoop;
        }
        if (nLoop == MAX_FRAME_LOOP_COUNT)
            accumulatedtime = 0.0;
    }

    g_LogThread.ILog("=== END THREAD ProcWorkerThread ===");
    return 0;
}

void CProcWorker::Proc()
{
    PROC_MSG job;
	while (m_ProcJobQueue->TryDequeue(job))
    {
        CPlayer* pPlayer = g_Net.GetPlayer(job.PlayerHandle, job.SessionHandle);
        if (pPlayer == nullptr)
            continue;
        
        if (pPlayer->GetZoneStatus() != eZONESTATUS::STABLE)
        {
SEND_ERROR_PACKET:
            st_STC_ChangeingZone res;
            res.ret = ERROR_CODE::ZONE_CHANEING;
            res.type = job.type;

            pPlayer->SendPacket(res);
            continue;
        }

        auto it = m_gridZones.find({ pPlayer->GetZoneID(), pPlayer->GetChannel() });
        if(it == m_gridZones.end())
			goto SEND_ERROR_PACKET;
		CGrid* pGrid = it->second->GetGrid(pPlayer->GetGridID());
		if (pGrid == nullptr)
			goto SEND_ERROR_PACKET;

        pGrid->EnqueueProcJob(job);
    }
}

void CProcWorker::LoginProc()
{
    PROC_MSG job;
    while (m_ProcJobQueue->TryDequeue(job))
    {
        CPlayer* pPlayer = g_Net.GetPlayer(job.PlayerHandle, job.SessionHandle);
        if (pPlayer == nullptr)
            continue;
        
        // 월드 입장 후 로그인 큐에 남아 있던 패킷은 다시 로그인 처리하지 않는다.
        if (pPlayer->GetZoneStatus() != eZONESTATUS::STABLE
            || pPlayer->GetZoneID() != 0)
        {
            st_STC_ChangeingZone res;
            res.ret = ERROR_CODE::ZONE_CHANEING;
            res.type = job.type;

            pPlayer->SendPacket(res);
            continue;
        }
        
        m_pPacketProc->DO_LOGIN_Proc(job.type, pPlayer, job.packet);
    }
}

void CProcWorker::ProxyProc()
{
    PROC_MSG job;
    int max_dequeue = 1000;
    int dequeue = 0;
    std::vector<PROC_MSG> vec;
    while (m_ProcJobQueue->TryDequeue(job))
    {
        
        CPlayer* pPlayer = g_Net.GetPlayer(job.PlayerHandle, job.SessionHandle);
        if (pPlayer == nullptr)
            continue;
        if (pPlayer->GetZoneStatus() != eZONESTATUS::STABLE)
        {
            st_STC_ChangeingZone res;
            res.ret = ERROR_CODE::ZONE_CHANEING;
            res.type = job.type;

            pPlayer->SendPacket(res);
            continue;
        }

        vec.push_back(job);

        // mainworld 인 경우 오는 패킷이 많을수 있음
        // 많은 dequeue 때문에 작업이 밀리수있어서 빨리 쳐준다
        if (dequeue++ >= max_dequeue)
            break;
    }

    // 기본 설정 잘못됨 MainWorld Thread 인데 다른게 들어옴
    if (!GetMain())
        exit(1);

    CMainWorld* pMainWorld = (CMainWorld*)GetMainWorld();
    pMainWorld->MessageRouting(vec);
}

void CProcWorker::ZoneProc()
{
    for (int i = 0; i < m_ZoneCnt; i++)
    {
#ifdef __ZONE_HANDOFF__
        m_vecZone[i]->ChangeZoneProcess();
#else
		m_vecZone[i]->EnterZoneProcess();
#endif // __ZONE_HANDOFF__

    }
}

void CProcWorker::ZoneUpdateByFrame()
{
    for (int i = 0; i < m_ZoneCnt; i++)
    {
        m_vecZone[i]->Process();
    }
}

void CProcWorker::DeletePlayerProcess()
{
    CPlayer* pPlayer = nullptr;
    while (m_PlayerDeleteQueue.TryDequeue(pPlayer))
    {
		if (pPlayer == nullptr)
            continue;
        //g_LogGame.ILog("Release Player PHandle : %d, SHandle : %d", pPlayer->GetPlayerHandle(), pPlayer->GetSessionHandle().Handle);
        //CNetServer::DecrementPlayerCount();
        
        g_ZoneManager.LeaveZone(pPlayer);
		g_Net.FreePlayer(pPlayer);   
    }
}

void CProcWorker::InitZoneVector()
{
    g_ZoneManager.InitProcZoneVector(m_ProcID, m_vecZone);
    m_ZoneCnt = static_cast<int>(m_vecZone.size());

    for (int i = 0; i < m_ZoneCnt; i++)
    {
        // 워커 초기화 때만 담당 공간 존을 분류한다.
        if (CGridZone* zone = dynamic_cast<CGridZone*>(m_vecZone[i]))
            m_gridZones.emplace(std::make_pair(zone->GetZoneID(), zone->GetChannel()), zone);
        g_LogTemp.ILog("Proc[%d] Management ID[%d] Zone[%d] Proc[%d]"
            , m_ProcID
            , m_vecZone[i]->GetChannel(), m_vecZone[i]->GetZoneID(), m_vecZone[i]->GetProcID());
    }
}

CZoneBasic* CProcWorker::GetMainWorld()
{
    if(!GetMain())
        return nullptr;

    return m_vecZone[0];
}

void DeleteProcWorker()
{
    for (auto pWorker : s_ProcWorker)
    {
        delete pWorker;
    }
    s_ProcWorker.clear();
}
