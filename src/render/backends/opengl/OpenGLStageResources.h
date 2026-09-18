#pragma once
#include "render/backends/opengl/OpenGLResourceBackend.h"
#include "render/shared/StageResources.h"

namespace Priston::Render
{
using OpenGLStageResources = StageResources<OpenGLResourceBackend>;
}
