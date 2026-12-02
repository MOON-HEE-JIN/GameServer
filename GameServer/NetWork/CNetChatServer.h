#pragma once

#include "CBaseNet.h"
#include "../Stub/ChatGame.Serialization.g.h"

using namespace Rpc::ChatGame;

class CNetChatServer : public CBaseNet
{
private:
	CSession* m_pChatSession;
	__int64 m_iiHeartbeatTime;
public:
	int Initializer(int Port, int RunWorkerThreadCount) override;

protected:
	bool OnClientJoin(CSession* pSession) override;
	void OnRecv(CSession* pSession, int type, CPacket& packet) override;
	void OnDisconnect(CSession* pSession) override;
public:
	void UpdateHeartBeat();
	template<typename T>
	void SendPacket(T& value)
	{
		CPacket pack;
		pack << value;
		SendPacket(&pack);
	}
	void SendPacket(CPacket* pPacket)
	{
		if (m_pChatSession == nullptr)
			return;
		m_pChatSession->SendPacket(pPacket);
	}
};

extern CNetChatServer g_ChatNet;