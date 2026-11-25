#pragma once
#include <vector>
#include <unordered_map>

#include "../Zone/CZoneBasic.h"
#include "../Zone/ZoneDefines.h"

class CInstanceZone : public CZoneBasic
{
public:
	CInstanceZone(int channel, int ZoneID, int ProcID, int Maximum);

public:
	void Process() override;
	
};
