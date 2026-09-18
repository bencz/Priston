#pragma once

#include "render/backends/d3d11/D3D11ResourceBackend.h"
#include "render/shared/ActorResources.h"

namespace Priston::Render
{
using D3D11ActorResources = ActorResources<D3D11ResourceBackend>;
}
