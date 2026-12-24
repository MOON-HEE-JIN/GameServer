#pragma once
#include "../AOIDefine.h"
#include "../MemoryManager/CLockFreeQueue_SPSC.h"

class CEntity;

class CAOIManager
{
public:
	CAOIManager(CEntity* pOwner);
	~CAOIManager();

private:
	static constexpr int MAX_PLAYER_AOI_DEQUEUE_COUNT = 1000;
	CLockFreeQueue_SPSC<AOI_PLAYER_JOB> m_queue;
	CEntity* m_owner;

public:
	void Enqueue(const AOI_PLAYER_JOB& job);

	void Update();
	void Clear() { m_queue.Clear(); }
};