#pragma once

#include <string>
#include "ProjectDefineStruct.h"

namespace Rpc::ChatGame
{

struct st_Message
{
	__int16		length;
	std::string		comment;
};
struct st_CTS_HearBeat
{
	__int64		time;
};
struct st_STC_HearBeat
{
	__int64		time;
};
struct st_STC_Notify_Location
{
	__int16		channel;
	__int16		zone;
	__int16		grid;
	__int64		uniqueId;
};

} // namespace Rpc::ChatGame
