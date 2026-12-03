#pragma once

#include <map>
#include <functional> 

namespace Rpc::GameClient
{

template<typename Object, typename Packet>
class ClientToGameServerStub
{
public:
	ClientToGameServerStub(){InitRegisterFuncPointer();}
	virtual void DO_GAME_Proc(int type, Object* pTarget, Packet& cPacket);
	virtual void DO_LOGIN_Proc(int type, Object* pTarget, Packet& cPacket);
	virtual void DO_OBSERVER_Proc(int type, Object* pTarget, Packet& cPacket);
private:
	std::map<int, std::function<int(Object*, Packet&)>> m_mapGAMEProc;
	std::map<int, std::function<int(Object*, Packet&)>> m_mapLOGINProc;
	std::map<int, std::function<int(Object*, Packet&)>> m_mapOBSERVERProc;
	void InitRegisterFuncPointer();
private:
	virtual int DO_GAME_CHANGEZONE(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_GAME_LOOPBACK(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_GAME_MOVESTART(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_GAME_MOVESTOP(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_GAME_TELEPORT(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_LOGIN_AUTHCODE(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_LOGIN_SPAWN_ZONE(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_LOGIN_TEMP_001(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_LOGIN_TEMP_002(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_ERROR_PACKET(Object* pTarget, Packet& pReqPacket) = 0;
	virtual int DO_ERROR_RESULT(Object* pTarget, int ret, int type) = 0;

};

} // namespace Rpc::GameClient
