#include "CZoneManager.h"

#include "../GameServerDef.h"
#include "../Log/CLog.h"
#include "../Zone/CZone_Login.h"

#include <sstream>

#include "../Zone/CBinZoneIdx.h"
#include "../Zone/CBinZone.h"
#include "../NetWork/CNetServer.h"

#include "../Stub/GameClient.StructDef.g.h"
#include "../Stub/GameClient.EnumDef.g.h"

using namespace Rpc::GameClient;

CZoneManager g_ZoneManager;

CZoneManager::CZoneManager()
{
	// 해당 생성자는 임시로 작성함 나중에 Zone 에 사용될 Map 완성시 수정해야함
	
	CZoneBasic* pZone = new CZone_Login(0, 0, 0, 8000);
	m_mapZones[0].push_back(pZone);
	g_LogServer.ILog("Create Zone Index : %d, ProcQ : %d, Max : %d", m_maxZoneCnt, 0, 8000);

	//m_vecMainWorld.resize(MAX_MAIN_WORLD_COUNT);
	for (int i = 0; i < ProcMainThreadCnt; i++)
	{
		CZoneBasic* pMainWorld = new CMainWorld(i, 1, i+1, 10000);
		m_mapZones[1].push_back(pMainWorld);
		g_LogServer.ILog("Create MainZone channel : %d, ProcQ : %d, Max : %d", i, i + 1, 10000);
	}
	
	// ProcThreadCnt == 4 [0 ~ 3]
	m_maxZoneCnt = (ProcThreadCnt - 1) * 2;

	// zone 2,3,4,5,6,7 생성
	for (int channel = 0; channel < 2; channel++)
	{
		for (int zone = 2; zone < 8; zone++)
		{
			const int subProcIndex = (channel * 5 + (zone - 2)) % ProcSubThreadCnt;
			const int procID = ProcLoginThreadCnt + ProcMainThreadCnt + subProcIndex;
			CZoneBasic* pZone = new CInstanceZone(channel, zone, procID, 2000);
			m_mapZones[zone].push_back(pZone);
			g_LogServer.ILog("Create Zone channel : %d, ProcQ : %d, Max : %d", channel, procID, 2000);
		}
	}
}

CZoneManager::~CZoneManager()
{
	std::unordered_map<int, std::vector<CZoneBasic*>>::iterator biter = m_mapZones.begin();
	// Zone 삭제
	for (biter; biter != m_mapZones.end(); ++biter)
	{
		int nLoop = static_cast<int>(biter->second.size());
		for (int i = 0; i < nLoop; i++)
		{
			delete biter->second[i];
		}
	}

	for (int i = 0; i < MAX_MAIN_WORLD_COUNT; i++)
	{
		//delete m_vecMainWorld[i];
	}
}

bool CZoneManager::ReadZoneBinFile(const char* filepath)
{
	CBinZoneIdx binZoneIdx;
	if (!binZoneIdx.Open(filepath))
		return false;
	
	const std::vector<IDX> vecZoneIdx = binZoneIdx.GetZoneIdxVector();
	int Loop = static_cast<int>(vecZoneIdx.size());
	for (int i = 0; i < Loop; i++)
	{
		const IDX& idx = vecZoneIdx[i];
		//m_mapZoneName[idx.ZoneId] = idx.ZoneName;
		//m_mapZoneIDtoIndex[idx.ZoneId] = i;
	}
	m_vecTempZone.reserve(Loop);

	CBinZone binZone;
	if (!binZone.Open(filepath))
		return false;

	binZone.GetZoneBoundsVector();
	binZone.GetPortalVector();
	binZone.GetSpawnPointVector();
	binZone.GetTriggerVolumeVector();
	binZone.GetTriggerVolumeParamMap();

	return false;
}

bool CZoneManager::TryEnterZone(int Channel, int toZone)
{
	if (!IsValidChannelZone(Channel, toZone))
		return false;

	if (m_mapZones[toZone].size() <= Channel)
		return false;

	return m_mapZones[toZone][Channel]->TryEnterZone();
}

