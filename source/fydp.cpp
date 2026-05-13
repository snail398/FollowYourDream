#include "fydp.h"
#include "fydp_tile.cpp"
#include "fydp_random.h"

internal void
GameOutputSound(game_sound_output_buffer* soundBuffer)
{
	local_persist real32 tSine;
	int16 toneVolume = 3000;
	int toneHz = 256;
	int wavePeriod = soundBuffer->SamplesPerSecond / toneHz;

	int16* sampleOut = soundBuffer->Samples;
	for (int sampleIndex = 0; sampleIndex < soundBuffer->SampleCount; ++sampleIndex)
	{
#if 0
		real32 sineValue = sinf(tSine);
		int16  sampleValue = (int16)(sineValue * toneVolume);
#else
		int16  sampleValue = 0;
#endif
		*sampleOut++ = sampleValue;
		*sampleOut++ = sampleValue;

		tSine += 2.0f * Pi32 * 1 / (real32)wavePeriod; 
	}
}

internal void
DrawRectangle(game_offscreen_buffer* buffer, v2 vMin, v2 vMax, real32 r, real32 g, real32 b)
{
	int32 minX = RoundReal32ToInt32(vMin.X);
	int32 minY = RoundReal32ToInt32(vMin.Y);
	int32 maxX = RoundReal32ToInt32(vMax.X);
	int32 maxY = RoundReal32ToInt32(vMax.Y);

	if (minX < 0)
	{
		minX = 0;
	}
	if (minY < 0)
	{
		minY = 0;
	}
	if (maxX > buffer->Width) 
	{
		maxX = buffer->Width;
	}
	if (maxY > buffer->Height)
	{
		maxY = buffer->Height;
	}
	uint32 color = (RoundReal32ToUInt32(r * 255.0f) << 16) |
				   (RoundReal32ToUInt32(g * 255.0f) << 8) |
				   (RoundReal32ToUInt32(b * 255.0f) << 0);
	uint8* row = ((uint8*)buffer->Memory + minX * buffer->BytesPerPixel + minY * buffer->Pitch);

	for (int y = minY; y < maxY; ++y)
	{
		uint32* pixel = (uint32*)row;
		for (int x = minX; x < maxX; ++x)
		{
			*pixel++ = color;
		}
		row += buffer->Pitch;
	}

}

internal void
RenderWeirdGradient(game_offscreen_buffer* buffer, int blueOffset, int greenOffset)
{
	int width = buffer->Width;
	uint8* Row = (uint8*)buffer->Memory;
	for (int y = 0; y < buffer->Height; ++y)
	{
		uint32* Pixel = (uint32*)Row;
		for (int x = 0; x < buffer->Width; ++x)
		{
			uint8 blue = (uint8)(x + blueOffset);
			uint8 green = (uint8)(y + greenOffset);
			*Pixel++ = ((green << 8) | blue); 
		}
		Row += buffer->Pitch;
	}
}

internal void
RenderPlayer(game_offscreen_buffer* backbuffer, int playerX, int playerY, uint32 color)
{
	uint8* endOfBuffer = (uint8*)backbuffer->Memory + (backbuffer->BytesPerPixel * backbuffer->Width)  + (backbuffer->Pitch * backbuffer->Height);
	int top = playerY;
	int bottom = playerY + 10;
	for (int x = playerX; x < playerX + 10; ++x)
	{
		uint8* pixel = ((uint8*)backbuffer->Memory + x * (backbuffer->BytesPerPixel) + top * backbuffer->Pitch);
		for (int y = top; y < bottom; ++y)
		{
			if ((pixel >= backbuffer->Memory) && (pixel < endOfBuffer))
			{
				*(uint32*)pixel = color;
				pixel += backbuffer->Pitch;
			}
		}
	}
}

#pragma pack(push, 1)
struct bitmap_header
{
	uint16 FileType;
	uint32 FileSize;
	uint16 Reserved1;
	uint16 Reserved2;
	uint32 BitmapOffset;
	uint32 Size;
	int32 Width;
	int32 Height;
	uint16 Planes;
	uint16 BitsPerPixel;
	uint32 Compression;
	uint32 SizeOfBitMap;
	uint32 HorzResolution;
	uint32 VertResolution;
	uint32 ColorsUser;
	uint32 ColorsImportant;


