#include <winsock2.h>
#include "CAOIProcessor.h"
#include "../Zone/CZoneBasic.h"
#include "../NetWork/CNetServer.h"

#include <set>

void CAOIProcessor::EnqueueAOI_IN(int tileX, int tileZ, CEntity* pEntity, AOI_PLAYER_JOB& job)
{
	const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
	//	AOI IN
	int loop = vec.size();
	for (int i = 0; i < loop; i++)
	{
		CEntity* pOther = g_Net.GetPlayer(vec[i].id, vec[i].session);
		if (pOther == nullptr)
			continue;
		AOI_PLAYER_JOB otherjob;
		otherjob.id = { vec[i].id, vec[i].session };
		otherjob.type = eAOIJobType::AOI_IN;
		otherjob.objectType = eENTITY_TYPE::ENTITY_PLAYER;

		// 상대방에게 내 AOI_IN 전달
		pOther->GetAOIManager()->Enqueue(job);
		// 나에게 상대방의 AOI_IN 전달
		pEntity->GetAOIManager()->Enqueue(otherjob);
	}
}

void CAOIProcessor::EnqueueAOI_OUT(int tileX, int tileZ, CEntity* pEntity, AOI_PLAYER_JOB& job)
{
	const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
	//	AOI OUT
	int loop = vec.size();
	for (int i = 0; i < loop; i++)
	{
		CEntity* pOther = g_Net.GetPlayer(vec[i].id, vec[i].session);
		if (pOther == nullptr)
			continue;
		AOI_PLAYER_JOB otherjob;
		otherjob.id = { vec[i].id, vec[i].session };
		otherjob.type = eAOIJobType::AOI_OUT;
		otherjob.objectType = eENTITY_TYPE::ENTITY_PLAYER;

		// 상대방에게 내 AOI_OUT 전달
		pOther->GetAOIManager()->Enqueue(job);
		// 나에게 상대방의 AOI_OUT 전달
		pEntity->GetAOIManager()->Enqueue(otherjob);
	}
}

void CAOIProcessor::Init(int colums, int rows, CZoneBasic*parent)
{
	m_parent = parent;
	m_iColums = colums;
	m_iRow = rows;

	m_vecPlayers.resize(colums);
	for (int i = 0; i < colums; i++)
		m_vecPlayers[i].resize(rows);
}

