#pragma once

#include "../CUtill/CEntityManagmentVector.h"

class CTile
{
private:
	int m_iManagementID = -1;
	COORDINATE m_Coord{ -1, -1 };
	CEntityVector m_vecPlayer;

public:
	void Init(int gridID, COORDINATE coord);
	bool AddPlayer(CEntity* pEntity);
	bool RemovePlayer(CEntity* pEntity);

	int GetManagementGrid() const { return m_iManagementID; }
	COORDINATE& GetCoord() { return m_Coord; }
};
