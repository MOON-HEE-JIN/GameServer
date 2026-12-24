#include "CGrid.h"

#include "../PacketProc.h"
#include "../NetWork/CNetServer.h"
#include "../NetWork/CNetChatServer.h"
#include "../CPlayer.h"
#include "../Log/CLog.h"
#include "../Zone/CGridZone.h"

#include "../Stub/GameClient.StructDef.g.h"
#include "../Stub/ChatGame.StructDef.g.h"

#include "../Stub/GameClient.EnumDef.g.h"

namespace
{
	class GridGuard
	{
		CRITICAL_SECTION& cs;
	public:
		explicit GridGuard(CRITICAL_SECTION& section) : cs(section) { EnterCriticalSection(&cs); }
		~GridGuard() { LeaveCriticalSection(&cs); }
		GridGuard(const GridGuard&) = delete;
		GridGuard& operator=(const GridGuard&) = delete;
	};
}

static PacketProc proc;
using namespace Rpc::ChatGame;

CGrid::CGrid()
{
	// 매 Tick 사용하는 완료/전환 버퍼를 재사용해 이동 Entity 수에 따른 반복 할당을 줄인다.
	m_vecCompleteMove.reserve(128);
	m_vecGridTransfer.reserve(32);

	InitializeCriticalSection(&m_csGrid);
}

CGrid::~CGrid()
{
	DeleteCriticalSection(&m_csGrid);
}

void CGrid::EntityMoveRun()
{
	const std::vector<CEntity*>& vec = m_vecMove.GetVector();
	int Loop = m_vecMove.GetSize();

	m_vecCompleteMove.clear();
	m_vecGridTransfer.clear();
	for (int i = 0; i < Loop; i++)
	{
		bool ret = vec[i]->MoveUpdate();
		
		// true. 이동이 완료된 상태
		if(ret)
			m_vecCompleteMove.push_back(vec[i]);

		// Move 완료 여부와 상관 없이 Tile, Grid Update
		COORDINATE curTilePos = vec[i]->GetTilePos();
		COORDINATE newTilePos = m_parent->CalCoord(vec[i]->GetPosition());

		if (curTilePos == newTilePos)
			continue;

		// Tile 변경
		CTile* pCurTile = m_parent->GetTile(curTilePos);
		CTile* pNewTile = m_parent->GetTile(newTilePos);
		if (pCurTile == nullptr || pNewTile == nullptr)
		{
			g_LogGame.ELog("ERROR Change Tile Entity:%d", vec[i]->GetID());
			continue;
		}

		if (pCurTile->GetManagementGrid() == pNewTile->GetManagementGrid())
		{
			// 같은 Grid의 Tile 변경은 현재 Thread에서 제거와 등록을 원자적인 순서로 처리한다.
			if (!pCurTile->RemovePlayer(vec[i]))
				continue;
			if (!pNewTile->AddPlayer(vec[i]))
			{
				pCurTile->AddPlayer(vec[i]);
				g_LogGame.ELog("ERROR Change Tile Rollback Entity:%d", vec[i]->GetID());
				continue;
			}
			m_parent->EnqueueAOIJob(eAOIJobType::AOI_MOVE, vec[i], curTilePos);
		}
		else
		{
			CGrid* pNewGrid = m_parent->GetGrid(pNewTile->GetManagementGrid());
			if(pNewGrid == nullptr)
			{
				g_LogGame.ELog("ERROR Change Thread GridID : %d", pNewTile->GetManagementGrid());
				continue;
			}
			// 다른 Grid 전환은 순회 종료 후 기존 Move Vector를 안전하게 수정하도록 지연한다.
			m_vecGridTransfer.push_back({ vec[i], pNewGrid, pCurTile });
			vec[i]->AddQueRef();
		}
	}

	Loop = static_cast<int>(m_vecCompleteMove.size());
	for (int i = 0; i < Loop; i++)
	{
		m_vecMove.RemoveEntity(m_vecCompleteMove[i]);
	}
}

