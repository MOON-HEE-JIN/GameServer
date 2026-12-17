#include "PacketProc.h"
#include "NetWork/CNetServer.h"
#include "GameServerDef.h"
#include "Log/CLog.h"
#include "ZoneManager/CZoneManager.h"
#include "CUtill/CUtill.h"

#include "Stub/GameClient.EnumDef.g.h"
#include "Stub/GameClient.StructDef.g.h"

int PacketProc::DO_GAME_LOOPBACK(CPlayer* pTarget, CPacket& pReqPacket)
{
    if (pTarget == nullptr)
        return ERROR_CODE::NOT_FIND_PID;

    st_CTS_LoopBack data{};
    pReqPacket >> data;
    
    st_STC_LoopBack pack{};
    pack.ret = 0;
    pack.data = data.data;
    
    pTarget->SendPacket(pack);

    return 0;
}

int PacketProc::DO_ERROR_PACKET(CPlayer* pTarget, CPacket& pReqPacket)
{
    return 0;
}

int PacketProc::DO_ERROR_RESULT(CPlayer* pTarget, int ret, int type)
{
    if (pTarget == nullptr)
        return ERROR_CODE::NOT_FIND_PID;

    switch (type)
    {
    case GAME::MOVESTART:
    {
        st_STC_MoveStart e{};
        e.ret = ret;
        e.pos = pTarget->GetPosition();
        pTarget->SendPacket(e);
        break;
    }
    case GAME::MOVESTOP:
    {
        st_STC_MoveStop e{};
        e.ret = ret;
		e.type = pTarget->GetType();
		e.ID = pTarget->GetID();
        e.pos = pTarget->GetPosition();
        pTarget->SendPacket(e);
        break;
    }
	case GAME::TELEPORT:
	{
		st_STC_Teleport e{};
		e.ret = ret;
		e.pos = pTarget->GetPosition();
		pTarget->SendPacket(e);
		break;
	}
	case GAME::CHANGEZONE:
	{
		st_STC_ChangeZone e{};
		e.ret = ret;
		e.channel = pTarget->GetChannel();
		e.zone = pTarget->GetZoneID();
		e.spawn = pTarget->GetPosition();
		pTarget->SendPacket(e);
		break;
	}
    default:
    {
        CPacket pack;
        // header + returnvalue
        pack << type << static_cast<int>(sizeof(ret)) << ret;
        pTarget->SendPacket(&pack);
        break;
    }
    }

    return 0;
}

int PacketProc::DO_GAME_CHANGEZONE(CPlayer* pTarget, CPacket& pReqPacket)
{
    if (pTarget == nullptr)
        return ERROR_CODE::NOT_FIND_PID;

    st_CTS_ChangeZone data{};
    pReqPacket >> data;
    
    if (!g_ZoneManager.IsValidChannelZone(data.channel, data.zone))
        return ERROR_CODE::ZONE_ID;

    const int prevZoneID = pTarget->GetZoneID();
    if (!g_ZoneManager.IsValidZoneID(prevZoneID))
        return ERROR_CODE::ZONE_ID;

    if (pTarget->GetChannel() == data.channel && prevZoneID == data.zone)
        return ERROR_CODE::EQUAL_PID;

    // 기존 직접 Enter -> 요청 Job 을 주는쪽으로 수정

    //  이동 실패
    if (!g_ZoneManager.ReqEnterZone(pTarget, data.channel, data.zone))
        return ERROR_CODE::ZONE_TRANSFER_FAILED;

    // 이동 성공 패킷은 이동이 완료되고 보낸다

    return ERROR_CODE::NOT_ERROR;
}

int PacketProc::DO_GAME_MOVESTART(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_CTS_MoveStart req{};
    pReqPacket >> req;

	CZoneBase* pZone = g_ZoneManager.GetZone(pTarget->GetChannel(), pTarget->GetZoneID());
	if (pZone == nullptr)
		return ERROR_CODE::ZONE_ID;
	if (pZone->GetWidth() > 0 && pZone->GetHeight() > 0 && !pZone->CheckPos(req.goal))
		return ERROR_CODE::POSITION_OUT_OF_BOUNDS;

    float dist = pTarget->GetPosition().DistanceToNSquared(req.pos);
    if (dist > POSITION_TOLERANCE * POSITION_TOLERANCE)
    {
        g_LogGame.DLog("NOT EQUAL POSITION CLIENT[%.2f, %.2f] - SERVER[%.2f, %.2f]",
			req.pos.X, req.pos.Y, pTarget->GetPosition().X, pTarget->GetPosition().Y);
        return ERROR_CODE::NOT_EQUAL_POSITION;
    }
    
#ifdef __DEBUG__
	st_Vector3F dir = pTarget->GetPosition().Direction(req.goal);
    if (dir.DistanceToSquared(req.dir) > 1)
    {
        g_LogGame.DLog("NOT EQUAL DIRECTION CLIENT[%.2f, %.2f] - SERVER[%.2f, %.2f]",
            req.dir.X, req.dir.Y, dir.X, dir.Y);
    }
#endif // __DEBUG__
    int ret = pTarget->MoveStart(req.goal, req.dir);
    if (ret != 0)
        return ret;

    //g_LogGame.DLog("Player[%d] MoveStart Goal[%.2f, %.2f, %.2f] Dir[%.2f, %.2f, %.2f]",
		//pTarget->GetPlayerHandle(), req.goal.X, req.goal.Y, req.goal.Z, req.dir.X, req.dir.Y, req.dir.Z);

    st_STC_MoveStart res{};
    res.ret = 0;
    res.pos = pTarget->GetPosition();
    pTarget->SendPacket(res);

    st_STC_OtherMoveStart othermove{};
    othermove.ID = pTarget->GetID();
    othermove.type = pTarget->GetType();
    othermove.dir = pTarget->GetDirVector();
    othermove.pos = pTarget->GetPosition();
    
    pTarget->BroadCast(othermove);
    return 0;
}

