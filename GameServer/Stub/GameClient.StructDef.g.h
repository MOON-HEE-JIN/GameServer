#pragma once

#include <string>
#include "ProjectDefineStruct.h"

namespace Rpc::GameClient
{

struct st_EntityInfo
{
	__int32		type;
	__int32		ID;
	st_Vector3F		pos;
};
struct st_ConnectInfo
{
	__int32		ID;
};
struct st_String
{
	__int16		length;
	std::string		comment;
};
struct st_PlayerInfo
{
	__int32		ID;
	st_Vector3F		pos;
	float		speed;
};
struct st_PlayerOtherMove
{
	__int32		ID;
	st_Vector3F		pos;
	st_Vector3F		dir;
};
struct st_CTS_AuthCode
{
	st_String		ID;
	st_String		Password;
	__int64		token;
};
struct st_CTS_ChangeZone
{
	__int32		channel;
	__int32		zone;
};
struct st_CTS_LoopBack
{
	__int64		data;
};
struct st_CTS_MoveStart
{
	st_Vector3F		dir;
	st_Vector3F		goal;
	st_Vector3F		pos;
};
struct st_CTS_MoveStop
{
	st_Vector3F		pos;
};
struct st_CTS_SpawnZone
{
	__int32		channel;
	__int32		zone;
};
struct st_CTS_Teleport
{
	st_Vector3F		pos;
};
struct st_CTS_Temp001
{
	__int32		req;
};
struct st_CTS_Temp002
{
	__int32		req;
};
struct st_STC_AoiInPlayer
{
	st_PlayerInfo		info;
};
struct st_STC_AoiInPlayerMoves
{
	__int32		Loop1;
	st_PlayerOtherMove		move[50];
};
struct st_STC_AoiInPlayers
{
	__int32		Loop1;
	st_PlayerInfo		info[50];
};
struct st_STC_AoiOutPlayer
{
	__int32		ID;
};
struct st_STC_AoiOutPlayers
{
	__int32		Loop1;
	st_PlayerInfo		info[50];
};
struct st_STC_AuthCode
{
	__int32		ret;
};
struct st_STC_ChangeZone
{
	__int32		ret;
	__int32		channel;
	__int32		zone;
	st_Vector3F		spawn;
};
struct st_STC_ChangeingZone
{
	__int32		ret;
	__int32		type;
};
struct st_STC_Complete_Login
{
	__int32		ret;
};
struct st_STC_ConnectInfo
{
	st_ConnectInfo		info;
};
struct st_STC_LoopBack
{
	__int32		ret;
	__int64		data;
};
struct st_STC_MoveStart
{
	__int32		ret;
	st_Vector3F		pos;
};
struct st_STC_MoveStop
{
	__int32		ret;
	__int32		type;
	__int32		ID;
	st_Vector3F		pos;
};
struct st_STC_OtherMoveStart
{
	__int32		type;
	__int32		ID;
	st_Vector3F		pos;
	st_Vector3F		dir;
};
struct st_STC_SpawnZone
{
	__int32		ret;
};
struct st_STC_Teleport
{
	__int32		ret;
	st_Vector3F		pos;
};
struct st_STC_Temp001
{
	__int32		ret;
};
struct st_STC_Temp002
{
	__int32		ret;
};

} // namespace Rpc::GameClient
