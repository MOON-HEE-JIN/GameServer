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
	CZoneBasic* destination = nullptr;
};

class CGrid
{
public:
	CGrid();
	~CGrid();
	CGrid(const CGrid&) = delete;
	CGrid& operator=(const CGrid&) = delete;

private:
	struct st_GridTransfer
	{
		CEntity* pEntity;
		CGrid* pNewGrid;
		CTile* pSourceTile;
	};

	CGridZone* m_parent;

	int m_iID;
	int m_iRunID;
	CLockFreeQueue_SPSC<PROC_MSG> m_queueProc;
	// 전환 직전 기존 Grid에 들어온 패킷은 다른 Grid Worker가 재전달할 수 있다.
	CLQueue<PROC_MSG> m_queueReroutedProc;
	CLQueue<st_GridJob> m_queueEntityEnters;
	std::deque<PROC_MSG> m_deferredReroutedProc;
	std::deque<PROC_MSG> m_deferredProc;
	std::deque<st_GridJob> m_deferredEntity;
	
	std::vector<CTile*> m_vecTiles;

	// Grid/Move 컨테이너의 Management Ref가 해당 Thread의 Entity 소유권을 표현한다.
	CEntityVector m_vecPlayer;
	CEntityVector m_vecMove;
	CRITICAL_SECTION m_csGrid;

	std::vector<CEntity*> m_vecCompleteMove;
	std::vector<st_GridTransfer> m_vecGridTransfer;

	void EntityMoveRun();
	void EntityEnterJobRun();
	bool ProcessLeaveJob(st_GridJob& msg);
	void ProcessProcJob(PROC_MSG& job, bool rerouted);
	void RerouteProcJob(PROC_MSG& job);

	void OnSpawnGrid(CEntity* pEntity);
	bool DetachFromTile(CEntity* pEntity, const COORDINATE& sourceTile);
	bool OnEnterGrid(CEntity* pEntity);
	bool OnLeaveGrid(CEntity* pEntity, const COORDINATE& sourceTile);
	void ApplyGridMoves();
	bool MoveToGrid(CEntity* entity, CTile* source, CGrid& dest);
	void NotifyGridLocation(CEntity* entity);
	void SendMoveAOI(CEntity* entity, COORDINATE curTilePos, COORDINATE newTilePos);

	bool DetachPlayer(CEntity* pEntity);
	bool AddPlayer(CEntity* pEntity);
	bool RemovePlayer(CEntity* pEntity);

public:
	void Init(int id, CGridZone* pParent);
	void OnRegisterTile(CTile* pTile);

	int GetRunID() { return m_iRunID; }
	int GetID() const { return m_iID; }
	void SetRunID(int value) { m_iRunID = value; };

	bool RemoveForTeleport(CEntity* pEntity);

	void GridSpawn(CEntity* pEntity);
	bool GridEnter(CEntity* pEntity);
	bool GridLeave(CEntity* pEntity);

	void EnqueueProcJob(PROC_MSG& msg);
	void EnqueueLeave(CPlayer* player, CZoneBasic* destination);
	void EnqueueEntityJob(int type, CEntity* pEntity);

	bool AddMoveVector(CEntity* pEntity);
	void RemoveMoveVector(CEntity* pEntity);

	void ProcessPacket();
	void Update();

	void SendInitAOITile(COORDINATE& pivot, CEntity* pEntity);
	void SendRemoveAOITile(COORDINATE& pivot, CEntity* pEntity);
};
