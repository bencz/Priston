#pragma once

namespace Priston::Presentation
{
// Visual effects, their sounds and the login scenery draw from this stream
// instead of rand(): how many of them run depends on the frame rate and on
// what is visible, so sharing rand() made the gameplay sequence depend on
// them. Values span rand()'s range, [0, RAND_MAX]; one stream per thread.
int EffectRandom();
// GetRandomPos and GetRandomFloatPos (fileread.cpp) on the effect stream.
int EffectRandomPos(int minimum, int maximum);
float EffectRandomFloatPos(float minimum, float maximum);
}

using Priston::Presentation::EffectRandom;
using Priston::Presentation::EffectRandomFloatPos;
using Priston::Presentation::EffectRandomPos;