void CZoneManager::StartMainWorld()
{
	std::vector<CZoneBasic*> vec = m_mapZones[1];
	
	if (vec.size() != ProcMainThreadCnt)
		exit(1);

	for (int i = 0; i < ProcMainThreadCnt; i++)
	{
		CMainWorld* pMain = (CMainWorld*)vec[i];
		pMain->Start();
	}
}

void CZoneManager::SendZone(int Channel, int Zone, CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer)
{
	if (!IsValidChannelZone(Channel, Zone))
		return;

	m_mapZones[Zone][Channel]->BoradCast(pPacket, pivot, pPlayer);
}

bool CZoneManager::ReqEnterLoginZone(CPlayer* pPlayer, int Channel)
{
	if (pPlayer == nullptr)
		return false;

	if (pPlayer->GetZoneID() != 0)
		return false;
	
	CZoneBasic* pZone = m_mapZones[0][Channel];
	if (pZone == nullptr)
		return false;

	if (!pZone->TryPush(pPlayer))
		return false;

#ifdef __ZONE_HANDOFF__
	pPlayer->SetZoneStatus(eZONESTATUS::LOGIN);
	ZONE_CHANGE_JOB job(eZONESTATUS::LOGIN, pPlayer
		, pPlayer->GetChannel(), 0
		, pPlayer->GetChannel(), 0
		, 0, 0);

	if (!pZone->Enqueue(job))
	{
		pZone->SubCount();
		pPlayer->SetZoneStatus(eZONESTATUS::NONE);
		return false;
	}
#else
	pPlayer->SetZoneStatus(eZONESTATUS::ENTER);

	ZONE_ENTER_JOB job(pPlayer, eZONESTATUS::ENTER, Channel, 0);

	if (!pZone->EnqueueEnterQueue(job))
	{
		pZone->SubCount();
		pPlayer->SetZoneStatus(eZONESTATUS::NONE);
		return false;
	}
#endif
	
	return true;
}

bool CZoneManager::ReqEnterZone(CPlayer* pPlayer, int Channel, int ToZone)
{
	if (pPlayer == nullptr)
		return false;

	if (!TryEnterZone(Channel, ToZone))
		return false;

#ifdef __ZONE_HANDOFF__
	int preZone = pPlayer->GetZoneID();
	int preChannel = pPlayer->GetChannel();

	if (!IsValidChannelZone(preChannel, preZone))
		return false;

	// 같은 Proc의 존도 작업 큐에서 퇴장 완료 후 입장한다.
	CZoneBasic* pToZone = m_mapZones[ToZone][Channel];
	ZONE_CHANGE_JOB job(eZONESTATUS::ENTER, pPlayer
		, Channel, ToZone
		, pPlayer->GetChannel(), pPlayer->GetZoneID()
		, 0, 0);
	pPlayer->SetZoneStatus(eZONESTATUS::LEAVE);

	if (!pToZone->Enqueue(job))
	{
		pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
		return false;
	}
#else
	CZoneBasic* pPreZone = GetZone(pPlayer->GetChannel(), pPlayer->GetZoneID());
	CZoneBasic* pToZone = GetZone(Channel, ToZone);
	if (pPreZone == nullptr || pToZone == nullptr)
		return false;

	if (pToZone->TryPush(pPlayer) == false)
		return false;

	pPlayer->SetZoneStatus(eZONESTATUS::LEAVE);

	ZONE_ENTER_JOB job(pPlayer, eZONESTATUS::ENTER, Channel, ToZone);

	if(pPreZone->LeaveZone(pPlayer) == false)
		goto FAILD_ENTER_ZONE;

	if (!TryChangeZone(pPlayer->GetSessionHandle(), pToZone->GetProcID()))
		goto FAILD_ENTER_ZONE;
	
	if(!pToZone->EnqueueEnterQueue(job))
		goto FAILD_ENTER_ZONE;
#endif // __ZONE_HANDOFF__

	return true;

#ifndef __ZONE_HANDOFF__
FAILD_ENTER_ZONE:
	g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
	pToZone->SubCount();
	
	return false;
#endif
}

