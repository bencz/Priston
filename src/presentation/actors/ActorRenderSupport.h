#pragma once

struct smCHARTOOL;
class smCHAR;
struct POINT3D;
namespace smLib3d { struct Matrix; }

// Presentation helpers shared by actor, item and HUD producers.
extern int smCHAR_CameraAngX;
extern int smCHAR_CameraAngY;
extern int smCHAR_CameraAngZ;
extern int bb_r, bb_g, bb_b, bb_a;
int SetRenderBlinkColor(smCHARTOOL* smCharTool);
int RestoreRenderBlinkColor();
void DrawTalkZoom(smCHAR* lpChar, float fx, float fy);
int GetProjPosi(int& x3d, int& y3d, int& z3d, POINT3D* CameraPosi, POINT3D* CameraAngle);
// The Shaman's phantom hovers behind the back, in town and in combat (ePT and ChinaPT clients):
// its back bone times this offset, a source RotateY by angle 2250 then a move of 10 along source
// Z, drawn 1000 fixed units higher.
smLib3d::Matrix ShamanPhantomOffset();
// Animation ticks (4800 a second) an actor's shown pose may lag its frame by (smCHAR::EvaluateModels), from its squared
// distance to the camera in world units: 30 samples a second beyond 512 units or off screen, 15 beyond 1024 units or
// off screen beyond 512 (its shadow may still show).
int ActorAnimationInterval(int distance, bool onScreen);
// Evaluates the poses of the actors a frame may show (the player and the others with a model on display) across the
// job workers, with the inputs their Draw takes after smCHAR_SetCameraPosi; Draw then finds them shown.
void EvaluateShownActors();
