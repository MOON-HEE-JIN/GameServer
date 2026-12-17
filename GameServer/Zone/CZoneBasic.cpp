#include "CZoneBasic.h"

#include "../NetWork/CNetServer.h"

#include "../ZoneManager/CZoneManager.h"
#include "../Log/CLog.h"
#include "../Stub/GameClient.EnumDef.g.h"


using namespace Rpc::GameClient;


void SendZoneChangeResult(CPlayer* pPlayer, int ret, int channel, int zone, const st_Vector3F& spawn)
{
	st_STC_ChangeZone packet{};
	packet.ret = ret;
	packet.channel = channel;
	packet.zone = zone;
	packet.spawn = spawn;
	pPlayer->SendPacket(packet);
}

namespace
{

	class CZoneJobRef
	{
	public:
		explicit CZoneJobRef(CPlayer* pPlayer) : m_pPlayer(pPlayer) {}
		~CZoneJobRef() { m_pPlayer->ReleaseMagRef(); }

	private:
		CPlayer* m_pPlayer;
	};
}

CZoneBasic::CZoneBasic(int channel, int ZoneID, int ProcID, int Maximum)
	: CZoneBase(channel, ZoneID, ProcID, Maximum)
{
	m_stSpawnPos.Zero();
}

CZoneBasic::~CZoneBasic()
{
}

#ifdef __ZONE_HANDOFF__
void CZoneBasic::ChangeZoneProcess()
{
	ZONE_CHANGE_JOB job;

	while (m_queue.TryDequeue(job))
	{
		CPlayer* pPlayer = job.pPlayer;
		if (pPlayer == nullptr)
			continue;
		CZoneJobRef jobRef(pPlayer);

		// Player가 종료 중이면 전환 예약을 되돌린 뒤 관련 작업을 버린다.
		if (pPlayer->GetRelease() && job.type != eZONESTATUS::RELEASE)
		{
			if (job.type == eZONESTATUS::LOGIN)
			{
				SubCount();
			}
			// 예약 실패 응답은 목적지 인원을 증가시키지 않았으므로 취소 대상에서 제외한다.
			else if ((job.type == eZONESTATUS::ENTER && job.ack && job.ret) ||
				job.type == eZONESTATUS::LEAVE)
			{
				CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
				if (pToZone != nullptr)
					pToZone->SubCount();
			}
			continue;
		}

		ZONE_CHANGE_JOB req = job;
		
		switch (job.type)
		{
		case NONE:
		case STABLE:
			break;
		case LOGIN:
		{
			if (EnterZone(pPlayer) != TransferResult::Completed)
			{
				SubCount();
				g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
				break;
			}

			pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
			SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_ERROR,
				job.toID, job.toZone, GetSpawnPos());
		}
			break;
		case ENTER:
		{
			// To --> From Zone 으로 Enter 응답 
			if (job.ack)
			{
				if (job.ret)
				{
					// Zone Enter 성공
					pPlayer->SetZoneStatus(eZONESTATUS::ENTER); // Leave -> Enter 변경

					// 자신 Zone 에게 Leave 요청 보내기
					// 여기서 Leave 를 처리해도 되지만 규칙성을 위해서 넣어준다
					req.type = eZONESTATUS::LEAVE;
					req.ack = false;
					if (!Enqueue(req))
					{
						CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
						if (pToZone != nullptr)
							pToZone->SubCount();
						pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
						SendZoneChangeResult(pPlayer, ERROR_CODE::ZONE_TRANSFER_FAILED,
							job.toID, job.toZone, st_Vector3F{});
					}
				}
				else
				{
					// Zone Enter 실패
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::ZONE_FULL,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
			// From --> To Zone 으로 Enter 요청
			else
			{
				bool bRet = TryPush(pPlayer);
				// From Zone 에서 응답 보내기
				req.ack = true;
				req.ret = bRet;
				if (!EnqueueChangeJob(job.fromID, job.fromZone, req))
				{
					if (bRet)
						SubCount();
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::ZONE_TRANSFER_FAILED,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
		}
		break;
		case LEAVE:
		{
			// From Zone 에서 Leave 완료 To Zone 에 넣어주기
			if (job.ack)
			{
				if (!job.ret)
				{
					SubCount();
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::ZONE_TRANSFER_FAILED,
						job.toID, job.toZone, st_Vector3F{});
					break;
				}

				TransferResult entered = EnterZone(pPlayer);
				if (entered == TransferResult::Failed)
				{
					SubCount();
					g_LogServer.ELog("Zone enter failed after source leave. Player:%d To:%d/%d",
						pPlayer->GetID(), job.toID, job.toZone);
					g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
					break;
				}

				// MainWorld는 Grid/Tile 등록이 끝난 뒤 성공 응답과 STABLE 상태를 공개한다.
				if (entered == TransferResult::Completed)
				{
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::NOT_ERROR,
						job.toID, job.toZone, GetSpawnPos());
				}
			}
			else
			{
				CZoneBasic* destination = g_ZoneManager.GetZone(job.toID, job.toZone);
				// 기존 Grid 유무 재검사 대신 실제 퇴장 결과로 ack를 보낼 주체를 결정한다.
				TransferResult result = destination ? LeaveForTransfer(pPlayer, destination) : TransferResult::Failed;
				if (result == TransferResult::PendingGrid)
					break;
				bool bRet = result == TransferResult::Completed;
				req.ack = true;
				req.ret = bRet;
				// To Zone 에게 Leave 완료를 보낸다
				if (!EnqueueChangeJob(job.toID, job.toZone, req))
				{
					CZoneBasic* pToZone = g_ZoneManager.GetZone(job.toID, job.toZone);
					if (pToZone != nullptr)
						pToZone->SubCount();

					bool restored = !bRet;
					if (bRet && TryPush(pPlayer))
					{
						restored = EnterZone(pPlayer) == TransferResult::Completed;
						if (!restored)
							SubCount();
					}

					if (!restored)
					{
						g_LogServer.ELog("Zone restore failed after ack enqueue failure. Player:%d From:%d/%d",
							pPlayer->GetID(), job.fromID, job.fromZone);
						g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());
						break;
					}
					pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
					SendZoneChangeResult(pPlayer, ERROR_CODE::ZONE_TRANSFER_FAILED,
						job.toID, job.toZone, st_Vector3F{});
				}
			}
		}
		break;
		case RELEASE:
		{
			// ack == true 이전 Zone 관리가 아니라서 다시 보내는것
			if (job.ack)
			{
				if (LeaveZone(pPlayer))
				{
					//CNetServer::DecrementProcCount(m_ID);
					g_Net.FreePlayer(pPlayer);
				}
				else
				{
					g_Net.FreePlayer(pPlayer);
					g_LogServer.ELog("Error Release Zone");
				}
			}
			else
			{
				if (!LeaveZone(pPlayer))
				{
					// 해당 Zone 에서 관리하지 않음
					req.ack = true;
					if (!EnqueueChangeJob(job.fromID, pPlayer->GetZoneID(), req))
						g_Net.FreePlayer(pPlayer);
				}
				else
					g_Net.FreePlayer(pPlayer);
			}
		}
		break;
		default:
			break;
		}
	}
}
#else

