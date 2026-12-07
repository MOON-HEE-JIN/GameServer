#pragma once

namespace Rpc::GameClient
{

namespace ERROR_CODE 
 {
	enum ERROR_CODE
	{
		NOT_ERROR,					//
		NOT_FIND_PID,					//PID 에러
		EQUAL_PID,					//
		PLAYER_ID,					//플레이어 아이디 오류
		ZONE_ID,					//존 아이디 오류
		NOT_EQUAL_POSITION,					//위치 가 다르다
		ZONE_CHANEING,					//
		LOGIN_NOT_COMPLETE,					//
		INVALID_AUTH_CODE,					//
		AUTH_CODE_INT_USE,					//
		ZONE_FULL,					//
		ZONE_TRANSFER_FAILED,					//
		POSITION_OUT_OF_BOUNDS,					//
		MOVE_REGISTERATION_FAILED,					//
		TELEPROT_FAILED,					//
		GRID_NOT_FOUND,					//
	};
};

} // namespace Rpc::GameClient