int CZoneManager::InitProcZoneVector(int pid, std::vector<CZoneBasic*>& vec)
{
	int ret = 0;
	std::unordered_map<int, std::vector<CZoneBasic*>>::iterator biter = m_mapZones.begin();
	std::unordered_map<int, std::vector<CZoneBasic*>>::iterator eiter = m_mapZones.end();
	for (biter; biter != eiter; ++biter)
	{
		int nLoop = static_cast<int>(biter->second.size());
		for (int i = 0; i < nLoop; i++)
		{
			if (biter->second[i]->GetProcID() == pid)
			{
				
				vec.push_back(biter->second[i]);
				ret++;
			}
		}
	}

	return ret;
}

bool CZoneManager::IsValidZoneID(int zoneid) const
{
	if (m_mapZones.find(zoneid) == m_mapZones.end())
		return false;
	return true;
}

bool CZoneManager::IsValidChannelZone(int Channel, int ZoneID)
{
	if (Channel < 0)
		return false;

	if (!IsValidZoneID(ZoneID))
		return false;

	if (m_mapZones[ZoneID].size() <= Channel)
		return false;

	return true;
}

bool CZoneManager::LeaveZone(CPlayer* pPlayer)
{
	if (pPlayer == nullptr)
		return false;
	
	int channel = pPlayer->GetChannel();
	int zoneID = pPlayer->GetZoneID();
	if (!IsValidChannelZone(channel, zoneID))
		return false;

	return m_mapZones[zoneID][channel]->LeaveZone(pPlayer);
}

bool CZoneManager::PushZoneMoveVector(CEntity* pEntity)
{
	int channel = pEntity->GetChannel();
	int zone = pEntity->GetZoneID();

	if (!IsValidChannelZone(channel, zone))
		return false;

	return m_mapZones[zone][channel]->PushMoveVector(pEntity);
}

void CZoneManager::PopZoneMoveVector(CEntity* pEntity)
{
	int channel = pEntity->GetChannel();
	int zone = pEntity->GetZoneID();

	if (!IsValidChannelZone(channel, zone))
		return;

	CZoneBasic* pZone = (CZoneBasic*)m_mapZones[zone][channel];
	pZone->PopMoveVector(pEntity);
}

CZoneBasic* CZoneManager::GetZone(int Channel, int ZoneID)
{
	if (m_mapZones.find(ZoneID) == m_mapZones.end())
		return nullptr;

	if (Channel < 0 || static_cast<size_t>(Channel) >= m_mapZones[ZoneID].size())
		return nullptr;

	return m_mapZones[ZoneID][Channel];
}

void CZoneManager::Log()
{
	ULONGLONG nNow = GetTickCount64();
	if (nNow - m_iLogTime < m_iLogDelayTime)
		return;

	m_iLogTime = nNow;

	std::unordered_map<int, std::vector<CZoneBasic*>>::iterator biter = m_mapZones.begin();
	std::unordered_map<int, std::vector<CZoneBasic*>>::iterator eiter = m_mapZones.end();
	g_LogServer.ILog("===================================================");
	for (biter; biter != eiter; ++biter)
	{
		int nLoop = static_cast<int>(biter->second.size());
		std::string  buffer;
		std::ostringstream stream;
		stream << "ZoneID[" << biter->first << "]";
		for (int i = 0; i < nLoop; i++)
		{
			stream << "Channel[" << i << "]\t";
			stream << "Count [ " << biter->second[i]->GetCurCnt() << " ]";
		}
		buffer.append(stream.str());
		g_LogServer.ILog(buffer.c_str());
	}
	g_LogServer.ILog("===================================================");
}

#ifdef __ZONE_HANDOFF__
bool EnqueueChangeJob(int id, int zone, ZONE_CHANGE_JOB& job)
{
	if (job.pPlayer == nullptr)
		return false;

	CZoneBasic* pZone = g_ZoneManager.GetZone(id, zone);
	if (pZone == nullptr)
		return false;
	
	return pZone->Enqueue(job);
}
#endif
