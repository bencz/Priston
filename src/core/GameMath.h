

#pragma once

#include "platform/Platform.h"
#include "core/GameUnits.h"

#include <climits>

void smRotateZMatrix(smMATRIX &m, int rads);
void smRotateYMatrix(smMATRIX &m, int rads);
void smRotateXMatrix(smMATRIX &m, int rads);
void smMatrixMult(smMATRIX &m, smMATRIX &a, smMATRIX &b);
void smMatrixMult2(smMATRIX &m, smMATRIX &a, smMATRIX &b);
void smIdentityMatrix(smMATRIX &m);
void smZeroMatrix(smMATRIX &m);
void smTranslateMatrix(smMATRIX &m, int x, int y, int z);

int smMatrixInvert(smMATRIX &a, smMATRIX &q);


void smMatrixShift(smMATRIX &m, int shift);


void smMatrixFromQuaternion(smMATRIX& mat, float x, float y, float z, float w);
void smQuaternionMult(int& Qx, int& Qy, int& Qz, int & Qw,
					  int Ax, int Ay, int Az, int Aw,
					  int Bx, int By, int Bz, int Bw);
void smQuaternionFromAxis(float &x, float &y, float &z, float &w);
void smDQuaternionFromAxis(double &x, double &y, double &z, double &w);



void smMatrixFromDMatrix(smMATRIX &m, smDMATRIX &d);
void smDZeroMatrix(smDMATRIX &m);
void smDIdentityMatrix(smDMATRIX &m);

void smDRotateXMatrix(smDMATRIX &m, int rads);

void smDRotateYMatrix(smDMATRIX &m, int rads);

void smDRotateZMatrix(smDMATRIX &m, int rads);

void smDTranslateMatrix(smDMATRIX &m, float x, float y, float z);
void smDMatrixMult(smDMATRIX &m, smDMATRIX &a, smDMATRIX &b);
void smDMatrixFromQuaternion(smDMATRIX& mat, double x, double y, double z, double w);

void smDQuaternionFromMatrix(FLOAT& x, FLOAT& y, FLOAT& z, FLOAT& w, smDMATRIX& mat);

extern	VOID D3DMath_QuaternionSlerp(FLOAT& Qx, FLOAT& Qy, FLOAT& Qz, FLOAT& Qw,
									 FLOAT Ax, FLOAT Ay, FLOAT Az, FLOAT Aw,
									 FLOAT Bx, FLOAT By, FLOAT Bz, FLOAT Bw,
									 FLOAT fAlpha);




void smERotateZMatrix(smEMATRIX &m, int rads);
void smERotateYMatrix(smEMATRIX &m, int rads);
void smERotateXMatrix(smEMATRIX &m, int rads);
void smEMatrixMult(smEMATRIX &m, smEMATRIX &a, smEMATRIX &b);
void smEMatrixMult2(smEMATRIX &m, smEMATRIX &a, smEMATRIX &b);
void smEIdentityMatrix(smEMATRIX &m);
void smEZeroMatrix(smEMATRIX &m);
void smETranslateMatrix(smEMATRIX &m, int x, int y, int z);
void smEMatrixShift(smEMATRIX &m, int shift);




void smFZeroMatrix(smFMATRIX &m);
void smFIdentityMatrix(smFMATRIX &m);


HRESULT smFMatrixInvert(smFMATRIX& q, smFMATRIX& a);


void smFRotateXMatrix(smFMATRIX &m, int rads);

void smFRotateYMatrix(smFMATRIX &m, int rads);

void smFRotateZMatrix(smFMATRIX &m, int rads);

void smFTranslateMatrix(smFMATRIX &m, float x, float y, float z);
void smFMatrixMult(smFMATRIX &m, smFMATRIX &a, smFMATRIX &b);
void smFMatrixFromQuaternion(smFMATRIX& mat, float x, float y, float z, float w);

void smFQuaternionFromMatrix(FLOAT& x, FLOAT& y, FLOAT& z, FLOAT& w, smFMATRIX& mat);


void smFMatrixFromMatrix(smFMATRIX &m, smMATRIX &d);
void smMatrixFromFMatrix(smMATRIX &m, smFMATRIX &d);



void smFMatrixFromDMatrix(smFMATRIX &m, smDMATRIX &d);





const FLOAT g_PI = 3.14159265358979323846f;

int smEMatrixInvert(smEMATRIX &q, smEMATRIX &a);

extern int	GeoResult_X;
extern int	GeoResult_Y;
extern int	GeoResult_Z;





bool PointInTri(float a1, float a2, float a3, float b1, float b2, float b3, float mouseX, float mouseY);


// A value stored into a 16-bit field saturates instead of wrapping.
inline short SaturateShort(long long value)
{
	return static_cast<short>(value < -32768 ? -32768 : value > 32767 ? 32767 : value);
}
// Life, mana and stamina are ints in smCHAR_INFO: arithmetic happens in 64 bits and the result is stored saturated,
// never wrapped.
inline int SaturateInt(long long value)
{
	return static_cast<int>(value < INT_MIN ? INT_MIN : value > INT_MAX ? INT_MAX : value);
}
inline void AddSaturated(int &target, long long amount)
{
	target = SaturateInt(static_cast<long long>(target) + amount);
}
inline int AddPercentSaturated(int value, int percent)
{
	return SaturateInt(value + static_cast<long long>(value) * percent / 100);
}
// life*scale/most in 64 bits: a boss's life times the scale passes the int range.
inline int LifeShare(int life, int most, int scale)
{
	return static_cast<int>(static_cast<long long>(life) * scale / most);
}

// (x, y, z) rotated by Z, then X, then Y; GetMoveLocation stores it in GeoResult_*.
POINT3D RotateLocation(int x, int y, int z, int AngX, int AngY, int AngZ);
void GetMoveLocation(int x, int y, int z, int AngX, int AngY, int AngZ);

void GetTraceAngle(POINT3D *posi, POINT3D *angle, int tx, int ty, int tz);
int CheckLocateBox(int sx, int sz, int tx, int tz, int size);
int GetSubAngle(int a1, int a2);
void GetRadian3D(int x1, int y, int y1, int x2, int y_, int y2);
int GetRadian2D(int x1, int y1, int x2, int y2);
int GetDistance(int x1, int y, int y1, int x2, int y_, int y2);


int MakeTraceMatrix(eCAMERA_TRACE *lpeTrace, int sx, int sy, int sz, int tx, int ty, int tz);

// Truncate world units to signed Q8; reject non-finite/out-of-range input.
namespace Priston { std::int32_t WorldToFixed(double value); }
int SetNormal(POINT3D *p1, POINT3D *p2, POINT3D *p3, POINT3D *normal);

int TestTraceMatrix();

// Wrap a game angle to the 4096-step turn.
int GetRadian(int Rad);
