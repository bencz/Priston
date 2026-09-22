#include "compat/render/GameFilterEffect.h"

#include "render/bridge/GameRenderDevice.h"

#include <algorithm>

namespace
{
constexpr DWORD kMotionBlurBit = 1u << 0;
constexpr DWORD kBrightContrastBit = 1u << 1;

DWORD effectMask = 0;
DWORD motionAlpha = 0;
DWORD brightContrastAlpha = 0;

void ApplyConfiguration()
{
    renderDevice.ConfigurePostEffects(
        (effectMask & kMotionBlurBit) != 0,
        motionAlpha,
        (effectMask & kBrightContrastBit) != 0,
        brightContrastAlpha);
}
}

int g_PostEffectsEnabled = FALSE;

int PostEffectsEnabled()
{
    return g_PostEffectsEnabled;
}

void SetFilterEffect(eFILTER_EFFECT_TYPE type, DWORD alpha)
{
    alpha = std::min<DWORD>(alpha, 255u);
    switch (type)
    {
    case FILTER_EFFECT_NULL:
        effectMask = 0;
        break;
    case FILTER_EFFECT_SET_MOTION_BLUR:
        effectMask |= kMotionBlurBit;
        motionAlpha = alpha;
        break;
    case FILTER_EFFECT_SET_BRIGHT_CONTRAST:
        effectMask |= kBrightContrastBit;
        brightContrastAlpha = alpha;
        break;
    case FILTER_EFFECT_DEL_MOTION_BLUR:
        effectMask &= ~kMotionBlurBit;
        break;
    case FILTER_EFFECT_DEL_BRIGHT_CONTRAST:
        effectMask &= ~kBrightContrastBit;
        break;
    }
    ApplyConfiguration();
}