	uint32 RedMask;
	uint32 GreenMask;
	uint32 BlueMask;
};
#pragma pack(pop)

internal loaded_bitmap
DEBUGLoadBMP(thread_context* thread, debug_platform_read_entire_file *readEntireFile, char* fileName)
{
	loaded_bitmap result = {};
	debug_read_file_result readResult;
	readResult = readEntireFile(thread, fileName);
	if (readResult.ContentsSize != 0)
	{
		bitmap_header* header = (bitmap_header*)(readResult.Contents);
		uint32* pixels = (uint32*)((uint8*)readResult.Contents + header->BitmapOffset);
		result.Pixels = pixels;
		result.Width = header->Width;
		result.Height = header->Height;

		uint32 redMask = header->RedMask;
		uint32 greenMask = header->GreenMask;
		uint32 blueMask = header->BlueMask;
		uint32 alphaMask = ~(redMask | greenMask | blueMask) ;

		bit_scan_result redShift = FindLeastSignificantSetBit(redMask);
		bit_scan_result greenShift = FindLeastSignificantSetBit(greenMask);
		bit_scan_result blueShift = FindLeastSignificantSetBit(blueMask);
		bit_scan_result alphaShift = FindLeastSignificantSetBit(alphaMask);

		Assert(redShift.Found);
		Assert(greenShift.Found);
		Assert(blueShift.Found);
		Assert(alphaShift.Found);

		uint32* sourceDest = pixels;
		for (int32 y = 0; y < header->Width; ++y)
		{
			for (int32 x = 0; x < header->Height; ++x)
			{
				uint32 c = *sourceDest;

				*sourceDest++ = ((((c >> alphaShift.Index) & 0xFF) << 24) |
								(((c >> redShift.Index) & 0xFF) << 16) |
								(((c >> greenShift.Index) & 0xFF) << 8) |
								(((c >> blueShift.Index) & 0xFF) << 0));

			}
		}
	}
	return (result);
}

internal void
DrawBitmap(game_offscreen_buffer *buffer, loaded_bitmap* bitmap, real32 realX, real32 realY, int32 alignX = 0, int32 alignY = 0)
{
	realX -= (real32)alignX;
	realY -= (real32)alignY;

	int32 minX = RoundReal32ToInt32(realX);
	int32 minY = RoundReal32ToInt32(realY);
	int32 maxX = RoundReal32ToInt32(realX + (real32)bitmap->Width);
	int32 maxY = RoundReal32ToInt32(realY + (real32)bitmap->Height);

	int32 sourceOffsetX = 0;
	int32 sourceOffsetY = 0;

	if (minX < 0)
	{
		sourceOffsetX = -minX;
		minX = 0;
	}
	if (minY < 0)
	{
		sourceOffsetY = -minY;
		minY = 0;
	}
	if (maxX > buffer->Width)
	{
		maxX = buffer->Width;
	}
	if (maxY > buffer->Height)
	{
		maxY = buffer->Height;
	}

	uint32* sourceRow = bitmap->Pixels + bitmap->Width * (bitmap->Height - 1);
	sourceRow += -sourceOffsetY * bitmap->Width + sourceOffsetX;
	uint8* destRow = ((uint8*)buffer->Memory + minX * buffer->BytesPerPixel + minY * buffer->Pitch);

	for (int y = minY; y < maxY; ++y)
	{
		uint32* dest = (uint32*)destRow;
		uint32* source = sourceRow;
		for (int x = minX; x < maxX; ++x)
		{
			real32 a = (real32)((*source >> 24) & 0xFF) / 255.0f;
			real32 sr = (real32) ((*source >> 16) & 0xFF);
			real32 sg = (real32) ((*source >> 8) & 0xFF);
			real32 sb = (real32) ((*source >> 0) & 0xFF);

			real32 dr = (real32)((*dest >> 16) & 0xFF);
			real32 dg = (real32)((*dest >> 8) & 0xFF);
			real32 db = (real32)((*dest >> 0) & 0xFF);

			real32 r = (1.0f - a) * dr + a * sr;
			real32 g = (1.0f - a) * dg + a * sg;
			real32 b = (1.0f - a) * db + a * sb;
			
			*dest = RoundReal32ToUInt32(r) << 16 | RoundReal32ToUInt32(g) << 8 | RoundReal32ToUInt32(b)<<0;

			++dest;
			++source;
		}
		destRow += buffer->Pitch;
		sourceRow -= bitmap->Width;
	}
}


