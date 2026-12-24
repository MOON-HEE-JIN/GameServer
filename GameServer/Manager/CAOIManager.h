#pragma once
#include "../AOIDefine.h"
#include "../MemoryManager/CLockFreeQueue_FromGPT.h"

#include <unordered_set>

class CAOIManager
{
public:
	CAOIManager(CEntity* pOwner);
	~CAOIManager();

private:
	static constexpr int MAX_PLAYER_AOI_DEQUEUE_COUNT = 1000;
	CLockFreeQueue_MPSC<AOI_PLAYER_JOB> m_queue;
	CEntity* m_owner;
	std::unordered_set<AOI_ENTITY_SESSION, AOI_PLAYER_SESSION_HASH> m_observers;

	bool Send(const AOI_ENTITY_SESSION& target, CPacket* packet);

public:
	void Enqueue(const AOI_PLAYER_JOB& job);

	void Update();
	void Broadcast(CPacket* packet);
	void Leave();
	void Clear();
};