void CGrid::ApplyGridMoves()
{
	// Only the source worker drains this batch, outside its single-grid lock.
	for (const auto& move : m_vecGridTransfer)
	{
		CEntity* entity = move.pEntity;
		CGrid& dest = *move.pNewGrid;
		{
			// Both directions acquire the same pair in ascending grid ID order.
			GridGuard first(m_iID < dest.m_iID ? m_csGrid : dest.m_csGrid);
			GridGuard second(m_iID < dest.m_iID ? dest.m_csGrid : m_csGrid);
			CPlayer* player = entity->GetType() == eENTITY_TYPE::ENTITY_PLAYER
				? static_cast<CPlayer*>(entity) : nullptr;
			if (entity->GetGridID() == m_iID && m_vecPlayer.Contains(entity)
				&& entity->GetTilePos() == move.pSourceTile->GetCoord()
				&& (!player || !player->GetRelease())
				&& !MoveToGrid(entity, move.pSourceTile, dest))
			{
				g_LogGame.ELog("ERROR Grid move Entity:%d From:%d To:%d", entity->GetID(), m_iID, dest.m_iID);
				if (player)
					g_Net.PlayerDisConnect(player->GetSessionHandle());
			}
		}
		entity->ReleaseQueRef();
	}
	m_vecGridTransfer.clear();
}

bool CGrid::MoveToGrid(CEntity* entity, CTile* source, CGrid& dest)
{
	// Both grids are locked. Publish routing only after all registrations succeed.
	CTile* target = m_parent->GetTile(entity->GetPosition());
	if (!target || target->GetManagementGrid() != dest.m_iID || !dest.m_vecPlayer.AddEntity(entity))
		return false;

	const bool moving = entity->GetMoveState() == eMOVESTATE::MOVEING;
	if (moving && !dest.m_vecMove.AddEntity(entity))
	{
		dest.m_vecPlayer.RemoveEntity(entity);
		return false;
	}

	const bool targetAdded = target->AddPlayer(entity);
	const bool sourceRemoved = targetAdded && source->RemovePlayer(entity);
	if (!sourceRemoved || !DetachPlayer(entity))
	{
		if (targetAdded)
		{
			if (!target->RemovePlayer(entity))
				g_LogGame.ELog("ERROR Grid move target rollback Entity:%d", entity->GetID());
			if (sourceRemoved && !source->AddPlayer(entity))
				g_LogGame.ELog("ERROR Grid move source rollback Entity:%d", entity->GetID());
			entity->SetTilePos(source->GetCoord());
		}
		if (moving)
			dest.m_vecMove.RemoveEntity(entity);
		dest.m_vecPlayer.RemoveEntity(entity);
		return false;
	}

	entity->SetGridID(dest.m_iID);
	m_parent->EnqueueAOIJob(eAOIJobType::AOI_MOVE, entity, source->GetCoord());
	dest.NotifyGridLocation(entity);
	return true;
}

bool CGrid::ProcessLeaveJob(st_GridJob& msg)
{
	CEntity* pEntity = msg.pEntity;
	CPlayer* player = static_cast<CPlayer*>(pEntity);
	int GridID = pEntity->GetGridID();
	if (GridID != m_iID)
	{
		CGrid* pRoutingGrid = m_parent->GetGrid(GridID);
		if (pRoutingGrid != nullptr)
		{
			pRoutingGrid->EnqueueLeave(player, msg.destination);
		}
		else if (msg.destination || !(pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER &&
			static_cast<CPlayer*>(pEntity)->GetRelease() && pEntity->GetGridID() < 0))
		{
			if (msg.destination)
				msg.destination->SubCount();
			g_LogGame.ELog("ERROR Leave Route Entity:%d Route:%d Grid:%d",
				pEntity->GetID(), GridID, pEntity->GetGridID());
			if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER)
				g_Net.PlayerDisConnect(static_cast<CPlayer*>(pEntity)->GetSessionHandle());
		}
		return true;
	}

	// Teleport registration may still be queued.
	if (!m_vecPlayer.Contains(pEntity))
	{
		m_deferredEntity.push_back(msg);
		return false;
	}

	pEntity->StopMovement();
	if (!OnLeaveGrid(pEntity, pEntity->GetTilePos()))
	{
		if (msg.destination)
			msg.destination->SubCount();
		g_Net.PlayerDisConnect(player->GetSessionHandle());
		return true;
	}

