#pragma once
#include "Domain/Scene/SceneObject.h"
#include <span>
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/StreamingScene.h"

namespace FlintEngine::Samples
{
    void DrawTerrain(RenderContext& context, std::unique_ptr<StreamingScene>& scene, Renderer3D& draw, Camera3D& camera,
                     bool manual, float distance, std::span<const SceneObject> objects);
}
