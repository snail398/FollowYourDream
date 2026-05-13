#pragma once

#include "fydp_platform.h"

#define Minimum(a, b) ((a < b) ? (a) : (b))
#define Maximum(a, b) ((a > b) ? (a) : (b))


struct memory_arena
{
	memory_index Size;
	uint8* Base;
	memory_index Used;
};

internal void
InitializeArena(memory_arena* arena, memory_index size, uint8* base)
{
	arena->Size = size;
	arena->Base = base;
	arena->Used = 0;
}

#define PushStruct(arena, type) (type*)PushSize_(arena, sizeof(type))
#define PushArray(arena, count, type) (type*)PushSize_(arena, (count) * sizeof(type))

internal void*
PushSize_(memory_arena* arena, memory_index size)
{
	Assert(arena->Used + size <= arena->Size);
	void* result = arena->Base + arena->Used;
	arena->Used += size;

	return (result);
}
#include "fydp_math.h"
#include "fydp_intrinsics.h"
#include "fydp_tile.h"

struct world
{
	tile_map* TileMap;
};

struct loaded_bitmap 
{
	int32 Width;
	int32 Height;
	uint32* Pixels;
};

struct hero_bitmaps
{
	loaded_bitmap Image;
	v2 Align;
};

struct high_entity
{
	v2 Position;
	v2 Velocity;
	uint32 AbsTileZ;
	uint32 Facing;

	real32 Z;
	real32 dZ;
};

struct low_entity
{
};

struct dormant_entity
{
	tile_map_position Position;
	real32 Width, Height;

	bool32 Collides;
	int32 dAbsTileZ;
};

enum entity_residence
{
	EntityResidence_Nonexistant,
	EntityResidence_High,
	EntityResidence_Low,
	EntityResidence_Dormant,
};

struct entity
{
	uint32 Residence;
	low_entity* Low;
	dormant_entity* Dormant;
	high_entity* High;
};

struct game_state
{
	memory_arena WorldArena;
	world* World;

	uint32 CameraFollowingEntityIndex;
	tile_map_position CameraP;

	uint32 PlayerIndexForController[ArrayCount(((game_input*)0)->Controllers)];

	uint32 EntityCount;
	entity_residence EntityResidence[256];
	high_entity HighEntities[256];
	low_entity LowEntities[256];
	dormant_entity DormantEntities[256];

	loaded_bitmap Backdrop;
	hero_bitmaps HeroBitmaps[4];
};
