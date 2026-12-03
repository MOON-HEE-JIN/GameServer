#pragma once

#include "ChatGame.StructDef.g.h" 

namespace Rpc::ChatGame
{

int Serialization(char* buffer, st_CTS_HearBeat& _value);
int Serialization(char* buffer, st_Message& _value);
int Serialization(char* buffer, st_STC_HearBeat& _value);
int Serialization(char* buffer, st_STC_Notify_Location& _value);



int UnSerialization(char* buffer, st_CTS_HearBeat& _value);
int UnSerialization(char* buffer, st_Message& _value);
int UnSerialization(char* buffer, st_STC_HearBeat& _value);
int UnSerialization(char* buffer, st_STC_Notify_Location& _value);

} // namespace Rpc::ChatGame
