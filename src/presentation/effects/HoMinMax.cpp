//#include "smLib3d\\smd3d.h"
#include "app/HoLinkHeader.h"
#include "presentation/effects/EffectRandom.h"
#include "presentation/effects/HoMinMax.h"

float RandomNumber(float fMin, float fMax)
{
  if (fMin == fMax) return(fMin);
  float fRandom = (float)EffectRandom() / (float)RAND_MAX;
  return((fRandom * (float)fabs(fMax-fMin))+fMin);
}


int RandomNumber(int iMin, int iMax)
{
  if (iMin == iMax) return(iMin);
  return((EffectRandom() % (abs(iMax-iMin)+1))+iMin);
}



Priston::Render::Float3 RandomNumber(Priston::Render::Float3 vMin, Priston::Render::Float3 vMax)
{
  float x = RandomNumber(vMin.x, vMax.x);
  float y = RandomNumber(vMin.y, vMax.y);
  float z = RandomNumber(vMin.z, vMax.z);

  Priston::Render::Float3 temp;
  temp.x = x;
  temp.y = y;
  temp.z = z;

  return(temp);
}

Priston::Render::Color4 RandomNumber(Priston::Render::Color4 Min, Priston::Render::Color4 Max)
{
  float r = RandomNumber(Min.r, Max.r);
  float g = RandomNumber(Min.g, Max.g);
  float b = RandomNumber(Min.b, Max.b);
  float a = RandomNumber(Min.a, Max.a);

  Priston::Render::Color4 temp;
  temp.r = r;
  temp.g = g;
  temp.b = b;
  temp.a = a;
  return(temp);
}
