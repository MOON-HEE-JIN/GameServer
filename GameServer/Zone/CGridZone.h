#pragma once

#include "CZoneBasic.h"
#include "../CGrid/CGrid.h"
#include "../CGrid/CTile.h"
#include "../ZoneManager/CAOIProcessor.h"
#include <memory>

// Grid와 Tile은 월드와 인스턴스 존에서만 소유한다.
class CGridZone : public CZoneBasic
{

private:
	int m_iTileCountW = 0;
	int m_iTileCountH = 0;
	std::vector<std::unique_ptr<CTile>> m_vecTiles;
protected:
	CAOIProcessor m_AOIProcessor;
	std::vector<std::unique_ptr<CGrid>> m_vecGrids;

public:
	using CZoneBasic::CZoneBasic;

	COORDINATE CalCoord(st_Vector3F pos);
	int GetTileCountW() { return m_iTileCountW; }
	int GetTileCountH() { return m_iTileCountH; }
	int GetTileKey(const COORDINATE& coord) { return coord.Z * m_iTileCountW + coord.X; }

	CTile* GetTile(st_Vector3F pos);
	CTile* GetTile(const COORDINATE& coord);
	CGrid* GetGrid(int id);
	bool IsValidGridID(int id) { return (id >= 0 && id < static_cast<int>(m_vecGrids.size())); }

	bool Teleport(CPlayer* pPlayer, st_Vector3F pos) override;
	bool PushMoveVector(CEntity* pEntity) override;
	void PopMoveVector(CEntity* pEntity) override;
	void BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer = nullptr) override;

	bool EnqueueAOIJob(eAOIJobType type, CEntity* pEntity, COORDINATE beforetile = { -1, -1 });
protected:
	TransferResult EnterZone(CPlayer* pPlayer) override;
	TransferResult LeaveForTransfer(CPlayer* player, CZoneBasic* destination) override;
#ifndef __ZONE_HANDOFF__
	TransferResult ReleaseForTransfer(CPlayer* player, CZoneBasic* destination) override;
#endif

	void InitGrids(int width, int height, int gridColumns, int gridRows);
};
