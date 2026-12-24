#pragma once
#include "../AOIDefine.h"
#include "../MemoryManager/CLockFreeQueue_SPSC.h"

class CAOIManager
{
public:
	CAOIManager();
	~CAOIManager();

private:
	CLockFreeQueue_SPSC<AOI_PLAYER_JOB> m_queue;

public:
	void Enqueue(AOI_PLAYER_JOB& job);

};