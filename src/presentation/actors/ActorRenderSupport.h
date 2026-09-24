#pragma once

struct smCHARTOOL;
class smCHAR;
struct POINT3D;

// Presentation helpers shared by actor, item and HUD producers.
extern int smCHAR_CameraAngX;
extern int smCHAR_CameraAngY;
extern int smCHAR_CameraAngZ;
extern int bb_r, bb_g, bb_b, bb_a;
int SetRenderBlinkColor(smCHARTOOL* smCharTool);
int RestoreRenderBlinkColor();
void DrawTalkZoom(smCHAR* lpChar, float fx, float fy);
int GetProjPosi(int& x3d, int& y3d, int& z3d, POINT3D* CameraPosi, POINT3D* CameraAngle);
