#include "ChatGame.Serialization.g.h" 
#include "ChatGame.PacketEnumDef.g.h"
#include <memory.h>

namespace Rpc::ChatGame
{

int Serialization (char* buffer, st_CTS_HearBeat& value)
{
	int hSize = 0;
	st_Header header;
	int iSize = sizeof(st_Header);
	memcpy(buffer + iSize, &value.time, sizeof(value.time));
	iSize += sizeof(value.time);

	header.type = CHAT::HEARTBEAT;
	header.size = iSize - sizeof(st_Header);
	memcpy(buffer, &header, sizeof(st_Header));
	return iSize;
}

int Serialization (char* buffer, st_Message& value)
{
	int iSize = 0;
	memcpy(buffer + iSize, &value.length, sizeof(value.length));
	iSize += sizeof(value.length);
	memcpy(buffer + iSize, value.comment.c_str() , value.comment.length());
	iSize += value.comment.length();
	return iSize;
}

int Serialization (char* buffer, st_STC_HearBeat& value)
{
	int hSize = 0;
	st_Header header;
	int iSize = sizeof(st_Header);
	memcpy(buffer + iSize, &value.time, sizeof(value.time));
	iSize += sizeof(value.time);

	header.type = CHAT::HEARTBEAT;
	header.size = iSize - sizeof(st_Header);
	memcpy(buffer, &header, sizeof(st_Header));
	return iSize;
}

int Serialization (char* buffer, st_STC_Notify_Location& value)
{
	int hSize = 0;
	st_Header header;
	int iSize = sizeof(st_Header);
	memcpy(buffer + iSize, &value.channel, sizeof(value.channel));
	iSize += sizeof(value.channel);
	memcpy(buffer + iSize, &value.zone, sizeof(value.zone));
	iSize += sizeof(value.zone);
	memcpy(buffer + iSize, &value.grid, sizeof(value.grid));
	iSize += sizeof(value.grid);
	memcpy(buffer + iSize, &value.uniqueId, sizeof(value.uniqueId));
	iSize += sizeof(value.uniqueId);

	header.type = CHAT::NOTIFY_LOCATION;
	header.size = iSize - sizeof(st_Header);
	memcpy(buffer, &header, sizeof(st_Header));
	return iSize;
}

int UnSerialization (char* buffer, st_CTS_HearBeat& value)
{
	int iSize = 0;
	memcpy(&value.time, buffer + iSize, sizeof(value.time));
	iSize += sizeof(value.time);
	return iSize;
}

int UnSerialization (char* buffer, st_Message& value)
{
	int iSize = 0;
	memcpy(&value.length, buffer + iSize, sizeof(value.length));
	iSize += sizeof(value.length);
	value.comment.assign(buffer + iSize, value.length);
	iSize += value.length;
	return iSize;
}

int UnSerialization (char* buffer, st_STC_HearBeat& value)
{
	int iSize = 0;
	memcpy(&value.time, buffer + iSize, sizeof(value.time));
	iSize += sizeof(value.time);
	return iSize;
}

int UnSerialization (char* buffer, st_STC_Notify_Location& value)
{
	int iSize = 0;
	memcpy(&value.channel, buffer + iSize, sizeof(value.channel));
	iSize += sizeof(value.channel);
	memcpy(&value.zone, buffer + iSize, sizeof(value.zone));
	iSize += sizeof(value.zone);
	memcpy(&value.grid, buffer + iSize, sizeof(value.grid));
	iSize += sizeof(value.grid);
	memcpy(&value.uniqueId, buffer + iSize, sizeof(value.uniqueId));
	iSize += sizeof(value.uniqueId);
	return iSize;
}


} // namespace Rpc::ChatGame
