#pragma once

#include "CZoneBase.h"
#include "../CPlayer.h"
#include "../MemoryManager/CLockFreeQueue_FromGPT.h"
#include "../CUtill/CEntityManagmentVector.h"
#include "../GameServerDef.h"

void SendZoneChangeResult(CPlayer* pPlayer, int ret, int channel, int zone, const st_Vector3F& spawn);

class CZoneBasic : public CZoneBase
{
public:
	CZoneBasic(int channel, int ZoneID, int ProcID, int Maximum);
	virtual ~CZoneBasic();

protected:
	CEntityVector m_vecEntitys;
	st_Vector3F m_stSpawnPos;

private:
	CLockFreeQueue_MPSC<ZONE_CHANGE_JOB> m_queue;
	CLockFreeQueue_MPSC<ZONE_ENTER_JOB> m_queueEnter;

	std::vector<ZONE_CHANGE_JOB> m_vecChangeZoneJobDebug;

public:
	virtual bool Teleport(CPlayer* pPlayer, st_Vector3F pos) { return true; }

	void ChangeZoneProcess();
	void EnterZoneProcess();

	virtual void Process();

	bool LeaveZone(CPlayer* pPlayer);
	bool ReleaseZonePlayer(CPlayer* pPlayer);

	virtual bool PushMoveVector(CEntity* pEntity) { return false; }
	virtual void PopMoveVector(CEntity* pEntity) {}
	virtual st_Vector3F GetSpawnPos() { return m_stSpawnPos; };

	bool Enqueue(ZONE_CHANGE_JOB& job);
	bool EnqueueEnterQueue(ZONE_ENTER_JOB& job);
	bool TryPush(CPlayer* pPlayer);

	bool TryEnterZone();

	virtual void BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer = nullptr);
	virtual bool SendZoneInfo(CPlayer* pPlayer) { return true; };

protected:
	// 소속 변경과 Grid 작업 완료 시점이 다른 경우를 구분한다.
	enum class TransferResult { Failed, Completed, PendingGrid };
	virtual TransferResult EnterZone(CPlayer* pPlayer);
	virtual TransferResult LeaveForTransfer(CPlayer* player, CZoneBasic* destination);
	virtual TransferResult ReleaseForTransfer(CPlayer* player, CZoneBasic* destination);
	bool RegisterPlayer(CPlayer* pPlayer);
	bool UnregisterPlayer(CPlayer* player);
};
