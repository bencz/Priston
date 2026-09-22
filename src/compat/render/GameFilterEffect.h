#pragma once

#include "platform/Platform.h"

enum eFILTER_EFFECT_TYPE
{
    FILTER_EFFECT_NULL = 0,
    FILTER_EFFECT_SET_MOTION_BLUR = 1,
    FILTER_EFFECT_SET_BRIGHT_CONTRAST = 2,
    FILTER_EFFECT_DEL_MOTION_BLUR = 3,
    FILTER_EFFECT_DEL_BRIGHT_CONTRAST = 4,
};

extern int g_PostEffectsEnabled;

// User configuration gate, not a claim about allocated GPU targets.
int PostEffectsEnabled();
void SetFilterEffect(eFILTER_EFFECT_TYPE type, DWORD alpha);
