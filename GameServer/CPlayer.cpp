#include "CPlayer.h"
#include "NetWork/CNetServer.h"
#include "ZoneManager/CZoneManager.h"
#include "Log/CLog.h"
#include "Stub/GameClient.StructDef.g.h"

using namespace Rpc::GameClient;

void CPlayer::Init(SESSION_HANDLE sessionID, int handle, int Channel, int Zone)
{
	m_iVarRef.store(0);
	
	m_nEntityType = eENTITY_TYPE::ENTITY_PLAYER;
	m_SessionHandle.store(sessionID);
	m_iID = handle;
	m_iChannel = Channel;
	m_OwnerZone = Zone;

	m_bRelease.store(false);

	m_iGridID.store(-1, std::memory_order_relaxed);
	m_bLoginComplete = false;

	AddVarRef();
}

void CPlayer::Clear()
{
	Reset();

	m_SessionHandle.store(SESSION_HANDLE(-1, 0));
	m_iID = -1;
	m_iChannel = 0;
	m_OwnerZone = 0;
	m_iiAuthCode = 0;

	m_iGridID.store(-1, std::memory_order_relaxed);

	m_bRelease.store(false);
	m_bLoginComplete = false;
}

void CPlayer::AddVarRef()
{
	m_iVarRef.fetch_add(1);
	AddRef();
}

void CPlayer::ReleaseVarRef()
{
	int ref = m_iVarRef.fetch_sub(1);
	if (ref <= 0)
	{
		m_iVarRef.fetch_add(1);
		g_LogRef.ELog("Player Handle %d ReleaseVarRef Error", GetID());
		return;
	}

	ReleaseRef();
}

void CPlayer::OnRelease()
{
	int key = GetID();
	// 기존에는 Clear 후 0을 지웠으므로 핸들을 재사용하기 전에 실제 로그인 코드를 해제한다.
	g_Net.ReleaseAuthCodePlayer(m_iiAuthCode);
	Clear();
	g_Net.AddPlayerHandle(key);
	g_LogGame.DLog("Player Handle %d ReleaseRef", key);
}

void CPlayer::MakeAOIInPacket(CPacket& packet)
{
	st_STC_AoiInPlayer aoi;

	aoi.info.ID = GetID();
	aoi.info.pos = GetPosition();
	aoi.info.speed = GetMoveSpeed();
	packet << aoi;

	// 시야에 들어오기 전에 시작된 이동도 함께 전달한다.
	if (GetMoveState() == eMOVESTATE::MOVEING)
	{
		st_STC_OtherMoveStart move{};
		move.type = GetType();
		move.ID = GetID();
		move.pos = GetPosition();
		move.dir = GetDirVector();
		packet << move;
	}
}

void CPlayer::MakeAOIOutPacket(CPacket& packet)
{
	st_STC_AoiOutPlayer aoi;

	aoi.ID = GetID();
	packet << aoi;
}

void CPlayer::SetRelease()
{
	m_bRelease.store(true);
}

void CPlayer::SendPacket(CPacket* pPacket)
{
	TrySend(m_SessionHandle.load(), pPacket);
}

void CPlayer::BroadCast(CPacket* pPacket)
{
	m_AOIManager.Broadcast(pPacket);
}

bool CPlayer::Teleport(st_Vector3F pos)
{
	st_Vector3F originPos = m_stPosition;

	if (!((CZoneBasic*)m_pZone)->Teleport(this, pos))
	{
		SetPosition(originPos);
		return false;
	}
	return true;
}
