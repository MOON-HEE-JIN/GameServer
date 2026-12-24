#include <winsock2.h>
#include "CAOIProcessor.h"
#include "../Zone/CZoneBasic.h"
#include "../NetWork/CNetServer.h"

void CAOIProcessor::Init(int colums, int rows, CZoneBasic*parent)
{
	m_parent = parent;
	m_iColums = colums;
	m_iRow = rows;

	m_vecPlayers.resize(colums);
	for (int i = 0; i < colums; i++)
		m_vecPlayers[i].resize(rows);
}

bool CAOIProcessor::IsValidTile(const COORDINATE& tile) const
{
	return tile.X >= 0 && tile.X < m_iColums && tile.Z >= 0 && tile.Z < m_iRow;
}

bool CAOIProcessor::Enqueue(AOI_JOB& job)
{
	CEntity* pEntity = job.pEntity;
	if (pEntity == nullptr || !IsValidTile(job.tileInfo.tile))
		return false;

	if (job.type == eAOIJobType::AOI_MOVE && !IsValidTile(job.tileInfo.beforetile))
		return false;

	// 접속 종료 후에도 큐 참조를 획득한 객체에 그대로 반환한다.
	job.entityInfo.entityType = pEntity->GetType();
	job.entityInfo.entityID = pEntity->GetID();
	job.entityInfo.session = pEntity->GetSessionHandle();
	pEntity->AddQueRef();
	m_queue.Enqueue(job);
	return true;
}

void CAOIProcessor::EnqueueTileAOI(int tileX, int tileZ, CEntity* pEntity, const AOI_PLAYER_JOB& job)
{
	const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
	for (const AOI_ENTITY_SESSION& other : vec)
	{
		// IN 처리 시 이미 타일에 등록된 자기 자신은 제외한다.
		if (other == job.id)
			continue;

		CEntity* pOther = g_Net.GetPlayer(other.id, other.session);
		if (pOther == nullptr)
			continue;

		pOther->GetAOIManager()->Enqueue(job);
		if (job.type == eAOIJobType::AOI_REMOVE)
			continue;

		AOI_PLAYER_JOB otherjob;
		otherjob.id = other;
		otherjob.type = job.type;
		otherjob.objectType = eENTITY_TYPE::ENTITY_PLAYER;
		pEntity->GetAOIManager()->Enqueue(otherjob);
	}
}

void CAOIProcessor::Update()
{
	AOI_JOB job;
	int dequeueCount = 0;
	while (dequeueCount++ < MAX_AOI_DEQUEUE_COUNT && m_queue.TryDequeue(job))
	{
		CEntity* pEntity = job.pEntity;
		const COORDINATE& tile = job.tileInfo.tile;
		const COORDINATE& beforetile = job.tileInfo.beforetile;
		AOI_ENTITY_SESSION id{ job.entityInfo.entityID, job.entityInfo.session };
		auto& players = m_vecPlayers[tile.X][tile.Z];

		switch (job.type)
		{
		case eAOIJobType::AOI_IN:
		case eAOIJobType::AOI_OUT:
		case eAOIJobType::AOI_REMOVE:
		{
			// 실제로 등록 또는 제거된 경우에만 참조 수와 시야 관계를 변경한다.
			if (job.type == eAOIJobType::AOI_IN)
			{
				if (!players.Add(id))
					break;
				pEntity->AddMagRef();
			}
			else
			{
				if (!players.Remove(id))
					break;
				pEntity->ReleaseMagRef();
			}

			AOI_PLAYER_JOB aoi;
			aoi.type = job.type;
			aoi.objectType = job.entityInfo.entityType;
			aoi.id = id;

			for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
			{
				for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
				{
					COORDINATE target{ tile.X + x, tile.Z + z };
					if (IsValidTile(target))
						EnqueueTileAOI(target.X, target.Z, pEntity, aoi);
				}
			}
		}
			break;
		case eAOIJobType::AOI_MOVE:
		{
			auto& beforePlayers = m_vecPlayers[beforetile.X][beforetile.Z];
			if (!players.Add(id))
				break;

			if (!beforePlayers.Remove(id))
			{
				players.Remove(id);
				break;
			}

			AOI_PLAYER_JOB aoiin;
			aoiin.type = eAOIJobType::AOI_IN;
			aoiin.objectType = job.entityInfo.entityType;
			aoiin.id = id;

			AOI_PLAYER_JOB aoiout = aoiin;
			aoiout.type = eAOIJobType::AOI_OUT;

			int diffX = job.tileInfo.beforetile.X - job.tileInfo.tile.X;
			int diffZ = job.tileInfo.beforetile.Z - job.tileInfo.tile.Z;
			int containsOutX = -1;
			int containsInX = -1;
			int sign = 0;
			if (diffX != 0)
			{
				sign = diffX > 0 ? 1 : -1;
				containsOutX = job.tileInfo.beforetile.X + AOI_VIEW_COUNT * sign;
				containsInX = job.tileInfo.tile.X - AOI_VIEW_COUNT * sign;
				diffX *= sign;
			}

			// 좌우 이동으로 시야에서 벗어나거나 새로 들어오는 타일 처리
			for (int dx = 0; dx < diffX; dx++)
			{
				int tileX = job.tileInfo.beforetile.X + ((AOI_VIEW_COUNT - dx) * sign);
				if (tileX < 0 || tileX >= m_iColums)
					continue;

				for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
				{
					int tileZ = job.tileInfo.beforetile.Z + z;
					if (tileZ < 0 || tileZ >= m_iRow)
						continue;

					EnqueueTileAOI(tileX, tileZ, pEntity, aoiout);
				}
			}

			for (int dx = 0; dx < diffX; dx++)
			{
				int tileX = job.tileInfo.tile.X + ((AOI_VIEW_COUNT - dx) * -sign);
				if (tileX < 0 || tileX >= m_iColums)
					continue;

				for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
				{
					int tileZ = job.tileInfo.tile.Z + z;
					if (tileZ < 0 || tileZ >= m_iRow)
						continue;

					EnqueueTileAOI(tileX, tileZ, pEntity, aoiin);
				}
			}

			sign = 0;
			if (diffZ > 0) // up
			{
				sign = 1;
			}
			else if (diffZ < 0) // down
			{
				diffZ *= -1;
				sign = -1;
			}

			// 상하 이동 처리 시 좌우 이동에서 처리한 열은 제외
			for (int dz = 0; dz < diffZ; dz++)
			{
				int tileZ = job.tileInfo.beforetile.Z + ((AOI_VIEW_COUNT - dz) * sign);
				if (tileZ < 0 || tileZ >= m_iRow)
					continue;
				for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
				{
					int tileX = job.tileInfo.beforetile.X + x;
					if (tileX < 0 || tileX >= m_iColums)
						continue;

					if (tileX == containsOutX)
						continue;

					EnqueueTileAOI(tileX, tileZ, pEntity, aoiout);
				}
			}

			for (int dz = 0; dz < diffZ; dz++)
			{
				int tileZ = job.tileInfo.tile.Z + ((AOI_VIEW_COUNT - dz) * -sign);
				if (tileZ < 0 || tileZ >= m_iRow)
					continue;
				for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
				{
					int tileX = job.tileInfo.tile.X + x;
					if (tileX < 0 || tileX >= m_iColums)
						continue;

					if (tileX == containsInX)
						continue;

					EnqueueTileAOI(tileX, tileZ, pEntity, aoiin);
				}
			}
		}
			break;
		default:
			break;
		}

		pEntity->ReleaseQueRef();
	}
}