internal void
ChangeEntityResidence(game_state* gameState, uint32 entityIndex, entity_residence residence)
{
	if (residence == EntityResidence_High)
	{
		if (gameState->EntityResidence[entityIndex]!= EntityResidence_High)
		{
			high_entity *highEntity = &gameState->HighEntities[entityIndex];
			dormant_entity *dormantEntity = &gameState->DormantEntities[entityIndex];

			tile_map_difference diff = Subtract(gameState->World->TileMap, &dormantEntity->Position, &gameState->CameraP);
			highEntity->Position = diff.dXY;
			highEntity->Velocity = v2{ 0, 0 };
			highEntity->AbsTileZ = dormantEntity->Position.AbsTileZ;
			highEntity->Facing = 0;
		}
	}

	gameState->EntityResidence[entityIndex] = residence;
}

internal entity
GetEntity(game_state* gameState,entity_residence residence, uint32 index)
{
	entity entity = {};


	if ((index > 0) && (index < gameState->EntityCount))
	{
		if (gameState->EntityResidence[index] < residence) {
			ChangeEntityResidence(gameState, index, residence);
		}
		entity.Residence = residence;
		entity.Dormant = &gameState->DormantEntities[index];
		entity.Low = &gameState->LowEntities[index];
		entity.High = &gameState->HighEntities[index];
	}

	return(entity);
}

internal void
InitializePlayer(game_state *gameState, uint32 entityIndex)
{
	entity entity = GetEntity(gameState, EntityResidence_Dormant, entityIndex);
	entity.Dormant->Position.AbsTileX = 3;
	entity.Dormant->Position.AbsTileY = 3;
	entity.Dormant->Position.Offset = { 0.0f, 0.0f };
	entity.Dormant->Height = 0.5f;
	entity.Dormant->Width = 1.0f;
	entity.Dormant->Collides = true;

	ChangeEntityResidence(gameState, entityIndex, EntityResidence_High);

	if (GetEntity(gameState, EntityResidence_Dormant, gameState->CameraFollowingEntityIndex).Residence == EntityResidence_Nonexistant)
	{
		gameState->CameraFollowingEntityIndex = entityIndex;
	}
}

internal uint32
AddEntity(game_state* gameState)
{
	uint32 entityIndex= gameState->EntityCount++;
	Assert(gameState->EntityCount < ArrayCount(gameState->DormantEntities));
	Assert(gameState->EntityCount < ArrayCount(gameState->LowEntities));
	Assert(gameState->EntityCount < ArrayCount(gameState->HighEntities));
	gameState->EntityResidence[entityIndex] = EntityResidence_Dormant;
	gameState->DormantEntities[entityIndex] = {};
	gameState->LowEntities[entityIndex] = {};
	gameState->HighEntities[entityIndex] = {};

	return(entityIndex);
}


internal bool32 
TestWall(real32 wallX, real32 relX, real32 relY, real32 playerDeltaX, real32 playerDeltaY, real32 *tMin, real32 minY, real32 maxY)
{
	bool32 hit = false;
	real32 tEpsilon = 0.01f;
	if (playerDeltaX != 0.0f)
	{
		real32 tResult = (wallX - relX) / playerDeltaX;
		real32 y = relY + tResult * playerDeltaY;
		if ((tResult >= 0.0f) && (*tMin > tResult))
		{
			if ((y >= minY) && (y <= maxY))
			{
				*tMin = Maximum(0.0f, tResult - tEpsilon);
				hit = true;
			}
		}
	}
	return (hit);
}

