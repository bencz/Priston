#pragma once

#include <cstdint>

// Game fixed-point and matrix contracts. Asset matrices use smLib3d::Matrix.
#define	fONE		256
#define FLOATNS		8
#define FLOATDS		8


#define wfONE		32768
#define wFLOATS		15
#define wSHIFT_FLOAT	(wFLOATS-FLOATNS)


struct smMATRIX
{
	std::int32_t _11, _12, _13, _14;
	std::int32_t _21, _22, _23, _24;
	std::int32_t _31, _32, _33, _34;
	std::int32_t _41, _42, _43, _44;
};


struct smEMATRIX
{
	std::int32_t _11, _12, _13, _14;
	std::int32_t _21, _22, _23, _24;
	std::int32_t _31, _32, _33, _34;
	std::int32_t _41, _42, _43, _44;
};



struct smDMATRIX
{
	double _11, _12, _13, _14;
	double _21, _22, _23, _24;
	double _31, _32, _33, _34;
	double _41, _42, _43, _44;
};


struct smFMATRIX
{
	float _11, _12, _13, _14;
	float _21, _22, _23, _24;
	float _31, _32, _33, _34;
	float _41, _42, _43, _44;
};

struct POINT3D
{
	std::int32_t x, y, z;
};

struct smLINE3D
{
	POINT3D sp;
	POINT3D ep;
};

struct eCAMERA_TRACE
{
	int x, y, z;
	int tx, ty, tz;

	smEMATRIX	eRotMatrix;
	int AngX, AngY;
};

// Shared world-cell units and the existing no-height sentinel.
#define CLIP_OUT			-32767
#define SizeMAPCELL			64
#define ShiftMAPCELL_MULT	6
#define ShiftMAPCELL_DIV	6
