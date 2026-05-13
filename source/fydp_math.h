#pragma once

struct v2
{
	union 
	{
		struct
		{

			real32 X, Y;
		};
		real32 E[2];
	};
};

inline v2
V2(real32 x, real32 y)
{
	v2 result;

	result.X = x;
	result.Y = y;

	return (result);
}

inline v2
operator*(real32 a, v2 b)
{
	v2 result;

	result.X = a * b.X;
	result.Y = a * b.Y;

	return (result);
}

inline v2
operator*(v2 b, real32 a)
{
	v2 result;

	result.X = a * b.X;
	result.Y = a * b.Y;

	return (result);
}

inline v2 &
operator*=(v2 & b, real32 a)
{
	b = a * b;

	return(b);
}

inline v2 
operator-(v2 a)
{
	v2 result;

	result.X = -a.X;
	result.Y = -a.Y;

	return (result);
}

inline v2 
operator+(v2 a, v2 b)
{
	v2 result;
	
	result.X = a.X + b.X;
	result.Y = a.Y + b.Y;

	return (result);
}

inline v2 & 
operator+=(v2 & b, v2 a)
{
	b = a + b;

	return(b);
}

inline v2 
operator-(v2 a, v2 b)
{
	v2 result;

	result.X = a.X - b.X;
	result.Y = a.Y - b.Y;

	return (result);
}

inline real32
Square(real32 a)
{
	real32 result = a * a;

	return (result);
}

inline real32
Dot(v2 a, v2 b)
{
	real32 result = a.X * b.X + a.Y * b.Y;

	return(result);
}

inline real32
LengthSq(v2 a)
{
	real32 result = Dot(a, a);
	return(result);
}