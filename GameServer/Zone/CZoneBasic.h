#pragma once

#include "CZoneBase.h"
#include "../CGrid/CGrid.h"
#include "../CGrid/CTile.h"
#include <memory>
#include "../CPlayer.h"
#include "../MemoryManager/CLockFreeQueue_FromGPT.h"
#include "../CUtill/CEntityManagmentVector.h"
#include "../GameServerDef.h"

class CZoneBasic : public CZoneBase
{
public:
	CZoneBasic(int channel, int ZoneID, int ProcID, int Maximum);
	virtual ~CZoneBasic();

protected:
	CEntityVector m_vecEntitys;
	st_Vector3F m_stSpawnPos;
	std::vector<std::unique_ptr<CGrid>> m_vecGrids;

private:
	int m_iTileCountW = 0;
	int m_iTileCountH = 0;
	std::vector<std::unique_ptr<CTile>> m_vecTiles;

	CLockFreeQueue_MPSC<ZONE_CHANGE_JOB> m_queue;
	std::vector<ZONE_CHANGE_JOB> m_vecChangeZoneJobDebug;

public:
	bool HasGrids() const { return !m_vecGrids.empty(); }
	COORDINATE CalCoord(st_Vector3F pos);
	int GetTileCountW() { return m_iTileCountW; }
	int GetTileCountH() { return m_iTileCountH; }
	int GetTileKey(const COORDINATE& coord) { return coord.Z * m_iTileCountW + coord.X; }

	CTile* GetTile(st_Vector3F pos);
	CTile* GetTile(const COORDINATE& coord);
	CGrid* GetGrid(int id);
	bool IsValidGridID(int id) { return (id >= 0 && id < static_cast<int>(m_vecGrids.size())); }

	virtual bool Teleport(CPlayer* pPlayer, st_Vector3F pos);

	void Init(int type, int width, int height);
	void ChangeZoneProcess();
	virtual void Process();

	virtual bool EnterZone(CPlayer* pPlayer);
	virtual bool LeaveZone(CPlayer* pPlayer);
	virtual bool PushMoveVector(CEntity* pEntity);
	virtual void PopMoveVector(CEntity* pEntity);
	virtual st_Vector3F GetSpawnPos() { return m_stSpawnPos; };

	bool Enqueue(ZONE_CHANGE_JOB& job);
	bool TryPush(CPlayer* pPlayer);
	bool RollbackPush() { return SubCount(); }
	bool TryEnterZone();

	virtual void BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer = nullptr);
	virtual bool SendZoneInfo(CPlayer* pPlayer) { return true; };

protected:
	void OnEnterZone(CPlayer* pPlayer);
	bool LeaveForTransfer(CPlayer* player, CZoneBasic* destination);
	void InitGrids(int width, int height, int gridColumns, int gridRows);

private:
	void BroadcastTiles(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer);
};