inline void
MovePlayer(game_state* gameState, entity playerEntity, real32 dt, v2 ddPlayer)
{
	tile_map* tileMap = gameState->World->TileMap;
	real32 ddLength = LengthSq(ddPlayer);
	if (ddLength > 1.0f)
	{
		ddPlayer *= (1.0f / SquareRoot(ddLength));
	}

	real32 playerSpeed = 70.0f;
	ddPlayer *= playerSpeed;
	ddPlayer += -10.0f * playerEntity.High->Velocity;

	v2 oldPlayerP = playerEntity.High->Position;
	v2 playerDelta = 0.5f * ddPlayer * Square(dt) + playerEntity.High->Velocity * dt;
	playerEntity.High->Velocity = ddPlayer * dt + playerEntity.High->Velocity;
	v2 newPlayerP =  oldPlayerP + playerDelta;
	real32 tRemaining = 1.0f;
	for (uint32 iteration = 0; (iteration < 4) && (tRemaining > 0.0f); ++iteration)
	{
		real32 tMin = 1.0f;
		v2 wallNormal = {};
		uint32 hitEntityIndex = 0;
		for (uint32 entityIndex = 1; entityIndex < gameState->EntityCount; ++entityIndex)
		{
			entity testEntity = GetEntity(gameState, EntityResidence_High, entityIndex);
			if (testEntity.High != playerEntity.High)
			{
				if (testEntity.Dormant->Collides)
				{
					real32 diametrW = testEntity.Dormant->Width + playerEntity.Dormant->Width;
					real32 diametrH = testEntity.Dormant->Height + playerEntity.Dormant->Height;
					v2 minCorner = -0.5f * v2{ diametrW, diametrH };
					v2 maxCorner = 0.5f * v2{ diametrW, diametrH };

					v2 rel = playerEntity.High->Position - testEntity.High->Position;

					if (TestWall(minCorner.X, rel.X, rel.Y, playerDelta.X, playerDelta.Y, &tMin, minCorner.Y, maxCorner.Y))
					{
						wallNormal = { -1, 0 };
						hitEntityIndex = entityIndex;
					}
					if (TestWall(maxCorner.X, rel.X, rel.Y, playerDelta.X, playerDelta.Y, &tMin, minCorner.Y, maxCorner.Y))
					{
						wallNormal = { 1, 0 };
						hitEntityIndex = entityIndex;
					}

					if (TestWall(minCorner.Y, rel.Y, rel.X, playerDelta.Y, playerDelta.X, &tMin, minCorner.X, maxCorner.X))
					{
						wallNormal = { 0, -1 };
						hitEntityIndex = entityIndex;
					}
					if (TestWall(maxCorner.Y, rel.Y, rel.X, playerDelta.Y, playerDelta.X, &tMin, minCorner.X, maxCorner.X))
					{
						wallNormal = { 0, 1 };
						hitEntityIndex = entityIndex;
					}
				}
			}
		}
		playerEntity.High->Position += tMin * playerDelta;
		if (hitEntityIndex)
		{
			playerEntity.High->Velocity = playerEntity.High->Velocity - 1 * Dot(playerEntity.High->Velocity, wallNormal) * wallNormal;
			playerDelta = playerDelta - 1 * Dot(playerDelta, wallNormal) * wallNormal;
			tRemaining -= tMin * tRemaining;


			entity hitEntity = GetEntity(gameState, EntityResidence_Dormant, hitEntityIndex);
			playerEntity.High->AbsTileZ += hitEntity.Dormant->dAbsTileZ;
		}
		else
		{
			break;
		}
	}

	if ((playerEntity.High->Position.X == 0.0f) && (playerEntity.High->Position.Y == 0.0f))
	{

	}
	else if (AbsoluteValue(playerEntity.High->Velocity.X) > AbsoluteValue(playerEntity.High->Velocity.Y))
	{
		if (playerEntity.High->Velocity.X > 0)
		{

			playerEntity.High->Facing = 1;
		}
		else
		{
			playerEntity.High->Facing = 3;
		}
	}
	else 
	{
		if (playerEntity.High->Velocity.Y > 0)
		{

			playerEntity.High->Facing = 2;
		}
		else
		{
			playerEntity.High->Facing = 0;
		}
	}

	//playerEntity.Dormant->Position = MapIntoTileSpace(gameState->World->TileMap, gameState->CameraP, playerEntity.High->Position);
}

