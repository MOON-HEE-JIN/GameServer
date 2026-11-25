#include "CZoneBasic.h"

#include "../NetWork/CNetServer.h"
#include "../ZoneManager/CZoneManager.h"
#include "../Log/CLog.h"
#include "../Stub/GameClient.EnumDef.g.h"

using namespace Rpc::GameClient;

static constexpr int DEFAULT_TILE_SIZE = 64;

namespace
{
	void SendZoneChangeResult(CPlayer* pPlayer, int ret, int channel, int zone, const st_Vector3F& spawn)
	{
		st_STC_ChangeZone packet{};
		packet.ret = ret;
		packet.channel = channel;
		packet.zone = zone;
		packet.spawn = spawn;
		pPlayer->SendPacket(packet);
	}

	class CZoneJobRef
	{
	public:
		explicit CZoneJobRef(CPlayer* pPlayer) : m_pPlayer(pPlayer) {}
		~CZoneJobRef() { m_pPlayer->ReleaseMagRef(); }

	private:
		CPlayer* m_pPlayer;
	};
}

CZoneBasic::CZoneBasic(int channel, int ZoneID, int ProcID, int Maximum)
	: CZoneBase(channel, ZoneID, ProcID, Maximum)
{
	m_stSpawnPos.Zero();
}

CZoneBasic::~CZoneBasic()
{
}

void CZoneBasic::Init(int type, int width, int height)
{
	m_iWidth = width;
	m_iHeight = height;
}

