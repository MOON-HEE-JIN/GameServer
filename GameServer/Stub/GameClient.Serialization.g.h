#pragma once

#include "GameClient.StructDef.g.h" 

namespace Rpc::GameClient
{

int Serialization(char* buffer, st_CTS_AuthCode& _value);
int Serialization(char* buffer, st_CTS_ChangeZone& _value);
int Serialization(char* buffer, st_CTS_LoopBack& _value);
int Serialization(char* buffer, st_CTS_MoveStart& _value);
int Serialization(char* buffer, st_CTS_MoveStop& _value);
int Serialization(char* buffer, st_CTS_SpawnZone& _value);
int Serialization(char* buffer, st_CTS_Teleport& _value);
int Serialization(char* buffer, st_CTS_Temp001& _value);
int Serialization(char* buffer, st_CTS_Temp002& _value);
int Serialization(char* buffer, st_ConnectInfo& _value);
int Serialization(char* buffer, st_EntityInfo& _value);
int Serialization(char* buffer, st_Header& _value);
int Serialization(char* buffer, st_PlayerInfo& _value);
int Serialization(char* buffer, st_PlayerOtherMove& _value);
int Serialization(char* buffer, st_STC_AoiInPlayer& _value);
int Serialization(char* buffer, st_STC_AoiInPlayerMoves& _value);
int Serialization(char* buffer, st_STC_AoiInPlayers& _value);
int Serialization(char* buffer, st_STC_AoiOutPlayer& _value);
int Serialization(char* buffer, st_STC_AoiOutPlayers& _value);
int Serialization(char* buffer, st_STC_AuthCode& _value);
int Serialization(char* buffer, st_STC_ChangeZone& _value);
int Serialization(char* buffer, st_STC_ChangeingZone& _value);
int Serialization(char* buffer, st_STC_Complete_Login& _value);
int Serialization(char* buffer, st_STC_ConnectInfo& _value);
int Serialization(char* buffer, st_STC_LoopBack& _value);
int Serialization(char* buffer, st_STC_MoveStart& _value);
int Serialization(char* buffer, st_STC_MoveStop& _value);
int Serialization(char* buffer, st_STC_OtherMoveStart& _value);
int Serialization(char* buffer, st_STC_SpawnZone& _value);
int Serialization(char* buffer, st_STC_Teleport& _value);
int Serialization(char* buffer, st_STC_Temp001& _value);
int Serialization(char* buffer, st_STC_Temp002& _value);
int Serialization(char* buffer, st_String& _value);
int Serialization(char* buffer, st_Vector3F& _value);



int UnSerialization(char* buffer, st_CTS_AuthCode& _value);
int UnSerialization(char* buffer, st_CTS_ChangeZone& _value);
int UnSerialization(char* buffer, st_CTS_LoopBack& _value);
int UnSerialization(char* buffer, st_CTS_MoveStart& _value);
int UnSerialization(char* buffer, st_CTS_MoveStop& _value);
int UnSerialization(char* buffer, st_CTS_SpawnZone& _value);
int UnSerialization(char* buffer, st_CTS_Teleport& _value);
int UnSerialization(char* buffer, st_CTS_Temp001& _value);
int UnSerialization(char* buffer, st_CTS_Temp002& _value);
int UnSerialization(char* buffer, st_ConnectInfo& _value);
int UnSerialization(char* buffer, st_EntityInfo& _value);
int UnSerialization(char* buffer, st_Header& _value);
int UnSerialization(char* buffer, st_PlayerInfo& _value);
int UnSerialization(char* buffer, st_PlayerOtherMove& _value);
int UnSerialization(char* buffer, st_STC_AoiInPlayer& _value);
int UnSerialization(char* buffer, st_STC_AoiInPlayerMoves& _value);
int UnSerialization(char* buffer, st_STC_AoiInPlayers& _value);
int UnSerialization(char* buffer, st_STC_AoiOutPlayer& _value);
int UnSerialization(char* buffer, st_STC_AoiOutPlayers& _value);
int UnSerialization(char* buffer, st_STC_AuthCode& _value);
int UnSerialization(char* buffer, st_STC_ChangeZone& _value);
int UnSerialization(char* buffer, st_STC_ChangeingZone& _value);
int UnSerialization(char* buffer, st_STC_Complete_Login& _value);
int UnSerialization(char* buffer, st_STC_ConnectInfo& _value);
int UnSerialization(char* buffer, st_STC_LoopBack& _value);
int UnSerialization(char* buffer, st_STC_MoveStart& _value);
int UnSerialization(char* buffer, st_STC_MoveStop& _value);
int UnSerialization(char* buffer, st_STC_OtherMoveStart& _value);
int UnSerialization(char* buffer, st_STC_SpawnZone& _value);
int UnSerialization(char* buffer, st_STC_Teleport& _value);
int UnSerialization(char* buffer, st_STC_Temp001& _value);
int UnSerialization(char* buffer, st_STC_Temp002& _value);
int UnSerialization(char* buffer, st_String& _value);
int UnSerialization(char* buffer, st_Vector3F& _value);

} // namespace Rpc::GameClient
