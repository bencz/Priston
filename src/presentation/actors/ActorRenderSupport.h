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