#ifdef __ZONE_HANDOFF__
	if (CZoneBasic* destination = msg.destination)
	{
		ZONE_CHANGE_JOB ack(eZONESTATUS::LEAVE, player,
			destination->GetChannel(), destination->GetZoneID(),
			m_parent->GetChannel(), m_parent->GetZoneID(), true, true);
		if (!destination->Enqueue(ack))
		{
			destination->SubCount();
			g_Net.PlayerDisConnect(player->GetSessionHandle());
		}
	}
#endif
	return true;
}

void CGrid::EntityEnterJobRun()
{
	// Deferred leave jobs retain their queue reference until teleport registration.
	int deferredLoop = static_cast<int>(m_deferredEntity.size());
	for (int i = 0; i < deferredLoop; i++)
	{
		m_queueEntityEnters.Push(m_deferredEntity.front());
		m_deferredEntity.pop_front();
	}

	st_GridJob msg;
	while (m_queueEntityEnters.POP(msg))
	{
		CEntity* pEntity = msg.pEntity;
		if (pEntity == nullptr)
			continue;

		switch (msg.type)
		{
		case EGRID_MSG_TYPE::GRID_MSG_LEAVE:
			if (!ProcessLeaveJob(msg))
				continue;
			break;
		case EGRID_MSG_TYPE::GRID_MSG_TELEPORT:
		{
			if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER &&
				static_cast<CPlayer*>(pEntity)->GetRelease())
			{
				pEntity->ClearGridID(m_iID);
				break;
			}

			if (GridEnter(pEntity))
			{
				// 등록 직후 연결 종료와 경합한 경우 대상 Grid에 고아 Entity를 남기지 않는다.
				if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER &&
					static_cast<CPlayer*>(pEntity)->GetRelease())
				{
					GridLeave(pEntity);
					break;
				}
			}
			else
			{
				pEntity->ClearGridID(m_iID);
				if (!static_cast<CPlayer*>(pEntity)->GetRelease())
					g_Net.PlayerDisConnect(static_cast<CPlayer*>(pEntity)->GetSessionHandle());
			}
		}
			break;
		default:
			g_LogGame.ELog("ERROR msg Change Grid type: %d", msg.type);
			break;
		}

		// EnqueueEntityJob 에서 획득한 작업 참조를 반환한다.
		pEntity->ReleaseQueRef();
	}
}


bool CGrid::RemoveForTeleport(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	return pEntity->GetGridID() == m_iID && DetachFromTile(pEntity, pEntity->GetTilePos());
}

void CGrid::GridSpawn(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	OnSpawnGrid(pEntity);
}

bool CGrid::GridEnter(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	if (!OnEnterGrid(pEntity))
		return false;

	return m_parent->EnqueueAOIJob(eAOIJobType::AOI_IN, pEntity);
}

bool CGrid::GridLeave(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	return pEntity->GetGridID() == m_iID && OnLeaveGrid(pEntity, pEntity->GetTilePos());
}

void CGrid::OnSpawnGrid(CEntity* pEntity)
{
	// Grid와 Tile 등록이 모두 성공한 경우에만 Spawn 완료 상태를 공개한다.
	if (!OnEnterGrid(pEntity))
	{
		if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER)
			g_Net.PlayerDisConnect(static_cast<CPlayer*>(pEntity)->GetSessionHandle());
		return;
	}

	if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER)
	{
		CPlayer* pPlayer = (CPlayer*)pEntity;
		// 새로운 Zone 에 입장 완료
		pEntity->SetZoneStatus(eZONESTATUS::STABLE);
		{
			st_STC_ChangeZone pack{};
			pack.ret = 0;
			pack.channel = pPlayer->GetChannel();
			pack.zone = pPlayer->GetZoneID();
			pack.spawn = pPlayer->GetPosition();
			pPlayer->SendPacket(pack);
		}
	}
	m_parent->EnqueueAOIJob(eAOIJobType::AOI_IN, pEntity);
}

