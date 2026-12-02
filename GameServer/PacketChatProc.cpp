#include "PacketChatProc.h"
#include "./NetWork/CNetChatServer.h"

int PacketChatProc::DO_CHAT_HEARTBEAT(CSession* pTarget, CPacket& pReqPacket)
{
    g_ChatNet.UpdateHeartBeat();
    return 0;
}

int PacketChatProc::DO_ERROR_PACKET(CSession* pTarget, CPacket& pReqPacket)
{
    return 0;
}

int PacketChatProc::DO_ERROR_RESULT(CSession* pTarget, int ret, int type)
{
    return 0;
}
