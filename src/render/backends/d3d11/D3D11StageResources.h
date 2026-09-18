#pragma once
#include "render/backends/d3d11/D3D11ResourceBackend.h"
#include "render/shared/StageResources.h"

namespace Priston::Render
{
using D3D11StageResources = StageResources<D3D11ResourceBackend>;
}
