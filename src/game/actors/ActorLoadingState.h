#pragma once

#include <windows.h>

class smSTAGE3D;
class smCHAR;
class scITEM;

struct smDATALOADER	{
	smSTAGE3D	*lpStage;
	smCHAR		*lpChar;
	scITEM		*lpItem;


	char		szLoadName[64];
	char		szLoadName2[64];

	int			Result;
	int			Cancel;				//취소 요구
};

#define DATALOADER_MAX		64
#define DATALOADER_MASK		63

extern smDATALOADER smLoader[DATALOADER_MAX];
extern int smLoaderCnt;
extern int smLoaderEnd;
extern int ThreadLoaderStats;
int InitLoader();
int CreateLoaderThread();
DWORD WINAPI smLoaderThreadProc(void* pInfo);