int PacketProc::DO_GAME_MOVESTOP(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_CTS_MoveStop req{};
    pReqPacket >> req;
    
	float dist = pTarget->GetPosition().DistanceToNSquared(req.pos);
    if (dist > POSITION_TOLERANCE * POSITION_TOLERANCE)
    {
		g_LogGame.DLog("NOT EQUAL POSITION CLIENT[%.2f, %.2f] - SERVER[%.2f, %.2f]", req.pos.X, req.pos.Z, pTarget->GetPosition().X, pTarget->GetPosition().Y);
        //return ERROR_CODE::NOT_EQUAL_POSITION;
    }

    int ret = pTarget->MoveStop(req.pos);
    if (ret != 0)
    {
        g_LogGame.ELog("Not PopMoveVector Player[%d] MoveStop Error[%d] Goal[%.2f, %.2f, %.2f] Dir[%.2f, %.2f, %.2f]",
			pTarget->GetID(), ret, req.pos.X, req.pos.Y, req.pos.Z, pTarget->GetDirVector().X, pTarget->GetDirVector().Y, pTarget->GetDirVector().Z);
        return ret;
    }

    st_STC_MoveStop res{};
    res.ret = 0;
    res.type = pTarget->GetType();
    res.ID = pTarget->GetID();
    res.pos = pTarget->GetPosition();
    pTarget->SendPacket(res);

    pTarget->BroadCast(res);
    
    return 0;
}

int PacketProc::DO_GAME_TELEPORT(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_CTS_Teleport req{};
    pReqPacket >> req;

    
    // 이후 에러코드 수정 해야함
    CZoneBase* pZone = g_ZoneManager.GetZone(pTarget->GetChannel(), pTarget->GetZoneID());
    if (pZone == nullptr)
		return ERROR_CODE::ZONE_ID;
    
    if (!pZone->CheckPos(req.pos))
		return ERROR_CODE::POSITION_OUT_OF_BOUNDS;

	if (!pTarget->Teleport(req.pos))
		return ERROR_CODE::TELEPROT_FAILED;

    g_LogGame.DLog("TelePort");
    return ERROR_CODE::NOT_ERROR;
}

int PacketProc::DO_LOGIN_AUTHCODE(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_CTS_AuthCode req;
    pReqPacket >> req;

	// 역직렬화한 토큰으로 로그인 존에서 월드 이동을 요청한다.
	if (!g_Net.AddAuthCodePlayer(req.token, pTarget))
		return ERROR_CODE::INVALID_AUTH_CODE;
    /*
	// 일단 0채널 MainWorld(Zone 1)로 이동 추후 에 패킷 으로 채널 존 을 받아 이동 로그인 단계 에서
	if (!g_ZoneManager.ReqEnterZone(pTarget, 0, 1))
		return ERROR_CODE::ZONE_ID;
    */

	st_STC_AuthCode res;
    res.ret = 0;
	pTarget->SendPacket(res);

    st_STC_ConnectInfo pack;
    pack.info.ID = pTarget->GetID();

    pTarget->SendPacket(pack);

	return ERROR_CODE::NOT_ERROR;
}

int PacketProc::DO_LOGIN_TEMP_001(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_STC_Temp001 res;
    res.ret = 0;
    pTarget->SendPacket(res);
    return 0;
}

int PacketProc::DO_LOGIN_TEMP_002(CPlayer* pTarget, CPacket& pReqPacket)
{
    st_STC_Temp002 res;
    res.ret = 0;
    pTarget->SendPacket(res);

    // 로그인 완료 마지막 단계 에서 전송
    st_STC_Complete_Login res2;
    res2.ret = 0;
    pTarget->SendPacket(res2);

  	pTarget->SetLoginComplete();
    return 0;
}

int PacketProc::DO_LOGIN_SPAWN_ZONE(CPlayer* pTarget, CPacket& pReqPacket)
{
	st_CTS_SpawnZone req;
	pReqPacket >> req;

    req.channel;
    req.zone;

	if (pTarget->GetLoginComplete() == false)
		return ERROR_CODE::LOGIN_NOT_COMPLETE;

    st_STC_SpawnZone res;
    res.ret = 0; 
    pTarget->SendPacket(res);

    g_ZoneManager.ReqEnterZone(pTarget, req.channel, req.zone);
    return 0;
}