extern "C" GAME_UPDATE_AND_RENDER(GameUpdateAndRender)
{

	Assert(sizeof(game_state) <= memory->PermanentStorageSize);

	game_state* gameState = (game_state*)memory->PermanentStorage;
	if (!memory->IsInititalized) {
		AddEntity(gameState);

		gameState->Backdrop = DEBUGLoadBMP(thread, memory->DEBUGPlatformReadEntireFile, "test/backdrop.bmp");
		gameState->HeroBitmaps[0].Image = DEBUGLoadBMP(thread, memory->DEBUGPlatformReadEntireFile, "test/front.bmp");
		gameState->HeroBitmaps[0].Align = v2{ 50.0f, 123 };
		gameState->HeroBitmaps[1].Image = DEBUGLoadBMP(thread, memory->DEBUGPlatformReadEntireFile, "test/right.bmp");
		gameState->HeroBitmaps[1].Align = v2{ 50.0f, 130 };
		gameState->HeroBitmaps[2].Image = DEBUGLoadBMP(thread, memory->DEBUGPlatformReadEntireFile, "test/back.bmp");
		gameState->HeroBitmaps[2].Align = v2{ 50.0f, 130 };
		gameState->HeroBitmaps[3].Image = DEBUGLoadBMP(thread, memory->DEBUGPlatformReadEntireFile, "test/left.bmp");
		gameState->HeroBitmaps[3].Align = v2{ 50.0f, 130 };


		gameState->CameraP.AbsTileX = 17 / 2;
		gameState->CameraP.AbsTileY = 9 / 2;
		gameState->CameraP.Offset = {};

		InitializeArena(&gameState->WorldArena, memory->PermanentStorageSize - sizeof(game_state), (uint8*)memory->PermanentStorage + sizeof(game_state));

		gameState->World = PushStruct(&gameState->WorldArena, world);
		world* world = gameState->World;
		world->TileMap = PushStruct(&gameState->WorldArena, tile_map);

		tile_map *tileMap = world->TileMap;
		tileMap->ChunkShift = 4;
		tileMap->ChunkMask = (1 << tileMap->ChunkShift) - 1;
		tileMap->ChunkDim = (1 << tileMap->ChunkShift);
		tileMap->TileChunkCountX = 128;
		tileMap->TileChunkCountY = 128;
		tileMap->TileChunkCountZ = 2;

		tileMap->TileChunks = PushArray(&gameState->WorldArena, tileMap->TileChunkCountX * tileMap->TileChunkCountY * tileMap->TileChunkCountZ, tile_chunk);
		tileMap->TileSideInMeters = 1.4f;

		uint32 tilesPerWidth = 17;
		uint32 tilesPerHeight = 9;
#if 0
		uint32 screenX = INT32_MAX / 2;
		uint32 screenY = INT32_MAX / 2;
#else
		uint32 screenX = 0;
		uint32 screenY = 0;
#endif // 0

		bool32 doorLeft = false;
		bool32 doorRight = false;
		bool32 doorTop = false;
		bool32 doorBottom = false;
		bool32 doorUp = false;
		bool32 doorDown = false;
		uint32 absTileZ = 0;

		uint32 randomNumberIndex = 0;
		for (uint32 screenIndex = 0; screenIndex < 100; ++screenIndex)
		{

			Assert(randomNumberIndex < ArrayCount(RandomNumberTable));
			uint32 randomChoice;
			if (doorUp || doorDown)
			{
				randomChoice = RandomNumberTable[randomNumberIndex++] % 2;
			}
			else
			{
				randomChoice = RandomNumberTable[randomNumberIndex++] % 3;
			}
			
			bool32 createdZDoor = false;
			if (randomChoice == 2)
			{
				createdZDoor = true;
				if (absTileZ == 0)
				{
					doorUp = true;
				}
				else
				{
					doorDown = true;
				}
			}
			else if (randomChoice == 1)
			{
				doorRight = true;
			}
			else
			{ 
				doorTop = true;
			}

			for (uint32 tileY = 0; tileY < tilesPerHeight; ++tileY)
			{
				for (uint32 tileX = 0; tileX < tilesPerWidth; ++tileX)
				{
					uint32 absTileX = screenX * tilesPerWidth + tileX;
					uint32 absTileY = screenY * tilesPerHeight + tileY;

					uint32 tileValue = 1;
					if ((tileX == 0) && (!doorLeft || (tileY != (tilesPerHeight / 2))))
					{
						tileValue = 2;
					}
					if ((tileX == (tilesPerWidth - 1)) && (!doorRight|| (tileY != (tilesPerHeight / 2))))
					{
						tileValue = 2;
					}

					if ((tileY == 0) && (!doorBottom || (tileX != (tilesPerWidth/ 2))))
					{
						tileValue = 2;
					}
					if ((tileY == (tilesPerHeight - 1)) && (!doorTop || (tileX != (tilesPerWidth / 2))))
					{
						tileValue = 2;
					}

					if ((tileX == 10) && (tileY == 6))
					{
						if (doorUp)
						{
							tileValue = 3;
						}
						if (doorDown)
						{
							tileValue = 4;
						}
					}

					SetTileValue(&gameState->WorldArena, world->TileMap, absTileX, absTileY, absTileZ, tileValue);
				}
			}

			doorLeft = doorRight;
			doorBottom = doorTop;

			if (createdZDoor)
			{
				doorDown = !doorDown;
				doorUp = !doorUp;
			}
			
			else
			{
				doorUp = false;
				doorDown = false;
			}

			
			doorRight = false;
			doorTop = false;
			if (randomChoice == 2)
			{
				if (absTileZ == 0) 
				{
					absTileZ = 1;
				}
				else
				{
					absTileZ = 0;
				}
			}
			else if (randomChoice == 1)
			{
				screenX += 1;
			}
			else
			{
				screenY += 1;
			}
		}

		memory->IsInititalized = true;
	}

	world* world = gameState->World;
	tile_map* tileMap = world->TileMap;

	int32 tileSideInPixels = 80;
	real32 metersToPixels = (real32)tileSideInPixels / (real32)tileMap->TileSideInMeters;



	real32 lowerLeftX = -(real32)tileSideInPixels / 2;
	real32 lowerLeftY = (real32)buffer->Height;

	for (int controllerIndex = 0; controllerIndex < ArrayCount(input->Controllers); ++controllerIndex)
	{
		game_controller_input* controller = GetController(input, controllerIndex);
		entity controllingEntity = GetEntity(gameState, EntityResidence_High, gameState->PlayerIndexForController[controllerIndex]);
		if (controllingEntity.Residence != EntityResidence_Nonexistant)
		{
			v2 ddPlayer = {};
			if (controller->IsAnalog)
			{
				ddPlayer = v2{ controller->StickAverageX, controller->StickAverageY };
			}
			else
			{

				if (controller->MoveUp.EndedDown)
				{
					ddPlayer.Y = 1.0f;
				}
				if (controller->MoveDown.EndedDown)
				{
					ddPlayer.Y = -1.0f;
				}
				if (controller->MoveLeft.EndedDown)
				{
					ddPlayer.X = -1.0f;
				}
				if (controller->MoveRight.EndedDown)
				{
					ddPlayer.X = 1.0f;
				}
			}

			if (controller->ActionUp.EndedDown)
			{
				controllingEntity.High->dZ = 3.0f;
			}

			MovePlayer(gameState, controllingEntity, input->dtForFrame, ddPlayer);
			
		}
		else
		{
			if (controller->Start.EndedDown)
			{
				uint32 entityIndex = AddEntity(gameState);
				InitializePlayer(gameState, entityIndex);
				gameState->PlayerIndexForController[controllerIndex] = entityIndex;
			}
		}
	}

	v2 entityOffsetForFrame = {};
	entity cameraFollowingEntity = GetEntity(gameState, EntityResidence_High, gameState->CameraFollowingEntityIndex);
	if (cameraFollowingEntity.Residence != EntityResidence_Nonexistant)
	{
		tile_map_position oldCameraP = gameState->CameraP;

		gameState->CameraP.AbsTileZ = cameraFollowingEntity.Dormant->Position.AbsTileZ;

		if (cameraFollowingEntity.High->Position.X > 9.0f * tileMap->TileSideInMeters)
		{
			gameState->CameraP.AbsTileX += 17;
		}
		if (cameraFollowingEntity.High->Position.X < -9.0f * tileMap->TileSideInMeters)
		{
			gameState->CameraP.AbsTileX -= 17;
		}
		if (cameraFollowingEntity.High->Position.Y > 5.0f * tileMap->TileSideInMeters)
		{
			gameState->CameraP.AbsTileY += 9;
		}
		if (cameraFollowingEntity.High->Position.Y < -5.0f * tileMap->TileSideInMeters)
		{
			gameState->CameraP.AbsTileY -= 9;
		}
		tile_map_difference dCameraP = Subtract(tileMap, &gameState->CameraP, &oldCameraP);
		entityOffsetForFrame = -dCameraP.dXY;
	}


	//DrawRectangle(buffer, 0.0f, 0.0f, (real32)buffer->Width, (real32)buffer->Height, 1.0f, 0.0f, 0.1f);
	DrawBitmap(buffer, &gameState->Backdrop, 0, 0);

	real32 screenCenterX = 0.5f * (real32)buffer->Width;
	real32 screenCenterY = 0.5f * (real32)buffer->Height;

	for (int32 relRow = -10; relRow < 10; ++relRow)
	{
		for (int32 relColumn = -20; relColumn < 20; ++relColumn)
		{
			uint32 column = gameState->CameraP.AbsTileX + relColumn;
			uint32 row = gameState->CameraP.AbsTileY + relRow;

			uint32 tileId = GetTileValue(tileMap, column, row, gameState->CameraP.AbsTileZ);

			if (tileId > 1)
			{
				real32 gray = 0.5f;
				if (tileId == 2)
				{
					gray = 1.0f;
				}
				if ((column == gameState->CameraP.AbsTileX) && (row == gameState->CameraP.AbsTileY))
				{
					gray = 0.0f;
				}

				if (tileId > 2)
				{
					gray = 0.25f;
				}

				v2 tileSide = { 0.5f * tileSideInPixels , 0.5f * tileSideInPixels};
				v2 cen = { screenCenterX - metersToPixels * gameState->CameraP.Offset.X + ((real32)relColumn) * tileSideInPixels,
						   screenCenterY + metersToPixels * gameState->CameraP.Offset.Y - ((real32)relRow) * tileSideInPixels };
				
				v2 min = cen - tileSide;
				v2 max = cen + tileSide;

				DrawRectangle(buffer, min, max, gray, gray, gray);
			}
		}
	}

	high_entity* entity = gameState->HighEntities;
	for (uint32 entityIndex = 0; entityIndex < gameState->EntityCount; ++entityIndex, ++entity)
	{
		if (gameState->EntityResidence[entityIndex] == EntityResidence_High)
		{
			high_entity* highEntity = &gameState->HighEntities[entityIndex];
			low_entity* lowEntity = &gameState->LowEntities[entityIndex];
			dormant_entity* dormantEntity = &gameState->DormantEntities[entityIndex];

			highEntity->Position += entityOffsetForFrame;

			real32 dt = input->dtForFrame;
			real32 ddZ = -9.81f;
			real32 deltaZ = 0.5f * ddZ * Square(dt) + highEntity->dZ * dt;
			highEntity->Z += deltaZ;
			highEntity->dZ = ddZ * dt + highEntity->dZ;
			if (highEntity->Z < 0) {
				highEntity->Z = 0;
			}

			real32 playerR = 1.0f;
			real32 playerG = 1.0f;
			real32 playerB = 0.0f;

			real32 playerGroundPointX = screenCenterX + metersToPixels * highEntity->Position.X;
			real32 playerGroundPointY = screenCenterY - metersToPixels * highEntity->Position.Y;

			real32 z =  -metersToPixels * highEntity->Z;

			v2 playerLeftTop = { playerGroundPointX - 0.5f * metersToPixels * dormantEntity->Width,
									playerGroundPointY - 0.5f * metersToPixels * dormantEntity->Height };
			v2 entityWidthHeight = { dormantEntity->Width , dormantEntity->Height };
			DrawRectangle(buffer, playerLeftTop, playerLeftTop + metersToPixels * entityWidthHeight, playerR, playerG, playerB);
			hero_bitmaps* heroBitmap = &gameState->HeroBitmaps[entity->Facing];
			DrawBitmap(buffer, &heroBitmap->Image, playerGroundPointX, playerGroundPointY + z, (int32)heroBitmap->Align.X, (int32)heroBitmap->Align.Y);
		}
	}
}


extern "C" GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
	GameOutputSound(soundBuffer);
}