bool CGrid::OnEnterGrid(CEntity* pEntity)
{
	CTile* pTile = m_parent->GetTile(pEntity->GetPosition());
	if (pTile == nullptr || pTile->GetManagementGrid() != m_iID)
	{
		g_LogGame.ELog("ERROR EnterZone Grid:%d", m_iID);
		return false;
	}

	if (!AddPlayer(pEntity))
	{
		g_LogGame.ELog("ERROR Duplicate EnterGrid Entity:%d", pEntity->GetID());
		return false;
	}

	if (pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER &&
		static_cast<CPlayer*>(pEntity)->GetRelease())
	{
		RemovePlayer(pEntity);
		return false;
	}

	if (!pTile->AddPlayer(pEntity))
	{
		RemovePlayer(pEntity);
		g_LogGame.ELog("ERROR Duplicate EnterTile Entity:%d", pEntity->GetID());
		return false;
	}

	NotifyGridLocation(pEntity);
	return true;
}

void CGrid::NotifyGridLocation(CEntity* pEntity)
{
	if (pEntity->GetType() != eENTITY_TYPE::ENTITY_PLAYER)
		return;

	CPlayer* pPlayer = (CPlayer*)pEntity;
	st_STC_Notify_Location req;
	req.uniqueId = pPlayer->GetAuth();
	req.channel = pPlayer->GetChannel();
	req.zone = pPlayer->GetZoneID();
	req.grid = pPlayer->GetGridID();
	
	g_ChatNet.SendPacket(req);
}

bool CGrid::OnLeaveGrid(CEntity* pEntity, const COORDINATE& sourceTile)
{
	if (!DetachFromTile(pEntity, sourceTile))
		return false;
	pEntity->ClearGridID(m_iID);
	return true;
}

bool CGrid::DetachFromTile(CEntity* pEntity, const COORDINATE& sourceTile)
{
	// 비동기 작업에 저장한 Tile을 사용해 실제 소유 Tile에서 제거한다.
	COORDINATE tilePos = sourceTile;
	if (tilePos.X < 0 || tilePos.Z < 0)
		tilePos = pEntity->GetTilePos();
	CTile* pTile = m_parent->GetTile(tilePos);
	if (pTile == nullptr || pTile->GetManagementGrid() != m_iID || !m_vecPlayer.Contains(pEntity))
		return false;

	bool bTileRemoved = pTile->RemovePlayer(pEntity);
	bool bGridRemoved = bTileRemoved && DetachPlayer(pEntity);

	if (!bTileRemoved || !bGridRemoved)
	{
		// 부분 제거로 Entity가 고아가 되지 않도록 원래 컨테이너를 복원한다.
		if (bTileRemoved)
			pTile->AddPlayer(pEntity);
		g_LogGame.ELog("ERROR LeaveGrid Entity:%d Tile:%d Grid:%d",
			pEntity->GetID(), bTileRemoved, bGridRemoved);
		return false;
	}

	const bool released = pEntity->GetType() == eENTITY_TYPE::ENTITY_PLAYER &&
		static_cast<CPlayer*>(pEntity)->GetRelease();
	m_parent->EnqueueAOIJob(released ? eAOIJobType::AOI_REMOVE : eAOIJobType::AOI_OUT, pEntity);
	pEntity->GetAOIManager()->Leave();
	return true;
}

void CGrid::Init(int id, CGridZone* pParent)
{
	m_iID = id;
	m_parent = pParent;
	m_iRunID = pParent->GetProcID();
}

void CGrid::EnqueueProcJob(PROC_MSG& msg)
{
	m_queueProc.Enqueue(msg);
}

void CGrid::RerouteProcJob(PROC_MSG& job)
{
	m_queueReroutedProc.Push(job);
}

void CGrid::EnqueueLeave(CPlayer* player, CZoneBasic* destination)
{
	player->AddQueRef();
	m_queueEntityEnters.Push({ EGRID_MSG_TYPE::GRID_MSG_LEAVE, player, destination });
}

void CGrid::EnqueueEntityJob(int type, CEntity* pEntity)
{
	if (pEntity == nullptr)
		return;
	pEntity->AddQueRef();
	m_queueEntityEnters.Push({ type, pEntity });
}

bool CGrid::AddMoveVector(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	return m_vecMove.AddEntity(pEntity);
}

void CGrid::RemoveMoveVector(CEntity* pEntity)
{
	GridGuard guard(m_csGrid);
	m_vecMove.RemoveEntity(pEntity);
}