void CZoneBasic::EnterZoneProcess()
{
	ZONE_ENTER_JOB job;

	while (m_queueEnter.TryDequeue(job))
	{
		CPlayer* pPlayer = job.pPlayer;
		if (pPlayer == nullptr)
			continue;
		CZoneJobRef jobRef(pPlayer);

		// Player가 종료 중이면 전환 예약을 되돌린 뒤 관련 작업을 버린다.
		if (pPlayer->GetRelease() && job.type == eZONESTATUS::RELEASE)
		{
			if (!ReleaseZonePlayer(pPlayer))
			{
				g_LogServer.ELog("Error Release Zone Channel:%d Zone:%d", GetChannel(), GetZoneID());
			}
			g_Net.FreePlayer(pPlayer);
			continue;
		}
		
		if (job.type == eZONESTATUS::LEAVE)
		{
			UnregisterPlayer(pPlayer);
			continue;
		}

		TransferResult result = EnterZone(pPlayer);
	
		switch (result)
		{
		case CZoneBasic::TransferResult::Failed:
		{
			SubCount();
			g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());

			g_LogServer.ELog("Zone enter failed. Player:%d To:%d/%d",
				pPlayer->GetID(), job.Channel, job.ZoneID);
		}
			break;
		case CZoneBasic::TransferResult::Completed:
			pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
			break;
		case CZoneBasic::TransferResult::PendingGrid:
			break;
		default:
			break;
		}
	}
}
#endif

void CZoneBasic::EnterZoneProcess()
{
	ZONE_ENTER_JOB job;

	while (m_queueEnter.TryDequeue(job))
	{
		CPlayer* pPlayer = job.pPlayer;
		if (pPlayer == nullptr)
			continue;
		CZoneJobRef jobRef(pPlayer);

		// Player가 종료 중이면 전환 예약을 되돌린 뒤 관련 작업을 버린다.
		if (pPlayer->GetRelease() && job.type == eZONESTATUS::RELEASE)
		{
			if (!ReleaseZonePlayer(pPlayer))
			{
				g_LogServer.ELog("Error Release Zone Channel:%d Zone:%d", GetChannel(), GetZoneID());
			}
			g_Net.FreePlayer(pPlayer);
			continue;
		}
		
		if (job.type == eZONESTATUS::LEAVE)
		{
			UnregisterPlayer(pPlayer);
			continue;
		}

		TransferResult result = EnterZone(pPlayer);
	
		switch (result)
		{
		case CZoneBasic::TransferResult::Failed:
		{
			SubCount();
			g_Net.PlayerDisConnect(pPlayer->GetSessionHandle());

			g_LogServer.ELog("Zone enter failed. Player:%d To:%d/%d",
				pPlayer->GetID(), job.Channel, job.ZoneID);
		}
			break;
		case CZoneBasic::TransferResult::Completed:
			pPlayer->SetZoneStatus(eZONESTATUS::STABLE);
			break;
		case CZoneBasic::TransferResult::PendingGrid:
			break;
		default:
			break;
		}
	}
}

