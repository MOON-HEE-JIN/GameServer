#include "CGridZone.h"
#include "../Log/CLog.h"
#include "../Stub/GameClient.EnumDef.g.h"
static constexpr int DEFAULT_TILE_SIZE = 64;

CZoneBasic::TransferResult CGridZone::EnterZone(CPlayer* pPlayer)
{
	// 소속을 변경하기 전에 목적지 Grid를 확인한다.
	st_Vector3F spawnPos = GetSpawnPos();
	if (spawnPos == st_Vector3F{ 0, 0, 0 })
	{
		g_LogGame.ELog("ERROR SpawnPoint 0 0 0, Temp Pos 32 0 32");
		spawnPos = st_Vector3F{ 32, 0, 32 };
	}
	CTile* tile = GetTile(spawnPos);
	CGrid* grid = tile ? GetGrid(tile->GetManagementGrid()) : nullptr;
	if (!grid)
	{
		g_LogGame.ELog("ERROR Enter Zone Invalid Spawn Grid");
		return TransferResult::Failed;
	}
	if (!RegisterPlayer(pPlayer))
		return TransferResult::Failed;
	pPlayer->StopMovement();
	pPlayer->SetPosition(spawnPos);
	grid->EnqueueEntityJob(EGRID_MSG_TYPE::GRID_MSG_SPAWN, pPlayer);
	return TransferResult::PendingGrid;
}

CZoneBasic::TransferResult CGridZone::LeaveForTransfer(CPlayer* player, CZoneBasic* destination)
{
	if (!player)
		return TransferResult::Failed;

#ifdef __GRID_HANDOFF__
	CGrid* grid = GetGrid(player->GetRoutingGridID());
#else
	CGrid* grid = GetGrid(player->GetGridID());
#endif
	
#ifdef __ZONE_HANDOFF__
	if (!grid)
	{
		// A disconnect can reach the zone while the spawn job is still queued.
		CTile* tile = GetTile(player->GetPosition());
		if (tile)
			grid = GetGrid(tile->GetManagementGrid());
	}
	if (destination && !grid)
		return TransferResult::Failed;

	if (!UnregisterPlayer(player))
		return TransferResult::Failed;
#else
	if (grid == nullptr)
		return TransferResult::Failed;
	ZONE_ENTER_JOB job(player, eZONESTATUS::LEAVE, GetChannel(), GetZoneID());
	if(!EnqueueEnterQueue(job))
		return TransferResult::Failed;
#endif

#ifdef __ZONE_HANDOFF__
	if (grid)
	{
		grid->EnqueueLeave(player, destination);
		return TransferResult::PendingGrid;
	}
#else
	grid->DirectLeaveGrid(player);
#endif //__ZONE_HANDOFF__
	return TransferResult::Completed;
}

#ifndef __ZONE_HANDOFF__
CZoneBasic::TransferResult CGridZone::ReleaseForTransfer(CPlayer* player, CZoneBasic* destination)
{
	if (!player)
		return TransferResult::Failed;

	ZONE_ENTER_JOB job(player, eZONESTATUS::LEAVE, GetChannel(), GetZoneID());
	if (!EnqueueEnterQueue(job))
		return TransferResult::Failed;

#ifdef __GRID_HANDOFF__
	CGrid* grid = GetGrid(player->GetRoutingGridID());
#else
	CGrid* grid = GetGrid(player->GetGridID());
#endif

	if (grid == nullptr)
		return TransferResult::Failed;

	grid->EnqueueLeave(player, destination);
	return TransferResult::PendingGrid;
}
#endif

void CGridZone::InitGrids(int width, int height, int gridColumns, int gridRows)
{
	m_iWidth = width;
	m_iHeight = height;

	m_iTileCountW = m_iWidth / DEFAULT_TILE_SIZE;
	m_iTileCountH = m_iHeight / DEFAULT_TILE_SIZE;

	const int tileCount = m_iTileCountH * m_iTileCountW;

	// Tile 을 관리할 Grid
	const int gridCount = gridColumns * gridRows;
	m_vecGrids.resize(gridCount);
	for (int i = 0; i < gridCount; i++)
	{
		m_vecGrids[i] = std::make_unique<CGrid>();
		m_vecGrids[i]->Init(i, this);
	}

	// Grid : Tile 배정
	m_vecTiles.resize(tileCount);

	for (int H = 0; H < m_iTileCountH; H++)
	{
		for (int W = 0; W < m_iTileCountW; W++)
		{
			int tileID = H * m_iTileCountW + W;
			m_vecTiles[tileID] = std::make_unique<CTile>();
			m_vecTiles[tileID]->Init(this, { W,H });

			// Tile의 X/Y 위치로 관리 Grid를 구하고 행 우선 ID로 변환한다.
			const int gridX = (W * gridColumns) / m_iTileCountW;
			const int gridY = (H * gridRows) / m_iTileCountH;
			const int GridID = gridY * gridColumns + gridX;
			m_vecGrids[GridID]->OnRegisterTile(m_vecTiles[tileID].get());
		}
	}
}

