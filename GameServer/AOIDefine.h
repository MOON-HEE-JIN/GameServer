#pragma once
#include <functional>
#include "NetWork/NetWorkDefine.h"
#include "GameServerDef.h"

enum class eAOIJobType
{
	NONE,
	AOI_IN,
	AOI_OUT,
	AOI_MOVE,
	AOI_REMOVE,
};

struct AOI_TILE_INFO
{
	COORDINATE tile{ -1, -1 };
	COORDINATE beforetile{ -1, -1 };
};

struct AOI_ENTITY_INFO
{
	int entityType;
	int entityID;
	SESSION_HANDLE session;
};

class CEntity;

struct AOI_JOB
{
	CEntity* pEntity = nullptr;
	eAOIJobType type;
	AOI_ENTITY_INFO entityInfo;
	AOI_TILE_INFO tileInfo;
	CPacket packet;
};

struct AOI_ENTITY_SESSION
{
	int id;
	SESSION_HANDLE session;

	AOI_ENTITY_SESSION(int _id, SESSION_HANDLE _session) : id(_id), session(_session) {};

	bool operator ==(const AOI_ENTITY_SESSION& obj) const
	{
		return id == obj.id && session.Handle == obj.session.Handle && session.Gen == obj.session.Gen;
	}
};

struct AOI_PLAYER_SESSION_HASH
{
	size_t operator()(const AOI_ENTITY_SESSION& obj) const
	{
		return std::hash<int>{}(obj.id);
	}
};

struct AOI_PLAYER_JOB
{
	eAOIJobType type;
	int objectType;
	AOI_ENTITY_SESSION id;
	
	AOI_PLAYER_JOB()
		: type(eAOIJobType::NONE), objectType(0), id(0, SESSION_HANDLE{}){}

	bool operator==(const AOI_PLAYER_JOB& obj) const
	{
		return type == obj.type && objectType == obj.objectType && id == obj.id;
	}
};

struct AOI_PLAYER_JOB_HASH
{
	size_t operator()(const AOI_PLAYER_JOB& obj) const
	{
		size_t seed = AOI_PLAYER_SESSION_HASH{}(obj.id);
		auto combine = [&seed](int value)
		{
			seed ^= std::hash<int>{}(value) + 0x9e3779b9u + (seed << 6) + (seed >> 2);
		};
		combine(obj.id.session.Handle);
		combine(obj.id.session.Gen);
		combine(obj.objectType);
		combine(static_cast<int>(obj.type));
		return seed;
	}
};
