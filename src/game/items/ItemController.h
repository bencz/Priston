#pragma once

#include "ItemTypes.h"

class cITEM
{	
public:
	char *DropItemPath;
	char *CharSetItemPath;

	int MatItemInfoBox;

	int MatItemInfoBox_TopLeft;
	int MatItemInfoBox_TopRight;
	int MatItemInfoBox_TopCenter;

	int MatItemInfoBox_BottomLeft;
	int MatItemInfoBox_BottomRight;
	int MatItemInfoBox_BottomCenter;

	int MatItemInfoBox_Left;
	int MatItemInfoBox_Right;
	int MatItemInfoBox_Center;


	GameSurfaceHandle	AgingBar;
	GameSurfaceHandle	AgingGage;
	GameSurfaceHandle	AgingBar2;

public:
	// Existing display modes: 0 hidden, 1 above UI, 2 below UI.
	void SetTooltipDisplay(int mode) noexcept { tooltip_.displayMode = mode; }

	cITEM();
	~cITEM();

	void Init();
	void Load();
	void Release();
	void Close();
	void Draw();
	void Main();
	void LButtonDown(int x , int y);
	void LButtonUp(int x , int y);
	void RButtonDown(int x , int y);
	void RButtonUp(int x, int y);
	void KeyDown(); 

	int ShowItemInfo(sITEM *pItem , int Flag,int Index=0); //Find the information store items 1 2 inventory items

	int ShowItemInfo2(sITEM *pItem ,int Flag,int Index=0); //Find the information store items 1 2 inventory items (shared by two)

	int DrawItemText(); //Item information text

	POINT SetTextXY(int x , int y, int len); //To correct the position the text is placed

	int SearchSpecialItemJob(DWORD SpecialJob_CODE); //Only items specific character
	
	int GetInfoBoxSize(sITEM *pItem ,int Col); //Calculate the size of the box

	//And preventing operation of the item table
	int CheckItemTable();

	//Item Shelf Life
	int GetItemLimitTime(sITEM *pItem);

	//It retrieves the coordinates of the item
	void GetMousePos(int *MouseX , int *MouseY);

	//Gauze test
	void SetItemInfo(char *Buff);
private:
    // Per-controller scratch state shared by the tooltip builders and renderer.
    // Retained between calls; existing builders decide what to reset each frame.
    struct TooltipState
    {
        sITEMREQUIRE requirements;
        POINT boxPosition, boxSize, textPosition;
        char leftText[5000], rightText[5000];
        int displayMode;
        int weaponClass, agingGauge, agingBarLength;
        int lineCount, redLines[10], specialItemLine, specialNameCount;
        int infoLineCount, unique;
        DWORD kindFlag;
        sITEMINFO info;
        sITEMPRICE price;
        int requiredLines[10], mixLines[10], agingLines[10];
        int agingLevel4, questLine, shopPriceLine;
    };
    TooltipState tooltip_{};
};
