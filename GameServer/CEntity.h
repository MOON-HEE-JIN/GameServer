#pragma once
#include "NetWork/NetWorkDefine.h"
#include "Stub/GameClient.StructDef.g.h"
#include "GameServerDef.h"
#include "CUtill/CPacket.h"
#include "./Manager/CAOIManager.h"

#include <vector>
#include <atomic>
#include <cstdint>

class CEntity
{
public:
	CEntity();
	~CEntity() {}

private:
	/*
	* m_iRef 사용처
	* - OnClientJoin 에서 1 로 시작 FreePlayer 에서 -1
	* - ReqEnterLoginZone +1 이유 순서 Leave -> Enter +1 을 하지 않으면 바로 종료
	* - EnterZone 에서 +1, LeaveZone 에서 -1
	* - Grid AddPlayer +1, RemovePlayer -1
	*/
	std::atomic<int> m_iRef;
	std::atomic<int> m_iMagRef;
	std::atomic<int> m_iQueRef;
	
protected:
	int m_nEntityType = 0;
	int m_iID;
	std::atomic<SESSION_HANDLE> m_SessionHandle;

	int m_iChannel;
	std::atomic<int> m_OwnerZone;						// 처리 Zone 에 대한 id
	std::atomic<eZONESTATUS> m_eZoneStatus; // Login Proc와 Game Grid가 입장 완료 상태를 공유한다.							// 현재 Zone 에 서 의 상태
	float m_fMoveSpeed = 5.0f;
	
	// Shared by packet routing and grid workers.
	std::atomic<int> m_iGridID;
	COORDINATE m_stTilePos;
	CAOIManager m_AOIManager{ this };

	st_Vector3F m_stPosition;
	std::atomic<Rpc::GameClient::st_PlayerInfo> m_AOIInfo{};
	st_Vector3F m_stGoalPosition;
	st_Vector3F m_stDirVector;
	eMOVESTATE m_eMoveState;
	std::atomic<uint64_t> m_iMoveRevision;
	inline static std::atomic<uint64_t> s_iMoveRevision{ 0 };
	//CZoneBase* m_pZone;
protected:
	void Reset();

public:
	bool MoveUpdate();

protected:
	int GetRef() { return m_iRef.load(); }
	void AddRef() { m_iRef.fetch_add(1); }
	void ReleaseRef();
	virtual void OnRelease() { delete this; };
public:
	void AddMagRef();
	void ReleaseMagRef();
	void AddQueRef();
	void ReleaseQueRef();
public:
	SESSION_HANDLE GetSessionHandle() { return m_SessionHandle.load(); }
	int GetChannel() { return m_iChannel; }
	int GetZoneID() { return m_OwnerZone.load(); }
	eZONESTATUS GetZoneStatus() { return m_eZoneStatus; }
	int GetGridID() const { return m_iGridID.load(std::memory_order_acquire); }
	const COORDINATE& GetTilePos() { return m_stTilePos; }
	st_Vector3F GetPosition() { return m_stPosition; }
	st_Vector3F GetGoalPosition() { return m_stGoalPosition; }
	st_Vector3F GetDirVector() { return m_stDirVector; }
	float GetMoveSpeed() { return m_fMoveSpeed; }
	int GetMoveState() { return m_eMoveState; }
	uint64_t GetMoveRevision() const { return m_iMoveRevision.load(std::memory_order_acquire); }
	static uint64_t GetCurrentMoveRevision() { return s_iMoveRevision.load(std::memory_order_acquire); }
	int GetType() { return m_nEntityType; }
	int GetID() { return m_iID; }
	CAOIManager* GetAOIManager() { return &m_AOIManager; }

	void SetZoneID(int channel, int zone) { m_iChannel = channel;  m_OwnerZone.store(zone); };
	void SetZoneStatus(eZONESTATUS type) { m_eZoneStatus = type; }
	void SetGridID(int id) { m_iGridID.store(id, std::memory_order_release); }
	void SetID(int id) { m_iID = id; }

	void ClearGridID(int expectedID)
	{
		m_iGridID.compare_exchange_strong(expectedID, -1,
			std::memory_order_acq_rel, std::memory_order_acquire);
	}
	void SetTilePos(COORDINATE& coord) { m_stTilePos = coord; }
	void SetPosition(st_Vector3F pos)
	{
		m_stPosition = pos;
		m_AOIInfo.store({ m_iID, pos, m_fMoveSpeed });
	}
	void StopMovement();
	int MoveStart(st_Vector3F goal, st_Vector3F dir);
	void MoveComplete();
	int MoveStop(st_Vector3F pos);
	
	virtual void MakeAOIInPacket(CPacket& packet) = 0;
	virtual void MakeAOIOutPacket(CPacket& packet) = 0;
};
