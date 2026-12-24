#include "CTile.h"

void CTile::Init(int gridID, COORDINATE coord)
{
	m_iManagementID = gridID;
	m_Coord = coord;
}

bool CTile::AddPlayer(CEntity* pEntity)
{
	if (!m_vecPlayer.AddEntity(pEntity))
		return false;

	pEntity->SetTilePos(m_Coord);
	return true;
}

bool CTile::RemovePlayer(CEntity* pEntity)
{
	return m_vecPlayer.RemoveEntity(pEntity);
}
