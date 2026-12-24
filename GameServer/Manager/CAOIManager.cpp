#include <winsock2.h>
#include "CAOIManager.h"
#include "../NetWork/CNetServer.h"

CAOIManager::CAOIManager(CEntity* pOwner) : m_owner(pOwner)
{
}

CAOIManager::~CAOIManager()
{
}

void CAOIManager::Enqueue(const AOI_PLAYER_JOB& job)
{
	m_queue.Enqueue(job);
}

void CAOIManager::Clear()
{
	m_queue.Clear();
	m_observers.clear();
}

void CAOIManager::Leave()
{
	// 이탈 후에는 소유 Grid에서 Update를 호출하지 않으므로 기존 시야를 정리한다.
	if (!m_observers.empty())
	{
		CPacket packet;
		m_owner->MakeAOIOutPacket(packet);
		Broadcast(&packet);
	}
	Clear();
}

bool CAOIManager::Send(const AOI_ENTITY_SESSION& target, CPacket* packet)
{
	if (g_Net.GetPlayer(target.id, target.session) == nullptr)
		return false;

	return TrySend(target.session, packet);
}

void CAOIManager::Broadcast(CPacket* packet)
{
	for (const auto& target : m_observers)
		Send(target, packet);
}

void CAOIManager::Update()
{
	if (m_owner == nullptr || m_owner->GetType() != eENTITY_TYPE::ENTITY_PLAYER)
		return;

	CPlayer* pOwner = static_cast<CPlayer*>(m_owner);
	AOI_PLAYER_JOB job;
	int dequeueCount = 0;
	while (dequeueCount++ < MAX_PLAYER_AOI_DEQUEUE_COUNT && m_queue.TryDequeue(job))
	{
		if (pOwner->GetRelease() || job.objectType != eENTITY_TYPE::ENTITY_PLAYER || job.id.id == pOwner->GetID())
			continue;

		switch (job.type)
		{
		case eAOIJobType::AOI_IN:
		{
			CPacket packet;
			m_owner->MakeAOIInPacket(packet);
			if (Send(job.id, &packet))
				m_observers.insert(job.id);
		}
			break;
		case eAOIJobType::AOI_OUT:
		{
			if (!m_observers.erase(job.id))
				continue;

			CPacket packet;
			m_owner->MakeAOIOutPacket(packet);
			Send(job.id, &packet);
		}
			break;
		case eAOIJobType::AOI_REMOVE:
			// 접속 종료 시 상대의 Leave에서 OUT을 전송했다.
			m_observers.erase(job.id);
			break;
		default:
			break;
		}
	}
}