void CZoneBasic::ChangeZoneProcess()
{
	ZONE_CHANGE_JOB job;

	while (m_queue.TryDequeue(job))
	{
		CPlayer* pPlayer = job.pPlayer;
		if (pPlayer == nullptr)
			continue;
		CZoneJobRef jobRef(pPlayer);

		// Player가 종료 중이면 전환 예약을 되돌린 뒤 관련 작업을 버린다.
		if (pPlayer->GetRelease() && job.type != eZONESTATUS::RELEASE)
		{
			if (job.type == eZONESTATUS::LOGIN)
			{
				RollbackPush();
			}
			else if ((job.type == eZONESTATUS::ENTER && job.ack) ||
				job.type == eZONESTATUS::LEAVE)
			{
				CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
				if (pToZone != nullptr)
					pToZone->RollbackPush();
			}
			continue;
		}

		ZONE_CHANGE_JOB req = job;
		
		switch (job.type)
		{
		case NONE:
		case STABLE:
			break;
		case LOGIN:
		{
			if (!EnterZone(pPlayer))
			{
				RollbackPush();
				g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
				break;
			}

			pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
			SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_ERROR,
				job.toID, job.toZone, GetSpawnPos());
		}
			break;
		case ENTER:
		{
			// To --> From Zone 으로 Enter 응답 
			if (job.ack)
			{
				if (job.ret)
				{
					// Zone Enter 성공
					pPlayer->SetZoneStatus(eZONESTATUS::ENTER); // Leave -> Enter 변경

					// 자신 Zone 에게 Leave 요청 보내기
					// 여기서 Leave 를 처리해도 되지만 규칙성을 위해서 넣어준다
					req.type = eZONESTATUS::LEAVE;
					req.ack = false;
					if (!Enqueue(req))
					{
						CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
						if (pToZone != nullptr)
							pToZone->RollbackPush();
						pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
						SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_FIND_PID,
							job.toID, job.toZone, st_Vector3F{});
					}
				}
				else
				{
					// Zone Enter 실패
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_FIND_PID,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
			// From --> To Zone 으로 Enter 요청
			else
			{
				bool bRet = TryPush(pPlayer);
				// From Zone 에서 응답 보내기
				req.ack = true;
				req.ret = bRet;
				if (!EnqueueChangeJob(job.fromID, job.fromZone, req))
				{
					if (bRet)
						RollbackPush();
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_FIND_PID,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
		}
		break;
		case LEAVE:
		{
			// From Zone 에서 Leave 완료 To Zone 에 넣어주기
			if (job.ack)
			{
				if (!job.ret)
				{
					RollbackPush();
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_FIND_PID,
						job.toID, job.toZone, st_Vector3F{});
					break;
				}

				if (!EnterZone(pPlayer))
				{
					RollbackPush();
					g_LogServer.ELog("Zone enter failed after source leave. Player:%d To:%d/%d",
						pPlayer->GetID(), job.toID, job.toZone);
					g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
					break;
				}

				// MainWorld는 Grid/Tile 등록이 끝난 뒤 성공 응답과 STABLE 상태를 공개한다.
				if (!HasGrids())
				{
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_ERROR,
						job.toID, job.toZone, GetSpawnPos());
				}
			}
			else
			{
				CZoneBasic* destination = g_ZoneManager.GetZone(job.toID, job.toZone);
				bool bRet = destination && LeaveForTransfer(pPlayer, destination);
				if (bRet && HasGrids())
					break; // The owning Grid acknowledges after removing both memberships.
				req.ack = true;
				req.ret = bRet;
				// To Zone 에게 Leave 완료를 보낸다
				if (!EnqueueChangeJob(job.toID, job.toZone, req))
				{
					CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
					if (pToZone != nullptr)
						pToZone->RollbackPush();

					bool restored = !bRet;
					if (bRet && TryPush(pPlayer))
					{
						restored = EnterZone(pPlayer);
						if (!restored)
							RollbackPush();
					}

					if (!restored)
					{
						g_LogServer.ELog("Zone restore failed after ack enqueue failure. Player:%d From:%d/%d",
							pPlayer->GetID(), job.fromID, job.fromZone);
						g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
						break;
					}
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_FIND_PID,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
		}
		break;
		case RELEASE:
		{
			// ack == true 이전 Zone 관리가 아니라서 다시 보내는것
			if (job.ack)
			{
				if (LeaveZone(pPlayer))
				{
					//CNetServer::DecrementProcCount(m_ID);
					g_Net.FreePlayer(pPlayer);
				}
				else
				{
					g_Net.FreePlayer(pPlayer);
					g_LogServer.ELog("Error Release Zone");
				}
			}
			else
			{
				if (!LeaveZone(pPlayer))
				{
					// 해당 Zone 에서 관리하지 않음
					req.ack = true;
					if (!EnqueueChangeJob(job.fromID, pPlayer->GetZoneID(), req))
						g_Net.FreePlayer(pPlayer);
				}
				else
					g_Net.FreePlayer(pPlayer);
			}
		}
		break;
		default:
			break;
		}
	}
}

void CZoneBasic::Process()
{
}

bool CZoneBasic::EnterZone(CPlayer* pPlayer)
{
	if (pPlayer == nullptr)
		return false;

	if (!m_vecEntitys.AddEntity(pPlayer))
		return false;

	if (!TryChangeZone(pPlayer->GetSessionHandle(), GetProcID()))
	{
		m_vecEntitys.RemoveEntity(pPlayer);
		return false;
	}

	pPlayer->SetZoneID(GetChannel(), GetZoneID());
	pPlayer->SetZone(this);

	OnEnterZone(pPlayer);
	return true;
}

bool CZoneBasic::LeaveZone(CPlayer* pPlayer)
{
	return LeaveForTransfer(pPlayer, nullptr);
}

bool CZoneBasic::LeaveForTransfer(CPlayer* player, CZoneBasic* destination)
{
	if (!player)
		return false;

	CGrid* grid = GetGrid(player->GetRoutingGridID());
	if (HasGrids() && !grid)
	{
		// A disconnect can reach the zone while the spawn job is still queued.
		CTile* tile = GetTile(player->GetPosition());
		if (tile)
			grid = GetGrid(tile->GetManagementGrid());
	}
	if (HasGrids() && destination && !grid)
		return false;
	if (!m_vecEntitys.RemoveEntity(player))
		return false;
	if (!SubCount())
		g_LogServer.ELog("Zone count underflow. Channel:%d Zone:%d", GetChannel(), GetZoneID());

	if (grid)
		grid->EnqueueLeave(player, destination);
	else if (!HasGrids())
		player->MoveStop(player->GetPosition());
	return true;
}

bool CZoneBasic::Enqueue(ZONE_CHANGE_JOB& job)
{
	if (!m_bActive.load() || job.pPlayer == nullptr)
		return false;

	job.pPlayer->AddMagRef();
	m_queue.Enqueue(std::move(job));
	return true;
}

bool CZoneBasic::TryPush(CPlayer* pPlayer)
{
	if (pPlayer == nullptr)
	{
		g_LogGame.ELog("ERROR pPlayer == nullptr CZoneBase::TryPush");
		return false;
	}

	if (!TryAddCount())
	{
		g_LogGame.ELog("ERROR MaximumUser %d == m_iCurCnt %d  CZoneBase::TryPush", GetMaximum(), GetCurCnt());
		return false;
	}
	return true;
}

bool CZoneBasic::TryEnterZone()
{
	return GetCurCnt() < GetMaximum();
}

void CZoneBasic::BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer)
{
	if (HasGrids())
	{
		BroadcastTiles(pPacket, pivot, pPlayer);
		return;
	}
	int nLoop = m_vecEntitys.GetSize();
	const std::vector<CEntity*>& m_vecPlayers = m_vecEntitys.GetVector();
	for (int i = 0; i < nLoop; i++)
	{
		if (m_vecPlayers[i] == pPlayer)
			continue;

		CPlayer* pSendPlayer = dynamic_cast<CPlayer*>(m_vecPlayers[i]);
		if (pSendPlayer == nullptr)
			continue;

		pSendPlayer->SendPacket(pPacket);
	}
}

void CZoneBasic::InitGrids(int width, int height, int gridColumns, int gridRows)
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

void CZoneBasic::OnEnterZone(CPlayer* pPlayer)
{
	if (!HasGrids() || pPlayer == nullptr)
		return;

	st_Vector3F spawnPos = GetSpawnPos();
	if (spawnPos == st_Vector3F{ 0, 0, 0 })
	{
		g_LogGame.ELog("ERROR SpawnPoint 0 0 0, Temp Pos 32 0 32");
		spawnPos = st_Vector3F{ 32, 0, 32 };
	}
	pPlayer->StopMovement();
	pPlayer->SetPosition(spawnPos);

	CTile* pTile = GetTile(pPlayer->GetPosition());
	if (pTile == nullptr)
	{
		g_LogGame.ELog("ERROR Enter Zone Invalid Position");
		return;
	}

	int GridID = pTile->GetManagementGrid();

	if (!IsValidGridID(GridID))
	{
		g_LogGame.ELog("ERROR Enter Zone");
		return;
	}
	CGrid* pCGrid = GetGrid(GridID);
	// 최초 TilePos는 Grid 등록 과정에서 확정되므로 위치로 계산한 Grid에 Spawn을 위임한다.
	pCGrid->EnqueueEntityJob(EGRID_MSG_TYPE::GRID_MSG_SPAWN, pPlayer);
}

bool CZoneBasic::Teleport(CPlayer* pPlayer, st_Vector3F pos)
{
	if (!HasGrids())
		return true;

	CTile* pNewTile = GetTile(pos);

	if (pNewTile == nullptr)
		return false;

	g_LogGame.DLog("REQ Teleport Pos [%f, %f, %f]  NewTile [%d, %d]", pos.X, pos.Y, pos.Z, pNewTile->GetCoord().X, pNewTile->GetCoord().Z);

	CGrid* pCurGrid = GetGrid(pPlayer->GetGridID());
	CGrid* pNewGrid = GetGrid(pNewTile->GetManagementGrid());
	if (pCurGrid == nullptr || pNewGrid == nullptr)
		return false;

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

	return true;
}

bool CZoneBasic::PushMoveVector(CEntity* pEntity)
{
	CGrid* pCurGrid = GetGrid(pEntity->GetGridID());

	if (pCurGrid == nullptr)
		return false;

	if (!pCurGrid->AddMoveVector(pEntity))
		return false;

	//g_LogGame.DLog("Push MoveVector EntityID : %d, GridID : %d", pEntity->GetID(), pEntity->GetGridID());
	return true;
}

void CZoneBasic::PopMoveVector(CEntity* pEntity)
{
	CGrid* pCurGrid = GetGrid(pEntity->GetGridID());

	if (pCurGrid == nullptr)
		return;

	pCurGrid->RemoveMoveVector(pEntity);

	//g_LogGame.DLog("Pop MoveVector EntityID : %d, GridID : %d", pEntity->GetID(), pEntity->GetGridID());
}

void CZoneBasic::BroadcastTiles(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer)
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

COORDINATE CZoneBasic::CalCoord(st_Vector3F pos)
{
	return { static_cast<int>(pos.X) / DEFAULT_TILE_SIZE, static_cast<int>(pos.Z) / DEFAULT_TILE_SIZE };
}

CTile* CZoneBasic::GetTile(st_Vector3F pos)
{
	// 월드 최대 좌표는 마지막 Tile의 다음 경계이므로 범위에서 제외한다.
	if (pos.X < 0 || pos.X >= m_iWidth || pos.Z < 0 || pos.Z >= m_iHeight)
		return nullptr;

	return GetTile(CalCoord(pos));
}

CTile* CZoneBasic::GetTile(const COORDINATE& coord)
{
	if (coord.Z < 0 || coord.Z >= m_iTileCountH || coord.X < 0 || coord.X >= m_iTileCountW)
		return nullptr;

	return m_vecTiles[coord.Z * m_iTileCountW + coord.X].get();
}

CGrid* CZoneBasic::GetGrid(int id)
{
	if (!IsValidGridID(id))
		return nullptr;

	return m_vecGrids[id].get();
}
