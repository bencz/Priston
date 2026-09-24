#pragma once

#include <windows.h>

namespace Priston::World { class Stage; }
class smCHAR;
class scITEM;

struct smDATALOADER	{
	Priston::World::Stage	*lpStage;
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
