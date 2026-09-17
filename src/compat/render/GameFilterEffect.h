#pragma once

#include "platform/Platform.h"

enum eNEW_RENDER_TARGET_TYPE
{
    ORG_TARGET = 1,
    NEW_TARGET_PRIMARY = 2,
    NEW_TARGET_BACK = 3,
    NEW_TARGET_RATE_BACK = 4,
};

enum eFILTER_EFFECT_TYPE
{
    FILTER_EFFECT_NULL = 0,
    FILTER_EFFECT_SET_MOTION_BLUR = 1,
    FILTER_EFFECT_SET_BRIGHT_CONTRAST = 2,
    FILTER_EFFECT_DEL_MOTION_BLUR = 3,
    FILTER_EFFECT_DEL_BRIGHT_CONTRAST = 4,
};

extern int g_IsCreateFilterEffect;

int CreateNewRenderTarget();
void ReleaseNewRenderTarget();
int IsCreateNewRenderTarget();
int GetRenderTarget();
int ChangeRenderTarget(eNEW_RENDER_TARGET_TYPE type);
int GetFilterEffect();
void SetFilterEffect(eFILTER_EFFECT_TYPE type, DWORD alpha);
void SetNewTargetTextureState();
void DefaultsNewTargetTextureState();
void RenderFilterEffect();