void CZoneBasic::Process()
{
}

bool CZoneBasic::RegisterPlayer(CPlayer* pPlayer)
{
	if (!pPlayer || !m_vecEntitys.AddEntity(pPlayer))
		return false;

	if (!TryChangeZone(pPlayer->GetSessionHandle(), GetProcID()))
	{
		m_vecEntitys.RemoveEntity(pPlayer);
		return false;
	}

	pPlayer->SetZoneID(GetChannel(), GetZoneID());
	pPlayer->SetZone(this);

	return true;
}

CZoneBasic::TransferResult CZoneBasic::EnterZone(CPlayer* pPlayer)
{
	return RegisterPlayer(pPlayer) ? TransferResult::Completed : TransferResult::Failed;
}

bool CZoneBasic::UnregisterPlayer(CPlayer* player)
{
	if (!m_vecEntitys.RemoveEntity(player))
		return false;
	if (!SubCount())
		g_LogServer.ELog("Zone count underflow. Channel:%d Zone:%d", GetChannel(), GetZoneID());
	return true;
}

bool CZoneBasic::LeaveZone(CPlayer* pPlayer)
{
	return LeaveForTransfer(pPlayer, nullptr) != TransferResult::Failed;
}

#ifndef __ZONE_HANDOFF__
bool CZoneBasic::ReleaseZonePlayer(CPlayer* pPlayer)
{
	return ReleaseForTransfer(pPlayer, nullptr) != TransferResult::Failed;
}
#endif

CZoneBasic::TransferResult CZoneBasic::LeaveForTransfer(CPlayer* player, CZoneBasic* destination)
{
	if (!player || !UnregisterPlayer(player))
		return TransferResult::Failed;
	player->MoveStop(player->GetPosition());
	return TransferResult::Completed;
}

#ifndef __ZONE_HANDOFF__
CZoneBasic::TransferResult CZoneBasic::ReleaseForTransfer(CPlayer* player, CZoneBasic* destination)
{
	if (!player || !UnregisterPlayer(player))
		return TransferResult::Failed;
	player->MoveStop(player->GetPosition());
	return TransferResult::Completed;
}
#endif

#ifdef __ZONE_HANDOFF__
bool CZoneBasic::Enqueue(ZONE_CHANGE_JOB& job)
{
	if (!m_bActive.load() || job.pPlayer == nullptr)
		return false;

	job.pPlayer->AddMagRef();
	m_queue.Enqueue(std::move(job));
	return true;
}
#else

bool CZoneBasic::EnqueueEnterQueue(ZONE_ENTER_JOB& job)
{
	if (!m_bActive.load() || job.pPlayer == nullptr)
		return false;

	job.pPlayer->AddMagRef();
	m_queueEnter.Enqueue(std::move(job));
	return true;
}
#endif

bool CZoneBasic::EnqueueEnterQueue(ZONE_ENTER_JOB& job)
{
	if (!m_bActive.load() || job.pPlayer == nullptr)
		return false;

	job.pPlayer->AddMagRef();
	m_queueEnter.Enqueue(std::move(job));
	return true;
}

bool CZoneBasic::TryPush(CPlayer* pPlayer)
{
	if (pPlayer == nullptr)
	{
		g_LogGame.ELog("ERROR pPlayer == nullptr CZoneBase::TryPush");
		return false;
	}

	if (!TryAddCount())
	{
		g_LogGame.ELog("ERROR MaximumUser %d == m_iCurCnt %d  CZoneBase::TryPush", GetMaximum(), GetCurCnt());
		return false;
	}
	return true;
}

bool CZoneBasic::TryEnterZone()
{
	return GetCurCnt() < GetMaximum();
}

void CZoneBasic::BoradCast(CPacket* pPacket, COORDINATE pivot, CPlayer* pPlayer)
{
	int nLoop = m_vecEntitys.GetSize();

	const std::vector<CEntity*>& m_vecPlayers = m_vecEntitys.GetVector();
	for (int i = 0; i < nLoop; i++)
	{
		if (m_vecPlayers[i] == pPlayer)
			continue;

		CPlayer* pSendPlayer = dynamic_cast<CPlayer*>(m_vecPlayers[i]);
		if (pSendPlayer == nullptr)
			continue;

		pSendPlayer->SendPacket(pPacket);
	}
}
