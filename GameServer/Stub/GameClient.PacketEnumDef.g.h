#pragma once

namespace Rpc::GameClient
{

namespace GAME 
 {
	enum GAME
	{
		LOOPBACK,					//0
		CHANGEZONE,					//
		AOI_IN_PLAYER,					//AOI 안에 들어온 Player
		AOI_IN_PLAYERS,					//AOI 안에 들어온 Players 여러 개
		AOI_OUT_PLAYER,					//AOI 밖으로 나간 Player
		AOI_OUT_PLAYERS,					//AOI 밖으로 나간 Players 여러 개
		MOVESTART,					//
		MOVESTOP,					//
		CHANGEINGZONE,					//
		TELEPORT,					//
		OTHERMOVESTART,					//다른 객체 움직임 시작
		AOI_IN_PLAYERS_MOVE,					//AOI 안에 들어온 Player Move 패킷
	};
};

namespace LOGIN 
 {
	enum LOGIN
	{
		AUTHCODE,					//login서버 에서 받은 코드값 전달
		CONNECTINFO,					//서버 핸들값
		TEMP_001,					//임시 패킷
		TEMP_002,					//임시 패킷
		COMPLETE_LOGIN,					//login 완료
		SPAWN_ZONE,					//로그인 완료후 들어갈 존
	};
};

namespace OBSERVER 
 {
	enum OBSERVER
	{
		CONNET_OBSERVER = 1000001,			//100001
	};
};

} // namespace Rpc::GameClient