void CGrid::ProcessProcJob(PROC_MSG& job, bool rerouted)
{
	GridGuard guard(m_csGrid);
	CPlayer* pPlayer = g_Net.GetPlayer(job.PlayerHandle, job.SessionHandle);
	if (pPlayer == nullptr)
		return;

	if (pPlayer->GetZoneStatus() != eZONESTATUS::STABLE
		|| pPlayer->GetZoneID() != m_parent->GetZoneID()
		|| pPlayer->GetChannel() != m_parent->GetChannel())
	{
		st_STC_ChangeingZone res;
		res.ret = ERROR_CODE::ZONE_CHANEING;
		res.type = job.type;

		pPlayer->SendPacket(res);
		return;
	}
	
	int GridID = pPlayer->GetGridID();
	if (GridID != m_iID)
	{
		CGrid* pRoutingGrid = m_parent->GetGrid(GridID);
		if (pRoutingGrid != nullptr)
		{
			pRoutingGrid->RerouteProcJob(job);
		}
		else
		{
			g_LogGame.ELog("ERROR MessageRerouting Player:%d RouteGrid:%d OwnerGrid:%d",
				pPlayer->GetID(), GridID, pPlayer->GetGridID());
			
			st_STC_ChangeingZone res;
			res.ret = ERROR_CODE::GRID_NOT_FOUND;
			res.type = job.type;

			pPlayer->SendPacket(res);
		}
		return;
	}

	// 패킷 목적지는 이미 대상 Grid지만 실제 컨테이너 등록은 아직 진행 중이다.
	if (!m_vecPlayer.Contains(pPlayer))
	{
		if (rerouted)
			m_deferredReroutedProc.push_back(job);
		else
			m_deferredProc.push_back(job);
		return;
	}

	proc.DO_GAME_Proc(job.type, pPlayer, job.packet);
}

void CGrid::ProcessPacket()
{
	PROC_MSG job;

	// Route 변경 직전에 기존 Grid로 들어간 패킷이 새 Grid로 직접 라우팅된 패킷보다
	// 먼저 처리되도록 reroute/deferred queue를 분리한다.
	int ReroutedDeferredLoop = static_cast<int>(m_deferredReroutedProc.size());
	for (int i = 0; i < ReroutedDeferredLoop; i++)
	{
		job = std::move(m_deferredReroutedProc.front());
		m_deferredReroutedProc.pop_front();
		ProcessProcJob(job, true);
	}

	while (m_queueReroutedProc.POP(job))
		ProcessProcJob(job, true);

	int DeferredLoop = static_cast<int>(m_deferredProc.size());
	for (int i = 0; i < DeferredLoop; i++)
	{
		job = std::move(m_deferredProc.front());
		m_deferredProc.pop_front();
		ProcessProcJob(job, false);
	}

	while (m_queueProc.TryDequeue(job))
		ProcessProcJob(job, false);
}

void CGrid::Update()
{
	{
		GridGuard guard(m_csGrid);
		EntityEnterJobRun();
		EntityMoveRun();
	}

	ApplyGridMoves();

	GridGuard guard(m_csGrid);

	// Grid 이동과 동시에 두 스레드가 같은 큐를 소비하지 않도록 잠금 안에서 처리한다.
	for (CEntity* pEntity : m_vecPlayer.GetVector())
		pEntity->GetAOIManager()->Update();
}

bool CGrid::AddPlayer(CEntity* pEntity)
{
	if (!m_vecPlayer.AddEntity(pEntity))
		return false;

	// Grid 컨테이너 등록 성공 후에만 외부에서 조회하는 소유 GridID를 갱신한다.
	pEntity->SetGridID(m_iID);
	return true;
}

bool CGrid::RemovePlayer(CEntity* pEntity)
{
	if (!DetachPlayer(pEntity))
		return false;
	
	// 소유 Grid 제거 후 패킷 라우팅이 이전 Grid로 되돌아가지 않도록 ID를 비운다.
	pEntity->ClearGridID(m_iID);

	return true;
}

bool CGrid::DetachPlayer(CEntity* pEntity)
{
	if (!m_vecPlayer.RemoveEntity(pEntity))
		return false;

	m_vecMove.RemoveEntity(pEntity);

	return true;
}
