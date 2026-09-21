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
eNEW_RENDER_TARGET_TYPE renderTarget = ORG_TARGET;

void ApplyConfiguration()
{
    renderDevice.ConfigurePostEffects(
        (effectMask & kMotionBlurBit) != 0,
        motionAlpha,
        (effectMask & kBrightContrastBit) != 0,
        brightContrastAlpha);
}
}

int g_IsCreateFilterEffect = FALSE;

int CreateNewRenderTarget()
{
    g_IsCreateFilterEffect = renderDevice.IsDevice() ? TRUE : FALSE;
    renderTarget = ORG_TARGET;
    ApplyConfiguration();
    return g_IsCreateFilterEffect;
}

void ReleaseNewRenderTarget()
{
    effectMask = 0;
    motionAlpha = 0;
    brightContrastAlpha = 0;
    renderTarget = ORG_TARGET;
    ApplyConfiguration();
    g_IsCreateFilterEffect = FALSE;
}

int IsCreateNewRenderTarget()
{
    return g_IsCreateFilterEffect;
}

int GetRenderTarget()
{
    return renderTarget;
}

int ChangeRenderTarget(eNEW_RENDER_TARGET_TYPE type)
{
    if (!g_IsCreateFilterEffect || type < ORG_TARGET || type > NEW_TARGET_RATE_BACK)
        return FALSE;
    if (renderTarget == type)
        return FALSE;
    renderTarget = type;
    return TRUE;
}

int GetFilterEffect()
{
    return static_cast<int>(effectMask);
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

void SetNewTargetTextureState()
{
    renderDevice.SetPostCompositionState(true);
}

void DefaultsNewTargetTextureState()
{
    renderDevice.SetPostCompositionState(false);
}

void RenderFilterEffect()
{
    // The modern backend composites its post-process target exactly once in Flip.
    // Refreshing the configuration here preserves the original frame boundary:
    // all world drawing has finished and the UI will be drawn afterward.
    ApplyConfiguration();
    renderTarget = ORG_TARGET;
}
