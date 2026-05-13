#pragma once

#include "math.h"
#include <stdlib.h>


inline int32
SignOf(int32 value)
{
	int32 result = (value >= 0) ? 1 : -1;
	return (result); 
}

inline real32
SquareRoot(real32 real)
{
	real32 result = sqrtf(real);
	return (result);
}

inline real32
AbsoluteValue(real32 real)
{
	real32 result = (real32)fabs(real);
	return(result);
}

inline uint32
RotateLeft(uint32 value, int32 amount)
{
#if COMPILER_MSVC
	uint32 result = _rotl(value, amount);
#else
	amount &= 31;
	uint32 result = ((value << amount) | (value >> (32 - amount));
#endif
	return(result);
}

inline uint32
RotateRight(uint32 value, int32 amount)
{
#if COMPILER_MSVC
	uint32 result = _rotr(value, amount);
#else
	amount &= 31;
	uint32 result = ((value >> amount) | (value << (32 - amount));
#endif
	return(result);
}

inline int32
RoundReal32ToInt32(real32 realValue)
{
	int32 result = (int32)roundf(realValue);
	return(result);
}

inline uint32
RoundReal32ToUInt32(real32 realValue)
{
	uint32 result = (uint32)roundf(realValue);
	return(result);
}

internal int32
FloorReal32ToInt32(real32 realValue)
{
	int32 result = (int32)floorf(realValue);
	return(result);
}

internal int32
CeilReal32ToInt32(real32 realValue)
{
	int32 result = (int32)ceilf(realValue);
	return(result);
}

internal int32
TrancateReal32ToUInt32(real32 realValue)
{
	uint32 result = (int32)(realValue);
	return(result);
}

inline real32
Sin(real32 angle)
{
	real32 result = sinf(angle);
	return(result);
}


inline real32
Cos(real32 angle)
{
	real32 result = cosf(angle);
	return(result);
}


inline real32
Atan2(real32 y, real32 x)
{
	real32 result = atan2f(y, x);
	return(result);
}

struct bit_scan_result
{
	bool32 Found;
	uint32 Index;
};

internal bit_scan_result
FindLeastSignificantSetBit(uint32 value)
{
	bit_scan_result result = {};
#if COMPILER_MSVC
	result.Found = _BitScanForward((unsigned long *)&result.Index, value);
#else

	for (uint32 test = 0; test < 32; ++test)
	{
		if (value & (1 << test))
		{
			result.Found = true;
			result.Index = test;
			break;
		}
	}
#endif
	return (result);
}