void CAOIProcessor::Update()
{
	AOI_JOB job;
	int dequeueCount = 0;
	while (dequeueCount++ < MAX_AOI_DEQUEUE_COUNT && m_queue.TryDequeue(job))
	{
		AOI_ENTITY_SESSION id{ job.entityInfo.entityID, job.entityInfo.session };

		CEntity* pEntity = nullptr;
		
		if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
			pEntity = g_Net.GetPlayer(job.entityInfo.entityID);
		else if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
		{
			pEntity = nullptr;
		}

		// 접속 종료 시 AOI_REMOVE로 기존 시야 관계 정리
		if (pEntity == nullptr && job.type != eAOIJobType::AOI_REMOVE)
			continue;

		switch (job.type)
		{
		case eAOIJobType::AOI_IN:
			{
				AOI_PLAYER_JOB aoi;
				aoi.type = eAOIJobType::AOI_IN;
				aoi.objectType = job.entityInfo.entityType;
				aoi.id = { job.entityInfo.entityID, job.entityInfo.session };

				for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
				{
					int tileX = job.tileInfo.tile.X + x;
					if (tileX < 0 || tileX >= m_iColums)
						continue;
					for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
					{
						int tileZ = job.tileInfo.tile.Z + z;
						if (tileZ < 0 || tileZ >= m_iRow)
							continue;
						const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
						int loop = vec.size();
						for (int i = 0; i < loop; i++)
						{
							CEntity* pOther = g_Net.GetPlayer(vec[i].id, vec[i].session);
							if (pOther == nullptr)
								continue;
							AOI_PLAYER_JOB otherjob;
							otherjob.id = { vec[i].id, vec[i].session};
							otherjob.type = eAOIJobType::AOI_IN;
							otherjob.objectType = eENTITY_TYPE::ENTITY_PLAYER;

							// 상대방에게 내 AOI_IN 전달
							pOther->GetAOIManager()->Enqueue(aoi);
							// 나에게 상대방의 AOI_IN 전달
							pEntity->GetAOIManager()->Enqueue(otherjob);
						}
					}
				}
				
				bool bAdd = false;
				
				if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
					bAdd = m_vecPlayers[job.tileInfo.tile.X][job.tileInfo.tile.Z].Add(id);
				else if(job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
					bAdd = m_vecMonsters[job.tileInfo.tile.X][job.tileInfo.tile.Z].Add(id);
				
				if(bAdd)
					pEntity->AddMagRef();
			}
			break;
		case eAOIJobType::AOI_OUT:
		{
			AOI_PLAYER_JOB aoi;
			aoi.type = eAOIJobType::AOI_OUT;
			aoi.objectType = job.entityInfo.entityType;
			aoi.id = { job.entityInfo.entityID, job.entityInfo.session };

			bool bRemove = false;

			if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
				bRemove = m_vecPlayers[job.tileInfo.tile.X][job.tileInfo.tile.Z].Remove(id);
			else if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
				bRemove = m_vecMonsters[job.tileInfo.tile.X][job.tileInfo.tile.Z].Remove(id);

			for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
			{
				int tileX = job.tileInfo.tile.X + x;
				if (tileX < 0 || tileX >= m_iColums)
					continue;
				for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
				{
					int tileZ = job.tileInfo.tile.Z + z;
					if (tileZ < 0 || tileZ >= m_iRow)
						continue;
					const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
					int loop = vec.size();
					for (int i = 0; i < loop; i++)
					{
						CEntity* pOther = g_Net.GetPlayer(vec[i].id, vec[i].session);
						if (pOther == nullptr)
							continue;
						AOI_PLAYER_JOB otherjob;
						otherjob.id = { vec[i].id, vec[i].session };
						otherjob.type = eAOIJobType::AOI_OUT;
						otherjob.objectType = eENTITY_TYPE::ENTITY_PLAYER;

						// 상대방에게 내 AOI_OUT 전달
						pOther->GetAOIManager()->Enqueue(aoi);
						// 나에게 상대방의 AOI_OUT 전달
						pEntity->GetAOIManager()->Enqueue(otherjob);
					}
				}
			}

			if(bRemove)
				pEntity->ReleaseMagRef();
		}
			break;
		case eAOIJobType::AOI_MOVE:
		{
			AOI_PLAYER_JOB aoiin;
			aoiin.type = eAOIJobType::AOI_IN;
			aoiin.objectType = job.entityInfo.entityType;
			aoiin.id = id;

			AOI_PLAYER_JOB aoiout = aoiin;
			aoiout.type = eAOIJobType::AOI_OUT;

			job.tileInfo.tile;	// 이동 후 타일 좌표
			job.tileInfo.beforetile; // 이동 전 타일 좌표
			
			bool bRemove = false;
			if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
				bRemove = m_vecPlayers[job.tileInfo.beforetile.X][job.tileInfo.beforetile.Z].Remove(id);
			else if(job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
				bRemove = m_vecMonsters[job.tileInfo.beforetile.X][job.tileInfo.beforetile.Z].Remove(id);

			if (!bRemove)
			{
				// 이전 타일에서 객체를 찾지 못하면 이동 처리 중단
				break;
			}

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

					EnqueueAOI_OUT(tileX, tileZ, pEntity, aoiout);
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

					EnqueueAOI_IN(tileX, tileZ, pEntity, aoiin);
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

					EnqueueAOI_OUT(tileX, tileZ, pEntity, aoiout);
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

					EnqueueAOI_IN(tileX, tileZ, pEntity, aoiin);
				}
			}

			if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
				m_vecPlayers[job.tileInfo.tile.X][job.tileInfo.tile.Z].Add(id);
			else if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
				m_vecMonsters[job.tileInfo.tile.X][job.tileInfo.tile.Z].Add(id);
		}
			break;
		case eAOIJobType::AOI_REMOVE:
		{
			AOI_PLAYER_JOB aoi;
			aoi.type = eAOIJobType::AOI_OUT;
			aoi.objectType = job.entityInfo.entityType;
			aoi.id = { job.entityInfo.entityID, job.entityInfo.session };

			bool bRemove = false;

			if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_PLAYER)
				bRemove = m_vecPlayers[job.tileInfo.tile.X][job.tileInfo.tile.Z].Remove(id);
			else if (job.entityInfo.entityType == eENTITY_TYPE::ENTITY_MONSTER)
				bRemove = m_vecMonsters[job.tileInfo.tile.X][job.tileInfo.tile.Z].Remove(id);

			for (int x = -AOI_VIEW_COUNT; x <= AOI_VIEW_COUNT; x++)
			{
				int tileX = job.tileInfo.tile.X + x;
				if (tileX < 0 || tileX >= m_iColums)
					continue;
				for (int z = -AOI_VIEW_COUNT; z <= AOI_VIEW_COUNT; z++)
				{
					int tileZ = job.tileInfo.tile.Z + z;
					if (tileZ < 0 || tileZ >= m_iRow)
						continue;
					const std::vector<AOI_ENTITY_SESSION>& vec = m_vecPlayers[tileX][tileZ].GetVector();
					int loop = vec.size();
					for (int i = 0; i < loop; i++)
					{
						CEntity* pOther = g_Net.GetPlayer(vec[i].id, vec[i].session);
						if (pOther == nullptr)
							continue;
						
						// 주변 플레이어에게 접속을 종료한 플레이어의 AOI_OUT 전달
						pOther->GetAOIManager()->Enqueue(aoi);
					}
				}
			}

			if (bRemove)
				pEntity->ReleaseMagRef();
		}
			break;
		default:
			break;
		}
		
		pEntity->ReleaseQueRef();
	}
	
}
