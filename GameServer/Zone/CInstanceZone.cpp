#include "CInstanceZone.h"

CInstanceZone::CInstanceZone(int channel, int zoneID, int procID, int maximum)
	: CGridZone(channel, zoneID, procID, maximum)
{
	InitGrids(512, 512, 2, 2);
	m_stSpawnPos = { 32, 0, 32 };
}

void CInstanceZone::Process()
{
	for (const auto& grid : m_vecGrids)
		grid->ProcessPacket();
	m_AOIProcessor.Update();
	for (const auto& grid : m_vecGrids)
		grid->Update();
}
