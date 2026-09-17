#pragma once

// Transitional application-owned state borrowed by world/HUD composition.
// Definitions and initialization remain in WinMain.cpp; no copied game state.
// Existing shared declarations in playmain.h retain their original ownership.
#include <windows.h>

extern int BrCtrl;
extern int AutoCameraFlag;
extern int anx, dist, ViewAnx;
extern int RestoreFlag;
extern int NumPoly;
extern int Disp_tx, Disp_ty;
extern int DispRender, DispMainLoop;
extern int HoMsgBoxMode;
extern int DispInterface;
extern int LastAttackDamage;
extern DWORD dwM_BlurTime;

int RestoreAll();
int SetRendSight();
int TraceCameraMain();
