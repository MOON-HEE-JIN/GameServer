#pragma once
#include "../Stub/ProjectDefineStruct.h"
#include "../MemoryManager/CLockFreeQueue_SPSC.h"
#include "../NetWork/NetWorkDefine.h"
#include "../CUtill/CLockQueueh.h"
#include "../GameServerDef.h"
#include "../CUtill/CEntityManagmentVector.h"
#include <deque>

class CZoneBasic;
class CGridZone;
class CTile;
class CPlayer;

struct st_GridJob
{
	int type;
	CEntity* pEntity;
#ifdef __GRID_HANDOFF__
	int SourceGridID;
	COORDINATE SourceTile;
	st_Vector3F SourcePosition;
#endif
	CZoneBasic* destination = nullptr;
};

class CGrid
{
public:
	CGrid();
	~CGrid();

private:
	struct st_GridTransfer
	{
		CEntity* pEntity;
		CGrid* pNewGrid;
		CTile* pSourceTile;
#ifdef __GRID_HANDOFF__
		COORDINATE SourceTile;
#endif
	};

	CGridZone* m_parent;

	int m_iID;
	int m_iRunID;
	CLockFreeQueue_SPSC<PROC_MSG> m_queueProc;
	// 전환 직전 기존 Grid에 들어온 패킷은 다른 Grid Worker가 재전달할 수 있다.
	CLQueue<PROC_MSG> m_queueReroutedProc;
#ifdef __GRID_HANDOFF__
	CLQueue<st_GridJob> m_queueEntity;
#else
	CLQueue<st_GridJob> m_queueEntityEnters;
#endif
	std::deque<PROC_MSG> m_deferredReroutedProc;
	std::deque<PROC_MSG> m_deferredProc;
	std::deque<st_GridJob> m_deferredEntity;
	
	std::vector<CTile*> m_vecTiles;

	// Grid/Move 컨테이너의 Management Ref가 해당 Thread의 Entity 소유권을 표현한다.
	CEntityVector m_vecPlayer;
	CEntityVector m_vecMove;
	std::vector<CEntity*> m_vecCompleteMove;
	std::vector<st_GridTransfer> m_vecGridTransfer;

	void EntityMoveRun();
#ifdef __GRID_HANDOFF__
	void EntityJobRun();
#else
	void EntityEnterJobRun();
#endif
	bool ProcessLeaveJob(st_GridJob& msg);
	void ProcessProcJob(PROC_MSG& job, bool rerouted);
	void RerouteProcJob(PROC_MSG& job);

	void OnSpawnGrid(CEntity* pEntity);
	bool DetachFromTile(CEntity* pEntity, const COORDINATE& sourceTile);
	bool OnEnterGrid(CEntity* pEntity);
	bool OnLeaveGrid(CEntity* pEntity, const COORDINATE& sourceTile);
	bool OnTransferGrid(CEntity* pEntity);
#ifdef __GRID_HANDOFF__
	void OnTransferRollback(CEntity* pEntity, const COORDINATE& sourceTile);
	void OnTeleportRollback(CEntity* pEntity, const COORDINATE& sourceTile,
		const st_Vector3F& sourcePosition);
	void PushEntityJob(int type, CEntity* pEntity, int sourceGridID,
		const COORDINATE& sourceTile, const st_Vector3F& sourcePosition);
#endif

	bool DetachPlayer(CEntity* pEntity);
	bool AddPlayer(CEntity* pEntity);
	bool RemovePlayer(CEntity* pEntity);

public:
	void Init(int id, CGridZone* pParent);
	void OnRegisterTile(CTile* pTile);

	int GetRunID() { return m_iRunID; }
	int GetID() const { return m_iID; }
	void SetRunID(int value) { m_iRunID = value; };

#ifdef __GRID_HANDOFF__
	bool RemoveForTeleport(CEntity* pEntity) { return OnLeaveGrid(pEntity, pEntity->GetTilePos()); };
#else
	bool RemoveForTeleport(CEntity* pEntity) { return DetachFromTile(pEntity, pEntity->GetTilePos()); }
#endif

	void DirectEnterGrid(CEntity* pEntity);
	void DirectLeaveGrid(CEntity* pEntity) { OnLeaveGrid(pEntity, pEntity->GetTilePos()); };

	void DirectEnterGrid(CEntity* pEntity);
	void DirectLeaveGrid(CEntity* pEntity) { OnLeaveGrid(pEntity, pEntity->GetTilePos()); };

	void EnqueueProcJob(PROC_MSG& msg);
	void EnqueueLeave(CPlayer* player, CZoneBasic* destination);
#ifdef __GRID_HANDOFF__
	void EnqueueEntityJob(int type, CEntity* pEntity, int sourceGridID = -1,
		const COORDINATE& sourceTile = COORDINATE(-1, -1),
		const st_Vector3F& sourcePosition = st_Vector3F{});
#else
	void EnqueueEntityJob(int type, CEntity* pEntity);
#endif

	bool AddMoveVector(CEntity* pEntity);
	void RemoveMoveVector(CEntity* pEntity);

	void ProcessPacket();
	void Update();

	void SendInitAOITile(COORDINATE& pivot, CEntity* pEntity);
	void SendRemoveAOITile(COORDINATE& pivot, CEntity* pEntity);
};