bool CGridZone::Teleport(CPlayer* pPlayer, st_Vector3F pos)
{
	CTile* pNewTile = GetTile(pos);

	if (pNewTile == nullptr)
		return false;

	g_LogGame.DLog("REQ Teleport Pos [%f, %f, %f]  NewTile [%d, %d]", pos.X, pos.Y, pos.Z, pNewTile->GetCoord().X, pNewTile->GetCoord().Z);

	CGrid* pCurGrid = GetGrid(pPlayer->GetGridID());
	CGrid* pNewGrid = GetGrid(pNewTile->GetManagementGrid());
	if (pCurGrid == nullptr || pNewGrid == nullptr)
		return false;

#ifdef __GRID_HANDOFF__
	int sourceGridID = pCurGrid->GetID();
	COORDINATE sourceTile = pPlayer->GetTilePos();
	st_Vector3F sourcePosition = pPlayer->GetPosition();
	pPlayer->MoveStop(sourcePosition);
	pPlayer->BeginGridTransfer(pNewGrid->GetID());

	// 대상 Grid 등록 완료 전에는 성공 응답을 보내지 않는다.
	if (!pCurGrid->RemoveForTeleport(pPlayer))
	{
		pPlayer->CompleteGridTransfer();
		return false;
	}

	pPlayer->SetPosition(pos);
	pNewGrid->EnqueueEntityJob(
		EGRID_MSG_TYPE::GRID_MSG_TELEPORT, pPlayer, sourceGridID, sourceTile, sourcePosition);
#else
	pPlayer->MoveStop(pPlayer->GetPosition());
	pPlayer->AddQueRef();
	if (!pCurGrid->RemoveForTeleport(pPlayer))
	{
		pPlayer->ReleaseQueRef();
		return false;
	}
	pPlayer->SetPosition(pos);
	pPlayer->SetGridID(pNewGrid->GetID());
	
	Rpc::GameClient::st_STC_Teleport res{};
	res.ret = Rpc::GameClient::ERROR_CODE::NOT_ERROR;
	res.pos = pPlayer->GetPosition();
	pPlayer->SendPacket(res);

	pNewGrid->EnqueueEntityJob(EGRID_MSG_TYPE::GRID_MSG_TELEPORT, pPlayer);
	pPlayer->ReleaseQueRef();
#endif

	return true;
}

bool CGridZone::PushMoveVector(CEntity* pEntity)
{
	CGrid* pCurGrid = GetGrid(pEntity->GetGridID());

	if (pCurGrid == nullptr)
		return false;

	if (!pCurGrid->AddMoveVector(pEntity))
		return false;

	//g_LogGame.DLog("Push MoveVector EntityID : %d, GridID : %d", pEntity->GetID(), pEntity->GetGridID());
	return true;
}

void CGridZone::PopMoveVector(CEntity* pEntity)
{
	CGrid* pCurGrid = GetGrid(pEntity->GetGridID());

	if (pCurGrid == nullptr)
		return;

	pCurGrid->RemoveMoveVector(pEntity);

	//g_LogGame.DLog("Pop MoveVector EntityID : %d, GridID : %d", pEntity->GetID(), pEntity->GetGridID());
}

void CGridZone::BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer)
{
	// 해당 Player 에게 해당 Grid 에 있는 Player 들의 정보 보내기
	for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
	{
		for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
		{
			CTile* pAOITile = GetTile({ pivot.X + x, pivot.Z + z });
			if (pAOITile == nullptr)
				continue;

			if (pAOITile->GetActiveCount() == 0)
				continue;

			pAOITile->EnqueueBroadCast(pPlayer, pPacket);
		}
	}
}

COORDINATE CGridZone::CalCoord(st_Vector3F pos)
{
	return { static_cast<int>(pos.X) / DEFAULT_TILE_SIZE, static_cast<int>(pos.Z) / DEFAULT_TILE_SIZE };
}

CTile* CGridZone::GetTile(st_Vector3F pos)
{
	// 월드 최대 좌표는 마지막 Tile의 다음 경계이므로 범위에서 제외한다.
	if (pos.X < 0 || pos.X >= m_iWidth || pos.Z < 0 || pos.Z >= m_iHeight)
		return nullptr;

	return GetTile(CalCoord(pos));
}

CTile* CGridZone::GetTile(const COORDINATE& coord)
{
	if (coord.Z < 0 || coord.Z >= m_iTileCountH || coord.X < 0 || coord.X >= m_iTileCountW)
		return nullptr;

	return m_vecTiles[coord.Z * m_iTileCountW + coord.X].get();
}

CGrid* CGridZone::GetGrid(int id)
{
	if (!IsValidGridID(id))
		return nullptr;

	return m_vecGrids[id].get();
}
