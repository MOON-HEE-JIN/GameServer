#pragma once
#include <vector>
#include <unordered_map>

#include "../Zone/CGridZone.h"
#include "../Zone/ZoneDefines.h"

class CInstanceZone : public CGridZone
{
public:
	CInstanceZone(int channel, int ZoneID, int ProcID, int Maximum);

public:
	void Process() override;
	
};
