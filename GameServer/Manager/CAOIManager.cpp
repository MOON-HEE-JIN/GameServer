#include "CAOIManager.h"

CAOIManager::CAOIManager()
{
}

CAOIManager::~CAOIManager()
{
}

void CAOIManager::Enqueue(AOI_PLAYER_JOB & job)
{
	m_queue.Enqueue(job);
}
