#include <winsock2.h>
#include "CAOIManager.h"
#include "../NetWork/CNetServer.h"

using namespace Rpc::GameClient;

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

void CAOIManager::Update()
{
	if (m_queue.IsEmpty() || m_owner == nullptr || m_owner->GetType() != eENTITY_TYPE::ENTITY_PLAYER)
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
		case eAOIJobType::AOI_OUT:
		{
			if (g_Net.GetPlayer(job.id.id, job.id.session) == nullptr)
				continue;

			// 내 IN과 OUT을 큐 순서대로 상대 세션에 전송한다.
			CPacket packet;
			if (job.type == eAOIJobType::AOI_IN)
				m_owner->MakeAOIInPacket(packet);
			else
				m_owner->MakeAOIOutPacket(packet);

			TrySend(job.id.session, &packet);
		}
			break;
		case eAOIJobType::AOI_REMOVE:
		{
			// 접속을 종료한 상대의 ID를 내 세션에 전송한다.
			st_STC_AoiOutPlayer res{};
			res.ID = job.id.id;

			CPacket packet;
			packet << res;
			TrySend(pOwner->GetSessionHandle(), &packet);
		}
			break;
		default:
			break;
		}
	}
}
