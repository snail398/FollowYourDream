inline tile_chunk*
GetTileChunk(tile_map* tileMap, uint32 tileChunkX, uint32 tileChunkY, uint32 tileChunkZ)
{
	tile_chunk* tileChunk = 0;
	if ((tileChunkX >= 0) && (tileChunkX < tileMap->TileChunkCountX) && (tileChunkY >= 0) && (tileChunkY < tileMap->TileChunkCountY) && (tileChunkZ >= 0) && (tileChunkZ < tileMap->TileChunkCountZ))
	{
		tileChunk = &tileMap->TileChunks[tileChunkZ * tileMap->TileChunkCountY * tileMap->TileChunkCountX +
										 tileChunkY * tileMap->TileChunkCountX + 
										 tileChunkX];
	}
	return(tileChunk);
}

inline uint32
GetTileValueUnchecked(tile_map* tileMap, tile_chunk* tileChunk, uint32 tileX, uint32 tileY)
{
	Assert(tileChunk);
	Assert(tileX < tileMap->ChunkDim);
	Assert(tileY < tileMap->ChunkDim);
	uint32 tileChunkValue = tileChunk->Tiles[tileY * tileMap->ChunkDim + tileX];
	return(tileChunkValue);
}

inline void
SetTileValueUnchecked(tile_map* tileMap, tile_chunk* tileChunk, uint32 tileX, uint32 tileY, uint32 tileValue)
{
	Assert(tileChunk);
	Assert(tileX < tileMap->ChunkDim);
	Assert(tileY < tileMap->ChunkDim);
	tileChunk->Tiles[tileY * tileMap->ChunkDim + tileX] = tileValue;
}

inline uint32
GetTileValue(tile_map* tileMap, tile_chunk* tileChunk, uint32 testTileX, uint32 testTileY)
{
	uint32 tileChunkValue = 0;

	if (tileChunk && tileChunk->Tiles)
	{
		tileChunkValue = GetTileValueUnchecked(tileMap, tileChunk, testTileX, testTileY);
	}

	return(tileChunkValue);
}

inline void
SetTileValue(tile_map* tileMap, tile_chunk* tileChunk, uint32 testTileX, uint32 testTileY, uint32 tileValue)
{
	if (tileChunk && tileChunk->Tiles)
	{
		SetTileValueUnchecked(tileMap, tileChunk, testTileX, testTileY, tileValue);
	}

}

inline tile_chunk_position
GetChunkPositionFor(tile_map* tileMap, uint32 absTileX, uint32 absTileY, uint32 absTileZ)
{
	tile_chunk_position result;

	result.TileChunkX = absTileX >> tileMap->ChunkShift;
	result.TileChunkY = absTileY >> tileMap->ChunkShift;
	result.TileChunkZ = absTileZ;
	result.RelTileX = absTileX & tileMap->ChunkMask;
	result.RelTileY = absTileY & tileMap->ChunkMask;

	return (result);
}

internal uint32
GetTileValue(tile_map* tileMap, uint32 absTileX, uint32 absTileY, uint32 absTileZ)
{

	tile_chunk_position chunkPos = GetChunkPositionFor(tileMap, absTileX, absTileY, absTileZ);
	tile_chunk* tileChunk = GetTileChunk(tileMap, chunkPos.TileChunkX, chunkPos.TileChunkY, chunkPos.TileChunkZ);
	uint32 tileChunkValue = GetTileValue(tileMap, tileChunk, chunkPos.RelTileX, chunkPos.RelTileY);

	return(tileChunkValue);
}

internal uint32
GetTileValue(tile_map* tileMap, tile_map_position pos)
{
	uint32 tileChunkValue = GetTileValue(tileMap, pos.AbsTileX, pos.AbsTileY, pos.AbsTileZ);
	return(tileChunkValue);
}

internal bool32
IsTileValueEmpty(uint32 tileValue)
{
	bool32 empty = ((tileValue == 1) || (tileValue == 3) || (tileValue == 4));
	return(empty);
}

internal bool32
IsTileMapPointEmpty(tile_map* tileMap, tile_map_position canPos)
{
	uint32 tileChunkValue = GetTileValue(tileMap, canPos.AbsTileX, canPos.AbsTileY, canPos.AbsTileZ);
	bool32 empty = IsTileValueEmpty(tileChunkValue);
	return(empty);
}

internal void
SetTileValue(memory_arena* arena, tile_map* tileMap, uint32 absTileX, uint32 absTileY, uint32 absTileZ, uint32 tileValue)
{
	tile_chunk_position chunkPos = GetChunkPositionFor(tileMap, absTileX, absTileY, absTileZ);
	tile_chunk* tileChunk = GetTileChunk(tileMap, chunkPos.TileChunkX, chunkPos.TileChunkY, chunkPos.TileChunkZ);
	
	Assert(tileChunk);

	if (!tileChunk->Tiles)
	{
		uint32 tileCount = tileMap->ChunkDim * tileMap->ChunkDim;
		tileChunk->Tiles = PushArray(arena, tileCount, uint32);
		for (uint32 tileIndex = 0; tileIndex < tileCount; ++tileIndex)
		{
			tileChunk->Tiles[tileIndex] = 1;
		}
	}
	SetTileValue(tileMap, tileChunk, chunkPos.RelTileX, chunkPos.RelTileY, tileValue);
}

//
//
//

inline void
RecanonicalizeCoord(tile_map* tileMap, uint32* tile, real32* tileRel)
{
	int32 offset = RoundReal32ToInt32(*tileRel / tileMap->TileSideInMeters);

	*tile += offset;
	*tileRel -= (offset)*tileMap->TileSideInMeters;

	Assert(*tileRel >= -0.5f * tileMap->TileSideInMeters);
	Assert(*tileRel <= 0.5f * tileMap->TileSideInMeters);
}

inline tile_map_position
MapIntoTileSpace(tile_map* tileMap, tile_map_position basePosition, v2 offset)
{
	tile_map_position result = basePosition;

	result.Offset += offset;
	RecanonicalizeCoord(tileMap, &result.AbsTileX, &result.Offset.X);
	RecanonicalizeCoord(tileMap, &result.AbsTileY, &result.Offset.Y);

	return(result);
}

inline bool32
AreOnSameTile(tile_map_position* a, tile_map_position* b) {
	bool32 result = (a->AbsTileX == b->AbsTileX) && (a->AbsTileY == b->AbsTileY) && (a->AbsTileZ == b->AbsTileZ);
	return (result);
}

internal tile_map_difference 
Subtract(tile_map* tileMap, tile_map_position* a, tile_map_position* b)
{
	tile_map_difference result;

	v2 dTileXY = { ((real32)a->AbsTileX - (real32)b->AbsTileX), ((real32)a->AbsTileY - (real32)b->AbsTileY) };
	real32 dTileZ = ((real32)a->AbsTileZ - (real32)b->AbsTileZ);

	result.dXY = dTileXY * tileMap->TileSideInMeters + (a->Offset - b->Offset);
	result.dZ = dTileZ * tileMap->TileSideInMeters + (0);

	return(result);
}

inline tile_map_position
CenteredTilePoint(uint32 absTileX, uint32 absTileY, uint32 absTileZ)
{
	tile_map_position result = {};
	result.AbsTileX = absTileX;
	result.AbsTileY = absTileY;
	result.AbsTileZ = absTileZ;

	return(result);
}