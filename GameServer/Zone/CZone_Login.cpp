#include "CZone_Login.h"

#include "../NetWork/CNetServer.h"

using namespace Rpc::GameClient;

CZone_Login::CZone_Login(int ID, int ZoneID, int ProcID, int Maximum)
	: CZoneBasic(ID, ZoneID, ProcID, Maximum)
{
	InitializeCriticalSection(&cs);
}

CZone_Login::~CZone_Login()
{
	DeleteCriticalSection(&cs);
}

CZoneBasic::TransferResult CZone_Login::EnterZone(CPlayer* pPlayer)
{
	if (!pPlayer || !m_vecEntitys.AddEntity(pPlayer))
		return TransferResult::Failed;

	if (!TryChangeZone(pPlayer->GetSessionHandle(), GetProcID()))
	{
		m_vecEntitys.RemoveEntity(pPlayer);
		return TransferResult::Failed;
	}

	pPlayer->SetZoneID(GetChannel(), GetZoneID());
	pPlayer->SetZone(this);

	st_STC_ChangeZone packet{};
	packet.ret = 0;
	packet.channel = pPlayer->GetChannel();
	packet.zone = pPlayer->GetZoneID();
	packet.spawn = m_stSpawnPos;
	pPlayer->SendPacket(packet);

	return TransferResult::Completed;
}

Crit::Crit(CRITICAL_SECTION* _cs)
{
	cs = _cs;
	EnterCriticalSection(cs);
}

Crit::~Crit()
{
	LeaveCriticalSection(cs);
}
