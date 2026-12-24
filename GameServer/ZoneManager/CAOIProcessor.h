#pragma once
#include "../AOIDefine.h"
#include "../MemoryManager/CLockFreeQueue_FromGPT.h"
#include <vector>
#include <unordered_map>
#include "../CUtill/CTManagmentVector.h"

#define MAX_AOI_DEQUEUE_COUNT 1000

class CZoneBasic;
class CEntity;

class CAOIProcessor
{
public:
	CAOIProcessor() {};
	~CAOIProcessor() {};

private:
	CZoneBasic* m_parent;

	CLockFreeQueue_MPSC<AOI_JOB> m_queue;
	std::vector<std::vector<CTVector<AOI_ENTITY_SESSION, AOI_PLAYER_SESSION_HASH>>> m_vecPlayers;
	std::vector<std::vector<CTVector<AOI_ENTITY_SESSION, AOI_PLAYER_SESSION_HASH>>> m_vecMonsters;

	int m_iColums;
	int m_iRow;
private:
	void EnqueueAOI_IN(int tileX, int tileZ, CEntity* pEntity, AOI_PLAYER_JOB& job);
	void EnqueueAOI_OUT(int tileX, int tileZ, CEntity* pEntity, AOI_PLAYER_JOB& job);
public:
	void Init(int colums, int rows, CZoneBasic* parent);
	void Update();
	void Enqueue(AOI_JOB& job) { m_queue.Enqueue(job); }

};